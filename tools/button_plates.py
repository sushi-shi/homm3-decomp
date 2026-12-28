r"""button_plates - the icons of the menu buttons without the words on them.

A menu button is one picture: a piece of a title picture, on it the icon with
its shadow, on that the words with theirs. Each release painted its own words
on the same icon, and most of them on another title:

      Complete          the German one        a Chinese one
    +-----------+       +-----------+        +-----------+
    | o /\  o o |       | . /\  . . |        |~~~/\ ~ ~ ~|
    |NEW GAME o |       |NEUES SPIEL|        | ~ /11\ ~ ~|
    | o \/ o  o |       | . \/ .  . |        |~~~\/~  ~~~|
    +-----------+       +-----------+        +-----------+

What one has covered another shows. A plate is what they have in common, for
one button in one state:

    seen = K * title + A

    K  how much of the title comes through: 1 beside the icon, 0 on it,
       between them in its shadow, in the smoke and in the candle's light
    A  what the icon adds to it

Every pixel of a plate is one that releases show, by a vote among them; the
sets that show the same words on several titles give K and A by themselves.
A release's letters are left out of the vote, and their shadow is undone by
the law measured on the English ones (button_layers.py).

SETS are all the sets of buttons there are, tools/button_places.tsv says where
each lies on its own title and where its icon lies against Complete's. The
result is kept in a file, by default beside the packs, since the 30 plates
take some minutes; it is made again when a set, a place or the method changes.
Nothing of it is in this repository: it is made of the game's pictures.

    button_plates.py --english DATA --releases DIR --out button-plates.npz
    button_plates.py --english DATA --releases DIR --check
"""
import argparse
import collections
import functools
import hashlib
import os
import struct
import sys
import zlib

import numpy

import button_layers
from button_layers import (EDGE, HIGHLIGHTED, MARGIN, NORMAL, PRESSED, blurred, count_around,
                           cut, distance, letters_of, shade, solved)

# The method: another number makes the plates of a file again.
VERSION = b'15'
FILE = 'button-plates.npz'      # its name beside the packs
STATES = {'n': NORMAL, 'p': PRESSED, 'h': HIGHLIGHTED}
PLATES = 'np'               # the highlighted icon is the normal one in light
PLACES = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'button_places.tsv')

# {set: (sprites, bitmaps)}: the archives with the buttons and the title they
# were made for. ENGLISH stands for the folder of the English Complete, the
# others are in the folder of releases.py. An archive H3ab_* holds the buttons
# of Armageddon's Blade on its own title, which that edition did not show.
ENGLISH = '<english>/'
SETS = {
    'en': (ENGLISH + 'H3sprite.lod', ENGLISH + 'H3bitmap.lod'),
    'en-ab': (ENGLISH + 'H3ab_spr.lod', ENGLISH + 'H3ab_bmp.lod'),
    'roe-us': ('roe-us-1999/Data/h3sprite.lod', 'roe-us-1999/Data/H3BITMAP.LOD'),
    'sod-en': ('sod-3.0-us/H3sprite.lod', 'sod-3.0-us/H3bitmap.lod'),
    'cs': ('complete-cz-2007/h3sprite.lod', 'complete-cz-2007/h3bitmap.lod'),
    'cs-ab': ('complete-cz-2007/h3ab_spr.lod', 'complete-cz-2007/h3ab_bmp.lod'),
    'pl': ('gog-polish-28740/Data/H3sprite.lod', 'gog-polish-28740/Data/H3bitmap.lod'),
    'pl-ab': ('gog-polish-28740/Data/H3ab_spr.lod', 'gog-polish-28740/Data/H3ab_bmp.lod'),
    'fr': ('gog-french-28740/Data/H3sprite.lod', 'gog-french-28740/Data/H3bitmap.lod'),
    'fr-ab': ('gog-french-28740/Data/H3ab_spr.lod', 'gog-french-28740/Data/H3ab_bmp.lod'),
    'ru': ('gog-russian-28740/Data/H3sprite.lod', 'gog-russian-28740/Data/H3bitmap.lod'),
    'de': ('sod-de-2000/Data/H3sprite.lod', 'sod-de-2000/Data/H3bitmap.lod'),
    'zh-tw': ('sod-cht-2001/Data/H3sprite.lod', 'sod-cht-2001/Data/H3bitmap.lod'),
    'zh-cn': ('sod-chs-2000/Data/H3sprite.lod', 'sod-chs-2000/Data/H3bitmap.lod'),
    'chr-w': ('chronicles-chs-2001/warlords/Data/xlSprite.lod',
              'chronicles-chs-2001/warlords/Data/xlBitmap.lod'),
    'chr-e': ('chronicles-chs-2001/elements/Data/xlSprite.lod',
              'chronicles-chs-2001/elements/Data/xlBitmap.lod'),
    'chr-u': ('chronicles-chs-2001/underworld/Data/xlSprite.lod',
              'chronicles-chs-2001/underworld/Data/xlBitmap.lod'),
    'es-roe': ('roe-es-1999/Data/h3sprite.lod', 'roe-es-1999/Data/H3BITMAP.LOD'),
    'it-roe': ('roe-it-1999/Data/h3sprite.lod', 'roe-it-1999/Data/H3BITMAP.LOD'),
}
# The sets that a release of releases.py gives a language: three titles of
# the Chinese Chronicles have the same words in the same drawing.
OF_RELEASE = {'zh-cn-chronicles': ('chr-w', 'chr-e', 'chr-u')}

