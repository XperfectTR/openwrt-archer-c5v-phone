#!/usr/bin/env bash
set -euo pipefail
if (( $# == 0 )); then
    echo "Usage: $0 IMAGE [IMAGE ...]" >&2
    exit 2
fi
for image in "$@"; do
    printf '\n%s\n' "$(realpath -- "$image")"
    stat --format='%s bytes' -- "$image"
    sha256sum -- "$image"
    file -- "$image"
    xxd -l 128 "$image"
    if [[ $(xxd -p -l 4 "$image") == 7f454c46 ]]; then
        readelf -h -l "$image"
    elif [[ $image == *sysupgrade.bin ]]; then
        tar -tf "$image"
    fi
    if command -v binwalk >/dev/null; then
        binwalk "$(realpath -- "$image")"
    fi
done
