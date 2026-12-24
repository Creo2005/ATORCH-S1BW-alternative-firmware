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

The button is between GP4 and GND. The V pin of the USB Type-C board stays open.

Wiring on a 10×24 perfboard. Solder by the right picture, check by the left one.

| Top view | Solder side |
|---|---|
| ![Top view](hardware/wiring_top_en.png) | ![Solder side](hardware/wiring_bottom_en.png) |

## Parts

RP2040 Pro Micro, USB Type-C board with D+/D−, isolated 5 V supply (HLK-PM01), two 100 Ω resistors, a button, a switched extension lead for the supply.

## Flashing the processor

`flasher/` is a Windows program with a guided window. It makes a backup, writes the firmware and can restore the backup.

> [!NOTE]
> Tested on a simulated chip only: writing, restoring, a lost link at several points, wrong files. **Not yet tried on real hardware.** The way of connecting and reading is the same as in the older reading program, which was used on the real device.

**Prepare once**

1. Hold BOOT on the RP2040 board, press RESET, copy `rp2040/RP2040_v0.4.uf2` to the disk that appears. The source is in the same folder.
2. Install [Python 3](https://www.python.org) and tick "Add python.exe to PATH".
3. Connect the programmer to the unplugged ATORCH, both USB cables to the PC, and the supply to a switched extension lead that is **off**.

**Flash**

1. Start `flasher/START.bat`. The first time it installs `pyserial` and downloads the USB loader for this chip (`bd19loader.bin`) from jl-uboot-tool.
2. Press **1. BACKUP** and do what the window says. What you have to touch is yellow:

| Press the white button | Switch the extension lead on | Wait |
|---|---|---|
| ![Press the button](flasher/doc/button.png) | ![Lead on](flasher/doc/lead.png) | ![Writing](flasher/doc/writing.png) |

3. Copy the file from `flasher/backups/` to a safe place. It is the only way back to your factory firmware. It holds data of your device, do not give it to others.
4. Switch the lead off. Press **2. WRITE FIRMWARE** and choose the `_ota.bin` file from Releases. The steps with the button and the lead are the same.
5. Do not switch the lead off until **DONE!** appears.

If the chip does not answer, the program tries again and alternates two ways: with the cable in the USB Type-C board, and with the cable plugged in only when it asks.

If the link is lost while writing, the firmware in the chip is incomplete. The factory loader is not touched, so start the same operation again.

**What it checks:** the chip key and flash type; two equal reads; that the firmware in the chip is V220 or this project; that a restored backup is from the same device. Only the program area is written, every block is read back, and the whole chip is read again at the end. Settings are not touched.

Test without hardware: `python flasher/test_chip.py firmware_ota.bin your_backup.bin`.

## The older reading program

`reader/` only reads the chip, its write and erase commands are blocked. Its interface is Ukrainian. It was used on the real device on 15 December 2026: two full reads of 1024 KB were equal. It needs `pip install pyserial crcmod` and, in `reader/lib/`, `git clone https://github.com/kagaimiq/jl-uboot-tool dump/jl-uboot-tool` (revision `adb3f18889e88ac512ce0a3c4d8cc3d3cb30696a`). Start `reader/READ_ATORCH.bat`; the backup is saved in `reader/proshyvka/`.

## Credits

- [jl-uboot-tool](https://github.com/kagaimiq/jl-uboot-tool) by kagaimiq, MIT: `flasher/lib/`
- [deck-macropad](https://github.com/vv7r/deck-macropad), MIT: `reader/lib/deck_tool.py` and the way of sending the key
- pyserial (BSD), crcmod (MIT), Raspberry Pi Pico SDK (BSD)
