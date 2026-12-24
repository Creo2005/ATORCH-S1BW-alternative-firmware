Third-party code, both MIT:

- `jltech/`, `scsiio/`: from [jl-uboot-tool](https://github.com/kagaimiq/jl-uboot-tool), revision `adb3f18889e88ac512ce0a3c4d8cc3d3cb30696a`.
  Changed: `crc.py` uses the standard library, `win32port.py` keeps the SCSI status and the transferred length for `chip.py`.
- The order of the work with the chip follows [deck-macropad](https://github.com/vv7r/deck-macropad).
