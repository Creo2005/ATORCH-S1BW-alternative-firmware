"""Backup, writing and restoring of the ATORCH S1BW (JieLi BD19) over USB. No window here, see flasher.py.
Uses jl-uboot-tool (kagaimiq, MIT); the order of the work follows deck-macropad (vv7r, MIT).

What protects the chip:
- it is read twice and a backup is saved and read back before anything is erased;
- only the program area is ever erased or written, every command passes through Guard;
- the factory loader (0x0000-0x3FFF) is never written and has to be the same as in the firmware file;
- a chip with a program that is not known is refused, unless a good backup of the same chip is there (repair after a break);
- every sector is read back, and the whole chip once more at the end.
"""
import hashlib
import os
import pathlib
import re
import struct
import sys
import time
import urllib.request
from binascii import crc_hqx

ROOT = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(ROOT / "lib"))
from jltech.crc import jl_crc16
from jltech.uboot import JL_UBOOT, JL_LoaderV2

SECTOR, SIZE = 0x1000, 0x100000
LO, OTA_SIZE, HI = 0x4000, 0x81000, 0x85000      # start of the program; end of the firmware file; end of what an update over Wi-Fi erases
CODE_END = 0x80812                               # the program is scrambled up to here
APP, APP_END = 0x4120, 0x7F524
VM_START, VM_END = 0xD7000, 0xEC000              # settings kept by the device itself, they change all the time
TRIAL = 0x4D000                                  # only pictures here: no headers, no code
KEY, FLASH_ID, BUF, LOADER_AT = 0x8D07, 0xEB6014, 0x8000, 0x2000
FACTORY_APP = "7172be5b2fbb23d77d56891b94d2727599d2b3bfcd85633e59a43c3f1f8153d5"        # V220
LOADER_SHA = "3d00dab844bb40424d0d6b762a9f332d69d158719589214b9e0cb870a913aed7"         # 0x0000-0x3FFF of the chip
BLOB_SHA = "faa1b519a3ff1b082f11ccafac8c73d31150161ac972ef9f1934002bcbb8df4f"
BLOB_URL = "https://raw.githubusercontent.com/kagaimiq/jl-uboot-tool/adb3f18889e88ac512ce0a3c4d8cc3d3cb30696a/data/loaderblobs/usb/bd19loader.bin"
VERSION = re.compile(rb"S1BW (v\d{1,4}\.\d{1,4}\.\d{1,4})\0")
OPS = {"backup": "BACKUP", "write": "WRITE FIRMWARE", "restore": "RESTORE BACKUP"}


class Stop(Exception):
    """Must not go on by itself; the text is for the user."""


class Link(Exception):
    """The link failed or gave a doubtful answer: connect again and look at the chip anew."""


def sha(b):
    return hashlib.sha256(b).hexdigest()


def part(b, a):
    return b[a:a + SECTOR]


def blob():
    """The USB loader for BD19. It belongs to JieLi, so it is downloaded and not kept in the repository."""
    p = ROOT / "data" / "bd19loader.bin"
    if not p.exists():
        try:
            data = urllib.request.urlopen(BLOB_URL, timeout=30).read()
        except OSError as e:
            raise Stop(f"Could not download bd19loader.bin ({e}). Check the internet, or put the file in the data folder by hand.")
        if sha(data) != BLOB_SHA:
            raise Stop("The downloaded bd19loader.bin is not the expected file.")
        p.parent.mkdir(exist_ok=True)
        p.write_bytes(data)
    data = p.read_bytes()
    if sha(data) != BLOB_SHA:
        raise Stop("data/bd19loader.bin is damaged. Delete it and start again.")
    return data


# ---- what is in an image

