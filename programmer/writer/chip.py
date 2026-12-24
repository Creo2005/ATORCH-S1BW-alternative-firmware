"""Writing the firmware of the ATORCH S1BW (JieLi BD19) over USB. Uses jl-uboot-tool (kagaimiq, MIT); the order of the work follows deck-macropad (vv7r, MIT).
v9: normal operations use 43 differing blocks. A separately validated OTA recovery may use [0x4000,0x85000).
Never write outside that interval. Safety checks do not depend on assert."""
import hashlib, json, os, pathlib, sys, time
ROOT = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(ROOT / "lib"))
from jltech.crc import jl_crc16
from jltech.uboot import JL_UBOOT, JL_LoaderV2

SECTOR, SIZE, LO, HI = 0x1000, 0x100000, 0x4000, 0x80000
TRIAL = 0x4D000                           # only pictures of the old pages: no headers, no code (0x1E49000..0x1E49FFF of the program)
KEY, FLASH_ID, BUF, LOADER_AT = 0x8D07, 0xEB6014, 0x8000, 0x2000
FACTORY, NEW, PREV, V26, V27, V28, V29, V30, V31, V32 = "zavodska_v220.bin", "test33.bin", "test25.bin", "test26.bin", "test27.bin", "test28.bin", "test29.bin", "test30.bin", "test31.bin", "test32.bin"
SHA = {"bd19loader.bin": "faa1b519a3ff1b082f11ccafac8c73d31150161ac972ef9f1934002bcbb8df4f",
       FACTORY: "882cb81c603da20a1a28101e3c7f7aa412c3258afe8b6cabff0e3710c1df6d64",
       V26: "58d4e2f09c84df28f320ca1984114a9f2cb58094db4fca0cfac2134698e5205d",
       NEW: "3c0a29940c8c4840f7e32239005d41bbf3aeb6894bd6425d032c6d1bb19ef0df",
       V32: "0677a71d1373140824a7d29027f5f1014d9c92bf0c162e40d1571f101ea77c3a",
       V31: "44eec39f7122d5c22ffc78c549a7bc96e6c6f0209248a444161474a482ea975d",
       V30: "dda022d7e75601b27a6c4df15963db8e70e2cbfdc7218db1838c0448dc271193",
       V29: "35bc194c4c0791740b35d3077bd329f5c5e9238005dec239ebbdcb0ae2b7da96",
       V28: "aa9818e3692bd93d0a76618ea46a3ba60a25bb33c23d015928634c3cb1cbc64e",
       V27: "101aafc6aa0f419df029d1228c665d5bc968c4b2841c16cc4e85194c31db7dbc",
       PREV: "e7aa2f3041d2bd561b8791ff949e63bfcaad23fe79858b08bf4be5abac01a00b"}
TEST22 = "481ba9c0d799ef4b6bd3765881af9c04671f34e7964da5a8cfe6de13b3c27b29"
OPS = {"proba": "ПРОБА", "test33": "ЗАПИС test33", "zavodska": "ПОВЕРНЕННЯ ЗАВОДСЬКОЇ"}
VM_START, VM_END = 0xD7000, 0xEC000
OTA_END = 0x85000
OTA = tuple(range(LO, OTA_END, SECTOR))

class Stop(Exception): """Must not go on by itself; the text is for the user."""
class Link(Exception): """The link with the chip failed or gave a doubtful answer: connect again and look at the chip anew."""

sha = lambda b: hashlib.sha256(b).hexdigest()
def load(name):
    b = (ROOT / "data" / name).read_bytes()
    if sha(b) != SHA[name]: raise Stop(f"Файл {name} пошкоджений. Розпакуй програму ще раз.")
    return b
def images():
    f, n = load(FACTORY), load(NEW)
    allowed = tuple(a for a in range(0, SIZE, SECTOR) if f[a:a + SECTOR] != n[a:a + SECTOR])
    if not (len(f) == len(n) == SIZE and len(allowed) == 43 and allowed[0] == LO and allowed[-1] == 0x58000 and TRIAL in allowed): raise Stop("Образи не такі, як мають бути.")
    return f, n, allowed

def part(b, a): return b[a:a + SECTOR]
def differ(x, y, lo=0, hi=SIZE):
    """Address of the first difference, or None."""
    return None if x[lo:hi] == y[lo:hi] else next(i for i in range(lo, hi) if x[i] != y[i])

