# How do I use the Python library?

For anyone who writes scripts. `pc/lcr.py` needs Linux and no other packages. Connecting: [README.md](README.md).

```python
import sys
sys.path.insert(0, 'pc')
from lcr import Lcr

with Lcr() as d:
    print(d.status())
    r = d.measure(1000)
    print(r['name'], r['text'])
```

With a 400 Ω resistor and no calibration it prints:

```text
{'firmware': '0.1.0', 'battery_v': 3.965, 'clock_ppm': 0, 'free_clock_ppm': 0}
Rs 400 ohm
```

Open the port only for the job, as the `with` block does. When it ends, the instrument measures by itself again.

## Methods of `Lcr`

| Method | What it returns |
|---|---|
| `status()` | `firmware`, `battery_v`, `clock_ppm` (error of the clock now), `free_clock_ppm` (the stored one). Does not stop the measurement |
| `measure(hz=1000, level=0.5, n=3)` | the mean of `n` readings, see below |
| `readings(hz=1000, level=0.5, n=3, groups=8, timeout=None)` | a list of single readings: `z` (complex, ohm), `uncertainty_ohm`, `flags`, `t` |
| `diode(n=3)` | `kind`, `polarity`, `vf_mv_at_0_3_ma`, `vf_mv_at_1_ma`, `vf_mv_at_3_ma`, `peak_ma`, `peak_mv` |
| `screenshot()` | 240 × 135 pixels as a list of RGB565 numbers; `screen.png(path, pixels, scale)` saves them |
| `ask(command)` | the answer lines of a [serial command](serial.md) |

`hz` is 100, 1000 or 10000. `level` is 0.3 or 0.5. Errors are raised as `LcrError`: no instrument, connection lost, no
reading, a wrong parameter.

## The result of `measure`

| Key | Meaning |
|---|---|
| `open` | `True`: nothing between the tips; then the values are missing |
| `name`, `value`, `unit`, `text` | the main value: R, C or L by the angle, parallel above 1 kΩ, for example `Cp`, 9.874e-08, `F`, `98.74 nF` |
| `frequency_hz`, `true_frequency_hz` | the nominal frequency, and the one used for C and L |
| `level_v` | the test level |
| `z_ohm`, `theta_deg`, `rs_ohm`, `x_ohm`, `rp_ohm` | the impedance |
| `cs_f`, `cp_f` or `ls_h`, `lp_h`, `d`, `q` | present when the sign of the reactance fits |
| `readings`, `spread_pct` | number of readings; largest minus smallest value in percent |
| `noise_ohm` | uncertainty from the noise. It is not the accuracy |
| `flags` | `not calibrated`, `overload`, `noisy`, `dropped groups`, `open`, `lost samples` |

## Example: one part at three frequencies

```python
import sys
sys.path.insert(0, 'pc')
from lcr import FREQS, Lcr

with Lcr() as d:
    for hz in FREQS:
        r = d.measure(hz)
        print(hz, 'open' if r['open'] else (r['name'], r['text'], r['flags']))
```

`fmt_si(value, unit)` turns a number into text such as `98.74 nF`; `parse_si('4.7k')` does the opposite.
