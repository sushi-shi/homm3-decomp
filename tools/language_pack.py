#!/usr/bin/env python3
"""language_pack - make a language pack from a localized installation.

    python3 tools/language_pack.py --english DIR --english-exe HEROES3.EXE
                                   --localized DIR [--out languages]
    python3 tools/language_pack.py --english DIR --english-exe HEROES3.EXE
                                   --releases DIR --pack de [--out languages]

DIR is an installed game: the folder with Data/ and the game's program.
--english names the English Complete installation and --english-exe its
GOG Complete 4.0 program (the build this tree reproduces). --localized
names the localized one; its program is found beside Data/. --pack makes
a pack of releases.py instead, from the release folders under --releases;
such a pack can take its text from several. The pack goes to OUT/CODE/
(docs/localization.md):

  pack.ini          the format, the language's name in its own code page, the
                    code page, the releases it came from, the places of its
                    buttons and the keyboard of its text entry
  lang.lod          the members of the four Complete archives whose bytes
                    differ from the English ones: the text resources, merged
                    row by row with the English ones, the fonts, and the
                    pictures (.pcx, .def)
  messages.po, .mo  the release's text for the messages compiled into the
                    game (locales/messages.def), as gettext keeps them: the
                    code, the English text, the release's text and, in the
                    .po, where the two programs hold it
  untranslated.txt  the messages that stay English, and why
  characters.bin    the characters and glyphs of a double-byte language
  maps/FILE.lang    the release's texts of a map or campaign, by their places,
                    from locales/maps (tools/map_catalog.py)
  coverage.tsv      every message, text cell and map text: translated, the
                    same, missing or rejected, with the reason and the release
                    it comes from
  report.txt        what was taken, what stayed English and why

The text resources keep the English files' layout: a row or a cell the
release lacks stays English, and a cell that is a number in English stays
English, so that a pack changes words and never rules. Files that hold
rules only (costs, animation and movement tables) are never taken.

tools/validate_pack.py checks a pack against locales/exceptions/CODE.txt.
The pack holds the release's own text. Nothing is translated here.
"""
import argparse
import collections
import difflib
import hashlib
import json
import os
import re
import struct
import sys
import zlib

import numpy

import character_set
import check_messages
import button_layers
import button_plates
import compiled_strings
import fonts
import pack_maps
import releases
from pictures import pixels

# Complete searches its sprites in H3sprite then H3ab_spr, its bitmaps in
# H3bitmap then H3ab_bmp (resourcemanager.cpp, g_completeSpriteArchives).
# The five-language Chronicles disc has a pair for each language, and what
# they share in one more.
SEARCH_ORDER = (('H3sprite.lod', 'H3ab_spr.lod', 'xlSprite.lod', 'lsprite.lod'),
                ('H3bitmap.lod', 'H3ab_bmp.lod', 'xlBitmap.lod', 'lbitmap.lod', 'bitmap.lod',
                 '../bitmap.lod'))

# The text resources the game reads, by reader.
SPREADSHEETS = {
    'artraits.txt', 'artslots.txt', 'bldgneut.txt', 'bldgspec.txt',
    'campdiag.txt', 'camphigh.txt', 'crbanks.txt', 'crtraits.txt',
    'dwelling.txt', 'hctraits.txt', 'help.txt', 'herospec.txt',
    'hotraits.txt', 'regions.txt', 'seerhut.txt', 'sptraits.txt',
    'sstraits.txt', 'townname.txt',
}
TEXTS = {
    'advevent.txt', 'arraytxt.txt', 'artevent.txt', 'campbttn.txt',
    'camptext.txt', 'castinfo.txt', 'credits.txt', 'crgen1.txt',
    'crgen4.txt', 'genrltxt.txt', 'hallinfo.txt', 'herobios.txt',
    'heroscrn.txt', 'jktext.txt', 'lcdesc.txt', 'mineevnt.txt',
    'minename.txt', 'objnames.txt', 'overview.txt', 'plcolors.txt',
    'priskill.txt', 'randsign.txt', 'randtvrn.txt', 'restypes.txt',
    'skilllev.txt', 'tcommand.txt', 'tentcolr.txt', 'terrname.txt',
    'turndur.txt', 'tvrninfo.txt', 'vcdesc.txt', 'xtrainfo.txt',
}
# The format of the packs, which the game checks (kPackFormat in
# src/Game/language.cpp). Raise both when an older game would show a new
# pack wrongly, or a new game an old one.
PACK_FORMAT = 4
PICTURES = ('.pcx', '.def')
FONTS = ('.fnt',)
MAPS = ('.h3m', '.tut', '.h3c')
# A font that only one file's text is written with.
FONT_TEXT = {'credits.fnt': 'credits.txt'}

# The game's own next smaller font of the same kind, for a text that fits its
# field in none of the releases' versions of the font: labels, and the titles
# of scenarios and campaigns.
SMALLER_FACE = {'smalfont.fnt': 'tiny.fnt', 'bigfont.fnt': 'medfont.fnt',
                'medfont.fnt': 'smalfont.fnt'}
# In a double-byte language every font has the same kind of glyphs, in the
# sizes of characters.bin.
SMALLER_GLYPHS = {'bigfont.fnt': 'medfont.fnt', 'medfont.fnt': 'smalfont.fnt',
                  'smalfont.fnt': 'tiny.fnt', 'calli10r.fnt': 'smalfont.fnt',
                  'verd10b.fnt': 'smalfont.fnt', 'times08r.fnt': 'tiny.fnt'}

# The releases an installed game can be, by the language of its
# goggame-*.info or its program's SHA-256 (releases.py).
LANGUAGES = {'Russian': 'ru', 'Polish': 'pl', 'French': 'fr'}
PROGRAMS = {
    'c05d181c47820bdf8b3678636b5209fbdedb2ffada21fea7edfff68ac5388a93': 'zh-tw',
    '3f5068703f25f392a61e9e120f2f1f00016c4b83e04c714f169333618c0218f4': 'zh-cn',
}

NUMBER = re.compile(rb'^\s*[-+]?(\d+[.,]?\d*|[.,]\d+)?%?\s*$')
FORMAT = re.compile(rb'%[-+ #0]*\d*(?:\.\d+)?[hlI]*[diouxXcsSfegEGp%]')


# --- LOD archives ---------------------------------------------------------

class Lod:
    """A LOD archive: a 92-byte header ('LOD\\0', entry count at 8), then
    32-byte records {name[16], offset, size, attributes, packed size}. A
    member with a packed size is a zlib stream."""

    def __init__(self, path):
        with open(path, 'rb') as file:
            self.data = file.read()
        if self.data[:3] != b'LOD':
            raise SystemExit('%s: not a LOD archive' % path)
        count = struct.unpack_from('<I', self.data, 8)[0]
        self.members = {}
        for i in range(count):
            record = self.data[0x5c + 32 * i:0x5c + 32 * i + 32]
            name = record[:16].split(b'\0', 1)[0].decode('latin-1')
            offset, size, attributes, packed = struct.unpack_from('<4I', record, 16)
            if name:
                self.members[name.lower()] = (name, offset, size, attributes, packed)

    def read(self, key):
        name, offset, size, attributes, packed = self.members[key]
        if packed:
            return zlib.decompress(self.data[offset:offset + packed])
        return self.data[offset:offset + size]


def archives_of(folder):
    """The bitmap archives in the order in which the game searches them."""
    found = {name.lower(): os.path.join(root, name)
             for root, _, names in os.walk(folder) for name in names}
    return [found[name.lower()] for name in SEARCH_ORDER[1] if name.lower() in found]


def map_files(folder):
    """{file name in lower case: [(where it is, bytes)]} of a release: the
    files of the folder, then the campaigns in the archives."""
    found = {}
    for root, _, names in sorted(os.walk(folder)):
        for name in sorted(names):
            path, key = os.path.join(root, name), name.lower()
            if key.endswith(MAPS):
                with open(path, 'rb') as file:
                    found.setdefault(key, []).append((os.path.relpath(path, folder), file.read()))
    for path in archives_of(folder):
        lod = Lod(path)
        for member in lod.members:
            if member.endswith(MAPS):
                found.setdefault(member, []).append(('%s/%s' % (os.path.basename(path), member),
                                                     lod.read(member)))
    return found


def write_lod(path, members):
    """members: [(name, attributes, bytes)]. The directory is sorted by
    name without case, as LODFile::Find searches it."""
    members = sorted(members, key=lambda m: m[0].lower().encode('latin-1'))
    header = struct.pack('<4sII80s', b'LOD\0', 200, len(members), b'')
    directory = b''
    body = b''
    offset = len(header) + 32 * len(members)
    for name, attributes, data in members:
        packed = zlib.compress(data, 9)
        directory += struct.pack('<16sIIII', name.encode('latin-1'),
                                 offset + len(body), len(data), attributes,
                                 len(packed))
        body += packed
    with open(path, 'wb') as out:
        out.write(header + directory + body)


