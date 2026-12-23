r"""button_layers - put a release's menu buttons on the title a language shows.

The buttons of the main menu and of the new game menu are not cut out.
Each holds a piece of the title picture it was made for, with the shadows
and the light of its highlighted state mixed into it:

    title picture of the release      its button           Complete's title
    + - - - - - - - - - - - - - +   +-------------+    + - - - - - - - - +
    :  dark green               :   |dark ART dark|    :  red            :
    + - - - - - - - - - - - - - +   |dark    dark |    + - - - - - - - - +
                                    +-------------+

On another title it shows as a dark plate, and what is cut from it by color
keeps specks of the old title at every soft edge. So nothing soft is taken
from it. A button is built again from its layers:

        letters              the release's own, solid pixels as they are
        their shadow         from their shape, by the law below
        the icon             its plate (button_plates.py): the same drawing
                             in all releases, without words
        the light            around both when highlighted, by the law below
        the title            the one the language shows

    normal, pressed   (1 - a) * shade * (K * title + A)  +  a * letters
    highlighted       the same with the light between the title and the icon

    a      how solid a letter is there
    K, A   the plate: how much of the title comes through, what it adds
    shade  what the letters' shadow leaves

Where the icon is solid no title comes through it, so there the release's
own pixels are right as they are, and are taken.

The laws were fitted to Complete's English buttons, whose layers are known
exactly: the same words stand on four titles (Complete, Armageddon's Blade,
Restoration of Erathia, Shadow of Death), and what does not change with the
title is not the title. The proof is made with the English Shadow of Death:
its words put on Complete's title are Complete's English buttons
(docs/localization.md).
"""
import collections
import warnings

import numpy

import pictures

SPECIAL = pictures.SPECIAL_COLORS   # the first palette index a pixel may take
REACH = 14               # how far distance() looks
EDGE = 16                # room around a button for its plate (button_plates.py)
MARGIN = 46              # room around it for the longest words
# The normal, pressed and highlighted states (button.h). The frame between
# them is not drawn; it repeats one of the others.
NORMAL, PRESSED, UNUSED, HIGHLIGHTED = range(4)


# --- Small image tools ----------------------------------------------------

def shifted(a, dx, dy):
    """a moved right by dx and down by dy, zeros coming in."""
    out = numpy.zeros_like(a)
    h, w = a.shape[:2]
    if abs(dx) < w and abs(dy) < h:
        out[max(0, dy):h + min(0, dy), max(0, dx):w + min(0, dx)] = \
            a[max(0, -dy):h - max(0, dy), max(0, -dx):w - max(0, dx)]
    return out


def distance(mask, reach=REACH):
    """How far each pixel is from the mask, reach + 1 for farther ones."""
    out = numpy.full(mask.shape, reach + 1.0)
    for dy in range(-reach, reach + 1):
        for dx in range(-reach, reach + 1):
            length = (dx * dx + dy * dy) ** 0.5
            if length <= reach:
                out[shifted(mask, dx, dy) & (out > length)] = length
    return out


def count_around(mask):
    """How many of the nine pixels at and around each one are in the mask."""
    return sum(shifted(mask.astype(int), dx, dy) for dx in (-1, 0, 1) for dy in (-1, 0, 1))


def pieces(seeds, mask, size=60):
    """The connected parts of the mask with fewer than `size` pixels, all
    of them in `seeds`."""
    left = mask.copy()
    found = []
    for y, x in zip(*numpy.nonzero(seeds)):
        if not left[y, x]:
            continue
        part, stack = [], [(y, x)]
        left[y, x] = False
        while stack:
            at = stack.pop()
            part.append(at)
            for b, a in ((at[0] + 1, at[1]), (at[0] - 1, at[1]),
                         (at[0], at[1] + 1), (at[0], at[1] - 1)):
                if 0 <= b < mask.shape[0] and 0 <= a < mask.shape[1] and left[b, a]:
                    left[b, a] = False
                    stack.append((b, a))
        if len(part) < size and all(seeds[at] for at in part):
            found.append(tuple(numpy.array(part).T))
    return found


def parts(mask):
    """The number of the connected part each pixel of the mask is in, 0
    outside: the highest number of a part spreads along its rows, columns."""
    numbers = numpy.where(mask, numpy.arange(1, mask.size + 1).reshape(mask.shape), 0)
    while True:
        spread = numbers
        for flip in (slice(None), slice(None, None, -1)):
            for turned in (False, True):
                values = (spread.T if turned else spread)[flip].copy()
                inside = (mask.T if turned else mask)[flip]
                for row in range(1, len(values)):
                    joined = inside[row] & inside[row - 1]
                    values[row] = numpy.where(joined, numpy.maximum(values[row], values[row - 1]),
                                              values[row])
                values = values[flip]
                spread = values.T if turned else values
        if (spread == numbers).all():
            return numbers
        numbers = spread


def outline(mask, depth=3):
    """The outermost pixels of a mask."""
    inner = mask
    for _ in range(depth):
        inner = inner & shifted(inner, 1, 0) & shifted(inner, -1, 0) \
            & shifted(inner, 0, 1) & shifted(inner, 0, -1)
    return mask & ~inner


def blurred(values, width, dx=0., dy=0., far=3.):
    """Spread by a bell curve of this width, moved by (dx, dy), that ends
    after `far` widths."""
    reach = int(numpy.ceil(far * width + max(abs(dx), abs(dy))))
    steps = numpy.arange(-reach, reach + 1)
    padded = numpy.pad(values.astype(numpy.float32), reach)
    height, wide = values.shape

    def weights(move):
        curve = numpy.exp(-(steps - move) ** 2 / (2 * width * width))
        return (curve / curve.sum())[::-1].astype(numpy.float32)
    rows = sum(w * padded[:, at:at + wide] for at, w in enumerate(weights(dx)))
    return sum(w * rows[at:at + height] for at, w in enumerate(weights(dy)))


def smeared(values, across, down):
    """The sum around each pixel, by bell curves of another width across
    than down."""
    for axis, width in ((1, across), (0, down)):
        reach = min(24, int(numpy.ceil(3 * width)))
        steps = numpy.arange(-reach, reach + 1)
        room = [(0, 0), (0, 0)]
        room[axis] = reach, reach
        padded = numpy.pad(values.astype(numpy.float32), room)
        size = values.shape[axis]
        values = sum(numpy.float32(w) * padded.take(range(at, at + size), axis)
                     for at, w in enumerate(numpy.exp(-steps ** 2 / (2. * width * width))))
    return values


# --- Places ---------------------------------------------------------------

def best_shift(score, around, reach):
    """The (x, y) near `around` with the lowest score."""
    found = min(((score(x, y), abs(x - around[0]) + abs(y - around[1]), x, y)
                 for y in range(around[1] - reach, around[1] + reach + 1)
                 for x in range(around[0] - reach, around[0] + reach + 1)), key=lambda f: f[:2])
    return found[2:]


