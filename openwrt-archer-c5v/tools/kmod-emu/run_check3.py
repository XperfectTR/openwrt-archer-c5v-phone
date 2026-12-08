exec(open('run_init.py').read().split("for name in ('pcm1', 'spi', 'slic3'):\n    print")[0])
import os
import contextlib, io
with contextlib.redirect_stdout(io.StringIO()):
    for name in ('pcm1', 'spi', 'slic3'):
        e.call(modsym(mods[name], 'init_module'))
rx = [0x08, 0x75]
def h(a, v):
    if a == 0x1FBD4024: return 1
    if a in (0x1FBD402C, 0x1FBD4018, 0x1FBD4034, 0x1FBD403C): return 0
    if a == 0x1FBD4044: return rx.pop(0) if rx else 0
    if (a & ~0x2000) == 0x1FBD1008: return v | 6
e.mmio_read_hook = h
st = len(e.log)
r = e.call(modsym(mods['spi'], 'SPI_slic_check'), 0, 1, 0, limit=50_000_000)
print('->', hex(r))
seen = 0
for ent in e.log[st:]:
    if ent[0] == 'W' and not ((ent[1] & 0xFFFFF000) == 0x1FBD4000 and (ent[1] & 0xfff) in (0x28, 0x30, 0x40)):
        print(f'  W {ent[1]:#010x} = {ent[2]:#x}')
    elif ent[0] == 'W' and ent[1] == 0x1FBD4028 and ent[2] in (0x1001, 0x2001, 0x1801):
        print(f'  op {ent[2]:#x}')
    elif ent[0] == 'P':
        print('  printk', ent[1].strip())