def find(folder, name):
    """The entry of folder that is name without regard to case."""
    for entry in os.listdir(folder):
        if entry.lower() == name.lower():
            return os.path.join(folder, entry)
    return None


def installed_members(install):
    """{key: (name, attributes, archive, key)} as Complete finds them."""
    data = find(install, 'Data') or install
    lods = {}
    for order in SEARCH_ORDER:
        for archive in order:
            folder, name = os.path.split(archive)
            path = find(os.path.join(data, folder), name)
            # The shared archive belongs to a language's own.
            if path and (not folder or find(data, 'lbitmap.lod')):
                lods[archive] = Lod(path)
    if not lods:
        raise SystemExit('%s: no game archives' % install)
    found = {}
    for order in SEARCH_ORDER:
        for archive in reversed(order):
            lod = lods.get(archive)
            if not lod:
                continue
            for key, member in lod.members.items():
                found[key] = (member[0], member[3], lod, key)
    return found


class Source:
    """A release the pack takes from: its members, those of the English
    editions it translates, and its program (releases.py)."""

    def __init__(self, release, root, install=None):
        def folder(name):
            return install or os.path.normpath(os.path.join(root, name))
        self.key = release
        _, self.label, self.codepage, english, programs = releases.RELEASES[release]
        self.folder = folder(releases.RELEASES[release].folder)
        self.members = installed_members(self.folder)
        self.english = [installed_members(folder(name)) for name in english]
        self.program = programs and program_of(folder(programs[0]))
        self.english_program = programs and programs[1] and program_of(folder(programs[1]))

    def read(self, key):
        return read_member(self.members, key)


def read_member(members, key):
    return members[key][2].read(members[key][3]) if key in members else None


# --- Text resources -------------------------------------------------------

def rows_of(data):
    """The rows the game's readers count: CR ends a row and the byte after
    it is skipped (docs/formats/text.md)."""
    rows = []
    start = 0
    while True:
        cr = data.find(b'\r', start)
        if cr < 0:
            break
        rows.append(data[start:cr])
        start = cr + 2
    return rows, data[start:]


def joined_rows(rows):
    """Rows with a quoted field that spans lines, joined by LF. The English
    files break such a field with LF alone; a release may use CR LF, as
    CD Projekt's mineevnt.txt does, which splits it for the game's readers."""
    out = []
    pending = None
    for row in rows:
        if pending is not None:
            pending += b'\n' + row
            if pending.count(b'"') % 2 == 0:
                out.append(pending)
                pending = None
        elif row.count(b'"') % 2:
            pending = row
        else:
            out.append(row)
    if pending is not None:
        out.append(pending)
    return out


def numeric(cell):
    return NUMBER.match(cell) is not None


def cell_kind(cell):
    if not cell.strip():
        return 'E'
    return 'N' if numeric(cell) else 'T'


# A text the game passes to printf must take what Complete passes: the
# release's conversions, by kind, must begin the English ones. Buka's level
# and class lines put the class before the level, and its code passes them
# in that order; Complete's passes the level first.
CONVERSION = re.compile(rb'%%|%[-+#0]*\d*(?:\.\d+)?[hlI]*([diouxXcsSfegEGp])')
KINDS = {b'd': 'i', b'i': 'i', b'u': 'i', b'o': 'i', b'x': 'i', b'X': 'i', b'c': 'i',
         b's': 's', b'S': 's', b'f': 'f', b'e': 'f', b'g': 'f', b'E': 'f', b'G': 'f', b'p': 'p'}


def conversions(text):
    return ''.join(KINDS[m.group(1)] for m in CONVERSION.finditer(text) if m.group(1))


def passed_arguments():
    """{code: (kinds, whether they may be numbered)} of
    locales/arguments.txt."""
    path = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'locales',
                        'arguments.txt')
    found = {}
    if os.path.exists(path):
        for line in open(path, encoding='utf-8'):
            fields = line.rstrip('\n').split('\t')
            if len(fields) == 4 and not line.startswith('#'):
                found[fields[0]] = (fields[1], fields[2] == 'any')
    return found


PASSED = passed_arguments()


def fitted(code, english, localized):
    """The release's text as the game's printf can take it, or None.

    The game passes what the English text takes, or what PASSED says. The
    release's conversions, by kind, must be the first of those; or, where
    the game can number them, any of them, which are then numbered. The
    release does not say which of two strings it means, so those keep their
    order:

        passed     level i, class s
        release    %s %d ...    ->    %2$s %1$d ...
    """
    row = code.rsplit(':', 1)[0]
    if b'%' in CONVERSION.sub(b'', english):
        # "a 40% chance" is no format, and "eine 40%ige Chance" neither.
        return localized
    kinds, numbered = PASSED.get(code) or PASSED.get(row + ':*') or (conversions(english), False)
    theirs = conversions(localized)
    if kinds.startswith(theirs):
        return localized
    places = {kind: [i for i, k in enumerate(kinds) if k == kind] for kind in set(kinds)}
    if not numbered or any(theirs.count(kind) > len(places.get(kind, ())) for kind in theirs):
        return None

    def number(match):
        if not match.group(1):
            return match.group(0)
        place = places[KINDS[match.group(1)]].pop(0)
        return b'%' + str(place + 1).encode() + b'$' + match.group(0)[1:]
    return CONVERSION.sub(number, localized)


def has_words(text):
    return re.search(rb'[A-Za-z]{2}', text) is not None


def used_rows(data):
    """The rows of a file up to the last one that is not empty. What
    follows the last CR counts too: a release may not end its last row."""
    rows, tail = rows_of(data)
    rows = rows + [tail]
    while rows and not rows[-1].strip():
        rows.pop()
    return rows


def words(cell):
    """A text without its quotes and its breaks, to compare it with."""
    return b' '.join(unquoted(cell).split())


def alike(first, second):
    """Whether two English editions say the same: word for word, but for the
    spelling of a word (armor and armour, artifact and artefact, and a few
    slips that a later edition put right). A number, a conversion or a
    name of another length is another text."""
    first, second = words(first), words(second)
    if first == second:
        return True
    a, b = first.split(b' '), second.split(b' ')
    if abs(len(a) - len(b)) > 1 or conversions(first) != conversions(second):
        return False
    if len(a) != len(b):
        a, b = [first.replace(b' ', b'')], [second.replace(b' ', b'')]
        return a == b
    letters = re.compile(rb'[^A-Za-z]')
    return all(m == n or not re.search(rb'[0-9%]', m + n) and letters.sub(b'', m) == letters.sub(b'', n)
               or not re.search(rb'[0-9%]', m + n) and min(len(m), len(n)) >= 4
               and difflib.SequenceMatcher(None, m, n, autojunk=False).ratio() >= 0.8
               for m, n in zip(a, b))


def row_pairs(key, complete, counterpart):
    """{row of Complete's file: the row of another English edition with the
    same text}. Rows moved between the editions, and some were added:

        Shadow of Death      Complete
        0  heading           0  heading
        1  Adela       <---- 1  Adela
        2  Adelaide    <--+  2  (new)
                          +- 3  Adelaide

    Rows that have some equal cell of text in the same stretch pair too;
    each of their cells is compared by itself later."""
    def tokens(rows):
        if key not in SPREADSHEETS:
            return [words(row) for row in rows]
        return [tuple(words(c) for c in row.split(b'\t') if cell_kind(c) == 'T') for row in rows]
    mine, theirs = tokens(complete), tokens(counterpart)
    pairs = {}
    for tag, a1, a2, b1, b2 in difflib.SequenceMatcher(None, mine, theirs,
                                                       autojunk=False).get_opcodes():
        if tag == 'equal':
            pairs.update((a1 + k, b1 + k) for k in range(a2 - a1))
        elif tag == 'replace' and key not in SPREADSHEETS:
            start = b1
            for i in range(a1, a2):
                j = next((j for j in range(start, b2) if complete[i].strip()
                          and alike(complete[i], counterpart[j])), None)
                if j is not None:
                    pairs[i] = j
                    start = j + 1
        elif tag == 'replace':
            free = list(range(b1, b2))
            for i in range(a1, a2):
                best = max(free, key=lambda j: (len(set(mine[i]) & set(theirs[j])), -abs(
                    (j - b1) - (i - a1))), default=None)
                if best is not None and set(mine[i]) & set(theirs[best]):
                    pairs[i] = best
                    free.remove(best)
    # A row that went elsewhere, when its text is there once only.
    taken = set(pairs.values())
    for i, token in enumerate(mine):
        if i not in pairs and token and theirs.count(token) == 1 \
                and theirs.index(token) not in taken:
            pairs[i] = theirs.index(token)
    return pairs


def cell_pairs(ecells, lcells):
    """{cell of an English row: the release's cell}, by kind (number, empty,
    text): a release may add a column, as Buka's crtraits.txt adds a third
    name form."""
    matcher = difflib.SequenceMatcher(None, [cell_kind(c) for c in ecells],
                                      [cell_kind(c) for c in lcells], autojunk=False)
    return {a1 + k: b1 + k for tag, a1, a2, b1, _ in matcher.get_opcodes() if tag == 'equal'
            for k in range(a2 - a1)}