# One drawing on several buttons: where it lies on them against the first, in
# Complete's English buttons.
#
#      Quit      Back      Exit     Single scenario  Restoration   Tutorial  Custom
#      ( )       ( )       ( )             _/             _/       @==_ (    @==_ (
#     QUIT()    ()()()    ()()()         SINGLE          |/|      TUTORIAL    | |||
#     ()()()    BACK()    BACK()         |/   |       RESTORATION   @==||   CUSTOM|
FAMILIES = ({'mmenuqt.def': (0, 0), 'gtback.def': (0, -7), 'cssexit.def': (-6, -6)},
            {'gtsingl.def': (0, 0), 'cssroe.def': (-6, 111)},
            {'gttutor.def': (0, 0), 'csscus.def': (-18, 2)})
SKULLS = tuple(FAMILIES[0])     # their bone has the color of the letters
FAMILY = {key: family for family in FAMILIES for key in family}
# On this button the pressed icon moves farther than its words.
ICON_PRESSED = {'cssroe.def': (-4, 4)}

# A row of button_places.tsv. icon: 'plate' when it is Complete's drawing,
# 'own' for another size or another drawing, which the plates leave out.
# lit: whether the highlighted icon is Complete's too; some releases lighten
# the icon and some leave it. normal, pressed, highlighted: where the icon
# lies in that state against Complete's. size: (width, height, x, y) of an
# icon that was resized, as factors and a move about the middle, or None.
Place = collections.namedtuple('Place', 'place icon lit normal pressed highlighted size')


# --- Reading the sets -----------------------------------------------------

@functools.lru_cache(None)
def contents(path):
    """{member: (offset, size, attributes, packed size)} of a LOD archive.
    Only what is needed is read: twenty releases have gigabytes."""
    with open(path, 'rb') as archive:
        if archive.read(4)[:3] != b'LOD':
            raise SystemExit('%s: not a LOD archive' % path)
        count, = struct.unpack('<I', archive.read(12)[4:8])
        archive.seek(0x5c)
        records = archive.read(32 * count)
    return {records[at:at + 16].split(b'\0', 1)[0].decode('latin-1').lower():
            struct.unpack_from('<4I', records, at + 16) for at in range(0, 32 * count, 32)}


def member(path, key):
    record = contents(path).get(key)
    if record is None:
        return None
    offset, size, _, packed = record
    with open(path, 'rb') as archive:
        archive.seek(offset)
        data = archive.read(packed or size)
    return zlib.decompress(data) if packed else data


def read_places(path=PLACES):
    """{button: {set: Place}}"""
    def pair(cell):
        return tuple(int(n) for n in cell.split(','))
    places = {}
    with open(path, encoding='utf-8') as table:
        for line in table:
            if line.startswith('#') or not line.strip():
                continue
            key, name, place, icon, lit, normal, pressed, highlighted, size = \
                line.rstrip('\n').split('\t')
            places.setdefault(key, {})[name] = Place(
                pair(place), icon, lit == 'lit', pair(normal), pair(pressed), pair(highlighted),
                tuple(float(n) for n in size.split(',')) if size != '-' else None)
    return places


