"""The Direct Access track of docs/DIRECT_ACCESS.md with the user interface
behind it: what a host's commands make of the image mounted, the drive's
startup state and the display. Numbers here are the document's."""

import struct
import unittest
import zlib

import ffemu_run as fr

HDM = bytes(77 * 2 * 8 * 1024)
FILES = {"A.HDM": HDM, "M.HDM": HDM, "GAMES/B.HDM": HDM, "GAMES/SUB/C.HDM": HDM,
         "NOTES.TXT": b"No image.\n"}
LCD = ["display = hd44780-20x4"]
LCD_FLASH = ["display-type = lcd-20x04", "sort-priority = files"]
LED = ["display = tm1651-3digit"]
OLED = ["display = ssd1306-128x32"]

ENTER = ["key step", "sleep 4"] * 255 + ["sleep 100"]
OUT = ["key dir"] + ["key step", "sleep 4"] * 255 + ["key dir"]
SIG = b"HxCFEDA\0"
READ = ["da read 0"]
MOUNTED = ["wait 10000 log Attr:", "sleep 300"]


def write(sector, data):
    return ["da write %u %s" % (sector, data.hex())]


def stock(cmd, params=b""):
    return write(0, SIG + bytes([cmd]) + params)


LEAVE = stock(2, bytes(2)) + ["sleep 200"]


def ext(cmd, path="", flags=0, a0=0, a1=0, a2=0, tag=1):
    return write(0, SIG + struct.pack("<BBHIII", cmd, flags, tag, a0, a1, a2)
                 + path.encode() + b"\0") + READ


def select(path, flags=0, idle=0):
    return ext(0x85, path, flags, idle)


class Status:
    def __init__(self, line):
        b = bytes.fromhex(line.split(": ")[1])
        assert b[:8] == SIG and b[64:68] == b"FFX1", line
        self.state, self.error = b[72], b[73]
        self.cmd, self.result = b[76], b[77]
        self.idle = struct.unpack_from("<H", b, 92)[0]
        self.slot = struct.unpack_from("<H", b, 34)[0]


