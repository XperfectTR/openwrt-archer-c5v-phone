#!/usr/bin/env bash
set -euo pipefail

project=$(cd -- "$(dirname -- "$0")/.." && pwd)
cd "$project/.."
if (( EUID == 0 )); then
    echo 'Run the OpenWrt build as an ordinary user.' >&2
    exit 1
fi

log_dir=$(mktemp -d "${TMPDIR:-/tmp}/archer-c5v-build.XXXXXXXX")
printf 'Build logs: %s\n' "$log_dir"

if [[ -f .config ]]; then
    cp .config "$log_dir/config.before"
fi
if [[ -f feeds.conf ]]; then
    cp feeds.conf "$log_dir/feeds.conf.before"
fi

cp "$project/configs/feeds.conf" feeds.conf
./scripts/feeds update -a 2>&1 | tee "$log_dir/feeds-update.log"
while read -r _ feed source; do
    expected=${source##*^}
    if [[ $(git -C "feeds/$feed" rev-parse HEAD) != "$expected" ]]; then
        printf 'Feed %s is not at %s\n' "$feed" "$expected" >&2
        exit 1
    fi
done < feeds.conf
./scripts/feeds install -a 2>&1 | tee "$log_dir/feeds-install.log"

cp "$project/configs/firmware.config" .config
make defconfig 2>&1 | tee "$log_dir/defconfig.log"
cp .config "$log_dir/config.build"
make download -j8 2>&1 | tee "$log_dir/download.log"
make -j"${JOBS:-8}" V=s 2>&1 | tee "$log_dir/build.log"
