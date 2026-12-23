#!/usr/bin/env python3
"""validate_pack - is anything forgotten or wrong in a language pack?

    python3 tools/validate_pack.py --english DIR [--plates FILE] PACK...

Checks each pack that tools/language_pack.py made and prints what it
covers. It reads the pack and the English files by itself and fails on

  - a message of locales/messages.def or a text cell of the English files
    that coverage.tsv does not list, or lists wrongly: "translated" where
    the pack shows the English text, or the other way round;
  - an entry that is not translated and that no line of
    locales/exceptions/ (common.txt and the language's own) excuses;
  - a line of the language's exceptions that excuses nothing any more;
  - a text of a map or campaign that is in no line of coverage.tsv, that is
    not translated and has no reason there, or whose translation in maps/ is
    for another English text or no text of the map;
  - a text whose printf arguments the game does not pass;
  - braces that are not in pairs where the English ones are, unless an
    exception with the status "braces" says why;
  - bytes that are no character of the code page, and letters that one of
    the fonts the pack shows does not draw, whole, unless an exception with
    the status "glyph" says why.
  - menu buttons that stand out from the title picture ("seam"), and plates
    without texture on a picture whose English one has it ("flat");
  - specks and boxes on the menu buttons: every pixel that no letter covers
    is held against the icon, its shadow and its light on the title shown.
    The worst English button is the limit ("beside", "on", "around", see
    button_layers.blemishes). The icons are in button-plates.npz beside the
    packs, where tools/language_pack.py leaves them, or in --plates;
  - labels that do not fit their fields where the English text does, wrapped
    as the game wraps, unless the release's smaller font holds them or an
    exception with the status "fit" says what the player sees. These are the
    fields whose place and size the sources give as numbers. The game's own
    report of cut text covers the rest (HOMM3 session.log, "cut off").

The registry, the PO files and the first checks follow the Heroes II
port's tools/validate_catalog.py. That one lets a missing entry pass as
English; here it needs a reason.
"""
import argparse
import collections
import json
import os
import re
import struct
import sys

import check_messages
import button_layers
import button_plates
import fonts as font_files
import language_pack
import map_catalog
import map_text

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
STATUSES = ('translated', 'same', 'missing', 'rejected')


def read_catalog(path):
    """{code: (English, translation)} of a .mo file."""
    data = open(path, 'rb').read()
    magic, _, count, originals, translations = struct.unpack_from('<5I', data)
    if magic != 0x950412de:
        raise SystemExit('%s: not a gettext catalog' % path)
    found = {}
    for i in range(count):
        length, offset = struct.unpack_from('<2I', data, originals + 8 * i)
        original = data[offset:offset + length]
        length, offset = struct.unpack_from('<2I', data, translations + 8 * i)
        if original:
            code, english = original.split(b'\4', 1)
            found[code.decode()] = (english, data[offset:offset + length])
    return found


class Characters:
    """The characters of a text. With characters.bin, pairs of bytes, which
    it knows or not; otherwise each byte is one, and undrawn_letters checks
    the fonts."""

    def __init__(self, folder, fonts):
        self.pairs = None
        self.fonts = fonts
        path = os.path.join(folder, 'characters.bin')
        if os.path.exists(path):
            data = open(path, 'rb').read()
            count, = struct.unpack_from('<I', data, 12)
            self.pairs = {code: glyph != 0xffff for code, _, glyph in
                          struct.iter_unpack('<3H', data[24:24 + 6 * count])}

    def split(self, text):
        """[(bytes, known)]"""
        found = []
        i = 0
        while i < len(text):
            size = 1
            known = True
            if text[i] >= 0x80 and self.pairs is not None:
                code = text[i] << 8 | text[i + 1] if i + 1 < len(text) else 0
                known = self.pairs.get(code)
                size = 1 if known is None else 2
            found.append((text[i:i + size], known))
            i += size
        return found