class Sets:
    """The buttons of all sets that are there, on their titles."""

    def __init__(self, english, releases, installs=None):
        """installs: {folder of releases.py: where it is instead}"""
        data = next((os.path.join(english, name) for name in sorted(os.listdir(english))
                     if name.lower() == 'data'), english)

        def path(name):
            if name.startswith(ENGLISH):
                folder, name = data, name[len(ENGLISH):]
            else:
                root, _, rest = name.partition('/')
                folder, name = os.path.split(os.path.join(
                    (installs or {}).get(root) or os.path.join(releases, root), rest))
            if not os.path.isdir(folder):
                return None
            return next((os.path.join(folder, found) for found in os.listdir(folder)
                         if found.lower() == name.lower()), None)
        self.files = {name: (path(sprites), path(bitmaps))
                      for name, (sprites, bitmaps) in SETS.items()}
        self.missing = [name for name, paths in self.files.items() if None in paths]
        if 'en' in self.missing:
            raise SystemExit('%s: no H3sprite.lod or H3bitmap.lod' % english)
        self.places = {key: {name: place for name, place in sets.items()
                             if name not in self.missing}
                       for key, sets in read_places().items()}
        self._titles = {}
        self._shots = {}

    def read(self, name, key):
        return member(self.files[name][key.endswith('.pcx')], key)

    def title(self, name):
        if name not in self._titles:
            self._titles[name] = button_layers.title_of(
                lambda key: self.read(name, key)).astype(numpy.uint8)
        return self._titles[name]

    def shots(self, name, key):
        """{state: the set's title with its button on it}"""
        if (name, key) not in self._shots:
            palette, frames, _ = button_layers.button_of(self.read(name, key))
            x, y = self.places[key][name].place
            title, shots = self.title(name), {}
            for state, number in STATES.items():
                frame, shot = frames[number], title.copy()
                height, width = frame.shape
                on = numpy.zeros(title.shape[:2], bool)
                top, left = max(y, 0), max(x, 0)
                part = frame[top - y:600 - y, left - x:800 - x]
                on[top:top + part.shape[0], left:left + part.shape[1]] = part != 0
                shot[on] = palette[part[part != 0]]
                # One set has cyan where it is transparent.
                empty = on & (shot == (0, 255, 255)).all(2)
                shot[empty] = title[empty]
                shots[state] = shot
            self._shots.clear()         # one at a time: a shot is a whole title
            self._shots[name, key] = shots
        return self._shots[name, key]

    def box(self, key, edge=EDGE):
        """(x, y, width, height) of the plate on Complete's title."""
        x, y = self.places[key]['en'].place
        height, width = button_layers.button_of(self.read('en', key))[1][NORMAL].shape
        return x - edge, y - edge, width + 2 * edge, height + 2 * edge

    def alike(self, key, names):
        """Those of the sets that have the same words on a button as the first."""
        words = words_of(names[0], key)
        return [name for name in names if words_of(name, key) == words]

    def within(self, key, name):
        """Where the letters of a set's button can be, with MARGIN around it."""
        width, height = self.box(key, MARGIN)[2:]
        words, shape = words_of(name, key), (height, width)
        return words_at(key, words, shape, MARGIN) \
            & words_at(key, words, shape, MARGIN, WORDS_TAKEN_AT)

    def look(self, name, key, state, edge=EDGE, on=None, move=(0, 0)):
        """(what the set shows, its title), where the icon lies as it does in
        Complete's button. on: the button whose plate it is for, if another."""
        x, y, width, height = self.box(on or key, edge)
        place = self.places[key][name]
        icon = {'n': place.normal, 'p': place.pressed, 'h': place.highlighted}[state]
        at = x + icon[0] + move[0], y + icon[1] + move[1], width, height
        return cut(self.shots(name, key)[state], *at), cut(self.title(name), *at)

    @functools.lru_cache(None)
    def pressed(self, key):
        """(x, y): how far the pressed English icon moves."""
        if key in ICON_PRESSED:
            return ICON_PRESSED[key]
        x, y = self.places[key]['en'].place
        height, width = button_layers.button_of(self.read('en', key))[1][NORMAL].shape
        shots = self.shots('en', key)
        still = shots['n'][y + 20:y + height - 20, x + 20:x + width - 20].astype(int)

        def score(dx, dy):
            return numpy.abs(shots['p'][y + 20 + dy:y + height - 20 + dy,
                                        x + 20 + dx:x + width - 20 + dx] - still).mean()
        return button_layers.best_shift(score, (0, 0), 9)

    def groups(self, key, state):
        """{words: [(what a set shows, its title)]}: the sets with the same
        words in the same drawing count as one."""
        found = {}
        family = FAMILY.get(key, {key: (0, 0)})
        for other, (x, y) in family.items():
            move = x - family[key][0], y - family[key][1]
            if state == 'p' and other != key:
                mine, theirs = self.pressed(key), self.pressed(other)
                move = move[0] + theirs[0] - mine[0], move[1] + theirs[1] - mine[1]
            for name, place in self.places[other].items():
                if place.icon == 'plate':
                    found.setdefault((other, words_of(name, other)), []).append(
                        self.look(name, other, state, on=key, move=move))
        return found

    def digest(self):
        """Of all that the plates are made from."""
        whole = hashlib.sha256(VERSION)
        with open(PLACES, 'rb') as table:
            whole.update(table.read())
        for name in SETS:
            if name not in self.missing:
                whole.update(name.encode())
                for key in (button_layers.TITLE,) + tuple(button_layers.BUTTONS):
                    whole.update(self.read(name, key) or b'none')
        return whole.hexdigest()


def words_of(name, key):
    """The name of the drawing of words that a set has on a button."""
    if key in ('cssarm.def', 'cssroe.def') and name in ('en-ab', 'cs-ab'):
        return 'en-ab'
    if name in ('en', 'en-ab', 'roe-us', 'sod-en'):
        return 'en'
    if name == 'chr-w' and key == 'mmenulg.def':
        return name             # another word for it than in the other two
    if name.startswith('chr-'):
        return 'chr'
    # The names of the campaigns stayed English in these.
    if key in ('csssod.def', 'cssarm.def', 'cssroe.def') and name in ('de', 'fr', 'cs'):
        return 'en'
    return name


# The sword has the colors of letters: golden and white. So its letters are
# looked for only where they are, with MARGIN around the button:
#
#         ..........        __--/        # letters: not the same place in
#        |ARMAGEDDON|___--- _--            two releases
#         `````````` _..--``
#        \\_--```|BLADE|
WORDS_AT = {
    'cssarm.def': {
        'en': ((0, 72, 400, 98), (136, 105, 252, 130)),
        'pl': ((127, 71, 257, 96), (76, 109, 400, 134)),
        'ru': ((133, 75, 269, 99), (82, 100, 400, 128)),
        'zh-tw': ((102, 70, 133, 102), (155, 70, 187, 102), (209, 70, 241, 102), (261, 70, 293, 102)),
        'zh-cn': ((145, 72, 182, 98), (214, 72, 239, 98), (143, 107, 183, 132), (208, 107, 244, 132)),
    },
    # The spar and the ropes of the ship.
    'gtcampn.def': {
        'zh-tw': ((79, 92, 111, 126), (118, 92, 149, 126), (151, 92, 186, 126), (196, 92, 226, 126)),
        'zh-cn': ((103, 92, 146, 124), (151, 92, 197, 124)),
    },
}


# The light of the candle, and the spar's end. The vote does without these: a
# set counts less where its letters can be, and here that would leave too few.
WORDS_TAKEN_AT = {
    'mmenucr.def': {'ru': ((63, 93, 200, 124),)},
    'gtcampn.def': {'es-roe': ((0, 98, 211, 124),)},
}


def words_at(key, words, shape, edge=EDGE, table=WORDS_AT):
    """Where the letters of a button can be: anywhere, but not on a drawing
    that has their color."""
    if words not in table.get(key, {}):
        return numpy.ones(shape, bool)
    place, less = numpy.zeros(shape, bool), MARGIN - edge
    for left, top, right, bottom in table[key][words]:
        place[max(0, top - 3 - less):max(0, bottom + 3 - less),
              max(0, left - 3 - less):max(0, right + 3 - less)] = True
    return place


