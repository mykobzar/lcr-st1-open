# How do I measure from a PC?

For anyone who wants readings in a script, in a file or in an AI assistant. The USB port of the instrument is a serial
port while this firmware runs.

**Needs:** Linux, Python 3.11 or newer, a USB-C data cable. The library and the screenshot tool use only the Python
standard library; the MCP server needs two packages.

| Page | What for |
|---|---|
| [python.md](python.md) | the library `pc/lcr.py` |
| [mcp.md](mcp.md) | the MCP server `pc/mcp_server.py` for AI assistants |
| [serial.md](serial.md) | the commands themselves, for any language |

## Connect

1. Switch the tweezers on and connect the cable. **Menu → About** shows `PC link` `ready`.
2. The port appears as `/dev/ttyACM0` or with a higher number. The programs find it by the USB product name, which
   begins with `LCR-ST1`.
3. If the port cannot be opened, your user lacks the right to it. On Debian and Ubuntu add it to the group `dialout`
   and log in again:

   ```sh
   sudo usermod -aG dialout "$USER"
   ```

ModemManager may hold a new port for some seconds; the programs wait for it.

## The first picture

In the root of the repository:

```sh
python3 pc/screen.py screen.png
```

This saves the screen of the instrument, three times enlarged, and does not disturb the measurement. A second
argument sets another scale.

## Who measures

While a program measures, the screens of the instrument wait and the battery sign is `PC`. They go on when the program
closes the port, sends `run`, or when you press a key on the instrument.

<img src="../../images/pc.png" width="320" alt="Main screen with the sign PC at the top right">

*A program is connected.*
*Screens are drawn by the firmware's own code on a PC.*

## The clock

The test frequency comes from an oscillator inside the microcontroller. C and L depend on it directly. With a PC
connected the instrument compares its clock with that of the USB port, uses the true frequency, and stores the
difference for use without a PC, if it has stored a calibration, a zero or a setting before. So
connect it to a PC for about ten seconds once in a while, with the main screen showing.