def holds(font, characters, wide, text, field):
    """Whether a field shows all of a text, wrapped as font::fitLine does:

        | Movement limit |        | Movement   |
        +----------------+        | limit      |  <- needs the height for it
                                  +------------+

    `wide` is the step of a double-byte character; a line can end beside one.
    """
    width, height = field
    lines, line, word, space = 1, 0, 0, sum(struct.unpack_from('<3i', font, 32 + 12 * 32))
    text = text.replace(b'\r', b'').strip(b'\n')
    for piece, _ in characters.split(text) + [(b' ', True)]:
        if piece in b'{}':
            continue
        if len(piece) == 1 and piece not in b' \n':
            word += sum(struct.unpack_from('<3i', font, 32 + 12 * piece[0]))
            continue
        for part in (word, wide) if len(piece) == 2 else (word,):
            if part > width:
                return False
            if line + part > width:
                lines, line = lines + 1, 0
            line += part
        word = 0
        if piece == b' ':
            line += space
        elif piece == b'\n':
            lines, line = lines + 1, 0
    return lines == 1 or lines * font[5] <= height


def undrawn_letters(shown, coverage, lod, fonts, codepage):
    """[(font, letters it lacks, the first text with one)]. Each font must
    draw every letter of the pack's text, as any text can be shown in it;
    credits.fnt is for one file."""
    encoding = 'cp%d' % codepage
    texts = collections.OrderedDict()
    for code, text in shown.items():
        if coverage.get(code, ('',))[0] == 'translated' or '.txt:' in code:
            for letter in text.decode(encoding, 'replace'):
                if letter >= '\x80' and letter != '\ufffd':
                    texts.setdefault(letter, []).append(code)
    found = []
    for name, data in sorted(fonts.items()):
        only = language_pack.FONT_TEXT.get(name)
        letters = {letter for letter, codes in texts.items()
                   if not only or any(code.startswith(only) for code in codes)}
        absent = font_files.lacking(font_files.Font(data, codepage if name in lod.members else 1252),
                                    letters)
        if absent:
            found.append((name, absent, texts[absent[0]][0]))
    return found


FIELD = re.compile(r'new textWidget\(\s*(-?\d+),\s*(-?\d+),\s*(\d+),\s*(\d+),\s*'
                   r'\(\*GameText\)\[(\w+)\],\s*"(\w+\.fnt)"')


def fields():
    """[(source file, width, height, code, font)] of the labels
    whose fields the sources give as numbers."""
    header = open(os.path.join(ROOT, 'include/ResourceManager/textresource.h'),
                  encoding='latin-1').read()
    rows = {name: int(value) for name, value in
            re.findall(r'\b(GENERAL_TEXT_\w+)\s*=\s*(\d+)', header)}
    found = []
    folder = os.path.join(ROOT, 'src/Game')
    for name in sorted(os.listdir(folder)):
        if name.endswith('.cpp'):
            text = open(os.path.join(folder, name), encoding='latin-1').read()
            for match in FIELD.finditer(text):
                if match.group(5) in rows:
                    found.append((name, int(match.group(3)), int(match.group(4)),
                                  'genrltxt.txt:%d' % rows[match.group(5)],
                                  match.group(6).lower()))
    return found


# The names of the tables that a window shows in fields of one size: the
# identifier of the field, whose widget the sources give with its size; the
# file and its column; the first rows, which hold a name each.
NAMES_IN_FIELDS = (
    # The town hall. The last group of either file is of no town.
    ('CASTLE_BUILD_NAME_FIRST_ID', 'bldgneut.txt', 0, 0, 19),
    ('CASTLE_BUILD_NAME_FIRST_ID', 'bldgspec.txt', 0, 0, 99),
    ('CASTLE_BUILD_NAME_FIRST_ID', 'dwelling.txt', 0, 0, 126),
    # The hero screen.
    ('SPECIALTY_TEXT_ID', 'herospec.txt', 0, 2, 158),
)


def name_fields():
    """[(source file, width, height, code, font)] of NAMES_IN_FIELDS."""
    folder = os.path.join(ROOT, 'src/Game')
    sources = {name: open(os.path.join(folder, name), encoding='latin-1').read()
               for name in sorted(os.listdir(folder)) if name.endswith('.cpp')}
    found = []
    for widget, file, column, first, end in NAMES_IN_FIELDS:
        pattern = re.compile(r'new textWidget\(\s*\w+,\s*\w+,\s*(\d+),\s*(\d+),\s*NULL,\s*'
                             r'"(\w+\.fnt)",\s*font::\w+,\s*%s\b' % widget)
        places = [(name, match) for name, text in sources.items() for match in pattern.finditer(text)]
        if len(places) != 1:
            raise SystemExit('the sources have %d fields %s' % (len(places), widget))
        (name, match), = places
        found.extend((name, int(match.group(1)), int(match.group(2)),
                      '%s:%d:%d' % (file, row, column), match.group(3).lower())
                     for row in range(first, end))
    return found


