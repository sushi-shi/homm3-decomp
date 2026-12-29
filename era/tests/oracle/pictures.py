"""Compare the pictures that both games took of their screens.

oracle.py calls compare(). To look at a picture that was taken, whether it
differs or not:

    python3 era/tests/oracle/pictures.py FILE "case" 3 out.png             both, and the difference
    python3 era/tests/oracle/pictures.py FILE "case" 3 out.png --side port
    ... --at 300,200,120,80 --zoom 4                                       a part of it, larger

A picture is 800 x 600 pixels of 16 bits, compressed, in runs/FILE/original
and runs/FILE/port as CASE.NUMBER.pic. Those that are equal are one file.
"""
import argparse
from array import array
import csv
from dataclasses import dataclass
import difflib
from functools import lru_cache
import hashlib
import os
from pathlib import Path
import struct
import sys
import tomllib
import zlib

import sandbox

HERE = Path(__file__).resolve().parent
WIDTH, HEIGHT, ROW = 800, 600, 1600
CELL = 16       # differences in neighbouring squares of this size are one
# What nobody sees: another shade of the same color, in 1/31 of it, the line between two
# colors a pixel beside its place, and places with only a few such pixels.
SHADE = 4
FEW = 12
# A screen of the game has more than 600 colors. One with fewer than these shows nothing.
COLORED = 100


@dataclass(frozen=True)
class Taken:
    number: int
    what: str           # "window THeroScreenWindow", "dialog", "battle", "map NAME"
    text: str = ""      # what the dialog says


def cut_off(path):
    return path.suffix == ".raw" and path.stat().st_size != ROW * HEIGHT


def pack(raw, target):
    """Moves a picture from the folder of a run to where it is kept."""
    data = raw.read_bytes()
    if len(data) != ROW * HEIGHT:
        raise SystemExit(f"{raw} has {len(data)} bytes, not {ROW * HEIGHT}")
    target.write_bytes(zlib.compress(data, 6))
    raw.unlink()


class InvalidPicture(ValueError):
    pass


def read(path):
    try:
        stream = zlib.decompressobj()
        data = stream.decompress(path.read_bytes(), ROW * HEIGHT + 1)
    except (OSError, zlib.error) as error:
        raise InvalidPicture(f"{path}: {error}") from error
    if len(data) != ROW * HEIGHT or not stream.eof or stream.unused_data:
        raise InvalidPicture(f"{path}: expected one {WIDTH} x {HEIGHT} frame")
    return data


def empty(data):
    return len(set(array("H", data))) < COLORED


def released_data(archive, target):
    """Read a small resource directly from the release, independently of the port."""
    try:
        with archive.open("rb") as file:
            magic, _, count = struct.unpack("<4sII", file.read(12))
            if magic != b"LOD\0" or count > 100000:
                raise InvalidPicture(f"bad archive {archive}")
            file.seek(92)
            for _ in range(count):
                name, offset, size, _, packed = struct.unpack("<16sIIII", file.read(32))
                if name.partition(b"\0")[0].lower() != target:
                    continue
                if max(packed, size) > 1024 * 1024:
                    break
                file.seek(offset)
                data = file.read(packed or size)
                if len(data) != (packed or size):
                    break
                if packed:
                    stream = zlib.decompressobj()
                    data = stream.decompress(data, size + 1)
                    if not stream.eof or stream.unused_data:
                        break
                if len(data) == size:
                    return data
                break
    except (OSError, struct.error, zlib.error) as error:
        raise InvalidPicture(f"{archive}: {error}") from error
    raise InvalidPicture(f"missing or unexpected {target.decode()} in {archive}")


def menu_font():
    font = released_data(sandbox.CACHE / "game/Mods/WoG/Data/hmm35wog.pac", b"medfont.fnt")
    if len(font) <= 4128 or font[5] != 15:
        raise InvalidPicture("bad medfont.fnt")
    return font


