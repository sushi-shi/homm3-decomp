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

    def key(self, name, hold=0.06):
        code = self.display.keysym_to_keycode(XK.string_to_keysym(name))
        self._send(X.KeyPress, code, note="key-down " + name)
        time.sleep(hold)
        self._send(X.KeyRelease, code, note="key-up " + name)

    def close(self):
        self.display.close()
