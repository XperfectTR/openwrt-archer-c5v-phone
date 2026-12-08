#!/bin/sh
# Source this file from a RAM copy in the recovery PID 1 shell.
boot_openwrt_from_usb() {
    usb=/mnt/usb
    root=/new_root
    test "$$" -eq 1 || { echo 'Source this script from the recovery shell.'; return 1; }
    test -r "$usb/archer-c5v-usb-rootfs-v2.tar.gz" || return 1
    (cd "$usb" && sha256sum -c archer-c5v-usb-rootfs-v2.tar.gz.sha256) || return 1
    mkdir -p "$root" || return 1
    mount -t tmpfs -o size=64m tmpfs "$root" || return 1
    if ! /bin/busybox tar -xzf "$usb/archer-c5v-usb-rootfs-v2.tar.gz" -C "$root" ||
       ! test -x "$root/sbin/init" ||
       ! mknod "$root/dev/console" c 5 1 ||
       ! mknod "$root/dev/null" c 1 3 ||
       ! mknod "$root/dev/zero" c 1 5 ||
       ! mknod "$root/dev/tty" c 5 0 ||
       ! mknod "$root/dev/random" c 1 8 ||
       ! mknod "$root/dev/urandom" c 1 9 ||
       ! umount "$usb"; then
        umount "$root"
        echo 'USB root preparation failed. Recovery shell remains active.'
        return 1
    fi
    export INITRAMFS=1
    echo 'Starting OpenWrt from USB-loaded RAM root'
    exec /bin/busybox switch_root -c /dev/console "$root" /sbin/init
}
boot_openwrt_from_usb
