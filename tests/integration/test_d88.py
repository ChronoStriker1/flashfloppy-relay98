"""D88 images through the whole firmware, in the RAM of the smallest drive:
mounted, the head moved over their tracks, and refused when damaged. Offsets
are those of the format: write protection at 1Ah, media type at 1Bh, length at
1Ch, track offsets from 20h, the first track at 2B0h."""

import struct
import unittest

import ffemu_run as fr


def d88(tracks, media=0x20, protect=0):
    """An image of @tracks: each (sectors, N, FM)."""
    table, data = [], b""
    for t, (nr, n, fm) in enumerate(tracks):
        table.append(0x2b0 + len(data))
        for r in range(nr):
            data += struct.pack("<BBBBHBBB5xH", t // 2, t % 2, r + 1, n, nr,
                                0x40 if fm else 0, 0, 0, 128 << n)
            data += bytes([t]) * (128 << n)
    head = bytes(0x1a) + bytes([protect, media])
    head += struct.pack("<I", 0x2b0 + len(data))
    head += b"".join(struct.pack("<I", o) for o in table)
    return head.ljust(0x2b0, b"\0") + data


DISK = [(26, 0, True), (26, 1, False)] + [(8, 3, False)] * 152
STEPS = ["key step", "sleep 200"] * 6


class D88(fr.Case, unittest.TestCase):

    def run_image(self, data, commands):
        r = fr.run("ffemu", commands, files={"T.D88": data},
                   settings=["display = hd44780-20x4"],
                   flash=["display-type = lcd-20x04"])
        self.assertEqual(r.returncode, 0, r.report())
        for w in r.waits():
            self.assertTrue(w[2], r.report())
        return r

    def test_mount(self):
        r = self.run_image(d88(DISK), [
            "wait 10000 log Name: 'T' Type: d88", "sleep 500"] + STEPS
            + ["status", "log"])
        self.assertIn("drive: cyl 6, side 0, selected, floppy T.d88",
                      r.stdout, r.report())
        self.assertIn("AT32F415", r.stdout, r.report())
        self.assertNotIn("Image is R/O", r.stdout + r.stderr, r.report())

    def test_protected(self):
        self.run_image(d88(DISK, protect=0x10), [
            "wait 10000 log Name: 'T' Type: d88",
            "wait 5000 log Image is R/O"])

    def test_no_tracks(self):
        self.run_image(d88([]), ["wait 10000 display E31 Bad image"])


if __name__ == "__main__":
    unittest.main()
