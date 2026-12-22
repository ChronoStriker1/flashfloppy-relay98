/*
 * test_d88.c
 *
 * D88 images. Offsets and codes are those of the format's description: a
 * 0x2B0-byte header (write protection at 0x1A, media type at 0x1B, length at
 * 0x1C, 164 track offsets from 0x20) and tracks of sectors, each a 16-byte
 * header (C, H, R, N, sectors on the track, density, deleted mark, status,
 * 5 reserved bytes, length) and its data. Track lengths and rates are those
 * of the uPD765A's data sheet and the PC-98's drives.
 *
 * With D88_DIR=<directory> in the environment, the files tests check every
 * image there.
 *
 * This is free and unencumbered software released into the public domain.
 * See the file COPYING for more details, or visit <http://unlicense.org>.
 */

#include "track.h"

#define HDR 0x2b0
#define MEDIA_2D  0x00
#define MEDIA_2DD 0x10
#define MEDIA_2HD 0x20

#define MAX_IMG (4*1024*1024)
static uint8_t d88[MAX_IMG], back[MAX_IMG];
static uint32_t d88_len;

struct sec {
    uint8_t c, h, r, n, fm, deleted, status;
    uint16_t size;
    uint8_t fill;
};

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

static void d88_begin(uint8_t media)
{
    memset(d88, 0, sizeof(d88));
    memcpy(d88, "TEST", 4);
    d88[0x1b] = media;
    d88_len = HDR;
}

static uint8_t data_byte(const struct sec *s, unsigned int i)
{
    return s->fill + i*7 + (i >> 8);
}

static void d88_track(unsigned int idx, const struct sec *s, unsigned int nr)
{
    unsigned int i, j;

    put32(&d88[0x20 + idx*4], d88_len);
    for (i = 0; i < nr; i++, s++) {
        uint8_t *p = &d88[d88_len];
        p[0] = s->c;
        p[1] = s->h;
        p[2] = s->r;
        p[3] = s->n;
        p[4] = nr;
        p[5] = nr >> 8;
        p[6] = s->fm ? 0x40 : 0x00;
        p[7] = s->deleted;
        p[8] = s->status;
        p[14] = s->size;
        p[15] = s->size >> 8;
        for (j = 0; j < s->size; j++)
            p[16 + j] = data_byte(s, j);
        d88_len += 16 + s->size;
    }
}

static void plain_track(unsigned int idx, bool_t fm, unsigned int nr,
                        unsigned int n)
{
    static struct sec s[64];
    unsigned int i;

    for (i = 0; i < nr; i++)
        s[i] = (struct sec) {
            .c = idx/2, .h = idx&1, .r = i+1, .n = n, .fm = fm,
            .size = 128u << n, .fill = idx*5 + i };
    d88_track(idx, s, nr);
}

static FRESULT d88_mount(void)
{
    put32(&d88[0x1c], d88_len);
    drive_reset();
    drive_add("T.D88", d88, d88_len);
    return image_mount("T.D88");
}

static void check_track(unsigned int track, bool_t fm, unsigned int nr,
                        unsigned int n, unsigned int idx, uint32_t cells)
{
    unsigned int i, j;

    CHECK_EQ(trk_read(track, fm), nr);
    CHECK((trk_nr_cells >= cells) && (trk_nr_cells < cells + 32));
    for (i = 0; i < nr; i++) {
        struct trk_sector *t = &trk_secs[i];
        struct sec s = { .fill = idx*5 + i };
        CHECK(t->id_ok && t->data_ok);
        CHECK_EQ(t->mark, 0xfb);
        CHECK_EQ(t->c, idx/2);
        CHECK_EQ(t->h, idx&1);
        CHECK_EQ(t->r, i+1);
        CHECK_EQ(t->n, n);
        for (j = 0; j < (128u << n); j++) {
            if (t->data[j] != data_byte(&s, j)) {
                CHECK_EQ(t->data[j], data_byte(&s, j));
                break;
            }
        }
        if (i != 0) /* the gap a controller needs between sectors */
            CHECK(t->id_cell - trk_secs[i-1].data_cell
                  >= ((128u << n) + 2 + 20 + (fm ? 7 : 16)) * 16);
    }
}

