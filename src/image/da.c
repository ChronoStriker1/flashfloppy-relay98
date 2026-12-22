/*
 * da.c
 * 
 * Direct-Access mode for host selector software.
 * 
 * Written & released by Keir Fraser <keir.xen@gmail.com>
 * 
 * This is free and unencumbered software released into the public domain.
 * See the file COPYING for more details, or visit <http://unlicense.org>.
 */

#define DA_SIG "HxCFEDA"

#define SEC_SZ 512

#define CMD_NOP          0
#define CMD_SET_LBA      1 /* p[0-3] = LBA (little endian) */
#define CMD_SET_CYL      2 /* p[0] = drive A cyl, p[1] = drive B cyl */
#define CMD_SET_RPM      3 /* p[0] = 0x00 -> default, 0xFF -> 300 RPM */
#define CMD_SELECT_IMAGE 4 /* p[0-1] = slot # (little endian) */
#define CMD_SELECT_NAME 10 /* p[] = name (c string) */

#define CMD_BEGIN  0x80
#define CMD_PATH   0x81
#define CMD_LIST   0x82
#define CMD_READ   0x83
#define CMD_CRC    0x84
#define CMD_SELECT 0x85
#define CMD_EJECT  0x86
#define CMD_INSERT 0x87
#define CMD_RESCAN 0x88
#define CMD_CREATE 0x89
#define CMD_WRITE  0x8a
#define CMD_COMMIT 0x8b
#define CMD_ABORT  0x8c

#define UPLOAD_PATH "/FFUPLOAD.TMP"
#define UPLOAD_MAX_SIZE (8*1024*1024)
#define CRC_MAX_LEN (128*1024)
#define WRITE_MAX_COPIES 31

#define FM_GAP_SYNC   6 /* Pre-Sync */
#define FM_GAP_2     11 /* Post-IDAM */
#define FM_GAP_3     58 /* Post-DAM */
#define FM_GAP_4     94 /* Pre-Index */
#define FM_GAP_4A    16 /* Post-Index */
static bool_t fm_read_track(struct image *im);
static bool_t fm_write_track(struct image *im);

#define MFM_GAP_SYNC 12 /* Pre-Sync */
#define MFM_GAP_1    50 /* Post-IAM */
#define MFM_GAP_2    22 /* Post-IDAM */
#define MFM_GAP_3    84 /* Post-DAM */
#define MFM_GAP_4   192 /* Pre-Index */
#define MFM_GAP_4A   80 /* Post-Index */
static bool_t mfm_read_track(struct image *im);
static bool_t mfm_write_track(struct image *im);

static void process_wdata(struct image *im, unsigned int sect, uint16_t crc);

static struct da_scratch *da_scratch(struct image *im)
{
    return (struct da_scratch *)(im->bufs.write_data.p + SEC_SZ + 4);
}

static void da_cache_init(struct image *im)
{
    void *start = im->da.window ? (void *)(da_scratch(im) + 1)
        : im->bufs.write_data.p + SEC_SZ + 2;
    volume_cache_init(start,
                      im->bufs.write_data.p + im->bufs.write_data.len);
}

static void da_window_open(struct image *im)
{
    if (im->da.window)
        return;
    im->da.window = TRUE;
    im->da.lba_set = FALSE;
    im->da.dass.nr_sec = DA_WINDOW / SEC_SZ;
    da_cache_init(im);
    memset(da_scratch(im), 0, sizeof(struct da_scratch));
}

static FRESULT da_open_range(struct da_scratch *s, struct da_ext_cmd *c)
{
    FRESULT fr = f_open(&s->file, c->path[0] ? c->path : UPLOAD_PATH, FA_READ);
    return (fr != FR_OK) ? fr
        : f_lseek(&s->file, min_t(FSIZE_t, c->arg[0], f_size(&s->file)));
}