class Text:
    """What one release has for one text file of Complete: per (row, cell)
    a (status, text, detail); cell is None in a file of plain rows."""

    def __init__(self):
        self.found = {}
        self.rules = []       # (row, cell, English, the release's), numbers that differ
        self.notes = []


LACKS = 'the release lacks this place'


def text_of(key, complete, source):
    """The Text of a file: what the release has where its English edition
    says the same as Complete."""
    result = Text()
    localized = source.read(key)
    crows, _ = rows_of(complete)
    places = [(i, j if key in SPREADSHEETS else None) for i, row in enumerate(crows)
              for j, cell in enumerate(row.split(b'\t') if key in SPREADSHEETS else [row])
              if cell_kind(cell) == 'T']
    if localized is None:
        result.found = {place: ('missing', None, 'the release has no such file')
                        for place in places}
        return result
    lrows, _ = rows_of(localized)
    if not source.english:
        # The rows of Complete itself.
        counterpart, pairs = crows, None
        if len(lrows) != len(crows) and len(joined_rows(lrows)) == len(crows):
            lrows = joined_rows(lrows)
            result.notes.append('%s: quoted fields broken by CR LF, joined by LF' % key)
        if len(lrows) != len(crows):
            result.notes.append('%s: %d rows, English %d' % (key, len(lrows), len(crows)))
    else:
        lrows = used_rows(localized)
        counterpart = None
        for members in source.english:
            data = read_member(members, key)
            if data is None:
                continue
            for rows in (lrows, joined_rows(lrows)):
                if counterpart is None and len(used_rows(data)) == len(rows):
                    counterpart, lrows = used_rows(data), rows
        if counterpart is None:
            result.notes.append('%s: %d rows, which no English edition of it has'
                                % (key, len(lrows)))
            result.found = {place: ('missing', None, 'the release\'s rows are not those of its '
                                    'English edition') for place in places}
            return result
        pairs = row_pairs(key, crows, counterpart)
    for i, crow in enumerate(crows):
        j = i if pairs is None else pairs.get(i)
        here = [place for place in places if place[0] == i]
        if j is None or j >= len(lrows):
            why = LACKS if pairs is None else 'the release\'s English edition has another text'
            result.found.update({place: ('missing', None, why) for place in here})
            continue
        if key not in SPREADSHEETS:
            if here:
                result.found[i, None] = judged('%s:%d' % (key, i), crow, counterpart[j], lrows[j])
            elif numeric(crow) and lrows[j].strip() != crow.strip():
                result.rules.append((i, None, crow, lrows[j]))
            elif pairs is None and not numeric(crow) and lrows[j].strip():
                result.found[i, None] = judged('%s:%d' % (key, i), crow, crow, lrows[j])
            continue
        ccells, ecells, lcells = (row.split(b'\t') for row in (crow, counterpart[j], lrows[j]))
        own = cell_pairs(ecells, lcells)
        for k, ccell in enumerate(ccells):
            e = k
            if pairs is not None and cell_kind(ccell) == 'T' \
                    and (k >= len(ecells) or not alike(ecells[k], ccell)):
                same = [n for n, cell in enumerate(ecells) if words(cell) == words(ccell)]
                e = same[0] if len(same) == 1 else None
            if cell_kind(ccell) == 'T':
                if e is None:
                    result.found[i, k] = 'missing', None, \
                        'the release\'s English edition has another text'
                elif e not in own:
                    result.found[i, k] = 'missing', None, LACKS
                else:
                    result.found[i, k] = judged('%s:%d:%d' % (key, i, k), ccell, ecells[e],
                                                lcells[own[e]])
            elif cell_kind(ccell) == 'N' and pairs is None:
                theirs = lcells[own[k]] if k in own else None
                if theirs is None or theirs.strip() != ccell.strip():
                    result.rules.append((i, k, ccell, theirs))
    return result


def judged(code, complete, english, localized):
    """(status, text, detail) of one text whose English editions agree."""
    if unquoted(localized) in (unquoted(complete), unquoted(english)):
        return 'same', localized if unquoted(localized) == unquoted(complete) else None, ''
    taken = fitted(code, complete, localized)
    if taken is None:
        return 'rejected', localized, 'other arguments'
    return 'translated', taken, 'arguments numbered' if taken != localized else ''


RANK = ('translated', 'same', 'rejected', 'missing')


def same_words_elsewhere(key, rows, chosen):
    """Gives a text that no release has at its place the translation of the
    same English words in another row of the column (the Blacksmith of a
    town that came later) or another cell of the row, when there is only
    one."""
    def text(place):
        row = rows[place[0]]
        return words(row if place[1] is None else row.split(b'\t')[place[1]])
    known = {}
    for place, (status, value, _, n) in sorted(chosen.items(), key=str):
        if status == 'translated':
            for line in (('column', place[1]), ('row', place[0])):
                known.setdefault((line, text(place)), {}).setdefault(words(value), (place, value, n))
    for place, (status, _, _, _) in list(chosen.items()):
        if status != 'missing':
            continue
        others = known.get((('column', place[1]), text(place))) \
            or known.get((('row', place[0]), text(place)), {})
        if len(others) == 1:
            (other, value, n), = others.values()
            chosen[place] = ('translated', value, 'the same English words as in row %d' % other[0], n)


def without_glyph(text, characters):
    """Refuses what a release says with a character that the glyphs lack:
    the 2001 Simplified text has a few beyond GB 2312, which its own program
    draws wrongly. Another release may say it with others."""
    for place, (status, value, _) in list(text.found.items()):
        lacking = [pair for _, pair, known in characters_of(value or b'', characters) if known is False]
        if status == 'translated' and lacking:
            text.found[place] = ('rejected', value, 'no glyph for ' + ' '.join(
                pair.decode('cp%d' % characters.codepage) for pair in lacking))


def next_faces(smaller, heights):
    """{font: a font of the next face} for the lowest size of each face, as the
    game goes on only to a lower font:

        medfont.fnt 20, medfont2.fnt 15  -->  smalfont.fnt 16, smalfont2.fnt 14
                                              not lower        this one
    """
    found = {}
    for key, face in SMALLER_FACE.items():
        last = smaller.get(key, key)
        while face and last in heights:
            size = next((size for size in (face, smaller.get(face))
                         if heights.get(size, 99) < heights[last]), None)
            if size:
                found[last] = size
                break
            face = SMALLER_FACE.get(face)
    return found


def slips(language):
    """{(file, row, cell): (file, row, cell, reason)} of locales/slips.txt."""
    path = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'locales', 'slips.txt')
    found = {}
    for number, line in enumerate(open(path, encoding='utf-8'), 1):
        if line.strip() and not line.startswith('#'):
            fields = line.rstrip('\n').split('\t')
            if len(fields) != 4 or not fields[3]:
                raise SystemExit('%s:%d: a language, two places and a reason, between tabs'
                                 % (path, number))
            wrong, right = ((file, int(row), int(cell) if cell else None) for file, row, cell in (
                (place.split(':') + [''])[:3] for place in fields[1:3]))
            if fields[0] == language:
                found[wrong] = right + (fields[3],)
    return found


def mend(key, texts, sources, mended):
    """Takes the words for a slip in this file from the same release's right place."""
    for (file, row, cell), (other, i, j, reason) in mended.items():
        if file != key:
            continue
        for text, source in zip(texts, sources):
            if text.found.get((row, cell), ('',))[0] != 'translated' or source.read(other) is None:
                continue
            words_there = rows_of(source.read(other))[0][i]
            text.found[row, cell] = ('translated', words_there if j is None
                                     else words_there.split(b'\t')[j],
                                     'the release has %s; the words are those of its %s'
                                     % (reason, ':'.join(str(n) for n in (other, i, j)
                                                         if n is not None)))


def merge_text(key, english, texts):
    """(the file with the English layout and the releases' words,
    {place: (status, text, detail, index of the release)}). `texts`: the Text of
    each release, the preferred one first."""
    rows, tail = rows_of(english)
    chosen = {}
    for place in {place for text in texts for place in text.found}:
        chosen[place] = min(((*text.found[place], n) for n, text in enumerate(texts)
                             if place in text.found),
                            key=lambda found: (RANK.index(found[0]), found[3]))
    same_words_elsewhere(key, rows, chosen)
    out = []
    for i, row in enumerate(rows):
        cells = row.split(b'\t') if key in SPREADSHEETS else [row]
        for j, cell in enumerate(cells):
            status, text, _, _ = chosen.get((i, j if key in SPREADSHEETS else None),
                                            ('missing', None, '', 0))
            if status in ('translated', 'same') and text is not None:
                cells[j] = text
        out.append(b'\t'.join(cells))
    return b''.join(row + b'\r\n' for row in out) + tail, chosen


