/*
 * test_da.c
 *
 * The Direct Access track, as docs/DIRECT_ACCESS.md gives it: offsets,
 * command numbers and results here are the document's, not the firmware's.
 *
 * This is free and unencumbered software released into the public domain.
 * See the file COPYING for more details, or visit <http://unlicense.org>.
 */

#include "track.h"

#define DA_TRACK (255*2)

static uint8_t trk[9][512];
static uint8_t file[200*1024], back[200*1024];
static uint16_t tag;

static uint32_t get16(const uint8_t *p)
{
    return p[0] | (p[1] << 8);
}

static uint32_t get32(const uint8_t *p)
{
    return get16(p) | (get16(p + 2) << 16);
}

static void put32(uint8_t *p, uint32_t v)
{
    unsigned int i;
    for (i = 0; i < 4; i++)
        p[i] = v >> (8*i);
}

static void da_read(void)
{
    unsigned int i;

    REQUIRE(trk_read(DA_TRACK, FALSE) == 9);
    for (i = 0; i < 9; i++) {
        struct trk_sector *s = &trk_secs[i];
        REQUIRE((s->c == 255) && (s->h == 0) && (s->r == i) && (s->n == 2));
        REQUIRE(s->id_ok && s->data_ok && (s->mark == 0xfb));
        memcpy(trk[i], s->data, 512);
    }
}

static void da_write(unsigned int r, const void *data)
{
    static uint8_t w[2048];
    uint32_t pre, nr;

    da_read();
    nr = trk_make_field(w, FALSE, 0xfb, data, 512, &pre);
    image_write(DA_TRACK, trk_secs[r].data_cell - pre, w, nr);
}

static void stock(uint8_t cmd, const void *param, unsigned int len)
{
    uint8_t sec[512] = "HxCFEDA";
    sec[8] = cmd;
    memcpy(&sec[9], param, len);
    da_write(0, sec);
    da_read();
}

static uint8_t ext(uint8_t cmd, uint8_t flags, uint32_t a0, uint32_t a1,
                   uint32_t a2, const char *path)
{
    uint8_t sec[512] = "HxCFEDA";
    uint8_t count;

    da_read();
    count = trk[0][24];
    tag += 257;
    sec[8] = cmd;
    sec[9] = flags;
    sec[10] = tag;
    sec[11] = tag >> 8;
    put32(&sec[12], a0);
    put32(&sec[16], a1);
    put32(&sec[20], a2);
    strcpy((char *)&sec[24], path);
    da_write(0, sec);
    da_read();
    CHECK_EQ(trk[0][24], (uint8_t)(count + 1));
    CHECK_EQ(trk[0][76], cmd);
    CHECK_EQ(get16(&trk[0][78]), tag);
    CHECK_EQ(trk[0][27], trk[0][77] != 0);
    CHECK_EQ(get32(&trk[0][84]),
             get32(&trk[0][80]) ? crc32(trk[1], get32(&trk[0][80])) : 0);
    return trk[0][77];
}

static uint32_t value(void)
{
    return get32(&trk[0][88]);
}

static uint32_t length(void)
{
    return get32(&trk[0][80]);
}

static void fill(uint8_t *p, uint32_t len, unsigned int seed)
{
    uint32_t i;
    for (i = 0; i < len; i++)
        p[i] = (i * 73 + (i >> 8) * 11 + seed) >> 1;
}

static void mount(void)
{
    static uint8_t boot[720*1024];

    drive_reset();
    memset(&da_host, 0, sizeof(da_host));
    drive_add("SAFE.IMG", boot, sizeof(boot));
}

static void start(void)
{
    REQUIRE(image_mount("SAFE.IMG") == FR_OK);
}

static uint8_t upload(const uint8_t *p, uint32_t len, const char *path)
{
    static uint8_t sec[512];
    uint32_t off, nr, i;
    uint8_t rc;

    if ((rc = ext(0x89, 0, len, 0, 0, "")) != 0)
        return rc;
    for (off = 0; off < len; off += nr) {
        nr = min_t(uint32_t, len - off, 4096);
        for (i = 0; i < nr; i += 512) {
            memset(sec, 0, sizeof(sec));
            memcpy(sec, p + off + i, min_t(uint32_t, nr - i, 512));
            da_write(1 + i/512, sec);
        }
        if ((rc = ext(0x8a, 0, off, nr, crc32(p + off, nr), "")) != 0)
            return rc;
    }
    if ((rc = ext(0x84, 0, 0, len, 0, "")) != 0)
        return rc;
    CHECK_EQ(value(), crc32(p, len));
    return ext(0x8b, 0, len, 0, 0, path);
}