static uint8_t da_list(struct image *im, struct da_ext_cmd *c)
{
    struct da_scratch *s = da_scratch(im);
    uint32_t i, len, pos = 0;
    FRESULT fr;

    memset(s->window, 0, DA_WINDOW);
    if ((fr = f_opendir(&s->dir, c->path)) != FR_OK)
        return fr;
    for (i = 0; ; i++) {
        struct da_list_entry *e = (struct da_list_entry *)&s->window[pos];
        if ((fr = f_readdir(&s->dir, &s->info)) != FR_OK)
            return fr;
        if (s->info.fname[0] == '\0')
            break;
        if (i < c->arg[0])
            continue;
        len = (sizeof(*e) + strlen(s->info.fname) + 1 + 3) & ~3;
        if ((pos + len + sizeof(e->len)) > DA_WINDOW) {
            im->da.value = i;
            break;
        }
        e->len = len;
        e->attr = s->info.fattrib & 0x3f;
        if (!(e->attr & AM_DIR) && da_host_mountable(&s->info))
            e->attr |= DA_ATTR_image;
        e->size = s->info.fsize;
        strcpy(e->name, s->info.fname);
        pos += len;
    }
    im->da.data_len = pos;
    return 0;
}

static uint8_t da_read(struct image *im, struct da_ext_cmd *c)
{
    struct da_scratch *s = da_scratch(im);
    FRESULT fr;
    UINT nr;

    if (c->arg[1] > DA_WINDOW)
        return DA_RES_arg;
    if (((fr = da_open_range(s, c)) != FR_OK)
        || ((fr = f_read(&s->file, s->window, c->arg[1], &nr)) != FR_OK))
        return fr;
    memset(&s->window[nr], 0, DA_WINDOW - nr);
    im->da.data_len = nr;
    im->da.value = f_size(&s->file);
    return 0;
}

static uint8_t da_crc(struct image *im, struct da_ext_cmd *c)
{
    struct da_scratch *s = da_scratch(im);
    uint32_t crc = c->arg[2], todo = c->arg[1];
    FRESULT fr;
    UINT nr;

    if (todo > CRC_MAX_LEN)
        return DA_RES_arg;
    da_cache_init(im);
    if ((fr = da_open_range(s, c)) != FR_OK)
        return fr;
    if (todo > (f_size(&s->file) - f_tell(&s->file)))
        return DA_RES_arg;
    while (todo) {
        fr = f_read(&s->file, s->window, min_t(UINT, todo, DA_WINDOW), &nr);
        if (fr != FR_OK)
            return fr;
        if (nr == 0)
            return FR_INT_ERR;
        crc = crc32_ieee(s->window, nr, crc);
        todo -= nr;
    }
    im->da.value = crc;
    return 0;
}

static uint8_t da_create(struct image *im, struct da_ext_cmd *c)
{
    struct da_scratch *s = da_scratch(im);
    uint32_t size = c->arg[0];
    FRESULT fr;

    if ((size == 0) || (size > UPLOAD_MAX_SIZE))
        return DA_RES_arg;
    fr = f_open(&s->file, UPLOAD_PATH, FA_CREATE_ALWAYS | FA_WRITE);
    if (fr != FR_OK)
        return fr;
    fr = f_lseek(&s->file, size);
    if ((fr == FR_OK) && (f_tell(&s->file) != size))
        fr = FR_DISK_FULL;
    if (fr == FR_OK)
        fr = f_close(&s->file);
    if (fr != FR_OK)
        f_unlink(UPLOAD_PATH);
    return fr;
}

static uint8_t da_write(struct image *im, struct da_ext_cmd *c)
{
    struct da_scratch *s = da_scratch(im);
    uint8_t *check = im->bufs.write_data.p;
    uint32_t off = c->arg[0], len = c->arg[1], copies = c->flags + 1;
    uint32_t i, j;
    FRESULT fr;
    UINT nr;

    if ((len == 0) || (len > DA_WINDOW) || (copies > WRITE_MAX_COPIES + 1))
        return DA_RES_arg;
    if (crc32_ieee(s->window, len, 0) != c->arg[2])
        return DA_RES_crc;
    fr = f_open(&s->file, UPLOAD_PATH, FA_READ | FA_WRITE | FA_OPEN_EXISTING);
    if (fr != FR_OK)
        return fr;
    if ((off > f_size(&s->file)) || (len*copies > f_size(&s->file) - off))
        return DA_RES_arg;
    s->file.dir_ptr = NULL;
    if ((fr = f_lseek(&s->file, off)) != FR_OK)
        return fr;
    for (i = 0; i < copies; i++)
        if ((fr = f_write(&s->file, s->window, len, &nr)) != FR_OK)
            return fr;
    if ((fr = f_sync(&s->file)) != FR_OK)
        return fr;

    da_cache_init(im);
    if ((fr = f_open(&s->file, UPLOAD_PATH, FA_READ)) != FR_OK
        || (fr = f_lseek(&s->file, off)) != FR_OK)
        return fr;
    for (i = 0; i < copies; i++) {
        for (j = 0; j < len; j += nr) {
            fr = f_read(&s->file, check, min_t(UINT, len - j, SEC_SZ), &nr);
            if (fr != FR_OK)
                return fr;
            if ((nr == 0) || memcmp(check, &s->window[j], nr))
                return FR_DISK_ERR;
        }
    }
    return 0;
}

