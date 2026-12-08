"""Run stock le9662 verify+init in the emulator against the real Le9642 via ssh bridge."""
import os, sys, time, subprocess, struct, contextlib, io
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from kmod_emu import *
V = os.environ.get('C5V_STOCK_MODULES', 'stock-voice') + '/'  # spi.ko pcm1.ko slic3.ko from YOUR stock rootfs
KH = os.environ.get('C5V_KNOWN_HOSTS', os.path.expanduser('~/.ssh/known_hosts'))
DURATION = float(os.environ.get('DUR', '180'))
LOG = open(sys.argv[1] if len(sys.argv) > 1 else 'mpi-trace.txt', 'w')
import os
DRY = os.environ.get('DRY') == '1'
br = None if DRY else subprocess.Popen(['ssh', '-o', f'UserKnownHostsFile={KH}', 'root@192.168.1.1', '/tmp/zsi-server'],
                      stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True, bufsize=1)
def bridge(line):
    if DRY:
        t = line.split()
        if t[0] == 'ZR':
            return '08 75' if t[2] == '0x73' else ' '.join(['00'] * int(t[3]))
        return 'ok'
    br.stdin.write(line + '\n'); br.stdin.flush()
    r = br.stdout.readline().strip()
    if r.startswith('err'):
        raise RuntimeError(f'bridge: {line} -> {r}')
    return r
assert bridge('ZR 0 0x73 2') in ('08 75',), 'chip not answering'

e = Emu({0x1FB00064: 0x00070000, 0x1FB00094: 0x25}, verbose=True)
install_kernel_stubs(e, printk=True)
T0 = time.monotonic()
def tick(e):
    e.wr32(e.globals['jiffies'], int((time.monotonic() - T0) * 100))
def _udelay(e):
    us = e.arg(0)
    if us >= 50: time.sleep(us / 1e6)
    tick(e); return 0
def _msleep(e):
    time.sleep(e.arg(0) / 1000); tick(e); return 0
e.handlers['__udelay'] = _udelay; e.handlers['msleep'] = _msleep
e.handlers['pcm_func_register'] = lambda em: 0
mods = {n: e.load(V + n + '.ko') for n in ('spi', 'pcm1', 'slic3')}
def modsym(m, n):
    for (sn, v, sz, inf, ndx) in m.syms:
        if sn == n and ndx in m.base:
            return m.base[ndx] + v
    raise KeyError(n)

nmpi = [0]
def zsi_write(em):
    ifc, cmd, buf, n = em.arg(0), em.arg(1) & 0xff, em.arg(2), em.arg(3) & 0xff
    data = bytes(em.mu.mem_read(buf & 0x1FFFFFFF, n)) if n else b''
    bridge(f'ZW {ifc} {cmd:#x} {n} ' + ' '.join(f'{b:#x}' for b in data))
    LOG.write(f'{time.monotonic()-T0:9.3f} W {cmd:02x} {data.hex(" ")}\n'); nmpi[0] += 1
    return 0
def zsi_read(em):
    ifc, cmd, buf, n = em.arg(0), em.arg(1) & 0xff, em.arg(2), em.arg(3) & 0xff
    r = bridge(f'ZR {ifc} {cmd:#x} {n}') if n else ''
    data = bytes.fromhex(r.replace(' ', ''))
    em.mu.mem_write(buf & 0x1FFFFFFF, data)
    LOG.write(f'{time.monotonic()-T0:9.3f} R {cmd:02x} -> {data.hex(" ")}\n'); nmpi[0] += 1
    return 0
override(e, modsym(mods['spi'], 'ZSI_bytes_write'), 'ZSI_bytes_write', zsi_write)
override(e, modsym(mods['spi'], 'ZSI_bytes_read'), 'ZSI_bytes_read', zsi_read)
# keep SCU/PCM untouched on the device: SPI_Reset / reset helpers become no-ops
for fn in ('SPI_Reset', 'SLIC_Reset_Infc'):
    override(e, modsym(mods['spi'], fn), fn, lambda em: 0)

s = e.alloc(8); e.mu.mem_write(s & 0x1FFFFFFF, b'ZSI\0')
e.wr32(modsym(mods['slic3'], 'type'), s); e.wr32(modsym(mods['slic3'], 'devNum'), 1)
with contextlib.redirect_stdout(io.StringIO()):
    for n in ('pcm1', 'spi', 'slic3'):
        e.call(modsym(mods[n], 'init_module'))
e.wr32(e.globals['spi_interface_type'], 1) if 'spi_interface_type' in e.globals else None
mmio_start = len(e.log)
dev = e.alloc(256); e.wr32(dev + 4, 0xFFFFFFFE)  # country: Default (stock = -2)
import contextlib, io
with contextlib.redirect_stdout(io.StringIO()):
    for fn in ('le9662_deviceVerify', 'le9662_deviceInit'):
        r = e.call(modsym(mods['slic3'], fn), dev, limit=2_000_000_000)
print('init done, MPI ops', nmpi[0], flush=True)
sl = mods['slic3']
bss = [b for i, b in sl.base.items() if sl.names[i] == '.bss'][0]
line_ctx = lambda ch: bss + 18964 + ch * 8
for ch in (0, 1):
    r = e.call(e.globals['VpSetLineState'], line_ctx(ch), 0)   # VP_LINE_STANDBY
    print(f'line {ch}: VpSetLineState(STANDBY) -> {r}', flush=True)
def setstate(ch, st, name):
    t = time.monotonic() - T0
    r = e.call(e.globals['VpSetLineState'], line_ctx(ch), st)
    print(f'MARK {name} {t:.3f} -> {r}', flush=True)
    time.sleep(1.0)
for ch in (0, 1):
    setstate(ch, 4, f'talk{ch}')
    setstate(ch, 2, f'active{ch}')
    setstate(ch, 0, f'standby{ch}')
    setstate(ch, 9, f'ring{ch}')
    setstate(ch, 0, f'standby{ch}b')
    setstate(ch, 8, f'disconnect{ch}')
    setstate(ch, 0, f'standby{ch}c')
print('MARK end', f'{time.monotonic()-T0:.3f}', flush=True)
LOG.close()
if br: br.stdin.close(); br.wait(timeout=10)