TEST(da_stock)
{
    static const uint8_t zero[28];
    uint8_t lba[5] = { 0 };

    mount();
    start();
    da_read();
    CHECK_MEM(trk[0], "HxCFEDA\0FF-test\0\0\0\0\0", 20);
    CHECK_EQ(get32(&trk[0][20]), 0);
    CHECK_EQ(trk[0][24], 0);
    CHECK_EQ(trk[0][33], 8);
    CHECK_MEM(&trk[0][36], zero, 28);

    stock(0, "", 0);
    CHECK_EQ(trk[0][24], 1);
    CHECK_EQ(trk[0][27], 0);

    stock(1, lba, sizeof(lba));
    CHECK_EQ(trk[0][27], 0);
    CHECK_EQ(get16(&trk[1][510]), 0xaa55);
    CHECK_MEM(&trk[1][54], "FAT16   ", 8);
    CHECK_EQ(trk[0][72] & 0x10, 0);

    memset(lba, 0xff, 4);
    stock(1, lba, sizeof(lba));
    CHECK_STR((char *)trk[1], "SAFE");

    stock(99, "", 0);
    CHECK_EQ(trk[0][24], 4);
    CHECK_EQ(trk[0][27], 1);
}

TEST(da_ext_block)
{
    mount();
    start();
    da_read();
    CHECK_MEM(&trk[0][64], "FFX1", 4);
    CHECK_EQ(trk[0][68], 64);
    CHECK_EQ(trk[0][69], 1);
    CHECK_EQ(get16(&trk[0][70]), 0x7f);
    CHECK_EQ(trk[0][72], 0);
    CHECK_EQ(trk[0][74], 1);
    CHECK_EQ(get16(&trk[0][94]), 64);
    CHECK_STR((char *)&trk[0][96], "test");

    CHECK_EQ(ext(0x80, 0, 0, 0, 0, ""), 0);
    CHECK_EQ(value(), 4096);
    CHECK_EQ(trk[0][72], 0x10);
    CHECK_EQ(ext(0x8d, 0, 0, 0, 0, ""), 0x44);
    CHECK_EQ(ext(0x83, 0, 0, 1, 0, "SAFE.IMG"), 0x40);
}

/* Cells of 2 us at 250 kbit/s, 120 ticks of the 72 MHz sample clock at 300,
 * and 1 us at 500, twice that in FM; read, and commands taken, at each. */
TEST(da_rates)
{
    static const struct { uint16_t rate, mfm, fm; } r[] = {
        { 250, 144, 288 }, { 300, 120, 240 }, { 500, 72, 144 } };
    unsigned int i;

    mount();
    CHECK_EQ(ff_cfg.da_rate, 250);
    for (i = 0; i < ARRAY_SIZE(r); i++) {
        mount();
        ff_cfg.da_rate = r[i].rate;
        start();
        CHECK_EQ(ext(0x82, 0, 0, 0, 0, "/"), 0);
        CHECK_EQ(im->write_bc_ticks, r[i].mfm);
        CHECK_EQ(im->ticks_per_cell, r[i].mfm * 16);
        CHECK_EQ(trk_read(254*2, TRUE), 5);
        CHECK_EQ(im->write_bc_ticks, r[i].fm);
    }
}

TEST(da_list)
{
    unsigned int i, pos, nr = 0, pages = 0;
    uint32_t from = 0;
    char name[16];
    uint8_t seen[230] = { 0 };

    mount();
    drive_add("NOTES.TXT", "hello", 5);
    for (i = 0; i < 230; i++) {
        snprintf(name, sizeof(name), "D%u.HDM", i);
        drive_add(name, file, 100 + i);
    }
    start();

    do {
        CHECK_EQ(ext(0x82, 0, from, 0, 0, "/"), 0);
        for (pos = 0; ; ) {
            const uint8_t *e = (const uint8_t *)trk + 512 + pos;
            const char *n = (const char *)e + 8;
            if (get16(e) == 0)
                break;
            if (!strcmp(n, "NOTES.TXT")) {
                CHECK_EQ(get32(e + 4), 5);
                CHECK_EQ(e[2] & 0x90, 0);
            } else if (n[0] == 'D') {
                i = strtol(n + 1, NULL, 10);
                REQUIRE(i < 230);
                seen[i]++;
                CHECK_EQ(get32(e + 4), 100 + i);
                CHECK_EQ(e[2] & 0x90, 0x80);
            } else {
                CHECK_STR(n, "SAFE.IMG");
            }
            nr++;
            pos += get16(e);
            REQUIRE(pos <= 4094);
        }
        CHECK_EQ(length(), pos);
        from = value();
        pages++;
    } while (from && (pages < 10));

    CHECK_EQ(nr, 232);
    CHECK(pages > 1);
    for (i = 0; i < 230; i++)
        CHECK_EQ(seen[i], 1);

    CHECK_EQ(ext(0x82, 0, 0, 0, 0, "/NOWHERE"), 5);
}

