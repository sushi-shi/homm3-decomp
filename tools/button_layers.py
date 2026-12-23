"""button_layers - put a release's menu buttons on another title picture.

The buttons of the main menu and of the new game menu are not cut out.
Each holds a piece of the title picture it was made for, with the
button's shadow and the light of its highlighted state mixed into it:

    title picture of the release      its button           Complete's title
    + - - - - - - - - - - - - - +   +-------------+    + - - - - - - - - +
    :  dark green               :   |dark ART dark|    :  red            :
    + - - - - - - - - - - - - - +   |dark    dark |    + - - - - - - - - +
                                    +-------------+

On another title it shows as a dark plate. This separates each state of a
button from its own title and puts it on Complete's, at the place where the
button's drawing covers the English one:

    outside the drawing    normal state     N = k * S + A
                           highlighted      H = (1 - g) * N + g * white
    S  the release's title at the place where the button was made
    k  what the shadow leaves of the title (1: bare title)
    A  what the drawing adds to it, as the smoke and the candle's light do
    g  the light around the highlighted drawing

    on Complete's title T:  N' = k * T + A,   H' = (1 - g) * N' + g * white
    inside the drawing:     N' = N,           H' = H

No pixel is invented: the drawing is the release's, and the shadow and light
are its own, measured. Two things cannot be measured from the release:

  - k where S is nearly black, as the lower right of the Shadow of Death
    title is. There k follows the mean that the same release's buttons have
    at that distance below and right of their drawing;
  - g where a release cut its light off before it fades (the German and the
    French one). There g follows the English release's mean by distance.

The proof is made with the English Shadow of Death: its buttons put on
Complete's title are Complete's English buttons (docs/localization.md).
"""
import numpy

import pictures

SPECIAL = pictures.SPECIAL_COLORS   # the first palette index a pixel may take
REACH = 14               # how far the light and the shadow go
PAD = 16                 # room around a button for them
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


def majority(mask):
    """Without single pixels that differ from their neighbours."""
    count = sum(shifted(mask.astype(int), dx, dy) for dx in (-1, 0, 1) for dy in (-1, 0, 1)) \
        - mask
    return numpy.where(count >= 7, True, numpy.where(count <= 1, False, mask))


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
            for b, a in ((at[0] + 1, at[1]), (at[0] - 1, at[1]), (at[0], at[1] + 1), (at[0], at[1] - 1)):
                if 0 <= b < mask.shape[0] and 0 <= a < mask.shape[1] and left[b, a]:
                    left[b, a] = False
                    stack.append((b, a))
        if len(part) < size and all(seeds[at] for at in part):
            found.append(tuple(numpy.array(part).T))
    return found


def outline(mask, depth=3):
    """The outermost pixels of a mask."""
    inner = mask
    for _ in range(depth):
        inner = inner & shifted(inner, 1, 0) & shifted(inner, -1, 0) \
            & shifted(inner, 0, 1) & shifted(inner, 0, -1)
    return mask & ~inner


# --- Taking a button apart ------------------------------------------------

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