# --- Pictures -------------------------------------------------------------
#
# A localized picture either draws the release's words over the English art
# (a button, a title) or is other art altogether (the Shadow of Death main
# menu of the SoD-based releases). By default the pack takes the first kind
# only (picture_verdict), so that a language does not change the edition's
# art.
#
#   English button      release's button     differing pixels
#   +--------------+    +--------------+     +--------------+
#   |  LOAD GAME   |    |  ZAGRUZIT'   |     |  ## ###  ##  |   the words
#   +--------------+    +--------------+     +--------------+

BACKGROUND_AREA = 100000
OTHER_ART_SHARE = 0.8
# Complete's picture has no words, and a release's has places for other things.
OTHER_LAYOUT = {
    'hiscore2.pcx': 'the five campaigns of the Chronicles in place of eleven rows',
}


def picture_verdict(key, english, localized):
    """None to take the release's picture, or why it stays English. Both
    must have the same frames and sizes, or the window's layout would
    change. A picture of BACKGROUND_AREA pixels or more is a background
    or an illustration: it is the release's words over the English art
    while at most OTHER_ART_SHARE of its pixels changed (Buka's main menu,
    2%; its loading screen, 62%; its multiplayer picture, 77%), and other
    art above (the Shadow of Death main menu and scenario screens of the
    SoD-based releases, 86% to 99%). A smaller picture is a button, a
    label or a title strip, all words: Buka's Load Game button changes
    88% of its pixels."""
    mine, theirs = pixels(key, english), pixels(key, localized)
    if not mine or not theirs:
        return 'cannot be read'
    if len(mine) != len(theirs) and key.endswith('.pcx'):
        return 'other frames'
    # A pixel or two either way is the same button (Buka's random map
    # strength buttons are a pixel wider).
    if any(abs(a[0] - b[0]) > 2 or abs(a[1] - b[1]) > 2 for a, b in zip(mine, theirs)):
        return 'other size (%dx%d, English %dx%d)' % (theirs[0][0], theirs[0][1],
                                                      mine[0][0], mine[0][1])
    share = text_share(key, english, localized)
    area = mine[0][0] * mine[0][1]
    if area >= BACKGROUND_AREA and share > OTHER_ART_SHARE:
        return 'other art (%d%% of %dx%d changed)' % (round(100 * share), mine[0][0], mine[0][1])
    return None


def text_share(key, english, localized):
    """The share of pixels the release changed, over the frames both have,
    or None when the pictures differ in size or cannot be read."""
    mine, theirs = pixels(key, english), pixels(key, localized)
    if not mine or not theirs:
        return None
    changed = total = 0
    for (w1, h1, a), (w2, h2, b) in zip(mine, theirs):
        if (w1, h1) != (w2, h2):
            # Compare the common part, the rest counting as changed.
            a = b''.join(a[3 * w1 * y:3 * (w1 * y + min(w1, w2))] for y in range(min(h1, h2)))
            b = b''.join(b[3 * w2 * y:3 * (w2 * y + min(w1, w2))] for y in range(min(h1, h2)))
            changed += w1 * h1 - min(w1, w2) * min(h1, h2)
        total += w1 * h1
        first, second = (numpy.frombuffer(c, numpy.uint8).astype(int).reshape(-1, 3) for c in (a, b))
        changed += int((numpy.abs(first - second).sum(1) > 48).sum())
    return changed / total if total else None


# --- Messages compiled into the program -----------------------------------

def pe_sections(data):
    pe = struct.unpack_from('<I', data, 0x3c)[0]
    count = struct.unpack_from('<H', data, pe + 6)[0]
    optional = struct.unpack_from('<H', data, pe + 20)[0]
    base = struct.unpack_from('<I', data, pe + 24 + 28)[0]
    table = pe + 24 + optional
    sections = []
    for i in range(count):
        name, vsize, va, rsize, raw = struct.unpack_from('<8sIIII', data, table + 40 * i)
        sections.append((name.rstrip(b'\0').decode(), base + va, vsize, raw, rsize))
    return sections


class Message:
    """A message of the registry in one release: a status of STATUSES, the
    text, and where it was found."""

    def __init__(self, code, english, status, text=None, detail='', evidence=(), doubt=''):
        self.code = code
        self.english = english
        self.status = status
        self.text = text
        self.detail = detail
        self.evidence = evidence
        self.doubt = doubt
        self.origin = ''


# Messages the game puts together from several strings of the program.
COMPOSED = {
    'resource.error.missing': b' could not find the "',
}

# Where the sources spell a conversion in another way than the program.
SPELLED = {
    'random_map.description': (b'%ld', b'%i'),
}


def release_messages(english_exe, localized_exe):
    """[Message] for the registry. The release's text is the one at the
    same places of its program (compiled_strings.py). The strings' order
    in the two programs' data is a second opinion, and the only one for a
    message whose code the release changed; both are marked for a person
    to read when they disagree or stand alone."""
    english = compiled_strings.Program(english_exe)
    localized = compiled_strings.Program(localized_exe)
    pairing = compiled_strings.Pairing(english, localized)
    found = []
    for code, text in check_messages.registry():
        etext = text.encode('latin-1')
        sought = COMPOSED.get(code, etext.replace(*SPELLED.get(code, (b'', b''))))
        uses = pairing.find(sought)
        placed = [use for use in uses if use.how]
        texts = sorted({use.text for use in placed})
        ordered = [pairing.order[a] for a in pairing.by_text.get(sought, ()) if a in pairing.order]
        order = sorted({localized.strings[va] for va, _ in ordered})
        evidence = [str(use) for use in uses]
        doubt = ''
        if len(texts) == 2 and sought in texts:
            # One string of the English program for two purposes, a town's
            # name and a piece of music: the release translated one.
            texts.remove(sought)
            placed = [use for use in placed if use.text != sought]
        if len(texts) == 1:
            ltext = texts[0]
            if order and ltext not in order:
                doubt = 'the order of the strings suggests another text'
            elif not any(use.how == 'place' or use.like >= 0.9 for use in placed):
                doubt = 'the code around it differs'
        elif texts:
            found.append(Message(code, etext, 'missing', evidence=evidence,
                                 detail='the release has several texts there'))
            continue
        elif len(order) == 1:
            ltext = order[0]
            evidence.append('at %08x, by the order of the %d strings of its gap' % ordered[0])
            doubt = 'rests on the order of the strings alone'
        else:
            found.append(Message(code, etext, 'missing', evidence=evidence,
                                 detail='not found in the release\'s program'))
            continue
        if code in COMPOSED:
            ltext = etext if ltext == sought else None
        if ltext in (etext, sought):
            found.append(Message(code, etext, 'same', evidence=evidence))
        elif ltext is None or conversions(ltext) != conversions(etext):
            taken = ltext and fitted(code, etext, ltext)
            if taken:
                found.append(Message(code, etext, 'translated', taken, evidence=evidence,
                                     doubt=doubt))
            else:
                found.append(Message(code, etext, 'rejected', evidence=evidence,
                                     detail='the release takes other arguments: %r' % ltext))
        else:
            found.append(Message(code, etext, 'translated', ltext, evidence=evidence, doubt=doubt))
    return found


def placed_messages(code, localized_exe):
    """[Message] from locales/places/CODE.txt: the addresses that a
    reconstruction of the release's program gives. None without the file."""
    path = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'locales',
                        'places', code + '.txt')
    if not os.path.exists(path):
        return None
    places = {}
    for line in open(path, encoding='utf-8'):
        if line.strip() and not line.startswith('#'):
            message, address, file = line.rstrip('\n').split('\t')
            places[message] = (int(address, 16), file)
    program = compiled_strings.Program(localized_exe)
    texts = set(program.strings.values())
    found = []
    for name, text in check_messages.registry():
        etext = text.encode('latin-1')
        if name in places:
            address, file = places[name]
            taken = fitted(name, etext, program.strings[address])
            if taken:
                found.append(Message(name, etext, 'translated', taken, evidence=[
                    '%08x, in %s of the release\'s reconstruction' % (address, file)]))
            else:
                found.append(Message(name, etext, 'rejected', detail='other arguments: %r'
                                     % program.strings[address]))
        elif etext in texts or COMPOSED.get(name) in texts:
            found.append(Message(name, etext, 'same', evidence=['in English in the program']))
        else:
            found.append(Message(name, etext, 'missing', detail='not found in the program'))
    return found