/* The cells of 1/6 s or 1/5 s at 500 kbit/s, and of 1/5 s at 250 kbit/s, two
 * to a bit. FM has half the bit rate. */
#define HD_360 166666
#define HD_300 200000
#define DD_300 100000

TEST(d88_2hd)
{
    d88_begin(MEDIA_2HD);
    plain_track(0, TRUE, 26, 0);
    plain_track(1, FALSE, 26, 1);
    plain_track(2, FALSE, 8, 3);
    plain_track(3, FALSE, 9, 3);
    plain_track(153, FALSE, 15, 2);
    REQUIRE(d88_mount() == FR_OK);
    CHECK_EQ(im->nr_cyls, 77);
    CHECK_EQ(im->nr_sides, 2);
    check_track(0, TRUE, 26, 0, 0, HD_360/2);
    check_track(1, FALSE, 26, 1, 1, HD_360);
    CHECK_EQ(im->stk_per_rev, stk_ms(1000)/6);
    check_track(2, FALSE, 8, 3, 2, HD_360);
    check_track(3, FALSE, 9, 3, 3, HD_360);
    CHECK_EQ(trk_read(4, FALSE), 0);
    check_track(153, FALSE, 15, 2, 153, HD_360);
    check_track(0, TRUE, 26, 0, 0, HD_360/2);
}

TEST(d88_1440k)
{
    d88_begin(MEDIA_2HD);
    plain_track(0, FALSE, 18, 2);
    plain_track(159, FALSE, 18, 2);
    REQUIRE(d88_mount() == FR_OK);
    CHECK_EQ(im->nr_cyls, 80);
    check_track(0, FALSE, 18, 2, 0, HD_300);
    CHECK_EQ(im->stk_per_rev, stk_ms(200));
    check_track(159, FALSE, 18, 2, 159, HD_300);
}

TEST(d88_2dd)
{
    d88_begin(MEDIA_2DD);
    plain_track(0, FALSE, 16, 1);
    plain_track(1, FALSE, 8, 2);
    plain_track(2, FALSE, 9, 2);
    plain_track(3, FALSE, 5, 3);
    plain_track(4, TRUE, 16, 0);
    REQUIRE(d88_mount() == FR_OK);
    check_track(0, FALSE, 16, 1, 0, DD_300);
    CHECK_EQ(im->stk_per_rev, stk_ms(200));
    check_track(1, FALSE, 8, 2, 1, DD_300);
    check_track(2, FALSE, 9, 2, 2, DD_300);
    check_track(3, FALSE, 5, 3, 3, DD_300);
    check_track(4, TRUE, 16, 0, 4, DD_300/2);
}

/* The same for a host that reads double density at 360 RPM: tracks of 1/6 s
 * at 300 kbit/s hold as many cells as those of 1/5 s at 250 kbit/s. */
TEST(d88_2dd_360)
{
    static const uint8_t clk[] = { 72 * 500 / 300 };

    d88_begin(MEDIA_2DD);
    plain_track(0, FALSE, 16, 1);
    plain_track(1, FALSE, 9, 2);
    put32(&d88[0x1c], d88_len);
    drive_reset();
    ff_cfg.dd_rate = 300;
    drive_add("T.D88", d88, d88_len);
    REQUIRE(image_mount("T.D88") == FR_OK);
    check_track(0, FALSE, 16, 1, 0, DD_300);
    CHECK_EQ(im->stk_per_rev, stk_ms(200) * 5 / 6);
    CHECK_EQ(im->write_bc_ticks, clk[0]);
    check_track(1, FALSE, 9, 2, 1, DD_300);
}

