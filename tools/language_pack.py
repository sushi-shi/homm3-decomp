#!/usr/bin/env python3
"""language_pack - make a language pack from a localized installation.

    python3 tools/language_pack.py --english DIR --english-exe HEROES3.EXE
                                   --localized DIR [--code ru] [--out languages]

DIR is an installed game: the folder with Data/ and the game's program.
--english names the English Complete installation and --english-exe its
GOG Complete 4.0 program (the build this tree reproduces). --localized
names the localized one; its program is found beside Data/. The pack goes
to OUT/CODE/ (docs/localization.md):

  language.ini      the language's name in its own code page, the code page,
                    the release it came from and the keyboard of its text entry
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
  coverage.tsv      every message and every text cell: translated, the same,
                    missing or rejected, with the reason and the release it
                    comes from
  report.txt        what was taken, what stayed English and why

The text resources keep the English files' layout: a row or a cell the
release lacks stays English, and a cell that is a number in English stays
English, so that a pack changes words and never rules. Files that hold
rules only (costs, animation and movement tables) are never taken.

tools/validate_pack.py checks a pack against locales/exceptions/CODE.txt.
The pack holds the release's own text. Nothing is translated here.
"""
import argparse
import difflib
import hashlib
import json
import os
import re
import struct
import sys
import zlib

import character_set
import check_messages
import compiled_strings

# Complete searches its sprites in H3sprite then H3ab_spr, its bitmaps in
# H3bitmap then H3ab_bmp (resourcemanager.cpp, g_completeSpriteArchives).
ARCHIVES = ('H3bitmap.lod', 'H3ab_bmp.lod', 'H3sprite.lod', 'H3ab_spr.lod')
SEARCH_ORDER = (('H3sprite.lod', 'H3ab_spr.lod'), ('H3bitmap.lod', 'H3ab_bmp.lod'))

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
PICTURES = ('.pcx', '.def')
FONTS = ('.fnt',)

# The releases this tool knows: the code page of their text and fonts, and
# the name each one's installer gives its language (the GOG installers'
# language list; docs/localization.md#language-names).
RELEASES = {
    'Russian': ('ru', 1251, 'Русский'),
    'Polish': ('pl', 1250, 'Polski'),
    'French': ('fr', 1252, 'Français'),
    'Traditional Chinese': ('zh-tw', 950, '中文(繁體)'),
    'Simplified Chinese': ('zh-cn', 936, '中文(简体)'),
}

# Releases without a goggame-*.info, by their program's SHA-256, and what
# they are. Neither Chinese release names its language anywhere; the names
# are those Windows gives the two scripts.
PROGRAMS = {
    'c05d181c47820bdf8b3678636b5209fbdedb2ffada21fea7edfff68ac5388a93':
        ('Traditional Chinese', 'the Traditional Chinese Shadow of Death 3.2 (April 2001)'),
    '3f5068703f25f392a61e9e120f2f1f00016c4b83e04c714f169333618c0218f4':
        ('Simplified Chinese', 'the Simplified Chinese Shadow of Death 3.1 (July 2000)'),
}

# Releases whose program is encrypted by its copy protection. The tool
# reads their data files only.
ENCRYPTED = {'Traditional Chinese'}

NUMBER = re.compile(rb'^\s*[-+]?(\d+[.,]?\d*|[.,]\d+)?%?\s*$')
FORMAT = re.compile(rb'%[-+ #0]*\d*(?:\.\d+)?[hlI]*[diouxXcsSfegEGp%]')


# --- LOD archives ---------------------------------------------------------

class Lod:
    """A LOD archive: a 92-byte header ('LOD\\0', entry count at 8), then
    32-byte records {name[16], offset, size, attributes, packed size}. A
    member with a packed size is a zlib stream."""

    def __init__(self, path):
        self.data = open(path, 'rb').read()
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
    """{key: (name, attributes, bytes getter)} as Complete finds them."""
    data = find(install, 'Data')
    if not data:
        raise SystemExit('%s: no Data folder' % install)
    lods = {}
    for archive in ARCHIVES:
        path = find(data, archive)
        if path:
            lods[archive] = Lod(path)
    found = {}
    for order in SEARCH_ORDER:
        for archive in reversed(order):
            lod = lods.get(archive)
            if not lod:
                continue
            for key, member in lod.members.items():
                found[key] = (member[0], member[3], lod, key)
    return found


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


