"""The real-time comparison: a player's clicks and keys through the window
system (player.py), and what each game's log says about when the picture
changed and the sound was heard. The schedule comparison shows that both
games do the same at the same time of their own clock; this one shows what
the computer around them adds.

    original   press -> message -> copy to the screen (seen at once)
                                -> AIL_start_sample -> Miles' mixer -> device
    port       press -> SDL event -> message -> copy -> frame ("shown")
                                             -> voice -> mixer -> device

All times are in milliseconds. "Heard" is when the device begins with the
sound's first audible sample, as each game's mixer hands it over; what
the sound card or the monitor add is the same for both and not measured."""
import bisect
import datetime
import json
import os
import pathlib
import random
import shutil
import statistics

import games
import player
import scene

HERE = pathlib.Path(__file__).resolve().parent
REFERENCE = HERE / "reference.json"

# A difference below this is none: a 100 Hz screen shows a picture this
# much later or sooner by chance.
LEAST = 10.0
HOURGLASS = 50.0
STALLS = (50, 200, 1000, 5000)
# Without music, since a sound is heard as the end of a silence.
QUIET = {"Music Volume": 0}


def spread(values):
    values = sorted(values)

    def at(share):
        return values[min(len(values) - 1, int(share * len(values)))]
    return {"count": len(values), "median": statistics.median(values), "p5": at(0.05),
            "p95": at(0.95), "p99": at(0.99), "longest": values[-1]}


class Log:
    def __init__(self, run, port):
        self.events = games.events(run.log)
        self.times = [event[0] for event in self.events]
        self.port = port
        self.path = run.log
        self.shown = [event[0] for event in self.events if event[2] == "shown"]
        self.draws = [(event[0], tuple(map(int, event[3][:4]))) for event in self.events
                      if event[2] == "draw" and event[3][:4] != ["0", "0", "4", "4"]]
        self.draw_times = [draw[0] for draw in self.draws]
        self.sounds = [event[0] for event in self.events if event[2] == "sound"]
        self.heard = sorted(int(event[3][0]) for event in self.events if event[2] == "heard")
        self.movies = []
        for event in self.events:
            if event[2] == "movie":
                self.movies.append([event[0], None])
            elif event[2] == "movie-end" and self.movies:
                self.movies[-1][1] = event[0]
        self.stalls = [(event[0], int(event[3][0])) for event in self.events if event[2] == "stall"]

    def visible(self, time):
        """When a copy made at this time was on the window; None if never."""
        if time is None or not self.port:
            return time
        return self.first(self.shown, time)

    @staticmethod
    def first(times, start, limit=10000):
        at = bisect.bisect_left(times, start)
        return times[at] if at < len(times) and times[at] <= start + limit * 1000 else None

    def ends(self, start):
        """When the sound started at this time ended."""
        slot = next(event[3][0] for event in self.events if event[0] == start and event[2] == "sound")
        return next((event[0] for event in self.events
                     if event[0] > start and event[2] == "sound-end" and event[3][0] == slot), None)

    def drawn(self, time, wanted, limit):
        for at, rect in self.draws[bisect.bisect_left(self.draw_times, time):]:
            if at > time + limit * 1000:
                return None
            if wanted(*rect):
                return at
        return None

    def frames(self, start, end):
        """When the player saw a new picture: copies less than 3 ms apart
        make one."""
        times = self.shown if self.port else self.draw_times
        result = []
        for time in times[bisect.bisect_left(times, start):bisect.bisect_right(times, end)]:
            if not result or time - result[-1] > 3000:
                result.append(time)
        return result


# What a copy must cover, given the pointer's place: the pointer is at most
# 40 pixels large, a button more; a window is larger than a button and is
# not the map.
def pointer(x, y):
    return lambda l, t, r, b: l <= x < r and t <= y < b and r - l < 60 and b - t < 60


def button(x, y):
    return lambda l, t, r, b: l <= x < r and t <= y < b and 24 < r - l < 300 and 24 < b - t < 300


def window(x, y):
    return lambda l, t, r, b: l <= x < r and t <= y < b and r - l > 90 and b - t > 60 \
        and (r - l, b - t) != (608, 544)


