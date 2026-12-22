/*
 * track.c
 *
 * This is free and unencumbered software released into the public domain.
 * See the file COPYING for more details, or visit <http://unlicense.org>.
 */

#include "track.h"

struct trk_sector trk_secs[TRK_MAX_SECS];
uint8_t trk_cells[256*1024];
uint32_t trk_nr_cells;
static uint8_t trk_data[256*1024];

static uint16_t word_at(uint32_t i)
{
    unsigned int k, w = 0;
    for (k = 0; k < 16; k++)
        w = (w << 1) | bit_get(trk_cells, (i + k) % trk_nr_cells);
    return w;
}

static uint8_t byte_at(uint32_t i)
{
    unsigned int k, b = 0;
    for (k = 0; k < 8; k++)
        b = (b << 1) | bit_get(trk_cells, (i + 2*k + 1) % trk_nr_cells);
    return b;
}

static uint8_t mark_at(uint32_t pos, bool_t fm, uint32_t *next)
{
    if (fm) {
        *next = pos + 16;
        switch (word_at(pos)) {
        case 0xf57e: return 0xfe;
        case 0xf56f: return 0xfb;
        case 0xf56a: return 0xf8;
        }
        return 0;
    }
    if ((word_at(pos) != 0x4489) || (word_at(pos + 16) != 0x4489)
        || (word_at(pos + 32) != 0x4489) || (word_at(pos + 48) == 0x4489))
        return 0;
    *next = pos + 64;
    return byte_at(pos + 48);
}

static uint16_t field_crc(bool_t fm, uint8_t mark, const uint8_t *p,
                          unsigned int len)
{
    static const uint8_t a1[3] = { 0xa1, 0xa1, 0xa1 };
    uint16_t crc = 0xffff;
    unsigned int i, j;
    uint8_t b;

    for (i = fm ? 3 : 0; i < 4 + len; i++) {
        b = (i < 3) ? a1[i] : (i == 3) ? mark : p[i - 4];
        crc ^= b << 8;
        for (j = 0; j < 8; j++)
            crc = (crc & 0x8000) ? (crc << 1) ^ 0x1021 : crc << 1;
    }
    return crc;
}

unsigned int trk_read(unsigned int track, bool_t fm)
{
    struct trk_sector *s = NULL;
    uint32_t pos, next = 0, i, len, used = 0;
    unsigned int nr = 0;
    uint8_t mark, id[6], *p;

    trk_nr_cells = image_stream(track, trk_cells, sizeof(trk_cells)) * 8;
    for (pos = 0; pos < trk_nr_cells; pos++) {
        mark = mark_at(pos, fm, &next);
        if (mark == 0xfe) {
            REQUIRE(nr < TRK_MAX_SECS);
            for (i = 0; i < 6; i++)
                id[i] = byte_at(next + i*16);
            s = &trk_secs[nr++];
            memset(s, 0, sizeof(*s));
            s->c = id[0];
            s->h = id[1];
            s->r = id[2];
            s->n = id[3];
            s->id_ok = field_crc(fm, mark, id, 6) == 0;
            s->id_cell = next;
            pos = next + 6*16 - 1;
        } else if (((mark == 0xfb) || (mark == 0xf8)) && (s != NULL)) {
            len = 128u << (s->n & 7);
            REQUIRE(used + len + 2 <= sizeof(trk_data));
            p = &trk_data[used];
            for (i = 0; i < len + 2; i++)
                p[i] = byte_at(next + i*16);
            s->mark = mark;
            s->data = p;
            s->data_ok = field_crc(fm, mark, p, len + 2) == 0;
            s->data_cell = next;
            used += len + 2;
            s = NULL;
            pos = next - 1;
        }
    }
    return nr;
}

struct writer {
    uint8_t *w;
    uint32_t pos;
    bool_t fm;
    unsigned int prev;
};

static void put_word(struct writer *w, uint16_t x)
{
    w->w[w->pos/8] = x >> 8;
    w->w[w->pos/8 + 1] = x;
    w->pos += 16;
    w->prev = x & 1;
}

static void put_byte(struct writer *w, uint8_t b)
{
    unsigned int i, bit, x = 0, prev = w->prev;
    for (i = 0; i < 8; i++) {
        bit = (b >> (7 - i)) & 1;
        x = (x << 2) | ((w->fm || !(prev | bit)) << 1) | bit;
        prev = bit;
    }
    put_word(w, x);
}

uint32_t trk_make_field(uint8_t *buf, bool_t fm, uint8_t mark,
                        const uint8_t *data, unsigned int len, uint32_t *pre)
{
    struct writer w = { buf, 0, fm, 0 };
    unsigned int i;
    uint16_t crc = field_crc(fm, mark, data, len);

    for (i = 0; i < (fm ? 6 : 12); i++)
        put_byte(&w, 0x00);
    if (fm) {
        put_word(&w, (mark == 0xf8) ? 0xf56a : 0xf56f);
    } else {
        for (i = 0; i < 3; i++)
            put_word(&w, 0x4489);
        put_byte(&w, mark);
    }
    *pre = w.pos;
    for (i = 0; i < len; i++)
        put_byte(&w, data[i]);
    put_byte(&w, crc >> 8);
    put_byte(&w, crc);
    for (i = 0; i < 20; i++)
        put_byte(&w, fm ? 0xff : 0x4e);
    return w.pos;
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
