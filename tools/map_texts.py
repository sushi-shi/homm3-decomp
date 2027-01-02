#!/usr/bin/env python3
"""map_texts - translate a map or campaign, for its author.

    python3 tools/map_texts.py show MAP
    python3 tools/map_texts.py extract MAP --to fr
    python3 tools/map_texts.py merge MAP LOCALIZED --to ru
    python3 tools/map_texts.py check MAP FILE.po... [--data GAME_OR_PACK]
    python3 tools/map_texts.py insert MAP FILE.po... [--beside]
    python3 tools/map_texts.py remove MAP

One map file can hold several languages (tools/map_catalog.py), and the game
shows the one the player selected. The original game and its editor read such a
map as before, but the editor drops the translations when it saves.

    MAP.h3m --extract--> MAP.fr.po --translate, check--> insert --> MAP.h3m
                              ^                              |         with fr
    LOCALIZED.h3m --merge-----+                              +--> MAP.lang
                                                                  beside the map

extract   writes MAP.fr.po with every text the player can see, its code and a
          note, and the translations that the map or MAP.lang holds already.
          If the map has changed, extract again: a translation stays only while
          its original does, and the others are listed.
merge     does the same with the texts of a localized copy of the same map. A
          text is taken where everything around it is the same in both.
check     reports braces that are not in pairs, conversions like %s that
          differ, texts that are too long, and letters the game cannot draw.
          --data names an installed game, or the language's pack.
insert    checks and puts the translations into the map, or with --beside into
          MAP.lang, which the game reads too. Languages that are not named stay.
remove    takes them out again.

--language and --codepage name the language of the map's own texts where they
are not English. --out names another file for the result."""
import argparse
import os
import re
import sys

import fonts
import language_pack
import map_catalog
import map_text

FIELDS = {'region': 'the region\'s text on the campaign map', 'text': 'its text',
          'prologue': 'the subtitles of the film before the scenario',
          'epilogue': 'the subtitles of the film after the scenario',
          'proposal': 'what the first visit says', 'progress': 'what later visits say',
          'completion': 'what is said when the quest is done'}
# The longest texts of the game: the name of a hero, and what a record of the
# map can hold.
HERO_NAME = 12


class Refused(Exception):
    """What was asked for cannot be done."""


def note_of(code):
    """Where a text is, for a translator."""
    parts = code.split('.')
    scenario = ''
    if parts[0] == 'scenario':
        scenario, parts = 'scenario %s, ' % parts[1], parts[2:]
        if parts[0] in FIELDS:
            return scenario + FIELDS[parts[0]]
    kind, field = parts[0], parts[-1].split('#')[0]
    if kind in ('object', 'town'):
        name = 'town' if kind == 'town' else parts[4]
        place = '%s at %s,%s %s' % (name, parts[1], parts[2],
                                    'underground' if parts[3] == '1' else 'on the surface')
        if 'event' in parts[4:-1]:
            place += ', its event %s' % parts[parts.index('event', 4) + 1]
        what = place + ': ' + FIELDS.get(field, field)
    elif kind == 'rumour':
        what = 'rumour %s in the tavern' % parts[1]
    elif kind == 'event':
        what = 'event %s: message' % parts[1]
    elif kind == 'player':
        what = 'a hero of player %s: name' % parts[1]
    elif kind == 'hero':
        what = 'hero %s: %s' % (parts[1], field)
    else:
        what = '%s: %s' % (kind, field)
    if is_hero_name(code):
        what += '; at most %d letters' % HERO_NAME
    return scenario + what


def is_hero_name(code):
    return code.split('#')[0].endswith('.name') and re.search(r'\.(hero|start|prison)\.|\bhero\.', code) \
        is not None


def read_file(path):
    with open(path, 'rb') as file:
        return file.read()


def beside(path):
    return os.path.splitext(path)[0] + '.lang'


class Map:
    """A map's file, its texts and the translations that come with it."""

    def __init__(self, path, language=None, codepage=None):
        self.path = path
        self.data = read_file(path)
        self.document = map_text.read(self.data)
        self.inside = map_catalog.in_file(self.data)
        self.beside = map_catalog.read(read_file(beside(path))) \
            if os.path.exists(beside(path)) else None
        held = self.inside or self.beside
        self.language = language or (held.language if held else 'en')
        self.codepage = codepage or (held.codepage if held and held.language == self.language else None)
        declared = self.codepage is not None
        self.originals = {}
        for text in self.document.shown():
            # Only an unmarked file may mix UTF-8 with a guessed encoding.
            if not declared:
                try:
                    self.originals[text.code] = map_text.seen(text.data).decode()
                    continue
                except UnicodeDecodeError:
                    pass
            self.codepage = self.codepage or map_catalog.CODEPAGES.get(self.language)
            if self.codepage is None:
                raise Refused('name the code page of the language "%s" with --codepage' % self.language)
            try:
                self.originals[text.code] = map_catalog.decode(text.data, self.codepage)
            except UnicodeDecodeError:
                raise Refused('%s is not text of code page %d. Name its language with '
                              '--language' % (text.code, self.codepage))
        self.codepage = self.codepage or 65001
        self.marks = {text.code: map_text.fingerprint(text.data) for text in self.document.shown()}

    def catalog(self):
        """All the translations; those inside the map come first, as in the
        game."""
        both = map_catalog.Catalog(self.language, self.codepage)
        for held in (self.beside, self.inside):
            for language, texts in (held.languages if held else {}).items():
                both.languages.setdefault(language, {}).update(texts)
        return both


