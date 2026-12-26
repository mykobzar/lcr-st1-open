# What can damage the tweezers or give a wrong value?

For anyone who is going to install the firmware or measure with it.

## When you measure

- **Discharge capacitors first.** A charged capacitor puts its voltage on the measuring input. The manual of FNIRSI
  warns of damage to the instrument.
- **Do not measure in a powered circuit.** The tips are connected to the measuring input.
- **A part on a board is measured together with everything connected to it.** The value belongs to the whole network.
- **The jaws are two wires.** The resistance of the contact is part of the reading. For small resistances press
  firmly, clean the tips, and zero with closed jaws.

## When you install

- **Copy only `LCR-ST1.bin`, under its own name.** The bootloader does not check the content, and reads a name made
  of `A` and six hexadecimal digits as an address. Details: [install.md](install.md#before-you-copy-the-file).
- **The file is for the LCR-ST1 only.** Other tweezers of FNIRSI have other hardware.
- **Do not try to remove the read protection of the microcontroller** with a debug probe. It erases the whole flash,
  with the bootloader and the factory calibration.

## What the firmware writes to the flash

The firmware writes only two pages of its own, `0x080FC000` and `0x080FC800`:

- when you save a calibration or keep a zero;
- when you leave the menu with a changed setting;
- when a connected PC shows that the clock differs from the stored value by 0.05 % or more, and a record exists;
- when a program on the PC sends the command `cal save`.

The two pages are written in turn, so one valid copy remains if the power fails. Below 3.4 V at the battery nothing is
written. The bootloader, the page with the factory calibration and the option bytes are never written.

## Power

- At 3.3 V or less a notice counts down from 10 and the instrument switches off.
- While the instrument is connected to a running PC, neither this nor the automatic power off acts. A charger does not
  count as a PC.

<img src="../images/low.png" width="320" alt="Battery low, power off in 9 s">

*The notice before the instrument switches off.*
*Screens are drawn by the firmware's own code on a PC.*

## Risk

The project is not made or supported by FNIRSI, and there is no warranty: [../LICENSE](../LICENSE).
