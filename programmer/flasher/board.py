"""Link to the RP2040 that sends the USB key, and the search for the chip in Windows."""
import pathlib
import subprocess
import sys
import time

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent / "lib"))
import serial
from serial.tools import list_ports

VIDS = {0x2E8A, 0x1B4F}                      # Raspberry Pi, SparkFun board profile
HIDE = getattr(subprocess, "CREATE_NO_WINDOW", 0)


class Many(Exception):
    """More than one chip in the loader mode."""


def ps(cmd):
    try:
        return subprocess.run(["powershell", "-NoProfile", "-Command", cmd], capture_output=True, text=True,
                              errors="replace", creationflags=HIDE, timeout=20).stdout.strip()
    except subprocess.TimeoutExpired:
        return ""


def find():
    """Path of the chip as a disk of Windows, or None."""
    d = ps("$w=@(Get-PnpDevice -PresentOnly -Class WPD -ErrorAction SilentlyContinue | Where-Object { $_.InstanceId -match 'VEN_BD19&PROD_UBOOT1\\.00' });"
           "$p=@(Get-CimInstance Win32_DiskDrive | Where-Object { $_.Model -match '^BD19 +UBOOT1\\.00' });"
           "if ($w.Count -gt 1 -or $p.Count -gt 1) { 'MANY' } elseif ($w.Count -eq 1 -and $w[0].FriendlyName -match '^([A-Z]):') { '\\\\.\\' + $Matches[1] + ':' } elseif ($p.Count -eq 1) { $p[0].DeviceID }")
    if d == "MANY":
        raise Many()
    return d or None


def usb_state():
    return ps("(Get-PnpDevice -PresentOnly -ErrorAction SilentlyContinue | Where-Object { $_.InstanceId -match 'VID_4C4A|VID_0000' } | ForEach-Object { $_.InstanceId + ' [' + $_.Status + ']' }) -join '; '")


def open_chip(path):
    from scsiio import SCSIDev
    return SCSIDev(path)


class Board:
    """Survives RESET: the port disappears and returns."""

    def __init__(self):
        self.s, self.buf, self.problem = None, b"", ""

    def connect(self):
        p = [x for x in list_ports.comports() if x.vid in VIDS]
        if not p:
            self.problem = "none"
            return False
        try:
            self.s = serial.Serial(p[0].device, 115200, timeout=0.1, write_timeout=1)
        except (serial.SerialException, OSError):
            self.problem = "busy " + p[0].device
            return False
        self.buf, self.problem = b"", ""
        return True

    def drop(self):
        try:
            self.s.close()
        except Exception:
            pass
        self.s = None

    def lines(self):
        """Complete lines received; None while there is no link."""
        if not self.s and not self.connect():
            time.sleep(0.3)
            return None
        try:
            self.buf += self.s.read(self.s.in_waiting or 1)
        except (serial.SerialException, OSError):
            self.drop()
            return None
        *full, self.buf = self.buf.split(b"\n")
        return [x.decode("utf-8", "replace").strip() for x in full if x.strip()]

    def ask(self):
        try:
            if self.s:
                self.s.write(b"?\n")
        except (serial.SerialException, OSError):
            self.drop()
