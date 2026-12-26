# What is inside the LCR-ST1?

For anyone who repairs the tweezers or writes firmware for them. The pins are those that `app/hw/` uses.

## Chips

| Part | Type |
|---|---|
| Microcontroller | Artery AT32F403ACGU7: Cortex-M4F, 1 MB flash, 224 KB RAM as configured, QFN48 |
| Display | 1.14 inch, 240 × 135, controller ST7789, SPI |
| Amplifier before the ADC | PGA112, gain 1 to 128, two inputs |
| Battery | 250 mAh, lithium |

There is no crystal: the system clock of 48 MHz comes from the internal oscillator of the microcontroller.

## How it measures

The DAC makes a sine. It goes through the part between the jaws into an amplifier with a reference resistor of 100 Ω
or 10 kΩ. The PGA112 passes either the voltage on the part or the current through it to ADC3. The firmware measures
them one after the other and takes the ratio.

| Frequency | DAC steps per period | Samples per period |
|---|---|---|
| 100 Hz | 960 | 3840 |
| 1 kHz | 480 | 384 |
| 10 kHz | 96 | 64 |

## Pins

| Pin | Use | Active |
|---|---|---|
| PA0 | ADC3 channel 0: output of the PGA112 | |
| PA1 | ADC1 channel 1: battery through a 1:2 divider | |
| PA3 | reference resistor: 0 = 100 Ω, 1 = 10 kΩ | |
| PA4 | DAC1: test sine | |
| PA5, PA6, PA7 | PGA112: chip select, clock, data | select low |
| PA11, PA12 | USB | |
| PA13, PA14 | SWD | |
| PA15 | display chip select | low |
| PB0 | buzzer, TMR3 channel 3, 4 kHz | |
| PB1, PB2 | display reset, data or command | low = reset, low = command |
| PB3, PB5 | display clock and data, SPI3 | |
| PB6 | power latch: 1 = stay on, 0 = off | |
| PB7 | key M | high |
| PB10 | backlight, TMR2 channel 3 | high |
| PB13, PB15 | wheel towards the tips, wheel towards the handle | low |
| PB14 | wheel pressed; the bootloader looks at it too | low |
| PD0 | power key | low |

The firmware must set PB6 soon after the start: the power key holds the supply only as long as it is pressed.

## Flash

| Address | Content |
|---|---|
| `0x08000000`–`0x08005FFF` | factory bootloader, never written |
| `0x08006000`–`0x0805FFFF` | room for this firmware; it uses less than half |
| `0x08060000`–`0x0809FFFF` | disk of the factory firmware with `history.csv` |
| `0x080FC000`, `0x080FC800` | this firmware: calibration and settings, two copies |
| `0x080FF800` | factory calibration and settings, neither read nor written by this firmware |

A page is 2 KB.

## Bootloader

- It opens when the wheel is pressed at power-on, or when no plausible firmware is in the flash. It checks this
  before it starts the firmware.
- USB `2E3C:5720`, a disk of 8 MB with the label `FNIRSI IAP`.
- A file with the extension `.BIN` is written from `0x08006000` on. The bootloader does not look at its content.
- Blocks are written in the order they arrive; the position on the disk does not count.
- A name made of `A` and six hexadecimal digits is taken as an address.
- It starts the firmware only if the lower 20 bits of the initial stack pointer are below `0x38000`.

The read protection of the chip is on. Removing it erases the whole flash, with the bootloader.