def silhouette(normal, light, title, empty):
    """The drawing itself: where the highlighted state is not the normal
    one with light, and the normal one is not the title or its shadow. `empty`: the
    highlighted state has no pixel there."""
    square = numpy.maximum((title * title).sum(2), 1)
    left = numpy.clip((normal * title).sum(2) / square, 0, 1)
    off = numpy.abs(normal - left[:, :, None] * title).max(2)
    glow = (light - normal).min(2)
    sure = (off < 20) & (glow > 28)
    bare = (numpy.abs(normal - title).max(2) < 18) & (glow > -14)
    outside = sure | empty
    outside[0, :] = outside[-1, :] = outside[:, 0] = outside[:, -1] = True
    while True:
        grown = outside | shifted(outside, 1, 0) | shifted(outside, -1, 0) \
            | shifted(outside, 0, 1) | shifted(outside, 0, -1)
        grown = grown & (sure | bare) | outside
        if (grown == outside).all():
            break
        outside = grown
    # The rim: dark pixels beside the light that are title in shadow, with
    # little light because the drawing's soft edge covers them.
    for _ in range(3):
        outside |= (off < 20) & (shifted(outside, 1, 0) | shifted(outside, -1, 0)
                                 | shifted(outside, 0, 1) | shifted(outside, 0, -1))
    # The title between the letters, which no such path reaches. On a dark
    # title the drawing's own dark parts look the same.
    gaps = ~outside & (sure | bare & (glow > 8)) & (title.sum(2) > 135)
    crumbs = pieces(gaps, gaps, 6)
    outside |= gaps
    for crumb in crumbs:
        outside[crumb] = False
    mask = majority(~outside)
    # Pieces of the title that no path of bare pixels reaches, away from the
    # drawing: the picture, the letters beside it and those beside them.
    parts = sorted(pieces(mask, mask, mask.size), key=lambda part: len(part[0]))
    drawing = numpy.zeros_like(mask)
    drawing[parts.pop()] = True
    while True:
        near = distance(drawing) <= REACH
        joined = [part for part in parts if near[part].any()]
        if not joined:
            break
        parts = [part for part in parts if not near[part].any()]
        for part in joined:
            if len(part[0]) >= 60:
                drawing[part] = True
    for part in parts:
        mask[part] = False
    # Dark crumbs, where the palette's rounding is more than a black title.
    for crumb in pieces(mask & (normal.max(2) < 70), mask):
        mask[crumb] = False
    return mask


class Layers:
    """One button taken apart: per state its pixels, the drawing's mask,
    and k, A and g outside it."""

    def __init__(self, title, button, drawn):
        palette, frames = button
        self.drawn = drawn
        indices = frames[NORMAL]
        self.size = indices.shape[1], indices.shape[0]
        self.made = made_at(title, indices, palette[indices], drawn)
        big = numpy.pad(title, ((PAD * 4,) * 2, (PAD * 4,) * 2, (0, 0)), mode='edge')
        x, y = self.made[0] + 3 * PAD, self.made[1] + 3 * PAD
        self.title = big[y:y + indices.shape[0] + 2 * PAD, x:x + indices.shape[1] + 2 * PAD]
        self.states = []
        for frame in (frames[NORMAL], frames[PRESSED], frames[HIGHLIGHTED]):
            frame = numpy.pad(frame, PAD)
            state = self.title.copy()
            state[frame != 0] = palette[frame[frame != 0]]
            self.states.append(state)
        normal, pressed, light = self.states
        empty = numpy.pad(frames[HIGHLIGHTED], PAD) == 0
        self.mask = silhouette(normal, light, self.title, empty)
        ys, xs = numpy.nonzero(self.mask)
        ys, xs = ys[::7], xs[::7]

        def difference(dx, dy):
            return float(numpy.abs(pressed[ys + dy, xs + dx] - normal[ys, xs]).sum(1).mean())
        # Pressed, the drawing moves right and down.
        self.pressed_by = best_shift(difference, (0, 0), 8)
        self.pressed_mask = shifted(self.mask, *self.pressed_by)
        self.shade = self.shade_of(normal)
        self.pressed_shade = self.shade_of(pressed)
        self.light = numpy.clip((light - normal).sum(2)
                                / numpy.maximum((255 - normal).sum(2), 1), 0, 1)
        # Whether the release cut the light off before it fades.
        rim = outline(numpy.pad(frames[HIGHLIGHTED], PAD) != 0, 1) & ~self.mask
        self.light_cut = bool(rim.any() and self.light[rim].mean() > 0.1)

    def shade_of(self, state):
        """1 - k at each pixel."""
        square = numpy.maximum((self.title * self.title).sum(2), 1)
        return 1 - numpy.clip((state * self.title).sum(2) / square, 0, 1)

    def readable(self):
        """How far the title is bright enough to show a shadow, 0 to 1."""
        bright = self.title.sum(2)
        return numpy.clip((bright - 45) / 90.0, 0, 1)


