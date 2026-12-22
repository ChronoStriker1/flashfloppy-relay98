import os
import re
import shutil
import subprocess
import tempfile
from pathlib import Path

NOT_READY, TIMEOUT, NO_SECTOR, NO_MARKS = 0x60, 0x90, 0xc0, 0xe0
HIGH, DOUBLE = "2HD", "2DD"
CELL_TICKS = {HIGH: 72, DOUBLE: 120}


class Emulator:
    def __init__(self, program, stick):
        self.folder = Path(tempfile.mkdtemp())
        config = self.folder / "config/ffemu-shugart"
        config.mkdir(parents=True)
        (config / "ffemurc").write_text("display = ssd1306-128x32\n")
        shutil.copytree(stick, self.folder / "drive")
        env = dict(os.environ, XDG_CONFIG_HOME=str(self.folder / "config"),
                   XDG_STATE_HOME=str(self.folder / "state"),
                   FFEMU_CLOCK="virtual")
        self.errors = open(self.folder / "errors", "w")
        self.process = subprocess.Popen(
            [program, str(self.folder / "drive")], stdin=subprocess.PIPE,
            stdout=subprocess.PIPE, stderr=self.errors, env=env, text=True,
            bufsize=1)
        self.now = 0.0

    def send(self, *lines):
        self.process.stdin.write("".join(line + "\n" for line in lines))
        self.process.stdin.flush()

    def ask(self, line, start):
        self.send(line)
        while answer := self.process.stdout.readline():
            if answer.startswith(start):
                return answer.rstrip("\n")
        raise RuntimeError("The emulator ended:\n"
                           + (self.folder / "errors").read_text()[-2000:])

    def sleep(self, seconds):
        self.send("sleep %d" % max(1, round(seconds * 1000)))
        self.now += seconds

    def close(self):
        self.sleep(2)
        self.send("key quit")
        self.process.wait(20)
        self.errors.close()
        written = self.folder / "state/ffemu-shugart/drive"
        files = {str(p.relative_to(written)): p.read_bytes()
                 for p in written.rglob("*") if p.is_file()}
        shutil.rmtree(self.folder)
        return files


class Bios:
    def __init__(self, emulator, arrive=None, leave=None, verbose=False):
        self.emulator = emulator
        self.arrive, self.leave, self.verbose = arrive, leave, verbose
        self.cylinder, self.side, self.inward = 0, 0, True

    def sleep(self, seconds):
        self.emulator.sleep(seconds)

    def now(self):
        return self.emulator.now

    def read(self, cylinder, head, sector, size, count=1, density=HIGH):
        return self.call("read", cylinder, head, density,
                         lambda: self.read_sectors(sector, size, count,
                                                   density))

    def write(self, cylinder, head, sector, size, data, density=HIGH):
        return self.call("write", cylinder, head, density,
                         lambda: self.write_sectors(sector, size, data,
                                                    density))[0]

    def read_id(self, cylinder, head=0, density=HIGH):
        return self.call("read ID", cylinder, head, density,
                         lambda: self.read_mark(density))[0]

    def call(self, name, cylinder, head, density, transfer):
        injected = None
        if (self.cylinder == 255) != (cylinder == 255):
            injected = self.arrive if cylinder == 255 else self.leave
        if not self.ready():
            self.sleep(.005)
            code, data = NOT_READY, b""
        else:
            self.seek(cylinder)
            if head != self.side:
                self.emulator.send("key side")
                self.side = head
            if injected:
                self.sleep(.3)
                code, data = injected, b""
            else:
                code, data = transfer()
        if self.verbose:
            print("    %8.3f  %s %s cylinder %d head %d: %02Xh" % (
                self.now(), density, name, cylinder, head, code))
        return code, data

    def ready(self):
        return "floppy none" not in self.emulator.ask("status", "drive:")

    def seek(self, cylinder):
        steps = cylinder - self.cylinder
        if not steps:
            return
        lines = []
        if (steps > 0) != self.inward:
            lines.append("key dir")
            self.inward = steps > 0
        self.emulator.send(*lines + ["key step", "sleep 4"] * abs(steps))
        self.emulator.now += abs(steps) * .004
        self.cylinder = cylinder
        self.sleep(.015)

    def sector(self, action, number, density, data=b""):
        answer = self.emulator.ask(
            "trk %s %d %s" % (action, number, data.hex()), "trk:")
        m = re.match(r"trk: (\w+) ms (\d+)(?: ids (\d+) ticks (\d+) data ?"
                     r"(.*))?", answer)
        self.emulator.now += int(m[2]) / 1000
        self.sleep(.1)
        if m[1] in ("notready", "timeout"):
            return (NOT_READY if m[1] == "notready" else TIMEOUT), b""
        if m[3] == "0" or int(m[4]) != CELL_TICKS[density]:
            return NO_MARKS, b""
        return (0 if m[1] == "ok" else NO_SECTOR), bytes.fromhex(m[5] or "")

    def read_sectors(self, sector, size, count, density):
        out = b""
        for number in range(sector, sector + count):
            code, data = self.sector("read", number, density)
            if not code and len(data) != size:
                code = NO_SECTOR
            if code:
                return code, b""
            out += data
        return 0, out

    def write_sectors(self, sector, size, data, density):
        for at in range(0, len(data), size):
            number = sector + at // size
            code, _ = self.sector("read", number, density)
            if not code:
                code, _ = self.sector("write", number, density,
                                      data[at:at + size])
            if code:
                return code, b""
        return 0, b""

    def read_mark(self, density):
        code, _ = self.sector("read", 1, density)
        return (0 if code == NO_SECTOR else code), b""
