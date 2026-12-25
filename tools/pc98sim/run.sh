#!/bin/bash
set -e
here=$(dirname "$(readlink -f "$0")"); root=$(cd "$here/../.." && pwd)
out=$root/out/tools/pc98sim
stamp="$(git -C "$root" rev-parse r98-1) $(sha256sum "$here/ffemu.patch" | awk '{print $1}')"
if [ ! -x "$out/ffemu-shugart" ] || [ "$(cat "$out/stamp" 2>/dev/null)" != "$stamp" ]; then
  T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
  git -C "$root" archive r98-1 | tar xf - -C "$T"
  (cd "$T" && git apply "$here/ffemu.patch")
  make -C "$T" -j"$(nproc)" ffemu-shugart VER=r98-1 > "$T/log" 2>&1 || { tail -40 "$T/log"; exit 1; }
  mkdir -p "$out"
  cp "$T/out/ffemu/shugart/ffemu-shugart" "$out/"
  printf '%s\n' "$stamp" > "$out/stamp"
fi
export PYTHONDONTWRITEBYTECODE=1
exec python3 "$here/check.py" "$out/ffemu-shugart" "$@"