@lru_cache(maxsize=1)
def resource_font(game):
    """Advances and white ink in the release's 16-pixel small font."""
    font = released_data(game / "Mods/WoG/Data/hmm35wog.pac", b"smalfont.fnt")
    if len(font) <= 4128 or font[5] != 16:
        raise InvalidPicture("bad smalfont.fnt")
    letters = {}
    for c in b"0123456789 .M":
        before, width, after = struct.unpack_from("<iIi", font, 32 + 12 * c)
        offset = 4128 + struct.unpack_from("<I", font, 3104 + 4 * c)[0]
        glyph = font[offset:offset + 16 * width]
        advance = {" ": 3, ".": 4, "M": 8}.get(chr(c), 6)
        if before + width + after != advance or len(glyph) != 16 * width or set(glyph) - {0, 255}:
            raise InvalidPicture(f"bad width in smalfont.fnt for {chr(c)}")
        shape = [(i % width + before, i // width - 4) for i, pixel in enumerate(glyph) if pixel]
        if (c == 32) != (not shape) or any(not (0 <= x < advance and 0 <= y < 8) for x, y in shape):
            raise InvalidPicture(f"bad figure in smalfont.fnt for {chr(c)}")
        letters[chr(c)] = advance, shape
    if len({tuple(letters[ch][1]) for ch in "0123456789"}) != 10:
        raise InvalidPicture("indistinguishable digits in smalfont.fnt")
    return letters


@lru_cache(maxsize=3)
def player_bars(game, small, x, y, w, h):
    """The indexed background under a field in each player's palette."""
    archive = game / "Data/H3bitmap.lod"
    name, width = (b"kresbar.pcx", 738) if small else (b"aresbar.pcx", 794)
    bitmap = released_data(archive, name)
    palette = released_data(archive, b"players.pal")
    if (len(bitmap) < 12 + width * 22 or struct.unpack_from("<III", bitmap) != (width * 22, width, 22)
            or len(palette) < 24 + 256 * 4 or palette[8:16] != b"PAL data"):
        raise InvalidPicture("bad resource bar or players.pal")
    indices = [bitmap[12 + (y + dy) * width + x + dx] - 224 for dy in range(h) for dx in range(w)]
    if min(indices) < 0:
        raise InvalidPicture("bad player colors in resource bar")
    colors = [(r >> 3) << 11 | (g >> 2) << 5 | b >> 3
              for r, g, b in struct.iter_unpack("BBBx", palette[24:24 + 256 * 4])]
    return [[colors[start + i] for i in indices] for start in range(0, 256, 32)]


def mithril_icon(data):
    """SMALmith.def has a single 23x15 frame with one RLE offset per row."""
    if (len(data) < 817 or struct.unpack_from("<4I", data) != (71, 23, 15, 1)
            or struct.unpack_from("<I", data, 788)[0] != 1):
        raise InvalidPicture("bad SMALmith.def header")
    offset, = struct.unpack_from("<I", data, 813)
    if (len(data) < offset + 32 or struct.unpack_from("<7I", data, offset + 4) != (1, 23, 15, 23, 15, 0, 0)):
        raise InvalidPicture("bad SMALmith.def frame")
    frame = data[offset + 32:]
    pixels = {}
    try:
        for y, start in enumerate(struct.unpack_from("<15I", frame)):
            x = 0
            while x < 23:
                index, last = struct.unpack_from("BB", frame, start)
                start += 2
                if x + last >= 23:
                    raise InvalidPicture("SMALmith.def run exceeds its row")
                for _ in range(last + 1):
                    color = frame[start] if index == 255 else index
                    start += int(index == 255)
                    if color:
                        r, g, b = struct.unpack_from("BBB", data, 16 + color * 3)
                        pixels[x, y] = (r >> 3) << 11 | (g >> 2) << 5 | b >> 3
                    x += 1
    except (IndexError, struct.error) as error:
        raise InvalidPicture("short SMALmith.def frame") from error
    return pixels


def overview_mithril(a, b):
    """The towns fixture starts with zero Mithril. Only the port adds it here."""
    game = sandbox.CACHE / "game"
    archive = game / "Mods/Game Enhancement Mod/data/gem_interface.pac"
    picture = mithril_icon(released_data(archive, b"smalmith.def"))
    icon = {(579 + y) * WIDTH + 551 + x: ink for (x, y), ink in picture.items()}
    icon.update({(582 + y) * WIDTH + 577 + x: 0xf7de for x, y in resource_font(game)["0"][1]})
    native, port = (memoryview(data).cast("H") for data in (a, b))
    plain = [native[y * WIDTH + x] for y in range(578, 596) for x in range(551, 582)]
    if plain not in player_bars(game, True, 544, 3, 31, 18):
        raise InvalidPicture("expected the original overview resource bar")
    # The right end of the widget overlaps the date, which must stay unchanged.
    area = (y * WIDTH + x for y in range(578, 596) for x in range(551, 627))
    if any(port[i] != icon.get(i, native[i]) for i in area):
        raise InvalidPicture("expected the overview Mithril icon and zero over the same resource bar")
    return set(icon)


def balance_description(original, formatted):
    if original == formatted:
        return f"verified {original} gold in both games"
    return f"verified {original} gold shown as {formatted} with retained HD formatting in the port"


def check_balance(a, b, small, original, formatted):
    """Check all 50 columns, including a suffix or a missing separator."""
    game = sandbox.CACHE / "game"
    letters = resource_font(game)
    left = 492 if small else 544
    area = [y * WIDTH + left + x for y in range(578, 596) for x in range(50)]
    native, port = ([screen[i] for i in area] for screen in (memoryview(a).cast("H"), memoryview(b).cast("H")))

    def ink(text):
        at, pixels = 0, set()
        for ch in text:
            advance, shape = letters[ch]
            pixels.update((4 + y) * 50 + at + x for x, y in shape)
            at += advance
        if at > 50:
            raise InvalidPicture(f"{text} does not fit on the resource bar")
        return pixels

    plain, kept = ink(original), ink(formatted)
    for bar in player_bars(game, small, 485 if small else 541, 3, 50, 18):
        if all(color == (0xf7de if i in plain else bar[i]) for i, color in enumerate(native)):
            if not all(color == (0xf7de if i in kept else bar[i]) for i, color in enumerate(port)):
                raise InvalidPicture(f"expected {formatted} gold over the same resource bar in the port")
            return {area[i] for i in plain ^ kept}, balance_description(original, formatted)
    raise InvalidPicture(f"expected {original} gold over the original resource bar")


def gold_amount(a, b, *, grouped):
    """Prove that the port displays the same 5- or 6-digit amount.

    Gameplay_GameplayEnhancementPlugin.era checks for hd_wog.dll at
    0x1000CE9C. With gem_fixes the port keeps grouping even at 800x600.
    Without it, the two strings have to match.
    """
    white = 0xf7de
    for left in (544, 492):
        screen = memoryview(a).cast("H")
        # Six-pixel advances in the original. A seventh digit belongs to
        # the explicit million fixtures, never to the separator exception.
        native = [screen[y * WIDTH + left + x] for y in range(582, 590) for x in range(48)]
        if native.count(white) < 50:
            continue
        digits = {tuple(shape): ch for ch, (_, shape) in resource_font(sandbox.CACHE / "game").items()
                  if ch in "0123456789 "}
        figures = [[] for _ in range(8)]
        for i, color in enumerate(native):
            if color == white:
                figures[i % 48 // 6].append((i % 6, i // 48))
        amount = "".join(digits.get(tuple(shape), "?") for shape in figures).rstrip()
        if not (amount.isdigit() and amount[0] != "0" and len(amount) in (5, 6)):
            continue
        formatted = amount[:-3] + " " + amount[-3:] if grouped else amount
        return check_balance(a, b, left == 492, amount, formatted)
    return set(), ""


def version_letters(font, labels):
    """Exact screen positions and RGB565 ink of letters and their shadows.

    The .fnt header has 32 bytes, 256 triples of bearings and widths, then
    256 offsets into the glyphs. The 15 rows start at y=581 in both games.
    """
    pixels = {}
    for left, wide, text, ink in labels:
        letters = text.encode("ascii")
        metrics = [struct.unpack_from("<iIi", font, 32 + 12 * c) for c in letters]
        x = left + (wide - sum(map(sum, metrics))) // 2
        for c, (before, width, after) in zip(letters, metrics):
            offset = 4128 + struct.unpack_from("<I", font, 3104 + 4 * c)[0]
            glyph = font[offset:offset + 15 * width]
            if (len(glyph) != 15 * width or (c != 32 and 255 not in glyph)
                    or not left <= x + before <= left + wide - width):
                raise InvalidPicture(f"bad menu glyph {chr(c)}")
            for i, pixel in enumerate(glyph):
                if pixel:
                    pixels[(581 + i // width) * WIDTH + x + before + i % width] = ink if pixel == 255 else 0
            x += before + width + after
    return pixels


@lru_cache(maxsize=1)
def guild_art(game):
    """The eight fields of srm_gm_rebuild on towns, and the original's missing-image fallback."""
    bitmap = released_data(game / "Data/H3bitmap.lod", b"default.pcx")
    if len(bitmap) != 12 + 1024 + 768 or struct.unpack_from("<III", bitmap) != (1024, 32, 32):
        raise InvalidPicture("bad default.pcx")
    palette = [(r >> 3) << 11 | (g >> 2) << 5 | (b >> 3)
               for r, g, b in struct.iter_unpack("BBB", bitmap[-768:])]
    letters = resource_font(game)
    ink = set()
    for left, field in zip((35, 127, 219, 311, 403, 495, 587, 683), ("20", "10", "20", "10", "10", "10", "20 000", "0")):
        for digit in field:
            advance, shape = letters[digit]
            ink.update((5 + y) * 740 + left - 5 + x for x, y in shape)
            left += advance
    return ink, [palette[index] for index in bitmap[12:-768]]


# gem_png_data.zip, data/pcx/SRM/srm_bg.png. Crop (5,556) through
# (744,577), convert RGB8 to little-endian 565, then hash the rows in order.
# The resource digits stand over solid black.
GUILD_BACKGROUND = "cbb9c607b8a16bbbcf7216410afdc7f40790f3144afec5b0d85090d6ba5ab1ba"


RESEARCH_PRESETS = {"screens-era", "screens-released"}
TOWN_PRESETS = RESEARCH_PRESETS | {"screens-classes", "screens-wog"}


def guild_view(taken):
    if taken.what == "window TMageGuildWindow":
        return "ordinary"
    if taken.what == "dialog" and taken.text.startswith("{Introducing the spell research"):
        return "introduction"
    if taken.what == "window of a mod" and taken.text == "20 000":
        return "guild"
    return None


def guild_resources(a, b):
    """Verify every defined pixel of the mage guild bar in the two games.

    At gem_spell_research.erm:69 the original reports HD_kRes4.pcx
    missing. Widget 49 copies 740 pixels per row from a 32x32 bitmap
    with a 32-pixel stride. Never treat its heap overread as a reference.
    """
    ink, fallback = guild_art(sandbox.CACHE / "game")
    original, port = (memoryview(screen).cast("H") for screen in (a, b))
    background = array("H")
    checked, undefined = set(), set()
    for y in range(22):
        for x in range(740):
            at = (556 + y) * WIDTH + 5 + x
            source = y * 32 + x
            if y * 740 + x in ink:
                if original[at] != 0xf7de or port[at] != 0xf7de:
                    raise InvalidPicture(f"wrong mage guild amount at {5 + x},{556 + y}")
                background.append(0)
            else:
                background.append(port[at])
                if source >= len(fallback):
                    undefined.add(at)
                    continue
                if original[at] != fallback[source]:
                    raise InvalidPicture(f"wrong default.pcx at {5 + x},{556 + y}")
            checked.add(at)
    if hashlib.sha256(background).hexdigest() != GUILD_BACKGROUND:
        raise InvalidPicture("unexpected port mage guild background, expected srm_bg.png under the amounts")
    return checked, undefined


def menu_versions(a, b, backgrounds, *, required=True):
    """Assembly_MainPlugin.era in accepted.tsv. Check both texts in full.
    The original cannot ask a server for the two version numbers in the sandbox."""
    font = menu_font()
    with (HERE.parents[2] / "launcher/Cargo.toml").open("rb") as file:
        port = tomllib.load(file)["package"]["version"]
    gold, green = 0xf711, 0x07c0
    original = [(0, 160, "ERA Engine v3.9.31", gold), (582, 80, "Assembly", gold),
                (661, 70, "v", green), (730, 70, "v", green)]
    current = [(0, 160, f"ERA port v{port}", gold), (582, 80, "Based on", gold), (661, 70, "ERA 2.306", green)]
    labels = [version_letters(font, captions) for captions in (original, current)]
    # Check the whole 22-pixel widgets. An extra digit or a stray period
    # outside the expected glyphs must not slip through the spot tolerance.
    # The game-type screen supplies the unlettered wallpaper for both games.
    area = [y * WIDTH + x for y in range(578, 600) for left, end in ((0, 160), (582, 800))
            for x in range(left, end)]
    back, other = (memoryview(data).cast("H") for data in backgrounds)
    if any(back[at] != other[at] for at in area):
        raise InvalidPicture("different wallpaper under the version labels")
    faults = []
    for side, data, letters in zip(("original", "port"), (a, b), labels):
        screen = memoryview(data).cast("H")
        for at in area:
            if screen[at] != letters.get(at, back[at]):
                faults.append(f"wrong version text in the {side} at {at % WIDTH},{at // WIDTH}")
                break
    if not required and len(faults) == 2:
        # A modal window covers the labels on both sides. No exception
        # applies to this frame, including the area behind the modal.
        return set()
    if faults:
        raise InvalidPicture(", ".join(faults))
    return labels[0].keys() | labels[1].keys()


def stuck(taken):
    """Why the pictures of one game, [(case, "3 window NAME", its file)], cannot be
    what the game showed: one is in every case, or it is of two different windows.
    None if nothing is wrong. Two cases may well end with the same window."""
    shows = {}
    for case, what, path in taken:
        kind = what.split(" ", 1)[1].split(' "')[0]
        shows.setdefault(hashlib.sha1(read(path)).digest(), []).append((case, kind))
    cases = {case for case, _, _ in taken}
    for places in shows.values():
        if len(cases) > 2 and {case for case, _ in places} == cases:
            return f"the same picture in each of the {len(cases)} cases"
        kinds = sorted({kind for _, kind in places})
        if len(kinds) > 1:
            return "the same picture for " + " and ".join(kinds)
    return None


def share(left, right):
    """Two equal pictures become one file."""
    if left.stat().st_ino != right.stat().st_ino:
        extra = right.with_suffix(".same")
        os.link(left, extra)
        extra.replace(right)


def apart(u, v):
    """How far two colors are from each other, in 1/31."""
    return max(abs((u >> 11) - (v >> 11)), abs((u >> 6 & 31) - (v >> 6 & 31)), abs((u & 31) - (v & 31)))


def beside(color, rows, x, checked):
    """Only an ordinary pixel can account for a line moving one pixel."""
    return any((not checked or start + i not in checked) and apart(color, row[i]) <= SHADE
               for start, row in rows for i in range(max(0, x - 1), min(WIDTH, x + 2)))


def differing(a, b, *, exact=False, checked=()):
    """[(x, y, width, height)] around what differs outside of verified pixels,
    how many pixels do, how many of them one can see (all with "exact"), and a
    picture of those: the second one's colors, white where it is black."""
    cells = {}
    count = 0
    shown = array("H", bytes(ROW * HEIGHT))

    def rows(data, y):
        return [(i * WIDTH, array("H", data[i * ROW:(i + 1) * ROW]))
                for i in range(max(0, y - 1), min(HEIGHT, y + 2))]

    for y in range(HEIGHT):
        first, second = a[y * ROW:(y + 1) * ROW], b[y * ROW:(y + 1) * ROW]
        if first == second:
            continue
        p, q = array("H", first), array("H", second)
        if not exact:
            around_p, around_q = rows(a, y), rows(b, y)
        for left in range(0, WIDTH, CELL):
            if first[2 * left:2 * (left + CELL)] == second[2 * left:2 * (left + CELL)]:
                continue
            for x in range(left, min(left + CELL, WIDTH)):
                u, v = p[x], q[x]
                if u == v or checked and y * WIDTH + x in checked:
                    continue
                count += 1
                if not exact and (apart(u, v) <= SHADE or
                                  beside(u, around_q, x, checked) and beside(v, around_p, x, checked)):
                    continue
                shown[y * WIDTH + x] = v or 0xFFFF
                key = left // CELL, y // CELL
                box = cells.get(key)
                cells[key] = (x, y, x, y, 1) if box is None else (min(box[0], x), box[1], max(box[2], x), y, box[4] + 1)
    boxes = []
    seen = 0
    while cells:
        key, box = cells.popitem()
        todo = [key]
        while todo:
            column, line = todo.pop()
            for near in [(column + i, line + j) for i in (-1, 0, 1) for j in (-1, 0, 1)]:
                if near in cells:
                    other = cells.pop(near)
                    box = (min(box[0], other[0]), min(box[1], other[1]), max(box[2], other[2]), max(box[3], other[3]),
                           box[4] + other[4])
                    todo.append(near)
        if exact or box[4] >= FEW:
            seen += box[4]
            boxes.append((box[0], box[1], box[2] - box[0] + 1, box[3] - box[1] + 1))
    return sorted(boxes, key=lambda box: (box[1], box[0])), count, seen, shown.tobytes()


COLORS = None


def colors(data):
    """The pixels as red, green and blue bytes."""
    global COLORS
    if COLORS is None:
        COLORS = [bytes(((v >> 11) * 255 // 31, (v >> 5 & 63) * 255 // 63, (v & 31) * 255 // 31)) for v in range(65536)]
    return b"".join(map(COLORS.__getitem__, array("H", data)))


def cut(data, box):
    x, y, width, height = box
    return b"".join(data[(y + i) * ROW + 2 * x:(y + i) * ROW + 2 * (x + width)] for i in range(height))


# era.dll 0x4A36C0 reads the unset slider pointer at 0x5BA547. The
# original has shown both endings of the same guide on the first F1.
# SHA-256 of the row-major little-endian RGB565 pixels for "click" and
# "not" in the two original captures. Never accept clipping in the port.
GUIDE_CASES = {
    "help-global / help from the adventure map",
    "help-creatures / a creature in the library",
    "translated-ranks / a translated experience table",
}
GUIDE_OPEN = Taken(1, "window of a mod", "{~00000000}Left-click an object for details; hold right-clic")
GUIDE_ENDINGS = (763, 248, 13, 40)
GUIDE_FULL = "3f375c45a37ff16bb568828549a4d7a8ea39a3ca28cf7d7666c807517bb82d9f"
GUIDE_CLIPPED = "dd628d9e19b441d6410c7c844942db0fb26e3fe2807308ee2e8ac0cb897080e9"


def guide_endings(a, b):
    original, port = (hashlib.sha256(cut(data, GUIDE_ENDINGS)).hexdigest() for data in (a, b))
    if original not in (GUIDE_FULL, GUIDE_CLIPPED):
        raise InvalidPicture("unexpected original quick guide line endings")
    if port != GUIDE_FULL:
        raise InvalidPicture("expected full quick guide line endings in the port")
    if original == GUIDE_FULL:
        return set(), "verified full quick guide in both games"
    x, y, w, h = GUIDE_ENDINGS
    before, after = (memoryview(data).cast("H") for data in (a, b))
    changed = {i for row in range(y, y + h) for i in range(row * WIDTH + x, row * WIDTH + x + w)
               if before[i] != after[i]}
    return changed, (f"verified original quick guide clipping from unset slider, "
                     f"{len(changed)} pixels at {x},{y} {w}x{h}, full text in the port")


# Independent 320x10 samples from Mods/Random wallpaper/Data/rwm_png.zip,
# data/Pcx. Hash little-endian RGB565 pixels row by row. mm_bg_16 is RGB,
# cropped at (374,32) in the centered 1180x664 image. The other four use
# (0,0) in the PNG and RGBA over black (each channel times alpha >> 8).
# Coordinates below are in the finished game screen, clear of the controls.
LAST_WALLPAPERS = {
    "Lob_Men/lobby_24": (0, 0, "495207248054f791cf8e9e8ad8f18164b3c92e27956b38fd044684dcff2cb873"),
    "Lob_Men_Map_Downl/L_M_3": (0, 0, "3ba040db4ed7caf544706f57a70e969fcdef8d95f150ca5236951ad4730dbca9"),
    "Map_Downl/Map_D_40": (0, 0, "c1abb7a4f0b7c9360350152ceaeaf783acffd17bad9af9cec99b6862c16099ad"),
    "MainMenu/mm_bg_16": (184, 0, "7cd6c8b344f3c0f8dca7a607e3f93e3dff45a120ccabcccb5c8ddb777a9777c9"),
    "Men/MuMap4": (189, 132, "f85c64a07a72d4175774d7e2e2dd6ee29fe39463ec979f2b2cc7c4339d815f94"),
}


def verify_wallpaper(a, b, name):
    """Two identical screens can both show the first image instead of the last."""
    x, y, digest = LAST_WALLPAPERS[name]
    for side, data in (("original", a), ("port", b)):
        if hashlib.sha256(cut(data, (x, y, 320, 10))).hexdigest() != digest:
            raise InvalidPicture(f"expected {name}.png in the {side} at {x},{y}")
    return f"verified {name}.png in both games"


def enlarged(image, width, zoom):
    if zoom == 1:
        return image
    rows = []
    for at in range(0, len(image), 3 * width):
        row = b"".join(image[i:i + 3] * zoom for i in range(at, at + 3 * width, 3))
        rows.append(row * zoom)
    return b"".join(rows)


def write_png(path, width, height, image):
    def chunk(kind, data):
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))
    rows = b"".join(b"\0" + image[at:at + 3 * width] for at in range(0, len(image), 3 * width))
    path.write_bytes(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0))
                     + chunk(b"IDAT", zlib.compress(rows, 6)) + chunk(b"IEND", b""))


def write_panels(path, pictures, box, zoom=1):
    """The same part of several pictures, beside each other if it is narrow, else below."""
    x, y, width, height = box
    width, height = width * zoom, height * zoom
    images = [enlarged(colors(cut(data, box)), box[2], zoom) for data in pictures]
    line = b"\xff\x00\xff"
    if width <= 420 and len(images) > 1:
        rows = [(line * 4).join(image[i * 3 * width:(i + 1) * 3 * width] for image in images) for i in range(height)]
        write_png(path, width * len(images) + 4 * (len(images) - 1), height, b"".join(rows))
    else:
        write_png(path, width, height * len(images) + 4 * (len(images) - 1), (line * width * 4).join(images))


def around(boxes, margin=12):
    x, y = max(0, min(b[0] for b in boxes) - margin), max(0, min(b[1] for b in boxes) - margin)
    right = min(WIDTH, max(b[0] + b[2] for b in boxes) + margin)
    bottom = min(HEIGHT, max(b[1] + b[3] for b in boxes) + margin)
    return x, y, right - x, bottom - y


def path_of(folder, case, taken):
    return folder / f"{case}.{taken.number:03}.pic"


def aligned(left, right, *keys):
    """The pictures of both with the same key, in order, and between them those with the next key."""
    if not keys or not left or not right:
        return [(t, None) for t in left] + [(None, t) for t in right]
    found = []
    same = difflib.SequenceMatcher(None, list(map(keys[0], left)), list(map(keys[0], right)), autojunk=False)
    for kind, a, b, c, d in same.get_opcodes():
        found += zip(left[a:b], right[c:d]) if kind == "equal" else aligned(left[a:b], right[c:d], *keys[1:])
    return found


def pairs(left, right):
    """The pictures of both that belong together, in order; None for the other of one that is alone.
    Pair a moved dialog for pixel comparison. The caller checks the order too."""
    found = aligned(left, right, lambda t: (t.what, t.text), lambda t: t.what)
    for i, (one, two) in enumerate(found):
        if one and not two and one.text:
            for k, (other, t) in enumerate(found):
                if t and not other and (t.what, t.text) == (one.what, one.text):
                    found[i], found[k] = (one, t), (None, None)
                    break
    return [(one, two) for one, two in found if one or two]


def compare(left, right, folders, files, case, title, output, exact=False, mithril=False, balance=None,
            group_gold=False, wallpapers=None):
    """Yields (what, verdict, details, its file in the original, in the port) for
    each picture of a case. The verdict is "equal", "alike" if one cannot see what
    differs, "accepted" for verified version labels or resources, "undefined"
    for the mage guild fallback overread, "differs",
    "only in the original", "only in the port",
    "invalid" for a missing or damaged file, or "empty" if one shows nothing.
    "files" are the names of the case in both folders."""
    output.mkdir(parents=True, exist_ok=True)
    for old in output.glob(f"{title}.*.png"):
        old.unlink()
    # Each driver resets the counter when it names a case. Verify before
    # pairing so that duplicate references or a shared gap cannot look equal.
    preset, _, name = case.partition(" / ")
    town_help = preset in TOWN_PRESETS and name == "help in a town"
    guild = preset in TOWN_PRESETS and name.endswith(" with all buildings")
    research = guild and preset in RESEARCH_PRESETS
    if town_help:
        # A redundant redraw advances the flags and waterfall. Even a
        # one-pixel shift between animation frames counts on this route.
        exact = True
    for side, items in (("original", left), ("port", right)):
        for expected, item in enumerate(items, 1):
            if item.number != expected:
                yield "- frame order", "invalid", f"{side} recorded {item.number}, expected {expected}", "", ""
                return
        if preset == "university-classes" and name == "look at the first lesson and cancel":
            # A click outside the icon records an unchanged window on both sides.
            i = 0 if side == "original" else 1
            if [t.what for t in items] != ["window type_university_window"] * 3:
                yield f"- {side} tuition", "invalid", "expected selection, tuition and selection again", "", ""
            else:
                try:
                    before, tuition, after = [read(path_of(folders[i], files[i], t)) for t in items]
                except InvalidPicture:
                    pass  # The frame comparison below reports the bad file.
                else:
                    if before == tuition or before != after:
                        yield f"- {side} tuition", "invalid", "lesson did not open or cancel", "", ""
        if guild:
            views = [view for item in items if (view := guild_view(item))]
            if research and views != ["introduction", "guild"]:
                yield f"- {side} spell research", "invalid", "expected the introduction followed by the guild", "", ""
            if not research and views != ["ordinary"]:
                yield f"- {side} mage guild", "invalid", "expected the ordinary guild once", "", ""
        if town_help:
            prompts = [item.text for item in items if item.what == "dialog"]
            if (prompts.count("Only a visiting Hero in the Castle can do it.") != 4 or
                    sum(text.startswith("{Fort} ") for text in prompts) != 2):
                yield f"- {side} town help", "invalid", "expected four refusals and two Fort views", "", ""
    menus = [next((p for p in items if p.what == "window TGameTypeWindow"), None) for items in (left, right)]
    backgrounds = None
    previous = 0
    for one, two in pairs(left, right):
        taken = one or two
        what = f"{'' if one else 'p'}{taken.number} {taken.what}" + (f" \"{taken.text}\"" if taken.text else "")
        paths = [t and path_of(folder, name, t) for folder, name, t in zip(folders, files, (one, two))]
        names = [path.name if path else "" for path in paths]
        try:
            data = [path and read(path) for path in paths]
        except InvalidPicture as error:
            yield what, "invalid", str(error), *names
            continue
        blank = [side for side, picture in zip(("original", "port"), data) if picture and empty(picture)]
        if blank:
            yield what, "empty", "in the " + " and in the ".join(blank), *names
            continue
        if not one or not two:
            yield what, "only in the " + ("original" if one else "port"), "", *names
            continue
        a, b = data
        checked, undefined, verified, error_text = set(), set(), "", ""
        # Some dialogs over the menu also leave the labels completely
        # visible. For a dialog covering them, compare every pixel as usual.
        on_menu = taken.what == "window TMainMenu"
        if on_menu or all(menu and menu.number > t.number for menu, t in zip(menus, (one, two))):
            try:
                if backgrounds is None:
                    if not all(menus):
                        raise InvalidPicture("missing game type menu for the version check")
                    backgrounds = [read(path_of(folder, name, menu)) for folder, name, menu in zip(folders, files, menus)]
                required = on_menu or taken.text.startswith("ERA.BattleQueue requires a minimum resolution")
                checked = menu_versions(a, b, backgrounds, required=required)
                if checked:
                    verified = "verified original and port version labels"
            except InvalidPicture as error:
                error_text = str(error)
        # A window can have identical pixels and still open at the wrong
        # time. Ignore unpaired frames when checking relative order.
        if two.number <= previous:
            order = f"out of order in the port (frame {two.number} before {previous})"
            error_text = f"{error_text}, {order}" if error_text else order
        previous = two.number
        guide = case in GUIDE_CASES and one.number == 1
        if guide:
            try:
                if one != GUIDE_OPEN or two != GUIDE_OPEN:
                    raise InvalidPicture("expected the English quick guide on the first F1")
                checked, verified = guide_endings(a, b)
            except InvalidPicture as error:
                error_text = str(error)
        if research and (view := guild_view(one)) in ("introduction", "guild") and view == guild_view(two):
            try:
                checked, undefined = guild_resources(a, b)
                verified = (f"verified mage guild amounts, srm_bg.png and default.pcx, "
                            f"{len(undefined)} undefined original pixels from default.pcx overread "
                            "(y=565..577, x=1029-32*(y-556)..744, excluding digits)")
            except InvalidPicture as error:
                error_text = str(error)
        overview = mithril and taken.what == "window TOverviewWindow"
        if not guide and not checked and not error_text and (a != b or overview or balance or group_gold):
            try:
                if balance and (overview or taken.what == "map resources"):
                    checked, verified = check_balance(a, b, overview, *balance)
                else:
                    checked, verified = gold_amount(a, b, grouped=group_gold)
                if overview:
                    checked.update(overview_mithril(a, b))
                    verified = (verified + ", " if verified else "") + "verified Mithril icon and zero"
            except InvalidPicture as error:
                error_text = str(error)
        if not error_text and wallpapers and taken.what in wallpapers:
            try:
                wallpaper = verify_wallpaper(a, b, wallpapers[taken.what])
                verified = ", ".join(filter(None, (verified, wallpaper)))
            except InvalidPicture as error:
                error_text = str(error)
        if a == b and not error_text:
            share(*paths)
            yield what, "equal", verified, *names
            continue
        boxes, count, seen, shown = differing(a, b, exact=exact or guide, checked=checked | undefined)
        if not boxes and error_text:
            yield what, "differs", error_text, *names
            continue
        if checked and not boxes:
            details = verified + (f", {count} other pixels alike" if count else "")
            yield what, "undefined" if undefined else "accepted", details, *names
            continue
        if not boxes:
            yield what, "alike", f"{count} pixels", *names
            continue
        places = " ".join("{},{} {}x{}".format(*box) for box in boxes[:8]) + (f" and {len(boxes) - 8} more" if len(boxes) > 8 else "")
        picture = output / f"{title}.{taken.number:03}.png"
        write_panels(picture, [a, b, shown], around(boxes))
        total = f" ({count} before tolerances)" if count != seen else ""
        details = f"{seen} pixels at {places}{total}: {picture.name}"
        yield what, "differs", ", ".join(filter(None, (error_text, verified, details))), *names


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("file")
    parser.add_argument("case")
    parser.add_argument("number", help="as in the report, p7 for one that is only in the port")
    parser.add_argument("output", type=Path)
    parser.add_argument("--side", choices=("original", "port"))
    parser.add_argument("--at", default=f"0,0,{WIDTH},{HEIGHT}", help="x,y,width,height")
    parser.add_argument("--zoom", type=int, default=1)
    args = parser.parse_args()
    import oracle
    with open(oracle.WORK / f"pictures/{args.file}.tsv", encoding="utf-8") as file:
        rows = [row for row in csv.DictReader(file, delimiter="\t")
                if row["case"] == args.case and row["picture"].split()[0] == args.number]
    if not rows:
        parser.error("the last comparison has no such picture")
    row = rows[0]
    run = oracle.WORK / "runs" / (row.get("run") or args.file)
    try:
        data = [read(run / side / row[side])
                for side in ("original", "port") if args.side in (None, side) and row[side]]
    except InvalidPicture as error:
        parser.error(str(error))
    if not data:
        parser.error("no picture for that side")
    if len(data) == 2:
        data.append(differing(*data, exact=True)[-1])
    write_panels(args.output, data, tuple(map(int, args.at.split(","))), args.zoom)


if __name__ == "__main__":
    sys.exit(main())
