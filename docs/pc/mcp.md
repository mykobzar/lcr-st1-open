# How do I let an AI assistant measure?

For someone who works with an AI assistant that can use MCP tools. The server `pc/mcp_server.py` gives it seven
tools. They measure and read; none of them writes to the flash of the instrument.

**Needs:** Linux, Python 3.11 or newer, the instrument connected ([README.md](README.md)).

## Install

1. In the root of the repository:

   ```sh
   python3 -m venv .venv
   .venv/bin/pip install -r pc/requirements.txt
   ```

2. Tell your MCP client how to start the server. Most clients take an entry of this form. Replace `<repo>` with the
   full path of the repository:

   ```json
   {
     "mcpServers": {
       "lcr-st1": {
         "command": "<repo>/.venv/bin/python",
         "args": ["<repo>/pc/mcp_server.py"]
       }
     }
   }
   ```

3. Restart the client and ask for the state of the tweezers. The assistant calls `lcr_status`.

The port is opened for each call and closed after it, so between the calls the instrument measures by itself.

## Tools

| Tool | Parameters | What it does |
|---|---|---|
| `lcr_status` | | firmware, battery, clock error |
| `lcr_measure` | `frequency_hz`, `level_v`, `readings` | measures the clamped part |
| `lcr_sweep` | `level_v`, `readings` | the part at 100 Hz, 1 kHz and 10 kHz |
| `lcr_sort` | `nominal` such as `4.7k` or `100n`, `tolerance_pct`, `frequency_hz` | compares with a value: `pass`, `fail` or `no part` |
| `lcr_watch` | `duration_s` from 2 to 600, `frequency_hz`, `level_v` | records the impedance into a CSV file and returns its path |
| `lcr_diode` | | forward voltage at 0.3, 1 and 3 mA, polarity |
| `lcr_screenshot` | | a picture of the screen |

The meaning of the values: [python.md](python.md#the-result-of-measure).

`lcr_watch` writes to the folder `records/` in the root of the repository. The environment variable `LCR_RECORDS`
names another folder.

## What to know

- You clamp the part. Tell the assistant when it is in place; it cannot see that.
- The server has no tool for the calibration, the settings or the firmware. A program that can open the serial port
  itself can send [every command](serial.md), also `cal save`.
