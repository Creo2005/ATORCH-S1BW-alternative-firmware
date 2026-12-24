"""ATORCH S1BW flasher: the window. It shows step by step when to press the button and when to switch the extension lead."""
import ctypes
import pathlib
import queue
import socket
import sys
import threading
import time
import tkinter as tk
import traceback
from tkinter import filedialog, messagebox, ttk

import board
import chip

ROOT = pathlib.Path(__file__).resolve().parent
BACKUPS = ROOT / "backups"
WIN = sys.platform == "win32"
BG, CARD, TEXT, GRAY, TEAL, YELLOW, RED, GREEN, DARK, LINE = (
    "#0b1220", "#162033", "#f4f7fb", "#8fa0b8", "#19d3c5", "#ffc53d", "#ff5a6e", "#4ade80", "#26334d", "#3b4a68")
FONT = "Segoe UI"
STEPS = ("Lead OFF", "White button", "Lead ON", "Wait")
ASK = {
    "backup": "The chip will only be read. Nothing is written.",
    "write": "The program will read the chip twice, save a backup and then write {}.\n\n"
             "While it is writing, do not switch off the extension lead and do not unplug anything.",
    "restore": "The program will save a backup of what is in the chip now and then write back {}.\n\n"
               "While it is writing, do not switch off the extension lead and do not unplug anything.",
}


