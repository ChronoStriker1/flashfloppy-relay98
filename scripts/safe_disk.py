import argparse
import os

import rate_disk

MARKER = (b"Relay98 safe startup disk. Cylinder 0 has no sectors, "
          b"so the PC-98 BIOS starts the CF card.\r\n").ljust(1024, b"\x1a")
CYLS = 77
BLANK_SIZE = (CYLS - 1) * rate_disk.CYL_SIZE
BLANK_CFG = "\r\n".join([
    "[blank::%d]" % BLANK_SIZE, "cyls = %d" % CYLS, "heads = 2", "secs = 8",
    "bps = 1024", "gap3 = 116", "rate = 500", "rpm = 360", "tracks = 0",
    "  secs = 0", "  iam = no"]) + "\r\n"


def files():
    blank = MARKER.ljust(BLANK_SIZE, b"\0")
    rates, rates_cfg, _ = rate_disk.make(
        bytes(rate_disk.CYL_SIZE) + blank, blank_first=True)
    return {
        "00SAFE.blank.img": blank,
        "00SAFE.r300.img": rates,
        "IMG.CFG": (BLANK_CFG + rates_cfg).encode(),
        "INIT_A.CFG": b"00SAFE.r300.img",
    }


def main():
    parser = argparse.ArgumentParser(
        description="Make the startup disks that no PC-98 can boot from, and "
        "the IMG.CFG and INIT_A.CFG that go with them.")
    parser.add_argument("folder", help="an existing folder")
    args = parser.parse_args()
    for name, data in files().items():
        with open(os.path.join(args.folder, name), "wb") as f:
            f.write(data)
        print("%s: %d bytes" % (name, len(data)))


if __name__ == "__main__":
    main()