/* A 640 kB HDM image: 250 kbit/s, or 300 where the host needs it. */
TEST(hdm_640k_rate)
{
    memset(d88, 0xe5, 655360);
    drive_reset();
    drive_add("T.HDM", d88, 655360);
    REQUIRE(image_mount("T.HDM") == FR_OK);
    CHECK_EQ(trk_read(0, FALSE), 8);
    CHECK_EQ(im->write_bc_ticks, 144);

    drive_reset();
    ff_cfg.dd_rate = 300;
    drive_add("T.HDM", d88, 655360);
    REQUIRE(image_mount("T.HDM") == FR_OK);
    CHECK_EQ(trk_read(0, FALSE), 8);
    CHECK_EQ(im->write_bc_ticks, 120);
    CHECK_EQ(im->stk_per_rev, stk_ms(200) * 5 / 6);
    CHECK((trk_nr_cells >= DD_300) && (trk_nr_cells < DD_300 + 32));
}

TEST(d88_2d)
{
    unsigned int i;

    d88_begin(MEDIA_2D);
    for (i = 0; i < 80; i++)
        plain_track(i, FALSE, 16, 1);
    REQUIRE(d88_mount() == FR_OK);
    CHECK_EQ(im->nr_cyls, 40);
    check_track(0, FALSE, 16, 1, 0, DD_300);
    check_track(2*2*7 + 1, FALSE, 16, 1, 15, DD_300);
    check_track(2*2*39, FALSE, 16, 1, 78, DD_300);
}

TEST(d88_protected)
{
    static const struct sec s[] = {
        { 0, 0, 1, 1, 0, 0x00, 0x00, 256, 1 },
        { 0, 0, 2, 1, 0, 0x10, 0x10, 256, 2 },
        { 0, 0, 3, 1, 0, 0x00, 0xb0, 256, 3 },
        { 0, 0, 4, 1, 0, 0x00, 0xa0, 256, 4 },
        { 9, 1, 5, 1, 0, 0x00, 0x00, 256, 5 },
        { 0, 0, 1, 1, 0, 0x00, 0x00, 256, 6 },
        { 0, 0, 7, 0, 0, 0x00, 0x00, 128, 7 },
        { 0, 0, 8, 3, 0, 0x00, 0x00, 1024, 8 },
        { 0, 0, 9, 46, 0, 0x00, 0x00, 512, 9 },
        { 0, 0, 0xf7, 2, 0, 0x00, 0x00, 0, 10 },
        { 0, 0, 11, 3, 0, 0x00, 0x00, 256, 11 },
        { 0, 0, 12, 1, 0, 0x00, 0x00, 256, 12 },
    };
    static const uint8_t seen[] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 10, 11 };
    unsigned int i, j;

    d88_begin(MEDIA_2HD);
    d88_track(0, s, ARRAY_SIZE(s));
    REQUIRE(d88_mount() == FR_OK);
    REQUIRE(trk_read(0, FALSE) == ARRAY_SIZE(seen));
    for (i = 0; i < ARRAY_SIZE(seen); i++) {
        struct trk_sector *t = &trk_secs[i];
        const struct sec *x = &s[seen[i]];
        CHECK_EQ(t->c, x->c);
        CHECK_EQ(t->h, x->h);
        CHECK_EQ(t->r, x->r);
        CHECK_EQ(t->n, x->n);
        CHECK_EQ(t->id_ok, x->r != 4);
        CHECK_EQ(t->mark, (x->r == 2) ? 0xf8 : 0xfb);
        if ((x->r != 9) && (x->r != 11))
            CHECK_EQ(t->data_ok, x->r != 3);
        for (j = 0; j < x->size; j++)
            if (t->data[j] != data_byte(x, j))
                break;
        CHECK_EQ(j, x->size);
    }
}