class App:
    def __init__(self, root):
        self.r, self.q = root, queue.Queue()
        self.run = self.busy = self.hold = self.sick = False
        root.title("ATORCH S1BW flasher")
        root.configure(bg=BG)
        root.geometry("880x760")
        root.minsize(880, 760)
        root.protocol("WM_DELETE_WINDOW", self.close)
        self.head = tk.Label(root, bg=BG, fg=TEXT, font=(FONT, 22, "bold"), wraplength=820, justify="center")
        self.head.pack(pady=(16, 4), padx=20)
        self.sub = tk.Label(root, bg=BG, fg=GRAY, font=(FONT, 13), wraplength=810, justify="center")
        self.sub.pack(padx=20)
        self.c = tk.Canvas(root, width=840, height=310, bg=BG, highlightthickness=0)
        self.c.pack(pady=8)
        st = ttk.Style()
        st.theme_use("clam")
        st.configure("T.Horizontal.TProgressbar", troughcolor=DARK, background=TEAL, bordercolor=BG, lightcolor=TEAL, darkcolor=TEAL, thickness=22)
        self.bar = ttk.Progressbar(root, style="T.Horizontal.TProgressbar", length=820, maximum=1000)
        self.bar.pack(pady=4)
        f = tk.Frame(root, bg=BG)
        f.pack(pady=8)
        self.b = {}
        for op, text, bg, fg in (("backup", "1. BACKUP", YELLOW, "#2b2000"), ("write", "2. WRITE FIRMWARE", TEAL, "#06251f"),
                                 ("restore", "Restore a backup", DARK, TEXT)):
            b = tk.Button(f, text=text, bg=bg, fg=fg, activebackground=bg, activeforeground=fg, disabledforeground="#5d6b84",
                          font=(FONT, 15, "bold"), relief="flat", padx=22, pady=10, cursor="hand2", bd=0, command=lambda op=op: self.start(op))
            b.pack(side="left", padx=8)
            b.on = bg
            self.b[op] = b
        self.log = tk.Text(root, height=7, bg=CARD, fg=GRAY, font=("Consolas", 10), relief="flat", padx=10, pady=6, state="disabled")
        self.log.pack(fill="both", expand=True, padx=20, pady=(4, 14))
        try:
            self.lf = open(ROOT / "log.txt", "a", encoding="utf-8")
        except OSError:
            self.lf = None
        self.note(time.strftime("=== %Y-%m-%d %H:%M:%S"))
        self.say("ATORCH S1BW flasher", "BEFORE YOU START: unplug the ATORCH from the 230 V socket. Connect only the programmer. "
                 "Switch the extension lead OFF. Then press 1. BACKUP.", TEXT)
        self.scene(strip=False)
        root.after(50, self.poll)

    # ---- drawing: what to touch now is yellow

    def scene(self, hot="", strip=None, usb=True, chip_ok=False, step=0):
        c, hot = self.c, hot.split()
        c.delete("all")

        def box(x, y, w, h, name, key, extra=""):
            on = key in hot
            c.create_rectangle(x, y, x + w, y + h, fill="#3a3214" if on else CARD, outline=YELLOW if on else LINE, width=4 if on else 2)
            c.create_text(x + w / 2, y + h / 2 - (10 if extra else 0), text=name, fill=YELLOW if on else TEXT, font=(FONT, 12, "bold"), justify="center", width=w - 10)
            if extra:
                c.create_text(x + w / 2, y + h - 18, text=extra, fill=YELLOW if on else GRAY, font=(FONT, 11))

        for i, name in enumerate(STEPS, 1):
            x, now = 20 + (i - 1) * 205, i == step
            c.create_rectangle(x, 6, x + 190, 44, fill=YELLOW if now else CARD, outline=YELLOW if now else LINE, width=2)
            c.create_text(x + 95, 25, text=f"{i}. {name}", fill="#2b2000" if now else GREEN if i < step else GRAY, font=(FONT, 12, "bold"))
        cable = YELLOW if "cable" in hot else TEAL if usb else LINE
        c.create_line(160, 122, 330, 122, fill=TEAL, width=5)
        c.create_line(160, 242, 330, 242, fill=cable, width=5, dash=() if usb else (6, 6))
        c.create_line(480, 185, 620, 185, fill=TEAL, width=5)
        c.create_line(405, 278, 405, 296, 700, 296, 700, 282, fill=LINE, width=3)
        box(20, 90, 140, 190, "COMPUTER", "pc")
        box(330, 90, 150, 64, "RP2040 board", "rp")
        box(330, 210, 150, 68, "USB Type-C board", "cable")
        on = "button" in hot
        c.create_oval(495, 98, 543, 146, fill=YELLOW if on else "#e9eef6", outline=YELLOW if on else LINE, width=4)
        c.create_text(519, 160, text="white button", fill=YELLOW if on else GRAY, font=(FONT, 10, "bold"))
        box(620, 90, 200, 100, "ATORCH BOARD", "atorch", "chip found" if chip_ok else "not in the 230 V socket!")
        box(580, 220, 240, 62, "EXTENSION LEAD", "strip", "" if strip is None else "ON" if strip else "OFF")

    def say(self, head, sub="", col=TEXT):
        self.head.config(text=head, fg=col)
        self.sub.config(text=sub)

    def buttons(self, on):
        for b in self.b.values():
            b.config(state="normal" if on else "disabled", bg=b.on if on else "#182236")

    def note(self, t):
        self.log.config(state="normal")
        self.log.insert("end", t + "\n")
        self.log.see("end")
        self.log.config(state="disabled")
        try:
            if self.lf:
                self.lf.write(time.strftime("%H:%M:%S ") + t + "\n")
                self.lf.flush()
        except (OSError, ValueError):
            self.lf = None

    def close(self):
        if self.busy or self.hold:
            messagebox.showwarning("ATORCH", "The program is working with the chip. Wait until it is finished.")
            return
        self.run = False
        self.r.destroy()

    # ---- the worker only puts messages here

    def poll(self):
        try:
            while True:
                k, *a = self.q.get_nowait()
                if k == "say":
                    self.say(*a)
                elif k == "scene":
                    self.scene(**a[0])
                elif k == "note":
                    self.note(a[0])
                elif k == "bar":
                    self.bar["value"] = a[0] * 1000
                elif k == "end":
                    self.run = False
                    self.buttons(True)
        except queue.Empty:
            pass
        except Exception:                          # a fault of the drawing must not stop the messages
            if not self.sick:
                self.sick = True
                self.note("Window error: " + traceback.format_exc())
        finally:
            self.r.after(50, self.poll)

    def put(self, *a):
        self.q.put(a)

    def draw(self, **k):
        self.q.put(("scene", k))

    def beep(self, n):
        if WIN:
            import winsound
            for _ in range(n):
                winsound.Beep(1500, 120)

    # ---- one operation

    def start(self, op):
        if self.run:
            return
        image, name = None, ""
        try:
            if op != "backup":
                p = filedialog.askopenfilename(title="Firmware file (_ota.bin)" if op == "write" else "Backup of this device",
                                               initialdir=str(ROOT if op == "write" or not BACKUPS.is_dir() else BACKUPS), filetypes=[("BIN", "*.bin")])
                if not p:
                    return
                image, name = (chip.load_firmware if op == "write" else chip.load_backup)(p)
            chip.blob()
        except (chip.Stop, OSError) as e:
            messagebox.showerror("ATORCH", str(e))
            return
        if not messagebox.askokcancel("ATORCH", ASK[op].format(name) + "\n\nIs the ATORCH itself unplugged from the 230 V socket?\n\nOK: yes, start."):
            return
        self.run = True
        self.buttons(False)
        self.bar["value"] = 0
        self.note("Chosen: " + chip.OPS[op] + (" " + name if name else ""))
        threading.Thread(target=self.guarded, args=(op, image, name), daemon=True).start()

    def show(self, text, part, writing):
        self.put("bar", part)
        self.put("say", text, "DO NOT SWITCH OFF THE LEAD and do not unplug anything" if writing else "Do not touch anything", YELLOW if writing else TEXT)

    def set_busy(self, v):
        self.busy = v

    def guarded(self, op, image, name):
        def awake(on):
            if WIN:
                ctypes.windll.kernel32.SetThreadExecutionState(0x80000003 if on else 0x80000000)
        awake(True)
        try:
            self.work(op, image, name)
        except Exception:
            self.put("note", traceback.format_exc())
            self.put("say", "ERROR IN THE PROGRAM", "Details are in log.txt.", RED)
        finally:
            self.busy = self.hold = False
            awake(False)
            self.put("end")

    def work(self, op, image, name):
        b, plugged, fails, broken = board.Board(), True, 0, False
        try:
            while True:
                try:
                    path, plugged = self.wait_chip(b, plugged)
                except board.Many:
                    self.put("say", "STOPPED", "Windows sees several chips in the loader mode. Leave only the ATORCH connected.", RED)
                    return
                if not path:
                    return
                self.hold = True
                b.drop()
                self.draw(strip=True, chip_ok=True, step=4)
                self.put("note", "Chip found: " + path)
                self.show("CHIP FOUND", 0, False)
                self.beep(2)
                time.sleep(1.5)
                dev = final = None
                self.busy = False
                try:
                    try:
                        dev = board.open_chip(path)
                    except OSError as e:
                        raise chip.Link(f"the disk of the chip did not open: {e}")
                    result, saved = chip.work(dev, op, image, chip.Backups(BACKUPS), lambda t: self.put("note", t), self.show, self.set_busy)
                    head = "THIS FIRMWARE IS ALREADY IN THE CHIP" if result == "already" else "DONE!"
                    text = {"backup": f"The backup is saved: backups\\{saved.name}. Keep a copy in a safe place. ",
                            "write": f"{name} is written and the whole chip is checked. ",
                            "restore": f"{name} is written back and the whole chip is checked. "}[op]
                    if result == "already":
                        text = "The chip was read twice, nothing had to be written. "
                    self.put("bar", 1)
                    final = head, text + "Now switch the extension lead OFF.", GREEN
                    self.beep(5)
                except chip.Stop as e:
                    broken |= self.busy
                    final = "STOPPED", f"{e} {self.truth(broken)}Switch the extension lead OFF.", RED
                except chip.Link as e:
                    broken |= self.busy
                    self.put("note", f"The link was lost: {e}")
                finally:
                    self.busy = self.hold = False
                    try:
                        if dev:
                            dev.close()
                    except Exception:
                        pass
                if final:
                    self.put("note", final[0] + " " + final[1])
                    self.draw(hot="strip", strip=True, chip_ok=final[2] != RED)
                    self.put("say", *final)
                    return
                fails += 1
                self.beep(3)
                if fails >= 3:
                    self.draw(hot="strip", strip=True)
                    self.put("say", "FAILED THREE TIMES", self.truth(broken) + "Switch the extension lead OFF. Details are in log.txt.", RED)
                    return
                self.put("say", "THE LINK WAS LOST", self.truth(broken) + "We will try again. Switch the extension lead OFF.", YELLOW)
                self.draw(hot="strip", strip=True, step=1)
                while self.run and self.there():
                    time.sleep(0.5)
                self.pause(15)
        finally:
            b.drop()

    @staticmethod
    def truth(broken):
        return "The writing had begun, so the firmware in the chip may be incomplete. Do not use the device, start the same operation again. " if broken else ""

    @staticmethod
    def there():
        try:
            return board.find()
        except board.Many:
            return True

    def pause(self, n):
        for i in range(n, 0, -1):
            if not self.run:
                return
            self.put("bar", 1 - i / n)
            time.sleep(1)
        self.put("bar", 0)

    def wait_chip(self, b, plugged):
        """Guides the hands until Windows sees the chip. plugged: the cable stays in the USB Type-C board."""
        found, stop = [None], threading.Event()

        def watch():
            while not stop.is_set():
                try:
                    found[0] = board.find()
                except board.Many:
                    found[0] = board.Many
                except Exception:
                    pass
                stop.wait(0.3)
        threading.Thread(target=watch, daemon=True).start()
        state, asked, high, sent, told = "check", 0.0, 0.0, 0.0, None

        def step(key, head, text, col, hot="", strip=False, beeps=0, n=0):
            nonlocal told
            if told == key:
                return
            told = key
            self.put("say", head, text, col)
            self.draw(hot=hot, strip=strip, usb=plugged, step=n)
            self.put("note", head)
            self.beep(beeps)

        def again(why, hint="", turn=True):
            nonlocal state, told, plugged
            if turn:
                plugged = not plugged
            state, told = "check", None
            self.put("note", why)
            self.put("say", why, hint + "We will try again. SWITCH THE EXTENSION LEAD OFF and wait.", YELLOW)
            self.draw(hot="strip", strip=True, step=1)
            self.beep(2)
            self.pause(15)

        try:
            while self.run and not found[0]:
                got, now = b.lines(), time.monotonic()
                if got is None:
                    state = "check"
                    if b.problem.startswith("busy"):
                        step("busy", "THE PORT IS BUSY", "Close the Arduino IDE or another window that uses " + b.problem[5:] + ".", RED, hot="pc")
                    elif b.problem:
                        step("none", "THE RP2040 BOARD IS NOT FOUND", "Connect the cable of the RP2040 board to the computer.", YELLOW, hot="rp")
                    continue
                if state == "check" and now - asked > 0.7:
                    asked = now
                    b.ask()
                for line in got:
                    if line.startswith(("READY", "LOCKED")):
                        if state != "check":
                            continue
                        if "v0.4" not in line:
                            step("old", "OTHER FIRMWARE IN THE RP2040 BOARD", "Copy RP2040_v0.4.uf2 to the board.", RED, hot="rp")
                            continue
                        state = "ready"
                        step("ready", "PRESS THE WHITE BUTTON",
                             "The extension lead is OFF, the cable is IN the USB Type-C board. Be ready to switch the lead on right after the button." if plugged else
                             "The extension lead is OFF. First PULL the cable OUT of the USB Type-C board, then press the button.",
                             YELLOW, hot="button" if plugged else "button cable", beeps=1, n=2)
                    elif line.startswith("START"):
                        state, sent = "send", now
                        step("start", "SWITCH THE EXTENSION LEAD ON", "Right now, within 1-2 seconds after the button. Do not plug the ATORCH into 230 V.", YELLOW, hot="strip", beeps=1, n=3)
                    elif line.startswith("D+ HIGH"):
                        state, high = "high", now
                        if plugged:
                            step("high", "THE CHIP ANSWERED", "Do not touch anything, waiting for Windows to see it.", TEXT, strip=True, beeps=1, n=4)
                        else:
                            step("high", "PLUG THE CABLE INTO THE USB TYPE-C BOARD NOW", "", YELLOW, hot="cable", strip=True, beeps=3, n=4)
                    elif line.startswith("TIMEOUT"):
                        again("The chip did not answer in 30 seconds")
                        break
                if state == "high" and now - high > 20:
                    self.put("note", "Windows USB: " + (board.usb_state() or "nothing"))
                    again("The chip answered, but Windows did not see it", "Check the cable of the USB Type-C board: another port of the computer, a shorter cable, or turn the plug over. ")
                if state == "send" and now - sent > 45:
                    b.drop()
                    again("The RP2040 board stopped answering", "Reconnect its cable to the computer. ", False)
            if found[0] is board.Many:
                raise board.Many()
            return (found[0] if self.run else None), plugged
        finally:
            stop.set()


def main():
    root = tk.Tk()
    if WIN and not ctypes.windll.shell32.IsUserAnAdmin():
        messagebox.showerror("ATORCH", "Start the program with START.bat and answer Yes.")
        return
    one = socket.socket()                          # two windows at once would disturb each other
    try:
        one.bind(("127.0.0.1", 47321))
    except OSError:
        messagebox.showerror("ATORCH", "The program is already open in another window.")
        return
    App(root)
    root.mainloop()


if __name__ == "__main__":
    main()