def merge_row(key, i, erow, lrow, english_kept, rules_kept, same, formats, numbered):
    """Align the cells of a spreadsheet row by kind (number, empty, text):
    a release may add a column, as Buka's crtraits.txt adds a third name
    form. A text cell takes the release's text; every other cell stays
    English."""
    ecells = erow.split(b'\t')
    lcells = lrow.split(b'\t')
    ekinds = [cell_kind(c) for c in ecells]
    lkinds = [cell_kind(c) for c in lcells]
    cells = list(ecells)
    matched = set()
    matcher = difflib.SequenceMatcher(None, ekinds, lkinds, autojunk=False)
    for tag, a1, a2, b1, b2 in matcher.get_opcodes():
        if tag != 'equal':
            continue
        for k in range(a2 - a1):
            j = a1 + k
            matched.add(j)
            mine, theirs = ecells[j], lcells[b1 + k]
            if ekinds[j] == 'T':
                taken = fitted('%s:%d:%d' % (key, i, j), mine, theirs)
                if taken is None:
                    formats.append((i, j, mine, theirs))
                    continue
                if taken != theirs:
                    numbered.append((i, j, taken))
                cells[j] = taken
                if theirs == mine and has_words(mine):
                    same.append((i, j))
            elif ekinds[j] == 'N' and theirs.strip() != mine.strip():
                rules_kept.append((i, j, mine, theirs))
    for j, ecell in enumerate(ecells):
        if j not in matched and ekinds[j] == 'T':
            english_kept.append((i, j))
        elif j not in matched and ekinds[j] == 'N':
            rules_kept.append((i, j, ecell, None))
    return b'\t'.join(cells)


def merge_text(key, english, localized, notes):
    """English layout, the release's words."""
    erows, etail = rows_of(english)
    lrows, _ = rows_of(localized)
    if len(lrows) != len(erows) and len(joined_rows(lrows)) == len(erows):
        lrows = joined_rows(lrows)
        notes.append('%s: quoted fields broken by CR LF, joined by LF' % key)
    english_kept = []
    rules_kept = []
    same = []
    formats = []
    numbered = []
    out = []
    for i, erow in enumerate(erows):
        if i >= len(lrows):
            out.append(erow)
            if erow.strip():
                english_kept.append((i, None))
            continue
        lrow = lrows[i]
        if key in SPREADSHEETS:
            out.append(merge_row(key, i, erow, lrow, english_kept, rules_kept, same, formats,
                                 numbered))
        elif numeric(erow) and lrow.strip() != erow.strip():
            out.append(erow)
            rules_kept.append((i, None, erow, lrow))
        elif fitted('%s:%d' % (key, i), erow, lrow) is None:
            out.append(erow)
            formats.append((i, None, erow, lrow))
        else:
            taken = fitted('%s:%d' % (key, i), erow, lrow)
            if taken != lrow:
                numbered.append((i, None, taken))
            out.append(taken)
            if lrow == erow and has_words(erow):
                same.append((i, None))
    if len(lrows) != len(erows):
        notes.append('%s: %d rows, English %d' % (key, len(lrows), len(erows)))
    return (b''.join(row + b'\r\n' for row in out) + etail,
            english_kept, rules_kept, same, formats, numbered)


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


def bitmap_pixels(data):
    """A LOD bitmap: size, width, height, then indices and an RGB palette,
    or three bytes a pixel. [(width, height, RGB bytes)]."""
    size, width, height = struct.unpack_from('<3I', data)
    pixels = data[12:12 + size]
    if size == width * height:
        palette = data[12 + size:12 + size + 768]
        return [(width, height, b''.join(palette[3 * i:3 * i + 3] for i in pixels))]
    if size == 3 * width * height:
        return [(width, height, pixels)]
    return []