static uint8_t da_commit(struct image *im, struct da_ext_cmd *c)
{
    struct da_scratch *s = da_scratch(im);
    char *name = strrchr(c->path, '/') + 1;
    FRESULT fr;

    if (strlen(name) > FF_MAX_LFN)
        return FR_INVALID_NAME;
    if ((fr = f_stat(UPLOAD_PATH, &s->info)) != FR_OK)
        return fr;
    if (s->info.fsize != c->arg[0])
        return DA_RES_arg;
    strcpy(s->info.fname, name);
    if (!da_host_mountable(&s->info))
        return DA_RES_name;
    if ((fr = f_rename(UPLOAD_PATH, c->path)) == FR_OK)
        da_host_files_changed();
    return fr;
}

static uint8_t da_ext_command(struct image *im, struct da_ext_cmd *c)
{
    struct da_scratch *s = da_scratch(im);
    FRESULT fr;

    if (im->sync != SYNC_mfm)
        return DA_RES_mode;
    da_window_open(im);

    c->path[sizeof(c->path)-1] = '\0';
    switch (c->cmd) {
    case CMD_READ:
    case CMD_CRC:
        if (c->path[0] == '\0')
            break;
    case CMD_LIST:
    case CMD_SELECT:
    case CMD_COMMIT:
        if (c->path[0] != '/')
            return DA_RES_arg;
        break;
    }

    switch (c->cmd) {
    case CMD_CREATE:
    case CMD_WRITE:
    case CMD_COMMIT:
    case CMD_ABORT:
    case CMD_SELECT:
        if (volume_readonly())
            return FR_WRITE_PROTECTED;
        break;
    }

    switch (c->cmd) {
    case CMD_BEGIN:
        memset(s->window, 0, DA_WINDOW);
        im->da.value = DA_WINDOW;
        return 0;
    case CMD_PATH:
        memset(s->window, 0, DA_WINDOW);
        if ((fr = da_host_path(s)) == FR_OK)
            im->da.data_len = strlen((char *)s->window) + 1;
        return fr;
    case CMD_LIST:
        return da_list(im, c);
    case CMD_READ:
        return da_read(im, c);
    case CMD_CRC:
        return da_crc(im, c);
    case CMD_SELECT:
        return da_host_select(s, c->path, c->flags, c->arg[0]);
    case CMD_EJECT:
        return da_host_request(DA_REQ_eject, c->flags, 0);
    case CMD_INSERT:
        return da_host_request(DA_REQ_insert, c->flags, c->arg[0]);
    case CMD_RESCAN:
        return da_host_request(DA_REQ_rescan, 0, 0);
    case CMD_CREATE:
        return da_create(im, c);
    case CMD_WRITE:
        return da_write(im, c);
    case CMD_COMMIT:
        return da_commit(im, c);
    case CMD_ABORT:
        fr = f_unlink(UPLOAD_PATH);
        return (fr == FR_NO_FILE) ? FR_OK : fr;
    }
    return DA_RES_unknown;
}

static void da_ext_process(struct image *im, struct da_ext_cmd *c)
{
    uint16_t tag = c->tag;
    uint8_t cmd = c->cmd;

    im->da.data_len = im->da.value = 0;
    im->da.result = da_ext_command(im, c);
    im->da.data_crc = im->da.data_len
        ? crc32_ieee(da_scratch(im)->window, im->da.data_len, 0) : 0;
    im->da.cmd = cmd;
    im->da.tag = tag;
    im->da.dass.last_cmd_status = im->da.result ? 1 : 0;
    printk("D-A Ext %02x: %02x\n", cmd, im->da.result);
}