class DirectAccess(fr.Case, unittest.TestCase):

    def run_da(self, commands, files=FILES, settings=LCD, flash=LCD_FLASH,
               **kw):
        r = fr.run("ffemu", commands, settings=settings, flash=flash,
                   files=files, **kw)
        self.assertEqual(r.returncode, 0, r.report())
        for w in r.waits():
            self.assertTrue(w[2], "wait %s %s timed out\n%s" % (
                w[0], w[1], r.report()))
        self.assertNotIn("no sector", r.stdout, r.report())
        self.assertNotIn("no answer", r.stdout, r.report())
        return r, [Status(l) for l in r.lines if l.startswith("da read 0: ")]

    def test_select_once(self):
        """An image in a folder, its name in small letters: mounted now, and
        the drive empty at the next power-on."""
        r, st = self.run_da(
            MOUNTED + ENTER + READ + select("/games/sub/c.hdm") + LEAVE
            + ["wait 5000 log 2:F: 'C.HDM' (EJ)", "wait 5000 log Name: 'C'",
               "wait 5000 display C", "status", "key reset",
               "wait 10000 log Name: 'C'", "wait 5000 display Eject Menu"])
        self.assertEqual(r.files["IMAGE_A.CFG"], b"GAMES/SUB/C.HDM\\EJ")
        self.assertEqual((st[0].state, st[0].result), (4, 0))
        self.assertEqual((st[1].state, st[1].result), (0x36, 0))
        self.assertIn("floppy C.hdm", r.stdout, r.report())

    def test_select_keep(self):
        r, _ = self.run_da(
            MOUNTED + ENTER + select("/GAMES/B.HDM", flags=1) + LEAVE
            + ["wait 5000 log Name: 'B'", "sleep 300", "key reset",
               "wait 10000 log Name: 'B'", "sleep 500", "status"])
        self.assertEqual(r.files["IMAGE_A.CFG"], b"GAMES/B.HDM")
        self.assertIn("floppy B.hdm", r.stdout, r.report())

    def test_select_write_protected(self):
        r, _ = self.run_da(
            MOUNTED + ENTER + select("/M.HDM", flags=2) + LEAVE
            + ["wait 5000 log Name: 'M'", "wait 5000 log Image is R/O"])

    def test_select_refused(self):
        """Nothing that the drive's own menu would not offer; the image
        mounted and IMAGE_A.CFG stay."""
        files = dict(FILES, **{"FF/X.HDM": HDM, "__MACOSX/Y.HDM": HDM})
        r, st = self.run_da(
            MOUNTED + ENTER + select("/NONE.HDM") + select("/NODIR/B.HDM")
            + select("/NOTES.TXT") + select("/GAMES") + select("/FF/X.HDM")
            + select("/__MACOSX/Y.HDM") + select("/A.HDM/B.HDM") + LEAVE
            + ["wait 5000 log Name: 'A'"], files=files)
        self.assertEqual([s.result for s in st],
                         [4, 5, 0x43, 0x43, 0x43, 0x43, 0x43])
        self.assertEqual([s.state & 2 for s in st], [0] * 7)

    def test_eject_insert(self):
        """An empty drive that still answers, and starts empty; then the
        same image again, to stay."""
        r, st = self.run_da(
            MOUNTED + ENTER + ext(0x86) + LEAVE
            + ["wait 5000 display Ejected by host", "sleep 5000", "status"]
            + ENTER + READ + ext(0x87, flags=1) + LEAVE
            + ["wait 5000 log Name: 'A'", "sleep 300"])
        self.assertEqual([s.state for s in st], [0x36, 0x25, 0x37])
        self.assertEqual(r.files["IMAGE_A.CFG"], b"")

    def test_eject_unready(self):
        """With the flag for it, the drive goes out as by its buttons, two
        seconds after the head has left."""
        r, st = self.run_da(
            MOUNTED + ENTER + ext(0x86, flags=4) + LEAVE
            + ["wait 5000 display Ejected by host", "sleep 1000", "status",
               "sleep 2000", "status"])
        self.assertEqual(st[0].state & 0x20, 0)
        mounted = [l for l in r.lines if l.startswith("drive: ")]
        self.assertIn("floppy A.hdm", mounted[0])
        self.assertIn("floppy none", mounted[1])

    def test_ejected_by_button(self):
        """An empty drive answers once the head is there, selects, and its
        buttons work as before."""
        r, st = self.run_da(
            MOUNTED + ["key select", "wait 5000 display Eject Menu"]
            + ENTER + READ + LEAVE + ["sleep 3000", "status"]
            + ENTER + select("/M.HDM") + LEAVE
            + ["wait 5000 log Name: 'M'", "sleep 300", "key select",
               "wait 5000 display Eject Menu", "sleep 1000", "status"])
        self.assertEqual(st[0].state, 5)
        mounted = [l for l in r.lines if l.startswith("drive: ")]
        self.assertIn("floppy none", mounted[0])
        self.assertIn("floppy none", mounted[1])

    def test_blank_button(self):
        """A button takes a drive that the host has emptied back."""
        r, st = self.run_da(
            MOUNTED + ENTER + ext(0x86) + LEAVE
            + ["wait 5000 display Ejected by host", "sleep 1000", "key select",
               "wait 5000 log Name: 'A'", "sleep 1000", "status"])
        self.assertIn("floppy A.hdm", r.stdout, r.report())

    def test_bad_image(self):
        """An image that does not mount: the host can come back, see why, and
        select another."""
        files = dict(FILES, **{"BAD.HFE": b"HXCPICFE" + bytes(600)})
        r, st = self.run_da(
            MOUNTED + ENTER + select("/BAD.HFE") + LEAVE
            + ["wait 5000 display E31 Bad image"]
            + ENTER + READ + select("/M.HDM") + LEAVE
            + ["wait 5000 log Name: 'M'", "sleep 300", "status"], files=files)
        self.assertEqual((st[1].state, st[1].error), (0x25, 31))
        self.assertIn("floppy M.hdm", r.stdout, r.report())

    def test_no_images(self):
        """A drive with no image: the first one uploaded."""
        data = bytes(range(256)) * 16
        r, st = self.run_da(
            ["wait 10000 display E34 No images"] + ENTER + READ
            + select("/X.HDM") + ext(0x89, a0=4096)
            + sum((write(1 + i, data[i*512:i*512+512]) for i in range(8)), [])
            + ext(0x8a, a0=0, a1=4096, a2=zlib.crc32(data))
            + ext(0x8b, "/X.HDM", a0=4096) + ext(0x88) + LEAVE
            + ["wait 10000 log Name: 'X'"],
            files={"README.TXT": b"Empty.\n"})
        self.assertEqual((st[0].state, st[0].error), (1, 34))
        self.assertEqual([s.result for s in st[1:]], [0x42, 0, 0, 0, 0])
        self.assertEqual(r.files["X.HDM"], data)
        self.assertNotIn("FFUPLOAD.TMP", r.files)

    def test_upload_moves_slots(self):
        """An upload that sorts before the image mounted, which stays, and
        whose neighbors the buttons still find."""
        data = b"\xe5" * 4096
        up = (ext(0x89, a0=4096)
              + sum((write(1 + i, data[:512]) for i in range(8)), [])
              + ext(0x8a, a0=0, a1=4096, a2=zlib.crc32(data)))
        r, st = self.run_da(
            MOUNTED + ENTER + select("/B.HDM", flags=1) + LEAVE
            + ["wait 5000 log Name: 'B'", "sleep 300"]
            + ENTER + up + ext(0x8b, "/AA.HDM", a0=4096) + LEAVE
            + ["wait 5000 log Current slot: 2/3", "wait 1000 log Name: 'B'",
               "sleep 300", "key right", "wait 9000 log Name: 'C'"],
            files={"A.HDM": HDM, "B.HDM": HDM, "C.HDM": HDM})
        self.assertEqual([s.result for s in st], [0] * 4)
        self.assertEqual(r.files["AA.HDM"], data)

    def test_idle(self):
        """No activity: ejected on its own, though ready."""
        r, st = self.run_da(
            MOUNTED + ENTER + select("/M.HDM", idle=5) + LEAVE
            + ["wait 5000 log Name: 'M'", "sleep 3000", "key side",
               "sleep 4000", "status", "wait 5000 display Ejected by host"]
            + ENTER + READ)
        self.assertIn("floppy M.hdm", r.stdout, r.report())
        self.assertEqual((st[1].state, st[1].idle), (0x25, 0))

    def test_oled(self):
        """Two rows of an OLED, read off the OSD that shows the same: they
        tell the host's doing from the buttons'."""
        r, _ = self.run_da(
            MOUNTED + ["osd"] + ENTER + select("/M.HDM") + LEAVE
            + ["sleep 500", "osd"] + ENTER + ext(0x86) + LEAVE
            + ["sleep 500", "osd", "key select", "sleep 500", "osd",
               "key select", "sleep 500", "osd"],
            settings=OLED, flash=["sort-priority = files"])
        rows = [l[1:-1].strip() for l in r.lines if l.startswith("|")]
        self.assertEqual(rows, [
            "/", "A", "000/002   T:00.0",
            "/", "M", "By host   T:00.0",
            "/", "M", "Ejected by host",
            "/", "M", "001/002   T:00.0",
            "/", "M", "**Eject Menu**"], r.report())

    def test_static(self):
        """With a startup image, a selection lasts until the next power-on or
        rescan."""
        files = dict(FILES, **{
            "FF.CFG": b"image-on-startup = static\n",
            "INIT_A.CFG": b"A.HDM"})
        r, _ = self.run_da(
            MOUNTED + ENTER + select("/M.HDM", flags=1) + LEAVE
            + ["wait 5000 log Name: 'M'", "sleep 300", "key reset",
               "wait 10000 log Name: 'A'", "sleep 300"]
            + LEAVE[:0] + ["sleep 100"], files=files)
        r, _ = self.run_da(
            MOUNTED + ENTER + select("/M.HDM", flags=1) + LEAVE
            + ["wait 5000 log Name: 'M'", "sleep 300"]
            + ENTER + ext(0x88) + LEAVE + ["wait 10000 log Name: 'A'"],
            files=files)

    def test_led_folder(self):
        """A folder on a 7-segment display, whose menu has none."""
        r, _ = self.run_da(
            MOUNTED + ENTER + select("/GAMES/SUB/C.HDM", flags=1) + LEAVE
            + ["wait 5000 log Name: 'C'", "sleep 300", "key reset",
               "wait 10000 log Name: 'C'", "sleep 500", "status"],
            settings=LED, flash=())
        self.assertIn("floppy C.hdm", r.stdout, r.report())

    def test_led_eject(self):
        r, _ = self.run_da(
            MOUNTED + ENTER + ext(0x86) + LEAVE
            + ["wait 5000 display eje", "sleep 1000", "key select",
               "wait 5000 log Name: 'A'"], settings=LED, flash=())

    def test_stock_select(self):
        """The commands of stock FlashFloppy, by slot and by name."""
        r, st = self.run_da(
            MOUNTED + ENTER + stock(4, b"\1\0") + LEAVE
            + ["wait 5000 log Name: 'M'", "sleep 300"]
            + ENTER + stock(10, b"A.HDM\0") + READ + LEAVE
            + ["wait 5000 log Name: 'A'", "sleep 300"])
        self.assertEqual(r.files["IMAGE_A.CFG"], b"A.HDM")
        self.assertEqual(st[0].slot, 1)

    def test_stock_select_ejected(self):
        """They work on an empty drive too, which stock FlashFloppy leaves
        without an answer."""
        r, st = self.run_da(
            MOUNTED + ["key select", "wait 5000 display Eject Menu"]
            + ENTER + stock(10, b"M.HDM\0") + READ + LEAVE
            + ["wait 5000 log Name: 'M'", "sleep 300"]
            + ENTER + ext(0x86) + LEAVE
            + ["wait 5000 display Ejected by host"]
            + ENTER + stock(4, b"\0\0") + LEAVE
            + ["wait 5000 log Name: 'A'", "sleep 300", "status"])
        self.assertEqual(r.files["IMAGE_A.CFG"], b"A.HDM")
        self.assertEqual(st[0].state, 0x27)
        self.assertIn("floppy A.hdm", r.stdout, r.report())

    def test_stock_select_bad(self):
        """A bad image selected by them leaves the host a way back."""
        files = dict(FILES, **{"BAD.HFE": b"HXCPICFE" + bytes(600)})
        self.run_da(
            MOUNTED + ENTER + stock(10, b"BAD.HFE\0") + LEAVE
            + ["wait 5000 display E31 Bad image"]
            + ENTER + stock(10, b"M.HDM\0") + LEAVE
            + ["wait 5000 log Name: 'M'"], files=files)

    def test_steps_out(self):
        """Leaving by step pulses, with nothing asked for."""
        self.run_da(MOUNTED + ENTER + READ + OUT
                    + ["wait 5000 log Name: 'A'", "sleep 300"])

    def test_seek_out_stays_ready(self):
        """The image goes out and back in only once the seek is over: a drive
        that is not ready in mid-seek fails the seek on some hosts."""
        half = ["key step", "sleep 4"] * 100
        r, _ = self.run_da(MOUNTED + ENTER + READ + ["key dir"] + half
                           + ["log", "wait 5000 log Name: 'A'"])
        self.assertEqual(r.stdout.count("Name: 'A' Type"), 1, r.report())

    def test_rate(self):
        r, st = self.run_da(
            MOUNTED + ENTER + READ + select("/M.HDM") + LEAVE
            + ["wait 5000 log Name: 'M'"],
            flash=LCD_FLASH + ["da-rate = 500"])
        self.assertEqual(st[1].result, 0)

    def test_indexed(self):
        """No paths where slots are numbered files."""
        r, st = self.run_da(
            MOUNTED + ENTER + READ + select("/DSKA0000.HDM"),
            files={"DSKA0000.HDM": HDM,
                   "FF.CFG": b"nav-mode = indexed\n"})
        self.assertEqual(st[0].state, 0)
        self.assertEqual(st[1].result, 0x42)


if __name__ == "__main__":
    unittest.main()
