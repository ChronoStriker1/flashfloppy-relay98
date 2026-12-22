# What differs from upstream FlashFloppy

## Base

The base is upstream `master` at c4cbabf, 173 commits after v3.44. Compared with
the v3.44 release it has unit tests, an emulator of the whole drive (`ffemu`)
and more free flash, and all three were needed for this work. The official
v3.44 and v3.42 files are the fallback.

Upstream itself changed the order of images after v3.44: by name without the
extension, then by extension. `00SAFE.HDM` now comes before `00SAFE.blank.img`,
and v3.42 has them the other way round. Slot numbers from v3.42 may therefore
mean another image. Selecting by name is not affected.

## Changes

| Change | Where | Behaviour without a host that uses it |
|---|---|---|
| Host control over the floppy cable: list, read, check, select by path, eject, insert, rescan, upload. See [DIRECT_ACCESS.md](DIRECT_ACCESS.md) | `src/image/da.c`, `src/main.c` | None. It answers only on cylinders 254 and 255 |
| Direct Access also answers with no image mounted | `src/main.c`, `src/floppy.c` | None |
| An image selected by the host is recorded as ejected unless asked otherwise | `src/main.c` | None |
| `By host` and `Ejected by host` on the display | `src/main.c` | None |
| The drive stays ready until a seek out of Direct Access has ended | `src/main.c` | The image returns 50 ms later than before |
| `da-rate` in FF.CFG: Direct Access at 250, 300 or 500 kbps | `src/image/da.c` | None. The default is 250, as before |
| `dd-rate` in FF.CFG: double-density images at 360 RPM, and D88 ones, at 250 or 300 kbps | `src/image/img.c` | None. The default is 250, as before |
| D88 images, read and write | `src/image/img.c` | Files ending in `.d88` now appear in the menu |
| Folder paths in IMAGE_A.CFG and INIT_A.CFG also work on 3-digit displays | `src/main.c` | They used to be refused there |
| The end of a sector is no longer lost on writes to image files whose sectors do not start at a multiple of 512 bytes | `src/image/img.c` | A fix. HDM, FDI with a 4096-byte header and IMG were never affected |

No existing option of FF.CFG changed its meaning. Older firmware ignores the two
new ones.

## Settings for the PC-9821 Cu10

Its controller reads double density at 300 kbps and cannot read 250.

| Option | Value | Why |
|---|---|---|
| `dd-rate` | `300` | 640 kB and 720 kB images are unreadable at 250 |
| `da-rate` | `500` | Read in the high-density mode, where the BIOS does not double the cylinder number. `300` also works, in the double-density mode |

The disk described below settled this on the real machine on 22 December 2026,
with stock v3.42 in the drive:

| Cylinder | BIOS mode | Read | Write and read back |
|---|---|---|---|
| 73, as `da-rate = 500` | 90h | Yes | Yes |
| 72, as `da-rate = 300` | 10h | Yes | Yes |
| 70, 71, as `dd-rate = 300` | 10h | Yes | Not tried |
| 74, as stock Direct Access | 10h | No, E0h | Not tried |
| 1, 75, 76, as 1.2 MB images | 90h | Yes | Not tried |
| 0, unformatted | Both | No, E0h | Not tried |

A reset with this disk in the drive went on to the CF card by itself and reached
the library after 47 seconds, against 35 to 36 with an empty drive.

### r98-1 on the real machine

Installed and tested on 22 December 2026, in a GoTEK SFR1M44-U100 with an
AT32F415 and a 128x32 OLED:

| Check | Result |
|---|---|
| Cold start with the stick in | Reaches the library in the same time as with v3.42 |
| The cylinders in the table above, reading | Same as with v3.42 |
| Direct Access in mode 90h at `da-rate = 500` | Answers at the first read, every time |
| First command after leaving Direct Access | 60h, not ready, once. The next one works |
| LIST | All names and sizes right |
| SELECT of an HDM and of an IMG with `IMG.CFG` | Mounted, contents right |
| EJECT | Cylinders 0 and 1 give E0h, and the drive stays ready |
| INSERT | The image is back, contents right |
| Stock commands: list and select by name | Work, 12 to 19 seconds each with the Relay98 client |

