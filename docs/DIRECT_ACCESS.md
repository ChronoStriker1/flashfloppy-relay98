# Direct Access protocol

A host computer controls the drive over the ordinary floppy cable by stepping
to cylinder 255 and reading and writing sectors there. This describes the stock
FlashFloppy protocol briefly, and the extensions this build adds in full.

[`tools/pc98sim/host.py`](../tools/pc98sim/host.py) is a small client in Python
that uses most of the commands, and works as an example.

Stock commands keep their numbers and layout. A host that knows only stock
FlashFloppy works unchanged. The differences it can meet are listed under
[Stock commands](#stock-commands-sector-0).

## The track

| | Cylinder 255 | Cylinder 254 |
|---|---|---|
| Encoding | MFM, 250 kbps unless changed | FM, half that rate |
| Side | 0 | 0 |
| Sectors | 0 to 8, 512 bytes | 0 to 4, 512 bytes |
| Extensions | yes | status block only |

Sector 0 is read for status and written to give a command. Sectors 1 to 8 are a
data window. Each sector's ID carries C=255 (or 254), H=0, R=the sector, N=2.

`da-rate` in FF.CFG sets the rate: 250, as stock, 300 or 500. A PC-98 whose
drive always turns at 360 RPM, such as the PC-9821 Cu10, reads double density at
300 kbps and cannot find the sectors at 250. With 500 the host reads the track
in its high-density mode. The sectors are the same at every rate, and one
revolution takes 200, 167 or 100 ms. A host that tries both of its modes works
with any setting that suits its controller.

All numbers are little endian. All commands start with the 8 bytes
`HxCFEDA\0`. A command sector with a bad checksum or signature is dropped.

The host leaves by stepping below cylinder 254, or by stock command 2, which
sets the drive's cylinder without step pulses. Selecting, ejecting and inserting
take effect when the host leaves.

After stepping out, the drive stays ready until the steps have stopped for 50
ms. Then it mounts the image again, as stock does, and is not ready for a
moment. Stock firmware does that during the seek, which fails the seek on some
hosts. Let the first command after leaving be retried for about a second.

## Stock status, sector 0

| Offset | Size | Field |
|---|---|---|
| 0 | 8 | `HxCFEDA\0` |
| 8 | 12 | Firmware version, `FF-...` |
| 20 | 4 | LBA base of the data window |
| 24 | 1 | Commands received |
| 25 | 1 | Status reads |
| 26 | 1 | Data sectors written |
| 27 | 1 | Last command: 0 ok, 1 error |
| 28 | 5 | Not used by FlashFloppy |
| 33 | 1 | Data sectors on the track |
| 34 | 2 | Current slot |

## Stock commands, sector 0

| Offset 8 | Command | Parameters from offset 9 |
|---|---|---|
| 0 | No operation | |
| 1 | Show raw stick sectors in the window | LBA, 4 bytes. FFFFFFFFh shows the image name in sector 1 |
| 2 | Set the cylinder | Drive A, drive B, 1 byte each |
| 4 | Select a slot | Slot, 2 bytes |
| 10 | Select by name in the current folder | Name, ending in 0 |

Stock command 1 also makes sectors 1 to 8 writable to the raw stick. Prefer the
upload commands below, which cannot touch another file.

Commands 4 and 10 differ from stock in these cases only:

- They also work on an ejected drive, and mount the image.
- If the image does not mount, the drive stays ready, as after SELECT.
- They are refused after a SELECT in the same visit, and on an error screen
  with no usable stick folder.

## Telling this build from stock

Read sector 0. If offset 64 holds `FFX1`, the block below is present. Stock
firmware has zeros there. Then test the capability bit of each feature before
using it. Stock firmware answers an extended command with 1 at offset 27 and
does nothing else.

| Offset | Size | Field |
|---|---|---|
| 64 | 4 | `FFX1` |
| 68 | 1 | Length of this block, 64 |
| 69 | 1 | Protocol version, 1 |
| 70 | 2 | Capabilities |
| 72 | 1 | State |
| 73 | 1 | Why the last selected image did not mount, 0 if it did. The number is the one the display shows, for example 31 for a bad image |
| 74 | 1 | MCU: 1 STM32F105, 2 AT32F415, 3 AT32F435 |
| 75 | 1 | Display: 0 none, 1 LCD or OLED, 2 7-segment |
| 76 | 1 | Last extended command |
| 77 | 1 | Its result |
| 78 | 2 | Its tag |
| 80 | 4 | Bytes it left in the window |
| 84 | 4 | CRC-32 of those bytes |
| 88 | 4 | Value, see each command |
| 92 | 2 | Seconds without activity before the drive ejects by itself, 0 for never |
| 94 | 2 | RAM in KB |
| 96 | 16 | Firmware version in full, ending in 0. `da-report-version` does not change it |
| 112 | 16 | Zero |

| Capability | Feature |
|---|---|
| 0001h | PATH, LIST, READ, CRC |
| 0002h | CREATE, WRITE, COMMIT, ABORT |
| 0004h | SELECT |
| 0008h | EJECT, INSERT |
| 0010h | Direct Access also answers while ejected and on an error screen |
| 0020h | Idle eject |
| 0040h | RESCAN |

| State bit | Meaning |
|---|---|
| 01h | Ejected: no image is mounted, and none will be on leaving unless the pending bit is also set |
| 02h | A select, eject, insert or rescan is pending and happens on leaving |
| 04h | SELECT and PATH are available. Clear in HxC and indexed modes and on a screen such as `E34 No images` |
| 08h | The stick is write-protected |
| 10h | The window shows extended command data, not raw sectors |
| 20h | While the drive has no image, it reports ready with a blank disk |

## Extended commands

| Offset | Size | Field |
|---|---|---|
| 0 | 8 | `HxCFEDA\0` |
| 8 | 1 | Command |
| 9 | 1 | Flags |
| 10 | 2 | Tag, any number. The status returns it |
| 12 | 4 | Argument 0 |
| 16 | 4 | Argument 1 |
| 20 | 4 | Argument 2 |
| 24 | 488 | Path, ending in 0 |

Paths start with `/` and use `/` between folders. Letter case does not matter.
Characters outside code page 437 cannot be given. Such files appear in LIST
with their short 8.3 names, which every command accepts.

A command runs before the drive answers the next read. Write the command, then
read sector 0 until the tag matches, and only then use the result. Change the
tag for every command. A slow stick can hold up the answer for a second or more,
so retry a read that times out. If the tag never matches, the command was lost
and can be sent again. Every command except COMMIT gives the same result when
repeated. A repeated COMMIT reports 4 (no such file), because the first one
already renamed it.

The first extended command after arriving on the track turns the window into a
4096-byte buffer in the drive's memory. Sectors 1 to 8 then read and write that
buffer and never the stick. Stock command 1 turns it back. Leaving the track
forgets the buffer but not an unfinished upload.

Any command except WRITE may overwrite the buffer. Give BEGIN once, then write
the window sectors just before each WRITE.

| Command | Name | Input | Window | Value |
|---|---|---|---|---|
| 80h | BEGIN | | cleared | 4096, the window size |
| 81h | PATH | | Path of the selected image, ending in 0 | |
| 82h | LIST | Path of a folder, arg 0 = first entry | Entries, see below | Next entry to ask for, or 0 at the end |
| 83h | READ | Path, arg 0 = offset, arg 1 = bytes up to 4096 | File data | File size |
| 84h | CRC | Path, arg 0 = offset, arg 1 = bytes up to 131072, arg 2 = CRC so far or 0 | | CRC-32 up to the end of this range |
| 85h | SELECT | Path of an image, flags, arg 0 = idle seconds | | |
| 86h | EJECT | | | |
| 87h | INSERT | Flags, arg 0 = idle seconds | | |
| 88h | RESCAN | | | |
| 89h | CREATE | arg 0 = size in bytes, 1 to 8388608 | | |
| 8Ah | WRITE | arg 0 = offset, arg 1 = bytes up to 4096, arg 2 = their CRC-32, flags = extra copies | Must hold the data | |
| 8Bh | COMMIT | Path of the new image, arg 0 = size | | |
| 8Ch | ABORT | | | |

The CRC-32 is the common one used by zip and `zlib.crc32`. To check a whole
file, call CRC range by range and pass each value into the next call as
argument 2.

READ and CRC use the unfinished upload when the path is empty.

### Results

| Result | Meaning |
|---|---|
| 0 | Done |
| 1 to 35 | The code the drive's own display would show, for example 1 I/O error, 4 no such file, 5 no such folder, 8 exists already, 10 write-protected, 30 stick full |
| 40h | Bad argument |
| 41h | The data does not match its CRC |
| 42h | Not possible in the present mode |
| 43h | Not an image, or a name the drive hides |
| 44h | Unknown command |

A failed command changes nothing, except that a WRITE that fails with 1 or 41h
may leave its range of the upload unfinished. Send it again.

### LIST entries

| Offset | Size | Field |
|---|---|---|
| 0 | 2 | Length of this entry, a multiple of 4. 0 ends the list |
| 2 | 1 | Attributes: 01h read-only, 02h hidden, 04h system, 10h folder. 80h is added for a file the drive can mount, judged by its name |
| 3 | 1 | Zero |
| 4 | 4 | Size in bytes |
| 8 | | Name, ending in 0, then zeros up to the length |

Entries come in the order of the folder on the stick, unsorted and including
hidden ones. When the value is not 0, ask again with it as argument 0.

### SELECT, INSERT and EJECT

SELECT finds the file first and changes nothing if it is missing, is not an
image, or lies in a place the drive never shows: a hidden file or folder, a
name that starts with a dot, `/FF` or `__MACOSX`.

| Flag | Effect for SELECT and INSERT |
|---|---|
| 01h | Keep: mount this image at the next power-on too |
| 02h | Mount write-protected |

Without the keep flag the image is mounted once. The drive records it as
ejected, so with `image-on-startup = last` the next power-on finds the drive
empty. With `image-on-startup = static` or `init` the next power-on uses that
setting, whatever was selected.

Argument 0 sets the idle time in seconds, up to 65535. If the host neither
steps, changes side nor writes for that long, the drive ejects the image as
EJECT does. Use it so that a crashed host does not find the floppy when it is
reset. Reading one track over and over counts as idle. 0 turns it off. So does
any later SELECT, INSERT, EJECT or stock select without a time of its own, and
a button press.

EJECT leaves the drive empty until SELECT, INSERT, a stock select, a button
press or a power cycle. It has one flag:

| Flag | Effect for EJECT |
|---|---|
| none | The drive stays ready and shows a blank, unformatted, write-protected disk. Nothing can boot from it, and the host can always step back to Direct Access |
| 04h | The drive reports not ready, as after an eject with its buttons |

Use flag 04h only on a host that can step a drive that is not ready. The BIOS of
some machines, the PC-9821 Cu10 among them, returns an error before it steps.

RESCAN acts as if the stick were pulled out and put back, so FF.CFG is read
again and the startup settings apply.

After a change by the host, the display shows `By host` in place of the slot
number, or `Ejected by host`, until a button is pressed.

### Uploading an image

1. CREATE with the size. This makes `/FFUPLOAD.TMP` and reserves all its space,
   or fails with 30 if the stick is too full.
2. For each 4096 bytes, write the window sectors, then WRITE. The drive checks
   the CRC, writes, reads the stick back and compares.
3. CRC over the whole upload with an empty path. Compare it with your own.
4. COMMIT with the final path. The folder must exist and the name must be free
   and be one the drive can mount.

On the PC-9821 Cu10 a 1.2 MB image took 11 seconds, with `da-rate = 500`.

Extra copies in WRITE repeat the window that many more times, up to 31, for
images with long runs of the same 4096 bytes.

The upload touches only `/FFUPLOAD.TMP` until COMMIT renames it. There is no
command to delete, overwrite or rename any other file. An upload survives
leaving the track and even a power cycle. CREATE starts over.

## While the drive has no image

Stock FlashFloppy ignores Direct Access while no image is mounted. This build
answers in each of these states:

| State | READY | Commands |
|---|---|---|
| Emptied by EJECT or the idle time | Always | All |
| The selected image did not mount, after a select by the host | Always | All |
| Ejected with the buttons, or by EJECT with flag 04h | While the head is on cylinder 254 or 255, and for 2 seconds after it leaves | All |
| Error screen with no usable folder, such as `E34 No images` | The same | RESCAN and the file commands: LIST, READ, CRC, CREATE, WRITE, COMMIT, ABORT. The others return 42h |

In the last two states the host has to step a drive that reports not ready. The
drive counts steps only while it is selected.

## Recommended setup

To be sure that a reset or a power cycle never boots an image left selected:

1. Put a small image that does nothing harmful when booted in the top folder of
   the stick. On a PC-98 use one that cannot boot at all, see
   [The safe startup disk](PC98.md#the-safe-startup-disk).
2. Set `image-on-startup = static` in FF.CFG and put its name in `INIT_A.CFG`.
3. Select without the keep flag, and with an idle time.
4. Before a planned reset, select the safe image, leave the track, and read a
   sector of it to be sure.

The drive then starts with that image, ready and within reach of the host. A
*reset* without a power cycle does not restart the drive. Step 4 covers a planned
one, and the idle time a crash. EJECT also leaves nothing to boot from, but a
reset with an ejected drive, by command or by idle time, has not been tested on
a real machine.

With `image-on-startup = last` or `ejected-on-startup = yes` the drive can power
on empty and not ready, where a BIOS that does not step such a drive cannot
reach it. Only the buttons help then.