# --- The vote -------------------------------------------------------------

FAR = 22.                   # a set shows a plate when it is nearer than this


def masked_by_rows(seen, title, outline, far=17):
    """The letters on an icon that has their color. Beside the icon they are
    certain, and the letters of a row have one color all along it:

            beside | on the skulls | beside
        ###.....#..|##(  )##..(##).|#..##    a row's colors, from the
        #.#..#..#..|#.(  )#...(#.).|#..#.    parts beside the icon

    None where too little of the words stands beside it."""
    beside = button_layers.distance(outline, 3) > 2
    ones = numpy.ones(outline.shape, numpy.float32)
    sure = letters_of(seen, title, ones, 0 * seen)[0]
    side = sure & beside
    rows = numpy.nonzero(side.sum(1) >= 4)[0]
    if len(rows) < 8:
        return None
    top, bottom = rows.min(), rows.max()
    alike = numpy.zeros(outline.shape, bool)
    for y in range(top, bottom + 1):
        near = range(max(top, y - 1), min(bottom, y + 1) + 1)
        colors = numpy.concatenate([seen[row][side[row]] for row in near])
        if len(colors) >= 3:
            away = numpy.abs(seen[y][:, None] - colors[None]).max(2)
            alike[y] = numpy.sort(away, 1)[:, 1] < far
    red, green, blue = seen[..., 0], seen[..., 1], seen[..., 2]
    accents = (red - blue > 95) & (green - blue > 60) & (red > 120)
    accents[:max(0, top - 9)] = False
    accents[top + 1:] = False
    found = alike | accents
    found &= count_around(found) >= 4
    within = numpy.zeros(outline.shape, bool)
    within[top:bottom + 1] = True
    found |= (count_around(found) >= 7) & within
    return numpy.where(beside, sure, found)


def around(reach):
    return [(x, y) for x in range(-reach, reach + 1) for y in range(-reach, reach + 1)
            if (x, y) != (0, 0)]


def mean_of_good(values, good, width):
    """Each pixel's mean of the good ones around it."""
    count = blurred(good, width) + 1e-9
    if values.ndim == 2:
        return blurred(values * good, width) / count
    return numpy.stack([blurred(values[..., c] * good, width) for c in range(3)], 2) \
        / count[..., None]


def settled(k, a, votes, few=2.5):
    """Where few sets show the plate, a transparency unlike all that are
    better seen around it takes their middle."""
    for _ in range(3):
        at = numpy.nonzero(votes < few)
        better = numpy.maximum(votes[at], 0.5)
        ks = numpy.array([button_layers.shifted(k, x, y)[at] for x, y in around(2)])
        vs = numpy.array([button_layers.shifted(votes, x, y)[at] for x, y in around(2)])
        count = (vs > better).sum(0)
        ks = numpy.sort(numpy.where(vs > better, ks, numpy.inf), 0)

        def part(share):
            row = numpy.maximum(0, (count - 1) * share).astype(int)
            return numpy.take_along_axis(ks, row[None], 0)[0]
        odd = numpy.zeros(k.shape, bool)
        odd[at] = (count > 0) & ((k[at] < part(0.15) - 0.12) | (k[at] > part(0.85) + 0.12))
        if not odd.any():
            break
        middle = k.copy()
        middle[at] = numpy.where(count > 0, part(0.5), k[at])
        good = (~odd) * numpy.minimum(votes, few)
        a = numpy.where(odd[..., None], mean_of_good(a, good, 0.9), a)
        k = numpy.where(odd, middle, k)
        votes = numpy.where(odd, few / 2, votes)
    return k, a


def without_islands(k, a, votes, few=2.5, small=60):
    """Small islands beside the icon and small holes in it go when few sets
    show them."""
    for island in (True, False):
        mask = k < 0.5 if island else k > 0.25
        numbers = button_layers.parts(mask)
        names, counts = numpy.unique(numbers[mask], return_counts=True)
        for name, count in zip(names, counts):
            part = numbers == name
            if count > small or numpy.median(votes[part]) >= few:
                continue
            if island:
                k, a = numpy.where(part, 1, k), numpy.where(part[..., None], 0, a)
            else:
                good = (~part) * numpy.minimum(votes, few)
                k = numpy.where(part, 0, k)
                a = numpy.where(part[..., None], mean_of_good(a, good, 1.5), a)
    return k, a


def without_specks(k, a, votes, few=5., far=20.):
    """A color that few sets show and that is unlike the middle of what is
    better seen around it takes the mean of those near that middle."""
    a, votes = a.copy(), votes.copy()
    steps = around(2)
    near = numpy.array([1 / (x * x + y * y) ** 0.5 for x, y in steps])[:, None]
    for _ in range(6):
        at = numpy.nonzero((votes < few) & (k < 0.25))
        seen = numpy.minimum(votes, few) * (k < 0.25)
        weight = near * numpy.array(
            [button_layers.shifted(seen, x, y)[at] + 1e-3 for x, y in steps])
        colors = numpy.array([button_layers.shifted(a, x, y)[at] for x, y in steps])
        light = colors.max(2)
        order = numpy.argsort(light, 0)
        total = numpy.take_along_axis(weight, order, 0).cumsum(0)
        half = (total < total[-1] / 2).sum(0)
        middle = numpy.take_along_axis(
            light, numpy.take_along_axis(order, half[None], 0), 0)[0]
        odd = numpy.abs(a[at].max(1) - middle) > far * numpy.clip(votes[at], 0.7, 3)
        if not odd.any():
            break
        weight = weight * (numpy.abs(light - middle) <= far)
        mean = (colors * weight[..., None]).sum(0) / numpy.maximum(weight.sum(0), 1e-6)[:, None]
        odd_at = at[0][odd], at[1][odd]
        a[odd_at] = mean[odd]
        votes[odd_at] = numpy.maximum(votes[odd_at], 0.7)
    return a


