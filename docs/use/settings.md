# What does each row of the menu do?

For anyone who wants to change a setting. Hold **M** to open the menu.

| | |
|---|---|
| <img src="../../images/menu.png" width="320" alt="Menu: Test level 0.5 V, Model Auto, Tolerance ±5 %, Compare with E value"> | <img src="../../images/menu-edit.png" width="320" alt="Test level being changed, 0.5 V between arrows"> |
| Turn the wheel to choose a row | Press it, turn to change, press again |

*Screens are drawn by the firmware's own code on a PC.*

Rows with On and Off, and the row **Wheel**, change with the press itself.

**M** goes back. Changed settings are stored when you leave the menu; `Settings stored` appears.

| Row | Values | At first | What it does |
|---|---|---|---|
| Test level | 0.3 V, 0.5 V | 0.5 V | voltage at open jaws, RMS; diode and continuity always use 0.5 V |
| Model | Auto, Series, Parallel | Auto | [series or parallel model](main-screen.md#modes) |
| Tolerance | ±1, ±2, ±5, ±10, ±20 % | ±5 % | limit of [compare](zero-and-compare.md#compare) |
| Compare with | E value, Measured | E value | the reference of compare |
| Long beep on | Off, Pass, Fail | Fail | which result of compare gives a long beep |
| Keep last value | On, Off | On | the last value stays after the part is released |
| Continuity below | 10, 30, 100 Ω | 30 Ω | limit of the [continuity test](diode-and-continuity.md#continuity) |
| Sounds | On, Off | On | click and beeps of the readings |
| Power off after | 5, 10, 30 min, Never | 10 min | without a part and without a key; not while connected to a PC |
| Brightness | 20, 40, 60, 80, 100 % | 100 % | |
| Theme | Dark, Light | Dark | |
| Turn by 180° | On, Off | Off | turns the picture and the direction of the wheel |
| Wheel | Normal, Reversed | Normal | direction of the wheel; press to change |
| Calibration | | | [calibration](calibration.md) |
| About | | | firmware, calibration, battery, PC link |

With **Sounds** off you still hear the continuity beep, the end of each calibration step, the end of a zero and the
low-battery beeps.

<img src="../../images/menu-light.png" width="320" alt="Menu in the light theme">

*The light theme.*

`Settings not stored` means that the battery is below 3.4 V or that the writing failed. The settings work until you
switch off.

**About** shows `Calibration` `own, record N`, where N counts how often the instrument has stored its data, or `none`.
