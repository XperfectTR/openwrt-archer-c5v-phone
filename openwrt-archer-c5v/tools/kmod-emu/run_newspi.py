exec(open('run_init.py').read().split("for name in ('pcm1', 'spi', 'slic3'):\n    print")[0])
import os
import contextlib, io
with contextlib.redirect_stdout(io.StringIO()):
    for name in ('pcm1', 'spi', 'slic3'):
        e.call(modsym(mods[name], 'init_module'))
def h(a, v):
    if a == 0x1FBD4024: return 1
    if a in (0x1FBD402C, 0x1FBD4018, 0x1FBD4034, 0x1FBD403C): return 0
    if a == 0x1FBD4044: return 0xAB
    if a == 0x1FB00094: return 0x25
e.mmio_read_hook = h
for fn, args in (('New_SPI_bytes_read_zarlink', (0, 0x73, None, 2)), ('New_SPI_bytes_write_zarlink', (0, 0x4A, None, 1))):
    buf = e.alloc(16); e.mu.mem_write(buf & 0x1FFFFFFF, bytes([0x03]) + b'\0' * 15)
    a = list(args); a[2] = buf
    print(f'===== {fn}{tuple(hex(x) for x in a)}')
    st = len(e.log)
    r = e.call(modsym(mods['spi'], fn), *a)
    print('  ->', hex(r), 'buf', bytes(e.mu.mem_read(buf & 0x1FFFFFFF, 4)).hex())
    prev = None
    for ent in e.log[st:]:
        if ent[0] in 'RW' and (ent[1] & 0xFFFFF000) == 0x1FBD4000:
            s = f'{ent[0]} {ent[1]&0xfff:#06x} {ent[2]:#x}'
            print('  ' + s)
