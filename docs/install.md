# How do I install or update the firmware?

For anyone who has an LCR-ST1. The firmware is installed through the factory bootloader of the instrument: it shows up
on the PC as a USB disk, and you copy one file onto it.

The file: **[Download LCR-ST1.bin](https://github.com/mykobzar/lcr-st1-open/raw/main/release/LCR-ST1.bin)**. How to
check it: [../release/README.md](../release/README.md).

An update is the same steps as the first install. Your calibration and settings stay: they are in flash pages that the
file does not reach.

## Before you copy the file

> - **After the first install the instrument needs a calibration.** This firmware does not read the factory
>   calibration. It does not change it either: the factory page stays in the flash.
> - **Copy only this file, and keep its name.** The bootloader does not check what it is given. It writes the blocks in
>   the order they arrive, whatever file they belong to.
> - **Do not use a name made of `A` and six hexadecimal digits**, for example `A0FF800.BIN`. The bootloader reads it as
>   the address to write to. Such a file can overwrite the factory calibration.
> - **Do not unplug the cable while the file is copied.** An interrupted copy is repaired by copying again.

## Open the bootloader

1. Switch the tweezers off (hold the power key).
2. Hold the **wheel** pressed and switch on with the **power key**. The screen shows the bootloader.
3. Connect the USB cable. A disk named `FNIRSI IAP` with a size of 8 MB appears.

If the normal screen appears, the wheel was not pressed at the moment of switching on: switch off and repeat.

## Linux

Use `mcopy`. A file manager may write other files of its own to the disk, and the bootloader may program them too.

1. Install the package once: `sudo apt install mtools` on Debian and Ubuntu. If the desktop opened the disk, unmount
   it there.

2. Find the disk. Look for the label `FNIRSI IAP`:

   ```sh
   lsblk -o NAME,SIZE,LABEL,TRAN
   ```

3. Copy the file. Replace `sdX` with the name from step 2, and check it twice: the command writes to that disk.

   ```sh
   sudo mcopy -o -i /dev/sdX LCR-ST1.bin ::LCR-ST1.BIN
   ```

   A message `Bad FAT entry` is normal: the disk is made up by the bootloader.

## Windows

A folder window opens when the disk appears. Drag `LCR-ST1.bin` into it.

## macOS

Use a Linux or Windows PC. Do not copy with Finder.
[OpenScope](https://github.com/DavidClawson/OpenScope-2C53T), a project for a FNIRSI oscilloscope with a bootloader
of the same family, reports that Finder damages the write.

## After the copy

The tweezers restart by themselves. Open **Menu → About** (hold **M**, turn the wheel to the end, press it):
`Firmware` shows the version, `Calibration` shows `none` until you have made one.

<img src="../images/about.png" width="320" alt="About page: Firmware 0.1.0, Calibration own, record 1, Battery 3.98 V, PC link no cable">

*The About page after a calibration.*
*Screens are drawn by the firmware's own code on a PC.*

Now calibrate: [use/calibration.md](use/calibration.md).

## If something goes wrong

| What you see | What to do |
|---|---|
| The screen stays dark after the copy | Open the bootloader and copy the same file again. |
| The copy stopped in the middle | The same. The bootloader is not replaced and opens with the wheel whatever is installed. |
| No disk appears | The wheel was not pressed when the power came, or the cable has no data wires. |
| The firmware starts, the values are a little off | Make a calibration: [use/calibration.md](use/calibration.md). |

Going back to the factory firmware: [recovery.md](recovery.md).
