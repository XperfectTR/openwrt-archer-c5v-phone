#!/bin/sh
# Archer C5v first NAND install from the USB-booted installer RAM system.
# Runs on the router. Writes only the "kernel" (0x20000, 4 MiB) and
# "ubi" (0x420000, 96 MiB) partitions; boot, romfile, config, radio and
# reserve_area stay read-only in the installer DTB.
# Usage: sh nand-install.sh /mnt/usb
set -eu
src=${1:?usb mount point}
kbin=$src/c5v-install-kernel.bin
ubin=$src/c5v-install-ubi.bin

die() { echo "ABORT: $*"; exit 1; }

mtd_by_name() {
    awk -v n="\"$1\"" '$4 == n { sub(":", "", $1); print $1 }' /proc/mtd
}

check_part() { # name size
    dev=$(mtd_by_name "$1")
    [ -n "$dev" ] || die "partition $1 not found"
    [ "$(cat /sys/class/mtd/$dev/size)" = "$2" ] || die "$1 size mismatch"
    [ "$(cat /sys/class/mtd/$dev/erasesize)" = 131072 ] || die "$1 erasesize"
    [ "$(cat /sys/class/mtd/$dev/bad_blocks)" = 0 ] || die "$1 has bad blocks"
    flags=$(cat /sys/class/mtd/$dev/flags)
    [ $((flags & 0x400)) -ne 0 ] || die "$1 not writable"
    echo "$dev"
}

kdev=$(check_part kernel 4194304)
udev=$(check_part ubi 100663296)
for ro in boot romfile config radio reserve_area; do
    d=$(mtd_by_name $ro)
    [ $(( $(cat /sys/class/mtd/$d/flags) & 0x400 )) -eq 0 ] || die "$ro is writable"
done
echo "kernel=/dev/$kdev ubi=/dev/$udev"

(cd "$src" && sha256sum -c c5v-install.sha256) || die "USB image checksum"
ksize=$(wc -c < "$kbin"); usize=$(wc -c < "$ubin")
[ "$ksize" = 4194304 ] || die "kernel image size"
[ "$usize" -le 100663296 ] || die "ubi image too large"

verify() { # dev file size
    want=$(sha256sum < "$2" | cut -d' ' -f1)
    got=$(nanddump -q -l "$3" "/dev/$1" | sha256sum | cut -d' ' -f1)
    [ "$want" = "$got" ] || die "readback mismatch on $1"
    echo "readback OK $1 $want"
}

echo "== kernel: erase + write"
flash_erase "/dev/$kdev" 0 0
nandwrite -p "/dev/$kdev" "$kbin"
verify "$kdev" "$kbin" "$ksize"

echo "== ubi: erase whole partition + write"
flash_erase "/dev/$udev" 0 0
nandwrite -p "/dev/$udev" "$ubin"
verify "$udev" "$ubin" "$usize"

tail=$(nanddump -q -s "$usize" -l 1048576 "/dev/$udev" | tr -d '\377' | wc -c)
[ "$tail" = 0 ] || die "space after UBI image is not erased"
echo "INSTALL-OK"