def middle(values):
    """The middle one of the nine pixels at and around each."""
    return numpy.median([button_layers.shifted(values, x, y)
                         for x in (-1, 0, 1) for y in (-1, 0, 1)], 0)


def without_dips(k, a):
    """A shadow is smooth. A pixel in it much darker than the middle of
    those around it is left of somebody's letters.

        . . . .        . . . .
        . # . :   ->   . . . :      # darker, no color of its own
        . : : :        . : : :
    """
    for _ in range(4):
        around_k, light = middle(k), a.max(2)
        dips = (around_k - k > .08) & (around_k > .3) & (light < 15) & (middle(light) < 8)
        if not dips.any():
            break
        k = numpy.where(dips, around_k, k)
        a = a * ~dips[..., None]
    return k, a


# The ship's ropes are as thin and dark as what without_dips takes away.
THIN_AND_DARK = 'gtcampn.def',


# The sword lies under two lines of letters in every release, and their
# shadow stays beside its long edges. Its own shadow, fitted where Complete's
# two buttons show it: 0.02 off in the mean.
OWN_SHADOW = {'cssarm.def': (button_layers.Shadow(1., 1.5, 2., 1., 1.),)}


def with_own_shadow(k, a, votes, law):
    """The plate with nothing beside the icon but the shadow of its shape,
    where Complete's own buttons do not show it.

          /  /            /  /
         / # / . :  ->   / # / .        : left of letters
        /  / .          /  / .
    """
    loose = votes < 4.9
    # What is bright is the blade, though some title is mixed with it.
    bright = loose & (k >= .1) & (k < .7) & (a.max(2) > 75)
    a = numpy.where(bright[..., None], numpy.minimum(a / numpy.maximum(1 - k, .3)[..., None], 255), a)
    k = numpy.where(bright, 0, k)
    solid = k < .1
    solid &= ~loose | (count_around(solid) >= 5)        # without single dots on its edge
    for _ in range(2):                                  # nor dark ones on top: that edge is bright
        light = a.max(2) * solid
        top = solid & ~button_layers.shifted(solid, 0, 1)
        solid &= ~(top & loose & (button_layers.shifted(light, 0, -1) > light + 20))
    for _ in range(3):                                  # and without pits in it
        pits = loose & ~solid & (count_around(solid) >= 5)
        near = numpy.maximum(count_around(solid), 1)[..., None]
        a[pits] = (sum(button_layers.shifted(a * solid[..., None], x, y)
                       for x in (-1, 0, 1) for y in (-1, 0, 1)) / near)[pits]
        k[pits] = 0
        solid |= pits
    beside = loose & ~solid
    left = 1 - shade(solid.astype(numpy.float32), law)
    k[beside] = numpy.where(left > .97, 1, left)[beside]
    a[beside] = 0
    # Known now: no release's own button says otherwise.
    return k, a, numpy.where(beside, numpy.maximum(votes, 5), votes)


class Voter:
    """The sets with one drawing of words, and how much each of their pixels
    counts: nothing on the letters, little in their shadow."""

    def __init__(self, shots):
        self.seen = numpy.array([shot[0] for shot in shots], numpy.float32)
        self.titles = numpy.array([shot[1] for shot in shots], numpy.float32)
        shape = self.seen.shape[1:3]
        self.left = numpy.ones(shape, numpy.float32)      # what the letters leave of the plate
        self.weight = numpy.ones(shape, numpy.float32)

    def covered(self, alpha, on_letter, share=1.):
        """Takes out the letters, given how solid they are."""
        shadow = shade(alpha)
        self.left = ((1 - alpha) * (1 - shadow)).astype(numpy.float32)
        clear = numpy.maximum(numpy.clip(1 - 3 * shadow, 0, 1), 0.12 * self.left ** 2)
        self.weight = (share * numpy.where(on_letter, 0.02, clear)).astype(numpy.float32)

    def undone(self):
        return self.seen / numpy.maximum(self.left, 0.15)[..., None]

    def away(self, k, a):
        """How far the set is from showing this plate."""
        plate = self.left[..., None] * (k[..., None] * self.titles + a)
        return numpy.median(numpy.abs(self.seen - plate).max(3), 0) / numpy.maximum(self.left, 0.3)

    def proposals(self):
        if len(self.seen) > 1:
            k, a, spread = solved(self.undone(), self.titles)
            sure = spread > 25
            yield numpy.where(sure, k, 1), numpy.where(sure[..., None], a, 0)
        yield 0 * self.left, self.seen.mean(0) / numpy.maximum(self.left, 0.15)[..., None]
        # The title in a shadow: the colors of the title, only darker.
        shown = (self.undone() * self.titles).sum((0, 3))
        yield numpy.clip(shown / numpy.maximum((self.titles ** 2).sum((0, 3)), 1), 0, 1), \
            numpy.zeros(self.seen.shape[1:], numpy.float32)


