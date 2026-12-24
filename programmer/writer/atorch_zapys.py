"""ATORCH writer. A mixed image requires additional consent after inspection."""
import ctypes, pathlib, queue, socket, sys, threading, time, traceback
import tkinter as tk
from tkinter import messagebox, ttk
import board, chip
ROOT = pathlib.Path(__file__).resolve().parent
KOPII = ROOT / "kopii"
BG, CARD, TEXT, GRAY, TEAL, YELLOW, RED, GREEN, DARK = "#0b1220", "#162033", "#f4f7fb", "#8fa0b8", "#19d3c5", "#ffc53d", "#ff5a6e", "#4ade80", "#26334d"
ASK = {"proba": "ПРОБА: програма зітре один блок із картинками й поверне туди ті самі дані. Прошивка не зміниться.\n\nПоки блок стертий, прошивка неповна, тому не вимикай подовжувач до кінця.",
       "test33": "Запис test33. Якщо знайдено обрив Wi-Fi, програма відновить пошкоджені блоки з образу test33.", "zavodska": "Повернення v220, включно з ремонтом після обриву Wi-Fi."}
DONE = {"proba": ("ПРОБА ВДАЛАСЯ", "Блок стерто й записано назад, увесь чип перечитано й звірено з копією. "), "test33": ("ГОТОВО!", "Прошивка test33 записана, увесь чип перевірено. "),
        "zavodska": ("ГОТОВО!", "Заводська прошивка повернена, увесь чип перевірено. ")}
WIN = sys.platform == "win32"