def words_of_files(messages, english, taken, coverage):
    """Gives a message that the program does not have the release's words
    from its text files, where locales/same_words.txt names the place."""
    path = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'locales',
                        'same_words.txt')
    places = dict(line.rstrip('\n').split('\t') for line in open(path, encoding='utf-8')
                  if line.strip() and not line.startswith('#'))
    files = {name.lower(): data for name, _, data in taken}

    def cell(data, place):
        value = rows_of(data)[0][int(place[0])]
        return value.split(b'\t')[int(place[1])] if len(place) > 1 else value
    for message in messages:
        if message.text or message.code not in places:
            continue
        key, *place = places[message.code].split(':')
        source = cell(english[key][2].read(english[key][3]), place)
        if source.lower() != message.english.lower():
            raise SystemExit('same_words.txt: %s is not %s' % (message.code, places[message.code]))
        words = cell(files[key], place) if key in files else source
        if words != source:
            message.status, message.text, message.detail = 'translated', words, ''
            message.evidence = ['%s has the same English words' % places[message.code]]
            message.origin = next((entry[4] for entry in coverage
                                   if entry[0] == places[message.code]), message.origin)


def merged_messages(found):
    """[Message] of several releases, the preferred one first: a message
    that one of them translates is taken from it."""
    result = []
    for same in zip(*found):
        result.append(min(same, key=lambda message: RANK.index(message.status)))
    return result


def po_string(text):
    escaped = (text.replace('\\', '\\\\').replace('"', '\\"').replace('\n', '\\n')
               .replace('\t', '\\t').replace('\r', '\\r'))
    return '"%s"' % escaped


def write_catalog(folder, messages, language, encoding, source):
    """messages.po for people and gettext's tools, in UTF-8, and messages.mo
    for the game, in the language's code page like all its text."""
    header = ('Project-Id-Version: Heroes of Might and Magic III\nLanguage: %s\nMIME-Version: 1.0\n'
              'Content-Type: text/plain; charset=%s\nContent-Transfer-Encoding: 8bit\n'
              'X-Source: %s\n')
    with open(os.path.join(folder, 'messages.po'), 'w', encoding='utf-8') as po:
        po.write('msgid ""\nmsgstr ""\n')
        for line in (header % (language, 'UTF-8', source)).splitlines(True):
            po.write(po_string(line) + '\n')
        for message in messages:
            po.write('\n')
            for line in message.evidence:
                po.write('#. %s\n' % line)
            if message.doubt:
                po.write('#. READ: %s\n' % message.doubt)
            if message.status != 'translated':
                po.write('#. %s%s\n' % (message.status, message.detail and ': ' + message.detail))
            if message.text and conversions(message.text):
                po.write('#, c-format\n')
            po.write('msgctxt %s\nmsgid %s\nmsgstr %s\n'
                     % (po_string(message.code), po_string(message.english.decode('latin-1')),
                        po_string(message.text.decode(encoding) if message.text else '')))
    entries = [(b'', (header % (language, encoding, source)).encode('ascii', 'replace'))]
    entries += [(m.code.encode() + b'\4' + m.english, m.text) for m in messages if m.text]
    entries.sort()
    originals = translations = b''
    pool = b''
    start = 28 + 16 * len(entries)
    for original, _ in entries:
        originals += struct.pack('<2I', len(original), start + len(pool))
        pool += original + b'\0'
    for _, translation in entries:
        translations += struct.pack('<2I', len(translation), start + len(pool))
        pool += translation + b'\0'
    with open(os.path.join(folder, 'messages.mo'), 'wb') as mo:
        mo.write(struct.pack('<7I', 0x950412de, 0, len(entries), 28, 28 + 8 * len(entries), 0, 0)
                 + originals + translations + pool)


# --- Text entry -----------------------------------------------------------
#
# Text entry turns a key's PC scan code into a character in
# inputManager::AsciiConvert (inputmgr.cpp), with the table that
# inputManager::MakeScanCodeTable fills:
#
#   scan code --table--> character --no Shift: A-Z to a-z
#                                  --Shift: the switch of shifted characters
#                                  --(Buka) the 128-byte keyboard table
#
# Each release compiled its own table and switch. The tool reads them from
# the release's program so that the port types what that release types.

class Image:
    """A program's bytes by virtual address."""

    def __init__(self, path):
        self.data = open(path, 'rb').read()
        self.sections = pe_sections(self.data)

    def at(self, address, size):
        for name, va, vsize, raw, rsize in self.sections:
            if va <= address and address + size <= va + max(vsize, rsize):
                offset = raw + address - va
                return self.data[offset:offset + size]
        return None

    def address(self, offset):
        for name, va, vsize, raw, rsize in self.sections:
            if raw <= offset < raw + rsize:
                return va + offset - raw
        return None


def scan_table(image):
    """The 128 entries of MakeScanCodeTable: the loop that gives each slot
    its scan code times 256, then one store per key. None if the function
    is not found or holds an instruction this reader does not know."""
    found = re.search(rb'\x8d\xb9\x48\x08\x00\x00\x33\xc0', image.data)
    if not found:
        return None
    start = image.data.find(b'\x66\xc7\x07\x00\x00', found.end())
    if start < 0 or start - found.end() > 64:
        return None
    table = [i << 8 for i in range(128)]
    table[0] = 0
    registers = {}
    names = ('eax', 'ecx', 'edx', 'ebx', 'esp', 'ebp', 'esi', 'edi')
    position = start + 5
    data = image.data
    while True:
        op = data[position]
        if data[position:position + 3] == b'\x66\xc7\x81':
            slot = (struct.unpack_from('<I', data, position + 3)[0] - 0x848) // 2
            value = struct.unpack_from('<H', data, position + 7)[0]
            position += 9
        elif data[position:position + 2] == b'\x66\x89' and data[position + 2] & 0xc7 == 0x81:
            slot = (struct.unpack_from('<I', data, position + 3)[0] - 0x848) // 2
            register = names[(data[position + 2] >> 3) & 7]
            if register not in registers:
                return None
            value = registers[register] & 0xffff
            position += 7
        elif 0xb8 <= op <= 0xbf:
            registers[names[op - 0xb8]] = struct.unpack_from('<I', data, position + 1)[0]
            position += 5
            continue
        elif op == 0x33 and data[position + 1] >> 6 == 3 and \
                (data[position + 1] >> 3) & 7 == data[position + 1] & 7:
            registers[names[data[position + 1] & 7]] = 0
            position += 2
            continue
        elif op in (0x5b, 0x5e, 0x5f, 0x90):
            position += 1
            continue
        elif op == 0xc3:
            return table
        else:
            return None
        if 0 <= slot < 128:
            table[slot] = value


def shift_map(image):
    """{character: (shifted character, kept with Ctrl)} of AsciiConvert's
    switch. A case reads `mov dword ptr [eax+4], value`; Buka guards two
    of them with `test bl, 0Ch / jnz` (no change while Ctrl is held)."""
    # After the step to lower case: add ecx, 20h / mov [eax+4], ecx /
    # test edx, edx / jz, then the switch on the character.
    found = re.search(rb'\x83\xc1\x20\x89\x48\x04\x85\xd2(?:\x74.|\x0f\x84....)'
                      rb'\x8b\x48\x04\x83\xc1(.)(?:\x81\xf9(....)|\x83\xf9(.))(?:\x77.|\x0f\x87....)'
                      rb'\x33\xd2\x8a\x91(....)\xff\x24\x95(....)', image.data, re.S)
    if not found:
        return None
    base = -struct.unpack('<b', found.group(1))[0]
    count = struct.unpack('<I', found.group(2))[0] if found.group(2) else found.group(3)[0]
    indexes = image.at(struct.unpack('<I', found.group(4))[0], count + 1)
    jumps = struct.unpack('<I', found.group(5))[0]
    result = {}
    for k in range(count + 1):
        target = struct.unpack('<I', image.at(jumps + 4 * indexes[k], 4))[0]
        code = image.at(target, 16)
        guarded = False
        if code[:3] == b'\xf6\xc3\x0c' and code[3] == 0x75:
            guarded = True
            code = code[5:]
        if code[:3] == b'\xc7\x40\x04':
            result[base + k] = (struct.unpack_from('<i', code, 3)[0], guarded)
    return result


def keyboard_table(image):
    """The 128 bytes through which Buka's AsciiConvert passes each typed
    ASCII character unless Ctrl is held, or None. It ends with

        cmp ecx, 0x80 / jge done / movsx ecx, byte ptr [ecx+table]"""
    found = re.search(rb'\x81\xf9\x80\x00\x00\x00\x7d.\x0f\xbe\x89(....)', image.data, re.S)
    if not found:
        return None
    table = image.at(struct.unpack('<I', found.group(1))[0], 128)
    return table if table and table != bytes(range(128)) else None


def keyboard(english_exe, localized_exe, notes):
    """pack.ini lines for the release's text entry where it differs
    from the English program's, and a description for the report."""
    english = Image(english_exe)
    localized = Image(localized_exe)
    escan, lscan = scan_table(english), scan_table(localized)
    eshift, lshift = shift_map(english), shift_map(localized)
    table = keyboard_table(localized)
    if None in (escan, lscan, eshift, lshift):
        notes.append('text entry: the release\'s AsciiConvert was not recognized; it types as in English')
        return []
    if escan == lscan and eshift == lshift and not table:
        notes.append('text entry: the same as English')
        return []
    lines = [b'scancodes=' + b''.join(struct.pack('<H', v) for v in lscan).hex().encode(),
             b'shift=' + b','.join(b'%x:%d:%d' % (c, v, guarded)
                                   for c, (v, guarded) in sorted(lshift.items()))]
    changed = [k for k in range(128) if escan[k] != lscan[k]]
    notes.append('text entry: %d keys of the scan table and %d Shift cases differ from English%s'
                 % (len(changed), len(set(lshift.items()) ^ set(eshift.items())),
                    ', and a keyboard table applies unless Ctrl is held' if table else ''))
    if table:
        lines.append(b'keyboard=' + table.hex().encode())
    return lines