def def_frame(data, offset, palette):
    """One frame of a DEF on its full canvas, as RGB. Indices below 8 are
    the special colors (transparent, shadows, the player's flag) and stay
    as themselves."""
    size, kind, full_width, full_height, width, height, left, top = \
        struct.unpack_from('<8i', data, offset)
    start = offset + 32
    canvas = bytearray(full_width * full_height)

    def put(x, y, values):
        row = (top + y) * full_width + left + x
        canvas[row:row + len(values)] = values

    for y in range(height):
        x = 0
        if kind == 0:
            put(0, y, data[start + y * width:start + (y + 1) * width])
            continue
        if kind == 1:
            position = start + struct.unpack_from('<I', data, start + 4 * y)[0]
            while x < width:
                code, length = data[position], data[position + 1] + 1
                position += 2
                if code == 0xff:
                    put(x, y, data[position:position + length])
                    position += length
                else:
                    put(x, y, bytes([code]) * length)
                x += length
            continue
        if kind == 2:
            position = start + struct.unpack_from('<H', data, start + 2 * y)[0]
        elif kind == 3:
            position = start + struct.unpack_from('<H', data, start + 2 * (width // 32) * y)[0]
        else:
            return None
        while x < width:
            code, length = data[position] >> 5, (data[position] & 0x1f) + 1
            position += 1
            if code == 7:
                put(x, y, data[position:position + length])
                position += length
            else:
                put(x, y, bytes([code]) * length)
            x += length
    rgb = b''.join(bytes([i, i, i]) if i < 8 else palette[3 * i:3 * i + 3] for i in canvas)
    return (full_width, full_height, rgb)


def def_pixels(data):
    """Every frame of a DEF, in directory order."""
    count = struct.unpack_from('<I', data, 12)[0]
    palette = data[16:16 + 768]
    position = 16 + 768
    frames = []
    for _ in range(count):
        frame_count = struct.unpack_from('<I', data, position + 4)[0]
        position += 16 + 13 * frame_count
        for k in range(frame_count):
            frame = def_frame(data, struct.unpack_from('<I', data, position + 4 * k)[0], palette)
            if frame:
                frames.append(frame)
        position += 4 * frame_count
    return frames


def pixels(key, data):
    try:
        return def_pixels(data) if key.endswith('.def') else bitmap_pixels(data)
    except (struct.error, IndexError):
        return []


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
        changed += sum(1 for i in range(0, len(a), 3)
                       if abs(a[i] - b[i]) + abs(a[i + 1] - b[i + 1]) + abs(a[i + 2] - b[i + 2]) > 48)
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


def words_of_files(messages, english, taken):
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
    """language.ini lines for the release's text entry where it differs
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

def described(install, release):
    """What the pack is made from, for language.ini and the report."""
    digest = hashlib.sha256(open(program_of(install), 'rb').read()).hexdigest()
    if digest in PROGRAMS:
        return PROGRAMS[digest][1]
    return 'the GOG Heroes of Might and Magic 3 Complete installer (%s)' % release


def release_of(install):
    info = [f for f in os.listdir(install) if re.match(r'goggame-\d+\.info$', f)]
    if info:
        language = json.load(open(os.path.join(install, info[0]))).get('language')
        if language in RELEASES:
            return language
    digest = hashlib.sha256(open(program_of(install), 'rb').read()).hexdigest()
    return PROGRAMS[digest][0] if digest in PROGRAMS else None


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


def main():
    parser = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    parser.add_argument('--english', required=True)
    parser.add_argument('--english-exe', required=True)
    parser.add_argument('--localized', required=True)
    parser.add_argument('--code')
    parser.add_argument('--out', default='languages')
    parser.add_argument('--pictures', choices=('text', 'all'), default='text',
                        help='text (default): only pictures that put the release\'s '
                             'words on the English art; all: every picture that differs')
    args = parser.parse_args()

    release = release_of(args.localized)
    if not release:
        raise SystemExit('%s: not a release this tool knows (%s)'
                         % (args.localized, ', '.join(sorted(RELEASES))))
    code, codepage, name = RELEASES[release]
    source = described(args.localized, release)
    code = args.code or code
    out = os.path.join(args.out, code)
    os.makedirs(out, exist_ok=True)
    encoding = 'cp%d' % codepage

    english = installed_members(args.english)
    localized = installed_members(args.localized)
    characters = None
    character_problems = []
    coverage = []         # (code, status, English text, detail)
    if release == 'Traditional Chinese':
        characters = character_set.traditional(
            lambda font: localized[font][2].read(localized[font][3]))
    elif release == 'Simplified Chinese':
        characters = character_set.simplified(
            lambda name: open(find(args.localized, name), 'rb').read())
    if characters:
        characters.write(os.path.join(out, 'characters.bin'))
    taken = []
    counts = {'text': 0, 'font': 0, 'picture': 0}
    notes = []
    missing = []          # members the release does not have
    identical = []        # text resources and fonts it left as in English
    same_text = []        # (file, rows and cells in English)
    lacking = []          # (file, rows and cells the release lacks)
    rules = []            # numbers the release changed, kept English
    format_kept = []      # texts whose printf arguments differ, kept English
    pictures_left = []    # (picture, why)
    pictures = []         # (key, name, attributes, bytes) to take
    other = []            # members never taken
    for key in sorted(english):
        ename, eattributes, elod, ekey = english[key]
        extension = os.path.splitext(key)[1]
        wanted = key in SPREADSHEETS or key in TEXTS or extension in FONTS \
            or extension in PICTURES
        if key not in localized:
            if wanted:
                missing.append(ename)
            if key in SPREADSHEETS or key in TEXTS:
                coverage.extend((cell, 'missing', text, 'the release has no such file')
                                for cell, text in text_cells(key, elod.read(ekey)))
            continue
        lname, lattributes, llod, lkey = localized[key]
        ldata = llod.read(lkey)
        edata = elod.read(ekey)
        if ldata == edata:
            if key in SPREADSHEETS or key in TEXTS or extension in FONTS:
                identical.append(ename)
            if key in SPREADSHEETS or key in TEXTS:
                coverage.extend((cell, 'same', text, '') for cell, text in text_cells(key, edata))
            continue
        if key in SPREADSHEETS or key in TEXTS:
            merged, english_kept, rules_kept, same, formats, numbered = \
                merge_text(key, edata, ldata, notes)
            for i, j, e, l in formats:
                format_kept.append('%s row %s: the release has %r, the game passes what %r takes'
                                   % (ename, i if j is None else '%d:%d' % (i, j),
                                      l.decode(encoding, 'replace')[:80], e.decode('latin-1')[:60]))
            details = {(i, j): ('rejected', 'other arguments: ' + l.decode(encoding, 'replace'))
                       for i, j, e, l in formats}
            for i, j in english_kept:
                details[i, j] = ('missing', 'the release lacks this place')
            details.update({(i, j): ('translated', 'arguments numbered: '
                                     + taken_text.decode(encoding, 'replace'))
                            for i, j, taken_text in numbered})
            now = dict(text_cells(key, merged))
            for cell, text in text_cells(key, edata):
                place = [int(n) for n in cell.split(':')[1:]] + [None]
                status, detail = details.get((place[0], place[1])) or \
                    details.get((place[0], None)) or \
                    ('same' if unquoted(now.get(cell, b'')) == unquoted(text)
                     else 'translated', '')
                coverage.append((cell, status, text, detail))
            if characters:
                merged = western_cleaned(ename, merged, characters, character_problems)
            taken.append((ename, eattributes, merged))
            counts['text'] += 1
            if same:
                same_text.append((ename, same))
            if english_kept:
                lacking.append((ename, english_kept))
            for i, j, e, l in rules_kept:
                rules.append('%s row %d cell %s: the release has %r, the pack keeps %r'
                             % (ename, i, j, l, e))
        elif extension in FONTS and characters:
            # The Western glyphs are the English ones; the Chinese are in
            # characters.bin.
            identical.append(ename)
        elif extension in FONTS:
            taken.append((ename, eattributes, ldata))
            counts['font'] += 1
        elif extension in PICTURES:
            why = picture_verdict(key, edata, ldata) if args.pictures == 'text' else None
            if why:
                pictures_left.append((ename, why))
            else:
                pictures.append((key, ename, eattributes, ldata))
        else:
            other.append(ename)
    # A screen must not mix languages: when a picture with words is left
    # English for its size, so are its kin, the pictures its source file
    # names whose names start with the same two letters (the main menu's
    # mmenu*.def, the new game menu's gt*.def). CD Projekt's main menu
    # buttons are all SoD's, of other sizes; the French release has three
    # of the five.
    sources = screens() if args.pictures == 'text' else None
    if sources:
        mixed = set()
        for file, why in pictures_left:
            if why.startswith('other size'):
                mixed |= {(source, file.lower()[:2]) for source in sources.get(file.lower(), set())}
        for key, ename, eattributes, ldata in pictures:
            together = {source for source in sources.get(key, set()) if (source, key[:2]) in mixed}
            if together:
                pictures_left.append((ename, 'shown with a picture left English (%s)'
                                      % ', '.join(sorted(together))))
            else:
                taken.append((ename, eattributes, ldata))
                counts['picture'] += 1
    else:
        for key, ename, eattributes, ldata in pictures:
            taken.append((ename, eattributes, ldata))
            counts['picture'] += 1
    write_lod(os.path.join(out, 'lang.lod'), taken)

    encrypted = release in ENCRYPTED
    if encrypted:
        messages = [Message(message, english_text.encode('latin-1'), 'missing',
                            detail='the release\'s program is encrypted')
                    for message, english_text in check_messages.registry()]
        words_of_files(messages, english, taken)
    else:
        messages = placed_messages(code, program_of(args.localized)) or \
            release_messages(args.english_exe, program_of(args.localized))
        if characters:
            words_of_files(messages, english, taken)
    write_catalog(out, messages, code, encoding, source)
    coverage.extend((m.code, m.status, m.english, m.detail or m.doubt) for m in messages)
    allowed = exceptions(code)
    with open(os.path.join(out, 'untranslated.txt'), 'wb') as untranslated:
        untranslated.write(b'; messages the release has no text for, and why\n')
        for message in messages:
            reason = not message.text and excused(allowed, message.code, message.status)
            if reason:
                untranslated.write(('%s\t%s\n' % (message.code, reason)).encode('utf-8'))
        # What nobody sees is left out: common.txt excuses it.
        for cell, status, text, _ in coverage:
            reason = '.txt:' in cell and status != 'translated' and excused(allowed, cell, status)
            if reason:
                untranslated.write(('%s\t%s\t' % (cell, reason)).encode('utf-8')
                                   + unquoted(text).replace(b'\\', b'\\\\')
                                   .replace(b'\n', b'\\n') + b'\n')
    with open(os.path.join(out, 'coverage.tsv'), 'w', encoding='utf-8') as table:
        # The last column says which release an entry comes from, for a pack
        # that takes its text from more than one.
        table.write('# code\tstatus\tEnglish text\tdetail\tfrom\n')
        for cell, status, text, detail in coverage:
            table.write('\t'.join((cell, status, json.dumps(text.decode('cp1252', 'replace'),
                                                            ensure_ascii=False),
                                   detail.replace('\n', '\\n').replace('\t', ' '),
                                   source if status == 'translated' else 'English')) + '\n')
    old = os.path.join(out, 'strings.txt')
    if os.path.exists(old):
        os.remove(old)

    keys = []
    with open(os.path.join(out, 'language.ini'), 'wb') as ini:
        ini.write(b'; made by tools/language_pack.py\n')
        ini.write(b'name=' + name.encode(encoding) + b'\n')
        ini.write(b'codepage=%d\n' % codepage)
        if encrypted:
            keys.append('compiled strings and text entry: the release\'s program is encrypted '
                        'by its copy protection and was not read')
        else:
            for line in keyboard(args.english_exe, program_of(args.localized), keys):
                ini.write(line + b'\n')
        ini.write(('release=%s\n' % source).encode())

    def cells(places):
        shown = ', '.join('%d' % i if j is None else '%d:%d' % (i, j) for i, j in places[:12])
        return shown + (' and %d more' % (len(places) - 12) if len(places) > 12 else '')

    translated = sum(1 for m in messages if m.text)
    lines = []
    lines.append('Language pack "%s" from %s, code page %d.' % (code, source, codepage))
    lines.append('')
    lines.append('Taken: %d text resources, %d fonts, %d pictures, %d compiled strings.'
                 % (counts['text'], counts['font'], counts['picture'], translated))
    lines.extend(key[0].upper() + key[1:] + '.' for key in keys)
    lines.append('')
    lines.append('WHAT STAYS ENGLISH, AND WHY')
    lines.append('')
    lines.append('Members of the English archives the release does not have (%d):' % len(missing))
    lines.append('  ' + (' '.join(missing) or 'none'))
    lines.append('Text resources and fonts the release left as the English ones (%d):' % len(identical))
    lines.append('  ' + (' '.join(identical) or 'none'))
    lines.append('Rows (row, or row:cell) the release left in English words:')
    for file, places in same_text:
        lines.append('  %s: %d, rows %s' % (file, len(places), cells(places)))
    if not same_text:
        lines.append('  none')
    lines.append('Rows and cells the release lacks, kept English:')
    for file, places in lacking:
        lines.append('  %s: %d, rows %s' % (file, len(places), cells(places)))
    if not lacking:
        lines.append('  none')
    lines.append('Texts whose printf arguments differ from those the game passes (%d):'
                 % len(format_kept))
    lines.extend('  ' + line for line in format_kept)
    if not format_kept:
        lines.append('  none')
    lines.append('Pictures not taken (%d):' % len(pictures_left))
    for file, why in pictures_left:
        lines.append('  %s: %s' % (file, why))
    if not pictures_left:
        lines.append('  none')
    left = [m for m in messages if not m.text]
    lines.append('Compiled messages that stay English (%d):' % len(left))
    for message in left:
        lines.append('  %s: %s%s' % (message.code, message.status,
                                     message.detail and ', ' + message.detail))
    doubts = [m for m in messages if m.text and m.doubt]
    lines.append('Compiled messages to read, their pairing rests on little (%d):' % len(doubts))
    for message in doubts:
        lines.append('  %s: %s: %r -> %s' % (message.code, message.doubt,
                                             message.english.decode('latin-1'),
                                             message.text.decode(encoding)))
    if characters:
        lines.append('Characters: %d of code page %d, %d of them without a glyph in the release.'
                     % (len(characters.codes), codepage, len(characters.without_glyph)))
        lines.append('Bytes and characters of the text that needed care (%d):'
                     % len(character_problems))
        lines.extend('  ' + line for line in character_problems)
    lines.append('')
    lines.append('NUMBERS THE RELEASE CHANGED, KEPT ENGLISH (%d)' % len(rules))
    lines.extend('  ' + line for line in rules)
    lines.append('')
    lines.append('NOTES')
    lines.extend('  ' + note for note in notes)
    lines.append('  never taken (rules, campaigns, editor text, other data): ' + ' '.join(other))
    lines.append('')
    lines.append('COMPILED MESSAGES TAKEN, with the places in the two programs')
    for message in messages:
        if message.text:
            lines.append('  %s: %s' % (message.code, message.text.decode(encoding, 'replace')))
            lines.extend('    ' + line for line in message.evidence)
    with open(os.path.join(out, 'report.txt'), 'w', encoding='utf-8') as report:
        report.write('\n'.join(lines) + '\n')

    print('%s -> %s: %d text resources, %d fonts, %d pictures, %d compiled strings'
          % (release, out, counts['text'], counts['font'], counts['picture'], translated))
    print('stays English: %d missing members, %d unchanged files, %d files with English rows, '
          '%d with missing rows, %d texts with other printf arguments, %d pictures not taken, '
          '%d compiled strings; see report.txt'
          % (len(missing), len(identical), len(same_text), len(lacking), len(format_kept),
             len(pictures_left), len(left)))


if __name__ == '__main__':
    main()
