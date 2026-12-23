"""The schedule comparison: a scene played by both games on the port's
virtual clock with sound, and every copy to the screen and every sound
compared with the time the game's clock showed.

Equal schedules mean that every animation, wait, scroll and sound comes at
the same moment of the game's own time in both, whatever the computer."""
import games

# What the port's log has and the original's cannot have, and the reverse.
IGNORED = {"shown", "mixed", "heard", "device", "probe", "window", "screen", "shot", "music",
           "music-open", "movie-sound", "music-volume", "music-pause", "movie", "movie-end", "movie-frame", "exit"}


def schedule(path):
    """[(clock, text)] of a log, and the areas copied at each moment. The
    copies of one moment count as one: the port's repairs of the original's
    drawing faults (HOMM3_FIX_DRAWING) copy other areas at the same time."""
    result, areas = [], {}
    for _, clock, name, arguments in games.events(path):
        if name in IGNORED or name.startswith("sound-end"):
            continue
        if name == "draw":
            # The menu's one-frame movie: Smacker finds nothing changed in
            # it, the port copies its 4 by 4 pixels again.
            if arguments[:4] == ["0", "0", "4", "4"]:
                continue
            seen = clock in areas
            areas.setdefault(clock, set()).add(tuple(arguments[:4]))
            if seen:
                continue
            arguments = []
        elif name == "sound":
            arguments = arguments[1:]
        result.append((clock, " ".join([name] + arguments)))
    return result, areas


def compare(original, port):
    """(equal events, first difference or None, largest shift in ms). Events
    are paired in order; the first pair of different events ends it."""
    shift, count = 0, 0
    first = None
    for left, right in zip(original, port):
        if left[1] != right[1]:
            return count, "original %d %s, port %d %s" % (left + right), shift
        if left[0] != right[0] and first is None:
            first = "original %d, port %d for %s" % (left[0], right[0], left[1])
        shift = max(shift, abs(left[0] - right[0]))
        count += 1
    if len(original) != len(port):
        return count, "the original has %d events, the port %d" % (len(original), len(port)), shift
    return count, first, shift


def run(scenes, original, port, saves):
    bad = 0
    print("%-24s %8s %8s %12s  %s" % ("scene", "events", "shift ms", "other areas",
                                           "first difference"))
    for scene in scenes:
        name = scene.name
        scene.arguments = [word for word in scene.arguments if word != "/s0"]
        for number, variant in enumerate(scene.variants or [{}], 1):
            scene.name = "%s-sound-%d" % (name, number)
            scene.settings.update({"Music Volume": 0}, **variant)
            logs = []
            with games.Display() as display:
                for game in (original, port):
                    run = scene.start(game, display.name, port, saves)
                    status = run.wait(900)
                    if status:
                        print("%s: the %s ended with %d" % (scene.name, game.name, status))
                    logs.append(schedule(run.log))
            (left, left_areas), (right, right_areas) = logs
            count, difference, shift = compare(left, right)
            other = sum(right_areas.get(clock) != area for clock, area in left_areas.items())
            bad += difference is not None
            print("%-24s %8d %8d %12d  %s" % (scene.name, count, shift, other,
                                                   difference or "none"),
                  flush=True)
    return bad
