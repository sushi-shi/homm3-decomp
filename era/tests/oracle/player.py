"""One private prompt from the oracle game and the choice that answers it.

Only the preview window uses Tk. The two unattended players use the same
protocol. No host input is read outside the controls of this window.
"""
from dataclasses import dataclass
import hashlib
import json
import os
import re
import stat
import time

from oracle import Problem
import pictures

# The numeric replies in original/record_play.h.
STOP, PRESS, BACK, NEXT_DAY, COMPUTERS, PAN, CHOOSE, HELP, TEST_BATTLE = range(9)
SHIFT, CONTROL, ALT, RIGHT = 1, 4, 32, 512
KEYS = SHIFT | CONTROL | ALT | RIGHT
SCREENS = ("map", "town", "window", "battle")


def contents(path, limit):
    """The sandbox writes here. Read only a bounded regular file of its own."""
    fd = os.open(path, os.O_RDONLY | os.O_NONBLOCK | os.O_NOFOLLOW)
    with os.fdopen(fd, "rb") as stream:
        if not stat.S_ISREG(os.fstat(fd).st_mode):
            raise Problem(f"unexpected file {path.name}")
        data = stream.read(limit + 1)
    if len(data) > limit:
        raise Problem(f"oversized {path.name}")
    return data


def unescape(text):
    """Inverse of field() in original/oracle.c, for display only."""
    escapes = {"n": "\n", "t": "\t", "\\": "\\"}
    return re.sub(r"\\(x[0-9a-f]{2}|[nt\\])",
                  lambda m: chr(int(m[1][1:], 16)) if m[1][0] == "x" else escapes[m[1]], text)


@dataclass
class Prompt:
    number: int
    kind: str
    marks: int
    title: str
    labels: list
    preview: bytes

    @classmethod
    def read(cls, work, number):
        lines = contents(work / "prompt.txt", 256 * 1024).decode("cp1251", "replace").split("\n")
        fields = lines[0].split("\t")
        if len(fields) != 5 or fields[0] != str(number) or lines[-1]:
            raise Problem(f"invalid or out-of-order prompt {number}")
        _, kind, count, marks, title = fields
        labels = lines[1:-1]
        sizes = {**dict.fromkeys(SCREENS, [0]), "message": [1], "view": [1],
                 "question": range(1, 10), "radio": range(1, 13), "checks": range(1, 13)}
        if (len(labels) not in sizes.get(kind, ()) or count != str(len(labels))
                or not re.fullmatch(r"[0-9]{1,4}", marks) or int(marks) >= 1 << len(labels)):
            raise Problem(f"invalid choices in prompt {number}")
        size = pictures.ROW * pictures.HEIGHT
        preview = contents(work / "preview.raw", size)
        if len(preview) != size:
            raise Problem(f"short picture at prompt {number}")
        return cls(number, kind, int(marks), unescape(title), list(map(unescape, labels)), preview)

    def identity(self):
        message = json.dumps([self.title, self.labels, self.marks]).encode()
        return dict(number=self.number, kind=self.kind, dialog=hashlib.sha256(message).hexdigest(),
                    screen=hashlib.sha256(self.preview).hexdigest())

    def reply(self, choice):
        """Validate even saved input. Only numbers in the game's vocabulary pass."""
        if isinstance(choice, (list, tuple)) and len(choice) == 4 and all(type(n) is int for n in choice):
            action, x, y, keys = choice
            if (action == PRESS and self.kind in SCREENS or action == PAN and self.kind == "map"):
                if not keys & ~KEYS and 0 <= x < pictures.WIDTH and 0 <= y < pictures.HEIGHT:
                    return choice
            elif action == CHOOSE and self.labels and not (y or keys):
                end = 1 << len(self.labels) if self.kind == "checks" else len(self.labels)
                if 0 <= x < end:
                    return choice
            elif not (x or y or keys):
                if (action == BACK and self.kind in ("town", "window", "battle")
                        or action in (STOP, NEXT_DAY, COMPUTERS, HELP, TEST_BATTLE) and self.kind == "map"):
                    return choice
        raise Problem(f"invalid choice for {self.kind} at prompt {self.number}")


