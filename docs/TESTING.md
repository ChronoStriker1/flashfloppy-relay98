# Tests on the machine

One machine: a PC-9821 Cu10 with a GoTEK SFR1M44-U100, AT32F415, 128x32 OLED,
updater of v3.42. All results are from 22 December 2026. What was tested without
the hardware is in [BUILD.md](BUILD.md#tests).

## Data rates, with the official 3.42

The [rate disk](#the-rate-disk) was in the drive. 90h and 10h are the drive
numbers of the PC-98 BIOS for high and double density.

| Cylinder | BIOS mode | Read | Write and read back |
|---|---|---|---|
| 73, as `da-rate = 500` | 90h | Yes | Yes |
| 72, as `da-rate = 300` | 10h | Yes | Yes |
| 70, 71, as `dd-rate = 300` | 10h | Yes | Not tried |
| 74, as the official command track | 10h | No, E0h | Not tried |
| 1, 75, 76, as 1.2 MB images | 90h | Yes | Not tried |
| 0, unformatted | Both | No, E0h | Not tried |

This is why the settings are `da-rate = 500` and `dd-rate = 300`, and why the
official command track cannot work on this machine.

## r98-1

| Check | Result |
|---|---|
| Install with the updater of v3.42 | Worked |
| Cold start with the safe disk | The system on the CF card is up 43 seconds after the logo, the same as with v3.42 |
| Warm reset with the safe disk | 47 seconds, the same as with v3.42. With an empty drive on v3.42 it takes 35 to 36 |
| Reading the cylinders in the table above | Same as with v3.42 |
| Command track in mode 90h at `da-rate = 500` | Answers at the first read, every time |
| First command after leaving the track | 60h, not ready, once. The next one works |
| LIST | All names and sizes right |
| SELECT of an HDM, and of both safe disks | Mounted, contents right |
| EJECT | Cylinders 0 and 1 give E0h, and the drive stays ready |
| INSERT | The image is back, contents right |
| Upload of a 1.2 MB image | 11 seconds. The checksum in the drive was right before and after COMMIT. All 1,232 sectors read through the floppy were equal to the image. LIST differed by that file only |
| Official commands to list, and to select by name | Work, 12 to 19 seconds each |

## Not tested on the machine

| What | Note |
|---|---|
| Reset while the drive is ejected | Select the safe disk before a reset instead |
| Start from an ordinary disk such as `00SAFE.HDM` | Do not use one as the startup image |
| Idle eject | |
| RESCAN | |
| Upload that is broken off, on a full stick, or with extra copies | Passes in the emulator |
| D88 images | Pass in the unit and integration tests |
| 640 kB, 720 kB and 1.44 MB images | The rate disk has tracks like those of a 640 kB image, and they read |
| Writing to images from DOS or another system | Sectors were written on the command track and the rate disk only |
| Windows 98 | |
| How long a D88 takes at each step to another track, from a real stick | |
| Going back to the official firmware | The updater was run in a test on the PC, see [BUILD.md](BUILD.md#check-a-release-without-the-hardware) |
| Other PC-98 models, other Goteks, the STM32F105 and the AT32F435 | |

## The rate disk

`scripts/rate_disk.py` turns a startup disk into one that also tests data rates,
so that they are known before anything is flashed. It works with the official
firmware. The safe disk `00SAFE.r300.img` of
[PC98.md](PC98.md#the-safe-startup-disk) already contains it. To make one from
another image of 1,261,568 bytes whose cylinders 70 to 76 are empty:

```sh
python3 scripts/rate_disk.py <image> <folder>
```

This makes `00SAFE.r300.img` and `IMG.CFG`. Cylinders 0 to 69 come off the drive
bit for bit as those of the original, so the disk boots the same.

| Cylinder | Sectors | Data rate | Turn | Stands for |
|---|---|---|---|---|
| 70, 71 | 1 to 8, 512 bytes | 300 kbps | 167 ms | 640 kB image with `dd-rate = 300` |
| 72 | 0 to 8, 512 bytes | 300 kbps | 167 ms | Command track with `da-rate = 300` |
| 73 | 0 to 8, 512 bytes | 500 kbps | 100 ms | Command track with `da-rate = 500` |
| 74 | 0 to 8, 512 bytes | 250 kbps | 200 ms | Command track of the official firmware |
| 75, 76 | 1 to 8, 1024 bytes | 500 kbps | 167 ms | Any 1.2 MB image |

Each sector begins with a line of text such as
`CYL 73 HEAD 0 SECTOR 4 RATE 500 RPM 600`. The script prints where each track is
in the file. Read head 0. To test writing, write sector 0 of head 1, read it
back, and compare. The image must not be read-only for that.

A drive that reads cylinder 73 can use `da-rate = 500`, and one that reads
cylinder 72 can use `da-rate = 300`. One that reads cylinder 74 needs neither
option.

With `--blank-first`, cylinder 0 is unformatted on both sides and its 16,384
bytes are left out of the file, so nothing can boot from the disk. Cylinder 1 is
then at the start of the file, and the other cylinders keep their contents.
Writes to cylinder 0 are dropped. The file name is the same, but each `IMG.CFG`
fits only its own file. Without the right one the drive shows `E31` and stays
empty.

## Repeat the tests after an update

1. Cold start with the safe disk. The machine must reach its hard disk.
2. Read the cylinders of the first table.
3. Read the status on the command track, and leave it. The next command may give
   60h once.
4. LIST, SELECT another image and compare a few sectors, SELECT the safe disk.
5. EJECT, then INSERT. Compare again.
6. Warm reset with the safe disk mounted.
7. Upload an image, SELECT it, and compare every sector.

Do each step only after the one before it has passed. If one fails, stop, and
use the buttons to get the safe disk back.