static void da_ext_fill_status(struct image *im, struct da_ext_status *st)
{
    memcpy(st->magic, DA_EXT_MAGIC, sizeof(st->magic));
    st->len = sizeof(*st);
    st->version = 1;
    st->caps = DA_CAP_read | DA_CAP_upload | DA_CAP_select | DA_CAP_eject
        | DA_CAP_empty | DA_CAP_idle | DA_CAP_rescan;
    st->mcu = (MCU == MCU_at32f435) ? 3 : is_artery_mcu ? 2 : 1;
    st->display = display_type;
    st->cmd = im->da.cmd;
    st->result = im->da.result;
    st->tag = im->da.tag;
    st->data_len = im->da.data_len;
    st->data_crc = im->da.data_crc;
    st->value = im->da.value;
    st->ram_kb = ram_kb;
    snprintf(st->fw_ver, sizeof(st->fw_ver), "%s", fw_ver);
    da_host_status(st);
    if (volume_readonly())
        st->state |= DA_ST_rdonly;
    if (im->da.window)
        st->state |= DA_ST_window;
}

static unsigned int enc_sec_sz(struct image *im)
{
    return im->da.idam_sz + im->da.dam_sz;
}

static void da_seek_track(struct image *im, uint16_t track)
{
    struct da_status_sector *dass = &im->da.dass;
    bool_t version_override = (ff_cfg.da_report_version[0] != '\0');

    track &= ~1; /* force side 0 */
    if (im->cur_track == track)
        return;
    im->cur_track = track;

    switch (display_type) {
    case DT_LED_7SEG:
        led_7seg_write_string((led_7seg_nr_digits() == 3) ? "D-A" : "DA");
        break;
    case DT_LCD_OLED:
        lcd_write(0, 0, -1, "*Direct Access*");
        break;
    }

    memset(&im->da, 0, sizeof(im->da));
    da_cache_init(im);

    snprintf(dass->sig, sizeof(dass->sig), "%s", DA_SIG);
    snprintf(dass->fw_ver, sizeof(dass->fw_ver),
             version_override ? "%s" : "FF-%s",
             version_override ? ff_cfg.da_report_version : fw_ver);
    dass->current_index = get_slot_nr();

    switch (im->cur_track>>1) {
    case DA_SD_FM_CYL:
        dass->nr_sec = 4;
        im->sync = SYNC_fm;
        im->write_bc_ticks = sampleclk_us(1000) / ff_cfg.da_rate;
        break;
    default:
        dass->nr_sec = 8;
        im->sync = SYNC_mfm;
        im->write_bc_ticks = sampleclk_us(500) / ff_cfg.da_rate;
        break;
    }

    im->ticks_per_cell = im->write_bc_ticks * 16;
}

static void da_setup_track(
    struct image *im, uint16_t track, uint32_t *start_pos)
{
    struct image_buf *rd = &im->bufs.read_data;
    struct image_buf *bc = &im->bufs.read_bc;
    uint32_t decode_off, start_ticks = start_pos ? *start_pos : 0;
    unsigned int nsec;

    da_seek_track(im, track);

    nsec = im->da.dass.nr_sec + 1;
    switch (im->sync) {
    case SYNC_fm:
        im->da.idx_sz = FM_GAP_4A;
        im->da.idam_sz = FM_GAP_SYNC + 5 + 2 + FM_GAP_2;
        im->da.dam_sz = FM_GAP_SYNC + 1 + SEC_SZ + 2 + FM_GAP_3;
        im->tracklen_bc = FM_GAP_4;
        break;
    default:
        im->da.idx_sz = MFM_GAP_4A + MFM_GAP_SYNC + 4 + MFM_GAP_1;
        im->da.idam_sz = MFM_GAP_SYNC + 8 + 2 + MFM_GAP_2;
        im->da.dam_sz = MFM_GAP_SYNC + 4 + SEC_SZ + 2 + MFM_GAP_3;
        im->tracklen_bc = MFM_GAP_4;
        break;
    }

    im->tracklen_bc += enc_sec_sz(im) * nsec;
    im->tracklen_bc += im->da.idx_sz;
    im->tracklen_bc *= 16;

    im->stk_per_rev = stk_sampleclk(im->tracklen_bc * im->write_bc_ticks);

    im->da.trk_sec = 0;