class State:
    """What has been begun and not finished; lives in a file, so that a restart of the program or of the computer does not forget it."""
    def __init__(self, folder):
        self.dir, self.path = folder, folder / "stan.json"
        self.d = {"open": None, "proba": None, "first": None}                  # on the disk there is also "sum", see seal()
        if not self.path.exists():
            if folder.exists() and any(folder.glob("*.bin")): raise Stop("У папці kopii є копії, а файлу stan.json немає. Нічого не роби з чипом, надішли мені цю папку.")
            return
        try:
            d = json.loads(self.path.read_text(encoding="utf-8")); mark = d.pop("sum", None)
            ok = self.right(d) and (mark == self.seal(d) if mark is not None else d["open"] is None)     # without the sum only a finished record of v3
        except OSError as e: raise Stop(f"Диск не віддає файл stan.json: {e}")
        except (ValueError, TypeError, AttributeError, KeyError): ok = False
        if not ok: raise Stop("Файл stan.json пошкоджений. Нічого не роби з чипом, надішли мені цю папку.")
        self.d = d
    @staticmethod
    def seal(d): return sha(json.dumps(d, ensure_ascii=False, sort_keys=True).encode())
    @staticmethod
    def right(d):
        """The kinds of the fields and the links between them."""
        hx = lambda v: isinstance(v, str) and len(v) == 64 and not set(v) - set("0123456789abcdef")
        o, p, f = d["open"], d["proba"], d["first"]
        fits = lambda x, **t: isinstance(x, dict) and set(x) == set(t) and all(isinstance(x[k], v) and (type(x[k]) is not bool or v is bool) for k, v in t.items())
        name = lambda v, *ends: v.endswith(ends) and v == pathlib.PurePath(v).name and "\\" not in v and ":" not in v
        return (set(d) == {"open", "proba", "first"} and (f is None or (fits(f, file=str, sha256=str) and hx(f["sha256"]) and name(f["file"], ".bin")))
            and (p is None or (f is not None and fits(p, date=str, copy=str, first=str, images=list) and hx(p["copy"]) and hx(p["first"]) and len(p["images"]) == 2))
            and (o is None or (f is not None and fits(o, op=str, base=(str, type(None)), copy=str, sha256=str, begun=str, tries=int, sector=(int, type(None)), erased=bool, ota=bool)
                 and o["op"] in OPS and hx(o["sha256"]) and o["tries"] >= 1 and name(o["copy"], *("_" + x + ".bin" for x in OPS))
                 and (o["base"] in ("zavodska", "test33") and o["sector"] == TRIAL and o["copy"].endswith("_proba.bin") and p is None and not o["ota"] if o["op"] == "proba"
                      else o["base"] is None and not o["erased"] and (o["op"] != "test33" or p is not None) and o["sector"] in (OTA if o["ota"] else images()[2])))))
    def save(self): self.store("stan.json", json.dumps(dict(self.d, sum=self.seal(self.d)), ensure_ascii=False, indent=1).encode(), True)
    def store(self, name, data, replace=False):
        """Written, pushed out to the disk and read back."""
        p, t = self.dir / name, self.dir / (name + ".tmp")
        try:
            self.dir.mkdir(parents=True, exist_ok=True)
            if p.exists() and not replace: raise Stop(f"Файл {name} вже є, не перезаписую.")
            with open(t, "wb") as f: f.write(data); f.flush(); os.fsync(f.fileno())
            for i in range(10):                                       # an antivirus may hold the file for a moment
                try: os.replace(t, p); break
                except PermissionError:
                    if i == 9: raise
                    time.sleep(0.1)
            if p.read_bytes() != data: raise Stop(f"Файл {name} не записався на диск.")
        except OSError as e: raise Stop(f"Диск не записує файл {name}: {e}")
    def copy(self, rec, key="file"):
        """A saved copy of the chip, or None if it is lost or spoiled."""
        try: b = (self.dir / rec[key]).read_bytes()
        except OSError: return None
        return b if len(b) == SIZE and sha(b) == rec["sha256"] else None
    @property
    def open(self): return self.d["open"]
    @property
    def tried(self):
        """The trial has been confirmed, for this chip and for these images."""
        p, f = self.d["proba"], self.d["first"]
        return bool(p and f and p["first"] == f["sha256"] and p["images"][0] == SHA[FACTORY] and p["images"][1] in (SHA[NEW], SHA[V32], SHA[V31], SHA[V30], SHA[V29], SHA[V28], SHA[V27], SHA[V26], TEST22))          # the trial of 17.12.2026 was made with test22 beside it

