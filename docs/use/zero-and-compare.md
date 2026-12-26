# How do I zero the jaws and compare parts?

For anyone who measures small values or sorts parts.

## Zero

Zero corrects what the jaws themselves add: some milliohms when closed, a part of a picofarad when open.

1. Choose the mode `AUTO`, `R`, `C` or `L`.
2. For small resistances and inductances **close** the jaws firmly. For small capacitances **open** them as wide as
   the part is.
3. Hold the **wheel** pressed until the bar is full, then hold still for a few seconds. The firmware sees by itself
   whether the jaws are open or closed.
4. Look at the result and choose **Keep** or **Discard** with the wheel.

| | |
|---|---|
| <img src="../../images/zero-open.png" width="320" alt="Zero: Open jaws, hold still, measuring"> | <img src="../../images/zero-closed-done.png" width="320" alt="Closed: R 55.68 mΩ, change +8.03 mΩ, Discard, Keep"> |
| Measuring with open jaws | The result with closed jaws |

*Screens are drawn by the firmware's own code on a PC.*

The first line is the resistance of the closed jaws or the capacitance of the open ones, the second one is the
change against the last zero. **Keep** stores it, and it stays after switching off. The two kinds do not touch each
other or the scale of the calibration.

**Take every part out first.** A part below about 0.3 Ω or a capacitor below about 5 pF is not noticed: it would be
subtracted from all later readings. Other parts, or jaws that move, are refused and nothing changes.

<img src="../../images/zero-moved.png" width="320" alt="Zero not done. The jaws moved. Hold them still and try again.">

*The jaws moved.*

## Compare

1. Clamp a part, or have the last value on the screen.
2. Press the **power key** briefly. Now this value is the reference.
3. Clamp the next parts. The screen shows the deviation, the reference and `PASS` or `FAIL`.
4. Press the power key again to end.

| | |
|---|---|
| <img src="../../images/cmp-pass.png" width="320" alt="4.650 kΩ, PASS, −1.07 % of 4.700 kΩ"> | <img src="../../images/cmp-fail.png" width="320" alt="5.400 kΩ, FAIL, +14.9 % of 4.700 kΩ"> |
| Within the tolerance | Outside |

What the reference is depends on **Menu → Compare with**:

- `E value`: the nearest standard value, of the series E24 for resistors and E12 for capacitors and inductors;
- `Measured`: the measured value itself.

<img src="../../images/cmp-measured.png" width="320" alt="4.554 kΩ, PASS, −2.05 % of 4.650 kΩ">

*Compared with a measured part of 4.650 kΩ.*

**Menu → Tolerance** sets the limit: 1, 2, 5, 10 or 20 %. **Menu → Long beep on** chooses which result gives a long
beep: `Pass`, `Fail` or none. A part of another kind, for example a capacitor among resistors, shows `Other` and
`FAIL`.

Compare does not work in the diode and continuity modes. The reference is not kept after switching off.