class Session:
    """A player at one game. Marks are (measure, kind, x, y, time)."""

    def __init__(self, hand):
        self.hand = hand
        self.marks = []
        self.places = {}

    def mark(self, measure, kind, x=400, y=300):
        self.marks.append((measure, kind, x, y, player.now()))

    def place(self, name):
        self.places[name] = player.now()

    def press(self, measure, x, y, wait):
        self.hand.move(x, y)
        self.hand.wait(0.15)
        self.mark(measure + ", press", "press", x, y)
        self.hand.press(x, y)
        self.hand.wait(0.12)
        self.mark(measure + ", release", "release", x, y)
        self.hand.release()
        self.hand.wait(wait)

    def points(self, measure, count):
        for step in range(count):
            x, y = 150 + 37 * step % 300, 150 + 53 * step % 200
            self.mark(measure, "move", x, y)
            self.hand.move(x, y)
            self.hand.wait(0.173)

    def key(self, measure, name, back, wait=1.0):
        self.mark(measure, "window")
        self.hand.key(name)
        self.hand.wait(wait)
        self.hand.key(back)
        self.hand.wait(wait)


def load(hand):
    """The saved game START from the main menu."""
    hand.click(640, 180)
    hand.wait(1.2)
    hand.click(640, 75)
    hand.wait(2)
    hand.click(480, 550)
    hand.wait(5)


def desk(session):
    """Every kind of input, on every kind of screen."""
    hand = session.hand
    for _ in range(4):
        session.press("menu button", 640, 75, 0.9)
        session.press("menu button", 640, 560, 0.9)
    session.points("pointer in the menu", 12)
    load(hand)
    session.points("pointer on the map", 16)
    for step in range(6):
        x, y = 150 + 60 * step, 180 + 40 * step
        hand.move(x, y)
        hand.wait(0.3)
        session.mark("right-click popup", "window", x, y)
        hand.press(x, y, right=True)
        hand.wait(0.35)
        hand.release(right=True)
        hand.wait(0.35)
    for _ in range(4):
        session.press("map button", 726, 214, 0.8)
    for _ in range(3):
        session.key("key O, options", "o", "Escape")
        session.key("key C, spell book", "c", "Escape")
    hand.click(775, 215)
    hand.wait(0.7)
    for _ in range(4):
        session.mark("town opens", "window")
        hand.click(775, 215)
        hand.wait(1.5)
        session.points("pointer in a town", 4)
        session.press("town button", 767, 558, 1.0)


def motion(session):
    """The scene speeds.replay: a walk, a fight, scrolling, the others' turn."""
    session.hand.started = player.now()
    session.hand.play(HERE / "scenes" / "speeds.replay", session.place)


def patience(minutes):
    """Clicks at the same buttons for so long; the stalls come from outside."""
    def script(session):
        load(session.hand)
        end = player.now() + minutes * 60_000_000
        chance = random.Random(3)
        while player.now() < end:
            session.press("click", 726, 214, 0.35 + chance.random() * 0.4)
            session.points("pointer", 2)
    return script


def followed(log, session):
    """Whether the walk, the spell and the fight of the scene took place. An
    input that came too early or was lost makes the rest another scene."""
    places = session.places
    turned = any(end and places["02-book"] <= start <= places["03-page"]
                 for start, end in log.movies)
    cast = places["04-cast"]
    return turned and sum(cast - 5.4e6 <= sound <= cast + 28e6 for sound in log.sounds) > 5


def play(game, port, saves, script, name, settings=None, extra=None, stalls=()):
    save = scene.saved_game("START", port, saves)
    extra = dict(extra or {})
    if stalls:
        extra["HOMM3_FEEL_STALLS" if game.name == "port" else "FEEL_STALLS"] = \
            " ".join("%d:%d" % stall for stall in stalls)
    with games.Display() as display:
        run = game.start(name, display.name, settings=settings, saves=[save], arguments=("/i0",),
                         extra=extra)
        hand = player.Player(display.name)
        deadline = player.now() + 60_000_000
        while not (run.log.exists() and b" draw " in run.log.read_bytes()):
            hand.wait(0.2)
            if player.now() > deadline:
                run.stop()
                raise games.Failure("the %s draws nothing, see %s" % (game.name, run.folder))
        hand.wait(3)
        hand.focus()
        session = Session(hand)
        try:
            script(session)
            hand.wait(1)
        finally:
            hand.close()
            run.stop()
    log = Log(run, game.name == "port")
    if not log.draws or log.draws[-1][0] < player.now() - 30_000_000 - sum(s[1] for s in stalls):
        raise games.Failure("the %s stopped before its end, see %s" % (game.name, run.folder))
    return log, session


