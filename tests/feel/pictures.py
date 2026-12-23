"""The picture comparison: scenes played by both games on the port's
virtual clock, and every "shot" of them compared at the game's 16 bits.

scene.py describes the scenes.
"""
import pathlib

import numpy
from PIL import Image

import games
from scene import HASHES, picture_hash


def boxes(different, gap=8):
    """Bounding boxes (left, top, right, bottom, pixels) of the groups of
    differing pixels that lie more than gap pixels apart."""
    height, width = different.shape
    tall, wide = -(-height // gap), -(-width // gap)
    padded = numpy.zeros((tall * gap, wide * gap), bool)
    padded[:height, :width] = different
    tiles = padded.reshape(tall, gap, wide, gap).any((1, 3))
    result = []
    while tiles.any():
        stack = [tuple(numpy.argwhere(tiles)[0])]
        tiles[stack[0]] = False
        rows, columns = [], []
        while stack:
            row, column = stack.pop()
            rows.append(row)
            columns.append(column)
            for y in range(max(row - 1, 0), min(row + 2, tall)):
                for x in range(max(column - 1, 0), min(column + 2, wide)):
                    if tiles[y, x]:
                        tiles[y, x] = False
                        stack.append((y, x))
        top, left = min(rows) * gap, min(columns) * gap
        part = padded[top:(max(rows) + 1) * gap, left:(max(columns) + 1) * gap]
        ys, xs = numpy.nonzero(part)
        result.append((left + int(xs.min()), top + int(ys.min()), left + int(xs.max()) + 1,
                       top + int(ys.max()) + 1, len(ys)))
    return sorted(result, key=lambda box: -box[4])


def colours(picture):
    red, green, blue = picture >> 11, picture >> 5 & 63, picture & 31
    return numpy.stack([red << 3 | red >> 2, green << 2 | green >> 4, blue << 3 | blue >> 2],
                       2).astype(numpy.uint8)


def side_by_side(original, port, path):
    """Original, port, and the differing pixels in red over a dim original."""
    difference = colours(original) // 4
    difference[original != port] = (255, 0, 0)
    Image.fromarray(numpy.hstack([colours(original), colours(port), difference])).save(path)


def run(scenes, original, port, saves, output, timeout=900, save_reference=False):
    """Plays the scenes in both games; prints a line for each shot and
    returns the number of shots that differ by more than their scene allows."""
    output = pathlib.Path(output)
    output.mkdir(parents=True, exist_ok=True)
    bad = 0
    equal = []
    print("%-34s %8s  %s" % ("picture", "pixels", "boxes (left,top-right,bottom: pixels)"))
    for scene in scenes:
        runs = []
        with games.Display() as display:
            for game in (original, port):
                run = scene.start(game, display.name, port, saves)
                try:
                    status = run.wait(timeout)
                    if status:
                        print("%s: the %s ended with %d, see %s" % (scene.name, game.name, status,
                                                                    run.folder))
                        bad += 1
                except games.Failure as failure:
                    print("%s: %s" % (scene.name, failure))
                    bad += 1
                runs.append(run)
        for shot in scene.shots:
            name = scene.name + "/" + shot
            pair = [game.picture(run, shot) for game, run in zip((original, port), runs)]
            if pair[0] is None and pair[1] is None:
                continue  # both games ended before it, as the scene meant
            if pair[0] is None or pair[1] is None:
                print("%-34s  missing from the %s" % (name, "original" if pair[0] is None else "port"))
                bad += 1
                continue
            different = pair[0] != pair[1]
            count = int(different.sum())
            text = ""
            if count:
                found = boxes(different)
                text = " ".join("%d,%d-%d,%d:%d" % box for box in found[:6])
                if len(found) > 6:
                    text += " and %d more" % (len(found) - 6)
                side_by_side(pair[0], pair[1], output / ("%s-%s.png" % (scene.name, shot)))
                allowed, reason = scene.allowed.get(shot, (0, ""))
                if count <= allowed:
                    text += "  (known: %s)" % reason
                else:
                    bad += 1
            elif shot not in scene.allowed:  # What is allowed may change with the memory.
                equal.append("%s %s\n" % (name, picture_hash(runs[1], shot)))
            print("%-34s %8d  %s" % (name, count, text), flush=True)
    if save_reference:
        ran = {scene.name for scene in scenes}
        old = [line + "\n" for line in HASHES.read_text().splitlines()]
        kept = [line for line in old if line.split("/")[0] not in ran]
        # An unchanged picture keeps the hash it has with the optional fixes.
        fixed = {" ".join(line.split()[:2]) + "\n": line for line in old}
        HASHES.write_text("".join(sorted(kept + [fixed.get(line, line) for line in equal])))
    return bad