def overflows(english, pack, fonts, english_fonts, smaller, characters, sheets):
    """[(code, file, field, the smaller font that holds it or None)]
    of the labels that their fields cannot hold, where they hold the English
    ones."""
    found = []
    for file, wide, high, code, font in fields() + name_fields():
        if code not in pack:
            continue
        mine, theirs = (language_pack.unquoted(texts[code]) for texts in (pack, english))
        field = wide, high
        if holds(fonts[font], characters, sheets.get(font, 0), mine, field) \
                or not holds(english_fonts[font], Characters('', english_fonts), 0, theirs, field):
            continue
        # The game goes on to the next smaller font until one holds the text.
        lower = font
        while lower in smaller:
            lower = smaller[lower]
            if holds(fonts[lower], characters, 0, mine, field):
                break
        else:
            lower = None
        found.append((code, file, field, lower))
    return sorted(set(found))


class MenuButtons:
    """What the menu buttons of a pack are held against: the icons without
    words, and the worst blemishes of Complete's own English buttons."""

    def __init__(self, english, path):
        plates = button_plates.Plates(english, None, path)
        self.buttons = {key: button_layers.Button(plates, key) for key in button_layers.BUTTONS}
        read = lambda key: plates.sets.read('en', key)
        worst = button_layers.worst_blemishes([one for _, one in self.found(read, {})])
        self.limits = {where: one.much for where, one in worst.items()}

    def found(self, read, places):
        """[(button, Blemish)] of the buttons that `read` gives."""
        title = button_layers.title_of(read)
        return [(key, one) for key, button in self.buttons.items()
                for one in button_layers.blemishes(
                    button, read(key), title, places.get(key, button_layers.BUTTONS[key][0])[:2])]

    def errors(self, read, places, excused):
        for key, one in self.found(read, places):
            if one.much > self.limits[one.where] and not excused(key, one.where):
                yield '%s, %s: %s at %d,%d of the title; the English buttons at most %.0f' \
                    % (key, {'n': 'normal', 'p': 'pressed', 'h': 'highlighted'}[one.state],
                       button_layers.BLEMISHES[one.where] % one.much, one.x, one.y,
                       self.limits[one.where])