    im->cur_bc = (start_ticks * 16) / im->ticks_per_cell;
    im->cur_bc &= ~15;
    if (im->cur_bc >= im->tracklen_bc)
        im->cur_bc = 0;
    im->cur_ticks = im->cur_bc * im->ticks_per_cell;
    im->ticks_since_flux = 0;

    decode_off = im->cur_bc / 16;
    if (decode_off < im->da.idx_sz) {
        im->da.decode_pos = 0;
    } else {
        decode_off -= im->da.idx_sz;
        im->da.decode_pos = decode_off / enc_sec_sz(im);
        if (im->da.decode_pos < nsec) {
            im->da.trk_sec = im->da.decode_pos;
            im->da.decode_pos = im->da.decode_pos * 2 + 1;
            decode_off %= enc_sec_sz(im);
            if (decode_off >= im->da.idam_sz) {
                decode_off -= im->da.idam_sz;
                im->da.decode_pos++;
            }
        } else {
            im->da.decode_pos = nsec * 2 + 1;
            decode_off -= nsec * enc_sec_sz(im);
       }
    }

    rd->prod = rd->cons = 0;
    bc->prod = bc->cons = 0;

    if (start_pos) {
        image_read_track(im);
        bc->cons = decode_off * 16;
        *start_pos = start_ticks;
    }
}

static bool_t da_read_track(struct image *im)
{
    struct da_status_sector *dass = &im->da.dass;
    struct image_buf *rd = &im->bufs.read_data;
    uint8_t *buf = rd->p;

    if (rd->prod == rd->cons) {
        uint8_t sec = im->da.trk_sec;
        if (sec == 0) {
            struct da_status_sector *da = (struct da_status_sector *)buf;
            memset(da, 0, SEC_SZ);
            memcpy(da, dass, sizeof(*dass));
            da_ext_fill_status(
                im, (struct da_ext_status *)(buf + DA_EXT_OFF));
            dass->read_cnt++;
        } else if (im->da.window) {
            memcpy(buf, &da_scratch(im)->window[(sec-1)*SEC_SZ], SEC_SZ);
        } else if (dass->lba_base == ~0u) {
            memset(buf, 0, SEC_SZ);
            if (sec == 1)
                strcpy((char *)buf, im->slot->name);
        } else {
            if (disk_read(0, buf, dass->lba_base+sec-1, 1) != RES_OK)
                F_die(FR_DISK_ERR);
        }
        rd->prod++;
        if (++im->da.trk_sec >= (dass->nr_sec + 1))
            im->da.trk_sec = 0;
    }

    return (im->sync == SYNC_fm) ? fm_read_track(im) : mfm_read_track(im);
}

static bool_t fm_read_track(struct image *im)
{
    struct da_status_sector *dass = &im->da.dass;
    struct image_buf *bc = &im->bufs.read_bc;
    struct image_buf *rd = &im->bufs.read_data;
    uint8_t *buf = rd->p;
    uint16_t *bc_b = bc->p;
    uint32_t bc_len, bc_mask, bc_space, bc_p, bc_c;
    uint16_t crc;
    unsigned int i;

    /* Generate some FM if there is space in the raw-bitcell ring buffer. */
    bc_p = bc->prod / 16; /* FM words */
    bc_c = bc->cons / 16; /* FM words */
    bc_len = bc->len / 2; /* FM words */
    bc_mask = bc_len - 1;
    bc_space = bc_len - (uint16_t)(bc_p - bc_c);
    if (bc_space < im->da.dam_sz)
        return FALSE;

#define emit_raw(r) ({                          \
    uint16_t _r = (r);                          \
    bc_b[bc_p++ & bc_mask] = htobe16(_r); })