def outdated(texts, marks):
    """[(code, why)] of the translations of a changed or removed original."""
    return [(code, 'the map has another text there now' if code in marks else
             'the map has no such text') for code, (mark, _) in texts.items()
            if marks.get(code) != mark]


def po_file(given, language, translations, notes):
    header = {'Project-Id-Version': os.path.basename(given.path), 'Language': language,
              'Content-Type': 'text/plain; charset=UTF-8',
              'X-Map-Language': given.language, 'X-Map-Codepage': str(given.codepage)}
    return map_catalog.write_po(header, [
        (code, original, translations.get(code, ''),
         [note_of(code)] + notes.get(code, []))
        for code, original in given.originals.items()])


def characters_of(given):
    """A function that says which letters of a text no font has. `given` is a
    folder with an installed game or a language's pack."""
    if not given:
        return None
    folder = given
    files = {name.lower(): os.path.join(root, name)
             for root, _, names in os.walk(folder) for name in names}
    settings = {}
    if 'pack.ini' in files:
        for line in read_file(files['pack.ini']).splitlines():
            if b'=' in line and not line.startswith(b';'):
                key, value = line.split(b'=', 1)
                settings[key] = value
    codepage = int(settings.get(b'codepage', b'1252'))
    if 'characters.bin' in files:
        return lambda text: sorted({letter for letter in text if letter > '\x7f' and
                                    not known(letter, codepage)})
    archives = [name for name in ('lang.lod', 'h3bitmap.lod') if name in files]
    if not archives:
        raise Refused('%s: no installed game and no language pack' % given)
    lod = language_pack.Lod(files[archives[0]])
    faces = [fonts.Font(lod.read(name), codepage) for name in lod.members
             if name.endswith('.fnt') and name not in language_pack.FONT_TEXT]
    return lambda text: sorted({letter for face in faces for letter in fonts.lacking(
        face, {letter for letter in text if letter > '\x7f'})})


def known(letter, codepage):
    try:
        return bool(letter.encode('cp%d' % codepage))
    except UnicodeEncodeError:
        return False


def problems(code, original, translation, lacking):
    """What is wrong with one translation."""
    found = []
    if lacking and lacking(translation):
        found.append('the fonts do not draw ' + ' '.join(lacking(translation)))
    for text, who in ((original, 'original'), (translation, 'translation')):
        # The game reads { and } as the start and the end of yellow text.
        balance = re.sub(r'[^{}]', '', text)
        while '{}' in balance:
            balance = balance.replace('{}', '')
        if balance and who == 'translation':
            found.append('braces that are not in pairs')
        elif balance:
            break
    if (sorted(language_pack.CONVERSION.findall(original.encode('utf-8')))
            != sorted(language_pack.CONVERSION.findall(translation.encode('utf-8')))):
        found.append('other conversions (%s, %d) than the original')
    if is_hero_name(code) and len(translation) > HERO_NAME:
        found.append('%d letters; the name of a hero has at most %d' % (len(translation), HERO_NAME))
    if len(translation.encode()) >= map_text.LONGEST:
        found.append('longer than the game reads')
    return found


def checked(given, paths, data):
    """({language: {code: (mark, text)}}, [problem]) of .po files."""
    found, errors, lacking = {}, [], characters_of(data)
    for path in paths:
        header, entries = map_catalog.read_po(read_file(path))
        language = header.get('Language', '')
        if not map_catalog.LANGUAGE.match(language):
            errors.append('%s: no line "Language: fr" or the like in the header' % path)
            continue
        if language == given.language:
            errors.append('%s: "%s" is the language of the map itself' % (path, language))
            continue
        texts = found.setdefault(language, {})
        for code, original, translation, _ in entries:
            if not translation:
                continue
            # Compare the decoded original, then use its exact on-disk fingerprint.
            # One map can contain both UTF-8 and imported fields.
            if given.originals.get(code) != original:
                problem = 'the map has another text there now' if code in given.marks else 'the map has no such text'
                errors.append('%s: %s: %s' % (path, code, problem))
                continue
            mark = given.marks[code]
            errors += ['%s: %s: %s' % (path, code, problem) for problem in
                       problems(code, given.originals[code], translation, lacking)]
            if code in texts:
                errors.append('%s: %s: a second translation' % (path, code))
            texts[code] = mark, translation
    return found, errors