class Guard:
    """Every command passes here. Erasing and writing: only the one sector that is open now, only from the plan of this operation, only with the data
    of the known images, which are kept here. Every answer is checked: status, length, and that it is the answer to this command."""
    READ = {0xFC14, 0xFC09, 0xFC0A, 0xFD05}
    def __init__(self, dev, blob, f, n, allowed): self.dev, self.blob, self.f, self.n, self.allowed, self.phase, self.sector, self.plan = dev, blob, f, n, frozenset(allowed), "rom", None, {}
    def permit(self, op, base):
        if op not in OPS or (op == "proba" and base not in ("zavodska", "test33")) or (op != "proba" and base is not None): raise Stop("Невідома ціль запису.")
        src = self.n if (base or op) == "test33" else self.f
        self.plan = {a: part(src, a) for a in ((TRIAL,) if op == "proba" else self.allowed) if a in self.allowed and a in OTA}
    def execute(self, cdb, out, inp, *a, **k):
        op, at, n = int.from_bytes(cdb[:2], "big"), int.from_bytes(cdb[2:6], "big"), int.from_bytes(cdb[6:8], "big"); s = self.sector
        crc = lambda: cdb[8] == 0 and int.from_bytes(cdb[9:11], "little") == jl_crc16(out)
        if cdb[0] == 0x12: ok = out is None and len(inp) == 36
        elif self.phase == "rom": ok = (op == 0xFB06 and out is not None and n == len(out) and out == self.blob[at - LOADER_AT:][:n] and at >= LOADER_AT and n > 0 and crc()) or (op == 0xFB08 and at == LOADER_AT and out is None)
        elif op == 0xFB01: ok = s is not None and s in self.plan and out is None and at == s
        elif op == 0xFB04: ok = s is not None and s in self.plan and out is not None and at == s and n == len(out) == SECTOR and out == self.plan[s] and crc()
        elif op == 0xFD05: ok = out is None and n == len(inp) and at + n <= SIZE
        else: ok = op in self.READ and out is None
        if not ok: raise Stop(f"Внутрішній захист: заборонена команда {bytes(cdb[:8]).hex()}.")
        self.dev.last = None
        try: r = self.dev.execute(cdb, out, inp, *a, **k)
        except Exception as e: raise Link(f"{type(e).__name__}: {e}") from e
        if self.dev.last is None: raise Link("обмін без підсумку")
        status, want, got = self.dev.last; name = bytes(cdb[:2]).hex()
        if status != 0: raise Link(f"команда {name}: чип відповів помилкою {status}")
        if want != len(out if out is not None else inp) or got > want: raise Link(f"команда {name}: хибна довжина")
        if out is not None or op == 0xFD05:
            if got != want: raise Link(f"команда {name}: передано {got} з {want} байтів")
        elif got < (36 if cdb[0] == 0x12 else 8): raise Link(f"команда {name}: коротка відповідь, {got} байтів")
        if out is None and op != 0xFD05 and cdb[0] != 0x12 and bytes(inp[:2]) != bytes(cdb[:2]): raise Link(f"команда {name}: відповідь не на неї")
        return r

