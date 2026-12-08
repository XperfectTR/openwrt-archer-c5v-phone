#!/usr/bin/env bash
set -euo pipefail
if (( $# < 4 || $# > 5 )) || [[ ${5:-} != "" && ${5:-} != --whole-nand ]]; then
    echo "Usage: $0 INITRAMFS BOARD_DTB KERNEL_CONFIG OUTPUT [--whole-nand]" >&2
    exit 2
fi

image=$1
dtb=$2
config=$3
output=$4
grep -Fxq '# CONFIG_MTD_PARTITIONED_MASTER is not set' "$config"
grep -Fxq 'CONFIG_MIPS_RAW_APPENDED_DTB=y' "$config"
[[ $(fdtget -t s "$dtb" / compatible) == 'tplink,archer-c5v econet,en751221' ]]
dtb_size=$(stat -c %s -- "$dtb")
image_size=$(stat -c %s -- "$image")
(( image_size > dtb_size ))
tail -c "$dtb_size" -- "$image" | cmp - "$dtb"

scratch=$(mktemp -d)
trap 'rm -f "$scratch/board.dtb"; rmdir "$scratch"' EXIT
recovery_dtb=$scratch/board.dtb
cp -- "$dtb" "$recovery_dtb"

nand=/spi_controller@1fa10000/nand@0
partitions=$nand/partitions
fdtput -d "$recovery_dtb" /chosen bootargs
for property in econet,bmt mediatek,bmt-v2 mediatek,nmbm mediatek,bbt; do
    if fdtget "$recovery_dtb" "$nand" "$property" >/dev/null 2>&1; then
        fdtput -d "$recovery_dtb" "$nand" "$property"
    fi
done

nodes=$(fdtget -l "$recovery_dtb" "$partitions")
while IFS= read -r node; do
    partition=$partitions/$node
    fdtput "$recovery_dtb" "$partition" read-only
    case "$(fdtget -t s "$recovery_dtb" "$partition" label)" in
        ubi|data) fdtput -t s "$recovery_dtb" "$partition" label stock-slots ;;
    esac
done <<< "$nodes"

if [[ ${5:-} == --whole-nand ]]; then
    whole=$partitions/backup@0
    fdtput -c "$recovery_dtb" "$whole"
    fdtput -t x "$recovery_dtb" "$whole" reg 0 8000000
    fdtput -t s "$recovery_dtb" "$whole" label nand-backup
    fdtput "$recovery_dtb" "$whole" read-only
fi

set -C
{
    head -c "$((image_size - dtb_size))" -- "$image"
    cat -- "$recovery_dtb"
} > "$output"
