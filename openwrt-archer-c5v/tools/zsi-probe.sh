#!/bin/sh
# Archer C5v: Le9642 SLIC probe over the EN751221 ZSI controller using devmem.
# Mirrors the stock spi.ko ZSI_bytes_read sequence. Read-only on the SLIC side.
# Usage: zsi-probe.sh [setup] [cmd_hex] [len]
ZSI=$((0x1FBD1000))
r() { devmem "$1" 32; }
w() { devmem "$1" 32 "$2"; }

setup() {
    # stock pcm1/slic3 init on chip id 7 (from emulation)
    w 0x1FA20104 0x2000; w 0x1FA200D8 1
    v=$(r 0x1FA20148); w 0x1FA20148 $(( v | 0xC ))
    # stock SPI_Reset for interface type 1 (ZSI): 0x94 |= 5, SCU reset bit0 then bit17
    v=$(r 0x1FB00094); w 0x1FB00094 $(( (v & ~0xF) | 0x5 ))
    v=$(r 0x1FB00834)
    w 0x1FB00834 $((v | 0x1)); sleep 0.01; w 0x1FB00834 $((v & ~0x1)); sleep 0.01
    w 0x1FB00834 $((v | 0x20000)); sleep 0.01; w 0x1FB00834 $((v & ~0x20000)); sleep 0.05
    printf 'pinmux 104=%s 148=%s 094=%s\n' $(r 0x1FA20104) $(r 0x1FA20148) $(r 0x1FB00094)
}

cfg() { v=$(r $ZSI); w $ZSI $(( (v & 0xE0FFFFEF) | 0x0F000010 )); }

wait_bit() { # bit
    n=0
    while [ $(( $(r $((ZSI + 8))) & $1 )) -eq 0 ]; do
        n=$((n + 1)); [ $n -gt 200 ] && { echo "timeout bit $1 ctrl=$(r $((ZSI + 8)))"; return 1; }
    done
    v=$(r $((ZSI + 8))); w $((ZSI + 8)) $(( v | $1 ))
}

wr() { w $((ZSI + 4)) "$1"; wait_bit 2; }

rd() {
    v=$(r $((ZSI + 8))); w $((ZSI + 8)) $(( v | 1 ))
    wait_bit 4 || return 1
    printf '%02x ' $(( $(r $((ZSI + 0xC))) & 0xff ))
}

[ "${1:-}" = setup ] && { setup; shift; }
cmd=${1:-0x73}; len=${2:-2}; ec=${EC:-0x01}
w $((ZSI + 0x10)) 0x19
cfg; wr 0x4A || exit 1; wr "$ec" || exit 1   # EC: enable channel(s)
cfg
wr "$cmd" || exit 1
wr 0x06 || exit 1
printf 'cmd %s ->' "$cmd"
i=0; while [ $i -lt "$len" ]; do rd || exit 1; i=$((i + 1)); done
echo
