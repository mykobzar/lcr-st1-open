# How do I test diodes and continuity?

For anyone who wants more than R, C and L. Press the wheel until the top left tile shows the diode symbol or `CONT`.

## Diode

<img src="../../images/diode-plus.png" width="320" alt="Vf 0.204 V, Dir +, 3 mA 0.233 V">

*A Schottky diode.*
*Screens are drawn by the firmware's own code on a PC.*

- `Vf` is the forward voltage at 1 mA. Dashes mean that the diode did not reach 1 mA.
- The right helper value is the forward voltage at 3 mA. If the diode does not reach 3 mA, it is the one at 0.3 mA.
- `Dir` is the direction, `+` or `−`. Turn the diode around in the jaws and the sign changes. Clamp a diode with a
  known cathode once to see which sign belongs to which arm.

The voltage at open jaws is about 0.7 V. Schottky diodes conduct well; silicon diodes reach about 1 mA; LEDs do not
conduct and show `OPEN`. A part that conducts in both directions shows `Not a diode`.

The test averages three periods of a 100 Hz sine for the voltage and three for the current, and reads the voltage
where the current is 1 mA. The wheel does not change the frequency here, and the level is always 0.5 V.

## Continuity

| | |
|---|---|
| <img src="../../images/cont-on.png" width="320" alt="0.8 Ω, BEEP, below 30 Ω"> | <img src="../../images/cont-off.png" width="320" alt="59.6 Ω, no beep, below 30 Ω"> |
| Below the limit: a beep | Above it |

The instrument beeps while the resistance is below the limit, and stops when it is 20 % above it. **Menu →
Continuity below** sets 10, 30 or 100 Ω. A check is made every 5 ms at 1 kHz. The beep also sounds when the sounds
are switched off.

The value on the screen is an estimate. For an exact one use the mode `R`.