def with_shared_art(button, english, place):
    """Adds to a button's drawing what the English drawing has at the same
    place in the same colors: on a title of the drawing's own colors, as the
    rocks behind a skull and the sky behind a crystal ball, its parts look
    like bare title. Not on a black title, where all shadows are the same."""
    theirs, inside = on_canvas(button, english, place, english.states[0])
    mask, _ = on_canvas(button, english, place, english.mask)
    same = inside & mask & (numpy.abs(theirs - button.states[0]).sum(2) < 60) \
        & (button.title.sum(2) > 135)
    around = sum(shifted(same.astype(int), x, y) for x in (-1, 0, 1) for y in (-1, 0, 1))
    button.mask = majority(button.mask | same & (around >= 5))
    button.pressed_mask = shifted(button.mask, *button.pressed_by)


def on_canvas(button, english, place, values):
    """(values of the English canvas, whether it reaches there) at the pixels of the
    release's canvas, whose button lies at `place`."""
    height, width = button.mask.shape
    ys, xs = numpy.mgrid[0:height, 0:width]
    ys, xs = ys + place[1] - english.drawn[1], xs + place[0] - english.drawn[0]
    inside = (ys >= 0) & (ys < english.mask.shape[0]) & (xs >= 0) & (xs < english.mask.shape[1])
    return values[numpy.where(inside, ys, 0), numpy.where(inside, xs, 0)], inside


def shadow_curves(buttons):
    """(dx, dy, [mean shade by distance]) of a release's shadows, for the
    normal and the pressed states: the shadow is the drawing moved by
    (dx, dy) and blurred."""
    result = []
    for mask_of, shade_of in ((lambda b: b.mask, lambda b: b.shade),
                              (lambda b: b.pressed_mask, lambda b: b.pressed_shade)):
        best = None
        for dx in range(0, 4):
            for dy in range(0, 4):
                far, dark = [], []
                for button in buttons:
                    near = distance(mask_of(button), 1) <= 1
                    use = ~mask_of(button) & (button.readable() > 0.9)
                    spot = shifted(mask_of(button), dx, dy)
                    away = distance(spot, REACH)
                    use &= (away <= 8) | near
                    far.append(numpy.rint(away[use]).astype(int))
                    dark.append(shade_of(button)[use])
                far, dark = numpy.concatenate(far), numpy.concatenate(dark)
                curve = [float(dark[far == d].mean()) if (far == d).any() else 0.0
                         for d in range(REACH + 2)]
                # What is left far from the drawing is the palette's rounding.
                rest = curve[8]
                curve = [max(0.0, v - rest) / (1 - rest) for v in curve]
                error = float(((dark - numpy.array(curve)[far]) ** 2).sum())
                if best is None or error < best[0]:
                    best = (error, dx, dy, curve)
        result.append(best[1:])
    return result


def light_curve(buttons):
    """[mean light by distance] around the highlighted drawings."""
    far = numpy.concatenate([numpy.rint(distance(b.mask))[~b.mask].astype(int) for b in buttons])
    light = numpy.concatenate([b.light[~b.mask] for b in buttons])
    return [float(light[far == d].mean()) if (far == d).any() else 0.0 for d in range(REACH + 2)]


# --- Putting it together --------------------------------------------------

def placed(button, english):
    """Where to draw a release's button: its drawing over the English one.
    Both hold the same picture under other words, so the best shift is the
    one where most of the drawing agrees."""
    x0 = english.drawn[0] - button.drawn[0]
    y0 = english.drawn[1] - button.drawn[1]
    theirs, mine = button.states[0], english.states[0]
    ys, xs = numpy.nonzero(english.mask)
    ys, xs = ys[::5], xs[::5]
    height, width = button.mask.shape

    def score(dx, dy):
        # (dx, dy): from a place of the English canvas to the release's
        yy, xx = ys + dy, xs + dx
        inside = (yy >= 0) & (yy < height) & (xx >= 0) & (xx < width)
        values = numpy.full(len(ys), 90.0)
        yy, xx = yy[inside], xx[inside]
        difference = numpy.abs(theirs[yy, xx] - mine[ys[inside], xs[inside]]).sum(1)
        values[inside] = numpy.where(button.mask[yy, xx], numpy.minimum(difference, 90), 90)
        return float(values.mean())
    dx, dy = best_shift(score, (x0, y0), 24)
    return english.drawn[0] - dx, english.drawn[1] - dy


