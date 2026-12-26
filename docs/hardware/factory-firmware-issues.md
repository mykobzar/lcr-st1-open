# What are the shortcomings of the factory firmware?

For anyone who has an LCR-ST1 and wonders about a reading, and for developers. The page is about the factory firmware
V1.6. A size marked "calculated" follows from its arithmetic with the part named there.

| # | What it does | What you see | This firmware |
|---|---|---|---|
| 1 | The zero of the closed jaws is subtracted from the magnitude of the impedance; the phase stays as measured | Small inductors read low, large capacitors read high. Calculated for 5.9 µH with 10 mΩ in the jaws: −24 % at 1 kHz | subtracts a complex number |
| 2 | The phase is not calibrated; only the magnitude is corrected | D and ESR of good capacitors depend on the phase error of the input: 0.3° of error gives D = 0.005 | calibrates the phase at each frequency |
| 3 | The way back from the 10 kΩ range to the 100 Ω range has a condition that a normal signal does not meet | A small part clamped after open jaws can be measured with 10 kΩ in series, with much noise | chooses the range for each part |
| 4 | A shifted current signal forces the 100 Ω range, and the same signal is still used for the value | A reading can be wrong while the signal is shifted | chooses the range from the impedance; groups that disagree with the others are left out |
| 5 | The "forward voltage" of a diode is half of the peak-to-peak voltage | The value depends on the test level, and the test current is a few tens of microamperes | reads the voltage at 1 mA and 3 mA |
| 6 | C and L are computed with the nominal frequency, the clock is an internal oscillator with ±1 % | C and L are wrong by the error of the clock; with a PC connected the clock is trimmed | measures the clock when a PC is connected, and stores the difference for use without one |
| 7 | The magnitude is corrected by a table for each frequency and level, one point per decade, made with resistors | The same correction serves ranges and gains it was not made for | separate factors for each gain and range |
| 8 | The zero for small capacitance keeps only the absolute value of the difference | A second zero can double the error instead of removing it | keeps the sign |

## Calibration and storage

- The limits of the calibration are relative to the value stored now, not to the true value. After a bad calibration
  the right resistor can be refused.
- A run that breaks off leaves its finished steps in use, and leaving the menu stores them.
- **Restore** brings the settings back, not the calibration table.
- One copy is stored, without a checksum and without reading it back. If the power fails at that moment, the
  calibration is replaced by nominal values.

This firmware changes nothing before you choose **Save**, stores two copies in turn with a checksum, and reads each
one back.
