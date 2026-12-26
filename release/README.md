# What is in the prebuilt file?

For anyone who installs the firmware without building it. This is the firmware image of version 0.1.0 for the FNIRSI
LCR-ST1, built from the sources in this repository with `make fw`.

## Download

**[Download LCR-ST1.bin](https://github.com/mykobzar/lcr-st1-open/raw/main/release/LCR-ST1.bin)**

What to do with it: [../docs/getting-started.md](../docs/getting-started.md).

> **Before you install**
>
> - The file is only for the **LCR-ST1**, not for the LCR-ST2 or other tweezers.
> - Do not rename it. The bootloader reads a name made of `A` and six hexadecimal digits as the address to write to.
> - After the install the tweezers need a calibration with a 100 Ω and a 10 kΩ resistor:
>   [../docs/use/calibration.md](../docs/use/calibration.md).
>
> Read [../docs/safety.md](../docs/safety.md) first.

Nothing here is a FNIRSI file.

## Check the file

In a copy of the repository (`git clone https://github.com/mykobzar/lcr-st1-open`, or **Code → Download ZIP** on its
GitHub page):

```sh
cd release
sha256sum -c SHA256SUMS
```

Expected:

```text
LCR-ST1.bin: OK
```

On Windows, in PowerShell, compare the output with the table below:

```powershell
Get-FileHash LCR-ST1.bin
```

If the line does not end with `OK`, or the sums differ, do not install the file.

| File | Version | Size | sha256 |
|---|---|---|---|
| `LCR-ST1.bin` | 0.1.0 | 146 608 bytes | `d2979967ac35d04f896b08add2861a7afbcedbe36763fe9c439a6e69f1ecb4e0` |

## Notes

- After the install **Menu → About** shows `Firmware` `0.1.0`, and the serial command `id` answers
  `OK LCR-ST1 open firmware 0.1.0 ...`.
- The USB ID is `2E3C:5740`, the USB product name is `LCR-ST1 open firmware`.
- What the version contains: [../CHANGELOG.md](../CHANGELOG.md).
- Licences of the libraries inside the file: [NOTICES.txt](NOTICES.txt).
