"""Live view and recorder for the alarm board. Debugging only.

  live.bat                              watch the board
  live.bat --replay recordings\\x.txt    play back a recording

Click or M = mark a moment, R = restart the board (recalibrates), P = pause.
Every live session is saved in recordings/.
"""
import argparse
import collections
import datetime
import pathlib
import queue
import re
import threading
import time
import tkinter as tk

import serial
from serial.tools import list_ports

ROOT = pathlib.Path(__file__).resolve().parent.parent
WINDOW_S = 30
BG, GRID, INK, MUTED = "#1a1a19", "#383835", "#ffffff", "#c3c2b7"
LINE, ALERT = "#3987e5", "#d03b3b"
FONT = ("Segoe UI", 10)


def trip_level():
    text = (ROOT / "include/config.h").read_text(encoding="utf-8")
    return float(re.search(r"TRIP_EVIDENCE = ([\d.]+)", text)[1])


class Board(threading.Thread):
    """Reads lines from the board, saves them, reconnects if unplugged."""

    def __init__(self, port):
        super().__init__(daemon=True)
        self.want, self.lines, self.commands = port, queue.Queue(), queue.Queue()
        (ROOT / "recordings").mkdir(exist_ok=True)
        name = datetime.datetime.now().strftime("%Y-%m-%d_%H-%M-%S.txt")
        self.path = ROOT / "recordings" / name
        self.start_time = time.time()
        self.file = self.path.open("w", encoding="utf-8", buffering=1)

    def put(self, text):
        t = time.time() - self.start_time
        self.file.write(f"{t:.2f} {text}\n")
        self.lines.put((t, text))

    def find(self):
        if self.want:
            return self.want
        # The alarm board has a CH9102 USB chip, the sender a CP2102.
        return next((p.device for p in list_ports.comports() if p.vid == 0x1A86), None)

    def run(self):
        while True:
            try:
                port = self.find()
                if not port:
                    raise serial.SerialException("alarm board not found")
                link = serial.Serial()
                link.port, link.baudrate, link.timeout = port, 115200, 0.05
                link.dtr = link.rts = False  # don't restart the board
                link.open()
                self.put(f"# connected to {port}")
                buf = b""
                while True:
                    while not self.commands.empty():
                        self.commands.get()
                        link.rts = True
                        time.sleep(0.1)
                        link.rts = False
                    buf += link.read(link.in_waiting or 1)
                    *lines, buf = buf.split(b"\n")
                    for line in lines:
                        self.put(line.decode("utf-8", "replace").strip())
            except (serial.SerialException, OSError) as error:
                self.put(f"# no connection: {error}")
                time.sleep(2)


class Replay(threading.Thread):
    def __init__(self, path):
        super().__init__(daemon=True)
        self.path, self.lines, self.commands = path, queue.Queue(), queue.Queue()
        self.start_time = time.time()

    def put(self, text):
        self.lines.put((time.time() - self.start_time, text))

    def run(self):
        for line in self.path.read_text(encoding="utf-8").splitlines():
            stamp, _, text = line.partition(" ")
            time.sleep(max(0, float(stamp) - (time.time() - self.start_time)))
            self.lines.put((float(stamp), text))
        self.put("# end of recording")


