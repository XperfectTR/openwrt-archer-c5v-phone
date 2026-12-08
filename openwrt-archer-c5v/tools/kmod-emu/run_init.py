import os, sys, struct
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from kmod_emu import *
V = os.environ.get('C5V_STOCK_MODULES', 'stock-voice') + '/'  # spi.ko pcm1.ko slic3.ko from YOUR stock rootfs
LIVE = {0x1FB00064: 0x00070000, 0x1FB00094: 0x20, 0x1FA20104: 0, 0x1FA20148: 0xFFFF0000,
        0x1FBF0200: 0x00431410, 0x1FBF0204: 0x1B6F7EF5, 0x1FBF0214: 0x3FA20864,
        0x1FBF0220: 0x05554404, 0x1FBD0000: 0x7500040B, 0x1FBD1000: 0x19030303,
        0x1FBD1010: 0x19, 0x1FBD0040: 0x0F000000}
for o, v in zip(range(4, 0x24, 4), [0x80000, 0x180010, 0x280020, 0x380030] * 2):
    LIVE[0x1FBD0000 + o] = v
e = Emu(LIVE)
install_kernel_stubs(e)

def pcm_func_register(e):
    idx, tab = e.arg(0), e.arg(1)
    for i in range(14):
        e.wr32(e.globals['pcmFuncTab'] + 4 * i, e.rd32(tab + 4 * i))
    return 0
e.handlers['pcm_func_register'] = pcm_func_register
for n in ('ledTurnOn', 'ledTurnOff', 'ledGetGpio', 'led_oen', 'ledSetMode'):
    e.handlers[n] = (lambda name: (lambda em: (em.log.append(('L', name, em.arg(0))), print(f'  {name}({em.arg(0)})'), 0)[2]))(n)

# ZSI controller: report TX/RX done immediately, RX data = 0xff
def rhook(a, v):
    if (a & ~0x2000) == 0x1FBD1008:
        return v | 0x6
    if (a & ~0x2000) == 0x1FBD100C:
        return 0xff
e.mmio_read_hook = rhook

mods = {}
for name in ('spi', 'pcm1', 'slic3'):
    mods[name] = e.load(V + name + '.ko')

def modsym(m, n):
    for (sn, v, sz, inf, ndx) in m.syms:
        if sn == n and ndx in m.base:
            return m.base[ndx] + v
    raise KeyError(n)

# module params for slic3: type=ZSI devNum=1
s = e.alloc(8); e.mu.mem_write(s & 0x1FFFFFFF, b'ZSI\0')
e.wr32(modsym(mods['slic3'], 'type'), s)
e.wr32(modsym(mods['slic3'], 'devNum'), 1)

for name in ('pcm1', 'spi', 'slic3'):
    print(f'===== {name} init_module')
    start = len(e.log)
    try:
        r = e.call(modsym(mods[name], 'init_module'))
        print(f'  -> returned {r:#x}')
    except UcError as ex:
        pc = e.mu.reg_read(UC_MIPS_REG_PC)
        print(f'  !! {ex} at pc={pc:#x} ra={e.mu.reg_read(UC_MIPS_REG_RA):#x}')
    for ent in e.log[start:]:
        if ent[0] == 'W':
            print(f'  W {ent[1]:#010x} = {ent[2]:#010x}')
