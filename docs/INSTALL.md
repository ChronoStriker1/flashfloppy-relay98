# Installing this build, and going back

For a Gotek with an AT32F415 or STM32F105 chip that already runs FlashFloppy.
The idle screen shows `32kB` or `64kB` for these.

The update replaces the main firmware only. The part that performs updates, the
bootloader, stays as it is. That is what makes going back possible.

## Before you start

- Check the files. In the folder with the `.upd` files and `SHA256SUMS`:

  ```sh
  sha256sum -c --ignore-missing SHA256SUMS
  ```

- Back up the stick.
- Find out which data rates your computer reads, with the
  [rate disk](TESTING.md#the-rate-disk). It works with the firmware you have.
- Set up the stick as in [PC98.md](PC98.md). The files for this build do no harm
  with the official firmware.

## Install

1. On a computer, copy `flashfloppy-r98-1.upd` to the top folder of the USB
   stick. Copy the official `FF_Gotek-3.42.upd` there as well. Both are in
   [`release/r98-1`](../release/r98-1), or on the release page. It is only for
   going back. The drive takes the file whose name starts with `flashfloppy-`
   first, and there must be only one of those.
   **Check that these two are the only `.upd` files in the top folder.** Delete
   any others, such as those of 3.44. Names that start with `._`, which a Mac
   adds, do not count.
2. Switch the PC off. The stick must be in the Gotek.
3. Hold both Gotek buttons down first, then switch the PC on while holding them.
4. When the display shows `FF Update Flash`, let go of both buttons.
5. Wait until the drive restarts by itself and shows the name of an image.
6. Switch the PC off for ten seconds, then on again without touching the
   buttons. The PC may have started without noticing the drive.

Do not switch off while the display shows `CLR` or `PRG`. If it happens anyway,
nothing is lost for good: see below.

On a 128x32 OLED the updater of v3.42 shows this. The times are estimates.

| Top line | Bottom line | Meaning | Time |
|---|---|---|---|
| `FF Update Flash` | A version, for example `3.42` | Waits for you to let go. The version is the updater's own and stays the same | Until you let go |
| `FF Update Flash` | `[USB]` | Looks for the stick | 1 to 3 seconds |
| `FF Update Flash` | `[ RD]`, then `[CRC]` | Reads and checks the file | Under 1 second each |
| `FF Update Flash` | `[CLR]` | Erases the old firmware | 1 to 3 seconds |
| `FF Update Flash` | `[PRG]` | Writes the new firmware | 2 to 4 seconds |
| Dark | Dark | Restarts | Under 1 second |
| `FlashFloppy` | `r98-1 32kB` | The new firmware runs | Until the stick is read, 1 to 3 seconds |
| The image's name | Slot and track | Done | |

If it stays at `[USB]` for 30 seconds, pull the stick out and put it back.
Nothing has been erased at that point.

To see which firmware runs, switch on without a stick. The display then stays at
`FlashFloppy` and the version. If that is still `3.42` after the update, the
updater is older than v3.31. It knows only the `FF_Gotek` name and has installed
the official file again. Nothing is lost. Put `FF_Gotek-r98-1.upd` on the stick
as the only `.upd` file and repeat the steps.

The `.upd` files do no harm on the stick. The drive reads them only when both
buttons are held.

If the drive has a knob, pressing the knob counts as both buttons.

## Go back to the official firmware

1. On a computer, **check again that the top folder has only those two `.upd`
   files.** Then delete `flashfloppy-r98-1.upd` and leave `FF_Gotek-3.42.upd`
   there. If a `flashfloppy-3.44.upd` is left, the drive installs 3.44 instead.
2. Do steps 2 to 6 above again.

Any official file from the FlashFloppy downloads page works in the same way.
Settings and images on the stick are kept. The settings that the drive stores
inside itself are read by v3.42, v3.44 and this build alike.

## If something goes wrong

| What you see | What to do |
|---|---|
| `E01` | The `.upd` file is not on the stick, or not in the top folder |
| `E02` | There is more than one file whose name starts with `flashfloppy-`, or with `FF_Gotek` if there is none of the first kind. Leave only one. The drive has changed nothing |
| `E03`, `E04` | The file is damaged or for another chip. Copy it again |
| `E05` | Writing failed. Repeat the update |
| `FF Update Flash` at every power-on | The main firmware is missing, after an interrupted update. Put one good `.upd` on the stick, press both buttons together and let go |
| Nothing works after the update, or the display stays dark because the power went off during `PRG` | Hold both buttons at power-on as in step 3. This never depends on the main firmware |

After an error, press both buttons to try again.

The drive's own menu also has an entry for updating. It does not work on this
chip before v3.44, so the steps above do not use it.