TEST(d88_protected_fm)
{
    static const struct sec s[] = {
        { 0, 0, 1, 0, 1, 0x10, 0x00, 128, 1 },
        { 0, 0, 2, 0, 1, 0x00, 0xb0, 128, 2 },
        { 3, 1, 3, 0, 1, 0x00, 0xa0, 128, 3 },
    };

    d88_begin(MEDIA_2HD);
    d88_track(0, s, ARRAY_SIZE(s));
    REQUIRE(d88_mount() == FR_OK);
    REQUIRE(trk_read(0, TRUE) == ARRAY_SIZE(s));
    CHECK_EQ(trk_secs[0].mark, 0xf8);
    CHECK(trk_secs[0].id_ok && trk_secs[0].data_ok);
    CHECK(trk_secs[1].id_ok && !trk_secs[1].data_ok);
    CHECK(!trk_secs[2].id_ok && trk_secs[2].data_ok);
    CHECK_EQ(trk_secs[2].c, 3);
    CHECK_EQ(trk_secs[2].h, 1);
}

/* The first track missing; an offset table of 160 entries, the track that
 * follows it no part of it; and a table with no track at all. */
TEST(d88_tables)
{
    d88_begin(MEDIA_2HD);
    plain_track(1, FALSE, 8, 3);
    REQUIRE(d88_mount() == FR_OK);
    CHECK_EQ(im->nr_cyls, 1);
    CHECK_EQ(trk_read(0, FALSE), 0);
    check_track(1, FALSE, 8, 3, 1, HD_360);

    d88_begin(MEDIA_2HD);
    d88_len = 0x2a0;
    plain_track(0, FALSE, 8, 3);
    REQUIRE(d88_mount() == FR_OK);
    CHECK_EQ(im->nr_cyls, 1);
    check_track(0, FALSE, 8, 3, 0, HD_360);

    d88_begin(MEDIA_2HD);
    CHECK_EQ(d88_mount(), FR_BAD_IMAGE);
}

/* Damaged files: they end within a sector, point past their end, or give
 * more sectors than a track holds. */
TEST(d88_damaged)
{
    d88_begin(MEDIA_2HD);
    plain_track(0, FALSE, 8, 3);
    plain_track(1, FALSE, 8, 3);
    put32(&d88[0x20 + 2*4], 0x7ffffff0);
    put32(&d88[0x20 + 3*4], 0xfffffff8);
    d88_len -= 1025;
    REQUIRE(d88_mount() == FR_OK);
    check_track(0, FALSE, 8, 3, 0, HD_360);
    CHECK_EQ(trk_read(1, FALSE), 7);
    CHECK_EQ(trk_read(2, FALSE), 0);
    CHECK_EQ(trk_read(3, FALSE), 0);

    d88_begin(MEDIA_2HD);
    plain_track(0, FALSE, 64, 0);
    d88[HDR + 4] = d88[HDR + 5] = 0xff;
    d88_len += 100000;
    REQUIRE(d88_mount() == FR_OK);
    CHECK_EQ(trk_read(0, FALSE), 64);
}

/* Writes sector @i of those read off track @track last as a host does, its
 * data field alone, and into d88[] at @off what the image is to hold then. */
static void write_sector(unsigned int track, bool_t fm, unsigned int i,
                         uint32_t off, uint8_t fill)
{
    static uint8_t w[32*1024], data[4096];
    struct trk_sector *t = &trk_secs[i];
    unsigned int j, len = 128u << t->n;
    uint32_t pre, nr;

    for (j = 0; j < len; j++)
        d88[off + j] = data[j] = fill + j*3;
    nr = trk_make_field(w, fm, 0xfb, data, len, &pre);
    /* A track longer than its revolution runs faster than its data rate. */
    image_write(track, (uint64_t)(t->data_cell - pre) * im->ticks_per_cell
                / 16 / im->write_bc_ticks, w, nr);
}

