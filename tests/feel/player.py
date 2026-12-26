"""A player for a game that runs in real time: moves the pointer and presses
buttons and keys of its display through XTEST, and notes when."""
import time

from Xlib import X, XK, display
from Xlib.ext import xtest


def now():
    """Microseconds of the clock both games' logs use (games.events)."""
    return time.clock_gettime_ns(time.CLOCK_MONOTONIC) // 1000


class Player:
    def __init__(self, name):
        self.display = display.Display(name)
        self.root = self.display.screen().root
        self.done = []
        self.started = now()

    def _send(self, kind, detail, x=0, y=0, note=""):
        self.done.append((now(), note))
        xtest.fake_input(self.display, kind, detail, x=x, y=y)
        self.display.sync()

    def focus(self):
        """Without a window manager nobody gives the game's window the keys."""
        for window in reversed(self.root.query_tree().children):
            attributes = window.get_attributes()
            geometry = window.get_geometry()
            if attributes.map_state == X.IsViewable and geometry.width >= 800:
                window.set_input_focus(X.RevertToPointerRoot, X.CurrentTime)
                self.display.sync()
                return True
        return False

    def wait(self, seconds):
        time.sleep(seconds)

    def move(self, x, y):
        self._send(X.MotionNotify, 0, x, y, "move %d %d" % (x, y))

    def press(self, x, y, right=False):
        self.move(x, y)
        time.sleep(0.05)
        self._send(X.ButtonPress, 3 if right else 1, note="%s-down %d %d" % ("right" if right else "left", x, y))

    def release(self, right=False):
        self._send(X.ButtonRelease, 3 if right else 1, note="right-up" if right else "left-up")

    def click(self, x, y, hold=0.12):
        self.press(x, y)
        time.sleep(hold)
        self.release()

    def code(self, name):
        name = name if len(name) > 1 else name.lower()
        return self.display.keysym_to_keycode(XK.string_to_keysym(name))

    def key(self, name, hold=0.06):
        code = self.code(name)
        self._send(X.KeyPress, code, note="key-down " + name)
        time.sleep(hold)
        self._send(X.KeyRelease, code, note="key-up " + name)

    def play(self, path, note=lambda name: None):
        """The actions of a replay file in real time; its shots are places
        in the script, which note hears of. Waits of a second are longer."""
        time_due = now()
        for line in open(path):
            words = line.split("#")[0].split()
            if len(words) < 2:
                continue
            delay = int(words[0])
            # Loading takes no time on the virtual clock the scenes are
            # written for.
            if delay >= 1000:
                delay += 1500 if delay < 5000 else 4000
            time_due = (time_due if words[0][0] == "+" else self.started) + delay * 1000
            time.sleep(max(0, time_due - now()) / 1e6)
            verb, rest = words[1], words[2:]
            if verb == "click":
                self.click(int(rest[0]), int(rest[1]), 0.06)
            elif verb == "move":
                self.move(int(rest[0]), int(rest[1]))
            elif verb in ("right-down", "right-up"):
                if verb == "right-down":
                    self.press(int(rest[0]), int(rest[1]), right=True)
                else:
                    self.release(right=True)
            elif verb == "key":
                self.key(" ".join(rest), 0.02)
            elif verb in ("key-down", "key-up"):
                self._send(X.KeyPress if verb == "key-down" else X.KeyRelease,
                           self.code(rest[0]), note=verb + " " + rest[0])
            elif verb == "shot":
                note(rest[0])
            elif verb == "exit":
                return
            else:
                raise ValueError("%s: no real-time %s" % (path, verb))

    def picture(self, path):
        from PIL import Image
        image = self.root.get_image(0, 0, 800, 600, X.ZPixmap, 0xffffffff)
        Image.frombytes("RGB", (800, 600), image.data, "raw", "BGRX").save(path)

    def close(self):
        self.display.close()
