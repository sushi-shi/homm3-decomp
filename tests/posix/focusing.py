"""Checks how the map came back while replay/redraw-focus.replay ran.

    python3 focusing.py free|smooth|squares positions.txt

positions.txt is that of scrolling.py. The replay scrolls away from the first
place three times: a hero is chosen, a town, and the next day begins. Each
brings the map back, at once or with HOMM3_SMOOTH_MAP in many pictures.
"""
import sys

BACK = 3
PAUSE = 250  # milliseconds; the map stands still between two movements
LONGEST_GLIDE = 550


def movements(path):
    found = []
    with open(path) as lines:
        for line in lines:
            name, x, y, _, time = line.split()
            if name != "map":
                continue
            place = (int(x), int(y), int(time))
            if not found or place[2] - found[-1][-1][2] > PAUSE:
                found.append([])
            found[-1].append(place)
    return found


def main():
    smooth = sys.argv[1] != "squares"
    found = movements(sys.argv[2])
    home = found[0][0][:2]
    back = [places for places in found[1:] if places[-1][:2] == home]
    failures = []
    if len(back) != BACK:
        failures.append("the map came back %d times" % len(back))
    for places in back:
        time = places[-1][2] - places[0][2]
        step = max([max(abs(b[0] - a[0]), abs(b[1] - a[1])) for a, b in zip(places, places[1:])] or [0])
        if smooth and (len(places) < 20 or step > 80 or time > LONGEST_GLIDE):
            failures.append("%d pictures in %d ms, a step of %d pixels" % (len(places), time, step))
        if not smooth and len(places) != 1:
            failures.append("%d pictures of a jump" % len(places))
    for failure in failures:
        print("FAIL: " + failure)
    if not failures:
        print("the map came back %d times, in %s pictures"
              % (len(back), ", ".join(str(len(places)) for places in back)))
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