def elected(voters, proposals, shape):
    """(K, A, votes): at each pixel the proposal that most voters show."""
    best = numpy.full(shape, -9., numpy.float32)
    k, a, votes = numpy.zeros(shape), numpy.zeros(shape + (3,)), numpy.zeros(shape)
    for kk, aa in proposals:
        count = numpy.zeros(shape, numpy.float32)
        error = numpy.zeros(shape, numpy.float32)
        for voter in voters:
            away = voter.away(kk, aa)
            yes = (away < FAR) * voter.weight
            count += yes
            error += yes * away
        some = numpy.minimum(1, count)
        impossible = (aa.max(2) > 255 * (1 - kk) + 14) | (aa.min(2) < -14)
        # Few pixels of an icon have the title's color by chance.
        simple = numpy.maximum(kk, 0.8 * (aa.max(2) == 0) * (kk > 0.1))
        score = count - error / numpy.maximum(count, 1e-6) / FAR * some + 0.4 * simple * some \
            - 2 * impossible
        better = score > best
        best[better], k[better], a[better], votes[better] = \
            score[better], kk[better], aa[better], count[better]
    for _ in range(2):          # from the winner to the mean of its voters
        seen = numpy.concatenate([voter.undone() for voter in voters])
        titles = numpy.concatenate([voter.titles for voter in voters])
        weight = numpy.array([(voter.away(k, a) < FAR) * voter.weight / len(voter.seen)
                              for voter in voters for _ in voter.seen])[..., None]
        total = numpy.maximum(weight.sum(0), 1e-6)
        middle, ground = (seen * weight).sum(0) / total, (titles * weight).sum(0) / total
        spread = ((titles - ground) ** 2 * weight).sum((0, 3))
        slope = ((seen - middle) * (titles - ground) * weight).sum((0, 3))
        many = weight.sum(0)[..., 0] > 0.04
        k = numpy.where(many, numpy.clip((slope + 300 * k) / (spread + 300), 0, 1), k)
        a = numpy.where(many[..., None], middle - k[..., None] * ground, a)
    return k, a, votes


def plate(sets, key, state, rounds=4, outline=None):
    """(K, A, votes) of a button's icon without words: how much of the title
    is seen, what the icon adds, and how many drawings of words show it."""
    groups = sets.groups(key, state)
    voters = [Voter(shots) for shots in groups.values()]
    shape = voters[0].left.shape
    # {number of a voter: where its letters are}, for the sword
    places = [words_at(*words, shape) for words in groups]
    for voter, place in zip(voters, places):
        voter.weight = numpy.where(place & ~place.all(), 0.3, 1).astype(numpy.float32)
    # The letters are found against the plate, and the plate without them: a
    # few rounds of both. The skulls have the color of letters; there the
    # letters come from their rows, which needs the icon's outline first.
    fixed = []
    if key in SKULLS and outline is None:
        outline = plate(sets, key, state, 2, outline=False)[0] < 0.6
    if key in SKULLS and outline is not False:
        rounds = 1
        for voter in voters:
            masks = [masked_by_rows(seen, title, outline)
                     for seen, title in zip(voter.seen, voter.titles)]
            masks = [mask for mask in masks if mask is not None]
            fixed.append(bool(masks))
            if masks:
                letters = numpy.mean(masks, 0) > 0.5
                voter.covered(letters.astype(float), button_layers.distance(letters, 2) <= 1.5)
            else:
                voter.weight *= 0.02
    everything = [numpy.concatenate(whole) for whole in
                  ([voter.seen for voter in voters], [voter.titles for voter in voters])]
    always = [(numpy.ones(shape, numpy.float32), numpy.zeros(shape + (3,), numpy.float32)),
              solved(*everything)[:2]]
    k = a = None
    for turn in range(rounds + 1):
        proposals = always + [pair for voter in voters for pair in voter.proposals()] \
            + ([(k, a)] if turn else [])
        k, a, votes = elected(voters, proposals, shape)
        k, a = settled(k, a, votes)
        k, a = without_islands(k, a, votes)
        # What no set shows comes from the nearest pixels that are shown.
        good = (votes > 0.6).astype(float)
        some = blurred(good, 1.) > 1e-4
        share = numpy.where(some, numpy.clip(votes / 0.6, 0, 1), 1)
        k = share * k + (1 - share) * mean_of_good(k, good, 1.)
        a = share[..., None] * a + (1 - share)[..., None] * mean_of_good(a, good, 1.)
        if turn == rounds:
            break
        for number, voter in enumerate(voters):
            found = [letters_of(seen, title, k, a)
                     for seen, title in zip(voter.seen, voter.titles)]
            sure = (numpy.mean([f[0] for f in found], 0) > 0.4) & places[number]
            if fixed:
                if not fixed[number]:   # the first plate shows where these are
                    sure |= count_around(sure) >= 4
                    voter.covered(sure.astype(float),
                                  button_layers.distance(sure, 2) <= 1.5, 0.6)
                continue
            alpha = button_layers.letters(voter.seen, voter.titles, k, a, places[number])[0]
            alike = (numpy.mean([f[1] for f in found], 0) > 0.4) & (count_around(sure) > 0) \
                & places[number]
            shadow = shade(numpy.maximum(alpha, alike * 0.6))
            voter.left = ((1 - alpha) * (1 - shade(alpha))).astype(numpy.float32)
            clear = numpy.maximum(numpy.clip(1 - 3 * shadow, 0, 1), 0.12 * voter.left ** 2)
            voter.weight = numpy.where(alpha > 0.02, 0.02, numpy.where(alike, 0.2, 1)
                                       * clear).astype(numpy.float32)
    a = numpy.clip(a, 0, 255 * (1 - k)[..., None])
    if not fixed:
        # The mean of what is better seen around a color that hardly any shows.
        good = numpy.clip(votes - 0.4, 0, 2) ** 2 + 1e-6
        share = numpy.clip((votes - 0.5) / 1.2, 0, 1)
        share = numpy.where((k < 0.1) & (blurred(good, 1.3) > 1e-3), share, 1)[..., None]
        a = share * a + (1 - share) * mean_of_good(a, good, 1.3)
    # Of the campaigns' buttons there are only five.
    return k, without_specks(k, a, votes, min(5., 0.6 * len(voters))), votes