TEST(da_read_file)
{
    mount();
    drive_add("CHECK.TXT", "123456789", 9);
    fill(file, 10000, 5);
    drive_add_fragmented("DATA.BIN", file, 10000);
    start();

    CHECK_EQ(ext(0x84, 0, 0, 9, 0, "/CHECK.TXT"), 0);
    CHECK_EQ(value(), 0xcbf43926);
    CHECK_EQ(ext(0x84, 0, 0, 4, 0, "/check.txt"), 0);
    CHECK_EQ(ext(0x84, 0, 4, 5, value(), "/check.txt"), 0);
    CHECK_EQ(value(), 0xcbf43926);
    CHECK_EQ(ext(0x84, 0, 4, 6, 0, "/CHECK.TXT"), 0x40);
    CHECK_EQ(ext(0x84, 0, 0, 131073, 0, "/CHECK.TXT"), 0x40);

    CHECK_EQ(ext(0x83, 0, 0, 4096, 0, "/DATA.BIN"), 0);
    CHECK_EQ(length(), 4096);
    CHECK_EQ(value(), 10000);
    CHECK_MEM(trk[1], file, 4096);
    CHECK_EQ(ext(0x83, 0, 8192, 4096, 0, "/DATA.BIN"), 0);
    CHECK_EQ(length(), 10000 - 8192);
    CHECK_MEM(trk[1], file + 8192, 10000 - 8192);
    CHECK_EQ(trk[8][511], 0);
    CHECK_EQ(ext(0x83, 0, 20000, 4096, 0, "/DATA.BIN"), 0);
    CHECK_EQ(length(), 0);
    CHECK_EQ(ext(0x83, 0, 0, 4097, 0, "/DATA.BIN"), 0x40);
    CHECK_EQ(ext(0x83, 0, 0, 16, 0, "/NONE.BIN"), 4);
}

TEST(da_upload)
{
    static uint8_t other[30000];

    mount();
    fill(other, sizeof(other), 77);
    drive_add_fragmented("OTHER.HDM", other, sizeof(other));
    drive_add("FF.CFG", "write-protect = no\n", 19);
    start();

    fill(file, 77*1024 + 100, 3);
    CHECK_EQ(upload(file, 77*1024 + 100, "/NEW.HDM"), 0);
    CHECK_EQ(da_host.nr_changes, 1);
    CHECK_EQ(drive_get("NEW.HDM", back, sizeof(back)), 77*1024 + 100);
    CHECK_MEM(back, file, 77*1024 + 100);

    CHECK_EQ(ext(0x8b, 0, 77*1024 + 100, 0, 0, "/NEW.HDM"), 4);

    CHECK_EQ(upload(file, 5000, "/OTHER.HDM"), 8);
    CHECK_EQ(ext(0x8b, 0, 5000, 0, 0, "/FF.CFG"), 0x43);
    CHECK_EQ(ext(0x8b, 0, 5000, 0, 0, "/X.UPD"), 0x43);
    CHECK_EQ(ext(0x8b, 0, 5000, 0, 0, "/NODIR/X.HDM"), 5);
    CHECK_EQ(ext(0x8b, 0, 4999, 0, 0, "/X.HDM"), 0x40);
    CHECK_EQ(ext(0x8b, 0, 5000, 0, 0, "/X.HDM"), 0);
    CHECK_EQ(da_host.nr_changes, 2);

    CHECK_EQ(drive_get("OTHER.HDM", back, sizeof(back)), sizeof(other));
    CHECK_MEM(back, other, sizeof(other));
    CHECK_EQ(drive_get("FF.CFG", back, sizeof(back)), 19);
    CHECK_MEM(back, "write-protect = no\n", 19);
}

