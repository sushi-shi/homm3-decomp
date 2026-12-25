"""Checks where the maps stood while replay/redraw-scroll.replay ran.

    python3 scrolling.py free|smooth|squares positions.txt [width of the maps' view, 608]

free is for a build with HOMM3_FREE_MAP_SCROLL: the maps move by the pixel and
stay where they stop. smooth is for one with HOMM3_SMOOTH_MAP alone: they move
by the pixel too, and go on to a whole square. With squares they jump, as in
Complete.

The redraw check writes a line for each new place (src/Game/redrawcheck.cpp):
the map's name, the map's pixel at the view's left and top, the pixels of a
square and the game's time. The replay rests for 400 ms between two parts:

    time    |||||||||||          |          |||||||
            a movement           a jump     a movement
"""
import sys

PAUSE = 200  # milliseconds
SQUARE = 32
# Window Scroll Speed 1: two squares in 70 ms at the edge, two for a key.
STEP = 2 * SQUARE
EDGE_PERIOD = 70


class Movement:
    def __init__(self, places):
        self.square = places[0][2]
        self.first = places[0][:2]
        self.end = places[-1][:2]
        self.places = [place[:2] for place in places]
        self.time = places[-1][3] - places[0][3]
        self.steps = len(places)
        self.longest = max([max(abs(a[0] - b[0]), abs(a[1] - b[1]))
                            for a, b in zip(places, places[1:])] or [0])


def movements(path):
    found = {"map": [], "world": []}
    parts = {"map": [], "world": []}
    with open(path) as lines:
        for line in lines:
            name, *numbers = line.split()
            place = tuple(int(number) for number in numbers)
            part = parts[name]
            if part and (place[3] - part[-1][3] >= PAUSE or place[2] != part[-1][2]):
                found[name].append(Movement(part))
                part.clear()
            part.append(place)
    for name, part in parts.items():
        if part:
            found[name].append(Movement(part))
    return found


failures = []


def check(passed, what):
    if not passed:
        failures.append(what)


def on_square(movement, what):
    check(all(x % movement.square == 0 and y % movement.square == 0 for x, y in movement.places),
          "%s stood between two squares" % what)


def moved(movement, start, x, y, slack, what):
    way = (movement.end[0] - start[0], movement.end[1] - start[1])
    check(abs(way[0] - x) <= slack and abs(way[1] - y) <= slack,
          "%s: moved by %s, not by %s" % (what, way, (x, y)))


def smooth(movement, longest, what):
    check(movement.longest <= longest,
          "%s: a step of %d pixels" % (what, movement.longest))


def ends_on_square(movement, what):
    check(movement.end[0] % movement.square == 0 and movement.end[1] % movement.square == 0,
          "%s came to rest between two squares" % what)


# free: the maps move by the pixel; settles: they come to rest on squares.
def check_map(parts, free, settles):
    # Less than a square is nothing where the map jumps. The last is the map
    # as the world view leaves it. A finger that rests holds the map between two
    # squares; the map settles once it is up.
    wanted = 13 if settles else 12 if free else 11
    check(len(parts) == wanted, "the adventure map moved %d times, not %d; the edge that was "
          "only touched must not count" % (len(parts), wanted))
    if len(parts) != wanted:
        return
    if settles:
        (start, finger, edge, key, held_first, held, little, settled, both, north, south, back,
         after) = parts
    elif free:
        start, finger, edge, key, held_first, held, little, both, north, south, back, after = parts
    else:
        start, finger, edge, key, held_first, held, both, north, south, back, after = parts
        for part in parts:
            on_square(part, "the adventure map")
    if settles:
        for part in parts:
            if part is not little:
                ends_on_square(part, "the adventure map")

    # Free, a movement goes as far as the finger; else by its whole squares.
    slack = SQUARE // 2 if settles else 0 if free else SQUARE - 1
    longest = 10 if free else SQUARE
    moved(finger, start.end, 40 * 5, 40 * 3, slack, "the finger")
    smooth(finger, longest, "the finger")

    # The first period passes before the map starts.
    way = (1000 - EDGE_PERIOD) * STEP / EDGE_PERIOD
    moved(edge, finger.end, way, 0, STEP, "the edge")
    check(edge.end[1] == finger.end[1], "the eastern edge moved the map to the south")
    if free:
        smooth(edge, SQUARE, "the edge")
        check(edge.steps > 30, "the edge: only %d steps" % edge.steps)
    else:
        smooth(edge, STEP, "the edge")
        check(edge.steps < 20, "the edge does not jump")

    moved(key, edge.end, -STEP, 0, 0, "a key")
    check(key.steps > 1 if free else key.steps == 1, "a key: %d steps" % key.steps)
    moved(held_first, key.end, -STEP, 0, 0, "a held key, before it repeats")
    moved(held, held_first.end, -8 * STEP, 0, 0 if not free else STEP, "a held key")
    before = held
    if free:
        moved(little, held.end, 10, 0, 0, "less than a square")
        before = little
    if settles:
        moved(settled, held.end, 0, 0, 0, "the way back to the square")
        smooth(settled, 4, "the way back to the square")
        before = settled

    moved(both, before.end, -32 * 8, 0, slack, "a stick with the pointer at the edge")
    smooth(both, 24 if free else SQUARE, "a stick with the pointer at the edge")
    check(all(b[0] <= a[0] for a, b in zip(both.places, both.places[1:])),
          "the edge moved the map against the stick")

    check(north.end[0] < 0 and north.end[1] < 0, "the north-western end is beyond the map")
    # The view's middle can stand on any square of the map: as many squares
    # as the largest map has, less one, lie between the two ends.
    moved(south, north.end, 143 * SQUARE, 143 * SQUARE, 0, "from end to end")
    moved(back, south.end, -900, -900, slack, "the way back")
    check(after.end == back.end, "the world view moved the adventure map")


def check_world(parts, width, free, settles):
    scales = {}
    for part in parts:
        scales.setdefault(part.square, []).append(part)
    check(sorted(scales) == [7, 11, 16], "the world view's scales are %s" % sorted(scales))
    for square, movements_there in scales.items():
        name = "the world view, %d pixels a square" % square
        if not free:
            for movement in movements_there:
                on_square(movement, name)
        if settles:
            for movement in movements_there:
                ends_on_square(movement, name)
        smooth_ones = [m for m in movements_there if m.steps > 10]
        check(smooth_ones, name + ": no smooth movement")
        for movement in smooth_ones:
            smooth(movement, 10 if free else square, name)
        ends = [m.end for m in movements_there]
        check((0, 0) in ends, name + ": did not reach the north-western corner")
        # As many squares as fit in the view are in view.
        corner = ((144 - width // square) * square, (144 - 544 // square) * square)
        check(corner in ends, name + ": did not reach the corner at %s" % (corner,))
        check(all(0 <= x <= corner[0] and 0 <= y <= corner[1] for x, y in ends),
              name + ": left the map")


def main():
    settles = sys.argv[1] == "smooth"
    free = settles or sys.argv[1] == "free"
    found = movements(sys.argv[2])
    check_map(found["map"], free, settles)
    check_world(found["world"], int(sys.argv[3]) if len(sys.argv) > 3 else 608, free, settles)
    for failure in failures:
        print("FAIL: " + failure)
    if not failures:
        print("%d movements of the adventure map and %d of the world view"
              % (len(found["map"]), len(found["world"])))
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
