# Open firmware for the FNIRSI LCR-ST1 tweezers

Firmware in C, written from scratch, that replaces the factory firmware of the FNIRSI LCR-ST1 smart tweezers, with a
Python library and an MCP server to measure from a PC. The project is not made or supported by FNIRSI: you install and
use it at your own risk.

| | |
|---|---|
| <img src="images/c99n.png" width="320" alt="Main screen: AUTO, 1 kHz, 0.5 V, Cp 98.74 nF, D 0.0003, ESR 547 mΩ"> | <img src="images/cmp-pass.png" width="320" alt="Compare: Rp 4.650 kΩ, PASS, −1.07 % of 4.700 kΩ"> |
| A capacitor: value, loss factor and ESR | Compare with the nearest standard value |

*Screens are drawn by the firmware's own code on a PC.*

## Getting started

You need the tweezers, a PC, a USB-C cable that carries data, and two resistors for the calibration: 100 Ω and 10 kΩ.

**1. Download the file: [LCR-ST1.bin](https://github.com/mykobzar/lcr-st1-open/raw/main/release/LCR-ST1.bin)**

> **Before you copy the file**
>
> - **This firmware does not use the factory calibration.** Calibrate after the install (step 5).
> - **Do not rename the file, and copy only this one file.**
> - **Do not unplug the cable while the file is copied.**
>
> Why, and the other risks: [docs/safety.md](docs/safety.md).

**2. Switch the tweezers off.** Hold the **wheel** pressed and switch on with the **power key**. The screen of the
bootloader appears.

**3. Connect the USB cable.** A small USB disk named `FNIRSI IAP` appears on the PC.

**4. Copy the file onto that disk.** On Linux use `mcopy`, as [docs/install.md](docs/install.md#linux) shows; do
not use a Mac ([why](docs/install.md#macos)). The tweezers restart by themselves. Screen dark? Do steps 2 to 4 again.

**5. Calibrate:** hold **M**, turn the wheel to **Calibration**, press it, press it again on **Start**, and do
what the screen says. It takes about two minutes.

The same steps in more detail: [docs/getting-started.md](docs/getting-started.md).

**More on this page:** [Documentation](#documentation) · [Features](#features) ·
[Compared with the factory firmware](#compared-with-the-factory-firmware) · [Safety](#safety)

## Documentation

| Topic | Pages |
|---|---|
| **Install** | [Getting started](docs/getting-started.md) · [Installation](docs/install.md) · [Firmware file](release/README.md) · [Safety](docs/safety.md) · [Way back and recovery](docs/recovery.md) |
| **Use** | [Main screen and keys](docs/use/main-screen.md) · [Calibration](docs/use/calibration.md) · [Zero and compare](docs/use/zero-and-compare.md) · [Diode and continuity](docs/use/diode-and-continuity.md) · [Settings](docs/use/settings.md) |
| **Measure from a PC** | [Overview](docs/pc/README.md) · [Python library](docs/pc/python.md) · [MCP server](docs/pc/mcp.md) · [Serial commands](docs/pc/serial.md) |
| **Hardware** | [The board and the pins](docs/hardware/lcr-st1.md) · [Shortcomings of the factory firmware](docs/hardware/factory-firmware-issues.md) |
| **Development** | [Build and check](docs/develop/build.md) · [Internals](docs/develop/internals.md) |
| **State of the project** | [What it does](docs/status.md) · [Changes](CHANGELOG.md) |

The same list with a short description of each page: [docs/README.md](docs/README.md).

## Features

### Resistors, capacitors and inductors

Clamp a part: the firmware finds out what it is, chooses the test frequency (100 Hz, 1 kHz or 10 kHz) and the series
or parallel model, and shows the value with two helper values. The digits stay grey while the reading is still
moving; a green mark and a click say that it is settled. When you let the part go, the last value stays on the
screen.

| | |
|---|---|
| <img src="images/l10m.png" width="320" alt="Ls 10.00 mH, Q 62.80, Rs 1.00 Ω at 1 kHz"> | <img src="images/keep-open.png" width="320" alt="Clamp the next part; the last value 100.0 pF dim, with the word LAST"> |
| An inductor: Q and series resistance | The part is released: the last value stays |

More: [docs/use/main-screen.md](docs/use/main-screen.md).

### Compare

Press the power key with a part between the tips: the standard value (E24 or E12) nearest to this part, or the part
itself, becomes the reference for the parts that follow. The screen shows the deviation and `PASS` or `FAIL`; a long
beep can mark either one.

More: [docs/use/zero-and-compare.md](docs/use/zero-and-compare.md).

### Diodes and continuity

The forward voltage of a diode at 1 mA and at 3 mA, with its direction. Continuity with a beep below 10, 30 or 100 Ω.

| | |
|---|---|
| <img src="images/diode-plus.png" width="320" alt="Diode: Vf 0.204 V, direction plus, 0.233 V at 3 mA"> | <img src="images/cont-on.png" width="320" alt="Continuity: 0.8 Ω, BEEP, below 30 Ω"> |
| A Schottky diode | Continuity |

More: [docs/use/diode-and-continuity.md](docs/use/diode-and-continuity.md).

### Calibration on the instrument

Open jaws, closed jaws, a 100 Ω and a 10 kΩ resistor. Each step starts by itself when the right part sits still. The
calibration corrects amplitude and phase at every frequency, and is stored in two copies with a checksum.

<img src="images/cal-again.png" width="320" alt="Calibration, step 3 of 4: Clamp 100 Ω again, contact 2, best counts">

*The 100 Ω resistor is clamped several times and the best contact counts.*

More: [docs/use/calibration.md](docs/use/calibration.md).

### From a PC

The USB port is a serial port. `pc/lcr.py` measures from Python, `pc/mcp_server.py` lets an AI assistant measure,
sort, sweep and record. Both only read. More: [docs/pc/README.md](docs/pc/README.md).

## Compared with the factory firmware

The rows compare this firmware with the factory firmware V1.6.

| | Factory firmware | This firmware |
|---|---|---|
| Resistance of the jaws | subtracted from the magnitude of the impedance as a plain number | subtracted as a complex number |
| Phase | not calibrated | calibrated at each frequency |
| Range after open jaws | can stay on the 10 kΩ range for a small part | chosen anew for each part |
| Diode | half of the peak-to-peak voltage | the voltage at 1 mA and at 3 mA |
| Test frequency | set by hand | chosen by the value of the part, or set by hand |
| Series or parallel | chosen by the firmware | chosen by the firmware, or set by hand |
| Stored calibration | one copy without a checksum | two copies, each with a checksum |
| USB in normal use | a disk with the file `history.csv` | a serial port; there is no history file |

More about the shortcomings among them:
[docs/hardware/factory-firmware-issues.md](docs/hardware/factory-firmware-issues.md).

## Safety

- Discharge capacitors before you measure them. Do not touch a powered circuit with the tips.
- Copy only `LCR-ST1.bin` onto the disk of the bootloader, under its own name.
- The bootloader stays in the instrument. It opens with the wheel whatever firmware is installed.
- You can go back to the factory firmware the same way: [docs/recovery.md](docs/recovery.md).

All of it, with the reasons: [docs/safety.md](docs/safety.md).

## Repository layout

| Path | What |
|---|---|
| `app/core/` | the measuring core, calibration, storage, serial commands; no hardware access |
| `app/hw/` | the hardware: start-up, sampling, display, flash, USB |
| `app/ui/`, `design/src/` | the screens and the keys |
| `app/tests/` | the checks that run on a PC |
| `app/third_party/tinyusb/` | the USB stack |
| `fnui/` | the drawing library and the fonts |
| `pc/` | the Python library and the MCP server |
| `release/` | the prebuilt firmware file |
| `docs/`, `images/` | the documentation and its pictures |

How to build and check: [docs/develop/build.md](docs/develop/build.md).

## Licences

The code and the documentation of this project are under the MIT licence: [LICENSE](LICENSE). The parts that come from
other projects, with their licences: [THIRD_PARTY.md](THIRD_PARTY.md).

## Credits and related projects

- [TinyUSB](https://github.com/hathach/tinyusb), the USB stack.
- [fnirsi-lcr-st1-rot180](https://github.com/patryksi11/fnirsi-lcr-st1-rot180), a change of the factory firmware that
  turns the screen; it showed the display settings for the turned picture.
- [dps-150p-open](https://github.com/mykobzar/dps-150p-open), open firmware for the FNIRSI DPS-150 and DPS-150P, with
  the same drawing library.
