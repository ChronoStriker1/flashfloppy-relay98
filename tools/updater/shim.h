#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define STM32F105 1
#define AT32F435 4
#define MCU 1
#define BOOTLOADER 1
#define FLASH_PAGE_SIZE 2048
#define ARRAY_SIZE(a) (sizeof(a) / sizeof((a)[0]))
#define min_t(t, a, b) ((t)(a) < (t)(b) ? (t)(a) : (t)(b))
#define ASSERT(p) do { if (!(p)) { printf("ASSERT %s\n", #p); exit(3); } } while (0)
#define be16toh(x) __builtin_bswap16(x)
#define printk printf
typedef char bool_t;
#define TRUE 1
#define FALSE 0
#include "ff.h"
void F_open(FIL *fp, const TCHAR *path, BYTE mode);
void F_read(FIL *fp, void *buff, UINT btr, UINT *br);
void F_lseek(FIL *fp, FSIZE_t ofs);
void F_closedir(DIR *dp);
void F_findfirst(DIR *dp, FILINFO *fno, const TCHAR *path, const TCHAR *pattern);
void F_findnext(DIR *dp, FILINFO *fno);
uint16_t crc16_ccitt(const void *buf, size_t len, uint16_t crc);
