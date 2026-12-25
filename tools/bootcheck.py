import sys, struct, fnmatch, os
START, END, PAGE = 0x08008000, 0x08020000, 2048
def crc(b, c=0xffff):
    for x in b:
        c ^= x << 8
        for _ in range(8):
            c = ((c << 1) ^ 0x1021 if c & 0x8000 else c << 1) & 0xffff
    return c
def program(d, off, sz):
    if sz < 1024 or sz > END - PAGE - START or sz & 3: return "E03 size %d" % sz
    img = d[off:off+sz]
    if img[-4:-2] != b"FY": return "E03 signature"
    if crc(img): return "E04"
    sp, pc = struct.unpack_from("<II", img)
    return "OK: %d bytes, %d spare, sp %08x, entry %08x" % (sz, END-PAGE-START-sz, sp, pc)
def check(name, d):
    n = os.path.basename(name).lower()
    if not (fnmatch.fnmatch(n, "flashfloppy-*.upd") or fnmatch.fnmatch(n, "ff_gotek*.upd")): return "E01"
    if d[-4:-2] == b"FY": return program(d, 0, len(d))
    if d[-4:-2] != b"FF": return "E03 footer"
    sig, off, nr = struct.unpack_from("<4sII", d)
    if sig != b"FFUP": return "E03 header"
    if crc(d[:off + nr*12 + 4]): return "E04 header"
    for i in range(nr):
        model, o, l = struct.unpack_from("<B3xII", d, off + i*12)
        if model == 1: return program(d, o, l)
    return "E03 no entry"
for p in sys.argv[1:]:
    d = open(p, "rb").read()
    print(check(p, d), os.path.basename(p))
d = bytearray(open(sys.argv[1], "rb").read())
if len(d) > 5000:
    d[5000] ^= 1
    print(check(sys.argv[1], bytes(d)), "(one bit changed)")
