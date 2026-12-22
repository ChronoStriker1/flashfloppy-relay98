/*
 * track.h
 *
 * Tracks of bit cells taken apart into sectors, and data fields made up, as
 * a floppy controller reads and writes them, in FM and MFM.
 *
 * This is free and unencumbered software released into the public domain.
 * See the file COPYING for more details, or visit <http://unlicense.org>.
 */

#include "harness.h"

#define TRK_MAX_SECS 72
#define TRK_MAX_DATA 16384

struct trk_sector {
    uint8_t c, h, r, n;
    bool_t id_ok, data_ok;
    uint8_t mark; /* FB, F8 or, with no data field, 0 */
    uint32_t id_cell, data_cell; /* of the first byte after the mark */
    uint8_t *data;
};

extern struct trk_sector trk_secs[TRK_MAX_SECS];
extern uint8_t trk_cells[256*1024];
extern uint32_t trk_nr_cells;

/* Streams track @track of the image and finds its sectors, a sector whose
 * fields go past the index included: returns their number. */
unsigned int trk_read(unsigned int track, bool_t fm);

/* A data field of mark @mark as a controller writes it, from its sync bytes
 * to the gap after it, into @w: returns its length in cells, and the cells
 * before its first byte of data in @pre. */
uint32_t trk_make_field(uint8_t *w, bool_t fm, uint8_t mark,
                        const uint8_t *data, unsigned int len,
                        uint32_t *pre);

/*
 * Local variables:
 * mode: C
 * c-file-style: "Linux"
 * c-basic-offset: 4
 * tab-width: 4
 * indent-tabs-mode: nil
 * End:
 */