def show(given):
    kind = {14: 'Restoration of Erathia', 21: 'Armageddon\'s Blade', 28: 'Shadow of Death'}
    print('%s: %s, %d texts in "%s", code page %d%s' % (
        given.path, 'a campaign' if given.document.kind == 'campaign' else
        'a map of ' + kind[given.document.version], len(given.originals), given.language,
        given.codepage, '' if given.inside or given.beside else ' (not said by the map)'))
    for held, where in ((given.inside, 'in the map'), (given.beside, 'beside the map')):
        for language, texts in sorted((held.languages if held else {}).items()):
            old = outdated(texts, given.marks)
            print('  %-6s %d texts %s%s' % (language, len(texts) - len(old), where,
                                            ', %d outdated:' % len(old) if old else ''))
            for code, why in old:
                print('         %s: %s' % (code, why))


def merged(given, localized, language):
    """({code: translation}, {code: [note]}) from a localized copy."""
    translated = Map(localized, language)
    theirs = translated.document
    if theirs.kind != given.document.kind or theirs.version != given.document.version:
        raise Refused('%s is of another version of the game than %s' % (localized, given.path))
    texts, notes = {}, {}
    for code in given.originals:
        text = given.document.texts[code]
        other = theirs.texts.get(code)
        if other is None or theirs.parts[other.part] != given.document.parts[text.part]:
            notes[code] = ['not merged: the localized copy differs here']
        elif translated.originals.get(code) == given.originals[code]:
            notes[code] = ['the localized copy has the same text']
        else:
            texts[code] = translated.originals.get(code, '')
    return texts, notes


def write(path, data):
    temporary = path + '.new'
    with open(temporary, 'wb') as file:
        file.write(data)
    os.replace(temporary, path)
    print('wrote %s' % path)


def run(args):
    given = Map(args.map, args.language, args.codepage)
    if args.command == 'show':
        show(given)
    elif args.command in ('extract', 'merge'):
        if not map_catalog.LANGUAGE.match(args.to):
            raise Refused('"%s" is no code of a language, such as fr or zh-cn' % args.to)
        held = given.catalog().languages.get(args.to, {})
        old = outdated(held, given.marks)
        for code, why in old:
            print('not used: %s: %s' % (code, why))
        dropped = {code for code, _ in old}
        texts = {code: text for code, (_, text) in held.items() if code not in dropped}
        notes = {}
        if args.command == 'merge':
            found, notes = merged(given, args.localized, args.to)
            texts.update(found)
            print('%d of %d texts from %s' % (len(found), len(given.originals), args.localized))
        write(args.out or '%s.%s.po' % (os.path.splitext(args.map)[0], args.to),
              po_file(given, args.to, texts, notes))
    elif args.command in ('check', 'insert'):
        found, errors = checked(given, args.po, args.data)
        for error in errors:
            print(error)
        for language, texts in sorted(found.items()):
            print('%s: %d of %d texts' % (language, len(texts), len(given.originals)))
        if errors:
            print('%d problems%s' % (len(errors), args.command == 'insert' and '; nothing was written'
                                     or ''))
            return 1
        if args.command == 'insert':
            held = given.beside if args.beside else given.inside
            catalog = map_catalog.Catalog(given.language, given.codepage)
            catalog.languages.update(held.languages if held else {})
            catalog.languages.update(found)
            if args.beside:
                write(args.out or beside(args.map), catalog.write(given.document))
            else:
                write(args.out or args.map, map_catalog.with_catalog(given.data, catalog))
    elif args.command == 'remove':
        write(args.out or args.map, map_catalog.with_catalog(given.data, None))
    return 0


def main(arguments=None):
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    commands = parser.add_subparsers(dest='command', required=True)
    for name in ('show', 'extract', 'merge', 'check', 'insert', 'remove'):
        command = commands.add_parser(name)
        command.add_argument('map')
        if name == 'merge':
            command.add_argument('localized')
        if name in ('extract', 'merge'):
            command.add_argument('--to', required=True)
        if name in ('check', 'insert'):
            command.add_argument('po', nargs='+')
            command.add_argument('--data')
        if name == 'insert':
            command.add_argument('--beside', action='store_true')
        command.add_argument('--language')
        command.add_argument('--codepage', type=int)
        if name not in ('show', 'check'):
            command.add_argument('--out')
    try:
        return run(parser.parse_args(arguments))
    except (Refused, map_text.Unreadable, map_catalog.Damaged, OSError) as error:
        print('map_texts: %s' % error)
        return 1


if __name__ == '__main__':
    sys.exit(main())
