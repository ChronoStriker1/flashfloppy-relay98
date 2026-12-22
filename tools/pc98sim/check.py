import argparse
import sys
import tempfile
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts"))

import rate_disk
import safe_disk
from bios import DOUBLE, HIGH, NO_MARKS, Bios, Emulator
from host import DirectAccess, DriveError

RELEASE = ROOT / "release/r98-1"
SAFE, TEST, UPLOAD = "00SAFE.r300.img", "01TEST.HDM", "02UPLOAD.HDM"
RATES = {300: DOUBLE, 500: HIGH}


def expect(what, got, wanted):
    if got != wanted:
        if isinstance(got, bytes):
            got, wanted = got[:32], wanted[:32]
        raise SystemExit("FAILED: %s: %r, not %r" % (what, got, wanted))


def test_image():
    out = bytearray(b"An ordinary disk that boots nothing.".ljust(
        rate_disk.HDM_SIZE, b"\0"))
    for sector in range(1, len(out) // 1024):
        out[sector * 1024:sector * 1024 + 16] = b"SECTOR %-9d" % sector
    return bytes(out)


def upload_image():
    head = bytes((i * 7 + (i >> 8)) & 255 for i in range(10000))
    return head.ljust(rate_disk.HDM_SIZE, b"\0")


def hdm_sectors(bios, image):
    for cylinder, head, sector in ((0, 0, 1), (0, 1, 8), (40, 1, 5),
                                   (76, 1, 8)):
        at = (cylinder * 16 + head * 8 + sector - 1) * 1024
        code, data = bios.read(cylinder, head, sector, 1024)
        expect("cylinder %d head %d sector %d" % (cylinder, head, sector),
               (code, data), (0, image[at:at + 1024]))


def safe(bios, image):
    expect("the marker", bios.read(1, 0, 1, 1024), (0, image[:1024]))
    for density in (HIGH, DOUBLE):
        expect("cylinder 0, " + density, bios.read_id(0, 0, density),
               NO_MARKS)


def rates(bios, image):
    at = (70 - 1) * rate_disk.CYL_SIZE
    for area in rate_disk.AREAS:
        for cylinder in range(area.first, area.last + 1):
            for head in range(2):
                size = area.secs * area.bps
                for density in (HIGH, DOUBLE):
                    good = RATES.get(area.rate) == density
                    expect("cylinder %d head %d, %s" % (
                        cylinder, head, density),
                        bios.read(cylinder, head, area.id, area.bps,
                                  area.secs, density),
                        (0, image[at:at + size]) if good
                        else (NO_MARKS, b""))
                at += size
    expect("the size of the image", at, len(image))


def run(program, stick, options):
    files = {p.name: p.read_bytes() for p in Path(stick).iterdir()}
    emulator = Emulator(program, stick)
    bios = Bios(emulator, options.arrive, options.leave, options.verbose)
    drive = DirectAccess(bios)
    bios.sleep(6)

    safe(bios, files[SAFE])
    print("1. the safe disk is in the drive, and cylinder 0 has no sectors")
    rates(bios, files[SAFE])
    print("2. every data rate reads in its own mode only")
    status = drive.status()
    print("3. firmware %(version)s, state %(state)02Xh, "
          "%(ram_kb)d kB of RAM" % status)
    expect("the version", status["version"], "r98-1")
    drive.leave()
    entries = drive.list()
    drive.leave()
    expect("the list", {n: size for n, (_, size) in entries.items()
                        if n != "IMAGE_A.CFG"},
           {n: len(data) for n, data in files.items()})
    print("4. the list has every file with its size")
    drive.select("/" + TEST)
    drive.leave()
    hdm_sectors(bios, files[TEST])
    drive.select("/" + SAFE)
    drive.leave()
    safe(bios, files[SAFE])
    print("5. selecting an image and going back works")
    drive.eject()
    drive.leave(0, (NO_MARKS,))
    drive.leave(1, (NO_MARKS,))
    drive.insert()
    drive.leave()
    safe(bios, files[SAFE])
    print("6. an ejected drive is ready and blank, and insert brings the "
          "image back")
    image = upload_image()
    drive.upload("/" + UPLOAD, image)
    expect("the checksum of the new file",
           drive.checksum("/" + UPLOAD, len(image)), zlib.crc32(image))
    drive.select("/" + UPLOAD)
    drive.leave()
    hdm_sectors(bios, image)
    drive.select("/" + SAFE)
    drive.leave()
    safe(bios, files[SAFE])
    print("7. an uploaded image mounts and reads back")
    written = emulator.close()
    changed = {n: data for n, data in written.items()
               if files.get(n) != data}
    expect("the files changed on the stick", sorted(changed),
           [UPLOAD, "IMAGE_A.CFG"])
    expect("the uploaded file on the stick", changed[UPLOAD], image)
    print("8. nothing else on the stick has changed")


def main():
    parser = argparse.ArgumentParser(
        description="Drive r98-1 in the emulator as a PC-98 would, through a "
        "model of its floppy BIOS.")
    parser.add_argument("program", help="the emulator built by run.sh")
    parser.add_argument("--arrive", type=lambda s: int(s, 16),
                        help="an error code, in hex, to give once on every "
                        "seek to cylinder 255")
    parser.add_argument("--leave", type=lambda s: int(s, 16),
                        help="the same on every seek away from it")
    parser.add_argument("--verbose", action="store_true",
                        help="print every BIOS call")
    options = parser.parse_args()
    with tempfile.TemporaryDirectory() as stick:
        files = safe_disk.files()
        files[TEST] = test_image()
        files["FF.CFG"] = (RELEASE / "stick/FF.CFG").read_bytes()
        for name, data in files.items():
            (Path(stick) / name).write_bytes(data)
        try:
            run(options.program, stick, options)
        except DriveError as error:
            raise SystemExit("FAILED: %s" % error)


if __name__ == "__main__":
    main()