def answers(log, session):
    """Yields (measure, start, delay or None) for the marks of a session."""
    parts = {"press": "-down", "release": "-up", "move": "move", "window": "-down"}
    for measure, kind, x, y, time in session.marks:
        start = next(when for when, note in session.hand.done
                     if when >= time and parts[kind] in note)
        wanted, limit = {"press": (button(x, y), 110), "release": (button(x, y), 110),
                         "move": (pointer(x, y), 150), "window": (window(x, y), 900)}[kind]
        seen = log.visible(log.drawn(start, wanted, limit))
        yield measure + " to picture", start, seen and (seen - start) / 1000
        if kind == "press":
            sound = log.first(log.sounds, start, 110)
            heard = sound and log.first(log.heard, sound, 200)
            yield measure + " to sound started", start, sound and (sound - start) / 1000
            # On the map and in a town other sounds play all the time.
            if "menu" in measure:
                yield measure + " to sound heard", start, heard and (heard - start) / 1000


def sound_delays(log):
    """From the start of each sound that breaks a silence until it is heard."""
    for heard in log.heard:
        at = bisect.bisect_right(log.sounds, heard) - 1
        if at >= 0 and heard - log.sounds[at] < 200000 \
                and (at == 0 or log.sounds[at] - log.sounds[at - 1] > 200000):
            yield (heard - log.sounds[at]) / 1000


