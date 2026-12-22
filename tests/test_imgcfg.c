/*
 * test_imgcfg.c
 *
 * Raw images laid out by IMG.CFG with a data rate and speed per track. The
 * cells of a revolution are twice the data rate times its time.
 *
 * With RATE_DIR=<directory> in the environment, rate_disk_files checks the
 * two files there that scripts/rate_disk.py made.
 *
 * This is free and unencumbered software released into the public domain.
 * See the file COPYING for more details, or visit <http://unlicense.org>.
 */

#include "track.h"

static uint8_t img[2*1024*1024], back[sizeof(img)];
static uint32_t img_len;

struct trk {
    unsigned int cyl, secs, n, id;
    uint32_t off, off1, cells;
    unsigned int rev_ms_x6, clk;
};

static void check_side(const struct trk *t, unsigned int head)
{
    unsigned int i, len = 128u << t->n, track = t->cyl*2 + head;
    uint32_t off = head ? t->off1 : t->off;

    CHECK_EQ(trk_read(track, FALSE), t->secs);
    CHECK((trk_nr_cells >= t->cells) && (trk_nr_cells < t->cells + 32));
    CHECK_EQ(im->stk_per_rev, stk_ms(t->rev_ms_x6) / 6);
    CHECK_EQ(im->write_bc_ticks, t->clk);
    for (i = 0; i < t->secs; i++) {
        struct trk_sector *s = &trk_secs[i];
        CHECK(s->id_ok && s->data_ok);
        CHECK_EQ(s->c, t->cyl);
        CHECK_EQ(s->h, head);
        CHECK_EQ(s->r, t->id + i);
        CHECK_EQ(s->n, t->n);
        CHECK_MEM(s->data, &img[off + i*len], len);
    }
}

static void write_sector(const struct trk *t, unsigned int head,
                         unsigned int i, uint8_t fill)
{
    static uint8_t w[32*1024];
    unsigned int j, len = 128u << t->n, track = t->cyl*2 + head;
    uint8_t *data = &img[(head ? t->off1 : t->off) + i*len];
    uint32_t pre, nr;

    REQUIRE(trk_read(track, FALSE) == t->secs);
    for (j = 0; j < len; j++)
        data[j] = fill + j*3;
    nr = trk_make_field(w, FALSE, 0xfb, data, len, &pre);
    image_write(track, trk_secs[i].data_cell - pre, w, nr);
}

static void check_disk(const struct trk *t, unsigned int nr)
{
    unsigned int i;

    for (i = 0; i < nr; i++) {
        check_side(&t[i], 0);
        check_side(&t[i], 1);
    }
    for (i = 0; i < nr; i++) {
        write_sector(&t[i], 1, 0, i + 1);
        write_sector(&t[i], 1, t[i].secs - 1, i + 101);
    }
    CHECK(!log_has("Bad CRC") && !log_has("Unknown"));
    image_sync();
    CHECK_EQ(drive_get("T.IMG", back, sizeof(back)), img_len);
    CHECK_MEM(back, img, img_len);
    for (i = 0; i < nr; i++)
        check_side(&t[i], 1);
}

TEST(imgcfg_rates)
{
    static const char cfg[] =
        "[::36864]\n"
        "cyls = 4\nheads = 2\nsecs = 8\nbps = 512\nrate = 300\nrpm = 360\n"
        "tracks = 1\n secs = 9\n id = 0\n rate = 500\n rpm = 600\n"
        "tracks = 2\n secs = 9\n id = 0\n rate = 250\n rpm = 300\n"
        "tracks = 3\n secs = 5\n bps = 1024\n rate = 500\n rpm = 360\n";
    static const struct trk trk[] = {
        { 0, 8, 2, 1, 0, 4096, 100000, 1000, 120 },
        { 1, 9, 2, 0, 8192, 12800, 100000, 600, 72 },
        { 2, 9, 2, 0, 17408, 22016, 100000, 1200, 144 },
        { 3, 5, 3, 1, 26624, 31744, 166666, 1000, 72 },
    };
    unsigned int i;

    img_len = 36864;
    for (i = 0; i < img_len; i++)
        img[i] = i*7 + (i >> 9);
    drive_reset();
    drive_add("T.IMG", img, img_len);
    drive_add("IMG.CFG", cfg, sizeof(cfg) - 1);
    REQUIRE(image_mount("T.IMG") == FR_OK);
    check_disk(trk, ARRAY_SIZE(trk));
}

TEST(rate_disk_files)
{
    static const struct trk trk[] = {
        { 0, 8, 3, 1, 0, 8192, 166666, 1000, 72 },
        { 69, 8, 3, 1, 1130496, 1138688, 166666, 1000, 72 },
        { 70, 8, 2, 1, 1146880, 1150976, 100000, 1000, 120 },
        { 71, 8, 2, 1, 1155072, 1159168, 100000, 1000, 120 },
        { 72, 9, 2, 0, 1163264, 1167872, 100000, 1000, 120 },
        { 73, 9, 2, 0, 1172480, 1177088, 100000, 600, 72 },
        { 74, 9, 2, 0, 1181696, 1186304, 100000, 1200, 144 },
        { 75, 8, 3, 1, 1190912, 1199104, 166666, 1000, 72 },
        { 76, 8, 3, 1, 1207296, 1215488, 166666, 1000, 72 },
    };
    static uint8_t file[sizeof(img)];
    static char cfg[4096];
    const char *name;
    unsigned long len, cfg_len = 0;

    drive_reset();
    img_len = 0;
    while ((name = ft_next_file("RATE_DIR", file, sizeof(file), &len))
           != NULL) {
        if (!strcmp(name, "IMG.CFG")) {
            REQUIRE(len < sizeof(cfg));
            memcpy(cfg, file, cfg_len = len);
        } else if (len == 1223680) {
            memcpy(img, file, img_len = len);
        }
    }
    if (!cfg_len || !img_len)
        return;
    REQUIRE(!strncmp(cfg, "[r300::", 7));
    memmove(cfg + 1, cfg + 5, strlen(cfg + 5) + 1);
    drive_add("T.IMG", img, img_len);
    drive_add("IMG.CFG", cfg, strlen(cfg));
    REQUIRE(image_mount("T.IMG") == FR_OK);
    check_disk(trk, ARRAY_SIZE(trk));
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
