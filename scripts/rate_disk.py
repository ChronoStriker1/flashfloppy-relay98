# rate_disk.py
#
# Make a PC-98 2HD image into a disk that also tests data rates. Cylinders 0
# to 69 stay as they are. The last ones are laid out as double density media
# and as the Direct Access track, at several rates, by an IMG.CFG section that
# stock FlashFloppy understands.
#
# Usage: rate_disk.py <image.hdm> <folder>
#
# This is free and unencumbered software released into the public domain.
# See the file COPYING for more details, or visit <http://unlicense.org>.

import os
import sys
from collections import namedtuple

HDM_SIZE = 77 * 2 * 8 * 1024
TAG = "r300"

Area = namedtuple("Area", "first last secs bps id gap3 rate rpm stands_for")

AREAS = [
    Area(70, 71, 8, 512, 1, 57, 300, 360, "640 kB disk"),
    Area(72, 72, 9, 512, 0, 84, 300, 360, "Direct Access, da-rate = 300"),
    Area(73, 73, 9, 512, 0, 84, 500, 600, "Direct Access, da-rate = 500"),
    Area(74, 74, 9, 512, 0, 84, 250, 300, "Direct Access, stock"),
    Area(75, 76, 8, 1024, 1, 116, 500, 360, "1.2 MB disk"),
]


def sector(cyl, head, number, size, rate, rpm):
    label = "CYL %02d HEAD %d SECTOR %d RATE %d RPM %d" % (
        cyl, head, number, rate, rpm)
    fill = bytes((i + cyl + head * 16 + number * 32) & 255
                 for i in range(size - 64))
    return label.ljust(62).encode() + b"\r\n" + fill


def make(hdm):
    if len(hdm) != HDM_SIZE:
        raise ValueError("Not a %d-byte image" % HDM_SIZE)
    if any(hdm[70 * 2 * 8 * 1024:]):
        raise ValueError("Cylinders 70 to 76 are in use")
    image = bytearray(hdm[:70 * 2 * 8 * 1024])
    offsets = []
    for a in AREAS:
        for cyl in range(a.first, a.last + 1):
            for head in range(2):
                offsets.append((cyl, head, len(image)))
                for number in range(a.id, a.id + a.secs):
                    image += sector(cyl, head, number, a.bps, a.rate, a.rpm)
    lines = ["[%s::%d]" % (TAG, len(image)), "cyls = 77", "heads = 2",
             "secs = 8", "bps = 1024", "gap3 = 116", "rate = 500",
             "rpm = 360"]
    for a in AREAS:
        lines += ["tracks = %d-%d" % (a.first, a.last)]
        lines += ["  %s = %d" % (option, getattr(a, option)) for option in
                  ("secs", "bps", "id", "gap3", "rate", "rpm")]
    return bytes(image), "\r\n".join(lines) + "\r\n", offsets


def main(argv):
    if len(argv) != 3:
        print("Usage: %s <image.hdm> <folder>" % argv[0])
        return 1
    with open(argv[1], "rb") as f:
        image, config, offsets = make(f.read())
    name = "%s.%s.img" % (
        os.path.splitext(os.path.basename(argv[1]))[0], TAG)
    with open(os.path.join(argv[2], name), "wb") as f:
        f.write(image)
    with open(os.path.join(argv[2], "IMG.CFG"), "wb") as f:
        f.write(config.encode())
    print("%s: %d bytes" % (name, len(image)))
    where = {(cyl, head): off for cyl, head, off in offsets}
    for a in AREAS:
        for cyl in range(a.first, a.last + 1):
            print("cyl %d  %d x %4d  sectors %d-%d  %3d kbit/s  %d RPM  "
                  "head 0 at %7d  head 1 at %7d  %s" % (
                      cyl, a.secs, a.bps, a.id, a.id + a.secs - 1, a.rate,
                      a.rpm, where[cyl, 0], where[cyl, 1], a.stands_for))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
