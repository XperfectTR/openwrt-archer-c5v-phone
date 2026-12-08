#!/usr/bin/env bash
set -euo pipefail
if (( $# < 1 || $# > 2 || EUID == 0 )) || [[ ${2:-} != "" && ${2:-} != --usb-backup && ${2:-} != --full-openwrt ]]; then
    echo "Usage as normal user: $0 OUTPUT_DIRECTORY [--usb-backup|--full-openwrt]" >&2
    exit 2
fi

project=$(cd -- "$(dirname -- "$0")/.." && pwd)
out=$(realpath -m -- "$1")
mkdir -p "$out"
cd "$project/.."
target=$PWD/build_dir/target-mips_24kc_musl
build=$target/linux-econet_en751221
kernel=$build/linux-6.18.34
root=$target/root-econet
toolchain=$PWD/staging_dir/toolchain-mips_24kc_gcc-14.3.0_musl
export PATH="$toolchain/bin:$PWD/staging_dir/host/bin:$PATH"
export STAGING_DIR=$PWD/staging_dir/target-mips_24kc_musl
epoch=$(git log -1 --format=%ct)
release=6.18.34
board_dtb=$build/image-en751221_tplink_archer-c5v.dtb
stage=$(mktemp -d)
trap 'rm -rf -- "$stage"' EXIT
ramfs=$stage/root
stem=recovery
image_name=archer-c5v-recovery-initramfs.bin
dtb_options=()
zboot_options=()
if [[ ${2:-} == --usb-backup ]]; then
    stem=usb-backup
    image_name=archer-c5v-usb-backup-initramfs.bin
    dtb_options+=(--whole-nand)
elif [[ ${2:-} == --full-openwrt ]]; then
    stem=full-openwrt
    image_name=archer-c5v-full-openwrt-initramfs.bin
    grep -Fxq 'CONFIG_KERNEL_XZ=y' "$kernel/.config"
    # The single-call XZ decoder uses its output buffer as the dictionary.
    zboot_options+=(BOOT_HEAP_SIZE=0x40000)
fi

if [[ $stem == full-openwrt ]]; then
    mkdir -p "$ramfs"
    cp -a "$root/." "$ramfs/"
    cp -a "$build/packages/.pkgdir/kmod-fs-vfat/." "$ramfs/"
    cp "$PWD/target/linux/generic/other-files/init" "$ramfs/init"
else
    mkdir -p "$ramfs"/{bin,sbin,dev,proc,sys,lib/modules/"$release",usr/sbin}
    cp -a "$root/bin/busybox" "$ramfs/bin/"
    for applet in sh mount cat dmesg hexdump mkdir mknod sha256sum uname; do
        ln -s busybox "$ramfs/bin/$applet"
    done
    cp -a "$root/lib/"{libc.so,libgcc_s.so.1,ld-musl-mips-sf.so.1,libubox.so.20260523} "$ramfs/lib/"
    cp -a "$root/sbin/"{kmodloader,insmod} "$ramfs/sbin/"
    cp "$root/usr/libexec/ip-tiny" "$ramfs/sbin/ip"
    cp "$root/usr/sbin/nanddump" "$ramfs/usr/sbin/"
    cp "$root/lib/modules/$release/econet-eth.ko" "$ramfs/lib/modules/$release/"

    if [[ $stem == usb-backup ]]; then
        modules=(nls_base nls_cp437 nls_iso8859-1 fat vfat exfat mbcache jbd2 ext4
                 usb-common usbcore xhci-hcd xhci-mtk-hcd scsi_common scsi_mod
                 sd_mod usb-storage uas)
        for module in "${modules[@]}"; do
            src="$root/lib/modules/$release/$module.ko"
            if [[ $module == fat || $module == vfat ]]; then
                src="$build/packages/.pkgdir/kmod-fs-vfat/lib/modules/$release/$module.ko"
            fi
            cp "$src" "$ramfs/lib/modules/$release/"
            printf '%s\n' "$module" >> "$ramfs/usb-modules"
        done
        for applet in ls umount sync df wc mv; do
            ln -s busybox "$ramfs/bin/$applet"
        done
        cat > "$ramfs/sbin/usb-scan" <<'USB_SCAN'
#!/bin/sh
for entry in /sys/class/block/sd*; do
    test -r "$entry/dev" || continue
    physical=$(cd "$entry" && pwd -P)
    case "$physical" in */usb[0-9]*/*) ;; *) continue ;; esac
    IFS=: read -r major minor < "$entry/dev"
    name=${entry##*/}
    test -b "/dev/$name" || mknod "/dev/$name" b "$major" "$minor"
    echo "/dev/$name"
done
USB_SCAN
        chmod 755 "$ramfs/sbin/usb-scan"
    fi

    cat > "$ramfs/init" <<'INIT'
#!/bin/sh
export PATH=/bin:/sbin:/usr/sbin
mount -t proc proc /proc
mount -t sysfs sysfs /sys
while read -r device _; do
    case "$device" in
        mtd[0-9]*:)
            device=${device%:}
            mknod "/dev/${device}ro" c 90 "$((2 * ${device#mtd} + 1))"
            ;;
    esac
