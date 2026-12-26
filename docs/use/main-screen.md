# What do the screen and the keys do?

For anyone who measures with the tweezers.

<img src="../../images/c99n.png" width="320" alt="Main screen: top row AUTO, 1 kHz, 0.5 V, battery; Cp 98.74 nF; D 0.0003, ESR 547 mΩ">

*A capacitor of 100 nF.*
*Screens are drawn by the firmware's own code on a PC.*

- **Top row:** mode, test frequency, test level, battery. A brighter tile is a setting you fixed; a quiet one was
  chosen by the instrument.
- **Middle:** the kind of value, the value, its unit, one state word. Digits are grey while the reading moves. A
  green mark and a short click say that it is settled.
- **Bottom:** two helper values.

## Keys

| Key | Short | Hold (0.8 s) |
|---|---|---|
| **Wheel**, turn | test frequency: automatic, 100 Hz, 1 kHz, 10 kHz | |
| **Wheel**, press | next mode: `AUTO`, `R`, `C`, `L`, diode, `CONT` | [zero](zero-and-compare.md#zero) |
| **M** | hold the reading; again: go on | [menu](settings.md) |
| **Power key** | [compare](zero-and-compare.md#compare) on or off | switch off |

Turning the wheel towards the handle means next or right; **Menu → Wheel** reverses it. While you hold a key, a bar on
the screen names what is going to happen. Holding the power key for 6 seconds always switches the instrument off.

<img src="../../images/hold-menu.png" width="320" alt="Bar at the bottom: Hold: menu">

*The bar fills while M is held.*

## Modes

| Mode | Main value | Helper values |
|---|---|---|
| `AUTO` | R, C or L, whatever the part is | as below |
| `R` | resistance `Rs` or `Rp` | angle `Ph`, reactance `X` |
| `C` | capacitance `Cs` or `Cp` | loss factor `D`, series resistance `ESR` |
| `L` | inductance `Ls` or `Lp` | quality factor `Q`, series resistance `Rs` |
| diode symbol | forward voltage `Vf` | [diode test](diode-and-continuity.md) |
| `CONT` | resistance | [continuity](diode-and-continuity.md#continuity) |

The letter **s** means the series model, **p** the parallel model. By itself the instrument changes to parallel
above about 1.4 kΩ of impedance and back to series below about 700 Ω. **Menu → Model** fixes one of them.

If the part does not fit the mode, for example a resistor in the mode `C`, the value is `0L`.

| | |
|---|---|
| <img src="../../images/r10k.png" width="320" alt="Rp 9.997 kΩ, Ph 0.0°, X 0.00 Ω"> | <img src="../../images/r01.png" width="320" alt="Rs 100.0 mΩ"> |
| 10 kΩ, parallel model | 0.1 Ω, series model |

| | |
|---|---|
| <img src="../../images/l10m.png" width="320" alt="Ls 10.00 mH, Q 62.80, Rs 1.00 Ω"> | <img src="../../images/mode-c-wrong.png" width="320" alt="Mode C, value 0L"> |
| 10 mH | A resistor in the mode `C` |

## Test frequency

With the automatic frequency each part is first measured at 1 kHz, then the frequency is chosen once:

| Part | 10 kHz | 1 kHz | 100 Hz |
|---|---|---|---|
| Capacitor | below 1.6 nF | between | above 16 µF |
| Inductor | below 1.6 mH | between | above 1.6 H |
| Resistor | | always | |

If you fix a frequency and another one suits the part better, the state word shows `↑ f` (higher) or `↓ f` (lower).

<img src="../../images/hint.png" width="320" alt="Cp 100.0 pF at a fixed 1 kHz with the word ↑ f">

*100 pF at a fixed 1 kHz: a higher frequency suits it better.*

## State words

| Word | Meaning |
|---|---|
| `OPEN` | nothing between the tips |
| `HOLD` | the reading is held; **M** goes on |
| `LAST` | the part is gone, this is its last settled value |
| `PASS`, `FAIL` | result of [compare](zero-and-compare.md#compare) |
| `↑ f`, `↓ f` | another frequency suits the part better |
| `RANGE` | the signal is outside the measuring range |
| `BEEP` | continuity |

| | |
|---|---|
| <img src="../../images/open.png" width="320" alt="Open jaws: OPEN, no value"> | <img src="../../images/hold.png" width="320" alt="HOLD: Cp 100.0 pF"> |
| Open jaws | Hold |

## The last value

When you release a part, its last settled value stays, dimmed, with the word `LAST`, until the next part or a key;
**M** holds it.
So you can clamp, hear the click, let go and read. **Menu → Keep last value** switches this off.

<img src="../../images/keep-open.png" width="320" alt="Clamp the next part, LAST 100.0 pF">

*The part was released.*

## Battery

The battery sign warns below 3.5 V. At 3.3 V the instrument counts down from 10 and switches off. With a program on
the PC connected the sign is `PC`.