def shared(button, english, place):
    """(mask, k, A) of the thin parts of the drawing that the release and
    Complete's English button share, as the candle's halo and the ship's
    ropes: each shows its own title through them. Two titles tell what
    one cannot:

        english - release = k * (T - S),    A = english - k * T
    """
    theirs, inside = on_canvas(button, english, place, english.states[0])
    title, _ = on_canvas(button, english, place, english.title)
    across = title - button.title
    apart = theirs - button.states[0]
    k = (apart * across).sum(2) / numpy.maximum((across * across).sum(2), 1)
    rest = numpy.abs(apart - k[:, :, None] * across).max(2)
    thin = inside & button.mask & (rest < 18) & (k > 0.15) & ((across * across).sum(2) > 2500)
    # A thin part is an area, not a pixel here and there.
    around = sum(shifted(thin.astype(int), x, y) for x in (-1, 0, 1) for y in (-1, 0, 1))
    thin &= around >= 4
    k = numpy.clip(k, 0, 1)
    return thin, k, theirs - k[:, :, None] * title


def recomposed(button, place, title, shadows, light, english):
    """[normal, pressed, highlighted] on another title, on the padded
    canvas, and that title's piece."""
    big = numpy.pad(title, ((PAD * 4,) * 2, (PAD * 4,) * 2, (0, 0)), mode='edge')
    x, y = place[0] + 3 * PAD, place[1] + 3 * PAD
    height, width = button.mask.shape
    ground = big[y:y + height, x:x + width]
    sure = button.readable()
    states = []
    thin, thin_k, thin_added = shared(button, english, place)
    for state, mask, shade, (dx, dy, curve), moved in (
            (button.states[0], button.mask, button.shade, shadows[0], (0, 0)),
            (button.states[1], button.pressed_mask, button.pressed_shade, shadows[1],
             button.pressed_by)):
        away = numpy.rint(distance(shifted(mask, dx, dy))).astype(int)
        usual = numpy.array(curve)[away]
        shade = sure * shade + (1 - sure) * usual
        # The palette's rounding is no shadow: none where the release has
        # none on the whole.
        shade = numpy.minimum(shade, 3 * usual)
        shade = numpy.where(shade < 0.02, 0, shade)
        added = state - (1 - button.shade_of(state))[:, :, None] * button.title
        added = numpy.where(numpy.abs(added).max(2, keepdims=True) > 24, added, 0)
        # Further away it is a fault of the release's title, not the button's.
        added = numpy.where((away <= REACH)[:, :, None], added, 0)
        out = ground * (1 - shade)[:, :, None] + added
        out[mask] = state[mask]
        here = shifted(thin, *moved)
        out[here] = (shifted(thin_k, *moved)[:, :, None] * ground
                     + shifted(thin_added, *moved))[here]
        states.append(numpy.clip(out, 0, 255))
    far = distance(button.mask)
    usual = numpy.array(light)[numpy.rint(far).astype(int)]
    # White light does not show on a white cloud.
    seen = numpy.clip((765 - button.states[0].sum(2) - 150) / 300.0, 0, 1)
    glow = numpy.where(far <= REACH, seen * button.light + (1 - seen) * usual, 0)
    # The palette's rounding is no light.
    glow = numpy.minimum(glow, 2.5 * usual)
    if button.light_cut:
        glow = numpy.maximum(glow, usual)
    glow = numpy.where(glow < 0.02, 0, glow)[:, :, None]
    lit = states[0] * (1 - glow) + 255 * glow
    solid = button.mask & ~thin
    lit[solid] = button.states[2][solid]
    states.append(lit)
    return states, ground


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
        spread = [(float((weight[b] * ((unique[b] - numpy.average(unique[b], axis=0, weights=weight[b]))
                                       ** 2).max(1)).sum()) if len(b) > 1 else -1.0) for b in boxes]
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
# Releases whose program draws them elsewhere (read from the program, or for
# the Chronicles found on their title: only there the outline continues it).
ERATHIA = {'mmenung.def': (520, 4), 'mmenulg.def': (520, 114), 'mmenuhs.def': (520, 224),
           'mmenucr.def': (520, 334), 'mmenuqt.def': (520, 431), 'gtsingl.def': (526, 7),
           'gtmulti.def': (526, 117), 'gtcampn.def': (526, 227), 'gttutor.def': (526, 337),
           'gtback.def': (526, 427), 'newgame.pcx': (51, 312), 'loadgame.pcx': (51, 312)}
