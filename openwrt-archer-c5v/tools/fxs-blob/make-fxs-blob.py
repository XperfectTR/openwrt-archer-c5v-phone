#!/usr/bin/env python3
"""Build /lib/firmware/c5v-fxs.bin for the c5v-fxs kernel driver.

Input: MPI traces recorded by tools/kmod-emu while the stock VP-API (from the
user's OWN stock firmware) initialised the Le9642. The output contains the
device's profile/calibration bytes, so it is generated per device and never
distributed.

Format (big endian):
  "C5VF" u8 version(1) u8 nsections
  section: u8 namelen, name, u16 nops
    op: u32 delay_us (before op), u8 kind ('W' or 'R'), u8 cmd, u8 len, data[len if W]
"""
import re, struct, sys

def parse(path, t_min=None, t_max=None):
    ops = []
    for line in open(path):
        m = re.match(r'\s*([\d.]+) ([WR]) ([0-9a-f]{2})(?: -> )?\s*(.*)$', line)
        if not m:
            continue
        t = float(m[1])
        if (t_min is not None and t < t_min) or (t_max is not None and t > t_max):
            continue
        data = bytes.fromhex(m[4].replace(' ', '')) if m[4].strip() else b''
        ops.append((t, m[2], int(m[3], 16), data))
    return ops

def to_section(ops, keep_delay=True):
    out, prev = [], None
    for t, kind, cmd, data in ops:
        delay = 0 if prev is None or not keep_delay else max(0, int((t - prev) * 1e6))
        prev = t
        out.append((min(delay, 2_000_000), kind, cmd, data))
    return out

def main(trace, out, ranges):
    """ranges: name=t0:t1 (seconds in the trace) for each section."""
    sections = {}
    for r in ranges:
        name, span = r.split('=')
        t0, t1 = (float(x) for x in span.split(':'))
        ops = parse(trace, t0, t1)
        if not ops:
            sys.exit(f'section {name}: no ops in {span}')
        sections[name] = to_section(ops)
    b = bytearray(b'C5VF' + bytes([1, len(sections)]))
    for name, ops in sections.items():
        b += bytes([len(name)]) + name.encode() + struct.pack('>H', len(ops))
        for delay, kind, cmd, data in ops:
            b += struct.pack('>IcBB', delay, kind.encode(), cmd, len(data))
            if kind == 'W':
                b += data
    open(out, 'wb').write(b)
    for name, ops in sections.items():
        print(f'{name:10s} {len(ops):5d} ops')
    print(f'{out}: {len(b)} bytes')

if __name__ == '__main__':
    if len(sys.argv) < 4:
        sys.exit('usage: make-fxs-blob.py MPI_TRACE OUT.bin name=t0:t1 ...\n'
                 '  e.g. init=0:6.291 ring0=6.292:6.305 standby0=11.310:11.322')
    main(sys.argv[1], sys.argv[2], sys.argv[3:])
