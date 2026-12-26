# Third-party components

For everyone who uses or redistributes this repository: which parts come from others, under which licence, and what
you must get yourself.

The project's own code and documentation are under the MIT licence (see [LICENSE](LICENSE)). The components below are
the exceptions. Each keeps its own licence, and the licence text lies beside the files.

## Included

| Component | Version | Licence | Where | Changes |
|---|---|---|---|---|
| **[TinyUSB](https://github.com/hathach/tinyusb)**, USB device stack | 0.19.0 | MIT; text: `app/third_party/tinyusb/LICENSE` | `app/third_party/tinyusb/` | none; only the files that the build uses |
| **Ubuntu Condensed derivative FNR-U**, a Modified Version of Ubuntu Condensed Regular (Copyright 2010, 2011 Canonical Ltd.) | raster sets: text 15, 17, 20 px; digits 37, 46, 55 px | Ubuntu Font Licence 1.0; text: `fnui/fonts/Ubuntu-LICENCE.txt` | `fnui/fonts/fn_font_*.c` | outlines converted to grey bitmaps: `fnui/fonts/LICENCE.md` |

The arrows and pictograms in `fnui/fonts/fn_arrows.c` and `fn_icons.c` are the project's own drawings.

`fnui/` is this project's own drawing library. The scripts that generate its tables and fonts are not part of this
repository, so the paths that `fnui/fonts/LICENCE.md` and the comments in `fnui/` name (`src/`, `fng/`, `fng2/`,
`c/`, `lib/`, `ui/`, `tools/`, `build_fonts.py`, `fonts/FORMAT.md`) do not exist here. The full text of the font
licence is `fnui/fonts/Ubuntu-LICENCE.txt`.

## Linked into the prebuilt file

`release/LCR-ST1.bin` contains functions of two libraries that come with the compiler. Their sources are not here.

| Component | Version | Licence |
|---|---|---|
| **newlib**, C library and mathematics library | 4.5.0 | permissive notices of Sun Microsystems, Red Hat, ARM and Linaro; text: `release/NOTICES.txt` |
| **libgcc** | GCC 14.2.1 | GPL-3.0 with the GCC Runtime Library Exception 3.1 |

## Not included (you get them yourself)

| Component | Used by | Note |
|---|---|---|
| FNIRSI factory firmware of the LCR-ST1 | the way back, see [docs/recovery.md](docs/recovery.md) | not redistributed; no part of it is in this repository |
| Manual and datasheets of the manufacturers | the hardware pages cite facts from them | belong to their owners |
| Arm GNU toolchain, newlib | firmware build | versions: [docs/develop/build.md](docs/develop/build.md) |
| Python packages `mcp`, `mcp-types` | MCP server | `pc/requirements.txt` |
| Python packages `unicorn`, `pillow` | checks in the emulator | [docs/develop/build.md](docs/develop/build.md) |

Projects used only as sources of facts are credited in the [README](README.md) and named beside the facts.