def smoke(battle=False):
    """Follow a route on field or defend once in a test skirmish."""
    route = [(PRESS, 336, 272, 0), (PRESS, 336, 272, 0), (PRESS, 304, 272, RIGHT), (NEXT_DAY, 0, 0, 0)]
    path = iter([(TEST_BATTLE, 0, 0, 0)] if battle else route)
    aim = iter([(PRESS, 770, 578, 0)] if battle else [])

    def choose(prompt, game):
        if prompt.number > 48:
            raise Problem("the smoke player cannot get back to the map")
        if prompt.kind == "map":
            return next(path, (STOP, 0, 0, 0))
        if prompt.kind == "battle":
            return next(aim, (BACK, 0, 0, 0))
        if prompt.kind in SCREENS:
            return BACK, 0, 0, 0
        return CHOOSE, prompt.marks if prompt.kind == "checks" else 0, 0, 0
    return choose


def screen_change(original, expected, preview):
    """Some prompts have no saved picture. Match by content, never by
    prompt number, since a move can also contain unprompted pictures."""
    if (original is None or original.is_symlink() or not isinstance(expected, str)
            or not re.fullmatch(r"[a-f0-9]{64}", expected)):
        return ""
    for path in sorted(original.glob("move-*.pic")):
        if (not re.fullmatch(r"move-[0-9]+\.[0-9]+\.pic", path.name)
                or path.is_symlink() or not path.is_file()):
            continue
        try:
            previous = pictures.read(path)
        except pictures.InvalidPicture:
            continue
        if hashlib.sha256(previous).hexdigest() == expected:
            boxes, count, _, _ = pictures.differing(previous, preview, exact=True)
            x, y, width, height = pictures.around(boxes, margin=0)
            return (f"\n  {count} changed pixels at {x},{y} {width}x{height}"
                    f" between recording/original/{path.name} and live/preview.raw")
    return ""


def replay(inputs, original=None):
    """Never click the same position in a different window or a different game."""
    saved = iter(inputs)

    def choose(prompt, game):
        entry = next(saved, None)
        if not isinstance(entry, dict):
            raise Problem(f"the original asked for unexpected input at prompt {prompt.number}")
        for key, value in prompt.identity().items():
            if entry.get(key) != value:
                detail = screen_change(original, entry.get(key), prompt.preview) if key == "screen" else ""
                raise Problem(f"the original changed at prompt {prompt.number} ({prompt.kind}, {key}){detail}")
        choice = prompt.reply(entry.get("choice"))
        if choice[0] == STOP and next(saved, None) is not None:
            raise Problem("unused input after the recorded stop")
        return choice
    return choose


def drive(work, inputs, choose, game):
    """prompt.txt is published last, reply.txt only after logging the choice."""
    with inputs.open("x", encoding="ascii") as output:
        number = 1
        while not game.done():
            try:
                prompt = Prompt.read(work, number)
            except FileNotFoundError as e:
                if e.filename != str(work / "prompt.txt"):
                    raise
                if isinstance(choose, Window):
                    choose.update()
                time.sleep(0.04)
                continue
            choice = prompt.reply(choose(prompt, game))
            print(json.dumps({**prompt.identity(), "choice": choice}), file=output, flush=True)
            (work / "prompt.txt").unlink()
            pending = work / "reply.tmp"
            with pending.open("x", encoding="ascii") as reply:
                print(number, *choice, file=reply)
            pending.replace(work / "reply.txt")
            if choice[0] == STOP:
                return
            number += 1
    game.result()
    raise Problem("the game stopped before the player's final choice")


