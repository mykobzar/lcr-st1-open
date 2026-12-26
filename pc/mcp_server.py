"""MCP server for the LCR-ST1 with this firmware.  It only measures and reads: nothing is written to the flash.

    .venv/bin/python pc/mcp_server.py

The environment variable LCR_RECORDS names the folder for recordings (without it: records/ beside pc/).
"""
import csv
import functools
import os
import tempfile
import time

from mcp.server.mcpserver import Image, MCPServer
from mcp.server.mcpserver.exceptions import ToolError
from mcp_types import ToolAnnotations

import screen
from lcr import FREQS, Lcr, LcrError, fmt_si, parse_si

mcp = MCPServer('lcr-st1', instructions="""FNIRSI LCR-ST1 tweezers with the open firmware: 100 Hz / 1 kHz / 10 kHz, 0.3 / 0.5 V RMS.
The person clamps the part; ask them to and wait for the answer before measuring. While a tool works the instrument's own screen stops, then goes on by itself.
If it is not connected, ask to plug the USB cable in. Choose 10 kHz for C below 1.6 nF or L below 1.6 mH, 100 Hz for C above 16 uF
or L above 1.6 H, else 1 kHz. noise_ohm and spread_pct describe repeatability only; the absolute accuracy depends on the calibration of the instrument.""")


def tool(fn):
    @functools.wraps(fn)
    def wrapper(*a, **kw):
        try: return fn(*a, **kw)
        except (LcrError, ValueError) as e: raise ToolError(str(e)) from None
    return mcp.tool(annotations=ToolAnnotations(readOnlyHint=True, destructiveHint=False, idempotentHint=True, openWorldHint=False))(wrapper)


@tool
def lcr_status() -> dict:
    """Firmware, battery and the error of the generator clock (ppm; already corrected in the results). Does not stop the measurement."""
    with Lcr() as d: return d.status()


@tool
def lcr_measure(frequency_hz: int = 1000, level_v: float = 0.5, readings: int = 3) -> dict:
    """Measure the clamped part: main value, series and parallel values, D, Q, phase. About 0.3 s a reading after 1 s."""
    with Lcr() as d: return d.measure(frequency_hz, level_v, max(1, min(readings, 50)))


@tool
def lcr_sweep(level_v: float = 0.5, readings: int = 3) -> dict:
    """The clamped part at 100 Hz, 1 kHz and 10 kHz."""
    with Lcr() as d: return dict(points=[d.measure(f, level_v, max(1, min(readings, 20))) for f in FREQS])


@tool
def lcr_sort(nominal: str, tolerance_pct: float = 5, frequency_hz: int = 1000) -> dict:
    """Compare the clamped part with a nominal value such as "4.7k", "100n" or "10u" (the kind of part is told by the measurement)."""
    target = parse_si(nominal)
    if target <= 0: raise ToolError('the nominal value must be positive')
    with Lcr() as d: m = d.measure(frequency_hz)
    if m['open']: return dict(verdict='no part', **m)
    dev = 100 * (m['value'] / target - 1)
    return dict(verdict='pass' if abs(dev) <= tolerance_pct else 'fail', deviation_pct=round(dev, 3), nominal=fmt_si(target, m['unit']), **m)


@tool
def lcr_watch(duration_s: float = 30, frequency_hz: int = 1000, level_v: float = 0.5) -> dict:
    """Record |Z|, R and X for some time (up to 10 minutes) into a CSV on this computer; returns the path and the limits."""
    duration_s = max(2, min(duration_s, 600))
    with Lcr() as d: r = d.readings(frequency_hz, level_v, 10 ** 6, timeout=duration_s)
    path = os.environ.get('LCR_RECORDS') or os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'records')
    os.makedirs(path, exist_ok=True); path = os.path.join(path, time.strftime('watch-%Y%m%d-%H%M%S.csv'))
    with open(path, 'w', newline='') as f:
        w = csv.writer(f); w.writerow(['t_s', 'z_ohm', 'r_ohm', 'x_ohm', 'flags'])
        for i in r: w.writerow(['%.2f' % (i['t'] - r[0]['t']), abs(i['z']), i['z'].real, i['z'].imag, ' '.join(i['flags'])])
    z = [abs(i['z']) for i in r]
    return dict(path=path, readings=len(r), z_min_ohm=min(z), z_max_ohm=max(z), z_first_ohm=z[0], z_last_ohm=z[-1])


@tool
def lcr_diode() -> dict:
    """Forward voltage of the clamped diode at 0.3, 1 and 3 mA and its polarity (up to about 0.7 V)."""
    with Lcr() as d: return d.diode()


@tool
def lcr_screenshot() -> Image:
    """The instrument's screen. Does not stop the measurement."""
    with Lcr() as d: px = d.screenshot()
    with tempfile.TemporaryDirectory() as t:
        screen.png(t + '/s.png', px, 2); return Image(data=open(t + '/s.png', 'rb').read(), format='png')


def main(): mcp.run()


if __name__ == '__main__': main()
