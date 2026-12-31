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
  - labels that their fields cut, wrapped as the game wraps, in the game's
    font and in each smaller one of the pack, set as tightly as the game
    sets them (font.cpp). These are the fields whose place and size the
    sources give as numbers. The game's own report of cut text covers the rest
    (HOMM3 session.log, "cut off"), and ends an unattended run.

The registry, the PO files and the first checks follow the Heroes II
port's tools/validate_catalog.py. That one lets a missing entry pass as
English; here it needs a reason.
"""
import argparse
import collections
import itertools
import json
import os
import re
import struct
import sys
import unicodedata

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
            self.glyphs = {code: glyph for code, _, glyph in
                           struct.iter_unpack('<3H', data[24:24 + 6 * count])}
            sheets, = struct.unpack_from('<I', data, 16)
            self.rows = data[24 + 6 * count + 28 * sheets:]
            self.sheets = {}
            for i in range(sheets):
                font, rows, wide, left, right, top, shadow, _, offset = struct.unpack_from(
                    '<16sBBbbbBHI', data, 24 + 6 * count + 28 * i)
                self.sheets[font.rstrip(b'\0').decode()] = (
                    rows, left + wide + right, top, shadow, offset)

    def glyph(self, sheet, piece):
        rows, _, _, _, offset = sheet
        number = self.glyphs[piece[0] << 8 | piece[1]]
        return struct.unpack_from('<%dI' % rows, self.rows, 4 * (offset + rows * number))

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


class Face:
    """A font of the pack, with the double-byte glyphs that stand in for it."""

    def __init__(self, font, characters, sheet=None):
        self.font = font
        self.height = font[5]
        self.characters = characters
        self.sheet = sheet          # (rows, step, top, shadow, offset of the pixels)

    def advance(self, code):
        return sum(struct.unpack_from('<3i', self.font, 32 + 12 * code))

    def step(self):
        return self.sheet[1] if self.sheet else 0

    def ink_bottom(self, piece):
        """The row below the character's lowest pixel (font::inkBottom)."""
        if len(piece) == 2:
            rows, _, top, shadow, _ = self.sheet
            glyph = self.characters.glyph(self.sheet, piece)
            return top + max(row for row in range(rows) if glyph[row]) + 1 + shadow
        width, = struct.unpack_from('<I', self.font, 36 + 12 * piece[0])
        start, = struct.unpack_from('<I', self.font, 32 + 12 * 256 + 4 * piece[0])
        start += 32 + 16 * 256
        return max([row + 1 for row in range(self.height)
                    if any(self.font[start + row * width:start + (row + 1) * width])] or [0])


def lines_of(face, text, limit, tighter=0):
    """The lines of a text in a field, or None where a word is wider, wrapped as
    font::fitLine does:

        | Movement limit |        | Movement   |
        +----------------+        | limit      |  <- needs the height for it
                                  +------------+

    A line can end beside a double-byte character. `tighter` pixels are taken
    from each of these and from each space.
    """
    lines, line, word, wide_word = [[]], 0, [], face.step() - tighter
    text = text.replace(b'\r', b'').removesuffix(b'\n')
    for piece, _ in face.characters.split(text) + [(b' ', True)]:
        if piece in b'{}':
            continue
        if len(piece) == 1 and piece not in b' \n':
            word.append(piece)
            continue
        for part, size in (word, sum(face.advance(p[0]) for p in word)), \
                ([piece] if len(piece) == 2 else [], wide_word if len(piece) == 2 else 0):
            if size > limit:
                return None
            if line + size > limit:
                lines.append([])
                line = 0
            lines[-1].extend(part)
            line += size
        word = []
        if piece == b' ':
            line += face.advance(32) - tighter
        elif piece == b'\n':
            lines.append([])
            line = 0
    return lines


def holds(face, text, field):
    """font::holds"""
    width, height = field
    lines = lines_of(face, text, width)
    return lines is not None and len(lines) * face.height <= height


