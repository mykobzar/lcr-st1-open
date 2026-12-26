# What does the firmware do?

For anyone who wants to know what they get before they install it. This page belongs to firmware 0.1.0.

## Functions

| Function | Page |
|---|---|
| Resistance, capacitance, inductance; the kind of part is recognised or set by hand | [main screen](use/main-screen.md) |
| Test frequency 100 Hz, 1 kHz or 10 kHz, automatic or fixed | [main screen](use/main-screen.md) |
| Test level 0.3 V or 0.5 V RMS at open jaws | [settings](use/settings.md) |
| Series and parallel model, automatic or fixed | [settings](use/settings.md) |
| Phase and reactance; D and ESR; Q and series resistance | [main screen](use/main-screen.md) |
| Hold; the last value stays after the part is released | [main screen](use/main-screen.md) |
| Compare with a standard value or a measured part, tolerance 1, 2, 5, 10 or 20 % | [compare](use/zero-and-compare.md#compare) |
| Zero with closed or open jaws | [zero](use/zero-and-compare.md#zero) |
| Diode: forward voltage at 1 mA and 3 mA, direction | [diode](use/diode-and-continuity.md) |
| Continuity with a beep below 10, 30 or 100 Ω | [continuity](use/diode-and-continuity.md#continuity) |
| Calibration on the instrument with 100 Ω and 10 kΩ | [calibration](use/calibration.md) |
| Sounds, power off, brightness, theme, screen turned by 180°, wheel direction | [settings](use/settings.md) |
| Measuring from a PC: Python library, MCP server, serial commands | [PC](pc/README.md) |

## Not there

- The history on the instrument and the USB disk with `history.csv` of the factory firmware.
- A display language other than English.
- Test frequencies other than the three above.
- LEDs and other diodes that need more than about 0.7 V: they show `OPEN`.

## Results of the checks with a simulated input

The checks in `app/tests` run the measuring code against a model of the analogue part, with eight different sets of
errors. After a simulated calibration the largest errors for 1 Ω to 1 MΩ are 0.04 to 0.10 % of the impedance and
0.03 to 0.04° of the phase. How to run them: [develop/build.md](develop/build.md).

The accuracy of an instrument depends on the 100 Ω resistor of its calibration and on the contact of the tips.
