# Flashing the T1-2S Wi-Fi module

[Back to the main page](../README.md) | [Українська](README.uk.md)

The T1-2S (chip BK7238) is replaced with ESPHome once by wire. Later ESPHome updates go over Wi-Fi.

> [!WARNING]
> - The device must be unplugged from **230 V** the whole time. Never connect a USB-UART adapter to a device that is in the socket.
> - The module works with **3.3 V only**. 5 V destroys it.

> [!NOTE]
> The author's module was flashed this way: unsoldered from the board, through a USB-TTL adapter, with the connections from [atorch-s1bwp-esphome](https://github.com/1RandomDev/atorch-s1bwp-esphome) by 1RandomDev. The commands below are from [ltchiptool](https://docs.libretiny.eu/docs/flashing/tools/ltchiptool/) 4.15, pin names from the [Tuya datasheet](https://developer.tuya.com/en/docs/iot/T1-2S-module-datasheet?id=Kcl2d5xjy1rly).

## What you need

- USB-UART (USB-TTL) adapter with 3.3 V logic, such as CP2102, CH340 or FT232
- stable 3.3 V supply, 500 mA or more: the module takes up to 380 mA, which many adapters cannot give
- soldering iron, thin wires
- PC with Python 3 and [ESPHome](https://esphome.io)

## 1. Take the module off the board

The module talks to the processor over the same RX1 and TX1 pins that are used for flashing. While it is on the board, the processor disturbs the flashing, so unsolder the module.

| The module (T1-2S-NL) | Where it stands on the board, RX1 and TX1 |
|---|---|
| ![T1-2S-NL module](t1-2s-module.jpg) | ![RX1 and TX1 on the board](board-top-pins.jpg) |

Photos: [1RandomDev/atorch-s1bwp-esphome](https://github.com/1RandomDev/atorch-s1bwp-esphome), GPL-3.0. They show the S1BWP, which has the same board S1-6321-942.

## 2. Connect

![Wiring](flash_t1-2s.svg)

| T1-2S | Connect to |
|---|---|
| 3V3 | +3.3 V of the supply |
| GND | GND of the supply **and** GND of the adapter |
| RX1 (P10) | TX of the adapter |
| TX1 (P11) | RX of the adapter |
| CEN | a wire that you can touch to GND for a moment |

## 3. Build ESPHome

1. Copy `my_components`, `atorch-example.yaml` and `atorch-ha-entities_ota1.yaml` to your ESPHome folder.
2. Add to `secrets.yaml`: `wifi_ssid`, `wifi_password`, `api_key`, `ota_password`, `atorch_ha` (IPv4 address of Home Assistant).
3. Build it and download the file in the **UF2** format.

## 4. Save the factory firmware of the module

```
pip install ltchiptool
ltchiptool flash read bk7238 t1-2s_factory.bin
```

As soon as the program waits for the chip, touch CEN to GND for a moment, or switch the 3.3 V off and on. Keep the file. It can contain your Wi-Fi password, do not publish it.

## 5. Write ESPHome

```
ltchiptool flash write firmware.uf2
```

Restart the module with CEN again when the program waits for the chip. With several serial ports add `-d COM5` with your port number. `ltchiptool gui` opens a window for the same steps (install it with `pip install ltchiptool[gui]`).

## 6. Check and solder back

1. Switch the supply off and on. The module has to join your Wi-Fi and appear in ESPHome.
2. Remove the wires and solder the module back to the board.
3. Close the case. Only then plug the device into the socket.

If reading stops with errors, use a lower speed: add `-b 57600`.

If the chip does not answer: swap RX and TX, check the common GND and the 3.3 V while the module starts, touch CEN again right after starting the command.

## Credits

`atorch-ha-entities_ota1.yaml` is based on [atorch-s1bwp-esphome](https://github.com/1RandomDev/atorch-s1bwp-esphome) by 1RandomDev, GPL-3.0, changed in 2026 for this firmware. The connections and photos on this page are from there too.
