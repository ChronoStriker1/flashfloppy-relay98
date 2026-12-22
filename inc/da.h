/*
 * da.h
 * 
 * Structure definitions for Direct Access protocol.
 * 
 * Written & released by Keir Fraser <keir.xen@gmail.com>
 * 
 * This is free and unencumbered software released into the public domain.
 * See the file COPYING for more details, or visit <http://unlicense.org>.
 */

#define DA_FIRST_CYL 254
#define DA_SD_FM_CYL (DA_FIRST_CYL + 0)
#define DA_DD_MFM_CYL (DA_FIRST_CYL + 1)

/* Direct-Access Mode: Returned in sector 0 of direct-access track. */
struct packed da_status_sector {
    char sig[8];
    char fw_ver[12];
    uint32_t lba_base;
    uint8_t cmd_cnt;
    uint8_t read_cnt;
    uint8_t write_cnt;
    uint8_t last_cmd_status;
    uint8_t write_locked;
    uint8_t keys_status;
    uint8_t sd_status;
    uint8_t SD_WP;
    uint8_t SD_CD;
    uint8_t nr_sec;
    uint16_t current_index;
};

/* Direct-Access Mode: Sent to us in sector 0 of direct-access track. */
struct packed da_cmd_sector {
    char sig[8];
    uint8_t cmd;
    uint8_t param[8];
};

#define DA_EXT_OFF   64
#define DA_EXT_MAGIC "FFX1"
#define DA_WINDOW    4096

#define DA_CAP_read   0x0001
#define DA_CAP_upload 0x0002
#define DA_CAP_select 0x0004
#define DA_CAP_eject  0x0008
#define DA_CAP_empty  0x0010
#define DA_CAP_idle   0x0020
#define DA_CAP_rescan 0x0040

#define DA_ST_ejected 0x01
#define DA_ST_pending 0x02
#define DA_ST_paths   0x04
#define DA_ST_rdonly  0x08
#define DA_ST_window  0x10
#define DA_ST_blank   0x20

struct packed da_ext_status {
    char magic[4];
    uint8_t len;
    uint8_t version;
    uint16_t caps;
    uint8_t state;
    uint8_t mount_error;
    uint8_t mcu;
    uint8_t display;
    uint8_t cmd;
    uint8_t result;
    uint16_t tag;
    uint32_t data_len;
    uint32_t data_crc;
    uint32_t value;
    uint16_t idle_secs;
    uint16_t ram_kb;
    char fw_ver[16];
    uint8_t zero[16];
};

#define DA_RES_arg     0x40
#define DA_RES_crc     0x41
#define DA_RES_mode    0x42
#define DA_RES_name    0x43
#define DA_RES_unknown 0x44

#define DA_FL_keep    0x01
#define DA_FL_wrprot  0x02
#define DA_FL_unready 0x04

struct packed da_ext_cmd {
    char sig[8];
    uint8_t cmd;
    uint8_t flags;
    uint16_t tag;
    uint32_t arg[3];
    char path[488];
};

struct packed da_list_entry {
    uint16_t len;
    uint8_t attr;
    uint8_t zero;
    uint32_t size;
    char name[0];
};
#define DA_ATTR_image 0x80

struct da_scratch {
    uint8_t window[DA_WINDOW];
    FIL file;
    DIR dir;
    FILINFO info;
};

enum { DA_REQ_none, DA_REQ_insert, DA_REQ_eject, DA_REQ_rescan };

void da_host_status(struct da_ext_status *st);
uint8_t da_host_request(uint8_t req, uint8_t flags, uint16_t idle_secs);
uint8_t da_host_select(struct da_scratch *s, char *path, uint8_t flags,
                       uint16_t idle_secs);
uint8_t da_host_path(struct da_scratch *s);
bool_t da_host_mountable(FILINFO *info);
void da_host_files_changed(void);

/*
 * Local variables:
 * mode: C
 * c-file-style: "Linux"
 * c-basic-offset: 4
 * tab-width: 4
 * indent-tabs-mode: nil
 * End:
 */
