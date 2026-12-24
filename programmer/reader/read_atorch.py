"""One window for everything: listens to the RP2040 key sender, tells what to do, then
reads the JieLi BD19 flash twice. Read-only: erase/write commands are blocked.
Uses deck_tool.py (vv7r/deck-macropad, MIT), jl-uboot-tool (kagaimiq, MIT), pyserial (BSD)."""
import pathlib, sys, threading, time
ROOT = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(ROOT / "lib"))
import deck_tool as dt
import serial
from serial.tools import list_ports

dt.BACKUP_DIR = ROOT / "proshyvka"
UA = [("Step 2 — Read-Only Factory Firmware Backup", "ЧИТАЮ ПРОШИВКУ (тільки читання, у чип нічого не пишеться)"),
      ("BACKUP VERIFIED", "ПРОШИВКУ ЗБЕРЕЖЕНО, обидва читання однакові. Файл"),
      ("Chip key", "Ключ чипа"), ("Flash ID", "ID флеші"), ("Size:", "Розмір:"),
      ("Read 1/2", "Читання 1 з 2"), ("Read 2/2", "Читання 2 з 2"),
      ("The two reads differ! Try another USB port wired directly to the motherboard.", "Два читання не збіглися. Спробуй інший USB-порт ззаду комп'ютера."),
      ("Device rejected (not BD19 UBOOT1.00).", "Це не чип ATORCH, пропускаю."),
      ("bd19loader.bin SHA-256 mismatch.", "Файл bd19loader.bin пошкоджений.")]
def tr(_fr, en):
    for a, b in UA:
        en = en.replace(a, b)
    return en
dt.tr = tr

# The classic console font (CP866) has no Ukrainian i; Latin twins look the same. The log keeps real letters.
CON = str.maketrans({'і': 'i', 'І': 'I', 'ґ': 'г', 'Ґ': 'Г', '«': '"', '»': '"', '—': '-', '−': '-', '’': "'", '✔': '*', '✗': 'x'})
class Tee:
    def __init__(self, out, path):
        self.out, self.f = out, open(path, "a", encoding="utf-8")
    def write(self, s):
        self.out.write(s.translate(CON)); self.f.write(s); self.f.flush()
    def flush(self):
        self.out.flush()

def ps(cmd):
    r = dt.subprocess.run(["powershell", "-NoProfile", "-Command", cmd], capture_output=True, text=True, errors="replace")
    return r.stdout.strip()

_find = dt.find_uboot_device
def find():
    """Drive letter / volume first, then the physical disk by its exact name."""
    dev = _find()
    if dev or not dt.IS_WIN:
        return dev
    return ps("(Get-CimInstance Win32_DiskDrive | Where-Object { $_.Model -match '^BD19 +UBOOT1\\.00' } | Select-Object -First 1).DeviceID") or None
dt.find_uboot_device = find

def usb_state():
    """What Windows sees on USB: the JieLi device, or a device that failed to enumerate."""
    if not dt.IS_WIN:
        return ""
    return ps("(Get-PnpDevice -PresentOnly -ErrorAction SilentlyContinue | Where-Object { $_.InstanceId -match 'VID_4C4A|VID_0000' } | ForEach-Object { $_.InstanceId + ' [' + $_.Status + ']' }) -join '; '")

def beep(n):
    if dt.IS_WIN:
        import winsound
        for _ in range(n):
            winsound.Beep(1500, 120)

def say(*lines, beeps=0):
    print("\n" + "=" * 66)
    for l in lines:
        print("  " + l)
    print("=" * 66, flush=True)
    if beeps:
        threading.Thread(target=beep, args=(beeps,), daemon=True).start()

PAUSE = 15
VIDS = {0x2E8A, 0x1B4F}  # Raspberry Pi, SparkFun board profile
PORT = "COM6"            # preferred port; another one is used if Windows renumbers the board
class Board:
    """Serial link to the RP2040. Survives RESET (the port disappears and returns)."""
    def __init__(self):
        self.s, self.buf, self.told = None, b"", None
    def tell(self, m):
        if m != self.told:
            self.told = m; print("  " + m, flush=True)
    def connect(self):
        p = sorted((x for x in list_ports.comports() if x.vid in VIDS or x.device == PORT), key=lambda x: x.device != PORT)
        if not p:
            self.tell("Не бачу чорної плати RP2040. Перевір її кабель до комп'ютера."); return False
        try:
            self.s = serial.Serial(p[0].device, 115200, timeout=0.1, write_timeout=1)
        except (serial.SerialException, OSError):
            self.tell(f"Порт {p[0].device} зайнятий. Закрий Serial Monitor або всю Arduino IDE."); return False
        self.buf = b""; self.tell(f"Чорна плата на зв'язку: {p[0].device}"); return True
    def drop(self):
        try: self.s.close()
        except Exception: pass
        self.s = None; self.told = None
    def lines(self):
        """Complete lines received; None while there is no link."""
        if not self.s and not self.connect():
            time.sleep(0.3); return None
        try:
            self.buf += self.s.read(self.s.in_waiting or 1)
        except (serial.SerialException, OSError):
            self.drop(); return None
        *full, self.buf = self.buf.split(b"\n")
        return [x.decode("utf-8", "replace").strip() for x in full if x.strip()]
    def ask(self):
        try: self.s and self.s.write(b"?\n")
        except (serial.SerialException, OSError): self.drop()