class Window:
    """Controls for the 800 x 600 game image. Text entry is deliberately absent."""
    def __init__(self):
        try:
            import tkinter as tk
            from tkinter import ttk
        except ImportError as e:
            raise Problem("interactive play needs Python with tkinter (see record.md)") from e
        self.tk, self.ttk = tk, ttk
        try:
            self.root = tk.Tk()
        except tk.TclError as e:
            raise Problem(f"cannot open the test player's window: {e}") from e
        self.root.title("ERA oracle | Private test game")
        self.root.resizable(False, False)
        self.root.protocol("WM_DELETE_WINDOW", self.stop)
        self.canvas = tk.Canvas(self.root, width=pictures.WIDTH, height=pictures.HEIGHT,
                                highlightthickness=0, borderwidth=0, background="#13161b")
        self.canvas.grid(row=0, column=0)
        self.canvas.bind("<Button-1>", self.click)
        self.canvas.bind("<Button-2>", self.click)
        self.canvas.bind("<Button-3>", self.click)
        self.picture = self.canvas.create_image(0, 0, anchor="nw")
        self.controls = ttk.Frame(self.root, width=290, height=pictures.HEIGHT, padding=12)
        self.controls.grid(row=0, column=1, sticky="nsew")
        self.controls.pack_propagate(False)
        self.prompt = self.choice = None
        self.cancel = False
        self.waiting("Starting the test game…")

    def update(self):
        self.root.update()
        if self.cancel:
            raise Problem("cancelled during a move")

    def waiting(self, text):
        for item in self.controls.winfo_children():
            item.destroy()
        self.ttk.Label(self.controls, text=text).pack(anchor="w")

    def stop(self):
        if self.prompt and self.prompt.kind == "map":
            self.answer(STOP)
        else:
            self.cancel = True

    def answer(self, action, x=0, y=0, keys=0):
        if self.choice is None:
            self.choice = action, x, y, keys

    def click(self, event):
        if self.prompt is None or self.prompt.kind not in SCREENS:
            return
        if not (0 <= event.x < pictures.WIDTH and 0 <= event.y < pictures.HEIGHT):
            return
        if event.num == 2:
            if self.prompt.kind == "map":
                self.answer(PAN, event.x, event.y)
            return
        keys = (event.state & (SHIFT | CONTROL)) | (ALT if event.state & 8 else 0)
        self.answer(PRESS, event.x, event.y, keys | (RIGHT if event.num == 3 else 0))

    def button(self, text, command):
        self.ttk.Button(self.controls, text=text, command=command).pack(fill="x", pady=3)

    def choices(self, prompt):
        # A long ERM question and its rows scroll independently of the picture.
        tk, ttk = self.tk, self.ttk
        area = ttk.Frame(self.controls)
        area.pack(fill="both", expand=True)
        bar = ttk.Scrollbar(area)
        page = tk.Canvas(area, width=235, highlightthickness=0, yscrollcommand=bar.set)
        bar.config(command=page.yview)
        bar.pack(side="right", fill="y")
        page.pack(side="left", fill="both", expand=True)
        rows = ttk.Frame(page, padding=3)
        page.create_window(0, 0, window=rows, anchor="nw", width=230)
        rows.bind("<Configure>", lambda _: page.configure(scrollregion=page.bbox("all")))
        ttk.Label(rows, text=prompt.title, wraplength=216).pack(anchor="w", pady=6)
        selected = []
        for i, label in enumerate(prompt.labels):
            if prompt.kind == "checks":
                value = tk.IntVar(value=prompt.marks >> i & 1)
                selected.append(value)
                tk.Checkbutton(rows, text=label, variable=value, wraplength=192, justify="left").pack(anchor="w")
            else:
                tk.Button(rows, text=label, wraplength=202, command=lambda n=i: self.answer(CHOOSE, n)).pack(
                    fill="x", pady=3)
        if selected:
            self.button("OK", lambda: self.answer(CHOOSE, sum(v.get() << i for i, v in enumerate(selected))))

    def __call__(self, prompt, game):
        self.prompt, self.choice = prompt, None
        self.photo = self.tk.PhotoImage(data=b"P6\n800 600\n255\n" + pictures.colors(prompt.preview), format="PPM")
        self.canvas.itemconfigure(self.picture, image=self.photo)
        self.waiting(f"{prompt.number}   {prompt.kind.capitalize()}")
        if prompt.kind == "map":
            self.ttk.Label(self.controls, text="\nLeft click to act. Right click to inspect. "
                           "Middle click to center the map.\n\nShift, Ctrl and Alt modify clicks.\n",
                           wraplength=241).pack(anchor="w")
            self.button("End turn with computers", lambda: self.answer(COMPUTERS))
            self.button("Next day without computers", lambda: self.answer(NEXT_DAY))
            self.button("Help", lambda: self.answer(HELP))
            self.button("Finish recording", self.stop)
        elif prompt.kind == "battle":
            self.button("Finish battle automatically", lambda: self.answer(BACK))
        elif prompt.kind in SCREENS:
            self.button("Back", lambda: self.answer(BACK))
        else:
            self.choices(prompt)
        while self.choice is None and not game.done():
            self.update()
            time.sleep(0.025)
        self.prompt = None
        self.waiting("Waiting for the game…")
        self.update()
        return self.choice