def made_at(title, indices, rgb, drawn, reach=24):
    """Where on its title a button was made: the place where the pixels
    along its outline continue the title best. Releases drew some buttons
    a few pixels beside it."""
    ys, xs = numpy.nonzero(outline(indices != 0))
    step = max(1, len(ys) // 600)
    ys, xs = ys[::step], xs[::step]
    values = rgb[ys, xs]
    height, width = title.shape[:2]

    def score(x, y):
        if not (0 <= x <= width - indices.shape[1] and 0 <= y <= height - indices.shape[0]):
            return 1e9
        return float(numpy.minimum(numpy.abs(title[y + ys, x + xs] - values).sum(1), 60).mean())
    place = best_shift(score, drawn, reach)
    # On a black or even part of the title every place fits.
    return place if score(*place) < min(0.85 * score(*drawn), score(*drawn) - 1) else drawn


def cut(picture, x, y, width, height):
    """A piece of a picture; beyond its edge the edge goes on."""
    ys = numpy.clip(numpy.arange(y, y + height), 0, picture.shape[0] - 1)
    xs = numpy.clip(numpy.arange(x, x + width), 0, picture.shape[1] - 1)
    return picture[ys[:, None], xs].astype(numpy.float32)


# --- The laws of the shadow and the light ---------------------------------

# Two shadows under each letter, each (depth, density, width, right, down):
# a narrow dark one and a wide soft one.
Shadow = collections.namedtuple('Shadow', 'depth density width right down')
SHADE = Shadow(0.749, 1.863, 1.142, 1.284, 1.575), Shadow(0.683, 2.452, 2.173, 1.800, 2.274)
# A white light around: how strong, how dense, how wide, how fast it fades,
# and after how many widths it ends. That of the buttons goes twelve pixels
# out and ends without an edge.
Light = collections.namedtuple('Light', 'strength density width power far')
GLOW = Light(0.8, 4., 2., 0.2, 5.)
# The same around the words of the strips.
STRIP_SHADE = Shadow(0.832, 1.668, 0.886, 1.127, 1.149), Shadow(0.134, 1.439, 3.973, 1.097, 2.725)
STRIP_GLOW = Light(0.853, 2.829, 2.333, 0.242, 3.)


def shade(alpha, law=SHADE):
    """How dark the shadow of a drawing makes what is under it, 0 to 1."""
    left = 1.
    for one in law:
        left = left * (1 - one.depth * numpy.minimum(
            1, one.density * blurred(alpha, one.width, one.right, one.down)))
    return 1 - left


def glow(alpha, law=GLOW, least=0.05):
    """How much of the light around a drawing covers what is under it."""
    light = law.strength * numpy.minimum(
        1, law.density * blurred(alpha, law.width, far=law.far)) ** law.power
    # It fades out over the last tenth.
    return numpy.where(light < 2 * least, numpy.maximum(0, 2 * light - 2 * least), light)


# --- Letters --------------------------------------------------------------

def letters_of(seen, title, k, a):
    """(the pixels that are letters, those with a letter's color): golden or
    white, and neither the plate nor the plate in a shadow."""
    plate = k[..., None] * title + a
    left = numpy.clip((seen * plate).sum(2) / numpy.maximum((plate * plate).sum(2), 1), 0, 1)
    off = numpy.abs(seen - left[..., None] * plate).max(2)
    red, green, blue = seen[..., 0], seen[..., 1], seen[..., 2]
    # Gold has more green than the red title.
    golden = (red - blue > 18) & (green > blue) & (green > .55 * red)
    white = (seen.min(2) > 190) & (red >= blue - 4)
    found = (off > 30) & (seen.max(2) > 70) & (golden | white) \
        & (numpy.abs(seen - title).max(2) > 8)
    thin = found & (count_around(found) >= 2)
    sure = found & (count_around(found) >= 4)
    for _ in range(14):         # a thin stroke on a solid part is a letter too
        grown = sure | (thin & (count_around(sure) > 0))
        if (grown == sure).all():
            break
        sure = grown
    alike = sure.copy()
    for y in numpy.nonzero(sure.sum(1) >= 6)[0]:
        rows = range(max(0, y - 1), min(len(seen), y + 2))
        colors = numpy.concatenate([seen[row][sure[row]] for row in rows])
        colors = colors[::max(1, len(colors) // 60)]
        away = numpy.abs(seen[y][:, None] - colors[None]).max(2)
        alike[y] |= numpy.sort(away, 1)[:, :3].max(1) < 14
    return sure, alike


def color_of(seen, core):
    """(the color of the drawing at every pixel, where it is known): from its
    solid pixels nearby, first those of its own row, as letters are painted
    in rows."""
    colors = numpy.zeros(seen.shape)
    missing = numpy.ones(core.shape, bool)
    for across, down in ((1.6, .6), (5, .7), (12, 1.5), (60, 4)):
        count = smeared(core, across, down)
        mean = numpy.stack([smeared(seen[..., c] * core, across, down) for c in range(3)], 2) \
            / numpy.maximum(count, 1e-9)[..., None]
        found = missing & (count > .4)
        colors[found] = mean[found]
        missing &= ~found
    return colors, ~missing


def told_by_light(normal, highlighted, k, sure):
    """The letters on an icon of nearly their color: in the light around the
    button either they turn pale and the icon stays, or they stay and the
    icon's colors move a little."""
    inside = distance(k > .3, 4) > 3
    moved = numpy.abs(highlighted - normal).max(2)
    ours, icon = moved[inside & sure], moved[inside & (distance(sure, 4) > 3)]
    none = numpy.zeros(k.shape, bool)
    if len(ours) < 50 or len(icon) < 50:
        return none
    ours, icon = numpy.median(ours), numpy.median(icon)
    bright = inside & (normal.max(2) > 85)
    if ours > 30 and icon < .5 * ours:
        told = bright & (moved > max(.6 * ours, icon + 12))
    elif ours < 4 and icon > 5:
        told = bright & (moved < .4 * icon)
        told &= count_around(told) >= 6
    else:
        return none
    # What hangs together with a letter is one of its strokes.
    number = parts(told | sure & inside)
    return told & numpy.isin(number, numpy.unique(number[sure & told]))


def letters(seen, titles, k, a, within=True, law=SHADE, on_rows=False, told=False):
    """(alpha, colors, core): the letters of pictures that show the same words
    on several titles, or on one.

        seen = (1 - alpha) * shade(alpha) * plate + alpha * color

    is solved for alpha and for what is left of the plate; the second is drawn
    to the law. within: where letters can be. on_rows: the icon was resized, so
    its plate is only about right; on it only what is on the rows of the words
    beside it is a letter, and what is told to be one."""
    plates = [k[..., None] * title + a for title in titles]
    mean = numpy.mean(seen, 0)
    sure = numpy.mean([letters_of(one, title, k, a)[0]
                       for one, title in zip(seen, titles)], 0) > .5
    sure &= within
    if on_rows:
        rows = numpy.nonzero((sure & (distance(k < .6, 3) > 2)).sum(1) >= 4)[0]
        accent = numpy.zeros(k.shape, bool)
        if len(rows) > 7:
            red, green, blue = mean[..., 0], mean[..., 1], mean[..., 2]
            y = numpy.arange(len(k))[:, None]
            accent = sure & (red - blue > 95) & (green - blue > 60) \
                & (y >= rows.min() - 9) & (y < rows.min())
            sure &= ((y >= rows.min()) & (y <= rows.max())) | accent
        # The strokes over a jaw of their color: from side to side of a row,
        # and the dots of an umlaut with the dark around them.
        near = [(shifted(sure, side * step, 0), shifted(mean, side * step, 0))
                for side in (1, -1) for step in (1, 2)]
        like = [there & (numpy.abs(there_color - mean).max(2) < 45) for there, there_color in near]
        sure |= (like[0] | like[1]) & (like[2] | like[3]) | told
        rim = (distance(accent, 3) <= 1.5) & (mean.max(2) < 60)
        solid = (k < .5) & (sure | rim)
    core = sure & (count_around(sure) >= 8)
    color, known = color_of(mean, core)
    zone = known & (distance(sure, 3) <= 2.3)
    color2 = (color * color).sum(2) * len(seen)
    both = sum((plate * color).sum(2) for plate in plates)
    plate2 = sum((plate * plate).sum(2) for plate in plates)
    on_plate = sum((one * plate).sum(2) for one, plate in zip(seen, plates))
    on_color = sum((one * color).sum(2) for one in seen)
    drawn = 1500. * len(seen)
    alpha = core.astype(float)
    for _ in range(4):
        left = (1 - alpha) * (1 - shade(alpha, law))
        determinant = numpy.maximum((plate2 + drawn) * (color2 + 1) - both * both, 1)
        first, second = on_plate + drawn * left, on_color
        rest = ((color2 + 1) * first - both * second) / determinant
        alpha = ((plate2 + drawn) * second - both * first) / determinant
        alpha = numpy.where(rest < 0, on_color / (color2 + 1), alpha)
        alpha = numpy.where(zone, numpy.clip(alpha, 0, 1), 0)
        alpha[alpha < .06] = 0
        alpha[core] = numpy.maximum(alpha[core], .97)
        if on_rows:
            alpha[solid] = .97
    if on_rows:
        color = numpy.where(solid[..., None], mean, color)
    return alpha, color, core


# --- Icons ----------------------------------------------------------------

def solid_plate(k, a, votes):
    """A plate for drawing, with MARGIN around the button: no pinholes in the
    middle of the icon, and nothing that hangs on nothing beside it. Where few
    releases show the icon's shadow, it follows the law instead: what they
    show there is mostly the shadow of their letters."""
    full = (k < .2).astype(float)
    share = smeared(full, 1.6, 1.6) / smeared(numpy.ones(k.shape), 1.6, 1.6)
    k = numpy.where((share > .72) & (k < .45), numpy.minimum(k, .03), k)
    k, a = without_loose(k, a)
    alpha = icon_alpha(k, a)
    law = 1 - shade(alpha)
    few = 3.6 if votes.max() > 7 else .9 * votes.max()
    k, a = without_hairs(k, a, votes < few)
    unsure = numpy.clip((few - votes) / 1.5, 0, 1) * (
        (alpha < .05) & (a.max(2) < 45) & (k > .3))
    k = numpy.clip(k + unsure * (numpy.clip(k, law - .05, law + .05) - k), 0, 1)
    k, a = without_loose(k, a * (1 - unsure)[..., None])
    room = (MARGIN - EDGE,) * 2
    return numpy.pad(k, (room, room), constant_values=1), \
        numpy.pad(a, (room, room, (0, 0))), \
        numpy.pad(votes, (room, room), constant_values=votes.max())


def without_hairs(k, a, unsure):
    """Hairs and holes a pixel wide in the icon's shadow, where few releases
    show it: the middle of the nine pixels takes their place."""
    dark = unsure & (a.max(2) < 45)
    middle = numpy.median([shifted(k, x, y) for x in (-1, 0, 1) for y in (-1, 0, 1)], 0)
    odd = dark & (numpy.abs(k - middle) > .1)
    return numpy.where(odd, middle, k), a


def without_loose(k, a):
    """A plate without the small parts beside the icon."""
    numbers = parts((k < .93) | (a.max(2) > 14))
    names, counts = numpy.unique(numbers[numbers > 0], return_counts=True)
    kept = [name for name, count in zip(names, counts)
            if count > 80 and (k[numbers == name] < .1).sum() > 25]
    bare = (k > .93) & (a.max(2) <= 14) | (numbers > 0) & ~numpy.isin(numbers, kept)
    k = numpy.where(bare, 1, k)
    return k, numpy.where(bare[..., None] | (k >= 1)[..., None], 0, a)


def resized(k, a, size):
    """A plate with its icon at the size of a release: (width, height, x, y)
    as factors and a move about the middle. Each pixel is the mean of what it
    covers."""
    def weights(count, factor, move):
        middle = count / 2
        at = (numpy.arange(count) + .5 - middle - move) / factor + middle - .5
        near = numpy.maximum(0, 1 - numpy.abs(at[:, None] - numpy.arange(count)[None])
                             / max(1, 1 / factor))
        return (near / numpy.maximum(near.sum(1, keepdims=True), 1e-9)).astype(numpy.float32)
    wide, high, x, y = size
    both = numpy.concatenate([1 - k[..., None], a], 2).astype(numpy.float32)
    both = numpy.tensordot(weights(k.shape[0], high, y), both, 1)
    both = numpy.tensordot(weights(k.shape[1], wide, x), both, ((1,), (1,))).transpose(1, 0, 2)
    return 1 - both[..., 0], both[..., 1:]


def dark(k, a):
    """What is black in a plate: a black part of the icon, or deep shadow."""
    return (k < .2) & (a.max(2) < 45)


def rim(k, a):
    """What is black beside the icon: its edge, or its deepest shadow."""
    return dark(k, a) & (distance(k > .12, 4) <= 3) & (distance(k > .6, 9) <= 8)


def icon_alpha(k, a, black=None):
    """How solid the icon itself is, without its shadow. black: how solid it
    is where it is dark(), if that is known; else a rim() is shadow."""
    solid = k < .06
    color, _ = color_of(a, solid)
    light = a.max(2)
    edge = numpy.clip(light / numpy.maximum(color.max(2), 60), 0, 1)
    smoke = (1 - k) * numpy.clip((light / numpy.maximum(1 - k, .05) - 30) / 50, 0, 1)
    alpha = numpy.where(solid, 1, numpy.minimum(
        1 - k, numpy.where(distance(solid, 3) <= 2.5, edge, smoke)))
    if black is None:
        alpha = numpy.where(rim(k, a), 0, alpha)
    else:
        alpha = numpy.where(dark(k, a), black * (1 - k), alpha)
    return numpy.where(alpha < .12, 0, alpha)


def shining(alpha):
    """What the light of a highlighted button goes around. Of the candle's own
    light, a wide disc that is nowhere solid, only the middle shines."""
    faint = (alpha < .75) & (distance(alpha > .9, 3) > 1.5)
    disc = faint & (distance(alpha < .12, 6) > 4)
    disc = faint & (distance(disc, 8) <= 7)
    return numpy.where(disc, numpy.clip(alpha - .35, 0, 1), alpha)


def solved(seen, titles):
    """(K, A, the spread of the titles) of pictures that show the same on
    several titles: by least squares."""
    middle, ground = seen.mean(0), titles.mean(0)
    spread = ((titles - ground) ** 2).sum((0, 3))
    k = ((seen - middle) * (titles - ground)).sum((0, 3)) / numpy.maximum(spread, 1)
    k = numpy.clip(k, 0, 1)
    return k, middle - k[..., None] * ground, (spread / len(seen)) ** .5


class Button:
    """Complete's button: its icon on any title, the light around it, and
    where its English pixels show the icon and no letter."""

    def __init__(self, plates, key):
        self.sets, self.key = plates.sets, key
        self.plates = {state: plates.plate(key, state) for state in 'np'}
        self.alpha, self.shadow, self.added = plates.lit(key)
        self.shining = shining(self.alpha)
        self.votes = {state: plates.votes(key, state) for state in 'np'}
        self.english, self.clear = {}, {}
        for state in 'np':
            seen, title = self.sets.look('en', key, state, MARGIN)
            alpha = letters([seen], [title], *self.plates[state], plates.sets.within(key, 'en'))[0]
            self.english[state] = seen, title
            self.clear[state] = (shade(alpha) < .02) & (alpha < .02)

    def lightened(self, normal, highlighted, where):
        """What the highlighted icon adds, in the way of a release: some
        lighten it, and some do not."""
        if where.sum() < 50:
            return self.added
        slope, step = numpy.polyfit(normal[where].ravel(), highlighted[where].ravel(), 1)
        return numpy.clip(slope * self.added + step * self.alpha[..., None], 0, 255)


def without_remains(seen, title, alpha, k, a, votes):
    """(K, A, where no icon is): where few releases show the plate, their
    letters can be left on it. The icon is nowhere brighter than a pixel beside
    this release's letters, and what is next to the remains takes their place."""
    left = 1 - shade(alpha)
    bright = (a * left[..., None] - seen).max(2) > 30
    remains = bright & (alpha < .02) & (left > .15) & (votes < min(3., .5 * votes.max()))
    if not remains.any():
        return k, a, remains
    good = (~remains & (alpha < .02)).astype(float)
    near = blurred(good, 1.2)
    k = numpy.where(remains & (near > .02), blurred(k * good, 1.2) / numpy.maximum(near, 1e-3), k)
    a = numpy.where(remains[..., None],
                    numpy.minimum(a, seen / numpy.maximum(left, .15)[..., None]), a)
    # What is the title there, bare or in the shadow, is none of the icon's.
    # Farther in it is an icon of that color: the blue cloth on a blue sky.
    own, only = only_title(seen, title)
    only &= remains & (distance((k > .6) & (votes >= min(3., .5 * votes.max())), 4) <= 3)
    k = numpy.where(only, numpy.clip(own / numpy.maximum(left, .15), 0, 1), k)
    return k, a * ~only[..., None], remains


def only_title(seen, title, least=0.):
    """(the share of a release's title in its pixels, where they are nothing
    else). least: how much of it must be left."""
    own = (seen * title).sum(2) / numpy.maximum((title * title).sum(2), 1)
    return own, (numpy.abs(seen - own[..., None] * title).max(2) < 10) & (own >= least) \
        & (own < 1.25) & (title.max(2) > 25) & (title.max(2) - title.min(2) > 12)


def with_title(seen, title, k, a):
    """(K, A) that explain a release's title where it comes through: a title
    with a strong color, darker by one share in all three, is no letter."""
    square = numpy.maximum((title * title).sum(2), 1)
    own = (seen * title).sum(2) / square
    through = (numpy.abs(seen - own[..., None] * title).max(2) < 10) & (own > .1) & (own < 1.1) \
        & (title.max(2) - title.min(2) > 60)
    through &= count_around(through) >= 2
    return numpy.where(through, numpy.minimum(own, 1), k), a * ~through[..., None]


def shows_title(seen, title, alpha):
    """(where a release shows its title beside its letters, how much of it is
    left there): a title with a color of its own tells that even if it is
    dark, when the pixels around agree."""
    square = numpy.maximum((title * title).sum(2), 1)
    left = 1 - shade(alpha)
    own = (seen * title).sum(2) / square
    same = (numpy.abs(seen - own[..., None] * title).max(2) < 9) & (alpha < .02) \
        & (title.max(2) > 25) & (title.max(2) - title.min(2) > 12) \
        & (own < 1.25) & (own > .3) & (left > .3)
    inside = same & (count_around(same) >= 4)
    same &= inside | (count_around(inside) >= 1)
    return same, numpy.clip(own / numpy.maximum(left, .3), 0, 1)


def in_groups(shown, k):
    """Where a release shows its title, without the single pixels inside the
    icon that are only of a color like it."""
    free = shown | (k > .3)
    return shown & ((k > .3) | (distance(free & (count_around(free) >= 7), 3) <= 1.5))


def by_own(seen, title, alpha, k, a, votes):
    """(K, A, where the icon was missing, where none is): where few releases show the plate
    and this one does, away from its letters, this one says how it is."""
    k, a, none = without_remains(seen, title, alpha, k, a, votes)
    # Other letters' remains hide the title only beside it, else the icon.
    free = (k > .6) & (votes >= min(3., .5 * votes.max()))
    inner = none & (distance(free, 4) > 3)
    square = (title * title).sum(2)
    own = numpy.clip((seen * title).sum(2) / numpy.maximum(square, 1), 0, 1)
    # A title that is nearly black says little, and a single pixel nothing.
    middle = numpy.median([shifted(own, x, y) for x in (-1, 0, 1) for y in (-1, 0, 1)], 0)
    own = numpy.where(numpy.abs(own - middle) > .08, middle, own)
    share = numpy.clip((min(4., .6 * votes.max()) - votes) / 1.5, 0, 1) \
        * ((alpha < .02) & (shade(alpha) < .1)) * numpy.clip(square / 3 / 45 ** 2 - 1.5, 0, 1)
    shadow = numpy.abs(seen - own[..., None] * title).max(2) < 20
    beside = (k > .06) & (a.max(2) < 45) & shadow
    unlike = numpy.abs(seen - k[..., None] * title - a).max(2) > 45
    # A rope or a spar that the plate lacks: from the icon on, pixel by pixel.
    other = ((votes < min(4., .65 * votes.max())) | (distance(k < .5, 4) > 3)) & (alpha < .02) & (shade(alpha) < .1) \
        & (distance(alpha > .3, 4) > 3) & ~shadow \
        & (numpy.abs(seen - k[..., None] * title - a).max(2) > 28)
    icon = other & (distance(k < .05, 3) <= 1.5)
    for _ in range(80):
        grown = other & (distance(icon, 3) <= 2.3)
        if (grown == icon).all():
            break
        icon |= grown
    icon &= count_around(icon) >= 2
    # A thin rope is half title: its color is that of its pixels that are
    # farthest from the title.
    weight = icon * numpy.abs(seen - title).max(2) ** 6
    rope = numpy.stack([blurred(weight * seen[..., c], 3.) for c in range(3)], 2) \
        / numpy.maximum(blurred(weight, 3.), 1e-6)[..., None]
    way = rope - title
    part = numpy.clip(((seen - title) * way).sum(2) / numpy.maximum((way * way).sum(2), 1), 0, 1)
    # Well inside the icon no title comes through.
    within = (k < .1) & (distance(k > .3, 4) > 2.5)
    part = numpy.where(within, 1, part)
    rope = numpy.where(within[..., None], seen, rope)
    beside &= (own > k - .12) | (distance(alpha > .3, 9) > 8)
    bare = (share > .3) & unlike & shadow & ~beside & ((own > k - .12) | (distance(alpha > .3, 9) > 8))
    bare = in_groups(bare, k)
    k = numpy.where(icon, 1 - part, numpy.where(bare, own, k + share * beside * (own - k)))
    through, how = shows_title(seen, title, alpha)
    # Darker beside a letter is its shadow: the Russian ones have it on the left.
    through &= (how > k - .12) | (distance(alpha > .3, 9) > 8)
    # Inside the icon no title shows, only a color like it.
    through &= distance(free, 6) <= 5
    # A light title is like a light shield, so on an icon it needs a color;
    # and where hardly any release shows the icon, the plate can be this title.
    colored = title.max(2) - title.min(2) > 45
    # The shadow that Complete's own buttons show stays theirs.
    through &= ~((k > .02) & (k < .97) & (a.max(2) < 15) & (votes > 1.7))
    through &= (votes < min(4., .65 * votes.max())) & ~icon & ((k > .3) | colored)
    through &= (votes < 2) & colored & (how > .85) \
        | (numpy.abs(seen - (1 - shade(alpha))[..., None] * (k[..., None] * title + a)).max(2) > 12)
    # Right beside it, a plate that hardly any other release has seen is this
    # title, a little darker: its thin strokes between two letters.
    rest = numpy.maximum(1 - shade(alpha), .15)
    left, only = only_title(seen, title, .6)
    only &= (votes < 1.2) & colored & (k < .9) & (a.max(2) > 45) & (alpha < .2) & ~icon
    for _ in range(3):
        only_now = only & (distance(free | bare | through, 4) <= 2.3)
        if (only_now <= through).all():
            break
        how = numpy.where(only_now & ~through, numpy.clip(left / rest, 0, 1), how)
        through |= only_now
    through = in_groups(through, k)
    k, bare, none = numpy.where(through, how, k), bare | through, none | through
    a = numpy.where(icon[..., None], part[..., None] * rope, numpy.where(bare[..., None], 0, a))
    icon |= inner
    return k, a, icon, none & ~icon


def pure(seen):
    """A few pixels of some releases have a color no drawing has."""
    red, green, blue = seen[..., 0], seen[..., 1], seen[..., 2]
    return (seen.max(2) >= 250) & (seen.min(2) <= 6) | (green > 225) & (red < 140) & (blue < 80)


def without_pure(seen, alpha):
    """Without a release's pure() dots beside its letters."""
    dots = pure(seen) & (alpha < .3)
    if not dots.any():
        return seen
    near = [(shifted(~dots, x, y), shifted(seen, x, y)) for x in (-1, 0, 1) for y in (-1, 0, 1)]
    count = sum(there.astype(float) for there, _ in near)
    mean = sum(there[..., None] * color for there, color in near) / numpy.maximum(count, 1)[..., None]
    return numpy.where((dots & (count > 0))[..., None], mean, seen)


def without_lone(out, unsure, clear):
    """Without the single pixels, or two or three together, that differ from
    the clear ones around them, where few releases show what is there."""
    for _ in range(2):
        around = numpy.stack([numpy.where(shifted(clear, x, y)[..., None], shifted(out, x, y), numpy.nan)
                              for x in range(-2, 3) for y in range(-2, 3)])
        with numpy.errstate(all='ignore'), warnings.catch_warnings():
            warnings.simplefilter('ignore', RuntimeWarning)     # nothing clear around
            middle = numpy.nanmedian(around, 0)
        odd = unsure & (numpy.nan_to_num(numpy.abs(out - middle)).max(2) > 55)
        lone = odd & (count_around(odd) <= 3)
        out = numpy.where(lone[..., None], numpy.nan_to_num(middle), out)
    return out


def with_own(out, seen, solid, alpha, votes, unlike=None):
    """The icon as the release has it, where no title comes through: under
    the words, which hide it in other releases, and where it is another
    drawing. Elsewhere it is the common one, without the release's specks."""
    clear = solid & (alpha < .02)
    odd = clear & (from_around(seen - out) > 60)
    speck = clear & (pure(seen) | odd & (count_around(odd) <= 2))
    good = (clear & ~speck).astype(float)
    near = numpy.stack([blurred(seen[..., c] * good, .8) for c in range(3)], 2) \
        / numpy.maximum(blurred(good, .8), 1e-3)[..., None]
    seen = numpy.where((speck & (blurred(good, .8) > .05))[..., None], near, seen)
    clear = clear.astype(float)
    here = blurred(numpy.abs(seen - out).mean(2) * clear, 2.5) \
        / numpy.maximum(blurred(clear, 2.5), .05)
    unlike = here if unlike is None else numpy.minimum(here, unlike)
    known = numpy.clip(votes - 2.2, 0, 1) * numpy.clip((22 - unlike) / 8, 0, 1) \
        * numpy.clip((distance(alpha > .02, 6) - 1) / 3, 0, 1)
    return numpy.where(solid[..., None], out + (1 - known)[..., None] * (seen - out), out), here


def from_around(off):
    """How far each pixel is from the middle of the 25 around it."""
    around = numpy.array([shifted(off, dx, dy) for dx in range(-2, 3) for dy in range(-2, 3)])
    return numpy.abs(off - numpy.median(around, 0)).max(2)


def not_black(button, alpha, seen, title):
    """How far the black beside the highlighted icon is none: where few
    releases show it, whether light falls there on this release's button."""
    votes = button.votes['n']
    added = button.plates['n'][1]
    black = rim(*button.plates['n']) & (added.max(2) - added.min(2) < 12) \
        & (button.alpha > .05) & (alpha < .02) & (votes < min(3., .5 * votes.max())) \
        & (distance(button.plates['n'][0] > .6, 5) <= 4.5)
    light = glow(1 - (1 - button.shining * ~black) * (1 - alpha))
    lit = ((1 - shade(alpha)) * (1 - button.shadow))[..., None] \
        * (title * (1 - light[..., None]) + 255 * light[..., None])
    there = numpy.clip((seen * lit).sum(2) / numpy.maximum((lit * lit).sum(2), 1), 0, 1)
    # Pixels next to each other decide together: a single one is a speck.
    told = (black & (lit.max(2) > 50)).astype(float)
    # What is there has to be the lit title, and not a skull of another size.
    there *= numpy.abs(seen - there[..., None] * lit).max(2) < 22
    there = blurred(there * told, 1.) / numpy.maximum(blurred(told, 1.), 1e-3)
    return black * numpy.clip(3 * there - .9, 0, 1)


def lit_on(button, alpha, ground, added, more=False, less=False):
    """The highlighted button without its letters, whose shape is `alpha`; its
    icon adds `added`. more: where the icon is, too; less: where it is not.
    A white light around both lies on the title, on it what is left there of
    the icon's shadow, and on that the icon:

        . . : : : : : . .    :  light
        . : : /\\ : : : .    #  shadow on the light
        : :NEW GAME## : :
        . : : \\/## : : . .    .  title                               """
    there = 1. - numpy.asarray(less)
    light = glow(1 - (1 - numpy.maximum(button.shining * there, more)) * (1 - alpha))[..., None]
    left = ((1 - numpy.maximum(button.alpha * there, more)) * (1 - button.shadow * there))[..., None]
    return left * (ground * (1 - light) + 255 * light) + added * (there * numpy.ones(alpha.shape))[..., None]


def recomposed(button, names, ground, on_complete):
    """([normal, pressed, highlighted], where the drawing is): the words of
    these sets on the icon, on `ground`. on_complete: the ground is the piece
    of Complete's title that the English button was made for."""
    sets, key = button.sets, button.key
    size = sets.places[key][names[0]].size
    shots, found, icons = {}, {}, {}
    for state in 'nph':
        seen, titles = zip(*(sets.look(name, key, state, MARGIN) for name in names))
        shots[state] = numpy.mean(seen, 0)
        if state != 'h':
            k, a = button.plates[state]
            if size:
                k, a = resized(k, a, size)
            else:
                k, a = with_title(shots[state], numpy.mean(titles, 0), k, a)
            told = False
            if size:
                if state == 'n':
                    lit = sets.look(names[0], key, 'h', MARGIN)[0]
                    sure = letters_of(shots['n'], numpy.mean(titles, 0), k, a)[0]
                    light = sure, told_by_light(shots['n'], lit, k, sure)
                    told = light[1]
                else:           # the same letters, a little aside
                    sure = letters_of(shots['p'], numpy.mean(titles, 0), k, a)[0]
                    told = shifted(light[1], *max(
                        ((x, y) for x in range(-2, 3) for y in range(-2, 3)),
                        key=lambda by: (sure & shifted(light[0], *by)).sum()))
            found[state] = letters(seen, titles, k, a, sets.within(key, names[0]),
                                   on_rows=bool(size), told=told) + (k,)
            shots[state] = without_pure(shots[state], found[state][0])
            icons[state] = button.plates[state] + (numpy.zeros(k.shape, bool),) * 2
            if not size:
                icons[state] = by_own(shots[state], numpy.mean(titles, 0), found[state][0],
                                      *button.plates[state], button.votes[state])
    found['h'] = found['n']
    states, drawing = [], numpy.zeros(ground.shape[:2], bool)
    for state in 'nph':
        seen = shots[state]
        alpha, color, core, own_k = found[state]
        shadow = shade(alpha)
        if state == 'h':
            color = color_of(seen, core)[0]
            more, less = icons['n'][2:]
            less = numpy.maximum(less, not_black(button, alpha, seen, numpy.mean(titles, 0)))
            solid = (button.alpha > .95) & (button.plates['n'][0] < .05) & (less < .5) \
                & ~rim(*button.plates['n'])
            clear = solid & (own_k < .02) & (shadow < .02) & (alpha < .02)
            added = button.lightened(shots['n'], seen, clear)
            own = seen / numpy.maximum(1 - shadow, .15)[..., None]
            plate = lit_on(button, alpha, ground, numpy.where(more[..., None], own, added), more, less)
        else:
            k, a = icons[state][:2]
            plate = k[..., None] * ground + a
            solid = (button.plates[state][0] < .05) & (k < .05)
            complete, title = button.english[state]
            sharp = button.clear[state] & (solid | (on_complete & (k < .97)))
            plate = numpy.where(sharp[..., None], complete + k[..., None] * (ground - title), plate)
        ink = numpy.where(((alpha > .96) & (~pure(seen) | bool(size)))[..., None], seen, color)
        out = ((1 - alpha) * (1 - shadow))[..., None] * plate + alpha[..., None] * ink
        votes = button.votes['n' if state == 'h' else state]
        if not size:
            out = without_lone(out, (alpha < .02) & (votes < min(3., .5 * votes.max())), alpha < .02)
            # A drawing that is the common one is that in the light as well.
            old = (state != 'h') & (votes > 1.7) & only_title(seen, numpy.mean(titles, 0), .3)[1]
            out, here = with_own(out, seen, solid & ~old, alpha, votes,
                                 unlike if state == 'h' else None)
            unlike = here if state == 'n' else unlike
        states.append(numpy.clip(out, 0, 255))
        drawing |= solid | (alpha > .5)
    return states, drawing


# --- The strips of words --------------------------------------------------

def strip_letters(strip, ground, on_rows):
    """How solid the letters of a strip are: golden, and not the ground.
    on_rows: the ground has gold of its own, above and below the words."""
    red, green, blue = strip[..., 0], strip[..., 1], strip[..., 2]
    golden = (red - blue > 18) & (green - blue > 6) & (red >= green - 2) & (red > 60) \
        & (numpy.abs(strip - ground).max(2) > 25)
    golden &= count_around(golden) >= 4
    golden |= count_around(golden) >= 6
    if on_rows:
        count = golden.sum(1)
        rows = numpy.nonzero(count > .35 * count.max())[0]
        rows = max(numpy.split(rows, numpy.nonzero(numpy.diff(rows) > 1)[0] + 1), key=len)
        golden[:max(0, rows.min() - 1)] = False
        golden[rows.max() + 2:] = False
    return golden.astype(numpy.float32)


def strip_layers(strip, ground, on_rows=False):
    """(K, A) of a strip: words in a white light on a piece of a title.

        | title | light mixed with it | light alone | letter |
          K = 1    0 < K < 1            K near 0      K = 0

    Beside the letters the light is dense, and the release's own pixels are
    right. Farther out they hold the old title; there the light is white, so
    whatever has a color is not it."""
    alpha = strip_letters(strip, ground, on_rows)
    away = distance(alpha > .5, 6)
    far = away > 1.5
    shadow, best = 1 - shade(alpha, STRIP_SHADE), None
    # The releases made their light by the same rule, with other sizes.
    for strength in (.6, .7, .853, 1.):
        for width in (1.2, 1.7, 2.333, 3.):
            light = glow(alpha, STRIP_GLOW._replace(strength=strength, width=width), .02)
            k = (1 - alpha) * shadow * (1 - light)
            white = 255 * (1 - alpha) * shadow * light
            error = numpy.abs(k[..., None] * ground + white[..., None] - strip).max(2)[far].mean()
            if best is None or error < best[0]:
                best = error, k, white
    _, k, white = best
    k = numpy.where(far, k, numpy.minimum(k, .1))
    added = strip - k[..., None] * ground
    clean = numpy.clip(numpy.clip(added.mean(2), 0, 255 * (1 - k)), white - 25, white + 25)
    share = numpy.clip((away - 1.5) / 2, 0, 1)[..., None]
    return k, share * clean[..., None] + (1 - share) * added


def bitmap_of(data):
    width, height, colors = pictures.bitmap_pixels(data)[0]
    return numpy.frombuffer(colors, numpy.uint8).reshape(height, width, 3).astype(float)


# The sets with the English words, on four titles.
ENGLISH_WORDS = 'en', 'en-ab', 'roe-us', 'sod-en'


def strip_ground(sets, name, key):
    """The piece of a title that a set's strip was made on."""
    height, width = bitmap_of(sets.read(name, key)).shape[:2]

    def piece(title, place):
        x, y = place
        return sets.title(title)[y:y + height, x:x + width].astype(float)
    if name == 'ru':        # made on Complete's title, not on the Russian one
        return piece('en', STRIPS[key])
    if not name.endswith('-roe'):
        return piece(name, STRIPS[key])
    # That title got its stars after the strips were made. The English strip
    # shows it without them, and its words are known from the other titles.
    title = piece(name, ERATHIA_STRIPS)
    if any(other in sets.missing for other in ENGLISH_WORDS):
        return title
    same = [other for other in ENGLISH_WORDS if other != 'roe-us']
    k, a, _ = solved(numpy.array([bitmap_of(sets.read(other, key)) for other in same]),
                     numpy.array([piece(other, STRIPS[key]) for other in same]))
    share = numpy.clip((k - .12) / .2, 0, 1)[..., None]
    under = (bitmap_of(sets.read('roe-us', key)) - a) / numpy.maximum(k, .1)[..., None]
    return numpy.clip(share * under + (1 - share) * title, 0, 255)


def strip_on(sets, name, key, title):
    """A set's strip of words on another title."""
    strip = bitmap_of(sets.read(name, key))
    k, a = strip_layers(strip, strip_ground(sets, name, key), name.endswith('-roe'))
    height, width = strip.shape[:2]
    x, y = STRIPS[key]
    out = k[..., None] * title[y:y + height, x:x + width] + a
    return pictures.write_bitmap(
        width, height, numpy.rint(numpy.clip(out, 0, 255)).astype(numpy.uint8).tobytes())


# --- The palette ----------------------------------------------------------

def paletted(states, ground, drawing):
    """(palette, [index frames]) of states that share a mask: every pixel
    that any state changes, so that each state covers the one before it, as
    the original buttons do. The rest is transparent. The colors go by
    preference to what is outside the drawing, where a wrong one shows as
    an edge on the title."""
    changed = numpy.zeros(ground.shape[:2], bool)
    for state in states:
        changed |= numpy.abs(state - ground).max(2) > 3
    pixels = numpy.concatenate([state[changed] for state in states])
    weights = numpy.concatenate([numpy.where(drawing[changed], 1, 6)] * len(states))
    colors = clustered(pixels, 256 - SPECIAL, weights)
    palette = numpy.zeros((256, 3), int)
    palette[SPECIAL:SPECIAL + len(colors)] = numpy.rint(colors)
    frames = []
    for state in states:
        frame = numpy.zeros(changed.shape, numpy.uint8)
        frame[changed] = SPECIAL + nearest(state[changed], palette[SPECIAL:SPECIAL + len(colors)])
        frames.append(frame)
    return palette, frames


def nearest(pixels, colors):
    out = numpy.empty(len(pixels), int)
    for start in range(0, len(pixels), 4096):
        part = pixels[start:start + 4096, None, :].astype(float) - colors[None, :, :]
        out[start:start + 4096] = (part * part).sum(2).argmin(1)
    return out


def clustered(pixels, count, weights):
    """At most count colors for the pixels: median cut, then a few rounds
    of means. The same input always gives the same colors."""
    unique, where = numpy.unique(numpy.rint(pixels).astype(int), axis=0, return_inverse=True)
    weight = numpy.bincount(where.ravel(), weights)
    if len(unique) <= count:
        return unique.astype(float)
    boxes = [numpy.arange(len(unique))]
    while len(boxes) < count:
        spread = [float((weight[b] * ((unique[b] - numpy.average(
            unique[b], axis=0, weights=weight[b])) ** 2).max(1)).sum()) if len(b) > 1 else -1.0
                  for b in boxes]
        k = int(numpy.argmax(spread))
        if spread[k] < 0:
            break
        box = boxes.pop(k)
        channel = int(numpy.argmax(numpy.ptp(unique[box], axis=0)))
        box = box[numpy.argsort(unique[box, channel], kind='stable')]
        half = numpy.searchsorted(numpy.cumsum(weight[box]), weight[box].sum() / 2.0)
        half = min(max(1, int(half)), len(box) - 1)
        boxes += [box[:half], box[half:]]
    colors = numpy.array([numpy.average(unique[b], axis=0, weights=weight[b]) for b in boxes])
    for _ in range(6):
        near = nearest(unique, colors)
        for k in range(len(colors)):
            mine = near == k
            if mine.any():
                colors[k] = numpy.average(unique[mine], axis=0, weights=weight[mine])
    return colors


# --- The seam -------------------------------------------------------------

def seam(frames, palette, title, place):
    """How much a button's outermost pixels differ from the title they lie
    on: the mean over its states of the difference per channel."""
    total = []
    for frame in frames:
        edge = outline(frame != 0, 1)
        ys, xs = numpy.nonzero(edge)
        inside = (ys + place[1] < title.shape[0]) & (xs + place[0] < title.shape[1]) \
            & (ys + place[1] >= 0) & (xs + place[0] >= 0)
        ys, xs = ys[inside], xs[inside]
        total.append(numpy.abs(palette[frame[ys, xs]] - title[ys + place[1], xs + place[0]]).mean())
    return float(max(total))


# --- A release's menus ----------------------------------------------------

TITLE = 'gamselbk.pcx'

# Where the English program draws the buttons over the title: the windows of
# src/Game/mainmenu.cpp and src/Game/gametypewindow.cpp, which draw again
# only what is inside their column, and the choice of campaigns in
# src/Game/campaign.cpp. No other picture holds a piece of a background
# that the releases have in another form; tests/test_language_tools.py
# searches for them.
#
#     title 800x600
#     +---------------------+--------+--+
#     |                     | button |  |
#     |                     | button |  |
#     |                     |   ...  |  |
#     +---------------------+--------+--+
#                      left ^        ^ right
MENUS = (
    ((520, 770), {'mmenung.def': (540, 10), 'mmenulg.def': (532, 132), 'mmenuhs.def': (524, 251),
                  'mmenucr.def': (557, 359), 'mmenuqt.def': (586, 469)}),
    ((526, 776), {'gtsingl.def': (545, 4), 'gtmulti.def': (568, 120), 'gtcampn.def': (541, 233),
                  'gttutor.def': (545, 358), 'gtback.def': (582, 464)}),
    ((0, 800), {'csssod.def': (534, 8), 'cssarm.def': (486, 242), 'cssroe.def': (494, 116),
                'csscus.def': (554, 358), 'cssexit.def': (576, 464)}),
)
# The words over the title in the new game and load game menus: letters in a
# white light, on a piece of the title.
STRIPS = {'newgame.pcx': (114, 312), 'loadgame.pcx': (114, 312)}
# Where the Restoration of Erathia draws the strips.
ERATHIA_STRIPS = (51, 312)
# What is shown together must come from one release.
WINDOWS = (tuple(MENUS[0][1]), tuple(MENUS[1][1]) + tuple(STRIPS), tuple(MENUS[2][1]))
NAMES = tuple(key for _, places in MENUS for key in places) + tuple(STRIPS)
BUTTONS = {key: (place, column) for column, places in MENUS for key, place in places.items()}


# Buttons that hold a piece of another window's background, which the releases
# have as it is: src/Game/campaignwindow.cpp.
CORNERS = {'cmpscan.def': ('campback.pcx', (658, 480))}


def title_of(read, name=TITLE):
    width, height, colors = pictures.bitmap_pixels(read(name))[0]
    return numpy.frombuffer(colors, numpy.uint8).reshape(height, width, 3).astype(float)


def button_of(data):
    """(palette, [index frames], names) of a button's four frames."""
    _, palette, frames = pictures.sprite_frames(data)
    palette = numpy.frombuffer(palette, numpy.uint8).reshape(256, 3).astype(float)
    return palette, [numpy.frombuffer(f[4], numpy.uint8).reshape(f[3], f[2]) for f in frames], \
        [f[1] for f in frames]


def strip_seam(data, title, place):
    strip = bitmap_of(data)
    edge = numpy.ones(strip.shape[:2], bool)
    edge[1:-1, 1:-1] = False
    x, y = place
    return float(numpy.abs(strip - title[y:y + len(strip), x:x + strip.shape[1]])[edge].mean())


def seam_of(data, title, place):
    palette, frames, _ = button_of(data)
    return seam([frames[i] for i in (NORMAL, PRESSED, HIGHLIGHTED)], palette, title, place)


def on_same_ground(english, release, key):
    """(x, y, width, height) for the release's button of another size, by
    the piece of the window's background around its drawing, or None where
    it does not fit there."""
    window, place = CORNERS[key]
    if release(window) is None:
        return None
    grounds = [title_of(read, window) for read in (english, release)]
    palette, frames, _ = button_of(release(key))
    own = button_of(english(key))[1][NORMAL].shape
    height, width = frames[NORMAL].shape
    drawn = place[0] - (width - own[1]) // 2, place[1] - (height - own[0]) // 2
    x, y = made_at(grounds[1], frames[NORMAL], palette[frames[NORMAL]], drawn)
    allowed = 1.5 * seam_of(english(key), grounds[0], place)
    if x < 0 or y < 0 or x + width > 800 or y + height > 600 \
            or seam_of(release(key), grounds[0], (x, y)) > allowed:
        return None
    return x, y, width, height


def cropped(frames, left, top, place, size, column):
    """The frames from their canvas at (left, top) on the title: on the
    English button's rectangle when all of the button is inside it, or cut
    to what is drawn. (frames, None or the rectangle)."""
    ys, xs = numpy.nonzero(frames[0])
    x0, x1 = int(xs.min()) + left, int(xs.max()) + left + 1
    y0, y1 = int(ys.min()) + top, int(ys.max()) + top + 1
    x0, x1, y0, y1 = max(x0, column[0]), min(x1, column[1]), max(y0, 0), min(y1, 600)
    x, y = place
    if x0 >= x and y0 >= y and x1 <= x + size[0] and y1 <= y + size[1]:
        rectangle = (x, y) + tuple(size)
    else:
        rectangle = (x0, y0, x1 - x0, y1 - y0)
    x, y, width, height = rectangle
    out = []
    for frame in frames:
        big = numpy.zeros((height, width), numpy.uint8)
        a, b = max(x, left), min(x + width, left + frame.shape[1])
        c, d = max(y, top), min(y + height, top + frame.shape[0])
        big[c - y:d - y, a - x:b - x] = frame[c - top:d - top, a - left:b - left]
        out.append(big)
    return out, rectangle if rectangle != place + tuple(size) else None


def on_title(plates, names, shown, keys=NAMES):
    """The menu buttons and strips with the words of these sets, on the title
    of the set `shown`: {key: (picture, None or (x, y, width, height))}."""
    sets, title = plates.sets, plates.sets.title(shown)
    result, all_names = {}, names
    for key, (place, column) in BUTTONS.items():
        if key not in keys:
            continue
        names = sets.alike(key, all_names)
        # Two English buttons were made a pixel beside the place they have.
        made = sets.places[key]['en'].place
        x, y, width, height = sets.box(key, MARGIN)
        x, y = x + place[0] - made[0], y + place[1] - made[1]
        ground = cut(title, x, y, width, height)
        states, drawing = recomposed(Button(plates, key), names, ground, shown == 'en')
        palette, frames = paletted(states, ground, drawing)
        frames, rectangle = cropped(frames, x, y, place,
                                    (width - 2 * MARGIN, height - 2 * MARGIN), column)
        order = {NORMAL: 0, PRESSED: 1, UNUSED: 0, HIGHLIGHTED: 2}
        frame_names = button_of(sets.read(names[0], key))[2]
        height, width = frames[0].shape
        result[key] = (pictures.write_sprite(
            0x47, palette.astype(numpy.uint8).tobytes(),
            [(frame_names[i], width, height, frames[order[i]].tobytes()) for i in range(4)]),
            rectangle)
    for key in STRIPS:
        if key in keys:
            result[key] = strip_on(sets, all_names[0], key, title), None
    return result


def same_ground(keys, read, *titles):
    """Whether these titles agree wherever one of the buttons and strips that
    `read` gives lies. They may differ elsewhere: the Czech one has its own
    line of small print."""
    first, *others = [title_of(title) for title in titles]
    for key in keys:
        if key in STRIPS:
            (x, y), size = STRIPS[key], bitmap_of(read(key)).shape
        else:
            (x, y), size = BUTTONS[key][0], button_of(read(key))[1][0].shape
        here = slice(y, y + size[0]), slice(x, x + size[1])
        if any(not numpy.array_equal(first[here], other[here]) for other in others):
            return False
    return True


def seams(english, shown, places):
    """[(button, its seam on the title the language shows, the allowed
    one)]: no button may stand out from the title more than the worst
    English one does. `shown` reads what the language shows."""
    title, ours = title_of(english), title_of(shown)
    allowed = max(seam_of(english(key), title, place) for key, (place, _) in BUTTONS.items())
    return [(key, seam_of(shown(key), ours, places.get(key, place)[:2]), allowed)
            for key, (place, _) in BUTTONS.items()] \
        + [(key, strip_seam(shown(key), ours, place), allowed) for key, place in STRIPS.items()]


# --- Blemishes ------------------------------------------------------------

# where: 'beside' the icon, 'on' it or 'around' the button. much: of what is
# wrong there, in the button's state; its worst place is (x, y) of the title.
Blemish = collections.namedtuple('Blemish', 'where much state x y')
BLEMISHES = {'beside': 'a speck beside the icon, off by %.0f',
             'on': '%.0f specks on the icon',
             'around': 'the title around it is off by %.0f'}
SPECK = 60                  # a pixel is one when it is farther than this from what is around it


def blemishes(button, data, title, place):
    r"""[Blemish] of a button as it is shown. Its pixels are looked at one by
    one: a few specks of an old title do not move the mean of a seam.

        . . . . # . .      .  the title in the shadow or the light of icon
        . # . /\ . . .         and letters, which is known
        . . ./()\. # .     #  a speck: something else
        . . /_#__\  . .    () the icon

    beside  how far the worst pixel beside the icon is off
    on      how many pixels on the icon are specks: releases have their own
            colors there, and one pixel tells little
    around  how far the title is off beside icon and letters, in their shadow
            too, a mean of a few pixels: a rectangle that is a little lighter

    Only what no letter covers is looked at, and only where enough releases
    show the icon to know it. The laws of shadow and light, and a release's
    own colors, are off by about the same around a pixel; a speck is not. So
    a pixel is held against the middle of those around it."""
    palette, frames, _ = button_of(data)
    x, y, width, height = button.sets.box(button.key, MARGIN)
    home, made = BUTTONS[button.key][0], button.sets.places[button.key]['en'].place
    x, y = x + home[0] - made[0], y + home[1] - made[1]
    ground = cut(title, x, y, width, height)
    found, words = [], None

    def note(where, much, values, state):
        row, column = numpy.unravel_index(values.argmax(), values.shape)
        found.append(Blemish(where, float(much), state, int(column) + x, int(row) + y))
    for state, number in (('n', NORMAL), ('p', PRESSED), ('h', HIGHLIGHTED)):
        shown, frame = ground.copy(), frames[number]
        left, top = place[0] - x, place[1] - y
        a, b = max(left, 0), max(top, 0)
        part = frame[b - top:height - top, a - left:width - left]
        window = shown[b:b + part.shape[0], a:a + part.shape[1]]
        window[part != 0] = palette[part[part != 0]]
        still = 'n' if state == 'h' else state
        k, added = button.plates[still]
        if state != 'h':
            alpha = letters([shown], [ground], k, added)[0]
            sure = letters_of(shown, ground, k, added)[0]
            if state == 'n':
                words, before = (alpha, sure), shown
            plate = k[..., None] * ground + added
        else:
            alpha, sure = words
            clear = (button.alpha > .95) & (distance(sure, 6) > 5)
            plate = lit_on(button, alpha, ground, button.lightened(before, shown, clear))
        off = from_around(shown - (1 - shade(alpha))[..., None] * plate)
        # A thin stroke's end has the letters' gold; it is no speck beside them.
        gold = (shown[..., 0] - shown[..., 2] > 40) & (shown[..., 1] > .62 * shown[..., 0]) \
            & (shown[..., 1] > shown[..., 2]) & (distance(sure, 5) <= 4)
        known = (button.votes[still] > 2.4) & (alpha < .02) & (distance(sure | gold, 3) > 2) \
            & (numpy.abs(shown - ground).max(2) > 0)
        icon = button.plates[still][0] < .3
        beside = numpy.where(known & (distance(icon, 3) > 1.5), off, 0)
        note('beside', beside.max(), beside, state)
        on = numpy.where(known & (distance(~icon, 3) > 1.5), off, 0)
        note('on', (on > SPECK).sum(), on, state)
        # The title, also in the shadow; the light goes further than its law.
        solid = sure & (count_around(sure) >= 3)
        bare = distance((alpha > .05) | (button.plates[still][0] < .97), 14) > 13 if state == 'h' \
            else (button.plates[still][0] > .5) & (button.plates[still][1].max(2) < 8) \
            & (button.votes[still] > 2.4) & (distance(solid | gold, 4) > 3)
        share = numpy.maximum(blurred(bare, 2.), .3)
        more = shown - (ground if state == 'h' else (1 - shade(alpha))[..., None] * plate)
        around = numpy.max([numpy.abs(blurred(more[..., c] * bare, 2.)) / share for c in range(3)], 0)
        note('around', around.max(), around, state)
    return found


def worst_blemishes(found):
    """{where: the worst of them}"""
    return {where: max((one for one in found if one.where == where), key=lambda one: one.much)
            for where in ('beside', 'on', 'around')}


# --- Flat patches ----------------------------------------------------------

def flat_parts(colors):
    """The pixels of a picture without its texture: all neighbours nearly
    alike, where half of the picture's pixels differ from theirs by more."""
    gray = colors.mean(2)
    rough = numpy.zeros_like(gray)
    rough[:-1, :-1] = numpy.abs(gray[1:, :-1] - gray[:-1, :-1]) \
        + numpy.abs(gray[:-1, 1:] - gray[:-1, :-1])
    lit = colors.max(2) > 24
    usual = numpy.median(rough[lit]) if lit.sum() > 200 else 0
    if usual < 4:
        return numpy.zeros(lit.shape, bool)
    even = (rough <= max(0.35 * usual, 2)).astype(int)
    return lit & (sum(shifted(even, x, y) for x in (-1, 0, 1) for y in (-1, 0, 1)) >= 7)


def flat_patches(mine, english):
    """[(x, y, width, height)] of the plates that whoever put new words on a
    picture painted over the old ones, instead of the texture:

        +--------------------+
        | ~ ~ +--------+ ~ ~ |    ~  leather, as in the English picture
        |  ~ ~|  LOW   |~ ~  |       and around the plate
        | ~ ~ +--------+ ~ ~ |
        +--------------------+

    A plate has three straight sides at least, which the smooth light of a
    metal button has not, and about the color around it, which a letter has
    not."""
    if mine.shape != english.shape:
        return []
    flat, theirs = flat_parts(mine), flat_parts(english)
    found = []
    for y, x in pieces(flat, flat, flat.size + 1):
        left, top = int(x.min()), int(y.min())
        width, height = int(x.max()) - left + 1, int(y.max()) - top + 1
        if width < 12 or height < 12 or theirs[y, x].mean() >= 0.25:
            continue
        part = numpy.zeros((height, width), bool)
        part[y - top, x - left] = True
        sides = sorted((part[:, :2].any(1).mean(), part[:, -2:].any(1).mean(),
                        part[:2].any(0).mean(), part[-2:].any(0).mean()))
        around = numpy.ones(flat.shape, bool)
        around[top:top + height, left:left + width] = False
        around[:max(top - 4, 0)] = around[top + height + 4:] = False
        around[:, :max(left - 4, 0)] = around[:, left + width + 4:] = False
        if sides[1] >= 0.75 and around.any() and numpy.abs(
                numpy.median(mine[around], 0) - mine[y, x].mean(0)).max() < 40:
            found.append((left, top, width, height))
    return found


def frames_of(key, data):
    """The frames of a picture as arrays of RGB."""
    return [numpy.frombuffer(colors, numpy.uint8).reshape(height, width, 3).astype(float)
            for width, height, colors in pictures.pixels(key, data) or []]
