# How do I build the firmware and run the checks?

For developers. Nothing on this page talks to an instrument.

## What you need

Linux with `make`, a C compiler for the PC, Python 3.11 or newer, and the Arm toolchain. On Debian 13:

```sh
sudo apt install make gcc gcc-arm-none-eabi libnewlib-arm-none-eabi python3-venv
python3 -m venv .venv
.venv/bin/pip install unicorn==2.1.4 pillow==13.0.0
```

`unicorn` and `pillow` are needed only for the checks in the emulator. The Makefile uses `.venv` in the root of the
repository if it is there.

## Build

```sh
cd app
make -j4 fw
```

The result is `app/build/LCR-ST1.bin`. With `arm-none-eabi-gcc` 14.2.1 of Debian 13 it is the same file, byte for
byte, as `release/LCR-ST1.bin`:

```sh
sha256sum build/LCR-ST1.bin ../release/LCR-ST1.bin
```

Another compiler or library version gives a different file. To use a toolchain that is not in the path, give its
prefix: `make TC=<folder>/bin/arm-none-eabi- fw`.

## Check

```sh
make -j4
```

This builds the image and runs everything below. It takes up to a few minutes, depending on the PC.

| Target | What it checks |
|---|---|
| `make fw` | the image: vectors, stack pointer, size; flash is written by one routine, on the two pages of this firmware |
| `make host` | keys, commands, sums, storage, diode and continuity, the measuring core on eight simulated inputs, all screens by keys |
| `make emu` | the image itself in an emulator: start, display, keys, USB, readings, power off, watchdog, flash |

`make host` can be split: `meas`, `probe`, `store`, `work`. The cases of `make emu` have their own targets, for
example `make emu-store`.

The emulator has a model of the peripherals. Its analogue part is ideal.

## Pictures

```sh
make shots
```

This writes every screen as a PNG file to `app/build/shots/`. The pictures in `images/` come from there.