DRAWN_AT = {
    'pl': {'mmenung.def': (550, 10), 'mmenulg.def': (519, 132), 'mmenuhs.def': (542, 251),
               'mmenucr.def': (559, 350), 'mmenuqt.def': (566, 469), 'gtsingl.def': (536, 4),
               'gtmulti.def': (545, 120), 'gtcampn.def': (553, 233), 'gttutor.def': (568, 358),
               'gtback.def': (574, 464), 'csssod.def': (569, 8), 'cssarm.def': (519, 242),
               'cssroe.def': (530, 116), 'csscus.def': (557, 358), 'cssexit.def': (574, 464)},
    'zh-cn-chronicles': {'mmenung.def': (530, 10), 'mmenulg.def': (531, 126),
                         'mmenuhs.def': (530, 248), 'mmenucr.def': (530, 356),
                         'mmenuqt.def': (582, 469)},
    'it-roe': ERATHIA, 'es-roe': ERATHIA,
}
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
    width, height, colors = pictures.bitmap_pixels(data)[0]
    strip = numpy.frombuffer(colors, numpy.uint8).reshape(height, width, 3).astype(float)
    edge = numpy.ones((height, width), bool)
    edge[1:-1, 1:-1] = False
    x, y = place
    return float(numpy.abs(strip - title[y:y + height, x:x + width])[edge].mean())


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


def strip_on(title, own, data, place, made):
    """A strip of words, made at `made` on its own title, at `place` on
    another title: (width, height, rows of RGB).

        between the letters    N = (1 - g) * S + g * white
        on the other title    N' = (1 - g) * T + g * white

    Where the release's title is white itself, as the sword is, g cannot be
    seen; there it is the mean of its surroundings."""
    width, height, colors = pictures.bitmap_pixels(data)[0]
    strip = numpy.frombuffer(colors, numpy.uint8).reshape(height, width, 3).astype(float)
    under, ground = (t[y:y + height, x:x + width]
                     for t, (x, y) in ((own, made), (title, place)))
    room = 255 - under
    square = (room * room).sum(2)
    glow = numpy.clip(((strip - under) * room).sum(2) / numpy.maximum(square, 1), 0, 1)
    off = numpy.abs(strip - under - glow[:, :, None] * room).max(2)
    letters = off > 16
    known = numpy.where(letters, 0, numpy.clip(square / 30000.0, 0.0001, 1)) ** 2
    near = numpy.zeros_like(known)
    total = numpy.zeros_like(known)
    for dx in range(-4, 5):
        for dy in range(-4, 5):
            weight = shifted(known, dx, dy) / (1 + dx * dx + dy * dy)
            near += weight * shifted(glow, dx, dy)
            total += weight
    seen = numpy.clip(square / 30000.0, 0, 1)
    glow = seen * glow + (1 - seen) * near / numpy.maximum(total, 1e-9)
    glow = numpy.where(glow < 0.03, 0, glow)[:, :, None]
    out = (1 - glow) * ground + glow * 255
    out[letters] = strip[letters]
    return width, height, numpy.rint(out).astype(numpy.uint8).tobytes()


def gold_letters(strip):
    """The letters of a strip by their colors, for a release whose title does
    not continue the strip (Restoration of Erathia's, whose clouds were
    painted anew): gold, and the dark edge and shadow beside gold.

        row 11  - - - - - - -
            N E W   G A M E
        row 37  - - - - - - -"""
    low, high = strip.min(2), strip.max(2)
    red, green, blue = strip[:, :, 0], strip[:, :, 1], strip[:, :, 2]
    gold = (red - blue > 35) & (red >= green - 4) & (green >= blue - 4)
    gold[:11] = gold[37:] = False
    for crumb in pieces(gold, gold, 40):
        gold[crumb] = False
    dark = (high < 150) & (high - low < 40) & (distance(gold, 3) <= 2)
    dark[:11] = dark[37:] = False
    return gold | dark