TEST(da_upload_checks)
{
    mount();
    start();

    fill(file, 8192, 9);
    CHECK_EQ(ext(0x8a, 0, 0, 512, crc32(file, 512), ""), 0x41);
    CHECK_EQ(ext(0x89, 0, 0, 0, 0, ""), 0x40);
    CHECK_EQ(ext(0x89, 0, 8388609, 0, 0, ""), 0x40);
    CHECK_EQ(ext(0x89, 0, 8192, 0, 0, ""), 0);
    da_write(1, file);
    CHECK_EQ(ext(0x8a, 0, 0, 512, crc32(file, 512) ^ 1, ""), 0x41);
    CHECK_EQ(ext(0x8a, 0, 7681, 512, crc32(file, 512), ""), 0x40);
    CHECK_EQ(ext(0x8a, 0, 0xffffff00, 512, crc32(file, 512), ""), 0x40);
    CHECK_EQ(ext(0x8a, 32, 0, 512, crc32(file, 512), ""), 0x40);
    CHECK_EQ(ext(0x8a, 15, 0, 512, crc32(file, 512), ""), 0);
    CHECK_EQ(ext(0x8b, 0, 8192, 0, 0, "/SAME.HDM"), 0);
    CHECK_EQ(drive_get("SAME.HDM", back, sizeof(back)), 8192);
    CHECK_MEM(back, file, 512);
    CHECK_MEM(back + 7680, file, 512);
    CHECK_MEM(back + 3*512, file, 512);

    CHECK_EQ(ext(0x89, 0, 1000, 0, 0, ""), 0);
    CHECK_EQ(ext(0x8c, 0, 0, 0, 0, ""), 0);
    CHECK_EQ(ext(0x8c, 0, 0, 0, 0, ""), 0);
    CHECK_EQ(ext(0x83, 0, 0, 16, 0, ""), 4);
}

TEST(da_upload_full)
{
    mount();
    drive_fill("REST.BIN");
    start();
    CHECK_EQ(ext(0x89, 0, 100000, 0, 0, ""), 30);
    CHECK_EQ(ext(0x83, 0, 0, 16, 0, "/FFUPLOAD.TMP"), 4);
}

TEST(da_window)
{
    uint8_t lba[5] = { 0 };

    mount();
    start();
    fill(file, 512, 1);

    da_write(3, file);
    CHECK_EQ(ext(0x80, 0, 0, 0, 0, ""), 0);
    da_write(3, file);
    da_read();
    CHECK_MEM(trk[3], file, 512);

    stock(1, lba, sizeof(lba));
    CHECK_EQ(get16(&trk[1][510]), 0xaa55);

    CHECK_EQ(ext(0x81, 0, 0, 0, 0, ""), 0);
    image_stream(254*2, back, sizeof(back));
    da_read();
    CHECK_EQ(trk[0][72] & 0x10, 0);
    CHECK_EQ(trk[0][24], 0);
}

TEST(da_requests)
{
    mount();
    start();
    CHECK_EQ(ext(0x85, 3, 45, 0, 0, "/GAMES/ONE.HDM"), 0);
    CHECK_STR(da_host.path, "/GAMES/ONE.HDM");
    CHECK_EQ(da_host.flags, 3);
    CHECK_EQ(da_host.idle_secs, 45);
    CHECK_EQ(ext(0x81, 0, 0, 0, 0, ""), 0);
    CHECK_STR((char *)trk[1], "/GAMES/ONE.HDM");
    CHECK_EQ(length(), 15);
    CHECK_EQ(ext(0x86, 4, 0, 0, 0, ""), 0);
    CHECK_EQ(da_host.req, DA_REQ_eject);
    CHECK_EQ(da_host.flags, 4);
    CHECK_EQ(ext(0x87, 1, 9, 0, 0, ""), 0);
    CHECK_EQ(da_host.req, DA_REQ_insert);
    CHECK_EQ(ext(0x88, 0, 0, 0, 0, ""), 0);
    CHECK_EQ(da_host.req, DA_REQ_rescan);
    da_host.result = 0x42;
    CHECK_EQ(ext(0x85, 0, 0, 0, 0, "/X.HDM"), 0x42);
    CHECK_EQ(ext(0x85, 0, 0, 0, 0, "X.HDM"), 0x40);
}

/*
 * Local variables:
 * mode: C
 * c-file-style: "Linux"
 * c-basic-offset: 4
 * tab-width: 4
 * indent-tabs-mode: nil
 * End:
 */