Not tested on the machine yet: a reset under r98-1, a reset while ejected,
uploads, idle eject, RESCAN, D88 images and Windows 98.

## Testing the data rates on stock firmware

`scripts/rate_disk.py` turns a safe startup disk into one that also tests data
rates, so that they are known before anything is flashed. It needs an image of
1,261,568 bytes whose cylinders 70 to 76 are empty.

```sh
python3 scripts/rate_disk.py 00SAFE.HDM <folder>
```

This makes `00SAFE.r300.img` and `IMG.CFG`. Both go in the top folder of the
stick, or `IMG.CFG` into the folder `FF` if there is one. Cylinders 0 to 69 come
off the drive bit for bit as those of the original, so the disk boots the same.

| Cylinder | Sectors | Data rate | Turn | Stands for |
|---|---|---|---|---|
| 70, 71 | 1 to 8, 512 bytes | 300 kbps | 167 ms | 640 kB image with `dd-rate = 300` |
| 72 | 0 to 8, 512 bytes | 300 kbps | 167 ms | Direct Access with `da-rate = 300` |
| 73 | 0 to 8, 512 bytes | 500 kbps | 100 ms | Direct Access with `da-rate = 500` |
| 74 | 0 to 8, 512 bytes | 250 kbps | 200 ms | Direct Access of stock firmware |
| 75, 76 | 1 to 8, 1024 bytes | 500 kbps | 167 ms | Any 1.2 MB image |

Each sector begins with a line of text such as
`CYL 73 HEAD 0 SECTOR 4 RATE 500 RPM 600`. The script prints where each track is
in the file. Read head 0. To test writing, write sector 0 of head 1, read it
back, and compare. The image must not be read-only for that.

With `--blank-first`, cylinder 0 is unformatted on both sides and its 16,384
bytes are left out of the file, so nothing can boot from the disk:

```sh
python3 scripts/rate_disk.py --blank-first 00SAFE.HDM <folder>
```

Cylinder 1 is then at the start of the file, and the other cylinders keep their
contents. Writes to cylinder 0 are dropped. The file name and tag are the same,
but each `IMG.CFG` fits only its own file. Without the right one the drive shows
`E31` and stays empty.

A drive that reads cylinder 73 can use `da-rate = 500`, and one that reads
cylinder 72 can use `da-rate = 300`.

## Memory

The main stack is 1536 bytes, not 1024. Direct Access runs file operations from
deep inside the drive code, and the worst case found by analysing the compiled
program is 1272 bytes, plus 32 for an interrupt. With 32 kB of RAM this leaves
12.5 kB for image buffers. An image in more than about 290 fragments on the
stick no longer mounts on such a drive. Stock mounts up to about 354.

## D88 notes

- Sectors with a deleted mark, a bad ID or data checksum, an unusual ID, a
  repeated ID or mixed sizes appear to the PC as they do on the original disk.
- A track with both FM and MFM sectors appears wholly in the density of its
  first sector.
- Sectors stored with no data are left out. At most 64 sectors of a track are
  used.
- Only the first disk of a file that holds several is used.
- Writing changes sector data only. A sector stored as bad stays bad.
- 2HD tracks turn at 360 RPM. Tracks too long for that, such as 18 sectors of
  512 bytes, turn at 300 RPM. 2DD and 2D tracks turn at 300 RPM with
  `dd-rate = 250` and at 360 RPM with `dd-rate = 300`. A 2D image takes two head
  steps to a cylinder, as a 40-track disk does in an 80-track drive.
- NFD, DCP, DCU and FDD images are not supported.

## Tests

`make tests VER=<version>` runs everything. New here are `tests/test_da.c`,
`tests/test_d88.c`, `tests/test_imgcfg.c`, `tests/integration/test_da.py` and
`tests/integration/test_d88.py`. With the unit test program, `D88_DIR=<folder>`
reads and writes every D88 file in that folder, in memory only, and
`RATE_DIR=<folder>` checks what `scripts/rate_disk.py` made there.
