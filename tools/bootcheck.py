import binascii, fnmatch, os, struct, sys
START, END, PAGE = 0x08008000, 0x08020000, 2048
def program(d, off, sz):
    if sz < 1024 or sz > END - PAGE - START or sz & 3: return "E03 size %d" % sz
    img = d[off:off+sz]
    if img[-4:-2] != b"FY": return "E03 signature"
    if binascii.crc_hqx(img, 0xffff): return "E04"
    sp, pc = struct.unpack_from("<II", img)
    return "OK: %d bytes, %d spare, sp %08x, entry %08x" % (sz, END-PAGE-START-sz, sp, pc)
def check(name, d):
    n = os.path.basename(name).lower()
    if not (fnmatch.fnmatch(n, "flashfloppy-*.upd") or fnmatch.fnmatch(n, "ff_gotek*.upd")): return "E01"
    if d[-4:-2] == b"FY": return program(d, 0, len(d))
    if d[-4:-2] != b"FF": return "E03 footer"
    sig, off, nr = struct.unpack_from("<4sII", d)
    if sig != b"FFUP": return "E03 header"
    if binascii.crc_hqx(d[:off + nr*12 + 4], 0xffff): return "E04 header"
    for i in range(nr):
        model, o, l = struct.unpack_from("<B3xII", d, off + i*12)
        if model == 1: return program(d, o, l)
    return "E03 no entry"
ok = True
for p in sys.argv[1:]:
    d = open(p, "rb").read()
    r = check(p, d)
    print(r, os.path.basename(p))
    if not r.startswith("OK:"):
        ok = False
d = bytearray(open(sys.argv[1], "rb").read())
if len(d) > 5000:
    d[5000] ^= 1
    r = check(sys.argv[1], bytes(d))
    print(r, "(one bit changed)")
    if r != "E04":
        ok = False
sys.exit(0 if ok else 1)
