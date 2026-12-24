# USB programmer for the JieLi AC6321A8 (BD19)

[Back to the main page](../README.md) | [Українська](README.uk.md)

An RP2040 board sends the JieLi USB key (`0x16EF`) on D+/D−. The chip then starts its built-in loader and appears on the PC as the disk `BD19 UBOOT1.00`, so its flash can be read.

> [!WARNING]
> - The ground of the ATORCH board may be connected to the **230 V** mains. Connect the programmer **only** when the ATORCH is unplugged.
> - The supply module HLK-PM01 itself has 230 V on its input. Insulate it.
> - Do not open or format the disk `BD19 UBOOT1.00`.

![Schematic](hardware/schematic.svg)

| Front | Back | Connected |
|---|---|---|
| ![Front](hardware/programmer_front.jpg) | ![Back](hardware/programmer_back.jpg) | ![Connected](hardware/connected.jpg) |

## Connections

| ATORCH header | Signal | Programmer |
|---|---|---|
| 1 | +5 V | +5 V of the supply |
| 2 | GND | common GND |
| 3 | 3.3 V | **leave open** |
| 4 | D− | USB D−, and GP2 through 100 Ω |
| 5 | D+ | USB D+, and GP3 through 100 Ω |

The button is between GP4 and GND. The V pin of the USB Type-C board stays open. Wiring on a 10×24 perfboard, with labels in Ukrainian: [top](hardware/wiring_top_uk.png), [solder side](hardware/wiring_bottom_uk.png).

## Parts

RP2040 Pro Micro, USB Type-C board with D+/D−, isolated 5 V supply (HLK-PM01), two 100 Ω resistors, a button, a switched extension lead for the supply.

## Reading the chip

This was done on the real device on 15 December 2026: two full reads of 1024 KB were equal. The program only reads, its write and erase commands are blocked. It runs on Windows with Python 3 and speaks Ukrainian.

1. Hold BOOT on the RP2040, press RESET, copy `rp2040/RP2040_v0.4.uf2` to the disk that appears. The source is in the same folder.
2. Install the libraries: `pip install pyserial crcmod`. In `reader/lib/` run:
   ```
   git clone https://github.com/kagaimiq/jl-uboot-tool dump/jl-uboot-tool
   ```
   Revision used: `adb3f18889e88ac512ce0a3c4d8cc3d3cb30696a`.
3. Start `reader/READ_ATORCH.bat` and follow the window: supply off, press the white button, switch the supply on within 30 seconds.
4. The backup is saved in `reader/proshyvka/`. Keep it: it is the only way back to your factory firmware.

## Writing: source only

`writer/` is the source of the program that wrote our early test builds by wire. It does **not** run as it is: the images it needs contain factory firmware and are not published. It accepts only those images, and **v1.1.0 has never been written with it**. Use it as an example, not as a ready tool.

## Credits

- [jl-uboot-tool](https://github.com/kagaimiq/jl-uboot-tool) by kagaimiq, MIT
- [deck-macropad](https://github.com/vv7r/deck-macropad), MIT: `reader/lib/deck_tool.py` and the way of sending the key
- pyserial (BSD), crcmod (MIT), Raspberry Pi Pico SDK (BSD)
