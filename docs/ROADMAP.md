# A next version

There is no plan for a date, and r98-1 does what it was made for. This page
collects what to know before starting on r98-2.

## Rules

The target is one PC-98 with one drive, and the Gotek stays in it for good. If
flash, RAM or reliability needs it, support for other machines, their image
types, other chips and unused displays can go. **Remove something only when
there is such a need, not just because it is allowed.** Everything removed makes
it harder to take in changes from upstream.

These must stay:

- The PC-98 image types: HDM, FDI, D88, and the raw formats in use.
- Normal floppy behaviour for DOS and Windows 98 on this machine.
- All commands on the Direct Access track.
- The 128x32 OLED, the speaker and the two buttons.
- `FF.CFG` and `IMG.CFG`.
- The safe startup disk.
- The updater, untouched, and with it the way back to the official firmware.

## Room in r98-1

On the AT32F415 and STM32F105.

| Flash | Bytes |
|---|---|
| Space for the firmware | 96,256 |
| Upstream at the base commit | 84,992 |
| r98-1 | 90,208 |
| Free | 6,048 |

| RAM, of 32,768 bytes | Bytes |
|---|---|
| Main and interrupt stack | 2,048 |
| Fixed data | 4,984 |
| Free for everything else | 25,736 |
| Of that, buffers for a mounted image | About 12,500 |

The main stack has 1,536 bytes. The worst case found in the compiled program is
1,272, plus 32 for an interrupt. `tools/size/run.sh` finds it again. Check it
after every change to the commands or menus.

The debug build has about 1,400 bytes of flash left. It is the first to run out.

### What would free the most

| Part | Flash, about | Needed on this machine |
|---|---|---|
| DSK images | 3,100 | No |
| Raw layouts of other machines in `img.c` | 2,500 | No |
| SD card | 2,000 | No |
| HFE images | 1,900 | No |
| ADF images | 1,800 | No |
| The larger OLED font, 8x16 | 1,500 | No, as long as `oled-font` is `6x13` |
| 7-segment display | 850 | No |
| Together | 13,600 | |

Dropping these frees little RAM. Its largest users are `main.c` with about 2,000
bytes, the USB code with 950, FatFs with 500 and the display with 450.

## Ideas

In the order of their use for this machine:

1. **Delete an update file by command.** A new command, limited to `.upd` files
   in the top folder and perhaps to images it uploaded itself. Going back to the
   official firmware would then no longer need another computer for the stick.
2. **Replace an existing image by upload.** COMMIT refuses a name that exists.
   This would be a flag for it, with the old file kept until the new one is
   complete.
3. **720 kB raw images at `dd-rate`.** They stay at 250 kbps now and need a
   section in `IMG.CFG`, see [PC98.md](PC98.md#720-kb-images).
4. **Double-density FDI images.** They appear at the high-density rate, also in
   the official firmware.
5. **More PC-98 image types:** NFD, DCP, DCU, FDD.
6. **Fragmented images.** The larger stack lowered the limit from about 354
   fragments to about 290.
7. **Measure the speed of D88 images** on a real stick. At each step to another
   track the drive first reads the headers of all its sectors.

The untested points in [TESTING.md](TESTING.md#not-tested-on-the-machine) come
before any of these.

## Taking in changes from upstream

```sh
git remote add upstream https://github.com/keirf/flashfloppy.git
git remote set-url --push upstream no-push
git fetch upstream
git merge upstream/master
```

Expect conflicts in `src/main.c`, `src/image/da.c` and `src/image/img.c`. Run
all tests after it, and compare the size with the table above.
