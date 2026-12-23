#!/usr/bin/env python3
"""validate_pack - is anything forgotten or wrong in a language pack?

    python3 tools/validate_pack.py --english DIR PACK...

Checks each pack that tools/language_pack.py made and prints what it
covers. It reads the pack and the English files by itself and fails on

  - a message of locales/messages.def or a text cell of the English files
    that coverage.tsv does not list, or lists wrongly: "translated" where
    the pack shows the English text, or the other way round;
  - an entry that is not translated and that no line of
    locales/exceptions/ (common.txt and the language's own) excuses;
  - a line of the language's exceptions that excuses nothing any more;
  - a text whose printf arguments the game does not pass;
  - braces that are not in pairs where the English ones are, unless an
    exception with the status "braces" says why;
  - bytes that are no character of the code page, and characters without a
    glyph in the pack's fonts.

It also lists, without failing, the labels that do not fit their fields
where the English text does (fields whose place and size the sources
give as numbers). The game's own report of cut text covers the rest
(HOMM3 session.log, "cut off").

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
import language_pack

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
    """What the pack's fonts can show. With characters.bin, pairs of bytes;
    otherwise each byte is a glyph of the .fnt."""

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
            elif text[i] >= 0x80:
                # The medium font stands for all: a release drew the
                # letters of its language in each.
                known = struct.unpack_from('<i', self.fonts['medfont.fnt'],
                                           32 + 12 * text[i] + 4)[0] > 0
            found.append((text[i:i + size], known))
            i += size
        return found


def width(font, characters, sheets, name, text):
    total = 0
    for piece, _ in characters.split(text):
        if piece in b'{}':
            continue
        if len(piece) == 2:
            total += sheets[name]
        else:
            total += sum(struct.unpack_from('<3i', font, 32 + 12 * piece[0]))
    return total


FIELD = re.compile(r'new textWidget\(\s*(-?\d+),\s*(-?\d+),\s*(\d+),\s*(\d+),\s*'
                   r'\(\*GameText\)\[(\w+)\],\s*"(\w+\.fnt)"')


def fields():
    """[(file, width, height, row of genrltxt.txt, font)] of the labels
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
                                  rows[match.group(5)], match.group(6).lower()))
    return found


def overflows(english, pack, fonts, english_fonts, characters, english_characters, sheets):
    """Labels of one line that are wider than their field, where the
    English one is not."""
    found = []
    for file, wide, high, row, font in fields():
        code = 'genrltxt.txt:%d' % row
        if code not in pack or '\n' in pack[code].decode('latin-1'):
            continue
        lines = max(1, high // english_fonts[font][5])
        mine = width(fonts[font], characters, sheets, font, pack[code])
        theirs = width(english_fonts[font], english_characters, {}, font, english[code])
        if mine > wide * lines and theirs <= wide * lines:
            found.append('%s (%s): %d pixels in a field of %d by %d'
                         % (code, file, mine, wide, high))
    return found


def validate(folder, english_members):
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

    def member(key):
        if key in lod.members:
            return lod.read(key)
        return english_members[key][2].read(english_members[key][3])
    places = {key[6:].decode(): tuple(int(n) for n in value.split(b','))
              for key, value in settings.items() if key.startswith(b'place.')}
    for key, seam, allowed in button_layers.seams(
            lambda key: english_members[key][2].read(english_members[key][3]), member, places):
        if seam > allowed:
            errors.append('%s: stands out from the title picture by %.1f, the English buttons '
                          'by at most %.1f' % (key, seam, allowed))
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

    coverage = {}
    for line in open(os.path.join(folder, 'coverage.tsv'), encoding='utf-8'):
        if not line.startswith('#'):
            code, status, _, detail, _ = line.rstrip('\n').split('\t')
            coverage[code] = (status, detail)
    common = language_pack.exceptions('common')
    own = language_pack.exceptions(name)
    if not own:
        errors.append('locales/exceptions/%s.txt: no reviewed exceptions for this language' % name)
    used = set()
    counts = {'messages': collections.Counter(), 'text files': collections.Counter()}
    for code, text in english.items():
        status, detail = coverage.get(code, (None, ''))
        if status not in STATUSES:
            errors.append('%s: coverage.tsv does not list it' % code)
            continue
        counts['text files' if '.txt:' in code else 'messages'][status] += 1
        # As the game reads them: a release may quote a cell or not.
        if (status == 'translated') == (language_pack.unquoted(shown[code])
                                        == language_pack.unquoted(text)):
            errors.append('%s: listed as %s, but the pack shows %r' % (code, status, shown[code][:60]))
        if status != 'translated':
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
            rule = [(number, pattern.pattern) for pattern, statuses, _, number in own
                    if 'braces' in statuses and pattern.match(code)]
            used.update(rule)
            if not rule:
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
    for pattern, _, _, number in own:
        if (number, pattern.pattern) not in used:
            errors.append('locales/exceptions/%s.txt:%d: excuses nothing: %s'
                          % (name, number, pattern.pattern))

    print('%s (%s)' % (name, settings.get(b'release', b'').decode('utf-8', 'replace')))
    print('  %-12s %10s %10s %10s %10s %10s' % (('',) + STATUSES + ('all',)))
    for kind, count in counts.items():
        print('  %-12s %10d %10d %10d %10d %10d'
              % ((kind,) + tuple(count[s] for s in STATUSES) + (sum(count.values()),)))
    wide = overflows(english, shown, fonts, english_fonts, characters,
                     Characters('', english_fonts), sheets)
    print('  wider than their field, where the English is not: %d' % len(wide))
    for line in wide:
        print('    ' + line)
    for error in errors[:60]:
        print('  ERROR ' + error)
    if len(errors) > 60:
        print('  ... and %d more errors' % (len(errors) - 60))
    return not errors


def main():
    parser = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    parser.add_argument('--english', required=True)
    parser.add_argument('packs', nargs='+')
    args = parser.parse_args()
    members = language_pack.installed_members(args.english)
    good = [validate(folder, members) for folder in args.packs]
    return 0 if all(good) else 1


if __name__ == '__main__':
    sys.exit(main())
