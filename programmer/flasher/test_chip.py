"""Test of chip.py on a simulated chip, no hardware needed.
python test_chip.py firmware_ota.bin factory_backup.bin"""
import pathlib
import sys
import tempfile

import chip
from jltech.cipher import cipher_bytes, jl_crc_cipher
from jltech.crc import jl_crc16


class FakeChip:
    """Flash behind the same commands: erasing gives FF, writing can only clear bits. After `die` changes of the flash the link is lost."""

    def __init__(self, flash, die=None, key=chip.KEY, flip=False):
        self.f, self.die, self.key, self.flip, self.changes, self.reads, self.last, self.touched = bytearray(flash), die, key, flip, 0, 0, None, set()

    def change(self, at):
        if self.die is not None and self.changes >= self.die:
            raise OSError("cable pulled out")
        self.changes += 1
        self.touched.add(at)

    def execute(self, cdb, out, inp):
        op, at, n = int.from_bytes(cdb[:2], "big"), int.from_bytes(cdb[2:6], "big"), int.from_bytes(cdb[6:8], "big")
        size = len(out if out is not None else inp)
        self.last = (0, size, size)
        if cdb[0] == 0x12:
            inp[8:16], inp[16:32], inp[32:36] = b"BD19    ", b"UBOOT1.00       ", b"1.00"
            return
        if self.die is not None and self.changes >= self.die:
            raise OSError("cable pulled out")
        if op == 0xFB04:
            assert int.from_bytes(cdb[9:11], "little") == jl_crc16(out)
            self.change(at)
            self.f[at:at + n] = bytes(a & b for a, b in zip(self.f[at:at + n], out))
        elif op == 0xFD05:
            self.reads += 1
            inp[:] = self.f[at:at + n]
            if self.flip and self.reads == 40:
                inp[5] ^= 1
        elif op != 0xFB06:
            inp[:2] = cdb[:2]
            if op == 0xFB01:
                self.change(at)
                self.f[at:at + 4096] = b"\xff" * 4096
            elif op == 0xFC14:
                inp[2:6] = chip.BUF.to_bytes(4, "big")
            elif op == 0xFC0A:
                inp[2:8] = b"\x03\0" + chip.FLASH_ID.to_bytes(4, "little")
            elif op == 0xFC09:
                inp[6:8] = cipher_bytes(jl_crc_cipher, self.key.to_bytes(2, "little"))[::-1]


def main():
    fw, fw_name = chip.load_firmware(sys.argv[1])
    old, old_name = chip.load_backup(sys.argv[2])
    want = old[:chip.LO] + fw[chip.LO:] + old[chip.OTA_SIZE:]
    tmp = pathlib.Path(tempfile.mkdtemp())
    count = 0

    def run(dev, op, image, folder):
        return chip.work(dev, op, image, chip.Backups(tmp / folder), lambda t: None, lambda *a: None, lambda v: None)[0]

    def refused(kind, *a):
        try:
            run(*a)
        except kind as e:
            return str(e)
        raise AssertionError("not refused")

    def ok(name, cond):
        nonlocal count
        assert cond, name
        count += 1
        print("OK  ", name)

    print("firmware:", fw_name, "  backup:", old_name)
    d = FakeChip(old)
    ok("backup changes nothing and is exact", run(d, "backup", None, "a") == "done" and d.changes == 0 and next((tmp / "a").glob("*.bin")).read_bytes() == old)
    d = FakeChip(old)
    ok("write gives the exact image", run(d, "write", fw, "b") == "done" and d.f == want)
    ok("only the program area is touched", min(d.touched) >= chip.LO and max(d.touched) < chip.OTA_SIZE)
    total = d.changes
    n = d.changes
    ok("a second write changes nothing", run(d, "write", fw, "b") == "already" and d.changes == n)
    ok("restore gives the backup back", run(d, "restore", old, "b") == "done" and d.f == old)
    for die in (1, 2, 3, 40, total // 2, total - 2, total - 1):
        d = FakeChip(old, die)
        refused(chip.Link, d, "write", fw, "c%d" % die)
        d.die = None
        assert run(d, "write", fw, "c%d" % die) == "done" and d.f == want, die
        d = FakeChip(old, die)
        refused(chip.Link, d, "write", fw, "d%d" % die)
        d.die = None
        assert run(d, "restore", old, "d%d" % die) in ("done", "already") and d.f == old, die
    ok("break at 7 places: write again and restore both work", True)
    d = FakeChip(old, key=0x1234)
    ok("another chip key is refused", "key" in refused(chip.Stop, d, "write", fw, "e") and d.changes == 0)
    d = FakeChip(old, flip=True)
    ok("two different reads are refused", "differ" in refused(chip.Stop, d, "write", fw, "e") and d.changes == 0)
    strange = bytearray(old)
    strange[0x20000] ^= 1
    d = FakeChip(strange)
    ok("unknown firmware without a good backup is refused", "not known" in refused(chip.Stop, d, "write", fw, "f") and d.changes == 0)
    strange = bytearray(old)
    strange[0x100] ^= 1
    d = FakeChip(strange)
    ok("another factory loader is refused", "loader" in refused(chip.Stop, d, "write", fw, "g") and d.changes == 0)
    other = bytearray(old)
    other[0xFF000] ^= 1
    d = FakeChip(other)
    ok("a backup of another device is refused", "another device" in refused(chip.Stop, d, "restore", old, "h") and d.changes == 0)
    g = chip.Guard(FakeChip(old), chip.blob())
    g.phase = "loader"
    for at in (0, 0x3000, chip.HI, chip.VM_START):
        try:
            g.permit({at: bytes(4096)})
            raise AssertionError("not refused")
        except chip.Stop:
            pass
    ok("sectors outside the program are forbidden", True)
    print("all", count, "checks passed")


if __name__ == "__main__":
    main()