# --- The file -------------------------------------------------------------

def lit(sets, key, k, a):
    """(alpha, shadow, what the icon adds) of the highlighted icon, from its
    normal plate: how solid it is, and how dark the shadow on the light is.

    Complete's main menu keeps next to nothing of the shadow in the light and
    its new game menu four fifths, so the share is measured on the English
    button. What is black beside the icon is as much its own edge as the
    highlighted buttons show it black, and its shadow where they show it lit."""
    alpha = button_layers.icon_alpha(k, a)
    black = button_layers.dark(k, a)
    shadow = numpy.clip(1 - k / numpy.maximum(1 - alpha, .02), 0, 1) * (alpha < .95)
    # What no set shows is the icon's if its shadow does not fall there.
    ours, sure = 0., 2000 * numpy.ones(k.shape)
    solid = sure * numpy.where(button_layers.rim(k, a), numpy.clip(2.5 - 4 * shade(alpha), 0, 1), 1)
    for name, place in sorted(sets.places[key].items(), key=lambda item: item[0] != 'en'):
        if place.icon != 'plate':
            continue
        seen, title = sets.look(name, key, 'n', MARGIN)
        letter = button_layers.letters([seen], [title], k, a, sets.within(key, name))[0]
        clear = (letter < .02) & (shade(letter) < .05)
        shining = button_layers.shining(alpha)
        light = button_layers.glow(1 - (1 - shining) * (1 - letter))[..., None]
        title = title * (1 - light) + 255 * light
        seen = sets.look(name, key, 'h', MARGIN)[0]
        there = clear & (alpha < .01) & (shadow > .1) & (distance((alpha > .5) | black, 4) > 1)
        dark = (shadow[..., None] * title)[there]
        share = numpy.clip(((title - seen)[there] * dark).sum() / max((dark ** 2).sum(), 1), 0, 1)
        if name == 'en':
            ours = share
        lit_shadow = (1 - share * shadow)[..., None] * title
        solid += clear * ((lit_shadow - seen) * (lit_shadow - a)).sum(2)
        sure += clear * ((lit_shadow - a) ** 2).sum(2)
    alpha = button_layers.icon_alpha(k, a, numpy.clip(solid / sure, 0, 1))
    lone = black & (alpha > 0) & (count_around(alpha > .3) < 3)
    alpha = numpy.where(lone, 0, alpha)
    shadow = ours * numpy.clip(1 - k / numpy.maximum(1 - alpha, .02), 0, 1) * (alpha < .95)
    return alpha, shadow, a * (alpha > 0)[..., None]


COMPLETE = 'en', 'cs'       # the sets made for Complete's title


def with_complete(sets, key, state, k, a, votes):
    """The plate with the shadow of Complete's own buttons where no letter
    of theirs is near. The older releases outvote them, and their pressed
    icon has a narrower shadow. Where a button shows the bare title its
    frame may only end, so that tells nothing."""
    left = numpy.ones(k.shape)
    for name in COMPLETE:
        place = sets.places[key].get(name)
        if place is None or place.icon != 'plate' or place.size:
            continue
        seen, title = sets.look(name, key, state, MARGIN)
        alpha = button_layers.letters([seen], [title], k, a, sets.within(key, name))[0]
        square = numpy.maximum((title * title).sum(2), 1)
        own = numpy.clip((seen * title).sum(2) / square, 0, 1)
        clear = (alpha < .02) & (shade(alpha) < .005) & (a.max(2) < 30) \
            & (numpy.abs(seen - own[..., None] * title).max(2) < 14) \
            & (distance(alpha > .05, 8) > 6)
        clear &= count_around(clear) >= 5
        left = numpy.where(clear, numpy.minimum(left, own), left)
        if name == COMPLETE[0]:
            english = seen, title, alpha
    known = left < numpy.minimum(k - .02, .97)      # darker than the others show it
    k, a = numpy.where(known, left, k), a * ~known[..., None]

    # The English frame holds the whole icon: the title is bare around it and
    # where the button shows it, and what differs from the button is wrong.
    seen, title, alpha = english
    bare = numpy.ones(k.shape, bool)
    inside = (slice(MARGIN, -MARGIN),) * 2
    same = (numpy.abs(seen - title).max(2) < 6) & (alpha < .02)
    bare[inside] = (same & ((count_around(same) >= 6) | (k > .9) & (a.max(2) < 10)))[inside]
    k, a = numpy.where(bare, 1, k), a * ~bare[..., None]
    wrong = ~bare & (alpha < .02) & (shade(alpha) < .02) & (distance(alpha > .3, 4) > 3) \
        & (numpy.abs(k[..., None] * title + a - seen).max(2) > 20)
    wrong[:MARGIN], wrong[-MARGIN:], wrong[:, :MARGIN], wrong[:, -MARGIN:] = (False,) * 4
    k = numpy.where(wrong, numpy.minimum(k, (seen / numpy.maximum(title, 1)).min(2)), k)
    a = numpy.where(wrong[..., None], numpy.maximum(seen - k[..., None] * title, 0), a)
    return k, a, numpy.where(known | bare | wrong, numpy.maximum(votes, 5), votes)