class App:
    def __init__(self, root):
        self.r, self.q, self.busy, self.run, self.op = root, queue.Queue(), False, False, None
        root.title("ATORCH S1BW: запис прошивки"); root.configure(bg=BG); root.geometry("860x700"); root.minsize(860, 700)
        root.protocol("WM_DELETE_WINDOW", self.close)
        F = "Segoe UI"
        self.head = tk.Label(root, bg=BG, fg=TEXT, font=(F, 22, "bold"), wraplength=800, justify="center"); self.head.pack(pady=(18, 4), padx=20)
        self.sub = tk.Label(root, bg=BG, fg=GRAY, font=(F, 13), wraplength=790, justify="center"); self.sub.pack(padx=20)
        self.c = tk.Canvas(root, width=820, height=250, bg=BG, highlightthickness=0); self.c.pack(pady=8)
        st = ttk.Style(); st.theme_use("clam"); st.configure("T.Horizontal.TProgressbar", troughcolor=DARK, background=TEAL, bordercolor=BG, lightcolor=TEAL, darkcolor=TEAL, thickness=22)
        self.bar = ttk.Progressbar(root, style="T.Horizontal.TProgressbar", length=800, maximum=1000); self.bar.pack(pady=4)
        f = self.f = tk.Frame(root, bg=BG); f.pack(pady=8)
        b = dict(font=(F, 15, "bold"), relief="flat", padx=22, pady=10, cursor="hand2", bd=0)
        self.b = {}
        for op, t, bg, fg in (("proba", "1. ПРОБА", YELLOW, "#2b2000"), ("test33", "2. ЗАПИСАТИ test33", TEAL, "#06251f"), ("zavodska", "Повернути заводську", DARK, TEXT)):
            self.b[op] = tk.Button(f, text=t, bg=bg, fg=fg, activebackground=bg, activeforeground=fg, disabledforeground="#5d6b84", command=lambda op=op: self.start(op), **b); self.b[op].pack(side="left", padx=8); self.b[op].on = bg
        self.log = tk.Text(root, height=8, bg=CARD, fg=GRAY, font=("Consolas", 10), relief="flat", padx=10, pady=6, state="disabled"); self.log.pack(fill="both", expand=True, padx=20, pady=(4, 14))
        self.lf = None
        try: self.lf = open(ROOT / "zhurnal.txt", "a", encoding="utf-8")
        except OSError: pass
        self.note(time.strftime("=== %d.%m.%Y %H:%M:%S"))
        self.home(); root.after(50, self.poll)
    # ---- drawing: what to touch now is yellow
    def scene(self, hot="", strip=None, usb=True, chip_ok=False):
        c = self.c; c.delete("all"); W = "#3b4a68"
        def box(x, y, w, h, name, key, extra=""):
            on = key in hot.split()
            c.create_rectangle(x, y, x + w, y + h, fill="#3a3214" if on else CARD, outline=YELLOW if on else W, width=4 if on else 2)
            c.create_text(x + w / 2, y + h / 2 - (10 if extra else 0), text=name, fill=YELLOW if on else TEXT, font=("Segoe UI", 12, "bold"), justify="center", width=w - 10)
            if extra: c.create_text(x + w / 2, y + h - 18, text=extra, fill=YELLOW if on else GRAY, font=("Segoe UI", 11))
        g = YELLOW if "cable" in hot else TEAL if usb else W
        c.create_line(150, 62, 320, 62, fill=TEAL, width=5); c.create_line(150, 182, 320, 182, fill=g, width=5, dash=() if usb else (6, 6))
        c.create_line(470, 125, 610, 125, fill=TEAL, width=5); c.create_line(395, 218, 395, 236, 690, 236, 690, 222, fill=W, width=3)
        box(10, 30, 140, 190, "КОМП'ЮТЕР", "pc")
        box(320, 30, 150, 64, "ЧОРНА плата\nRP2040", "rp"); box(320, 150, 150, 68, "МАЛА плата\nType-C", "cable")
        on = "button" in hot.split(); c.create_oval(485, 38, 533, 86, fill=YELLOW if on else "#e9eef6", outline=YELLOW if on else W, width=4)
        c.create_text(509, 100, text="біла кнопка", fill=YELLOW if on else GRAY, font=("Segoe UI", 10, "bold"))
        box(610, 30, 200, 100, "ПЛАТА ATORCH", "atorch", "чип знайдено" if chip_ok else "не в розетці 230 В!")
        box(570, 160, 240, 62, "ПОДОВЖУВАЧ", "strip", "" if strip is None else "увімкнений" if strip else "вимкнений")
    def home(self):
        st, o = self.state(), None
        if st: o = st.open
        if o: self.say("Є НЕЗАКІНЧЕНА РОБОТА: " + chip.OPS[o["op"]], "Почато " + o["begun"] + ". Прошивка в чипі зараз може бути неповною. ATORCH вийнятий із розетки 230 В. Натисни " + ("«1. ПРОБА», щоб закінчити, або «Повернути заводську»." if o["op"] == "proba" else "«2. ЗАПИСАТИ test33» або «Повернути заводську»." if st.tried else "«Повернути заводську»."), YELLOW)
        else: self.say("Запис прошивки в ATORCH", "ПЕРЕД ПОЧАТКОМ: сам ATORCH вийнятий із розетки 230 В. Підключений лише програматор, як 15 грудня. Подовжувач вимкнений. " + ("Проба вдалася " + st.d["proba"]["date"] + "." if st and st.tried else "Спершу натисни «1. ПРОБА»."), TEXT)
        self.scene("", False); self.bar["value"] = 0; self.buttons(True)
    def state(self):
        try: return chip.State(KOPII)
        except chip.Stop as e: self.say("ЗУПИНЕНО", str(e), RED); return None
    def say(self, h, s="", col=TEXT): self.head.config(text=h, fg=col); self.sub.config(text=s)
    def buttons(self, on):
        st = self.state() if on else None; o = st.open["op"] if st and st.open else None
        can = {"proba": st and o in (None, "proba"), "test33": st and o != "proba" and st.tried, "zavodska": st}
        for op, b in self.b.items(): b.config(state="normal" if on and can[op] else "disabled", bg=b.on if on and can[op] else "#182236")
    def note(self, t):
        self.log.config(state="normal"); self.log.insert("end", t + "\n"); self.log.see("end"); self.log.config(state="disabled")
        try:
            if self.lf: self.lf.write(time.strftime("%H:%M:%S ") + t + "\n"); self.lf.flush()
        except (OSError, ValueError) as e:                             # the window must live on: the safety of the work rests on stan.json, not on this text
            self.lf = None; self.note(f"Увага: zhurnal.txt більше не пишеться ({e}). На запис у чип це не впливає.")
    def close(self):
        if self.busy or (self.run and self.hold):
            messagebox.showwarning("ATORCH", "Зараз іде запис. Зачекай, поки він закінчиться."); return
        self.run = False; self.r.destroy()
    # ---- the worker only puts messages here
    def poll(self):
        try:
            while True:
                k, *a = self.q.get_nowait()
                if k == "say": self.say(*a)
                elif k == "scene": self.scene(*a[0], **a[1])
                elif k == "note": self.note(a[0])
                elif k == "confirm":
                    text, result = a
                    consent = False
                    try:
                        consent = self.ask_repair(text)
                    finally:
                        result.put(consent)
                elif k == "bar": self.bar["value"] = a[0] * 1000
                elif k == "end": self.run = False; self.buttons(True)
        except queue.Empty: pass
        except Exception:                                              # a fault of the drawing must not stop the messages
            if not self.sick: self.sick = True; self.note("Помилка вікна: " + traceback.format_exc())
        finally: self.r.after(50, self.poll)
    def confirm_repair(self, text):
        result = queue.Queue(maxsize=1)
        self.put("confirm", text, result)
        return result.get()

    def ask_repair(self, text):
        # Run only in the Tk thread. Closing, Escape and the default button mean No.
        window = tk.Toplevel(self.r)
        window.title("ATORCH • Підтвердження ремонту")
        window.transient(self.r)
        decision = False
        def yes():
            nonlocal decision
            decision = True
            window.destroy()
        try:
            tk.Label(window, text="Знайдено суміш або неповну прошивку",
                     font=("Segoe UI", 12, "bold")).pack(padx=14, pady=8)
            buttons = ttk.Frame(window)
            buttons.pack(side="bottom", pady=10)
            ttk.Button(buttons, text="Так", command=yes).pack(side="left", padx=10)
            no = ttk.Button(buttons, text="Ні", command=window.destroy)
            no.pack(side="left", padx=10)
            tk.Label(window, text=text.rsplit("\n",1)[-1], wraplength=490).pack(side="bottom")
            area = ttk.Frame(window)
            area.pack(fill="both", expand=True, padx=12, pady=6)
            scroll = ttk.Scrollbar(area)
            scroll.pack(side="right", fill="y")
            box = tk.Text(area, width=63, height=14, wrap="word", yscrollcommand=scroll.set)
            scroll.configure(command=box.yview)
            box.insert("1.0", text.rsplit("\n",1)[0])
            box.configure(state="disabled")
            box.pack(fill="both", expand=True)
            window.bind("<Escape>", lambda event: window.destroy())
            window.protocol("WM_DELETE_WINDOW", window.destroy)
            window.wait_visibility()
            window.grab_set()
            no.focus_set()
            self.r.wait_window(window)
            return decision
        finally:
            if window.winfo_exists(): window.destroy()

    def put(self, *a): self.q.put(a)
    def draw(self, *a, **k): self.q.put(("scene", a, k))
    sick = False
    hold = False                                                   # work with the chip has begun
    def start(self, op):
        if self.run: return
        try: chip.images(); chip.load("bd19loader.bin"); chip.State(KOPII)
        except (chip.Stop, OSError) as e: messagebox.showerror("ATORCH", str(e)); return
        if not messagebox.askokcancel("ATORCH", ASK[op] + "\n\nСам ATORCH вийнятий із розетки 230 В?\n\nOK: так, почати."): return
        self.run, self.op = True, op; self.buttons(False); self.note("Вибрано: " + chip.OPS[op])
        threading.Thread(target=self.work, daemon=True).start()
    def beep(self, n):
        if WIN:
            import winsound
            for _ in range(n): winsound.Beep(1500, 120)
    def show(self, text, part, writing):
        self.put("bar", part)
        self.put("say", text, "НЕ ВИМИКАЙ ПОДОВЖУВАЧ і нічого не витягай" if writing else "Нічого не чіпай", YELLOW if writing else TEXT)
    def work(self):
        awake = lambda on: WIN and ctypes.windll.kernel32.SetThreadExecutionState(0x80000003 if on else 0x80000000)
        awake(True)
        try: self.work2()
        except Exception:
            self.put("note", traceback.format_exc()); self.put("say", "ПОМИЛКА В ПРОГРАМІ", "Надішли мені файл zhurnal.txt із цієї папки.", RED)
        finally: self.busy = self.hold = False; awake(False); self.put("end")
    def setbusy(self, v): self.busy = v
    def work2(self):
        b, plugged, fails = board.Board(), True, 0
        while True:
            try: path, plugged = self.wait_chip(b, plugged)
            except board.Many: self.put("say", "ЗУПИНЕНО", "Windows бачить кілька чипів у режимі запису. Залиш під'єднаним лише ATORCH.", RED); return
            if not path: return
            self.hold = True; b.drop(); self.draw("", True, chip_ok=True); self.put("note", "Чип знайдено: " + path); self.show("ЧИП ЗНАЙДЕНО", 0, False); self.beep(2); time.sleep(1.5)
            dev = final = None
            try:
                state = chip.State(KOPII)
                try: dev = board.open_chip(path)
                except OSError as e: raise chip.Link(f"диск чипа не відкрився: {e}")
                r = chip.work(dev, self.op, state, lambda t: self.put("note", t), self.show, self.setbusy, self.confirm_repair)
                h, t = DONE[self.op] if r == "done" else ("ПРОБУ НЕ ПІДТВЕРДЖЕНО", "Пробний блок збігається з копією, але чи було стирання, невідомо. Потім натисни «1. ПРОБА» ще раз. ") if r == "restored" else ("ЦЯ ПРОШИВКА ВЖЕ В ЧИПІ", "Чип прочитано двічі, він точно такий, як треба. Нічого не записано. ")
                self.put("bar", 1); final = h, t + "Тепер ВИМКНИ ПОДОВЖУВАЧ.", YELLOW if r == "restored" else GREEN; self.beep(5)
            except chip.Stop as e: final = "ЗУПИНЕНО", str(e) + " " + self.truth() + " Вимкни подовжувач і надішли мені файл zhurnal.txt.", RED
            except chip.Link as e: self.put("note", f"Зв'язок перервався: {e}")
            finally:
                self.busy = self.hold = False
                try: dev and dev.close()
                except Exception: pass
            if final: self.put("note", final[0] + ". " + final[1]); self.draw("strip", False, chip_ok=final[2] != RED); self.put("say", *final); return
            fails += 1; self.beep(3)
            if fails >= 3:
                t = self.truth() + " Вимкни подовжувач і надішли мені файл zhurnal.txt."; self.put("note", "Три невдачі. " + t)
                self.draw("strip", False); self.put("say", "НЕ ВИЙШЛО ТРИ РАЗИ", t, RED); return
            self.put("say", "ЗВ'ЯЗОК ПЕРЕРВАВСЯ", self.truth() + " Зараз спробуємо ще раз. ВИМКНИ ПОДОВЖУВАЧ.", YELLOW); self.draw("strip", True)
            while self.run and self.there(): time.sleep(0.5)
            self.pause(15)
    def there(self):
        try: return board.find()
        except board.Many: return True
    def truth(self):
        """What is known for sure, from the journal on the disk."""
        try: o = chip.State(KOPII).open
        except Exception: return "Стан запису невідомий."
        return "Запис уже почався й не закінчений, прошивка в чипі зараз може бути неповною." if o else "Незакінченого запису в журналі немає."
    def pause(self, n):
        for i in range(n, 0, -1):
            if not self.run: return
            self.put("bar", 1 - i / n); time.sleep(1)
        self.put("bar", 0)
    def wait_chip(self, b, plugged):
        """Guides the hands until Windows sees the chip. plugged: the cable stays in the small Type-C board."""
        found, stop = [None], threading.Event()
        def watch():
            while not stop.is_set():
                try: found[0] = board.find()
                except board.Many: found[0] = board.Many
                except Exception: pass
                stop.wait(0.3)
        threading.Thread(target=watch, daemon=True).start()
        state, asked, high, sent, told = "check", 0.0, 0.0, 0.0, None
        def step(key, *a, hot="", strip=False, beeps=0, usb=None):
            nonlocal told
            if told != key: told = key; self.put("say", *a); self.draw(hot, strip, usb=plugged if usb is None else usb); self.put("note", a[0]); beeps and self.beep(beeps)
        def again(why, hint="", turn=True):
            nonlocal state, told, plugged
            if turn: plugged = not plugged
            state, told = "check", None
            self.put("note", why); self.put("say", why, hint + "Спробуємо ще раз. ВИМКНИ ПОДОВЖУВАЧ і зачекай.", YELLOW); self.draw("strip", True); self.beep(2); self.pause(15)
        try:
            while self.run and not found[0]:
                got, now = b.lines(), time.monotonic()
                if got is None:
                    state = "check"
                    if b.problem.startswith("busy"): step("busy", "ПОРТ ЗАЙНЯТИЙ", "Закрий Arduino IDE або інше вікно, яке тримає " + b.problem[5:] + ".", RED, hot="pc")
                    elif b.problem: step("none", "НЕ БАЧУ ЧОРНОЇ ПЛАТИ", "Під'єднай кабель чорної плати RP2040 до комп'ютера.", YELLOW, hot="rp")
                    continue
                if state == "check" and now - asked > 0.7: asked = now; b.ask()
                for l in got:
                    if l.startswith(("READY", "LOCKED")):
                        if state != "check": continue
                        if "v0.4" not in l: step("old", "У ЧОРНІЙ ПЛАТІ СТАРА ПРОШИВКА", "Потрібна RP2040_v0.4.uf2 з папки ATORCH_V4.", RED, hot="rp"); continue
                        state = "ready"
                        step("ready", "НАТИСНИ БІЛУ КНОПКУ", ("Подовжувач ВИМКНЕНИЙ, кабель у малу плату Type-C ВСТАВЛЕНИЙ. Після кнопки одразу ввімкни подовжувач. На чорній платі горить червоний? Спершу перевстав її кабель." if plugged else "Подовжувач ВИМКНЕНИЙ. Спершу ВИТЯГНИ кабель із малої плати Type-C, тоді натисни кнопку."), YELLOW, hot="button" if plugged else "button cable", beeps=1)
                    elif l.startswith("START"): state, sent = "send", now; step("start", "УВІМКНИ ПОДОВЖУВАЧ", "Вмикай одразу після білої кнопки, за 1–2 с. ATORCH не підключай до 230 В.", YELLOW, hot="strip", beeps=1)
                    elif l.startswith("D+ HIGH"):
                        state, high = "high", now
                        if plugged: step("high", "ЧИП ВІДПОВІВ", "Нічого не чіпай, чекаю, поки його побачить Windows.", TEXT, strip=True, beeps=1)
                        else: step("high", "ВСТАВ КАБЕЛЬ У МАЛУ ПЛАТУ ЗАРАЗ", "", YELLOW, hot="cable", strip=True, beeps=3)
                    elif l.startswith("TIMEOUT"): again("Чип не відповів за 30 секунд"); break
                if state == "high" and now - high > 20:
                    self.put("note", "Windows USB: " + (board.usb_state() or "нічого")); again("Чип відповів, але Windows його не побачила", "Перевір кабель малої плати Type-C: інший роз'єм ззаду комп'ютера, коротший кабель або переверни штекер. ")
                if state == "send" and now - sent > 45: b.drop(); again("Чорна плата замовкла", "Перевстав її кабель у комп'ютері. ", False)
            if found[0] is board.Many: raise board.Many()
            return (found[0] if self.run else None), plugged
        finally: stop.set()

def main():
    root = tk.Tk()
    if WIN and not ctypes.windll.shell32.IsUserAnAdmin():
        messagebox.showerror("ATORCH", "Запускай через ZAPYS_ATORCH.bat і натисни «Так»."); return
    one = socket.socket()                                          # two windows at once would disturb each other
    try: one.bind(("127.0.0.1", 47321))
    except OSError: messagebox.showerror("ATORCH", "Програма вже відкрита в іншому вікні."); return
    App(root); root.mainloop()
if __name__ == "__main__": main()