def validate(folder, english_folder, english_members, menu_buttons):
    name = os.path.basename(os.path.normpath(folder))
    errors = []
    if not os.path.exists(os.path.join(folder, 'pack.ini')):
        print('%s: made by an older tools/language_pack.py; make it again' % folder)
        return False
    settings = dict(line.split(b'=', 1) for line in
                    open(os.path.join(folder, 'pack.ini'), 'rb').read().splitlines()
                    if b'=' in line and not line.startswith(b';'))
    if settings.get(b'format') != b'%d' % language_pack.PACK_FORMAT:
        print('%s: format %s, this tool checks format %d; make it again'
              % (folder, settings.get(b'format', b'none').decode(), language_pack.PACK_FORMAT))
        return False
    lod = language_pack.Lod(os.path.join(folder, 'lang.lod'))

    common = language_pack.exceptions('common')
    own = language_pack.exceptions(name)
    used = set()

    def excused(what, status):
        """Whether the language's own exceptions have a reason for it."""
        rule = [(number, pattern.pattern) for pattern, statuses, _, number in own
                if status in statuses and pattern.match(what)]
        used.update(rule)
        return bool(rule)

    def member(key):
        if key in lod.members:
            return lod.read(key)
        return english_members[key][2].read(english_members[key][3])
    places = {key[6:].decode(): tuple(int(n) for n in value.split(b','))
              for key, value in settings.items() if key.startswith(b'place.')}
    for key, seam, allowed in button_layers.seams(
            lambda key: english_members[key][2].read(english_members[key][3]), member, places):
        if seam > allowed and not excused(key, 'seam'):
            errors.append('%s: stands out from the title picture by %.1f, the English buttons '
                          'by at most %.1f' % (key, seam, allowed))
    errors.extend(menu_buttons.errors(member, places, excused))
    for key in sorted(lod.members):
        if key.endswith(language_pack.PICTURES) and key in english_members \
                and key not in button_layers.NAMES:
            shown_frames, english_frames = (button_layers.frames_of(key, data) for data in (
                lod.read(key), english_members[key][2].read(english_members[key][3])))
            for number, (mine, theirs) in enumerate(zip(shown_frames, english_frames)):
                for patch in button_layers.flat_patches(mine, theirs):
                    if not excused(key, 'flat'):
                        errors.append('%s: frame %d has a flat plate at %d,%d, %d by %d'
                                      % ((key, number) + patch))
    font_names = [key for key in english_members if key.endswith('.fnt')]
    english_fonts = {key: english_members[key][2].read(english_members[key][3])
                     for key in font_names}
    fonts = {key: member(key) for key in font_names}
    characters = Characters(folder, fonts)
    sheets = {}
    if characters.pairs is not None:
        data = open(os.path.join(folder, 'characters.bin'), 'rb').read()
        _, _, _, count, sheet_count, _ = struct.unpack_from('<4s5I', data)
        for i in range(sheet_count):
            font, _, wide, left, right = struct.unpack_from('<16sBBbb', data, 24 + 6 * count + 28 * i)
            sheets[font.rstrip(b'\0').decode()] = left + wide + right

    # Every English text and what the pack shows in its place.
    english = {code: text.encode('latin-1') for code, text in check_messages.registry()}
    shown = dict(english)
    catalog = read_catalog(os.path.join(folder, 'messages.mo'))
    for code, (source, text) in catalog.items():
        if english.get(code) != source:
            errors.append('%s: made for another English text, or no such code' % code)
        shown[code] = text
    for key in sorted(language_pack.SPREADSHEETS | language_pack.TEXTS):
        if key not in english_members:
            continue
        source = english_members[key][2].read(english_members[key][3])
        cells = dict(language_pack.text_cells(key, source))
        english.update(cells)
        now, _ = language_pack.rows_of(member(key))
        for code in cells:
            place = [int(n) for n in code.split(':')[1:]]
            cell = now[place[0]]
            if len(place) == 2:
                cell = cell.split(b'\t')[place[1]]
            shown[code] = cell

    # The texts of the maps: the English file's by their places, and what
    # the pack has for them.
    catalogs = os.path.join(folder, 'maps')
    left = set(os.listdir(catalogs)) if os.path.isdir(catalogs) else set()
    map_codes = set()
    for file, copies in sorted(language_pack.map_files(english_folder).items()):
        texts = {}
        if file + '.lang' in left:
            left.remove(file + '.lang')
            try:
                with open(os.path.join(catalogs, file + '.lang'), 'rb') as data:
                    texts = map_catalog.read(data.read()).languages[name]
            except (map_catalog.Damaged, KeyError) as error:
                errors.append('maps/%s.lang: %r' % (file, error))
        for text in map_text.read(copies[0][1]).shown():
            code = '%s:%s' % (file, text.code)
            map_codes.add(code)
            english[code] = shown[code] = map_text.seen(text.data)
            mark, translation = texts.pop(text.code, (None, ''))
            if mark == map_text.fingerprint(text.data):
                # The same text can have other bytes in the pack's code page.
                shown[code] = text.data if translation == map_catalog.decode(text.data, 1252) \
                    else translation.encode('cp%d' % int(settings[b'codepage']), 'replace')
            elif mark is not None:
                errors.append('%s: the translation is of another English text' % code)
        errors.extend('%s:%s: the map has no such text' % (file, place) for place in texts)
    errors.extend('maps/%s: for no map of the game' % file for file in sorted(left))

    coverage = {}
    for line in open(os.path.join(folder, 'coverage.tsv'), encoding='utf-8'):
        if not line.startswith('#'):
            code, status, _, detail, _ = line.rstrip('\n').split('\t')
            coverage[code] = (status, detail)
    if not own:
        errors.append('locales/exceptions/%s.txt: no reviewed exceptions for this language' % name)
    counts = {kind: collections.Counter() for kind in ('messages', 'text files', 'maps')}
    for code, text in english.items():
        status, detail = coverage.get(code, (None, ''))
        if status not in STATUSES:
            errors.append('%s: coverage.tsv does not list it' % code)
            continue
        counts['maps' if code in map_codes else 'text files' if '.txt:' in code
               else 'messages'][status] += 1
        # As the game reads them: a release may quote a cell or not.
        if (status == 'translated') == (language_pack.unquoted(shown[code])
                                        == language_pack.unquoted(text)):
            errors.append('%s: listed as %s, but the pack shows %r' % (code, status, shown[code][:60]))
        if code in map_codes:
            if status != 'translated' and not detail:
                errors.append('%s: %s and coverage.tsv gives no reason' % (code, status))
        elif status != 'translated':
            for pattern, statuses, _, number in own + common:
                if status in statuses and pattern.match(code):
                    used.add((number, pattern.pattern))
                    break
            else:
                errors.append('%s: %s and no exception gives a reason: %r%s'
                              % (code, status, text[:60], detail and ' (%s)' % detail))
        value = shown[code]
        if status == 'translated':
            numbered = re.findall(rb'%(\d+)\$', value)
            if numbered:
                kinds = language_pack.PASSED.get(code, ('', False))
                if not kinds[1] or max(int(n) for n in numbered) > len(kinds[0]):
                    errors.append('%s: numbers arguments the game cannot number: %r' % (code, value[:80]))
            elif language_pack.fitted(code, text, value) != value:
                errors.append('%s: takes other printf arguments than the game passes: %r'
                              % (code, value[:80]))
        pieces = characters.split(value)
        opened = sum(piece == b'{' for piece, _ in pieces)
        closed = sum(piece == b'}' for piece, _ in pieces)
        if opened != closed and (opened, closed) != (text.count(b'{'), text.count(b'}')):
            if not excused(code, 'braces'):
                errors.append('%s: %d opening braces and %d closing' % (code, opened, closed))
        if status == 'translated' or '.txt:' in code:
            for piece, known in pieces:
                if not known:
                    # Text nobody sees may hold what the fonts cannot show.
                    if status != 'translated' and language_pack.excused(common, code, status):
                        continue
                    errors.append('%s: %s: %s' % (code, 'no glyph' if known is False
                                                  else 'no character', piece.hex()))
                    break
    smaller = {key[8:].decode(): value.decode()
               for key, value in settings.items() if key.startswith(b'smaller.')}
    fonts.update((name, member(name)) for name in smaller.values())
    if characters.pairs is None:
        for font, letters, code in undrawn_letters(shown, coverage, lod, fonts,
                                                   int(settings[b'codepage'])):
            if not excused('%s:%s' % (font, letters), 'glyph'):
                errors.append('%s does not draw %s (%s)' % (font, letters, code))
    wide = overflows(english, shown, fonts, english_fonts, smaller, characters, sheets)
    for code, file, field, small in wide:
        if not small and not excused(code, 'fit'):
            errors.append('%s: does not fit its field in %s, %d by %d' % ((code, file) + field))
    for pattern, statuses, _, number in own:
        if statuses == {'screen'}:
            continue            # for the languages test, which sees the screens
        if (number, pattern.pattern) not in used:
            errors.append('locales/exceptions/%s.txt:%d: excuses nothing: %s'
                          % (name, number, pattern.pattern))

    print('%s (%s)' % (name, settings.get(b'release', b'').decode('utf-8', 'replace')))
    print('  %-12s %10s %10s %10s %10s %10s' % (('',) + STATUSES + ('all',)))
    for kind, count in counts.items():
        print('  %-12s %10d %10d %10d %10d %10d'
              % ((kind,) + tuple(count[s] for s in STATUSES) + (sum(count.values()),)))
    print('  labels that do not fit their field, where the English does: %d' % len(wide))
    for code, file, field, small in wide:
        print('    %s (%s, %d by %d)%s' % ((code, file) + field + (
            ': fits in %s' % small if small else '',)))
    for error in errors[:60]:
        print('  ERROR ' + error)
    if len(errors) > 60:
        print('  ... and %d more errors' % (len(errors) - 60))
    return not errors


def main():
    parser = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    parser.add_argument('--english', required=True)
    parser.add_argument('--plates', help='the icons of the menu buttons (button_plates.py); by '
                        'default button-plates.npz beside the first pack')
    parser.add_argument('packs', nargs='+')
    args = parser.parse_args()
    members = language_pack.installed_members(args.english)
    menu_buttons = MenuButtons(args.english, args.plates or os.path.join(
        os.path.dirname(os.path.abspath(args.packs[0])), button_plates.FILE))
    good = [validate(folder, args.english, members, menu_buttons) for folder in args.packs]
    return 0 if all(good) else 1


if __name__ == '__main__':
    sys.exit(main())