# --- Double-byte text -----------------------------------------------------

# Western punctuation in English text a double-byte pack keeps, which its
# code page has no byte for. A quotation mark would open a field.
WESTERN = {0x85: b'...', 0x91: b"'", 0x92: b"'", 0x93: b"'", 0x94: b"'",
           0x96: b'-', 0x97: b'-', 0xa0: b' '}


def characters_of(text, characters):
    """[(offset, bytes, known)] of a double-byte text."""
    found = []
    i = 0
    while i < len(text):
        if text[i] < 0x80:
            found.append((i, text[i:i + 1], True))
            i += 1
            continue
        code = text[i] << 8 | text[i + 1] if i + 1 < len(text) else 0
        if code in characters.unicode:
            found.append((i, text[i:i + 2], code not in characters.without_glyph))
            i += 2
        else:
            found.append((i, text[i:i + 1], None))
            i += 1
        # A Western quotation mark and the letter after it can be a pair of
        # a large code page, but one that the release has no glyph for.
        if found[-1][2] is False and text[i - 2] in WESTERN:
            found[-1] = (i - 2, text[i - 2:i - 1], None)
            i -= 1
    return found


def western_cleaned(name, text, characters, problems):
    """text without Western bytes. A byte that is neither, and a character
    the release drew no glyph for, is a problem."""
    out = []
    row = 0
    for offset, piece, known in characters_of(text, characters):
        if piece == b'\r':
            row += 1
        if known is None and piece[0] in WESTERN:
            out.append(WESTERN[piece[0]])
            problems.append('%s row %d: the byte %02X is no character; written as %s'
                            % (name, row, piece[0], WESTERN[piece[0]].decode()))
            continue
        if known is None:
            problems.append('%s row %d: UNKNOWN byte %02X' % (name, row, piece[0]))
        elif not known:
            problems.append('%s row %d: NO GLYPH for %s (%s)'
                            % (name, row, piece.hex(), chr(characters.unicode[
                                piece[0] << 8 | piece[1]])))
        out.append(piece)
    return b''.join(out)


# --- The pack -------------------------------------------------------------

def release_of(install):
    """The key in releases.RELEASES of an installed game, or None."""
    info = [f for f in os.listdir(install) if re.match(r'goggame-\d+\.info$', f)]
    if info:
        language = json.load(open(os.path.join(install, info[0]))).get('language')
        if language in LANGUAGES:
            return LANGUAGES[language]
    digest = hashlib.sha256(open(program_of(install), 'rb').read()).hexdigest()
    return PROGRAMS.get(digest)


def program_of(install):
    for name in ('Heroes3.exe', 'HEROES3.EXE'):
        path = find(install, name)
        if path:
            return path
    raise SystemExit('%s: no Heroes3.exe' % install)


def screens():
    """{picture: the source file that names it}, from src/Game beside this
    tool: the pictures one file names are shown together, on one screen
    or a few. None without the source tree."""
    root = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'src', 'Game')
    if not os.path.isdir(root):
        return None
    found = {}
    for name in sorted(os.listdir(root)):
        if name.endswith('.cpp'):
            text = open(os.path.join(root, name), encoding='latin-1').read()
            for picture in re.findall(r'"([\w]+\.(?:pcx|def))"', text, re.I):
                found.setdefault(picture.lower(), set()).add(name)
    return found


def text_cells(key, data):
    """[(code, text)] for every cell of a text file that holds words."""
    rows, _ = rows_of(data)
    found = []
    for i, row in enumerate(rows):
        if key in SPREADSHEETS:
            found.extend(('%s:%d:%d' % (key, i, j), cell)
                         for j, cell in enumerate(row.split(b'\t'))
                         if cell_kind(cell) == 'T' and has_letters(cell))
        elif not numeric(row) and has_letters(row):
            found.append(('%s:%d' % (key, i), row))
    return found


def unquoted(cell):
    """A cell as the game's reader gives it: without the quotes around it,
    and with one for two inside."""
    if len(cell) >= 2 and cell[:1] == cell[-1:] == b'"':
        cell = cell[1:-1]
    return cell.replace(b'""', b'"')


def has_letters(text):
    return re.search(rb'[A-Za-z\x80-\xff]{2}', CONVERSION.sub(b'', text)) is not None


def exceptions(code):
    """[(pattern, statuses, reason, line)] of locales/exceptions/CODE.txt:
    what may stay untranslated in this language, each with its reason."""
    path = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'locales',
                        'exceptions', code + '.txt')
    found = []
    if os.path.exists(path):
        for number, line in enumerate(open(path, encoding='utf-8'), 1):
            line = line.rstrip('\n')
            if not line.strip() or line.startswith('#'):
                continue
            fields = re.split(r'\t+', line)
            if len(fields) != 3 or not fields[2].strip():
                raise SystemExit('%s:%d: a pattern, statuses and a reason, between tabs'
                                 % (path, number))
            found.append((re.compile(fields[0] + '$'), set(fields[1].split(',')), fields[2], number))
    return found


def excused(rules, code, status):
    """The reason a rule gives, or None."""
    for pattern, statuses, reason, _ in rules:
        if status in statuses and pattern.match(code):
            return reason
    return None


def write_coverage(folder, code, messages, coverage):
    """coverage.tsv and untranslated.txt."""
    allowed = exceptions(code)
    with open(os.path.join(folder, 'untranslated.txt'), 'wb') as untranslated:
        untranslated.write(b'; messages the release has no text for, and why\n')
        for message in messages:
            reason = not message.text and excused(allowed, message.code, message.status)
            if reason:
                untranslated.write(('%s\t%s\n' % (message.code, reason)).encode('utf-8'))
        # What nobody sees is left out: common.txt excuses it.
        for cell, status, text, _, _ in coverage:
            reason = '.txt:' in cell and status != 'translated' and excused(allowed, cell, status)
            if reason:
                untranslated.write(('%s\t%s\t' % (cell, reason)).encode('utf-8')
                                   + unquoted(text).replace(b'\\', b'\\\\')
                                   .replace(b'\n', b'\\n') + b'\n')
    with open(os.path.join(folder, 'coverage.tsv'), 'w', encoding='utf-8') as table:
        table.write('# code\tstatus\tEnglish text\tdetail\tfrom\n')
        for cell, status, text, detail, label in coverage:
            table.write('\t'.join((cell, status, json.dumps(text.decode('cp1252', 'replace'),
                                                            ensure_ascii=False),
                                   detail.replace('\n', '\\n').replace('\t', ' '),
                                   label if status == 'translated' else 'English')) + '\n')


def menu_pictures(english, sources, own_title, plates):
    """What chosen_pictures gives, for the buttons that hold a piece of the
    title picture. A release whose title is Complete's under the buttons
    gives them as they are. The others' words are put on the title the
    language shows: Complete's, or that of the release `own_title`. `plates`
    gives the icons under them (button_plates.py)."""
    placed, left, notes = {}, [], []
    moved = {}
    ours = lambda key: read_member(english, key)
    for keys in button_layers.WINDOWS:
        translated = [source for source in sources
                      if any(source.read(key) not in (None, ours(key)) for key in keys)]
        whole = [source for source in translated if all(key in source.members for key in keys)]
        if not whole:
            left.extend((key, 'no release has all of the window') for key in keys if translated)
            continue
        source = whole[0]
        if source is not sources[0]:
            notes.append('%s from %s' % (' '.join(keys), source.label))
        shown = own_title.read if own_title else ours
        if button_layers.same_ground(keys, source.read, ours, source.read, shown):
            placed.update((key, (source.read(key), None)) for key in keys)
        else:
            moved.setdefault(source, []).extend(keys)
    for source, keys in moved.items():
        icons = plates()
        placed.update(button_layers.on_title(
            icons, button_plates.sets_of(source.key, icons.sets),
            own_title.key if own_title else 'en', keys))
    return placed, left, notes


def releases_of(args):
    """(pack code, Pack, [Source], [Source] of fonts only)."""
    if args.localized:
        key = release_of(args.localized)
        if not key:
            raise SystemExit('%s: not a release this tool knows (%s)'
                             % (args.localized, ', '.join(sorted(releases.RELEASES))))
        source = Source(key, os.path.join(args.localized, '..'), args.localized)
        return key, releases.PACKS[key], [source], []
    pack = releases.PACKS[args.pack]
    return args.pack, pack, [Source(key, args.releases) for key in pack.releases], \
        [Source(key, args.releases) for key in pack.fonts]