class Plates:
    """The icons of Complete's menu buttons, from the file at `path`; made
    and written there when it was not made from the sets that are there.
    Without `releases` the file is all there is, and must be there."""

    def __init__(self, english, releases, path, installs=None, report=print):
        self.sets = Sets(english, releases or '', installs)
        self.made = {}
        digest, version = self.sets.digest(), VERSION.decode()
        found = os.path.exists(path) and numpy.load(path)
        if found and ('version' not in found.files or str(found['version']) != version):
            report('buttons: %s is of another version of button_plates.py' % path)
            found = None
        if not found and releases is None:
            raise SystemExit('%s: no icons of the menu buttons of version %s; '
                             'tools/button_plates.py makes them' % (path, version))
        if found and (str(found['digest']) == digest or self.sets.missing):
            if str(found['digest']) != digest and releases is not None:
                report('buttons: the icons of %s, not compared with the sets: no %s'
                       % (path, ' '.join(self.sets.missing)))
            self.made = {name: found[name].astype(numpy.float32)
                         for name in found.files if name not in ('digest', 'version')}
            return
        for name in self.sets.missing:
            report('buttons: the plates are made without %s (%s)' % (name, SETS[name][0]))
        self.make(report)
        numpy.savez_compressed(path, digest=digest, version=version, **{
            name: values.astype(numpy.uint8) for name, values in self.made.items()})

    def make(self, report, keys=button_layers.BUTTONS):
        """The icons of these buttons from the sets."""
        wanted = [(key, state) for key in keys for state in PLATES]
        for number, (key, state) in enumerate(wanted):
            report('buttons: plate %d of %d, %s %s' % (number + 1, len(wanted), key, state))
            k, a, votes = button_layers.solid_plate(*plate(self.sets, key, state))
            k, a, votes = with_complete(self.sets, key, state, k, a, votes)
            if key not in THIN_AND_DARK:
                k, a = without_dips(k, a)
            if key in OWN_SHADOW:
                k, a, votes = with_own_shadow(k, a, votes, OWN_SHADOW[key])
            self._keep(key, state, 255 * k, a, 10 * votes)
        for key in keys:
            alpha, shadow, added = lit(self.sets, key, *self.plate(key, 'n'))
            self._keep(key, 'h', 255 * alpha, added, 255 * shadow)

    def _keep(self, key, state, *layers):
        for number, values in enumerate(layers):
            self.made['%s %s %d' % (key, state, number)] = \
                numpy.rint(numpy.clip(values, 0, 255)).astype(numpy.float32)

    def plate(self, key, state):
        """(K, A), with MARGIN around the button."""
        return self.made['%s %s 0' % (key, state)] / 255, self.made['%s %s 1' % (key, state)]

    def votes(self, key, state):
        """How many drawings of words show each pixel of the plate."""
        return self.made['%s %s 2' % (key, state)] / 10

    def lit(self, key):
        """(alpha, shadow, added) of the highlighted icon."""
        alpha, added, shadow = (self.made['%s h %d' % (key, number)] for number in range(3))
        return alpha / 255, shadow / 255, added


def misplaced(plates):
    """[(button, set, state, table's place, a better one)]: each icon must
    lie on its plate better than a pixel beside it."""
    found = []
    for key, sets in plates.sets.places.items():
        for name, place in sets.items():
            if place.icon != 'plate':
                continue
            for state in PLATES:
                k, a = plates.plate(key, state)
                ys, xs = numpy.nonzero((k < 0.05) & (a.max(2) > 60))
                step = max(1, len(ys) // 900)
                ys, xs = ys[::step] + 2, xs[::step] + 2
                seen = plates.sets.look(name, key, state, MARGIN + 2)[0]

                def score(dx, dy):
                    away = numpy.abs(seen[ys + dy, xs + dx] - a[ys - 2, xs - 2]).mean(1)
                    return numpy.sort(away)[:int(0.35 * len(away))].mean()
                best = button_layers.best_shift(score, (0, 0), 1)
                if best != (0, 0):
                    found.append((key, name, state, best, score(0, 0), score(*best)))
    return found


def sets_of(release, sets):
    """The sets with the words of a release of releases.py."""
    names = [name for name in OF_RELEASE.get(release, (release,)) if name in SETS]
    found = tuple(name for name in names if name not in sets.missing)
    if not found:
        raise SystemExit('buttons: the menu buttons of %s are not where button_plates.py '
                         'looks for them (%s)' % (release, ' '.join(names) or 'no set'))
    return found


def main():
    parser = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    parser.add_argument('--english', required=True, help='the English Complete')
    parser.add_argument('--releases', required=True, help='the folder of releases.py')
    parser.add_argument('--out', default=FILE)
    parser.add_argument('--check', action='store_true',
                        help='also try each icon a pixel beside its place in button_places.tsv')
    args = parser.parse_args()
    plates = Plates(args.english, args.releases, args.out)
    print('%s: %d icons' % (args.out, len(button_layers.BUTTONS)))
    if args.check:
        wrong = misplaced(plates)
        for key, name, state, move, there, better in wrong:
            print('%s %s %s: lies better by %d,%d (%.1f, not %.1f)'
                  % ((key, name, state) + move + (better, there)))
        print('%d icons lie beside their place' % len(wrong))
        return 1 if wrong else 0


if __name__ == '__main__':
    sys.exit(main())