#define emit_byte(b) emit_raw(bintomfm(b) | 0xaaaa)
    if (im->da.decode_pos == 0) {
        /* Post-index track gap */
        for (i = 0; i < FM_GAP_4A; i++)
            emit_byte(0xff);
    } else if (im->da.decode_pos == (1 + (dass->nr_sec + 1) * 2)) {
        /* Pre-index track gap */
        for (i = 0; i < FM_GAP_4; i++)
            emit_byte(0xff);
        im->da.decode_pos = -1;
    } else if (im->da.decode_pos & 1) {
        /* IDAM */
        uint8_t cyl = 254, hd = 0, sec = (im->da.decode_pos-1) >> 1, no = 2;
        uint8_t idam[5] = { 0xfe, cyl, hd, sec, no };
        for (i = 0; i < FM_GAP_SYNC; i++)
            emit_byte(0x00);
        emit_raw(fm_sync(idam[0], FM_SYNC_CLK));
        for (i = 1; i < 5; i++)
            emit_byte(idam[i]);
        crc = crc16_ccitt(idam, sizeof(idam), 0xffff);
        emit_byte(crc >> 8);
        emit_byte(crc);
        for (i = 0; i < FM_GAP_2; i++)
            emit_byte(0xff);
    } else {
        /* DAM */
        uint8_t dam[1] = { 0xfb };
        for (i = 0; i < FM_GAP_SYNC; i++)
            emit_byte(0x00);
        emit_raw(fm_sync(dam[0], FM_SYNC_CLK));
        for (i = 0; i < SEC_SZ; i++)
            emit_byte(buf[i]);
        crc = crc16_ccitt(buf, SEC_SZ, FM_DAM_CRC);
        emit_byte(crc >> 8);
        emit_byte(crc);
        for (i = 0; i < FM_GAP_3; i++)
            emit_byte(0xff);
        rd->cons++;
    }
#undef emit_raw
#undef emit_byte

    im->da.decode_pos++;
    bc->prod = bc_p * 16;

    return TRUE;
}

static bool_t mfm_read_track(struct image *im)
{
    struct da_status_sector *dass = &im->da.dass;
    struct image_buf *bc = &im->bufs.read_bc;
    struct image_buf *rd = &im->bufs.read_data;
    uint8_t *buf = rd->p;
    uint16_t *bc_b = bc->p;
    uint32_t bc_len, bc_mask, bc_space, bc_p, bc_c;
    uint16_t pr, crc;
    unsigned int i;

    /* Generate some MFM if there is space in the raw-bitcell ring buffer. */
    bc_p = bc->prod / 16; /* MFM words */
    bc_c = bc->cons / 16; /* MFM words */
    bc_len = bc->len / 2; /* MFM words */
    bc_mask = bc_len - 1;
    bc_space = bc_len - (uint16_t)(bc_p - bc_c);
    if (bc_space < im->da.dam_sz)
        return FALSE;

    pr = be16toh(bc_b[(bc_p-1) & bc_mask]);
#define emit_raw(r) ({                                   \
    uint16_t _r = (r);                                   \
    bc_b[bc_p++ & bc_mask] = htobe16(_r & ~(pr << 15));  \
    pr = _r; })
#define emit_byte(b) emit_raw(bintomfm(b))
    if (im->da.decode_pos == 0) {
        /* IAM */
        for (i = 0; i < MFM_GAP_4A; i++)
            emit_byte(0x4e);
        for (i = 0; i < MFM_GAP_SYNC; i++)
            emit_byte(0x00);
        for (i = 0; i < 3; i++)
            emit_raw(0x5224);
        emit_byte(0xfc);
        for (i = 0; i < MFM_GAP_1; i++)
            emit_byte(0x4e);
    } else if (im->da.decode_pos == (1 + (dass->nr_sec + 1) * 2)) {
        /* Track gap. */
        for (i = 0; i < MFM_GAP_4; i++)
            emit_byte(0x4e);
        im->da.decode_pos = -1;
    } else if (im->da.decode_pos & 1) {
        /* IDAM */
        uint8_t cyl = 255, hd = 0, sec = (im->da.decode_pos-1) >> 1, no = 2;
        uint8_t idam[8] = { 0xa1, 0xa1, 0xa1, 0xfe, cyl, hd, sec, no };
        for (i = 0; i < MFM_GAP_SYNC; i++)
            emit_byte(0x00);
        for (i = 0; i < 3; i++)
            emit_raw(0x4489);
        for (; i < 8; i++)
            emit_byte(idam[i]);
        crc = crc16_ccitt(idam, sizeof(idam), 0xffff);
        emit_byte(crc >> 8);
        emit_byte(crc);
        for (i = 0; i < MFM_GAP_2; i++)
            emit_byte(0x4e);
    } else {
        /* DAM */
        uint8_t dam[4] = { 0xa1, 0xa1, 0xa1, 0xfb };
        for (i = 0; i < MFM_GAP_SYNC; i++)
            emit_byte(0x00);
        for (i = 0; i < 3; i++)
            emit_raw(0x4489);
        emit_byte(dam[3]);
        for (i = 0; i < SEC_SZ; i++)
            emit_byte(buf[i]);
        crc = crc16_ccitt(buf, SEC_SZ, MFM_DAM_CRC);
        emit_byte(crc >> 8);
        emit_byte(crc);
        for (i = 0; i < MFM_GAP_3; i++)
            emit_byte(0x4e);
        rd->cons++;
    }
