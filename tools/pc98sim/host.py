import struct
import zlib

SIGNATURE = b"HxCFEDA\0"
CYLINDER, SECTOR_SIZE, WINDOW = 255, 512, 4096
LIST, CRC, SELECT, EJECT, INSERT = 0x82, 0x84, 0x85, 0x86, 0x87
CREATE, WRITE, COMMIT = 0x89, 0x8a, 0x8b
CRC_RANGE, COPIES = 131072, 32
NOT_READY = 0x60


class DriveError(Exception):
    pass


class DirectAccess:
    def __init__(self, bios, patience=20):
        self.bios = bios
        self.patience = patience
        self.tag = 0

    def read(self, sector=0, count=1):
        deadline = self.bios.now() + self.patience
        while True:
            code, data = self.bios.read(CYLINDER, 0, sector, SECTOR_SIZE,
                                        count)
            if not code:
                return data
            if self.bios.now() > deadline:
                raise DriveError("Cylinder 255 gave %02Xh" % code)
            self.bios.sleep(.1)

    def status(self):
        data = self.read()
        if data[:8] != SIGNATURE:
            raise DriveError("This is not a FlashFloppy drive")
        if data[64:68] != b"FFX1":
            raise DriveError("This firmware has no extended commands")
        return {
            "version": data[96:112].split(b"\0")[0].decode(),
            "capabilities": int.from_bytes(data[70:72], "little"),
            "state": data[72], "mcu": data[74],
            "ram_kb": int.from_bytes(data[94:96], "little")}

    def command(self, number, path="", a0=0, a1=0, a2=0, flags=0):
        self.read()
        self.tag = self.tag % 65535 + 1
        sector = SIGNATURE + struct.pack(
            "<BBHIII", number, flags, self.tag, a0, a1, a2)
        sector += path.encode("cp437") + b"\0"
        code = self.bios.write(CYLINDER, 0, 0, SECTOR_SIZE,
                               sector.ljust(SECTOR_SIZE, b"\0"))
        if code:
            raise DriveError("Command %02Xh got %02Xh" % (number, code))
        deadline = self.bios.now() + self.patience
        while True:
            status = self.read()
            if struct.unpack_from("<BxH", status, 76) == (number, self.tag):
                break
            if self.bios.now() > deadline:
                raise DriveError("Command %02Xh was not answered" % number)
            self.bios.sleep(.1)
        if status[77]:
            raise DriveError("Command %02Xh %s returned %02Xh" % (
                number, path, status[77]))
        return struct.unpack_from("<III", status, 80)

    def list(self, folder="/"):
        entries, first = {}, 0
        while True:
            size, crc, first = self.command(LIST, folder, a0=first)
            window = self.read(1, 8)[:size]
            if zlib.crc32(window) != crc:
                raise DriveError("The list does not match its checksum")
            at = 0
            while at < size:
                length, attributes, _, bytes_ = struct.unpack_from(
                    "<HBBI", window.ljust(WINDOW + 8, b"\0"), at)
                if not length:
                    break
                name = window[at + 8:at + length].split(b"\0")[0]
                entries[name.decode("cp437")] = attributes, bytes_
                at += length
            if not first:
                return entries

    def checksum(self, path, size):
        value = 0
        for at in range(0, size, CRC_RANGE):
            _, _, value = self.command(
                CRC, path, a0=at, a1=min(CRC_RANGE, size - at), a2=value)
        return value

    def select(self, path):
        self.command(SELECT, path)

    def eject(self):
        self.command(EJECT)

    def insert(self):
        self.command(INSERT)

    def upload(self, path, data):
        self.command(CREATE, a0=len(data))
        at = 0
        while at < len(data):
            window = data[at:at + WINDOW]
            copies = 1
            while (copies < COPIES and len(window) == WINDOW
                   and data[at + copies * WINDOW:][:WINDOW] == window):
                copies += 1
            code = self.bios.write(CYLINDER, 0, 1, SECTOR_SIZE,
                                   window.ljust(WINDOW, b"\0"))
            if code:
                raise DriveError("The window got %02Xh" % code)
            self.command(WRITE, a0=at, a1=len(window), a2=zlib.crc32(window),
                         flags=copies - 1)
            at += copies * len(window)
        if self.checksum("", len(data)) != zlib.crc32(data):
            raise DriveError("The upload does not match its checksum")
        self.command(COMMIT, path, a0=len(data))

    def leave(self, cylinder=1, wanted=(0,)):
        deadline = self.bios.now() + 5
        while True:
            code, data = self.bios.read(cylinder, 0, 1, 1024)
            if code in wanted:
                return data
            if self.bios.now() > deadline:
                raise DriveError("Cylinder %d gave %02Xh after leaving" % (
                    cylinder, code))
            self.bios.sleep(.1)
