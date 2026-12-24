# ATORCH S1BW — alternative firmware

**English** | [Українська](README.uk.md)

Modified firmware for the **ATORCH S1BW** energy meter socket: new screens in Ukrainian and English, full control from an Android phone over encrypted Bluetooth, and Home Assistant through ESPHome.

| | |
|---|---|
| Board | S1-6321-942 |
| Chip | JieLi **AC6321A8** (BD19) |
| Meter | BL0942 |
| Wi-Fi module | T1-2S, runs ESPHome |
| Clock | DS1302 (optional) |
| Factory firmware it is made from | **V220** |

![Android app](doc/app.png)

![Device menu](doc/menu.png)

> [!WARNING]
> - The device is connected to **230 V**. Never connect a programmer or a PC while it is plugged into the mains.
> - Tested on **one** device. Another board, chip or factory version may not work. You do everything at your own risk.
> - Make your own backup of the chip before the first flashing. Never write a full image from somebody else's device.

## What it does

- New screens and menu, Ukrainian and English.
- Protection by voltage, current and power; timers, cycle, smart power off; single, tiered and day/night tariffs.
- Bluetooth: one paired phone, added with a code from the screen. The exchange is encrypted, other phones get nothing. Details: [PROTOCOL.md](doc/PROTOCOL.md) (Ukrainian).
- Android app (Android 8 or newer): readings, all settings, automation, recording to a file for Excel.
- Home Assistant: readings, settings, recording and a chart, firmware update over Wi-Fi.

## Download

The ready firmware for updating over Wi-Fi (`_ota.bin`) and the Android app (`.apk`) are in [Releases](https://github.com/Creo2005/ATORCH-S1BW-alternative-firmware/releases), with checksums. The `_ota.bin` file contains factory code that belongs to the manufacturer.

## What is in the repository

| Folder | Contents |
|---|---|
| `firmware/` | source of the changes and the build script |
| `android/` | source of the Android app |
| `esphome/` | components and configuration for the T1-2S module |
| `home-assistant/` | integration and dashboard cards |
| [`programmer/`](programmer/README.md) | USB programmer: schematic, photos, RP2040 firmware, reading program |
| `doc/` | Bluetooth protocol, pictures |

Chip backups, the untouched factory firmware, the JieLi compiler and the app signing key are **not** here.

## Building the firmware

The firmware is a set of changes on top of the factory V220 firmware, so you need a backup of your own chip (1 MB). It is made with the [programmer](programmer/README.md).

1. Put the backup in `firmware/private/zavodska_v220.bin`. The script checks its SHA-256 and stops if it differs. The whole 1 MB is compared, so a backup of another device may be refused even with V220; the program itself is checked separately in `image.py`.
2. Put the JieLi Linux toolchain in `firmware/private/tc/<any name>/q32s`.
3. Run `python3 -B image.py` in `firmware/` (Linux or WSL).

The result is `out/atorch_s1bw_v1.1.0_ota.bin`.

## Updating over Wi-Fi

This works on a device that already runs this firmware and an ESPHome module.

1. ESPHome: copy `esphome/my_components`, use `atorch-example.yaml` as a base and include `atorch-ha-entities_ota1.yaml`. Keep Wi-Fi and API passwords and `atorch_ha` (IPv4 address of Home Assistant) in your `secrets.yaml`.
2. Home Assistant: copy `home-assistant/custom_components/atorch_s1bw` to `custom_components`, add `configuration_fragment.yaml` to `configuration.yaml`, put `atorch-plot.js` in `www/atorch/` and add it as a dashboard resource (JavaScript module).
3. Add the cards `type: custom:atorch-plot` and `type: custom:atorch-firmware`.
4. Choose the `_ota.bin` file from [Releases](https://github.com/Creo2005/ATORCH-S1BW-alternative-firmware/releases) in the firmware card. On the device: relay OFF, mode Controlled, countdown 0. Then **Allow update** and **Update firmware**.

## First flashing and going back

- On the author's device the first write was done by wire, with early test builds. There is no ready wired writer for v1.1.0, see [programmer](programmer/README.md).
- Going from the factory V220 straight to this firmware over Wi-Fi worked only in an emulator (with v1.0.0). It has not been tried on hardware.
- Returning from v1.1.0 to the factory firmware has not been tried either. Keep the backup of your chip.

## Known issues

- The temperature is shown in millivolts: the conversion to °C for this chip is unknown.
- An update may stop on a weak connection. Turn the device off for 10 seconds and try again.

## Building the app

`android/build.sh`, without the Android SDK; what it needs is written in its first line. You need your own signing key in `android/tools/`.

## License

The author's own code in this repository is under the [GNU GPL v3](LICENSE) or, at your option, any later version. Copyright (C) 2026 Creo2005.

- Additional permission under section 7 of the GPL v3: you may combine this code with the factory firmware of the ATORCH S1BW and the JieLi libraries inside it, and share the result; the source of those parts does not have to be provided under the GPL. This gives no rights to the factory firmware itself, which belongs to its manufacturer.
- Third-party parts keep their own licenses: `programmer/reader/lib/deck_tool.py` is MIT, the Exo 2 font is under the SIL Open Font License.

## Credits

- Font: Exo 2, [SIL Open Font License](firmware/src/OFL-Exo2.txt)
- Programmer: [jl-uboot-tool](https://github.com/kagaimiq/jl-uboot-tool) and [deck-macropad](https://github.com/vv7r/deck-macropad), MIT
- [ESPHome](https://esphome.io) and [Home Assistant](https://www.home-assistant.io)

This is an unofficial project, not connected with ATORCH or JieLi. The factory firmware belongs to its manufacturer.