class Chip:
    def __init__(self, dev, f, n, allowed, log):
        self.log = log; self.wiped = False; blob = load("bd19loader.bin"); self.g = g = Guard(dev, blob, f, n, allowed)
        d = bytearray(36); g.execute(b"\x12\x00\x00\x00\x24\x00", None, d)
        if (bytes(d[8:16]).strip(), bytes(d[16:32]).strip()) != (b"BD19", b"UBOOT1.00"): raise Stop("Це не чип ATORCH.")
        ub = JL_UBOOT(g)
        for o in range(0, len(blob), 512): ub.mem_write(LOADER_AT + o, blob[o:o + 512])
        ub.mem_jump(LOADER_AT, 1); g.phase = "loader"; time.sleep(0.3)
        self.l = JL_LoaderV2(g); buf = self.l.usb_buffer_size(); key = self.l.chip_key(); on = self.l.online_device()
        log(f"Ключ чипа 0x{key:04X}, пам'ять 0x{on['id']:06X}, буфер 0x{buf:X}")
        if key != KEY or on["id"] != FLASH_ID or on["type"] != 3: raise Stop("Це інший чип, не той, з якого знято заводську копію.")
        if buf != BUF: raise Stop("Завантажувач відповів не так, як 15 грудня (розмір буфера).")
    def read(self, at, n, tick=None):
        o = bytearray()
        while len(o) < n:
            k = min(BUF, n - len(o))
            for i in range(3):
                try: b = self.l.flash_read(at + len(o), k); break
                except Link:
                    if i == 2: raise
                    time.sleep(0.3)
            o += b
            if tick: tick(len(o) / n)
        return bytes(o)
    def put(self, at, data, was, wipe=True):
        """One sector: erase, look that it is empty, write, read back. What counts is what the flash holds, read with the strict check; if the answer to
        the erase or the write was doubtful but the link is alive, the sector is looked at and the work goes on only from a state that is seen.
        True: the chip holds exactly this. None: the erase changed nothing at all. wipe=False: the sector is already empty."""
        self.g.sector = at
        try:
            if wipe:
                try: self.l.flash_erase_sector(at)
                except Link as e: self.log(f"Стирання 0x{at:05X}: {e}. Дивлюся, що в блоці")
                b = self.read(at, SECTOR)
                if b != b"\xff" * SECTOR: return None if b == was else False
                self.wiped = True
            try: self.l.flash_write(at, data)
            except Link as e: self.log(f"Запис 0x{at:05X}: {e}. Дивлюся, що в блоці")
        finally: self.g.sector = None
        return self.read(at, SECTOR) == data

