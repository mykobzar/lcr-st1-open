# How do I put the firmware on the tweezers?

For anyone who has an LCR-ST1 and wants the short way. No programmer and no opening of the case.

**Needs:** the tweezers with a charged battery, a PC, a USB-C cable that carries data, a 100 Ω resistor and a 10 kΩ
resistor for the calibration (metal film, 1 % or better; the 100 Ω one sets the accuracy).

1. Download **[LCR-ST1.bin](https://github.com/mykobzar/lcr-st1-open/raw/main/release/LCR-ST1.bin)**. Keep the name.
2. Before you go on: copy only this one file, do not rename it, and do not unplug the cable while it is copied. The
   factory calibration is not used afterwards. Why: [install.md](install.md#before-you-copy-the-file).
3. Switch the tweezers off. Hold the **wheel** pressed, switch on with the **power key**, connect the USB cable. The
   PC shows a small disk named `FNIRSI IAP`.
4. Copy the file onto the disk. On Linux use the command in [install.md](install.md#linux), not the file manager. Do not
   use a Mac: [install.md](install.md#macos).
5. The tweezers restart and show the main screen. If the screen stays dark, do steps 3 and 4 again.
6. Calibrate. Hold **M** until the menu opens, turn the wheel to **Calibration**, press the wheel, press it again on
   **Start**, and do what the screen says: [use/calibration.md](use/calibration.md).

<img src="../images/cal-ask.png" width="320" alt="New calibration? Have 100 Ω and 10 kΩ resistors ready. Buttons Cancel and Start">

*The start of the calibration.*
*Screens are drawn by the firmware's own code on a PC.*

Next: the screen and the keys, [use/main-screen.md](use/main-screen.md).
