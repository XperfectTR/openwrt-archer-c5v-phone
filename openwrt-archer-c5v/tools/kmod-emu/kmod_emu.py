"""Emulate stock EcoNet 2.6.36 MIPS kernel modules in Unicorn and log MMIO.
import os

Loads relocatable .ko files, resolves symbols across modules, stubs kernel
functions in Python and logs every access to the 0x1Fxxxxxx register space.
"""
import struct, sys
from unicorn import *
from unicorn.mips_const import *

E = '>'
KSEG0 = 0x80000000
LOAD_BASE = 0x00100000          # physical; modules
STUB_BASE = 0x00F00000
HEAP_BASE = 0x01100000
STACK_TOP = 0x01000000
MMIO_BASE, MMIO_SIZE = 0x1F000000, 0x01000000


def u32(b, o):
    return struct.unpack_from(E + 'I', b, o)[0]


class Module:
    def __init__(self, path):
        self.path = path
        self.d = open(path, 'rb').read()
        d = self.d
        shoff = u32(d, 0x20)
        es, n, si = struct.unpack_from(E + 'HHH', d, 0x2e)
        self.secs = [struct.unpack_from(E + 'IIIIIIIIII', d, shoff + i * es) for i in range(n)]
        self.shstr = self.secs[si][4]
        self.names = [self.cstr(s[0], self.shstr) for s in self.secs]
        symsec = [s for s in self.secs if s[1] == 2][0]
        strtab = self.secs[symsec[6]][4]
        self.syms = []
        for i in range(symsec[5] // 16):
            a, v, sz, inf, o, ndx = struct.unpack_from(E + 'IIIBBH', d, symsec[4] + i * 16)
            self.syms.append((self.cstr(a, strtab), v, sz, inf, ndx))
        self.base = {}

    def cstr(self, o, b):
        d = self.d
        return d[b + o:d.index(b'\0', b + o)].decode()


class Emu:
    def __init__(self, mmio_init=None, verbose=True):
        self.mu = mu = Uc(UC_ARCH_MIPS, UC_MODE_MIPS32 | UC_MODE_BIG_ENDIAN)
        mu.mem_map(0, 0x04000000)
        self.regs = dict(mmio_init or {})
        self.log = []
        self.verbose = verbose
        self.mmio_read_hook = None
        mu.mmio_map(MMIO_BASE, MMIO_SIZE, self._mr, None, self._mw, None)
        self.globals = {}
        self.stubs = {}
        self.stub_next = STUB_BASE
        self.load_next = LOAD_BASE
        self.heap = HEAP_BASE
        self.handlers = {}
        self.unresolved = set()
        mu.hook_add(UC_HOOK_CODE, self._stub_hook, begin=KSEG0 + STUB_BASE,
                    end=KSEG0 + STUB_BASE + 0x100000)
        self.out = []

    # ---------------- MMIO -----------------
    def _mr(self, uc, off, size, data):
        a = MMIO_BASE + off
        v = self.regs.get(a & ~3, 0)
        if self.mmio_read_hook:
            nv = self.mmio_read_hook(a, v)
            if nv is not None:
                v = nv
        self.log.append(('R', a, v))
        return v

    def _mw(self, uc, off, size, value, data):
        a = MMIO_BASE + off
        self.regs[a & ~3] = value
        self.log.append(('W', a, value))

    # ---------------- memory helpers -----------------
    def rd32(self, va):
        return u32(bytes(self.mu.mem_read(va & 0x1FFFFFFF, 4)), 0)

    def wr32(self, va, v):
        self.mu.mem_write(va & 0x1FFFFFFF, struct.pack(E + 'I', v & 0xffffffff))

    def cstr(self, va, maxlen=512):
        b = bytes(self.mu.mem_read(va & 0x1FFFFFFF, maxlen))
        return b.split(b'\0', 1)[0].decode(errors='replace')

    def alloc(self, n, align=16):
        self.heap = (self.heap + align - 1) & ~(align - 1)
        p = self.heap
        self.heap += max(n, 4)
        self.mu.mem_write(p, b'\0' * max(n, 4))
        return KSEG0 + p

    # ---------------- stubs -----------------
    def stub(self, name):
        if name not in self.stubs:
            a = self.stub_next
            self.stub_next += 8
            self.mu.mem_write(a, struct.pack(E + 'II', 0x03e00008, 0))  # jr ra; nop
            self.stubs[name] = KSEG0 + a
            self.stubs_rev = {v: k for k, v in self.stubs.items()}
        return self.stubs[name]

    def arg(self, i):
        if i < 4:
            return self.mu.reg_read(UC_MIPS_REG_A0 + i)
        sp = self.mu.reg_read(UC_MIPS_REG_SP)
        return self.rd32(sp + 16 + 4 * (i - 4))

    def _stub_hook(self, uc, addr, size, data):
        name = self.stubs_rev.get(addr)
        if name is None:
            return
        h = self.handlers.get(name)
        ret = h(self) if h else self.default_stub(name)
        if ret is not None:
            uc.reg_write(UC_MIPS_REG_V0, ret & 0xffffffff)

    def default_stub(self, name):
        if name not in self.unresolved:
            self.unresolved.add(name)
            if self.verbose:
                print(f'  [stub] {name}()')
        return 0

    # ---------------- loading -----------------
    def load(self, path):
        m = Module(path)
        for i, s in enumerate(m.secs):
            name, typ, flags, size, align = m.names[i], s[1], s[2], s[5], max(s[8], 4)
            if not (flags & 2) or size == 0:  # SHF_ALLOC
                continue
            self.load_next = (self.load_next + align - 1) & ~(align - 1)
            m.base[i] = KSEG0 + self.load_next
            if typ != 8:  # not NOBITS
                self.mu.mem_write(self.load_next, m.d[s[4]:s[4] + size])
            else:
                self.mu.mem_write(self.load_next, b'\0' * size)
            self.load_next += size
        # define globals
        for (n, v, sz, inf, ndx) in m.syms:
            if ndx in m.base and n and (inf >> 4) in (1, 2):  # GLOBAL/WEAK
                self.globals.setdefault(n, m.base[ndx] + v)
        self._relocate(m)
        return m

    def symaddr(self, m, idx):
        n, v, sz, inf, ndx = m.syms[idx]
        if ndx in m.base:
            return m.base[ndx] + v
        if ndx == 0xfff1:  # ABS
            return v
        if n in self.globals:
            return self.globals[n]
        return self.stub(n)

    def _relocate(self, m):
        for i, s in enumerate(m.secs):
            if s[1] != 9:  # SHT_REL
                continue
            tgt = s[7]
            if tgt not in m.base:
                continue
            tbase = m.base[tgt]
            hi_pending = []
            for j in range(s[5] // 8):
                off, info = struct.unpack_from(E + 'II', m.d, s[4] + j * 8)
                typ, si = info & 0xff, info >> 8
                S = self.symaddr(m, si)
                P = tbase + off
                ins = self.rd32(P)
                if typ == 2:      # R_MIPS_32
                    self.wr32(P, ins + S)
                elif typ == 4:    # R_MIPS_26
                    A = (ins & 0x3ffffff) << 2
                    t = ((A | (P & 0xf0000000)) + S) >> 2
                    self.wr32(P, (ins & 0xfc000000) | (t & 0x3ffffff))
                elif typ == 5:    # HI16
                    hi_pending.append((P, ins, S))
                elif typ == 6:    # LO16
                    lo = struct.unpack('>h', struct.pack('>H', ins & 0xffff))[0]
                    for (hp, hins, hS) in hi_pending:
                        ahl = ((hins & 0xffff) << 16) + lo
                        val = hS + ahl
                        self.wr32(hp, (hins & 0xffff0000) | (((val + 0x8000) >> 16) & 0xffff))
                    hi_pending = []
                    self.wr32(P, (ins & 0xffff0000) | ((S + lo) & 0xffff))
                elif typ == 0:
                    pass
                else:
                    raise ValueError(f'reloc type {typ} in {m.path}')

    # ---------------- calling -----------------
    def call(self, fn, *args, limit=50_000_000):
        if isinstance(fn, str):
            fn = self.globals[fn]
        mu = self.mu
        sp = KSEG0 + STACK_TOP - 0x1000
        mu.reg_write(UC_MIPS_REG_SP, sp)
        for i, a in enumerate(args[:4]):
            mu.reg_write(UC_MIPS_REG_A0 + i, a & 0xffffffff)
        for i, a in enumerate(args[4:]):
            self.wr32(sp + 16 + 4 * i, a)
        ret = KSEG0 + STUB_BASE + 0xFFF00
        mu.mem_write(STUB_BASE + 0xFFF00, struct.pack(E + 'II', 0, 0))
        mu.reg_write(UC_MIPS_REG_RA, ret)
        mu.emu_start(fn, ret, count=limit)
        return mu.reg_read(UC_MIPS_REG_V0)

    # ---------------- printk -----------------
    def fmt(self, f, argi):
        out, i = [], 0
        while i < len(f):
            c = f[i]
            if c != '%':
                out.append(c); i += 1; continue
            j = i + 1
            while j < len(f) and f[j] in '-+ #0123456789.lhz':
                j += 1
            if j >= len(f):
                break
            conv, spec = f[j], f[i:j + 1].replace('l', '').replace('h', '').replace('z', '')
            if conv == '%':
                out.append('%')
            elif conv == 's':
                out.append(self.cstr(self.arg(argi))); argi += 1
            elif conv in 'diuxXcp':
                v = self.arg(argi); argi += 1
                if conv in 'di' and v & 0x80000000:
                    v -= 1 << 32
                if conv == 'p':
                    spec, v = '%x', v
                try:
                    out.append(spec % v)
                except Exception:
                    out.append(str(v))
            i = j + 1
        return ''.join(out)


def install_kernel_stubs(emu, printk=True):
    def _printk(e):
        s = e.fmt(e.cstr(e.arg(0)), 1)
        s = s.lstrip('<0123456789>')
        e.out.append(s)
        e.log.append(('P', s))
        if printk:
            sys.stdout.write('  printk: ' + s + ('' if s.endswith('\n') else '\n'))
        return len(s)

    def _kmalloc(e):
        return e.alloc(e.arg(0) if e.arg(0) < 0x100000 else 0x1000)

    def _cache_alloc(e):
        return e.alloc(0x400)

    def _kmalloc_caches(e):
        return 0

    def _memset(e):
        d, c, n = e.arg(0), e.arg(1), e.arg(2)
        e.mu.mem_write(d & 0x1FFFFFFF, bytes([c & 0xff]) * n)
        return d

    def _memcpy(e):
        d, s, n = e.arg(0), e.arg(1), e.arg(2)
        e.mu.mem_write(d & 0x1FFFFFFF, bytes(e.mu.mem_read(s & 0x1FFFFFFF, n)))
        return d

    def _strlen(e):
        return len(e.cstr(e.arg(0)))

    def _dma_alloc(e):
        p = e.alloc(e.arg(1), 32)
        h = e.arg(2)
        if h:
            e.wr32(h, p & 0x1FFFFFFF)
        return p | 0x20000000  # KSEG1 alias

    def _proc(e):
        return e.alloc(0x100)

    def _sprintf(e):
        s = e.fmt(e.cstr(e.arg(1)), 2)
        e.mu.mem_write(e.arg(0) & 0x1FFFFFFF, s.encode() + b'\0')
        return len(s)

    def _zero(e):
        return 0

    for n, h in dict(printk=_printk, __kmalloc=_kmalloc, kmem_cache_alloc=_cache_alloc,
                     memset=_memset, memcpy=_memcpy, strlen=_strlen,
                     dma_alloc_coherent=_dma_alloc, create_proc_entry=_proc,
                     proc_mkdir=_proc, sprintf=_sprintf, __udelay=_zero, msleep=_zero,
                     down=_zero, up=_zero, __register_chrdev=_zero,
                     request_threaded_irq=_zero, kthread_create=_proc,
                     cdev_alloc=_proc).items():
        emu.handlers[n] = h
    # data symbols the modules reference
    for n in ('kmalloc_caches', 'jiffies', 'cpu_data', 'SPI_SEM', 'param_ops_int',
              'param_ops_charp', '_slic_dbg_type_mask', 'TCSUPPORT_CT_PON_CY_VAL',
              'TCSUPPORT_PON_FH_VAL', 'TCSUPPORT_SLIC_ZL88801_VAL',
              'TCSUPPORT_VOIP_LED_APPCTRL_VAL', 'pcmFuncTab', 'pSLIC_Reset_dummy'):
        emu.globals.setdefault(n, emu.alloc(0x400))


def override(emu, addr, name, handler):
    """Replace a loaded function with a Python handler (jr ra; nop at entry)."""
    pa = addr & 0x1FFFFFFF
    emu.mu.mem_write(pa, struct.pack(E + 'II', 0x03e00008, 0))
    emu.stubs[name] = addr
    emu.stubs_rev = {v: k for k, v in emu.stubs.items()}
    emu.handlers[name] = handler
    emu.mu.hook_add(UC_HOOK_CODE, emu._stub_hook, begin=addr, end=addr + 4)
