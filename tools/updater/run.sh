#!/bin/bash
set -e
here=$(dirname "$(readlink -f "$0")"); root=$here/../..; release=$root/release/r98-1
stock=c6310b803b017c675d2154c3d3c09e6e9b993177
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
stock_file() { git -C "$root" show "$stock:$1"; }
for f in ff.c ff.h ffconf.h ffunicode.c diskio.h; do stock_file src/fatfs/$f > "$T/$f"; done
stock_file src/crc.c > "$T/crc.c"
stock_file src/fs.c | sed -n '/^static BYTE mask_mode/,/^#if !defined(BOOTLOADER)/p' | sed '$d' > "$T/fs_part.c"
stock_file src/fw_update.c > "$T/all.c"
{ sed -n '/^\/\* Main bootloader/,/^#define FILE_PATTERN/p' "$T/all.c"
  echo 'static uint8_t buf[2048];'
  sed -n '/^\/\* Shared state\./,/^} fail_code;/p' "$T/all.c"
  sed -n '/^static void erase_old_firmware/,/^}/p' "$T/all.c"
  sed -n '/^static enum fail_code find_update_file/,/^static void display_setting/p' "$T/all.c" | sed '$d'; } | sed 's/(void \*)p,/(void *)(uintptr_t)p,/' > "$T/updater_part.c"
cp "$here"/{shim.h,host.c} "$T/"
(cd "$T" && gcc -O1 -g -w -funsigned-char -include shim.h -I. host.c ff.c ffunicode.c crc.c -o updater)
mkdir "$T/safe" "$T/other"
python3 "$root/scripts/safe_disk.py" "$T/safe" > /dev/null
cp "$release/flashfloppy-r98-1.upd" "$T/other/flashfloppy-3.44.upd"
cp "$release/FF_Gotek-r98-1.upd" "$T/other/FF_Gotek-3.44.upd"
echo AppleDouble > "$T/ad"
stick() {
  rm -f "$T/s.img"; truncate -s 64M "$T/s.img"; mkfs.vfat -F 32 -s 1 "$T/s.img" > /dev/null
  mcopy -i "$T/s.img" "$T"/safe/* "$release/stick/FF.CFG" ::/
  for f; do mcopy -i "$T/s.img" "$f" ::/; mcopy -i "$T/s.img" "$T/ad" "::/._$(basename "$f")"; done
}
bad=0
check() {
  echo "== $1"; mdir -b -i "$T/s.img" ::/ | grep -i '\.upd$' | sed 's/^/  stick: /' || true
  ok=1; rc=0
  "$T/updater" "$T/s.img" "$T/flash" > "$T/log" || rc=$?
  cat "$T/log"
  if [ "$rc" -ne 0 ]; then
    echo "  updater exited $rc"
    ok=0
  elif [ "$2" = - ]; then
    grep -q '\[E' "$T/log" && ok=0
    cmp -s -n "$(stat -c %s "$3")" "$3" "$T/flash" || ok=0
  else
    grep -q "\[E$2\]" "$T/log" || ok=0
    grep -q 'pages erased: 0' "$T/log" || ok=0
    tr -d '\245' < "$T/flash" | cmp -s - /dev/null || ok=0
  fi
  if [ $ok = 1 ]; then echo "  PASS"; else echo "  FAIL"; bad=1; fi
}
stick "$release/flashfloppy-r98-1.upd" "$release/FF_Gotek-3.42.upd"
check "r98-1 beside official 3.42 installs r98-1" - "$release/FF_Gotek-r98-1.upd"
mdel -i "$T/s.img" ::/flashfloppy-r98-1.upd
check "with r98-1 deleted from that stick, 3.42 is installed" - "$release/FF_Gotek-3.42.upd"
stick "$release/flashfloppy-r98-1.upd" "$release/FF_Gotek-3.42.upd" "$T"/other/*
check "another version left on the stick stops the update" 02
mdel -i "$T/s.img" ::/flashfloppy-r98-1.upd
check "with r98-1 deleted, the other version is installed, not 3.42" - "$T/other/FF_Gotek-3.44.upd"
mdel -i "$T/s.img" ::/flashfloppy-3.44.upd
check "two FF_Gotek files and nothing else stop the update" 02
stick
check "no update file" 01
exit $bad
