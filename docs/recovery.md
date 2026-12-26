# How do I go back, and what if the instrument does not start?

For anyone who has this firmware installed, or an install that went wrong.

## The instrument does not start

The factory bootloader stays in the first 24 KB of the flash, and this firmware never writes there. It looks at the
wheel before it starts any firmware. So this way is open whatever is installed:

1. Hold the power key for 6 seconds to be sure that the instrument is off. This also works when the main
   loop of this firmware hangs.
2. Hold the **wheel** pressed, switch on, connect the USB cable. The disk `FNIRSI IAP` appears.
3. Copy the file again: [install.md](install.md).

A flat battery looks the same as a failed install. Charge the instrument first.

## Back to the factory firmware

You can go back at any time, through the same bootloader.

FNIRSI offers firmware files on its [download page](https://www.fnirsi.com/pages/manuals-firmwares). This project
does not include them. The steps are the same as for this firmware: open the bootloader and copy the `.bin` file of
FNIRSI for the **LCR-ST1**, under the name it came with.

What this firmware leaves for it:

- the page with the factory calibration and settings: this firmware does not write to it;
- the area where the factory firmware keeps `history.csv`: this firmware does not write to it, and its file does not
  reach it.

The calibration you made with this firmware stays in its own two flash pages. The factory firmware does not read them;
if you return to this firmware, it finds them again.

## The readings are wrong

| What you see | What to do |
|---|---|
| **About** shows `Calibration` `none` | Calibrate: [use/calibration.md](use/calibration.md). |
| Small resistances are off by some milliohms | Zero with closed jaws: [use/zero-and-compare.md](use/zero-and-compare.md#zero). |
| Small capacitances are off by a part of a picofarad | Zero with open jaws, in the opening you use. |
| All values are off by the same percentage | The 100 Ω resistor of the calibration was not 100 Ω, or its contact was bad. Calibrate again. |

Next: [safety.md](safety.md).