def holds_closer(face, text, field, share):
    """font::closerStep, for both widths of the spaces. `share`: how close the
    lines may come, as a part of the font's height."""
    width, height = field
    for tighter in 0, 1:
        lines = lines_of(face, text, width, tighter)
        if lines is None:
            continue
        free = height - max([face.ink_bottom(piece) for piece in lines[-1]] or [0])
        step = min(free // (len(lines) - 1), face.height) if len(lines) > 1 else face.height
        if free >= 0 and step >= face.height * share:
            return True
    return False


def is_vowel(letter):
    return unicodedata.normalize('NFD', letter)[0] in 'aeiouy\u00e6\u0153\u00f8' \
        '\u0430\u0435\u0438\u043e\u0443\u044b\u044d\u044e\u044f' and letter != '\u0439'


def may_divide(word, at):
    """codepage::mayDivide, for a word in Unicode."""
    word = word.lower()
    consonant = [c.isalpha() and not is_vowel(c) and c not in '\u0439\u044a\u044c' for c in word]
    vowel = at
    while vowel < len(word) and consonant[vowel]:
        vowel += 1
    if not any(map(is_vowel, word[:at])) or vowel in (at, len(word)) or not is_vowel(word[vowel]):
        return False
    start = vowel - 1
    if word[start:vowel + 1] == 'qu':
        return at == start
    while start > 0 and re.match('[bcdfgkptv][rl]|[cspt]h|[csrd]z|sp|'
                                 '[\u0431\u0432\u0433\u0434\u043a\u043f\u0442\u0444\u0445][\u0440\u043b]',
                                 word[start - 1:start + 1]):
        start -= 1
    if start > 0 and word[start - 1:start + 2] == 'sch':
        start -= 2 if word[max(start - 2, 0)] == 'd' and start > 1 else 1
    return at == start


def divided(face, text, limit, encoding):
    """font::divided: each word that is wider than the field between two
    lines, or None."""
    found = []
    hyphen = face.advance(ord('-'))
    for word in re.split(r'([ \n])', text.decode(encoding, 'replace')):
        wide = [0 if c in '{}' else face.advance(ord(c.encode(encoding, 'replace'))) for c in word]
        start = 0
        while sum(wide[start:]) > limit:
            inside = range(start + 2, len(word) - 1)
            places = [i for i in inside if sum(wide[start:i]) + hyphen <= limit]
            syllables = [i for i in places if may_divide(word, i)]
            behind = [i for i in inside if word[i - 1] == '-' and sum(wide[start:i]) <= limit]
            best = behind or [i for i in syllables if i <= len(word) - 4] or syllables or places
            if not best:
                return None
            found.append(word[start:best[-1]] + ('\n' if behind else '-\n'))
            start = best[-1]
        found.append(word[start:])
    return ''.join(found).encode(encoding, 'replace')


def way_to_hold(faces, text, field, encoding):
    """How the game shows all of a text (font::drawFitted), or None. `faces`:
    [(name, Face)] of the game's font and each smaller one."""
    def closer(some, words, share):
        return next((name for name, face in some if holds_closer(face, words, field, share)), None)
    words = text.lstrip(b'\n')
    for _, sizes in itertools.groupby(faces, lambda item: item[0].replace('2.fnt', '.fnt')):
        sizes = list(sizes)
        for blank in range(len(text) - len(words) + 1):
            for name, face in sizes:
                if holds(face, text[blank:], field):
                    return 'in ' + name + (', without a blank line before it' if blank else '')
        name = closer(sizes, words, 5 / 6)
        if name:
            return 'in %s, set tighter' % name
    name = closer(faces, words, 3 / 4)
    if name:
        return 'in %s, set tighter' % name
    if not faces[0][1].sheet:
        words = divided(faces[-1][1], words, field[0], encoding)
        if words and closer(faces[-1:], words, 3 / 4):
            return 'in %s, divided: %s' % (faces[-1][0], ' '.join(
                words.decode(encoding, 'replace').split('\n')))
    return None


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


CALL = re.compile(r'\b(new textWidget|(\w+Font)->DrawBoundedString)\(')
NUMBER = re.compile(r'\b([A-Z][A-Z0-9_]+) = (\d+)[,;]')
ROW = re.compile(r'(?:\(\*GameText\)\[|GameText->GetText\()(GENERAL_TEXT_\w+)[\])]$')


def arguments(text, start):
    """The arguments of the call whose bracket opens before `start`."""
    found, depth, begin = [], 0, start
    for match in re.compile(r'"(?:\\.|[^"\\])*"|[()\[\]{},]').finditer(text, start):
        mark = match.group()
        if mark in '([{':
            depth += 1
        elif depth == 0 and mark in ',)':
            found.append(' '.join(text[begin:match.start()].split()))
            begin = match.end()
            if mark == ')':
                return found
        elif mark in ')]}':
            depth -= 1
    raise SystemExit('a call without an end: ' + text[start - 40:start + 40])


def drawn_fields():
    """[(source file, width, height, font, text, identifier)] of the fields whose
    size the sources give as numbers, or as names for numbers in the same file."""
    found = []
    folder = os.path.join(ROOT, 'src/Game')
    for name in sorted(os.listdir(folder)):
        if not name.endswith('.cpp'):
            continue
        source = re.sub(r'//[^\n]*', '', open(os.path.join(folder, name), encoding='latin-1').read())
        numbers = dict(NUMBER.findall(source))
        for match in CALL.finditer(source):
            values = arguments(source, match.end())
            if match.group(2):
                text, size = values[0], values[4:6]
                font, identifier = match.group(2).lower().replace('smallfont', 'smalfont') \
                    .replace('font', '') + '.fnt', ''
                font = {'smal.fnt': 'smalfont.fnt', 'med.fnt': 'medfont.fnt',
                        'big.fnt': 'bigfont.fnt'}.get(font, font)
            else:
                text, size, font, identifier = values[4], values[2:4], values[5].strip('"').lower(), \
                    values[7]
            size = [numbers.get(value, value) for value in size]
            if all(value.isdigit() for value in size):
                found.append((name, int(size[0]), int(size[1]), font, text, identifier))
    return found


# The names of the tables that a window shows in fields of one size: the
# source file, the text or the identifier that its widget has there, the table
# and its column, the first and the last row that hold a name, and what the
# field shows before and after the name.
NAMES_IN_FIELDS = (
    # The town hall. The last group of either file is of no town.
    ('townmgr.cpp', 'CASTLE_BUILD_NAME_FIRST_ID', 'bldgneut.txt', 0, 0, 18, b'%s'),
    ('townmgr.cpp', 'CASTLE_BUILD_NAME_FIRST_ID', 'bldgspec.txt', 0, 0, 98, b'%s'),
    ('townmgr.cpp', 'CASTLE_BUILD_NAME_FIRST_ID', 'dwelling.txt', 0, 0, 125, b'%s'),
    ('townmgr.cpp', 'FORT_BUILDING_NAME_ID', 'dwelling.txt', 0, 0, 125, b'%s'),
    # The hero screen, the university and the choice of a new skill.
    ('hero.cpp', 'SPECIALTY_TEXT_ID', 'herospec.txt', 0, 2, 157, b'%s'),
    ('hero.cpp', 'SKILL_NAME_FIRST_ID', 'sstraits.txt', 0, 2, 29, b'%s'),
    ('levelupwindow.cpp', 'TEXT6_ID', 'sstraits.txt', 0, 2, 29, b'1\n%s'),
    # The spell book: the name, the level and the cost.
    ('spellbookwindow.cpp', None, 'sptraits.txt', 0, 5, 70, b'{%s}\n1\n1'),
    # Creatures: in the fort's window, for hire, after a battle and by themselves.
    ('recruit.cpp', 'GetArmyName(MonType)', 'crtraits.txt', 0, 2, 150, b'%s'),
    ('singleselectionpopups.cpp', 'akCreatureTypeTraits[creature].m_name', 'crtraits.txt', 0, 2, 117, b'%s'),
    ('singleselectionpopups.cpp', 'akCreatureTypeTraits[creature].m_name', 'crtraits.txt', 0, 138, 150, b'%s'),
    ('combatresultswindow.cpp', 'bestSlot', 'crtraits.txt', 0, 2, 150, b'%s'),
    ('combatresultswindow.cpp', 'bestSlot', 'crtraits.txt', 1, 2, 150, b'%s'),
    ('viewarmywindow.cpp', 'stackTraits->special_ability', 'crtraits.txt', 23, 2, 150, b'%s'),
    # The list of players before a game.
    ('singleselectionwindow.cpp', 'faceName', 'hotraits.txt', 0, 2, 157, b'%s'),
    ('singleselectionwindow.cpp', 'townManager::GetTownTypeName(townType)', 'arraytxt.txt', None, 218, 226, b'%s'),
    ('scenarioinfo.cpp', 'TurnDurations[gpGame->sSetup.turnDuration]', 'turndur.txt', None, 0, 10, b'%s'),
    # Names on the map.
    ('quickherowindow.cpp', 'thisHero->get_name()', 'hotraits.txt', 0, 2, 157, b'%s'),
)


# (source, identifier of its widget, the format, what the game puts into it) for
# labels that are made with a format; of a list of names the widest counts.
SKILL_LEVELS = 'skilllev.txt', None, 0, 2
SKILLS = 'sstraits.txt', 0, 2, 29
HEROES = 'hotraits.txt', 0, 2, 157
CLASSES = 'hctraits.txt', 0, 2, 19
FORMATS_IN_FIELDS = (
    ('levelupwindow.cpp', 'TEXT1_ID', 'genrltxt.txt:445', (HEROES,)),
    ('levelupwindow.cpp', 'TEXT2_ID', 'genrltxt.txt:446', (HEROES, b'99', CLASSES)),
    ('levelupwindow.cpp', 'TEXT4_ID', 'genrltxt.txt:204', (SKILL_LEVELS, SKILLS)),
    ('levelupwindow.cpp', 'TEXT4_ID', 'genrltxt.txt:205', (SKILL_LEVELS, SKILLS) * 2),
)


def formatted(pack, face, code, inserted):
    """A format with the widest names in it."""
    def widest(names):
        if isinstance(names, bytes):
            return names
        file, column, first, last = names
        texts = [language_pack.unquoted(pack.get(':'.join(
            str(n) for n in (file, row, column) if n is not None), b'')) for row in range(first, last + 1)]
        return max(texts, key=lambda text: sum(
            face.step() if len(piece) == 2 else face.advance(piece[0])
            for piece, _ in face.characters.split(text)))
    words = [widest(names) for names in inserted]
    order = iter(range(len(words)))
    return re.sub(rb'%(?:(\d+)\$)?[sd]',
                  lambda match: words[int(match.group(1)) - 1 if match.group(1) else next(order)],
                  language_pack.unquoted(pack[code]))


def fields():
    """[(source file, width, height, code, font, what is around it)] of the
    labels, and of the names of NAMES_IN_FIELDS."""
    header = open(os.path.join(ROOT, 'include/ResourceManager/textresource.h'),
                  encoding='latin-1').read()
    rows = {name: int(value) for name, value in
            re.findall(r'\b(GENERAL_TEXT_\w+)\s*=\s*(\d+)', header)}
    drawn = drawn_fields()
    found = []
    for name, wide, high, font, text, _ in drawn:
        row = ROW.match(text)
        if row and row.group(1) in rows:
            found.append((name, wide, high, 'genrltxt.txt:%d' % rows[row.group(1)], font, b'%s'))
    for source, widget, file, column, first, last, around in NAMES_IN_FIELDS:
        places = {(wide, high, font) for name, wide, high, font, text, identifier in drawn
                  if name == source and widget and widget in (text + ' ' + identifier)}
        if not widget:
            # The narrower of the original's and the HD edition's book.
            with open(os.path.join(ROOT, 'src/Game', source), encoding='latin-1') as code:
                widths = [int(wide) for wide in
                          re.findall(r'(\d+), +// nameLeft, nameTop, nameWidth', code.read())]
            places = {(min(widths), 36, 'tiny.fnt')} if widths else set()
        if len(places) != 1:
            raise SystemExit('%s has %d fields %s' % (source, len(places), widget))
        (wide, high, font), = places
        found.extend((source, wide, high,
                      ':'.join(str(n) for n in (file, row, column) if n is not None), font, around)
                     for row in range(first, last + 1))
    return found


def overflows(pack, fonts, smaller, characters, encoding):
    """[(code, file, field, how the game shows it or None)] of the labels that
    their fields cannot hold in the game's font."""
    found = set()
    drawn = drawn_fields()
    labels = [(source, wide, high, code, font, inserted)
              for source, widget, code, inserted in FORMATS_IN_FIELDS
              for name, wide, high, font, _, identifier in drawn
              if name == source and widget == identifier]
    for file, wide, high, code, font, around in fields() + labels:
        if code not in pack:
            continue
        field = wide, high
        # The game goes on to the next smaller font until one holds the text,
        # and then begins again with the text set tighter.
        chain = [font]
        while chain[-1] in smaller:
            chain.append(smaller[chain[-1]])
        faces = [(name, Face(fonts[name], characters, (characters.pairs and characters.sheets or {})
                             .get(name))) for name in chain]
        text = around % language_pack.unquoted(pack[code]) if isinstance(around, bytes) \
            else formatted(pack, faces[0][1], code, around)
        if not holds(faces[0][1], text, field):
            found.add((code, file, field, way_to_hold(faces, text, field, encoding)))
    return sorted(found, key=str)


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
    fonts = {key: member(key) for key in font_names}
    characters = Characters(folder, fonts)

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
    fonts.update((font, member(font)) for font in smaller.values())
    for font, lower in smaller.items():
        # The game goes on to a lower font only.
        if fonts[lower][5] >= fonts[font][5]:
            errors.append('pack.ini: %s is not lower than %s' % (lower, font))
    if characters.pairs is None:
        for font, letters, code in undrawn_letters(shown, coverage, lod, fonts,
                                                   int(settings[b'codepage'])):
            if not excused('%s:%s' % (font, letters), 'glyph'):
                errors.append('%s does not draw %s (%s)' % (font, letters, code))
    wide = overflows(shown, fonts, smaller, characters, 'cp%d' % int(settings[b'codepage']))
    for code, file, field, small in wide:
        if not small:
            errors.append('%s: cut off in its field in %s, %d by %d' % ((code, file) + field))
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
    print('  labels that do not fit their field in the font of the game: %d' % len(wide))
    for code, file, field, small in wide:
        print('    %s (%s, %d by %d)%s' % ((code, file) + field + (
            ': shown %s' % small if small else ': CUT OFF',)))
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