def work(dev, op, state, log, show, busy, confirm=None):
    """One operation with a chip that has answered. busy(True) before the first change of the chip, busy(False) after the last check.
    "done"; "already": the chip holds this firmware and nothing was unfinished; "restored": the chip is as before the trial, but the trial is not confirmed."""
    if op not in OPS: raise Stop("Невідома операція.")
    f, n, normal = images(); o = state.open; empty = b"\xff" * SECTOR
    known = {"v220": f, "test25": load(PREV), "test26": load(V26), "test27": load(V27), "test28": load(V28), "test29": load(V29), "test30": load(V30), "test31": load(V31), "test32": load(V32), "test33": n}
    if any(len(x) != SIZE or any(part(x,a) != part(f,a) for a in range(0,SIZE,SECTOR) if a not in normal) for x in known.values()): raise Stop("Неузгоджені образи.")
    if op == "test33" and not state.tried: raise Stop("Запис test33 можливий лише після вдалої проби.")
    if o and o["op"] == "proba" and op == "test33": raise Stop("Спершу закінчи пробу.")
    if o and o["op"] != "proba" and op == "proba": raise Stop("Є незакінчений запис. Закінчи його або поверни заводську прошивку, проба потім.")
    show("Упізнаю чип", 0, False); c = Chip(dev, f, n, normal, log)
    now = c.read(0, SIZE, lambda p: show("Читаю чип, раз 1", p * .5, False))
    if c.read(0, SIZE, lambda p: show("Читаю чип, раз 2", .5 + p * .5, False)) != now: raise Stop("Два читання не збіглися. Перевстав кабель малої плати Type-C в інший порт комп'ютера.")
    if len(now) != SIZE: raise Stop("Неповне читання чипа.")
    kind = next((label for label, image in known.items() if now[LO:OTA_END] == image[LO:OTA_END]), None)
    ota = o["ota"] if o else kind is None
    allowed = OTA if ota else normal
    first = state.d["first"]
    original = state.copy(first) if first else None
    ref = state.copy(o, "copy") if o else None
    odd = []
    if o and ref is None:
        raise Stop("Немає справної копії початку незакінченої роботи.")
    if first and original is None:
        raise Stop("Немає справної найпершої копії. Запис заборонено.")
    check_outside(now, original if first else f, log)
    if ota:
        if op == "proba": raise Stop("Неповна прошивка. ПРОБА заборонена.")
        if original is None: raise Stop("Для ремонту Wi-Fi потрібна перевірена найперша копія.")
    else:
        for a in (*range(0, HI + SECTOR, SECTOR), 0xFF000):
            if a not in normal and part(now,a) != part(f,a):
                raise Stop(f"Незнайомі дані за 0x{a:05X}. Зупинка.")
    if o:
        if now[VM_START:VM_END] != ref[VM_START:VM_END]:
            log("Після обриву змінилася VM. Зберігаю поточні налаштування.")
        # Check the previous direction BEFORE a requested change of target.
        previous = n if (o["base"] or o["op"]) == "test33" else f
        for a in range(0, SIZE, SECTOR):
            current, before, goal = part(now,a), part(ref,a), part(previous,a)
            if VM_START <= a < VM_END or current == before: continue
            if a not in allowed or (o["op"] == "proba" and a != TRIAL):
                raise Stop(f"Після обриву змінився сторонній блок 0x{a:05X}.")
            if current == goal: continue
            if a != o["sector"]:
                raise Stop(f"Блок 0x{a:05X} не відповідає копії початку роботи або її цілі.")
            odd.append(a)
        log("Перевірено копію та ціль незакінченої роботи.")
    elif ota:
        inventory = classify(now, known)
        message = ("Виявлено суміш або неповну прошивку після можливого обриву Wi-Fi.\n"
                   + inventory + "\n\nВиконати " + OPS[op] + "?")
        log(message)
        if confirm is None or confirm(message) is not True:
            log("Ремонт не підтверджено. Запису не було.")
            raise Stop("Ремонт скасовано.")
        log("Окреме підтвердження ремонту отримано.")
    else:
        log("У чипі " + kind)
        if op == "proba" and kind not in ("v220", "test33"):
            raise Stop("Проба доступна тільки на заводській або test33. Повторна проба після вдалої не потрібна.")
    if not first:
        name = time.strftime("persha_kopiia_%Y%m%d-%H%M%S.bin")
        state.store(name, now)
        state.d["first"] = first = {"file": name, "sha256": sha(now)}
        state.save()
    if op == "proba":
        base = o["base"] if o else "zavodska" if kind == "v220" else "test33"; want = f if base == "zavodska" else n
        bad = [a for a in allowed if a != TRIAL and part(now, a) != part(want, a)]
        if bad or (o and part(ref, TRIAL) != part(want, TRIAL)): raise Stop("Поза пробним блоком є відмінності. Не чіпаю.")
        if o and part(now, TRIAL) == part(ref, TRIAL):                                                  # nothing to repair, so nothing is erased again
            yes = o["erased"]; state.d["open"] = None
            if yes: state.d["proba"] = {"date": time.strftime("%d.%m.%Y %H:%M:%S"), "copy": o["sha256"], "first": first["sha256"], "images": [SHA[FACTORY], SHA[NEW]]}
            state.save(); log("Пробний блок збігається з копією. Решту звірено з урахуванням VM. " + ("Стирання й запис були підтверджені ще до обриву: проба вдалася." if yes else "Чи було стирання, невідомо: проба не підтверджена."))
            return "done" if yes else "restored"
        todo = [TRIAL]
    else:
        base, want = None, n if op == "test33" else f
        todo = sorted((a for a in allowed if part(now, a) != part(want, a)), key=lambda a: (a not in odd, a == LO, a))      # a spoiled sector first, the head with the checksums last
        if not todo:
            if o: state.d["open"] = None; state.save(); log("Чип уже містить усе потрібне, решта пам'яті звірена. Незакінчену роботу закрито.")
            return "done" if o else "already"
    if not o or op != o["op"]:
        name = time.strftime("pered_%Y%m%d-%H%M%S_") + op + ".bin"; state.store(name, now); log("Копію чипа перед роботою збережено: " + name)
        rec = {"op": op, "base": base, "copy": name, "sha256": sha(now), "begun": time.strftime("%d.%m.%Y %H:%M:%S"), "tries": 1, "sector": None, "erased": False, "ota": ota}
        if op == "proba": state.d["proba"] = None
    else: rec = dict(o, op=op, base=base, tries=o["tries"] + 1); log(f"Продовжую незакінчену роботу, підключення {rec['tries']}")
    c.g.allowed = frozenset(todo)
    c.g.permit(op, base); start, outside = now, [part(now, a) for a in range(0, SIZE, SECTOR) if a not in allowed]
    log(f"{OPS[op]}: блоків по 4 КБ: {len(todo)}")
    for i, a in enumerate(todo):
        rec["sector"] = a; clean = part(now, a) == empty                       # empty after a break: it was erased, only the writing is left
        rec["erased"] = clean and op == "proba"
        state.d["open"] = rec; busy(True); state.save()                        # on the disk before the chip is touched
        show("ПРОБА: стираю блок і повертаю ті самі дані" if op == "proba" else f"ЗАПИСУЮ: блок {i + 1} з {len(todo)}", i / len(todo), True)
        data, c.wiped = part(want, a), clean
        for t in range(3):
            cur = c.read(a, SECTOR) if t else part(now, a)                     # look again first: do not repeat what is already done
            if t and cur == data and (op != "proba" or c.wiped): break
            r = c.put(a, data, cur, cur != empty)
            if r: break
            if r is None and i == 0 and t == 0 and not o:
                if c.read(0, SIZE) != start: raise Link("після невдалого стирання вміст інший")
                state.d["open"] = None; state.save(); busy(False); raise Stop("Стирання не подіяло: весь чип перечитано, у ньому нічого не змінилося. Можливо, пам'ять захищена від запису.")
            log(f"Блок 0x{a:05X}: спроба {t + 1} не вдалася")
        else: raise Link(f"блок 0x{a:05X} не записався після трьох спроб")
    if op == "proba": rec["erased"] = True; state.save()
    end = c.read(0, SIZE, lambda p: show("Перевіряю весь чип", p, True))
    if op == "proba": good = end == start[:TRIAL] + part(want, TRIAL) + start[TRIAL+SECTOR:]
    else: good = [part(end, a) for a in range(0, SIZE, SECTOR) if a not in allowed] == outside and all(part(end, a) == part(want, a) for a in allowed)
    if not good: raise Link("остаточна звірка не збіглася")
    if op == "proba":
        state.d["proba"] = {"date": time.strftime("%d.%m.%Y %H:%M:%S"), "copy": rec["sha256"], "first": first["sha256"], "images": [SHA[FACTORY], SHA[NEW]]}
        log("Пробний блок відновлено. Решта пам’яті збігається з початком цього підключення.")
    else: log("Увесь чип прочитано ще раз: прошивка записана точно, решта пам'яті не змінилася.")
    state.d["open"] = None; state.save(); busy(False); show("Готово", 1, False)
    return "done"