#undef emit_raw
#undef emit_byte

    im->da.decode_pos++;
    bc->prod = bc_p * 16;

    return TRUE;
}

static bool_t da_write_track(struct image *im)
{
    return (im->sync == SYNC_fm) ? fm_write_track(im) : mfm_write_track(im);
}

static bool_t fm_write_track(struct image *im)
{
    bool_t flush;
    struct write *write = get_write(im, im->wr_cons);
    struct image_buf *wr = &im->bufs.write_bc;
    uint16_t *buf = wr->p;
    unsigned int bufmask = (wr->len / 2) - 1;
    uint8_t *wrbuf = im->bufs.write_data.p;
    uint32_t c = wr->cons / 16, p = wr->prod / 16;
    uint32_t base = write->start / im->ticks_per_cell; /* in data bytes */
    unsigned int sect;
    uint16_t sync;
    uint8_t x;

    /* If we are processing final data then use the end index, rounded up. */
    barrier();
    flush = (im->wr_cons != im->wr_bc);
    if (flush)
        p = (write->bc_end + 15) / 16;

    while ((int16_t)(p - c) >= (2 + SEC_SZ + 2)) {

        if (buf[c++ & bufmask] != 0xaaaa)
            continue;
        sync = buf[c & bufmask];
        if (mfmtobin(sync >> 1) != FM_SYNC_CLK)
            continue;
        x = mfmtobin(sync);
        c++;

        if (x != 0xfb)
            continue;

        sect = (base - im->da.idx_sz - im->da.idam_sz + enc_sec_sz(im)/2)
            / enc_sec_sz(im);

        mfm_ring_to_bin(buf, bufmask, c, wrbuf, SEC_SZ + 2);
        c += SEC_SZ + 2;

        process_wdata(im, sect, FM_DAM_CRC);
    }

    wr->cons = c * 16;

    return flush;
}

static bool_t mfm_write_track(struct image *im)
{
    bool_t flush;
    struct write *write = get_write(im, im->wr_cons);
    struct image_buf *wr = &im->bufs.write_bc;
    uint16_t *buf = wr->p;
    unsigned int bufmask = (wr->len / 2) - 1;
    uint8_t *wrbuf = im->bufs.write_data.p;
    uint32_t c = wr->cons / 16, p = wr->prod / 16;
    uint32_t base = write->start / im->ticks_per_cell; /* in data bytes */
    unsigned int sect;
    uint16_t crc;
    uint8_t x;

    /* If we are processing final data then use the end index, rounded up. */
    barrier();
    flush = (im->wr_cons != im->wr_bc);
    if (flush)
        p = (write->bc_end + 15) / 16;

    while ((int16_t)(p - c) > 128) {

        uint32_t sc = c;

        if (be16toh(buf[c++ & bufmask]) != 0x4489)
            continue;
        if ((x = mfmtobin(buf[c & bufmask])) == 0xa1)
            continue;
        c++;

        switch (x) {

        case 0x01: /* Named Sector */ {
            uint8_t header[5] = { 0xa1, 0xa1, 0xa1, 0x01, 0x00 };
            sect = header[4] = mfmtobin(buf[c++ & bufmask]);
            crc = crc16_ccitt(header, 5, 0xffff);
            break;
        }

        case 0xfb: /* Ordinary Sector */ {
            sect = (base - im->da.idx_sz - im->da.idam_sz + enc_sec_sz(im)/2)
                / enc_sec_sz(im);
            crc = MFM_DAM_CRC;
            break;
        }

        default: /* Unknown sector type */
            continue;

        }

        if ((int16_t)(p - c) < (SEC_SZ + 2)) {
            c = sc;
            goto out;
        }

        mfm_ring_to_bin(buf, bufmask, c, wrbuf, SEC_SZ + 2);
        c += SEC_SZ + 2;

        process_wdata(im, sect, crc);
    }

out:
    wr->cons = c * 16;
    return flush;
}

