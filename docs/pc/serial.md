# Which serial commands are there?

For anyone who writes a program without the Python library. Connecting: [README.md](README.md).

The port is a USB serial port (`2E3C:5740`); the baud rate does not matter. A command is one line of text ending
with a line feed, at most 120 characters. The answer ends with a line that starts with `OK` or `ERR`; only `shot`
ends with `E sum=`. Numbers in commands are whole and not negative.

## State and screen

These do not stop the measurement.

| Command | Answer |
|---|---|
| `id` | `OK LCR-ST1 open firmware 0.1.0 cap=30720 half=1920 scale=32767` |
| `st` | `OK` and pairs `name=value`: `bat` battery in mV, `remote` 1 while a program measures, `clk` and `free` clock error in ppm (now, stored), `freq`, `amp`, `range`, `path` of the generator and the amplifier, and others |
| `shot` | the picture of the screen, see below |
| `key NAME` | acts like a key: `in` (wheel towards the tips), `out` (wheel towards the handle), `press`, `m`, `menu`, `zero`, `compare` |
| `bl N` | backlight 0 to 100 %; also changes the setting **Brightness**, at least 10 % |
| `lcd N` | 0 no drawing, 1 normal, 2 full frames without a pause |
| `run` | gives the measurement back to the screens. Closing the port does the same |

With the settings as delivered `key out` means next and `key in` means back. **Wheel** and **Turn by 180°** each
reverse this.

### `shot`

Rectangles, each starting with `S x y w h`, followed by lines of runs: six hexadecimal digits per run, four for the
colour (RGB565) and two for the length. The runs fill the rectangle row by row. The last line is `E sum=N`: the sum
of colour × length over all runs, modulo 2^32.

## Measuring

These take the measurement away from the screens until `run`, a key, or the port is closed. They send lines without
end; `stop` ends them.

### `m F L G [R]`

Readings of the impedance. `F` 0, 1, 2 = 100 Hz, 1 kHz, 10 kHz. `L` 0, 1 = 0.3 V, 0.5 V. `G` 4 to 32 = groups per
reading; more groups are slower and quieter. `R` 0, 1 fixes the range (100 Ω, 10 kΩ); without it the range is
automatic. Each reading is one line:

```text
M seq freq range gv gi groups kept quality mre mim zre zim se v ez
```

| Field | Meaning |
|---|---|
| `seq`, `freq`, `range` | number, frequency index, range |
| `gv`, `gi` | gain steps of voltage and current, gain = 2^n |
| `groups`, `kept` | groups measured, groups used |
| `quality` | sum of 1 not calibrated, 2 overload, 4 noisy, 8 dropped groups, 16 open, 32 lost samples |
| `mre`, `mim` | raw ratio of voltage and current |
| `zre`, `zim` | the corrected impedance in ohm |
| `se`, `v`, `ez` | relative noise of the ratio; voltage in ADC codes; noise of the impedance in ohm |

### `dio`

The diode test, about 10 lines per second: `D kind pol mV(0.3) mV(1) mV(3) peak_mA peak_mV rate rest`. `kind` 0 no
current, 1 diode, 2 conducts both ways. `pol` is 1 or -1. `nan` means that the current was not reached.

### `cont R`

Continuity below `R` ohm, 1 to 100. A line `T on OHM` or `T off OHM` at every change.

## Calibration

| Command | What it does |
|---|---|
| `cal open`, `cal short`, `cal r100`, `cal r10k` | one step at all frequencies. Ends with `C done`, `C wrong part` or `C unsteady` |
| `cal solve X Y` | takes the steps together. `X` and `Y` are the true values in whole ohms, up to 200 and 20000; `Y` = 0 links the ranges without the value |
| `cal save` | **writes** the calibration in use and the settings to the flash |
| `cal load` | reads them back |
| `cal reset` | nominal values until the next start or `cal load` |

`cal save` and `cal load` can answer `ERR empty`, `ERR bad`, `ERR battery` or `ERR write`.

## For developers

These work on the signal path itself.

| Command | What it does |
|---|---|
| `set F A R` | frequency index, DAC amplitude 0 to 2047, range |
| `path V3` | amplifier input `V` or `I` and gain step 0 to 7 |
| `blk H S P...` | endless sums over `H` blocks of 1920 samples, `S` skipped after a switch, for the paths `P` in turn. `H` is even, 2 to 64; `S` 0 to 16; at most 16 paths |
| `raw H [P K]` | samples of `H` blocks, at most 16; with `P` the path changes after block `K` |
| `stop` | ends blocks, readings and captures |
| `adc S D` | sample time code 0 to 7, ADC clock 0, 1 = 24, 12 MHz |
| `clk N` | ticks of the 48 MHz clock in `N` milliseconds of the PC, 1 to 1500 |
| `trim N` | 1, 0: the clock follows the PC, or not |
