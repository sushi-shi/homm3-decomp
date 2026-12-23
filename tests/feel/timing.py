"""The real-time comparison: a player's clicks and keys through the window
system, and what the log of each game says about when the picture changed
and the sound was heard.

The original's copy to the screen is what the player sees; the port's is
seen when the next frame went to the window ("shown"). Times are in
milliseconds."""
import bisect
import json
import os
import statistics

import games
import pictures
import player


def spread(values):
    """(count, median, 5th and 95th percentile, longest)."""
    values = sorted(values)
    at = lambda share: values[min(len(values) - 1, int(share * len(values)))]
    return len(values), statistics.median(values), at(0.05), at(0.95), values[-1]


class Log:
    def __init__(self, run, done, port):
        self.events = games.events(run.log)
        self.times = [event[0] for event in self.events]
        self.done, self.port = done, port
        self.shown = [event[0] for event in self.events if event[2] == "shown"]
        self.draws = [(event[0], tuple(map(int, event[3][:4]))) for event in self.events
                      if event[2] == "draw"]
        self.draw_times = [draw[0] for draw in self.draws]

    def visible(self, time):
        """When a copy made at this time was on the window; None if never."""
        if not self.port:
            return time
        at = bisect.bisect_left(self.shown, time)
        return self.shown[at] if at < len(self.shown) else None

    def after(self, time, name, limit=1000):
        for event in self.events[bisect.bisect_left(self.times, time):]:
            if event[0] > time + limit * 1000:
                return None
            if event[2] == name or name.startswith(event[2] + " ") \
                    and " ".join([event[2]] + event[3]).startswith(name):
                return event
        return None

    def drawn(self, time, wanted, limit=1000):
        for at, rect in self.draws[bisect.bisect_left(self.draw_times, time):]:
            if at > time + limit * 1000:
                return None
            if wanted(*rect):
                return at
        return None


def button(x, y):
    """A copy of a widget under the pointer: larger than the pointer itself,
    smaller than a window."""
    return lambda l, t, r, b: l <= x < r and t <= y < b and 24 < r - l < 300 and 24 < b - t < 300


def window(x, y):
    """A copy that covers the pointer and is no pointer, button or map."""
    return lambda l, t, r, b: l <= x < r and t <= y < b and r - l > 90 and b - t > 60 \
        and (r - l, b - t) != (608, 544)


def pointer(x, y):
    return lambda l, t, r, b: l <= x < r and t <= y < b and r - l < 60 and b - t < 60


class Session:
    """Measures: name -> list of milliseconds."""

    def __init__(self):
        self.values = {}

    def add(self, name, start, end):
        if start is not None and end is not None:
            self.values.setdefault(name, []).append((end - start) / 1000)
        else:
            self.values.setdefault("missed: " + name, []).append(0)


def play(game, port, saves, script, settings=None, name="timing", arguments=("/i0",), extra=None):
    save = pictures.saved_game("START", port, saves)
    with games.Display() as display:
        run = game.start(name, display.name, settings=settings, saves=[save],
                         arguments=arguments, extra=extra)
        hand = player.Player(display.name)
        deadline = player.now() + 30_000_000
        while not (run.log.exists() and b" draw " in run.log.read_bytes()):
            hand.wait(0.2)
            if player.now() > deadline:
                raise games.Failure("the %s draws nothing" % game.name)
        hand.wait(3)
        hand.focus()
        marks = script(hand)
        hand.wait(0.6)
        done = hand.done
        hand.close()
        run.stop()
    return Log(run, done, game.name == "port"), marks


def load(hand):
    hand.click(640, 180)
    hand.wait(1)
    hand.click(640, 75)
    hand.wait(2)
    hand.click(480, 550)
    hand.wait(4)


def answer(session, log, marks):
    """Fills in the measures of a script's marks: (measure, kind, x, y,
    number of the first player's action)."""
    for measure, kind, x, y, first in marks:
        time = log.done[first][0]
        if kind == "press":
            down = [entry for entry in log.done[first:first + 3] if "-down" in entry[1]][0][0]
            up = [entry for entry in log.done[first:first + 4] if "-up" in entry[1]][0][0]
            drawn = log.drawn(down, button(x, y), 90)
            session.add(measure + ": press to picture", down, drawn and log.visible(drawn))
            drawn = log.drawn(up, button(x, y), 90)
            session.add(measure + ": release to picture", up, drawn and log.visible(drawn))
            sound = log.after(down, "sound", 90)
            session.add(measure + ": press to sound started", down, sound and sound[0])
        elif kind == "popup":
            down = [entry for entry in log.done[first:first + 3] if "-down" in entry[1]][0][0]
            drawn = log.drawn(down, window(x, y), 400)
            session.add(measure, down, drawn and log.visible(drawn))
        elif kind == "move":
            drawn = log.drawn(time, pointer(x, y), 200)
            session.add(measure, time, drawn and log.visible(drawn))
        elif kind == "window":
            drawn = log.drawn(time, window(400, 300), 1500)
            session.add(measure, time, drawn and log.visible(drawn))
    # Every sound's start against the moment it is heard.
    # Every copy against the moment it is seen.
    if log.port:
        for time in log.draw_times:
            session.add("copy to window", time, log.visible(time))
    return session


def desk(hand):
    """Input to picture and sound: menu, map, town and fight."""
    marks = []

    def mark(measure, kind, x, y):
        marks.append((measure, kind, x, y, len(hand.done)))

    for _ in range(6):
        mark("menu button", "press", 640, 75)
        hand.click(640, 75)
        hand.wait(0.9)
        mark("menu button", "press", 640, 560)
        hand.click(640, 560)
        hand.wait(0.9)
    for step in range(12):
        x, y = 200 + 37 * step % 300, 200 + 53 * step % 200
        mark("pointer in the menu", "move", x, y)
        hand.move(x, y)
        hand.wait(0.173)
    load(hand)
    for step in range(16):
        x, y = 150 + 37 * step % 300, 150 + 53 * step % 200
        mark("pointer on the map", "move", x, y)
        hand.move(x, y)
        hand.wait(0.173)
    for step in range(6):
        x, y = 150 + 60 * step, 180 + 40 * step
        mark("right-click popup on the map", "popup", x, y)
        hand.press(x, y, right=True)
        hand.wait(0.35)
        hand.release(right=True)
        hand.wait(0.35)
    for _ in range(5):
        mark("K opens the kingdom overview", "window", 0, 0)
        hand.key("k")
        hand.wait(1.2)
        hand.key("Escape")
        hand.wait(0.8)
    # The town: its picture, a building's window and the exit button.
    hand.click(775, 215)
    hand.wait(0.7)
    for _ in range(4):
        hand.click(775, 215)
        hand.wait(1.5)
        mark("town exit button", "press", 772, 578)
        hand.click(772, 578)
        hand.wait(1.2)
    # The fight with the peasants.
    hand.click(640, 215)
    hand.wait(0.7)
    hand.click(232, 372)
    hand.wait(1)
    hand.click(232, 372)
    hand.wait(4)
    hand.key("Return")
    hand.wait(5)
    for step in range(10):
        x, y = 300 + 37 * step % 300, 250 + 53 * step % 200
        mark("pointer in the fight", "move", x, y)
        hand.move(x, y)
        hand.wait(0.173)
    for _ in range(4):
        mark("fight button", "press", 20, 575)
        hand.click(20, 575)
        hand.wait(1)
        hand.key("Escape")
        hand.wait(0.7)
    return marks