class App:
    def __init__(self, source, title):
        self.source, self.trip = source, trip_level()
        self.signal = collections.deque()    # (time, dBm)
        self.evidence = collections.deque()  # (time, score)
        self.events = collections.deque()    # (time, label, colour)
        self.last_batch, self.status, self.paused = None, "Waiting for data", False
        self.frozen_at, self.mouse = 0, None
        self.root = tk.Tk()
        self.root.title(title)
        self.root.geometry("1000x560")
        self.canvas = tk.Canvas(self.root, bg=BG, highlightthickness=0)
        self.canvas.pack(fill="both", expand=True)
        for key, action in (("m", self.mark), ("r", self.restart), ("p", self.toggle)):
            self.root.bind(key, action)
            self.root.bind(key.upper(), action)  # Caps Lock
        self.canvas.bind("<Button-1>", self.mark)
        self.canvas.bind("<Motion>", lambda e: setattr(self, "mouse", e.x))
        self.canvas.bind("<Leave>", lambda _: setattr(self, "mouse", None))
        self.tick()

    def now(self):
        return time.time() - self.source.start_time

    def mark(self, _):
        self.source.put("# mark")

    def restart(self, _):
        self.source.commands.put("restart")

    def toggle(self, _):
        self.paused, self.frozen_at = not self.paused, self.now()

    def take(self, t, text):
        score = re.search(r"evidence ([\d.]+)", text)
        if score:
            raw = [int(v) for v in re.findall(r"-\d+", text.split("|")[0])]
            begin = self.last_batch if self.last_batch and t - self.last_batch < 1 else t - 0.25
            for i, v in enumerate(raw, 1):
                self.signal.append((begin + (t - begin) * i / len(raw), v))
            self.last_batch = t
            self.evidence.append((t, float(score[1])))
        elif "ALARM" in text:
            self.status = text.strip("* ")
            self.events.append((t, "ALARM", ALERT))
        elif text == "# mark":
            self.events.append((t, "mark", INK))
        elif text.startswith("#") or re.search("Arming|Calib|ARMED|moving|No sender", text):
            self.status = text.lstrip("# ")

    def tick(self):
        while not self.source.lines.empty():
            self.take(*self.source.lines.get())
        end = self.frozen_at if self.paused else self.now()
        if not self.paused:
            for data in (self.signal, self.evidence, self.events):
                while data and data[0][0] < end - WINDOW_S - 1:
                    data.popleft()
        self.draw(end)
        self.root.after(50, self.tick)

    def draw(self, end):
        c = self.canvas
        c.delete("all")
        w, h = c.winfo_width(), c.winfo_height()
        left, right = 60, w - 20
        status = ("PAUSED  -  " if self.paused else "") + self.status
        c.create_text(left, 22, text=status, fill=INK, anchor="w", font=("Segoe UI", 13, "bold"))
        c.create_text(right, 22, text="Click or M = mark    R restart    P pause", fill=MUTED, anchor="e", font=FONT)

        def x(t):
            return right - (end - t) / WINDOW_S * (right - left)

        split = 50 + (h - 80) * 0.55
        values = [v for _, v in self.signal] or [-70]
        low, high = min(min(values), max(values) - 10) - 1, max(values) + 1
        self.panel("Signal strength (dBm)", self.signal, x, 72, split, low, high, left, right, 5)
        self.panel("Something's-there score", self.evidence, x, split + 42, h - 30, 0, 2.05, left, right, 1)

        y = h - 30 - self.trip / 2.05 * (h - 30 - split - 42)
        c.create_line(left, y, right, y, fill=ALERT, dash=(6, 4))
        c.create_text(right, y - 9, text="alarm line", fill=MUTED, anchor="e", font=FONT)
        for t, label, colour in self.events:
            if x(t) >= left:
                c.create_line(x(t), 72, x(t), h - 30, fill=colour, width=2)
                c.create_text(x(t) + 5, 80, text=label, fill=INK, anchor="w", font=FONT)
        for ago in range(0, WINDOW_S + 1, 5):
            c.create_text(x(end - ago), h - 15, text=f"-{ago}s" if ago else "now", fill=MUTED,
                          font=FONT, anchor="e" if ago == 0 else "center")
        self.hover(x, h, left, right)

    def panel(self, title, data, x, top, bottom, low, high, left, right, step):
        c = self.canvas

        def y(v):
            return bottom - (v - low) / (high - low) * (bottom - top)

        c.create_text(left, top - 13, text=title, fill=MUTED, anchor="w", font=FONT)
        tick = -(-low // step) * step
        while tick <= high:
            c.create_line(left, y(tick), right, y(tick), fill=GRID)
            c.create_text(left - 8, y(tick), text=f"{tick:g}", fill=MUTED, anchor="e", font=FONT)
            tick += step
        run = []
        for t, v in [*data, (float("inf"), 0)]:
            if run and t - run[-1][0] > 0.8:  # break the line where data is missing
                if len(run) > 1:
                    c.create_line([p for q in run for p in (x(q[0]), y(q[1]))], fill=LINE, width=2)
                run = []
            if t != float("inf") and x(t) >= left:
                run.append((t, v))

    def hover(self, x, h, left, right):
        if self.mouse is None or not left <= self.mouse <= right or not self.signal or not self.evidence:
            return
        c = self.canvas
        t, v = min(self.signal, key=lambda p: abs(x(p[0]) - self.mouse))
        _, e = min(self.evidence, key=lambda p: abs(p[0] - t))
        c.create_line(x(t), 72, x(t), h - 30, fill=MUTED)
        side = "e" if x(t) > (left + right) / 2 else "w"
        c.create_text(x(t) + (-8 if side == "e" else 8), 100, text=f"{v} dBm, score {e:.2f}",
                      fill=INK, anchor=side, font=FONT)


def main():
    args = argparse.ArgumentParser(description="Live view and recorder for the alarm board")
    args.add_argument("--port", help="serial port, if it can't find the board")
    args.add_argument("--replay", type=pathlib.Path, help="play back a recording")
    args = args.parse_args()
    if args.replay:
        source, title = Replay(args.replay), f"Tripwire replay - {args.replay.name}"
    else:
        source = Board(args.port)
        title = f"Tripwire live - saving to {source.path.name}"
    app = App(source, title)
    source.start()
    app.root.mainloop()


if __name__ == "__main__":
    main()
