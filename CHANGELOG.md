# Changes

For anyone who wants to know what a version contains. The file to install is always the newest one:
[release/README.md](release/README.md).

## 0.1.0

The first published version.

- Resistance, capacitance and inductance at 100 Hz, 1 kHz and 10 kHz with 0.3 V or 0.5 V; automatic recognition of the
  part, automatic frequency, automatic or fixed series and parallel model.
- Helper values: phase and reactance, D and ESR, Q and series resistance.
- Hold; the last value stays after the part is released.
- Diode test at 1 mA and 3 mA with the direction; continuity with a beep.
- Compare with the nearest E24 or E12 value or with a measured part, tolerance 1 to 20 %.
- Calibration on the instrument with a 100 Ω and a 10 kΩ resistor; zero with open or closed jaws.
- True test frequency for C and L, learned from the clock of a connected PC.
- Settings: sounds, automatic power off, brightness, dark and light theme, screen turned by 180°, wheel direction.
- USB serial port; Python library `pc/lcr.py`, screenshot `pc/screen.py`, MCP server `pc/mcp_server.py`.