def strip_by_colors(title, original, data, place):
    """strip_on for such a strip: the release's letters, in the light that
    the English ones have at each distance."""
    width, height, colors = pictures.bitmap_pixels(data)[0]
    strip, english = (numpy.frombuffer(c, numpy.uint8).reshape(height, width, 3).astype(float)
                      for c in (colors, pictures.bitmap_pixels(original)[0][2]))
    x, y = place
    ground = title[y:y + height, x:x + width]
    room = 255 - ground
    square = (room * room).sum(2)
    glow = numpy.clip(((english - ground) * room).sum(2) / numpy.maximum(square, 1), 0, 1)
    known = square > 30000
    away = numpy.rint(distance(gold_letters(english))).astype(int)
    light = [float(glow[known & (away == d)].mean()) if (known & (away == d)).any() else 0.0
             for d in range(REACH + 2)]
    letters = gold_letters(strip)
    glow = numpy.array(light)[numpy.rint(distance(letters)).astype(int)][:, :, None]
    out = (1 - glow) * ground + glow * 255
    out[letters] = strip[letters]
    return width, height, numpy.rint(out).astype(numpy.uint8).tobytes()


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


def on_english_title(english, release, name, keys=NAMES):
    """The release's menu buttons on Complete's title. `english` and
    `release` read a member; `name` is the release's in releases.py.
    {key: (sprite, None or (x, y, width, height))}."""
    title, own = title_of(english), title_of(release)
    drawn = DRAWN_AT.get(name, {})
    buttons = {key: BUTTONS[key] for key in BUTTONS if key in keys}
    original, theirs = {}, {}
    for key, (place, _) in buttons.items():
        original[key] = Layers(title, button_of(english(key))[:2], place)
        theirs[key] = Layers(own, button_of(release(key))[:2], drawn.get(key, place))
    at = {key: placed(theirs[key], original[key]) for key in buttons}
    for key in buttons:
        with_shared_art(theirs[key], original[key], at[key])
    shadows = shadow_curves(list(theirs.values()))
    light = light_curve(list(original.values()))
    result = {}
    for key, (place, column) in buttons.items():
        button = theirs[key]
        states, ground = recomposed(button, at[key], title, shadows, light, original[key])
        palette, frames = paletted(states, ground, button.mask | button.pressed_mask)
        frames, rectangle = cropped(frames, at[key][0] - PAD, at[key][1] - PAD, place,
                                    original[key].size, column)
        order = {NORMAL: 0, PRESSED: 1, UNUSED: 0, HIGHLIGHTED: 2}
        names = button_of(release(key))[2]
        height, width = frames[0].shape
        result[key] = (pictures.write_sprite(
            0x47, palette.astype(numpy.uint8).tobytes(),
            [(names[i], width, height, frames[order[i]].tobytes()) for i in range(4)]), rectangle)
    for key in set(STRIPS) & set(keys):
        place = STRIPS[key]
        made = drawn.get(key, place)
        if strip_seam(release(key), own, made) < 10:
            width, height, colors = strip_on(title, own, release(key), place, made)
        else:
            width, height, colors = strip_by_colors(title, english(key), release(key), place)
        result[key] = pictures.write_bitmap(width, height, colors), None
    return result


def seams(english, shown, places):
    """[(button, its seam on the title the language shows, the allowed
    one)]: no button may stand out from the title more than the worst
    English one does. `shown` reads what the language shows."""
    title, ours = title_of(english), title_of(shown)
    allowed = max(seam_of(english(key), title, place) for key, (place, _) in BUTTONS.items())
    return [(key, seam_of(shown(key), ours, places.get(key, place)[:2]), allowed)
            for key, (place, _) in BUTTONS.items()] \
        + [(key, strip_seam(shown(key), ours, place), allowed) for key, place in STRIPS.items()]


# --- Flat patches ----------------------------------------------------------

def flat_parts(colors):
    """The pixels of a picture without its texture: all neighbours nearly
    alike, where half of the picture's pixels differ from theirs by more."""
    gray = colors.mean(2)
    rough = numpy.zeros_like(gray)
    rough[:-1, :-1] = numpy.abs(gray[1:, :-1] - gray[:-1, :-1]) + numpy.abs(gray[:-1, 1:] - gray[:-1, :-1])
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
