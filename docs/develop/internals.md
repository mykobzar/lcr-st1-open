# How is the code laid out?

For developers who want to change this firmware. How to build and check: [build.md](build.md).

## Folders

| Folder | Content | Touches hardware |
|---|---|---|
| `app/core/` | portable logic, see the next table | no |
| `app/ui/` | `show.c`: from a reading to what is shown; `work.c`: screens, keys, menu, power | no |
| `design/src/` | the drawing of each screen, with the library `fnui` | no |
| `app/hw/` | registers, start-up, linker file, clock, keys, sampling, display, flash, USB | yes |
| `app/tests/` | checks | no |
| `fnui/` | drawing library and fonts | no |
| `pc/` | Python side | |

| File in `app/core/` | What |
|---|---|
| `sig.c` | the test sine, sums over blocks of samples, captures |
| `meas.c` | readings: gains, range, groups, noise |
| `calib.c`, `calrun.c` | the corrections and their solution; one run of a calibration |
| `zero.c`, `clock.c` | zero of the jaws; the true frequency |
| `probe.c` | diode and continuity |
| `derive.c`, `eseries.c` | C, L, D, Q from the impedance; standard values |
| `store.c`, `inst.c` | the flash record; the settings |
| `keys.c`, `cmd.c`, `app.c` | keys, serial commands, the main loop |
| `hal.h` | everything the logic asks from the hardware |

The same logic runs in the firmware and in the checks on a PC; each brings its own `hal_*` functions. The emulator runs
the firmware image itself.

## One reading

1. Timers lock the DAC and the ADC to each other, so a block holds a whole number of periods.
2. The interrupt multiplies the samples with a sine and a cosine and adds them up. This is a Fourier sum at one
   frequency.
3. `meas.c` measures groups in the order voltage, current, current, voltage. A slow drift cancels in this order.
4. Groups that do not agree with the others are left out; a contact that jumps does not spoil the mean.
5. `cal_z` in `calib.c` turns the ratio into the impedance. `K` is the range factor, `Zs` the impedance of the
   closed jaws, `Yo` the stray admittance of the open jaws, all complex:

   ```text
   D = K * ratio - Zs        Z = D / (1 - D * Yo)
   ```

## The flash record

`store.c` keeps the calibration and the settings in one record with a version, a number and a CRC-32, in two pages
that are written in turn. The newest valid record counts. New settings go to the end of `settings_t` with a new
`VERSION`, and the length of every older version stays in `set_bytes`, so older records are still read.

`app/hw/flash.c` takes the number of a copy, never an address. The code that writes runs from RAM.

## Memory

Code that runs while the flash is written has to lie in the first 128 KB of the flash. `app/hw/link.ld` puts code
there and the fonts behind it. The file ends before `0x08060000`, where the factory firmware has its disk.

## Main loop

The main loop handles USB, commands, readings, keys and drawing. The watchdog restarts the instrument after 2
seconds without the main loop. The keys are read in the 1 ms tick, so 6 seconds on the power key switch off even if
the loop hangs.

## Add a setting

1. Add the field at the end of `settings_t` in `app/core/inst.h` and its limits in `settings_ok`.
2. Raise `VERSION` in `store.c` and add the length to `set_bytes`; the size check beside it changes too.
3. Add the row to the menu in `app/ui/work.c`.
4. Run `make`. `store_test` checks that records of older versions are read.
