# How do I calibrate the tweezers?

For anyone who has installed this firmware. It does not use the factory calibration, so calibrate once after the first
install. **Menu → About** shows `Calibration` `none` until then.

**Needs:** a 100 Ω and a 10 kΩ resistor, clean tips, a charged battery, about two minutes.

- **The 100 Ω resistor sets the scale of every reading.** The firmware takes it as exactly 100 Ω. A resistor of 0.1 %
  gives a better calibration than one of 1 %.
- **The 10 kΩ resistor need not be exact.** It only links the two measuring ranges with each other.
- Use metal film resistors, not wire-wound ones: the calibration also takes their phase as zero.

## The steps

Hold **M** for the menu, turn the wheel to **Calibration**, press it, press it again on **Start**. **M** breaks the
calibration off at any moment; then nothing changes.

<img src="../../images/cal-open.png" width="320" alt="Step 1 of 4: Open the jaws, no part between the tips, OK">

*Step 1.*
*Screens are drawn by the firmware's own code on a PC.*

| Step | Screen | What you do |
|---|---|---|
| 1 | `Open the jaws` | Keep the jaws open and hold still. |
| 2 | `Close the jaws` | Press the tips together firmly. |
| 3 | `Clamp 100 Ω` | Clamp the resistor close to its body. Release and clamp it again when the screen asks, 3 to 6 times. |
| 4 | `Clamp 10 kΩ` | Clamp the second resistor. |

Each step starts by itself when the right thing is between the tips and sits still. A beep marks its end, also with
the sounds switched off.

| | |
|---|---|
| <img src="../../images/cal-run.png" width="320" alt="Open the jaws, hold still, progress bar"> | <img src="../../images/cal-again.png" width="320" alt="Clamp 100 Ω again, contact 2, best counts"> |
| A step runs: hold still | The 100 Ω resistor again: the lowest reading counts, because a contact only adds resistance |

If the part does not fit the step (more than about 7 % off), the screen shows `WRONG` and the step does not start.
If the contact moves during a step, it says `Contact moved: once more`.

<img src="../../images/cal-wrong.png" width="320" alt="Clamp 10 kΩ, now 467.9 Ω, WRONG">

*The wrong resistor for step 4.*

## Save

At the end the screen asks **Save calibration?** and shows how much the scale changes against the calibration in
use. Turn the wheel to **Save** or **Discard** and press it.

<img src="../../images/cal-save.png" width="320" alt="Save calibration? The first one of this instrument. Discard, Save">

*Nothing is stored before you choose Save.*

A large change of the scale means that a contact was bad or that the resistor is another one: choose **Discard** and
repeat. The calibration is stored in one of two flash pages in turn, with a checksum. Below 3.4 V at the battery
nothing is stored, and the new calibration is lost when you switch off: charge the instrument first.

## When to do it again

Small shifts of the jaws or a different contact need only a [zero](zero-and-compare.md#zero), not a calibration.
Calibrate again when a known 100 Ω resistor reads wrong after a zero.