static void process_wdata(struct image *im, unsigned int sect, uint16_t crc)
{
    struct da_status_sector *dass = &im->da.dass;
    uint8_t *wrbuf = im->bufs.write_data.p;
    unsigned int i;
    time_t t;

    crc = crc16_ccitt(wrbuf, SEC_SZ + 2, crc);
    if ((crc != 0) || (sect > dass->nr_sec)) {
        printk("D-A Bad Sector: CRC %04x, ID %u\n", crc, sect);
        return;
    }

    if (sect == 0) {
        struct da_cmd_sector *dac = (struct da_cmd_sector *)wrbuf;
        dass->cmd_cnt++;
        dass->last_cmd_status = 1; /* error */
        if (strcmp(dass->sig, dac->sig)) {
            dac->sig[7] = '\0';
            printk("D-A Bad Sig: '%s'\n", dac->sig);
            return;
        }
        if (dac->cmd >= CMD_BEGIN) {
            da_ext_process(im, (struct da_ext_cmd *)wrbuf);
            return;
        }
        switch (dac->cmd) {
        case CMD_NOP:
            dass->last_cmd_status = 0; /* ok */
            break;
        case CMD_SET_LBA:
            for (i = 0; i < 4; i++) {
                dass->lba_base <<= 8;
                dass->lba_base |= dac->param[3-i];
            }
            dass->nr_sec = dac->param[5] ?: (im->sync == SYNC_fm) ? 4 : 8;
            printk("D-A LBA %08x, nr=%u\n", dass->lba_base, dass->nr_sec);
            dass->last_cmd_status = 0; /* ok */
            im->da.lba_set = TRUE;
            im->da.window = FALSE;
            break;
        case CMD_SET_CYL:
            printk("D-A Cyl A=%u B=%u\n", dac->param[0], dac->param[1]);
            for (i = 0; i < 2; i++)
                floppy_set_cyl(i, dac->param[i]);
            dass->last_cmd_status = 0; /* ok */
            break;
        case CMD_SELECT_IMAGE: {
            uint16_t index = dac->param[0] | ((uint16_t)dac->param[1] << 8);
            bool_t ok = set_slot_nr(index);
            printk("D-A Img %u -> %u (%s)\n",
                   dass->current_index, index, ok ? "OK" : "Bad");
            if (ok) {
                dass->current_index = index;
                dass->last_cmd_status = 0;
            }
            break;
        }
        case CMD_SELECT_NAME: {
            char *name = (char *)dac->param;
            name[FF_MAX_LFN] = '\0';
            printk("D-A Img By Name \"%s\"\n", name);
            if (set_slot_name(name))
                dass->last_cmd_status = 0;
            break;
        }
        default:
            printk("Unexpected DA Cmd %02x\n", dac->cmd);
            break;
        }
    } else if (im->da.window) {
        dass->write_cnt++;
        memcpy(&da_scratch(im)->window[(sect-1)*SEC_SZ], wrbuf, SEC_SZ);
    } else if (dass->lba_base != ~0u) {
        uint32_t lba = dass->lba_base + sect - 1;
        printk("Write %08x+%u... ", dass->lba_base, sect-1);
        if (!im->da.lba_set) {
            printk("before LBA set\n");
            return;
        }
        if (!lba_within_fat_volume(lba)) {
            printk("out of bounds\n");
            return;
        }
        /* All good: write out to mass storage. */
        dass->write_cnt++;
        t = time_now();
        if (disk_write(0, wrbuf, lba, 1) != RES_OK)
            F_die(FR_DISK_ERR);
        printk("%u us\n", time_diff(t, time_now()) / TIME_MHZ);
    }
}

const struct image_handler da_image_handler = {
    .setup_track = da_setup_track,
    .read_track = da_read_track,
    .rdata_flux = bc_rdata_flux,
    .write_track = da_write_track,
};

/*
 * Local variables:
 * mode: C
 * c-file-style: "Linux"
 * c-basic-offset: 4
 * tab-width: 4
 * indent-tabs-mode: nil
 * End:
 */
