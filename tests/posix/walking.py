"""Checks how the hero walked while replay/redraw-walk.replay ran.

    python3 walking.py free|smooth|squares positions.txt

positions.txt is that of scrolling.py. The hero stays in the middle of the
view, so the map's places are its own. The replay first sends it four squares
to the south-east, at 150 ms each. In every build that takes the same time;
with HOMM3_SMOOTH_MAP there are pictures between the original's:

    squares    0         10           22        32
    smooth     0  1  3  5  6  8 10 ...
"""
import sys

SQUARES = 4
SQUARE = 32
SQUARE_TIME = 150  # milliseconds


def walk(path):
    """The first places that follow each other closely."""
    places = []
    with open(path) as lines:
        for line in lines:
            name, x, y, _, time = line.split()
            if name != "map":
                continue
            place = (int(x), int(y), int(time))
            if places and place[2] - places[-1][2] > SQUARE_TIME:
                if len(places) > 2:
                    break
                places = []
            places.append(place)
    return places


def main():
    smooth = sys.argv[1] != "squares"
    places = walk(sys.argv[2])
    steps = [max(abs(b[0] - a[0]), abs(b[1] - a[1])) for a, b in zip(places, places[1:])]
    way = max(abs(places[-1][0] - places[0][0]), abs(places[-1][1] - places[0][1]))
    time = places[-1][2] - places[0][2]
    failures = []
    # The first picture is a part of the way already.
    if not SQUARES * SQUARE - 12 <= way <= SQUARES * SQUARE:
        failures.append("the hero went %d pixels" % way)
    if abs(time - SQUARES * SQUARE_TIME) > 60:
        failures.append("the walk took %d ms" % time)
    if max(steps) > (4 if smooth else 12):
        failures.append("a step of %d pixels" % max(steps))
    if smooth and len(places) < 60:
        failures.append("only %d pictures" % len(places))
    for failure in failures:
        print("FAIL: " + failure)
    if not failures:
        print("%d pictures of a walk of %d pixels in %d ms" % (len(places), way, time))
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
