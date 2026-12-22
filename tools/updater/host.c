#include <sys/mman.h>
#include "diskio.h"
static FILE *image, *flash_out;
static uint32_t flash_page_size = FLASH_PAGE_SIZE;
static unsigned int pages_erased;
static void fpec_init(void) { }
static void canary_check(void) { }
static void fpec_page_erase(uint32_t p) { memset((void *)(uintptr_t)p, 0xff, FLASH_PAGE_SIZE); pages_erased++; }
static void fpec_write(const void *d, unsigned int n, uint32_t p) { memcpy((void *)(uintptr_t)p, d, n); }
static void msg_display(const char *p) { printf("  display [%s]\n", p); }
static void handle_fr(FRESULT fr) { if (fr) { printf("  FatFS error %d\n", fr); exit(2); } }
static int volume_readonly(void) { return 0; }
DSTATUS disk_initialize(BYTE d) { return 0; }
DSTATUS disk_status(BYTE d) { return 0; }
DRESULT disk_read(BYTE d, BYTE *b, LBA_t s, UINT n)
{
    return (fseek(image, (long)s * 512, SEEK_SET) || fread(b, 512, n, image) != n) ? RES_ERROR : RES_OK;
}
DRESULT disk_ioctl(BYTE d, BYTE c, void *b) { return RES_OK; }
#include "fs_part.c"
#include "updater_part.c"
int main(int argc, char **argv)
{
    static FATFS fs;
    void *want = (void *)0x08000000;
    if (mmap(want, 0x20000, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0) != want)
        return 4;
    memset((void *)0x08008000, 0xa5, 0x18000);
    if (!(image = fopen(argv[1], "rb")) || f_mount(&fs, "", 1))
        return 5;
    update(NULL);
    if (fail_code) printf("  display [E%02u]\n", fail_code);
    printf("  pages erased: %u\n", pages_erased);
    flash_out = fopen(argv[2], "wb");
    fwrite((void *)0x08008000, 1, 0x17800, flash_out);
    return fclose(flash_out);
}