static void check_back(const char *name)
{
    image_sync();
    CHECK_EQ(drive_get(name, back, sizeof(back)), d88_len);
    CHECK_MEM(back, d88, d88_len);
}

/* Data of each size and density, the first and the last sector of a track,
 * and the second of two of the same ID: these bytes change and no other. */
TEST(d88_write)
{
    static const struct sec dup[] = {
        { 1, 1, 1, 1, 0, 0x00, 0x00, 256, 1 },
        { 1, 1, 7, 0, 0, 0x00, 0x00, 128, 2 },
        { 1, 1, 1, 1, 0, 0x00, 0x00, 256, 3 },
        { 1, 1, 9, 3, 0, 0x00, 0x00, 1024, 4 },
    };
    uint32_t t0, t1, t2, t3;

    d88_begin(MEDIA_2HD);
    t0 = d88_len;
    plain_track(0, TRUE, 26, 0);
    t1 = d88_len;
    plain_track(1, FALSE, 26, 1);
    t2 = d88_len;
    plain_track(2, FALSE, 8, 3);
    t3 = d88_len;
    d88_track(3, dup, ARRAY_SIZE(dup));
    REQUIRE(d88_mount() == FR_OK);
    CHECK(!(image_slot()->attributes & AM_RDO));

    REQUIRE(trk_read(0, TRUE) == 26);
    write_sector(0, TRUE, 0, t0 + 16, 0x11);
    write_sector(0, TRUE, 25, t0 + 25*144 + 16, 0x22);
    REQUIRE(trk_read(1, FALSE) == 26);
    write_sector(1, FALSE, 12, t1 + 12*272 + 16, 0x33);
    REQUIRE(trk_read(2, FALSE) == 8);
    write_sector(2, FALSE, 7, t2 + 7*1040 + 16, 0x44);
    REQUIRE(trk_read(3, FALSE) == 4);
    write_sector(3, FALSE, 2, t3 + 272 + 144 + 16, 0x55);
    write_sector(3, FALSE, 3, t3 + 272 + 144 + 272 + 16, 0x66);
    CHECK(!log_has("Bad CRC") && !log_has("Unknown"));
    check_back("T.D88");
    REQUIRE(trk_read(3, FALSE) == 4);
    CHECK_EQ(trk_secs[0].data[0], 1);
    CHECK_EQ(trk_secs[2].data[0], 0x55);
}

TEST(d88_write_protect)
{
    d88_begin(MEDIA_2HD);
    d88[0x1a] = 0x10;
    plain_track(0, FALSE, 8, 3);
    REQUIRE(d88_mount() == FR_OK);
    CHECK(image_slot()->attributes & AM_RDO);
}

/* A sector shorter than its ID says: a write of the length in its ID stops
 * at the next sector's header. */
TEST(d88_write_short)
{
    static const struct sec s[] = {
        { 0, 0, 1, 3, 0, 0x00, 0x00, 384, 1 },
        { 0, 0, 2, 1, 0, 0x00, 0x00, 256, 2 },
    };
    static uint8_t keep[16 + 256];

    d88_begin(MEDIA_2HD);
    d88_track(0, s, ARRAY_SIZE(s));
    memcpy(keep, &d88[HDR + 16 + 256], 128);
    REQUIRE(d88_mount() == FR_OK);
    REQUIRE(trk_read(0, FALSE) == 2);
    write_sector(0, FALSE, 0, HDR + 16, 0x77);
    put32(&d88[0x20], HDR);
    memcpy(&d88[HDR + 16 + 256], keep, 128);
    d88_track(0, s, 0);
    put32(&d88[0x20], HDR);
    d88_len = HDR + 16 + 384;
    image_sync();
    CHECK_EQ(drive_get("T.D88", back, sizeof(back)), HDR + 16+384 + 16+256);
    CHECK_MEM(back, d88, d88_len);
    CHECK_EQ(back[d88_len + 2], 2);
    CHECK_EQ(back[d88_len + 16], 2);
}

