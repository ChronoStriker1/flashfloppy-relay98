#!/bin/bash
set -e -o pipefail
root=$(cd "$(dirname "$(readlink -f "$0")")/.." && pwd); cd "$root"
export PYTHONDONTWRITEBYTECODE=1
echo "=== Checksums of the release files"
(cd release/r98-1 && sha256sum -c SHA256SUMS)
echo "=== The safe disks are those tested on the machine"
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
python3 scripts/safe_disk.py "$T" > /dev/null
cp release/r98-1/stick/FF.CFG "$T/"
(cd "$T" && sha256sum -c "$root/release/r98-1/stick/SHA256SUMS")
cmp "$T/IMG.CFG" release/r98-1/stick/IMG.CFG
cmp "$T/INIT_A.CFG" release/r98-1/stick/INIT_A.CFG
echo "=== The release files pass the updater's own rules"
python3 tools/bootcheck.py release/r98-1/*.upd
echo "=== v3.42's update code on the release files"
tools/updater/run.sh
echo "=== v3.42's image code on the safe disk"
tools/img342/run.sh
echo "=== r98-1 behind a model of the PC-98 BIOS"
tools/pc98sim/run.sh
echo "=== The same with errors on the way in and out"
tools/pc98sim/run.sh --arrive e0 --leave 60 | tail -1
tools/pc98sim/run.sh --arrive 60 --leave e0 | tail -1
tools/pc98sim/run.sh --arrive 90 --leave 90 | tail -1
echo "=== Links in the documents"
python3 tools/check_docs.py
echo "All checks passed"
