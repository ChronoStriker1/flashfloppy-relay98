#!/bin/bash
set -e
here=$(dirname "$(readlink -f "$0")"); root=$(cd "$here/../.." && pwd)
out=$root/out/tools/pc98sim
if [ ! -x "$out/ffemu-shugart" ]; then
  T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
  git -C "$root" archive r98-1 | tar xf - -C "$T"
  (cd "$T" && git apply "$here/ffemu.patch")
  make -C "$T" -j"$(nproc)" ffemu-shugart VER=r98-1 > "$T/log" 2>&1 || { tail -40 "$T/log"; exit 1; }
  mkdir -p "$out"
  cp "$T/out/ffemu/shugart/ffemu-shugart" "$out/"
fi
export PYTHONDONTWRITEBYTECODE=1
exec python3 "$here/check.py" "$out/ffemu-shugart" "$@"