static void check_file(const char *name)
{
    unsigned int t, i, nr, seen, step = (d88[0x1b] == MEDIA_2D) ? 2 : 1;
    unsigned int nr_trks = 164;

    for (t = 0; t < nr_trks; t++) {
        uint32_t off = get32(&d88[0x20 + t*4]);
        if ((off != 0) && ((off - 0x20)/4 < nr_trks))
            nr_trks = (off - 0x20)/4;
    }
    for (t = 0; t < nr_trks; t++) {
        uint32_t off = get32(&d88[0x20 + t*4]);
        uint8_t *p = &d88[off];
        bool_t fm = !!(p[6] & 0x40);
        if (off == 0)
            continue;
        nr = get16(&p[4]);
        seen = trk_read((t/2)*2*step + (t&1), fm);
        for (i = 0; i < min_t(unsigned int, nr, 64); i++) {
            struct trk_sector *s = &trk_secs[i];
            unsigned int size = get16(&p[14]);
            if (size < 128)
                break;
            if ((i >= seen) || memcmp(&s->c, p, 4)
                || memcmp(s->data, &p[16], min_t(unsigned int, size,
                                                 128u << (p[3] & 7)))
                || (s->id_ok == (p[8] == 0xa0))
                || ((size == (128u << (p[3] & 7)))
                    && (s->data_ok == (p[8] == 0xb0)))
                || (s->mark != ((p[7] == 0x10) ? 0xf8 : 0xfb))) {
                ft_fail(__FILE__, __LINE__, "%s: track %u, sector %u of %u",
                        name, t, i, nr);
                break;
            }
            p += 16 + size;
        }
    }
}

/* A sector of every track of the file written and read back. */
static void write_file(const char *name)
{
    unsigned int t, i, nr, k, step = (d88[0x1b] == MEDIA_2D) ? 2 : 1;
    unsigned int nr_trks = 164;

    for (t = 0; t < nr_trks; t++) {
        uint32_t off = get32(&d88[0x20 + t*4]);
        if ((off != 0) && ((off - 0x20)/4 < nr_trks))
            nr_trks = (off - 0x20)/4;
    }
    for (t = 0; t < nr_trks; t++) {
        uint32_t off = get32(&d88[0x20 + t*4]);
        bool_t fm = !!(d88[off + 6] & 0x40);
        unsigned int track = (t/2)*2*step + (t&1);
        if (off == 0)
            continue;
        nr = trk_read(track, fm);
        if ((nr == 0) || (nr != get16(&d88[off + 4])))
            continue;
        k = (t*7) % nr;
        for (i = 0; i < k; i++)
            off += 16 + get16(&d88[off + 14]);
        if ((trk_secs[k].n > 5)
            || (get16(&d88[off + 14]) != (128u << trk_secs[k].n)))
            continue;
        write_sector(track, fm, k, off + 16, t);
    }
    if (log_has("Unknown"))
        ft_fail(__FILE__, __LINE__, "%s: a write went nowhere", name);
    image_sync();
    if ((drive_get("T.D88", back, sizeof(back)) != d88_len)
        || memcmp(back, d88, d88_len))
        ft_fail(__FILE__, __LINE__, "%s: other bytes changed", name);
}

TEST(d88_files_write)
{
    const char *name;
    unsigned long len;

    while ((name = ft_next_file("D88_DIR", d88, sizeof(d88), &len)) != NULL) {
        d88_len = len;
        ft_fw_log_clear();
        if (d88_mount() == FR_OK)
            write_file(name);
    }
}

TEST(d88_files_read)
{
    const char *name;
    unsigned long len;

    while ((name = ft_next_file("D88_DIR", d88, sizeof(d88), &len)) != NULL) {
        d88_len = len;
        if (d88_mount() != FR_OK) {
            ft_fail(__FILE__, __LINE__, "%s does not mount", name);
            continue;
        }
        check_file(name);
    }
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
