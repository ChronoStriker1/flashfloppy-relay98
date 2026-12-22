# Installing this build, and going back

For a Gotek with an AT32F415 or STM32F105 chip that already runs FlashFloppy.
The idle screen shows `32kB` or `64kB` for these.

The update replaces the main firmware only. The part that performs updates, the
bootloader, stays as it is. That is what makes going back possible.

## Install

1. On a computer, copy `flashfloppy-r98-1.upd` to the top folder of the USB
   stick. Copy the official `FF_Gotek-3.42.upd` there as well. It is only for
   going back. The drive takes the file whose name starts with `flashfloppy-`
   first, and there must be only one of those.
   **Check that these two are the only `.upd` files in the top folder.** Delete
   any others, such as those of 3.44. Names that start with `._`, which a Mac
   adds, do not count.
2. Switch the PC off. Put the stick in the Gotek.
3. Hold both Gotek buttons down, and switch the PC on while holding them.
4. When the display shows `FF Update Flash`, let go of both buttons.
5. Wait. The display shows `CRC`, `CLR` and `PRG` for a few seconds, then the
   drive restarts by itself.

Do not switch off while the display shows `CLR` or `PRG`. If it happens anyway,
nothing is lost for good: see below.

The new version shows as `r98-1` on the idle screen when no stick is inserted.
If it shows `3.42` there, the drive has an older updater that knows only the
`FF_Gotek` name. Nothing is lost. Put `FF_Gotek-r98-1.upd` on the stick as the
only `.upd` file and repeat the steps.

The `.upd` files do no harm on the stick. The drive reads them only when both
buttons are held.

If the drive has a knob, pressing the knob counts as both buttons.

## Go back to the official firmware

1. On a computer, **check again that the top folder has only those two `.upd`
   files.** Then delete `flashfloppy-r98-1.upd` and leave `FF_Gotek-3.42.upd`
   there. If a `flashfloppy-3.44.upd` is left, the drive installs 3.44 instead.
2. Do steps 2 to 5 above again.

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
| Nothing works after the update | Hold both buttons at power-on as in step 3. This never depends on the main firmware |

After an error, press both buttons to try again.

The drive's own menu also has an entry for updating. It does not work on this
chip before v3.44, so the steps above do not use it.