done < /proc/mtd
insmod "/lib/modules/$(uname -r)/econet-eth.ko" || echo 'Ethernet module failed to load'
if test -r /usb-modules; then
    while read -r module; do
        insmod "/lib/modules/$(uname -r)/$module.ko" || echo "Module failed: $module"
    done < /usb-modules
    echo 'Use usb-scan to discover USB block devices. No drives are mounted automatically.'
fi
echo 'Archer C5v read-only NAND diagnostics'
echo 'Use cat /proc/mtd and ip link to inspect the device'
exec /bin/sh
INIT
fi
chmod 755 "$ramfs/init"
find "$ramfs" -exec touch -h -d "@$epoch" {} +
cp "$kernel/.config" "$out/$stem.config"
sed -i 's|^CONFIG_INITRAMFS_SOURCE=.*|CONFIG_INITRAMFS_SOURCE="'$stem'-root.cpio"|' "$out/$stem.config"

make -C "$kernel" -j"${JOBS:-8}" \
    ARCH=mips CROSS_COMPILE=mips-openwrt-linux-musl- \
    KCFLAGS="-fmacro-prefix-map=$target=target-mips_24kc_musl -fno-caller-saves" \
    HOSTCFLAGS="-O2 -I$PWD/staging_dir/host/include -Wall -Wmissing-prototypes -Wstrict-prototypes" \
    KBUILD_HOSTLDFLAGS="-L$PWD/staging_dir/host/lib" \
    KBUILD_HAVE_NLS=no KBUILD_BUILD_USER= KBUILD_BUILD_HOST= \
    KBUILD_BUILD_TIMESTAMP="$(date -u -d "@$epoch")" KBUILD_BUILD_VERSION=0 \
    CONFIG_SHELL=bash KERNELRELEASE="$release" \
    CONFIG_INITRAMFS_SOURCE="$ramfs $PWD/target/linux/generic/image/initramfs-base-files.txt" \
    "${zboot_options[@]}" vmlinuz.bin

if [[ $stem == full-openwrt ]]; then
    read -r load span < <(readelf -lW "$kernel/vmlinuz" | awk '$1 == "LOAD" { print $3, $6; exit }')
    read -r inner < <(readelf -lW "$kernel/vmlinux" | awk '$1 == "LOAD" { print $3; exit }')
    if (( load != 0x80020000 || load + span > inner )); then
        echo 'zboot memory overlaps the decompressed kernel' >&2
        exit 1
    fi
fi

cp "$kernel/vmlinuz" "$out/$stem-zboot.elf"
cp "$kernel/usr/initramfs_data.cpio" "$out/$stem-root.cpio"
cat "$kernel/arch/mips/boot/vmlinuz.bin" "$board_dtb" > "$stage/recovery-original-dtb.bin"
"$project/scripts/make-readonly-initramfs.sh" "$stage/recovery-original-dtb.bin" \
    "$board_dtb" "$out/$stem.config" "$out/$image_name" "${dtb_options[@]}"