def plain(image):
    """The program area without the scrambling."""
    y = bytearray(image[:OTA_SIZE])
    for i in range(LO, CODE_END, 32):
        k = KEY ^ ((i - LO) // 4)
        for j in range(i, min(i + 32, CODE_END)):
            y[j] ^= k & 255
            k = ((k << 1) ^ (0x1021 if k & 0x8000 else 0)) & 0xFFFF
    return bytes(y)


def identify(image):
    """'V220', 'S1BW v1.1.0', or None: not known, incomplete or damaged."""
    y = plain(image)
    for i in (0x4000, 0x4020):
        head, body, at, n = struct.unpack_from("<HHII", y, i)
        a, b = (i + 32, i + n) if i == 0x4000 else (LO + at, LO + at + n)
        if not a <= b <= OTA_SIZE or crc_hqx(y[i + 2:i + 32], 0) != head or crc_hqx(y[a:b], 0) != body:
            return None
    app = y[APP:APP_END]
    if sha(app) == FACTORY_APP:
        return "V220"
    v = set(VERSION.findall(app))
    return "S1BW " + v.pop().decode() if len(v) == 1 else None


def load_firmware(path):
    b = pathlib.Path(path).read_bytes()
    if len(b) == SIZE:
        raise Stop("This is a full image of a chip. Choose the file that ends with _ota.bin.")
    if len(b) != OTA_SIZE or sha(b[:LO]) != LOADER_SHA:
        raise Stop("This is not a firmware file for the ATORCH S1BW.")
    kind = identify(b)
    if not kind or kind == "V220":
        raise Stop("The firmware file is damaged.")
    return b, kind


def load_backup(path):
    b = pathlib.Path(path).read_bytes()
    if len(b) != SIZE:
        raise Stop("A backup has to be exactly 1048576 bytes.")
    kind = identify(b)
    if not kind:
        raise Stop("There is no complete known firmware in this backup.")
    return b, kind


def same_chip(a, b):
    """Everything outside the program is equal; the settings may differ."""
    return all(a[x:y] == b[x:y] for x, y in ((0, LO), (HI, VM_START), (VM_END, SIZE)))


class Backups:
    def __init__(self, folder):
        self.dir = pathlib.Path(folder)

    def save(self, data, kind):
        """Written, pushed out to the disk and read back."""
        name = time.strftime("backup_%Y%m%d-%H%M%S_") + (kind or "incomplete").replace(" ", "-")
        try:
            self.dir.mkdir(parents=True, exist_ok=True)
            p, i = self.dir / (name + ".bin"), 1
            while p.exists():
                i += 1
                p = self.dir / f"{name}_{i}.bin"
            with open(p, "xb") as f:
                f.write(data)
                f.flush()
                os.fsync(f.fileno())
            if p.read_bytes() != data:
                raise Stop(f"{p.name} was not written to the disk correctly.")
        except OSError as e:
            raise Stop(f"The backup could not be saved: {e}")
        return p

    def good(self, now):
        """A saved complete backup of this very chip, or None."""
        for p in sorted(self.dir.glob("*.bin")) if self.dir.is_dir() else ():
            try:
                b = p.read_bytes()
            except OSError:
                continue
            if len(b) == SIZE and same_chip(b, now) and identify(b):
                return p
        return None


# ---- the chip

class Guard:
    """Every command passes here. Erasing and writing: only the one sector that is open now, only from the plan, only with the planned data.
    Every answer is checked: status, length, and that it is the answer to this command."""
    READ = {0xFC14, 0xFC09, 0xFC0A}

    def __init__(self, dev, code):
        self.dev, self.blob, self.phase, self.sector, self.plan = dev, code, "rom", None, {}

    def permit(self, plan):
        for a, data in plan.items():
            if not LO <= a < HI or a % SECTOR or len(data) != SECTOR:
                raise Stop("Internal protection: a sector outside the program area.")
        self.plan = dict(plan)

    def execute(self, cdb, out, inp, *a, **k):
        op, at, n = int.from_bytes(cdb[:2], "big"), int.from_bytes(cdb[2:6], "big"), int.from_bytes(cdb[6:8], "big")
        s = self.sector
        opened = s is not None and s in self.plan and at == s

        def crc():
            return cdb[8] == 0 and int.from_bytes(cdb[9:11], "little") == jl_crc16(out)
        if cdb[0] == 0x12:
            ok = out is None and len(inp) == 36
        elif self.phase == "rom":
            ok = (op == 0xFB06 and out is not None and n == len(out) > 0 and at >= LOADER_AT and out == self.blob[at - LOADER_AT:][:n] and crc()
                  or op == 0xFB08 and at == LOADER_AT and out is None)
        elif op == 0xFB01:
            ok = opened and out is None
        elif op == 0xFB04:
            ok = opened and out is not None and n == len(out) == SECTOR and out == self.plan[s] and crc()
        elif op == 0xFD05:
            ok = out is None and n == len(inp) and at + n <= SIZE
        else:
            ok = op in self.READ and out is None
        if not ok:
            raise Stop(f"Internal protection: forbidden command {bytes(cdb[:8]).hex()}.")
        self.dev.last = None
        try:
            r = self.dev.execute(cdb, out, inp, *a, **k)
        except Exception as e:
            raise Link(f"{type(e).__name__}: {e}") from e
        if self.dev.last is None:
            raise Link("no result of the exchange")
        status, want, got = self.dev.last
        name = bytes(cdb[:2]).hex()
        if status != 0:
            raise Link(f"command {name}: the chip answered with error {status}")
        if want != len(out if out is not None else inp) or got > want:
            raise Link(f"command {name}: wrong length")
        if out is not None or op == 0xFD05:
            if got != want:
                raise Link(f"command {name}: {got} of {want} bytes")
        elif got < (36 if cdb[0] == 0x12 else 8):
            raise Link(f"command {name}: short answer, {got} bytes")
        if out is None and op != 0xFD05 and cdb[0] != 0x12 and bytes(inp[:2]) != bytes(cdb[:2]):
            raise Link(f"command {name}: answer to another command")
        return r


class Chip:
    def __init__(self, dev, log):
        self.log = log
        code = blob()
        self.g = g = Guard(dev, code)
        d = bytearray(36)
        g.execute(b"\x12\x00\x00\x00\x24\x00", None, d)
        if (bytes(d[8:16]).strip(), bytes(d[16:32]).strip()) != (b"BD19", b"UBOOT1.00"):
            raise Stop("This is not the chip of the ATORCH.")
        rom = JL_UBOOT(g)
        for o in range(0, len(code), 512):
            rom.mem_write(LOADER_AT + o, code[o:o + 512])
        rom.mem_jump(LOADER_AT, 1)
        g.phase = "loader"
        time.sleep(0.3)
        self.l = JL_LoaderV2(g)
        buf, key, on = self.l.usb_buffer_size(), self.l.chip_key(), self.l.online_device()
        log(f"Chip key 0x{key:04X}, flash 0x{on['id']:06X}, buffer 0x{buf:X}")
        if key != KEY or on["id"] != FLASH_ID or on["type"] != 3:
            raise Stop("The chip key or the flash is different from the tested device. This program does not write to it.")
        if buf != BUF:
            raise Stop("The loader answered in an unexpected way (buffer size).")

    def read(self, at, n, tick=None):
        o = bytearray()
        while len(o) < n:
            k = min(BUF, n - len(o))
            for i in range(3):
                try:
                    b = self.l.flash_read(at + len(o), k)
                    break
                except Link:
                    if i == 2:
                        raise
                    time.sleep(0.3)
            o += b
            if tick:
                tick(len(o) / n)
        return bytes(o)

    def put(self, at, data):
        """One sector: erase, look that it is empty, write, read back. What counts is what the flash holds, not the answers."""
        empty = b"\xff" * SECTOR
        for t in range(3):
            now = self.read(at, SECTOR)
            if now == data and t:
                return
            self.g.sector = at
            try:
                if now != empty:
                    try:
                        self.l.flash_erase_sector(at)
                    except Link as e:
                        self.log(f"Erasing 0x{at:05X}: {e}. Looking at the sector")
                    if self.read(at, SECTOR) != empty:
                        self.log(f"Sector 0x{at:05X} is not empty after erasing, try {t + 1}")
                        continue
                try:
                    self.l.flash_write(at, data)
                except Link as e:
                    self.log(f"Writing 0x{at:05X}: {e}. Looking at the sector")
            finally:
                self.g.sector = None
            if self.read(at, SECTOR) == data:
                return
            self.log(f"Sector 0x{at:05X}: try {t + 1} failed")
        raise Link(f"sector 0x{at:05X} was not written after three tries")


def work(dev, op, image, backups, log, show, busy):
    """One operation with a chip that has answered. image: bytes of the firmware or of the backup, checked by load_*.
    busy(True) before the first change of the chip, busy(False) after the last check.
    Returns "done" or "already", and the path of the backup made now."""
    if op not in OPS:
        raise Stop("Unknown operation.")
    show("Identifying the chip", 0, False)
    c = Chip(dev, log)
    now = c.read(0, SIZE, lambda p: show("Reading the chip, 1 of 2", p * .5, False))
    if c.read(0, SIZE, lambda p: show("Reading the chip, 2 of 2", .5 + p * .5, False)) != now:
        raise Stop("The two reads differ. Put the cable of the Type-C board in another USB port of the computer.")
    kind = identify(now)
    log("In the chip: " + (kind or "unknown or incomplete firmware"))
    saved = backups.save(now, kind)
    log("Backup saved: " + saved.name)
    if op == "backup":
        return "done", saved
    end = OTA_SIZE if op == "write" else HI
    if sha(now[:LO]) != LOADER_SHA or now[:LO] != image[:LO]:
        raise Stop("The factory loader in this chip is different from the tested device. Nothing was written.")
    if op == "restore" and not same_chip(image, now):
        raise Stop("This backup was made from another device. Nothing was written.")
    if not kind:
        old = backups.good(now)
        if not old:
            raise Stop("The firmware in this chip is not known, and there is no good backup of this chip in the backups folder. Nothing was written.")
        log("Incomplete firmware, but there is a good backup of this chip: " + old.name)
    todo = sorted((a for a in range(LO, end, SECTOR) if part(now, a) != part(image, a)), key=lambda a: (a == LO, a))    # the head with the checksums last
    if not todo:
        return "already", saved
    plan = {a: part(image, a) for a in todo}
    if kind:                                      # the first erase is tried on a sector with pictures, which gets the same data back
        c.g.permit({TRIAL: part(now, TRIAL)})
        show("TEST: erasing one block and writing the same data back", 0, True)
        busy(True)
        c.put(TRIAL, part(now, TRIAL))
        log("Test block: erased, written back and checked")
    c.g.permit(plan)
    busy(True)
    log(f"{OPS[op]}: {len(todo)} blocks of 4 KB")
    for i, a in enumerate(todo):
        show(f"WRITING: block {i + 1} of {len(todo)}", i / len(todo), True)
        c.put(a, plan[a])
    last = c.read(0, SIZE, lambda p: show("Checking the whole chip", p, True))
    if last != now[:LO] + image[LO:end] + now[end:]:
        raise Link("the final check of the whole chip failed")
    log("The whole chip was read again: the program is exact, the rest has not changed.")
    busy(False)
    show("Done", 1, False)
    return "done", saved
