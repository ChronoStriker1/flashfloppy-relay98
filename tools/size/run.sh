#!/bin/bash
set -e
here=$(dirname "$(readlink -f "$0")"); root=$(cd "$here/../.." && pwd)
export PYTHONDONTWRITEBYTECODE=1
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
git -C "$root" archive "${1:-r98-1}" | tar xf - -C "$T"
make -C "$T" -j"$(nproc)" prod-stm32f105 VER=r98-1 > "$T/log" 2>&1 || { tail -40 "$T/log"; exit 1; }
cd "$T/out/stm32f105/prod/shugart"
arm-none-eabi-size -A target.elf
arm-none-eabi-objdump -d target.elf > "$T/dis"
echo "Flash by source file, the largest 25:"
find . -name '*.o' ! -name build.o -exec arm-none-eabi-size {} + | awk 'NR > 1 && $6 != "(TOTALS)" { print $1 + $2, $6 }' | sort -rn | head -25
echo "Worst-case use of the main stack in bytes:"
python3 "$here/stack.py" "$T/dis" "$here/edges.py" | grep -E '^(mounted|empty|menus)'