def wait_chip(board, found, mode):
    """Guides attempts until the BD19 disk is present. mode[0]: True = green cable stays plugged in."""
    state, t_ask, t_high, last_usb, shown = "check", 0.0, 0.0, "", None
    def show(k, *l, **kw):
        nonlocal shown
        if shown != k:
            shown = k; say(*l, **kw)
    def again(*l):
        nonlocal state, shown
        mode[0] = not mode[0]
        say(*l, "Пробуємо ще раз, трохи інакше. ВИМКНИ ПОДОВЖУВАЧ. Далі почекай 15 секунд.")
        t = time.monotonic()
        while time.monotonic() - t < PAUSE and not found.is_set():
            board.lines()
        state, shown = "check", None
    while not found.is_set():
        got = board.lines()
        now = time.monotonic()
        if got is None:
            state = "check"; continue
        if state == "check" and now - t_ask > 0.7:
            t_ask = now; board.ask()
        for l in got:
            if not (l.startswith("READY") and state != "check"):
                print("      [плата] " + l, flush=True)
            if l.startswith(("READY", "LOCKED")) and state == "check":
                if "v0.4" not in l:
                    show("old", "У ЧОРНІЙ ПЛАТІ СТАРА ПРОШИВКА.", "Запиши в неї файл RP2040_v0.4.uf2 (як це зробити, у файлі ПРОЧИТАЙ.txt).", "Вікно не закривай."); continue
                state = "ready"
                show("ready", "КРОК 1. Подовжувач ВИМКНЕНИЙ.",
                     ("КРОК 2. ВСТАВ кабель від комп'ютера в маленьку ЗЕЛЕНУ плату. Він там лишається." if mode[0]
                      else "КРОК 2. ВИТЯГНИ кабель із маленької ЗЕЛЕНОЇ плати. Тримай його поруч."),
                     "КРОК 3. Пальцем натисни БІЛУ КНОПКУ на макетці.", beeps=1)
            elif l.startswith("START"):
                state = "send"; show("start", "КРОК 4. УВІМКНИ ПОДОВЖУВАЧ.  (є 30 секунд, не поспішай)", beeps=1)
            elif l.startswith("D+ HIGH"):
                state, t_high, last_usb = "high", now, ""
                if mode[0]: show("high", "ЧИП ВІДПОВІВ. Нічого не чіпай, чекаю на диск...", beeps=3)
                else: show("high", "КРОК 5. ВСТАВ КАБЕЛЬ У ЗЕЛЕНУ ПЛАТУ ЗАРАЗ!", beeps=3)
            elif l.startswith("TIMEOUT"):
                again("ЧИП НЕ ВІДПОВІВ за 30 секунд.")
        if state == "high" and now - t_high > 3:
            u = usb_state()
            if u != last_usb:
                last_usb = u; print("      [Windows USB] " + (u or "пристрій зник"), flush=True)
            if now - t_high > 20:
                if "VID_4C4A" in u: w = "Windows бачить чип, але диска BD19 немає."
                elif "VID_0000" in u: w = "Windows бачить пристрій, але не може з ним зв'язатися. Спробуй інший порт ззаду."
                else: w = "Windows не бачить на зеленій платі нічого."
                again("ЧИП ВІДПОВІВ, АЛЕ ДИСК НЕ З'ЯВИВСЯ.", w)

def main():
    if not dt.is_admin():
        print("Потрібні права адміністратора. Запускай через READ_ATORCH.bat і натисни «Так».")
        return
    dt.BACKUP_DIR.mkdir(parents=True, exist_ok=True)
    log = dt.BACKUP_DIR / "log.txt"
    sys.stdout = Tee(sys.stdout, log)
    print(time.strftime("\n##### %Y-%m-%d %H:%M:%S"))
    print(f"  Прошивка буде в папці: {dt.BACKUP_DIR}\n  Усе, що тут видно, пишеться у файл: {log}")
    board, found, pause = Board(), threading.Event(), threading.Event()
    def watch():
        while True:
            if not pause.is_set():
                try: (found.set if dt.find_uboot_device() else found.clear)()
                except Exception: pass
            time.sleep(0.2)
    threading.Thread(target=watch, daemon=True).start()
    mode = [True]
    while True:
        wait_chip(board, found, mode)
        pause.set()
        say("ЧИП ЗНАЙДЕНО! Нічого не вимикай і не витягай.", beeps=2)
        time.sleep(1.5)
        try:
            if dt.step_backup_flash():
                say("ГОТОВО! Вимкни подовжувач і витягни кабелі.", beeps=5)
                return
        except Exception as e:
            say("ЧИТАННЯ ПЕРЕРВАЛОСЯ", f"{type(e).__name__}: {e}")
        while dt.find_uboot_device():
            time.sleep(0.5)
        found.clear(); pause.clear(); board.drop()

if __name__ == "__main__":
    try:
        main()
    except KeyboardInterrupt:
        pass
    except Exception:
        import traceback; traceback.print_exc()
    input("\nНатисни Enter, щоб закрити вікно.")
