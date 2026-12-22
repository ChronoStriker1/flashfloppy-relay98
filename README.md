# FlashFloppy r98

An unofficial build of [FlashFloppy][upstream] for the Gotek floppy emulator in
a PC-98 computer. It adds what a program on the PC needs to control the drive
over the ordinary floppy cable, and more PC-98 disk images. For all other
software it is a normal floppy drive.

> **This is a modified build, tested on one machine only. Use it at your own
> risk.** Please do not report problems with it to the author of FlashFloppy.
> The [way back to the official firmware](docs/INSTALL.md#go-back-to-the-official-firmware)
> takes a few minutes, and the file for it is included.

## Why it exists

It was made for a PC-9821 Cu10 and the operating system Relay98, so that
software can change, eject and add disk images without anyone touching the drive.
Any other program can use it in the same way.

FlashFloppy already has a protocol for this, Direct Access, with commands on
cylinder 255. Two things were in the way:

- That track has a data rate of 250 kbps. The floppy drive of the Cu10 always
  turns at 360 RPM, so its controller reads double density at 300 kbps. It
  cannot find the track.
- The protocol can select an image, but not eject one, upload one, or tell the
  host what is on the stick by path.

## What r98-1 adds

- Commands to list folders, read and check files, select an image by path,
  eject, insert, rescan the stick, and upload a new image. An upload never
  touches another file.
- The drive also answers while it is empty, so the PC can always get it back.
- `da-rate` in `FF.CFG`: the command track at 250, 300 or 500 kbps.
- `dd-rate` in `FF.CFG`: double-density disks at 250 or 300 kbps.
- D88 images, read and write. HDM and FDI already worked.
- A startup disk that no PC-98 can boot from, so that the machine goes on to its
  hard disk by itself.

Without the new options and commands the drive behaves as before. The reasons
for each change are in [CHANGES.md](docs/CHANGES.md).

## Hardware

| | |
|---|---|
| Computer | PC-9821 Cu10, with a CF card as its hard disk |
| Drive | GoTEK SFR1M44-U100 |
| Chip | AT32F415 with 32 kB of RAM |
| Display | OLED, SSD1306, 128x32 |
| Sound | Piezo speaker |
| Firmware before | FlashFloppy 3.42 |

The build also has the code for the STM32F105 and AT32F435 chips. That has run
in tests and in the emulator, but never on such a drive.

## Status

r98-1 has been in the Cu10 since 22 December 2026. Starting, resetting, reading
and writing at each data rate, and listing, selecting, ejecting, inserting and
uploading images all work there. D88 images and Windows 98 have not been tried
on the machine. [TESTING.md](docs/TESTING.md) has the results and the full list
of what is untested.

## Settings

| Option in `FF.CFG` | Values | Default | For the Cu10 |
|---|---|---|---|
| `da-rate` | 250, 300, 500 | 250 | 500 |
| `dd-rate` | 250, 300 | 250 | 300 |

[PC98.md](docs/PC98.md) explains them, and the other settings that this machine
uses.

## Files

| Folder | Contents |
|---|---|
| [`release/r98-1`](release/r98-1) | The firmware, the official 3.42 for going back, checksums, and example files for the stick |
| [`docs`](docs) | See below |
| [`scripts`](scripts) | `safe_disk.py` and `rate_disk.py` make the startup and test disks |
| [`tools`](tools) | Rebuild and check a release, without the hardware |

## Documents

| Document | Read it to |
|---|---|
| [INSTALL.md](docs/INSTALL.md) | Install, go back, or recover a drive |
| [PC98.md](docs/PC98.md) | Set up the stick for a PC-98 |
| [DIRECT_ACCESS.md](docs/DIRECT_ACCESS.md) | Write a program that controls the drive |
| [CHANGES.md](docs/CHANGES.md) | See every change from upstream and its reason |
| [BUILD.md](docs/BUILD.md) | Build, test, or reproduce the release |
| [TESTING.md](docs/TESTING.md) | See what was tested on the machine, and how |
| [ROADMAP.md](docs/ROADMAP.md) | Plan a next version: rules, sizes, ideas |

For everything that is not specific to this build, see the
[FlashFloppy wiki][wiki].

## Credit and licence

FlashFloppy is the work of Keir Fraser and its contributors. The original
project is [keirf/flashfloppy][upstream], and its own introduction is kept here
as [UPSTREAM_README.md](UPSTREAM_README.md). If you want FlashFloppy for a Gotek
in general, get it there.

Most of the code is in the public domain, and so are the changes made here. Two
parts have licences of their own, FatFs by ChaN and the USB host code by
STMicroelectronics. Their terms are in [COPYING](COPYING) and apply to the
source and to the `.upd` files. Include or link to that file if you pass any of
this on. One of ST's terms limits its code to chips made by or for ST. The
AT32F415 is made by Artery. Upstream releases one file for both chips, and so
does this build.

[upstream]: https://github.com/keirf/flashfloppy
[wiki]: https://github.com/keirf/flashfloppy/wiki