def usable_pictures(key, english, sources):
    """({source: (bytes, None or its rectangle)}, [why not]): the releases
    that have the picture with their own words on Complete's art. A release
    of an earlier edition can have other art; its English edition shows
    whether the art under the words is Complete's."""
    edata = read_member(english, key)
    usable, refused = {}, []
    for source in sources:
        data = source.read(key)
        if data is None or data == edata:
            continue
        theirs = next((d for d in (read_member(m, key) for m in source.english) if d), None)
        if theirs is not None and same_picture(key, theirs, data):
            continue            # in English, or without words
        if theirs is not None and not same_picture(key, theirs, edata) \
                and picture_verdict(key, edata, theirs):
            why = 'its edition has other art'
        else:
            why = OTHER_LAYOUT.get(key) or picture_verdict(key, edata, data)
        place = None
        if why and key in button_layers.CORNERS:
            place = button_layers.on_same_ground(lambda k: read_member(english, k), source.read, key)
        if not why or place:
            usable[source] = data, place
        else:
            refused.append('%s: %s' % (source.label, why))
    return usable, refused


def together(keys, screen):
    """The pictures in groups that are shown together: by the source files
    that name them, joined where one picture is in several."""
    groups = []
    for key in sorted(keys):
        files = set(screen.get(key, ()))
        mine = [group for group in groups if group[0] & files]
        groups = [group for group in groups if not group[0] & files]
        groups.append((files.union(*[g[0] for g in mine]),
                       [key] + [k for g in mine for k in g[1]]))
    return groups


def chosen_pictures(english, drawn, sources, plates):
    """({picture: (bytes, None or its rectangle)}, [(picture, why)], notes).

    What is shown together comes from one release, or two hands' lettering
    would stand side by side: for each group the release that has the most
    of its words, the preferred one of equals. Another fills only what that
    one left in English."""
    usable, left = {}, []
    for key in drawn:
        if key not in button_layers.NAMES:      # those below, with their title
            found, refused = usable_pictures(key, english, sources)
            if found:
                usable[key] = found
            elif refused:
                left.append((key, '; '.join(refused)))
    screen = screens() or {}
    chosen, notes = {}, []
    for files, keys in together(usable, screen):
        order = sorted(sources, key=lambda s: (-sum(s in usable[key] for key in keys),
                                               sources.index(s)))
        by = {}
        for key in keys:
            source = next(s for s in order if s in usable[key])
            chosen[key] = usable[key][source]
            by.setdefault(source, []).append(key)
        if files and list(by) != sources[:1]:
            notes.extend('%s: %s from %s' % (', '.join(sorted(files)), ' '.join(sorted(by[s])), s.label)
                         for s in by)
    own_title = button_layers.TITLE in chosen and next(
        source for source in sources
        if source.read(button_layers.TITLE) == chosen[button_layers.TITLE][0])
    placed, menu_left, menu_notes = menu_pictures(english, sources, own_title, plates)
    chosen.update(placed)
    left.extend(menu_left)
    # A screen must not mix languages: when a picture with words is left
    # English for its size, so are its kin, the pictures its source file
    # names whose names start with the same two letters.
    mixed = {(file, picture[:2]) for picture, why in left if 'other size' in why
             for file in screen.get(picture, ())}
    for key in sorted(set(chosen) - set(button_layers.NAMES)):
        kin = {file for file in screen.get(key, ()) if (file, key[:2]) in mixed}
        if kin:
            left.append((key, 'shown with a picture left English (%s)' % ', '.join(sorted(kin))))
            del chosen[key]
    return chosen, left, notes + menu_notes


def same_picture(key, first, second):
    return first == second or pixels(key, first) == pixels(key, second)


