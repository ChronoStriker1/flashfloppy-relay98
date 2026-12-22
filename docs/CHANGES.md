# Changes from upstream

The base is commit `c4cbabf` of the upstream branch `master`, 173 commits after
v3.44. It was chosen over the v3.44 release because it has unit tests, an
emulator of the whole drive (`ffemu`) and more free flash.

`git diff c4cbabf r98-1` shows everything that is in the installed firmware.
Later commits changed documents, scripts and tools only.

## Firmware

| Change | Why | Where | Effect without a host that uses it |
|---|---|---|---|
| Commands 80h to 8Ch on the Direct Access track, and a status block that announces them. See [DIRECT_ACCESS.md](DIRECT_ACCESS.md) | The host could only select an image. It could not see folders, eject, upload, or check a file | `src/image/da.c`, `src/main.c`, `inc/da.h`, `src/crc.c` | None. The drive answers only on cylinders 254 and 255 |
| Direct Access also answers with no image mounted and on error screens | An ejected drive could be brought back only with its buttons | `src/main.c`, `src/floppy.c` | None |
| A drive emptied by the host stays ready, with a blank disk | The BIOS of the Cu10 returns an error before it steps a drive that is not ready, so it could never reach the command track again | `src/main.c` | None |
| An image selected by the host is recorded as ejected unless asked otherwise | A crash should not leave an image that boots at the next power-on | `src/main.c` | None |
| Idle eject, if the host asks for it | The same, for a host that stops working | `src/main.c` | None |
| `By host` and `Ejected by host` on the display | To see why the drive changed by itself | `src/main.c` | None |
| The drive stays ready until a seek out of Direct Access has ended | Mounting the image again in the middle of the seek made the drive not ready, and the BIOS gave up | `src/main.c` | The image returns 50 ms later than before |
| Option `da-rate`: the command track at 250, 300 or 500 kbps | The Cu10 cannot read 250 | `src/image/da.c` | None. The default is 250, as before |
| Option `dd-rate`: double-density images at 360 RPM, and D88 ones, at 250 or 300 kbps | The same, for 640 kB disks | `src/image/img.c` | None. The default is 250, as before |
| D88 images, read and write | Many PC-98 disks exist only as D88 | `src/image/img.c`, `src/image/image.c`, `inc/floppy.h` | Files ending in `.d88` now appear in the menu |
| Folder paths in `IMAGE_A.CFG` and `INIT_A.CFG` also work on 3-digit displays | SELECT by path depends on it | `src/main.c` | They used to be refused there |
| The main stack is 1536 bytes, not 1024 | Finishing an upload from an ejected drive needs up to 1304 | `scripts/stm32.ld.S` | 512 bytes less for image buffers |

### A fix that also matters upstream

When the host wrote to a raw image whose sectors do not start at a multiple of
512 bytes in the file, the end of a sector could be lost: the last bytes were
left out if fewer than 128 came in the final chunk. D88 files are of that kind.
HDM, FDI with its 4096-byte header and IMG are not. The fix is in
`raw_write_track` of `src/image/img.c`, tested by `tests/test_d88.c`.

## Emulator and tests

| Change | Why |
|---|---|
| `da read` and `da write` in scripts of `ffemu` | The integration tests act as the host |
| `tests/test_da.c`, `tests/integration/test_da.py` | Every command, its errors, and uploads |
| `tests/test_d88.c`, `tests/integration/test_d88.py` | D88 layouts, protections and writing |
| `tests/test_imgcfg.c` | Data rates and layouts from `IMG.CFG` |
| `tests/track.c` | Decodes a track the drive has made, independent of the firmware's own decoder |

## Scripts, tools and documents

| Change | Why |
|---|---|
| `scripts/rate_disk.py` | Find the data rates of a machine before installing anything |
| `scripts/safe_disk.py` | Make the startup disks that nothing can boot from |
| `tools/` | Build in a fixed environment, reproduce the release, check it without the hardware. See [BUILD.md](BUILD.md) |
| `release/r98-1/` | The files that were installed |
| `README.md`, `docs/` | New. The upstream text is now `UPSTREAM_README.md` |

## Settings

No option of `FF.CFG` changed its meaning. The two new ones are described in
[`examples/FF.CFG`](../examples/FF.CFG). Older firmware ignores them.

## What comes from upstream after v3.42

Going from the official 3.42 to this build also brings all upstream changes in
between. The one that shows is the order of images: by name without the
extension, then by extension. `00SAFE.HDM` now comes before `00SAFE.blank.img`,
and v3.42 has them the other way round. A slot number from v3.42 may therefore
mean another image. Selecting by name is not affected.
