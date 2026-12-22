#!/bin/bash
set -e
root=$(cd "$(dirname "$(readlink -f "$0")")/.." && pwd)
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
git -C "$root" archive "${1:-r98-1}" | tar xf - -C "$T"
export SOURCE_DATE_EPOCH=1797953226
make -C "$T" -j"$(nproc)" dist VER=r98-1 > "$T/log" 2>&1 || { tail -40 "$T/log"; exit 1; }
cd "$T/out/flashfloppy-r98-1"
grep 'r98-1\.upd$' "$root/release/r98-1/SHA256SUMS" | sha256sum -c
