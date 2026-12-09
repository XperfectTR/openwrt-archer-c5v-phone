#!/bin/sh
# Packet steering for EcoNet EN751221.
#
# All interrupts are taken on CPU0 (the interrupt controller cannot move
# them). On the TP-Link Archer C5v the 5 GHz (mt76x2e) traffic alone fills
# CPU0, so run its NAPI and tx threads and its receive steering on CPU1.
# With this the 5 GHz download went from ~110 to ~170 Mbit/s.

/usr/libexec/network/packet-steering.uc "$@"

[ "$(cat /tmp/sysinfo/board_name 2>/dev/null)" = "tplink,archer-c5v" ] || exit 0

for phy in /sys/class/ieee80211/phy*; do
	[ -e "$phy/device/driver" ] || continue
	[ "$(basename "$(readlink "$phy/device/driver")")" = "mt76x2e" ] || continue
	p="${phy##*/}"

	for pid in $(ps | awk -v p="$p" \
		'$0 ~ "\\[napi/" p "-" || $0 ~ "\\[mt76-tx " p "\\]" { print $1 }'); do
		taskset -p 2 "$pid" >/dev/null 2>&1
	done

	for dev in /sys/class/net/*; do
		[ "$(readlink -f "$dev/phy80211" 2>/dev/null)" = "$(readlink -f "$phy")" ] || continue
		for q in "$dev"/queues/rx-*/rps_cpus; do
			[ -w "$q" ] && echo 2 > "$q"
		done
	done
done
exit 0