def collect(values, log, session):
    def add(name, value):
        values.setdefault(name, []).append(value)
    for measure, _, delay in answers(log, session):
        add(measure if delay is not None else "not seen: " + measure, delay or 0)
    for delay in sound_delays(log):
        add("sound started to heard", delay)
    places = session.places
    if "05-fought" in places:
        phases = {"walking": ("01", -9.2, 0), "fighting": ("04-cast", -5.4, 28),
                  "scrolling": ("06-map", 0.1, 11.9)}
        for name, (place, start, end) in phases.items():
            begin, stop = (int(places[place] + offset * 1e6) for offset in (start, end))
            frames = log.frames(begin, stop)
            for before, after in zip(frames, frames[1:]):
                add("picture interval, " + name, (after - before) / 1000)
            for sound in log.sounds:
                if begin <= sound <= stop and name != "scrolling" and frames:
                    near = min(frames, key=lambda frame: abs(frame - sound))
                    if abs(near - sound) < 60000:
                        add("sound to its picture, " + name, (near - sound) / 1000)
        # The footsteps play from the walk's first step to its last.
        begin = int(places["01"] - 9.2e6)
        steps = next(sound for sound in log.sounds if sound >= begin)
        walked = log.frames(steps, places["01"])
        over = log.ends(steps)
        if over:
            add("walk's sound, start to end", (over - steps) / 1000)
            add("footsteps' end to the last step's picture",
                (min(walked, key=lambda frame: abs(frame - over)) - over) / 1000)
        for opened, closed in log.movies:
            if closed and places["02-book"] <= opened <= places["03-page"]:
                add("spell book's page turn, start to end", (closed - opened) / 1000)
        end_turn = places["08-keys"] + 3_200_000
        frames = log.frames(end_turn, places["09-next-day"])
        add("others' turn, longest still picture",
            max(b - a for a, b in zip(frames, frames[1:])) / 1000)
        # The game's own clock against the wall's over the whole session.
        first, last = log.events[len(log.events) // 10], log.events[-1]
        add("game's clock, ms lost per minute",
            ((last[0] - first[0]) / 1000 - (last[1] - first[1])) / ((last[0] - first[0]) / 6e7))


def verdict(name, original, port):
    """What the difference of the medians means. The original's own spread is
    the tolerance: a player of the original met every delay within it."""
    difference = port["median"] - original["median"]
    allowed = max(LEAST, original["p95"] - original["median"], original["median"] - original["p5"])
    if "still picture" in name:
        # The game waits for the end of a sound; how many pictures of the
        # hourglass it draws before depends on how soon the players finish.
        allowed = max(allowed, HOURGLASS)
    if "interval" in name:
        allowed = LEAST
        if port["p99"] - original["p99"] > max(2 * LEAST, original["longest"] - original["p99"]):
            return difference, "UNEVEN"
    if abs(difference) <= allowed:
        return difference, "same"
    if difference < 0 and "interval" not in name and "clock" not in name:
        return difference, "sooner"
    return difference, "DIFFERENT"


def show(original, port, silent):
    def cell(stats):
        return "%7.1f %6.1f-%-6.1f %4d" % (stats["median"], stats["p5"], stats["p95"],
                                           stats["count"]) if stats else "%26s" % "-"
    bad = 0
    print("%-46s %-26s   %-26s %8s  %-10s %s" % (
        "measure (ms)", "original: median 5-95%  n", "port: median 5-95%  n", "differs",
        "verdict", "port, not recording"))
    for name in sorted(set(original) | set(port)):
        left, right = original.get(name), port.get(name)
        if left and right and not name.startswith("not seen"):
            difference, word = verdict(name, left, right)
        else:
            difference, word = float("nan"), "" if name.startswith("not seen") else "one only"
        bad += word.isupper()
        print("%-46s %s   %s %8.1f  %-10s %s" % (name, cell(left), cell(right), difference, word,
                                                 cell(silent.get(name)) if silent else ""))
    return bad


def run(original, port, saves, rounds, save_reference):
    """Interleaved rounds of both games; without the original, the port
    against the figures of reference.json."""
    recorded = {"original": {}, "port": {}, "off": {}}
    loads = [os.getloadavg()[0]]
    strays = {}
    subjects = ([("original", original, {})] if original else []) \
        + [("port", port, {}), ("off", port, {"HOMM3_INPUT_RECORD": "off"})]
    for number in range(rounds):
        for name, script in (("desk", desk), ("motion", motion)):
            for subject, game, extra in subjects:
                for attempt in range(3):
                    log, session = play(game, port, saves, script,
                                        "timing-%s-%s" % (name, subject),
                                        settings=QUIET, extra=extra)
                    if script is not motion or followed(log, session):
                        break
                    kept = saves / ("off-script-%d-%s-%d.txt" % (number + 1, subject, attempt))
                    shutil.copy(log.path, kept)
                    print("round %d: the %s left the script, see %s" % (number + 1, subject, kept),
                          flush=True)
                    strays[subject] = strays.get(subject, 0) + 1
                collect(recorded[subject], log, session)
                loads.append(os.getloadavg()[0])
                print("round %d, %s, %s: load %.0f" % (number + 1, name, subject, loads[-1]),
                      flush=True)
    results = {name: {measure: spread(values) for measure, values in measures.items()}
               for name, measures in recorded.items()}
    print("\n%s, %d rounds, load %.0f to %.0f" % (datetime.date.today(), rounds, min(loads),
                                                 max(loads)))
    if strays:
        print("sessions repeated because they left the script: %s" % strays)
    if original:
        if save_reference:
            REFERENCE.write_text(json.dumps(
                {"date": str(datetime.date.today()), "rounds": rounds,
                 "load": [min(loads), max(loads)], "original": results["original"]},
                indent=1, sort_keys=True) + "\n")
    else:
        stored = json.loads(REFERENCE.read_text())
        results["original"] = stored["original"]
        print("the original's figures are those of %s" % stored["date"])
    return show(results["original"], results["port"], results["off"])


def stall(subjects, port, saves, minutes):
    """Forced stalls in a long run: every delay before, just after and long
    after them, and in the last tenth of the run."""
    chance = random.Random(7)
    times, at = [], 45000
    while at < minutes * 60000:
        times.append((at, STALLS[len(times) % 4]))
        at += chance.randint(12000, 25000)
    bad = 0
    print("%-10s %-24s %-22s %-22s %-22s %-22s" % ("game", "delay (ms): median, 95%",
          "before any stall", "2 s after a stall", "later", "the run's last tenth"))
    for name, game, extra in subjects:
        log, session = play(game, port, saves, patience(minutes), "stall-" + name,
                            settings=QUIET, extra=extra, stalls=times)
        ends = [when + length * 1000 for when, length in log.stalls]
        begins = [when for when, _ in log.stalls]
        first, last = session.marks[0][4], session.marks[-1][4]
        table = {}
        for measure, start, delay in answers(log, session):
            after = bisect.bisect_right(ends, start) - 1
            nearest = bisect.bisect_right(begins, start) - 1
            if nearest >= 0 and start < ends[nearest] \
                    or nearest + 1 < len(begins) and begins[nearest + 1] < start + 300000:
                continue  # The stall itself holds this one up.
            group = 0 if after < 0 else 1 if start - ends[after] < 2_000_000 else 2
            groups = table.setdefault(measure, [[], [], [], []])
            if delay is not None:
                groups[group].append(delay)
                if start > last - (last - first) / 10:
                    groups[3].append(delay)
        for measure, groups in sorted(table.items()):
            stats = [spread(group) if group else None for group in groups]
            print("%-10s %-24s %s" % (name, measure, " ".join(
                "%6.1f %6.1f (%d)%s" % (s["median"], s["p95"], s["count"], " " * 4) if s else
                "%-22s" % "-" for s in stats)), flush=True)
            if stats[0] and name != "original":
                bad += any(s and s["median"] > stats[0]["median"] + LEAST for s in stats[1:])
        print("%-10s %d stalls, %d min, load %.0f" % (name, len(log.stalls), minutes,
                                                     os.getloadavg()[0]), flush=True)
    return bad
