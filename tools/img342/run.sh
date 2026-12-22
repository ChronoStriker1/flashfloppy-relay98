#!/bin/bash
set -e
here=$(dirname "$(readlink -f "$0")"); root=$here/../..
stock=c6310b803b017c675d2154c3d3c09e6e9b993177
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
git -C "$root" ls-files -c -o --exclude-standard | tar cf - -C "$root" -T - | tar xf - -C "$T"
git -C "$root" show $stock:src/image/img.c > "$T/img342"
git -C "$root" show $stock:src/config.c > "$T/config342"
python3 -I "$here/port.py" "$T" "$T/img342" "$T/config342"
make -C "$T/tests" out= -j"$(nproc)" T=imgcfg_rates run > "$T/log" 2>&1 || { cat "$T/log"; exit 1; }
mkdir "$T/safe"
python3 "$root/scripts/safe_disk.py" "$T/safe" > /dev/null
rm "$T/safe/00SAFE.blank.img" "$T/safe/INIT_A.CFG"
sed -i '/^\[r300/,$!d' "$T/safe/IMG.CFG"
RATE_DIR=$T/safe "$T/out/tests/unit/shugart/fftest-shugart" -v imgcfg_rates imgcfg_blank_cylinder rate_disk_files