def check_outside(now, original, log):
    if len(now) != SIZE or len(original) != SIZE:
        raise Stop("Копія не має розміру 1 МБ.")
    if now[VM_START:VM_END] != original[VM_START:VM_END]:
        log("VM відрізняється від еталона. Налаштування залишаться без змін.")
    for start, stop in ((0, LO), (OTA_END, VM_START), (VM_END, SIZE)):
        d = differ(now, original, start, stop)
        if d is not None:
            raise Stop(f"Запис заборонено. Відмінність від еталона за 0x{d:05X}.")

def classify(now, known):
    """Every sector counted once. Shared prefixes list all possible source versions."""
    from collections import defaultdict
    counts = defaultdict(list)
    for a in OTA:
        block = part(now, a)
        prefix = block.rstrip(b"\xff")
        if not prefix:
            counts["FF"].append(a)
            continue
        exact = [k for k,v in known.items() if part(v,a) == block]
        if exact:
            counts["/".join(exact)].append(a)
            continue
        partial = [k for k,v in known.items() if v.startswith(prefix, a)]
        if not partial or len(prefix) == SECTOR:
            raise Stop(f"Невідомі дані у блоці 0x{a:05X}. Ремонт заборонено.")
        counts["частково " + "/".join(partial)].append(a)
    def ranges(addrs):
        groups=[]
        first=last=addrs[0]
        for a in addrs[1:]+[None]:
            if a != last + SECTOR:
                groups.append(f"{first:05X}" if first==last else f"{first:05X}–{last:05X}")
                first=a
            last=a
        return ", ".join(groups)
    return "Адреси початку блоків 4 КБ (hex)\n" + "\n".join(
        f"{name} ({len(addrs)})  {ranges(addrs)}" for name,addrs in sorted(counts.items()))