def main():
    parser = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    parser.add_argument('--english', required=True)
    parser.add_argument('--english-exe', required=True)
    given = parser.add_mutually_exclusive_group(required=True)
    given.add_argument('--localized', help='one installed release')
    given.add_argument('--pack', choices=sorted(releases.PACKS),
                       help='the pack of releases.py, from the folders of --releases')
    parser.add_argument('--releases', default='.', help='the folder with the releases of releases.py')
    parser.add_argument('--out', default='languages')
    parser.add_argument('--pictures', choices=('text', 'all'), default='text',
                        help='text (default): only pictures that put the release\'s '
                             'words on the English art; all: every picture that differs')
    parser.add_argument('--plates', help='the icons of the menu buttons (button_plates.py), made '
                        'when they are not there; by default button-plates.npz in --out')
    args = parser.parse_args()

    code, (name, codepage, _, _), sources, font_sources = releases_of(args)
    out = os.path.join(args.out, code)
    os.makedirs(out, exist_ok=True)
    encoding = 'cp%d' % codepage
    origin = '; '.join(source.label for source in sources)

    english = installed_members(args.english)
    first = sources[0]
    characters = None
    character_problems = []
    if codepage in (936, 950):
        characters = character_set.of_fonts(codepage, first.read)
    if characters:
        characters.write(os.path.join(out, 'characters.bin'))

    taken = []            # (name, attributes, bytes)
    notes = []
    coverage = []         # (code, status, English text, detail, release)
    missing = []          # members no release has
    identical = []        # text resources all releases left as in English
    same_text = []        # (file, places in English words)
    lacking = []          # (file, places the releases lack)
    rules = []            # numbers a release changed, kept English
    format_kept = []      # texts whose printf arguments differ, kept English
    other = []            # members never taken
    counts = {'text': 0, 'font': 0, 'picture': 0}
    mended = slips(code)
    fonts_of = []         # fonts and pictures wait for the text
    drawn = []
    for key in sorted(english):
        ename, eattributes, _, _ = english[key]
        extension = os.path.splitext(key)[1]
        edata = read_member(english, key)
        if key in SPREADSHEETS or key in TEXTS:
            texts = [text_of(key, edata, source) for source in sources]
            mend(key, texts, sources, mended)
            if characters:
                for text in texts:
                    without_glyph(text, characters)
            merged, chosen = merge_text(key, edata, texts)
            for source, text in zip(sources, texts):
                notes.extend('%s%s' % (note, len(sources) > 1 and ' (%s)' % source.label or '')
                             for note in text.notes)
                rules.extend('%s row %d cell %s: the release has %r, the pack keeps %r'
                             % (ename, i, j, l, e) for i, j, e, l in text.rules)
            now = dict(text_cells(key, merged))
            for cell, text in text_cells(key, edata):
                place = [int(n) for n in cell.split(':')[1:]] + [None]
                status, value, detail, n = chosen.get((place[0], place[1]),
                                                      ('missing', None, LACKS, 0))
                if status == 'translated' and unquoted(now.get(cell, b'')) == unquoted(text):
                    status = 'same'
                if value is not None and detail in ('other arguments', 'arguments numbered'):
                    detail += ': ' + value.decode(encoding, 'replace')
                coverage.append((cell, status, text, detail, sources[n].label))
                if status == 'rejected':
                    format_kept.append('%s: the release has %r, the game passes what %r takes'
                                       % (cell, value.decode(encoding, 'replace')[:80],
                                          text.decode('latin-1')[:60]))
            if characters:
                merged = western_cleaned(ename, merged, characters, character_problems)
            kept = {status: sorted(place for place, found in chosen.items() if found[0] == status)
                    for status in ('same', 'missing')}
            if merged == edata:
                if all(source.read(key) is None for source in sources):
                    missing.append(ename)
                else:
                    identical.append(ename)
                continue
            taken.append((ename, eattributes, merged))
            counts['text'] += 1
            if kept['same']:
                same_text.append((ename, kept['same']))
            if kept['missing']:
                lacking.append((ename, kept['missing']))
        elif extension in FONTS:
            fonts_of.append((key, edata))
        elif extension in PICTURES:
            drawn.append(key)
        elif any(source.read(key) not in (None, edata) for source in sources):
            other.append(ename)

    # The messages compiled into the program.
    found = []
    for source in sources:
        if source.program is None:
            found.append([Message(message, text.encode('latin-1'), 'missing',
                                  detail='the release\'s program was not read')
                          for message, text in check_messages.registry()])
        else:
            found.append(placed_messages(code, source.program) or release_messages(
                source.english_program or args.english_exe, source.program))
        for message in found[-1]:
            message.origin = source.label
    messages = merged_messages(found)
    words_of_files(messages, english, taken, coverage)
    write_catalog(out, messages, code, encoding, origin)
    coverage.extend((m.code, m.status, m.english, m.detail or m.doubt, m.origin) for m in messages)

    # The texts of the maps and campaigns.
    def unknown(text):
        page = characters and {chr(unicode) for _, unicode, index in characters.codes
                               if index is not None}
        return ' '.join(sorted({letter for letter in text if letter > '\x7f' and (
            letter not in page if characters else not letter.encode(encoding, 'ignore'))}))
    map_coverage, map_letters = pack_maps.add(
        out, code, encoding, {file: copies[0][1] for file, copies in map_files(args.english).items()},
        unknown)
    coverage.extend(map_coverage)

    # The fonts: Complete's own while they draw every letter of the text.
    font_lines = []
    smaller_fonts = dict(SMALLER_GLYPHS) if characters else {}
    heights = {}
    drawn_letters = b''
    if not characters:
        text_fonts = []
        used = set()
        for _, _, data in taken:
            used |= set(data.decode(encoding, 'replace'))
        for message in messages:
            used |= set((message.text or b'').decode(encoding))
        used |= map_letters
        used = {c for c in used if c >= '\x80' and c != '\ufffd'}
        for key, edata in fonts_of:
            ename, eattributes, _, _ = english[key]
            letters = used
            if key in FONT_TEXT:
                letters = used & set(b''.join(
                    data for file, _, data in taken
                    if file.lower() == FONT_TEXT[key]).decode(encoding, 'replace'))
            candidates = [(source.label, fonts.Font(source.read(key), source.codepage))
                          for source in sources + font_sources
                          if source.read(key) and source.codepage == codepage]
            label, font, absent = fonts.closest(fonts.Font(edata, 1252), candidates, letters)
            if key not in FONT_TEXT:
                text_fonts.append(font)
            if label:
                taken.append((ename, eattributes, font.data))
                counts['font'] += 1
            font_lines.append('%s: %s%s' % (ename, label or 'Complete\'s own', absent and
                                            ', without ' + absent))
            second = fonts.smaller(font, candidates, letters)
            heights[key] = font.height
            if second:
                last = smaller_fonts[key] = os.path.splitext(key)[0] + '2.fnt'
                heights[last] = second[1].height
                taken.append((last, eattributes, second[1].data))
                counts['font'] += 1
                font_lines.append('%s, for a text that its field cannot hold in the other: %s'
                                  % (ename, second[0]))
        smaller_fonts.update(next_faces(smaller_fonts, heights))
        # For the maps of this language when the player has selected another
        # one: the letters of its texts, small and large. The picture of any
        # other byte can be a leftover of another code page.
        other_case = {other for c in used for other in (c.upper(), c.lower())
                      if len(other) == 1 and other.encode(encoding, 'ignore')}
        drawn_letters = bytes(sorted(c.encode(encoding)[0] for c in used | other_case if (
            any if c in used else all)(font.draws(c) for font in text_fonts)))

    missing.extend(english[key][0] for key in drawn
                   if all(source.read(key) is None for source in sources))
    if args.pictures == 'all':
        chosen = {key: (first.read(key), None) for key in drawn
                  if first.read(key) not in (None, read_member(english, key))}
        pictures_left, windows = [], []
    else:
        # The installed release stands for its folder of releases.py.
        installs = {releases.RELEASES[code].folder: args.localized} if args.localized else None
        chosen, pictures_left, windows = chosen_pictures(
            english, drawn, sources, lambda: button_plates.Plates(
                args.english, args.releases,
                args.plates or os.path.join(args.out, button_plates.FILE), installs))
    places = {key: place for key, (_, place) in chosen.items() if place}
    for key in sorted(chosen):
        ename, eattributes, _, _ = english[key]
        taken.append((ename, eattributes, chosen[key][0]))
        counts['picture'] += 1
    write_lod(os.path.join(out, 'lang.lod'), taken)

    write_coverage(out, code, messages, coverage)
    for old in ('strings.txt', 'language.ini'):
        if os.path.exists(os.path.join(out, old)):
            os.remove(os.path.join(out, old))

    keys = []
    with open(os.path.join(out, 'pack.ini'), 'wb') as ini:
        ini.write(b'; made by tools/language_pack.py\n')
        ini.write(b'format=%d\n' % PACK_FORMAT)
        ini.write(b'name=' + name.encode(encoding) + b'\n')
        ini.write(b'codepage=%d\n' % codepage)
        if drawn_letters:
            ini.write(b'letters=%s\n' % drawn_letters.hex().encode())
        program = next((source for source in sources if source.program), None)
        if program is None:
            keys.append('compiled strings and text entry: the release\'s program is encrypted '
                        'by its copy protection and was not read')
        else:
            for line in keyboard(program.english_program or args.english_exe, program.program, keys):
                ini.write(line + b'\n')
        # Buttons that lie elsewhere than the English ones: x, y, width, height.
        for key, place in sorted(places.items()):
            ini.write(('place.%s=%d,%d,%d,%d\n' % ((key,) + place)).encode())
        for key, smaller in sorted(smaller_fonts.items()):
            ini.write(('smaller.%s=%s\n' % (key, smaller)).encode())
        ini.write(('release=%s\n' % origin).encode())

    def cells(shown):
        text = ', '.join('%d' % i if j is None else '%d:%d' % (i, j) for i, j in shown[:12])
        return text + (' and %d more' % (len(shown) - 12) if len(shown) > 12 else '')

    def listed(title, entries):
        lines.append(title)
        lines.extend('  ' + entry for entry in entries or ['none'])

    translated = sum(1 for m in messages if m.text)
    lines = ['Language pack "%s", code page %d, from' % (code, codepage)]
    for source in sources:
        lines.append('  %s: %d texts and messages'
                     % (source.label, sum(1 for entry in coverage
                                          if entry[1] == 'translated' and entry[4] == source.label)))
    lines.append('')
    lines.append('Taken: %d text resources, %d fonts, %d pictures, %d compiled strings.'
                 % (counts['text'], counts['font'], counts['picture'], translated))
    map_counts = collections.Counter(status for _, status, _, _, _ in map_coverage)
    lines.append('Texts of maps and campaigns: %d translated, %d the same in the release, %d missing.'
                 % (map_counts['translated'], map_counts['same'], map_counts['missing']))
    lines.extend(key[0].upper() + key[1:] + '.' for key in keys)
    if font_lines:
        listed('Fonts:', font_lines)
    lines.extend(['', 'WHAT STAYS ENGLISH, AND WHY', ''])
    listed('Members of the English archives no release has (%d):' % len(missing),
           [' '.join(missing)] if missing else [])
    listed('Text resources the releases left as the English ones (%d):' % len(identical),
           [' '.join(identical)] if identical else [])
    listed('Rows (row, or row:cell) in English words:',
           ['%s: %d, rows %s' % (file, len(shown), cells(shown)) for file, shown in same_text])
    listed('Rows and cells the releases lack, kept English:',
           ['%s: %d, rows %s' % (file, len(shown), cells(shown)) for file, shown in lacking])
    listed('Texts whose printf arguments differ from those the game passes (%d):'
           % len(format_kept), format_kept)
    listed('Pictures not taken (%d):' % len(pictures_left),
           ['%s: %s' % (english[key][0], why) for key, why in sorted(pictures_left)])
    if len(sources) > 1:
        listed('Windows whose pictures are not all the first release\'s (%d):' % len(windows), windows)
    left = [m for m in messages if not m.text]
    listed('Compiled messages that stay English (%d):' % len(left),
           ['%s: %s%s' % (m.code, m.status, m.detail and ', ' + m.detail) for m in left])
    doubts = [m for m in messages if m.text and m.doubt]
    listed('Compiled messages to read, their pairing rests on little (%d):' % len(doubts),
           ['%s: %s: %r -> %s' % (m.code, m.doubt, m.english.decode('latin-1'),
                                  m.text.decode(encoding)) for m in doubts])
    if characters:
        lines.append('Characters: %d of code page %d, %d of them without a glyph in the release.'
                     % (len(characters.codes), codepage, len(characters.without_glyph)))
        listed('Bytes and characters of the text that needed care (%d):'
               % len(character_problems), character_problems)
    lines.append('')
    listed('NUMBERS A RELEASE CHANGED, KEPT ENGLISH (%d)' % len(rules), rules)
    lines.append('')
    listed('NOTES', notes + ['never taken (rules, campaigns, editor text, other data): '
                             + ' '.join(other)])
    lines.append('')
    lines.append('COMPILED MESSAGES TAKEN, with the places in the two programs')
    for message in messages:
        if message.text:
            lines.append('  %s: %s' % (message.code, message.text.decode(encoding, 'replace')))
            lines.extend('    ' + line for line in message.evidence)
    with open(os.path.join(out, 'report.txt'), 'w', encoding='utf-8') as report:
        report.write('\n'.join(lines) + '\n')

    print('%s: %d text resources, %d fonts, %d pictures, %d compiled strings'
          % (out, counts['text'], counts['font'], counts['picture'], translated))
    print('stays English: %d missing members, %d unchanged files, %d files with English rows, '
          '%d with missing rows, %d texts with other printf arguments, %d pictures not taken, '
          '%d compiled strings, %d map texts; see report.txt'
          % (len(missing), len(identical), len(same_text), len(lacking), len(format_kept),
             len(pictures_left), len(left), map_counts['missing']))


if __name__ == '__main__':
    main()
