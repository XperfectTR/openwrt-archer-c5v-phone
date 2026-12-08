#!/bin/sh
# Archer C5v (EN751221, chip id 7): Le9642 MPI access through the SPI engine
# at 0x1FBD4000, mirroring stock spi.ko New_SPI_bytes_{read,write}_zarlink.
# Usage:
#   slic-mpi.sh reset                 # stock SPI_Reset for ZSI (type 3)
#   slic-mpi.sh read  <cmd> <len>     # e.g. read 0x73 2  (RCN/PCN)
#   slic-mpi.sh write <cmd> [bytes..]
B=$((0x1FBD4000))
r() { devmem $((B + $1)) 32; }
w() { devmem $((B + $1)) 32 "$2"; }

waitz() { n=0; while [ "$(r $1)" != 0x00000000 ]; do n=$((n+1)); [ $n -gt 500 ] && { echo "timeout $1" >&2; exit 1; }; done; }
waitnz() { n=0; while [ "$(r $1)" = 0x00000000 ]; do n=$((n+1)); [ $n -gt 500 ] && { echo "timeout $1" >&2; exit 1; }; done; }
op() { w 0x28 "$1"; waitz 0x2c; w 0x30 1; waitnz 0x24; }

begin() {
    [ $(( $(devmem 0x1FB00094 32) & 0x20 )) -ne 0 ] || { echo "0x1FB00094 bit5 clear" >&2; exit 1; }
    w 0x04 0; waitz 0x18; w 0x14 9; w 0x20 1; w 0xe4 "${CS:-0}"
}
finish() { w 0x14 0; w 0x20 0; w 0x04 1; }

tx() { op 0x201; op 0x201; op 0x1001; waitz 0x34; w 0x38 "$1"; op 0x1; op 0x405; }
cmdrd() { op 0x201; op 0x201; op 0x2001; waitz 0x34; w 0x38 "$1"; op 0x1; op 0x405; }
rx() { op 0x201; op 0x201; op 0x1801; waitz 0x3c; printf '%02x ' $(( $(r 0x44) & 0xff )); w 0x40 1; op 0x1; op 0x405; }

case "$1" in
reset)
    v=$(devmem 0x1FB00094 32); devmem 0x1FB00094 32 $(( (v & ~0xF) | 0x5 ))
    v=$(devmem 0x1FB00834 32)
    devmem 0x1FB00834 32 $((v | 0x1));     sleep 0.01
    devmem 0x1FB00834 32 $((v & ~0x1));    sleep 0.01
    devmem 0x1FB00834 32 $((v | 0x20000)); sleep 0.01
    devmem 0x1FB00834 32 $((v & ~0x20000)); sleep 0.05
    echo "reset done 094=$(devmem 0x1FB00094 32) 834=$(devmem 0x1FB00834 32)"
    ;;
read)
    begin; cmdrd "$2"; printf 'rd %s ->' "$2"
    i=0; while [ $i -lt "${3:-1}" ]; do rx; i=$((i+1)); done; echo; finish
    ;;
write)
    begin; c=$2; shift 2; tx "$c"; for b in "$@"; do tx "$b"; done; finish; echo "wr $c $*"
    ;;
*) echo "usage: $0 reset|read cmd len|write cmd bytes" >&2; exit 2 ;;
esac
