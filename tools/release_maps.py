#!/usr/bin/env python3
"""release_maps - the official translations of Complete's maps and campaigns.

    python3 tools/release_maps.py --english DIR --releases DIR
                                  [--pack fr ...] [--out locales/maps]

--english names the English Complete installation and --releases the folder of
releases.py. For each pack this writes locales/maps/PACK/FILE.po for each map
the releases have, and missing.tsv with the maps they have not and why.

A text is taken by its place (map_text.py), and only where the release's map is
provably the one that Complete has:

    the release     an English edition     Complete
    part 17   ===   part 17                                everything but the
      text A          text E         ==    text E          texts is the same
        |                                    |
        +---------- translation of ----------+

The English edition is Complete itself or, for a map that was changed later,
the one the release was made from. A text that Complete has in another place
than that edition is found by its English: the same field of another object of
the map, or, for the campaigns of the first game, whose files hold no regions,
prologues and epilogues, the rows of regions.txt and campdiag.txt.

What is not proved is in the .po file
without a translation and with the reason, so that every text the player can
see is accounted for:

    #. same: ...      the release has the same text, as for many names
    #. missing: ...   the release's map differs here, or has no such text
    #. variant: ...   translated in the other version of the map (allied or not),
                      where Complete has the same English text in the same place
    #. wording: ...   translated, from an English text that was put right later
"""
import argparse
import difflib
import os
import re
import sys

import language_pack
import map_catalog
import map_text
import releases

SUFFIXES = ('.h3m', '.tut', '.h3c')


def archives_of(folder):
    """The bitmap archives in the order in which the game searches them."""
    found = {name.lower(): os.path.join(root, name)
             for root, _, names in os.walk(folder) for name in names}
    return [found[name.lower()] for name in language_pack.SEARCH_ORDER[1] if name.lower() in found]


def map_files(folder):
    """{file name in lower case: [(where it is, bytes)]} of a release: the
    files of the folder, then the campaigns in the archives."""
    found = {}
    for root, _, names in sorted(os.walk(folder)):
        for name in sorted(names):
            path, key = os.path.join(root, name), name.lower()
            if key.endswith(SUFFIXES):
                with open(path, 'rb') as file:
                    found.setdefault(key, []).append((os.path.relpath(path, folder), file.read()))
    for path in archives_of(folder):
        lod = language_pack.Lod(path)
        for member in lod.members:
            if member.endswith(SUFFIXES):
                found.setdefault(member, []).append(('%s/%s' % (os.path.basename(path), member),
                                                     lod.read(member)))
    return found


class Edition:
    """The maps of one release, read."""

    def __init__(self, folder, label, codepage):
        self.label = label
        self.codepage = codepage
        self.maps = {}          # {plain name: [(file, Document)]}
        self.unreadable = []
        for name, copies in map_files(folder).items():
            for where, data in copies:
                try:
                    document = map_text.read(data)
                except map_text.Unreadable as error:
                    self.unreadable.append((where, str(error)))
                    continue
                self.maps.setdefault(plain(name), []).append((where, document))
        self.tables = campaign_tables(folder)
        self.shapes = {}
        for copies in self.maps.values():
            for where, document in copies:
                self.shapes.setdefault(shape(document), []).append((where, document))

    def copies(self, name, document):
        """The maps of the release that are this one: by name, or for a file
        with another name by everything in it but the texts."""
        return self.maps.get(plain(name)) or self.shapes.get(shape(document), [])


def campaign_tables(folder):
    """{(file, row): text} of the campaign texts that the first game keeps in
    its text files. A region has its title in braces before the text."""
    texts = {}
    for name, column in (('regions.txt', 0), ('campdiag.txt', 1)):
        for path in archives_of(folder):
            lod = language_pack.Lod(path)
            if name not in lod.members:
                continue
            for number, row in enumerate(language_pack.used_rows(lod.read(name))):
                cells = row.split(b'\t')
                if len(cells) > column:
                    text = language_pack.unquoted(cells[column])
                    texts[name, number] = re.sub(rb'^\{[^}]*\}\s*', b'', text)
            break
    return texts


def plain(name):
    """A file name as the installers keep it: some have _ for other signs."""
    return re.sub(r'[^a-z0-9.]', '', name.lower())


def shape(document):
    return document.version, tuple(sorted(document.parts.items()))


def proved(text, code, document, editions):
    """The English text that the release's text at `code` translates, if that
    is this one of Complete's: the part of the map around it is that of an
    English edition, which has Complete's text there. None otherwise."""
    theirs = document.texts.get(code)
    if theirs is None:
        return None
    for english in editions:
        other = english.texts.get(code)
        if other is not None and english.parts[other.part] == document.parts[theirs.part] \
                and same_english(other.data, text.data, 0.95 if code == text.code else 1):
            return map_text.seen(other.data)
    return None


def same_english(first, second, likeness=1):
    """Whether two editions say the same. In one place a long text may also
    differ in a word or two that were put right."""
    first, second = map_text.seen(first), map_text.seen(second)
    if first == second or language_pack.alike(first, second):
        return True
    numbers = [re.findall(rb'\d+', text) for text in (first, second)]
    return likeness < 1 and min(len(first), len(second)) > 100 and numbers[0] == numbers[1] \
        and difflib.SequenceMatcher(None, first, second, autojunk=False).ratio() >= likeness


def scenarios_as_in(complete, english):
    """{number of a scenario in the English edition: its number in Complete},
    which has two of the first game's in another order; by their names."""
    names = [{text.data: int(code.split('.')[1]) for code, text in document.texts.items()
              if re.match(r'scenario\.\d+\.map\.name$', code)} for document in (complete, english)]
    return {number: names[0][name] for name, number in names[1].items() if name in names[0]}


def renumbered(document, order):
    """The document of a campaign with its scenarios in another order."""
    def moved(code):
        match = re.match(r'(scenario\.)(\d+)(.*)', code, re.S)
        return match and '%s%d%s' % (match[1], order.get(int(match[2]), 0), match[3]) or code
    result = map_text.Document(document.kind)
    result.version = document.version
    result.parts = {moved(name): data for name, data in document.parts.items()}
    result.texts = {moved(code): text._replace(code=moved(code), part=moved(text.part))
                    for code, text in document.texts.items()}
    return result


def field(code):
    """What a text is, without its place: scenario.3.town.name"""
    scenario = re.match(r'scenario\.\d+', code)
    return (scenario.group() if scenario else '') + re.sub(r'\.\d+|#\d+', '', code)


def found_by_english(text, edition, documents, english_editions):
    """The translations of the same English text of the same map that stand
    in another place of the English edition."""
    found = []
    for english in english_editions:
        for key, other in english.tables.items():
            if other and same_english(other, text.data) and edition.tables.get(key):
                found.append(edition.tables[key])
    for document, english in documents:
        for code, other in english.texts.items():
            if field(code) == field(text.code) and same_english(other.data, text.data) \
                    and proved(text, code, document, [english]):
                found.append(document.texts[code].data)
    return found


def pair(name, complete, language_editions, english_editions):
    """[(code, fingerprint, translation or None, note)] of the texts of one
    map, and the releases they come from. None if no release has the map."""
    copies = [(edition, where, document) for edition in language_editions
              for where, document in edition.copies(name, complete)]
    if not copies:
        return None, []
    english = [complete]
    for edition in english_editions:
        for _, document in edition.copies(name, complete):
            order = scenarios_as_in(complete, document)
            if any(old != new for old, new in order.items()):
                document = renumbered(document, order)
                copies += [(edition, where, renumbered(theirs, order))
                           for edition, where, theirs in list(copies)]
            english.append(document)
    entries, used = [], []
    for text in complete.shown():
        code, note, taken = text.code, None, None
        for edition, where, document in copies:
            theirs = document.texts.get(code)
            original = proved(text, code, document, english)
            if original is not None:
                data = theirs.data
            else:
                note = note or 'missing: the release %s' % (
                    'has another map here' if theirs else 'has no such text')
                others = {map_text.seen(other) for other in found_by_english(
                    text, edition, [(document, one) for one in english], english_editions)}
                if len(others) != 1:
                    continue
                data, = others
                original = map_text.seen(text.data)
            if not map_text.seen(data).strip():
                note = note or 'missing: the release has an empty text'
            elif map_text.seen(data) == map_text.seen(text.data):
                note = 'same: the release has the same text'
            else:
                try:
                    taken = map_catalog.decode(data, edition.codepage)
                except UnicodeDecodeError as error:
                    note = note or 'missing: not in code page %d: %s' % (edition.codepage, error)
                    continue
                if (edition, where) not in used:
                    used.append((edition, where))
                note = None if original == map_text.seen(text.data) else \
                    'wording: the English of the release\'s edition differs in a word'
                break
        entries.append((code, map_text.fingerprint(text.data), taken, note))
    return entries, used


def absence(code, name, document, editions):
    """Why no release of the language has a map."""
    for key in releases.ENGLISH_MAPS:
        if editions[key].copies(name, document):
            return releases.WITHOUT_MAPS.get((code, key), 'the release does not have it')
    return 'new in Complete'


def variants(names):
    """{map: its other versions}: Hoard and Hoard(Allies), Rebellion and
    RebellionA."""
    groups = {}
    for name in names:
        base = re.sub(r'(allied|allies|a)?\.h3m$', '', plain(name))
        groups.setdefault(base, []).append(name)
    return {name: [other for other in group if other != name]
            for group in groups.values() for name in group}


def filled_from_variants(name, complete, entries, all_entries, others):
    """The entries with the translations of the map's other versions where it
    has none itself."""
    filled = []
    for code, mark, translation, note in entries:
        if translation is None and note.startswith('missing:'):
            for other in others:
                twin = next((entry for entry in all_entries.get(other) or ()
                             if entry[:2] == (code, mark) and entry[2] is not None), None)
                if twin:
                    translation, note = twin[2], 'variant: from ' + other
                    break
        filled.append((code, mark, translation, note))
    return filled


def write_pack(code, args, complete, editions):
    pack = releases.PACKS[code]
    mine = [editions[key] for key in releases.MAPS[code]]
    english = [editions[key] for key in releases.ENGLISH_MAPS]
    out = os.path.join(args.out, code)
    os.makedirs(out, exist_ok=True)
    for old in os.listdir(out):
        if old.endswith('.po'):
            os.remove(os.path.join(out, old))
    missing, counts = [], {'translated': 0, 'same': 0, 'missing': 0}
    paired = {name: pair(name, document, mine, english) for name, document in complete.items()}
    all_entries = {name: entries for name, (entries, _) in paired.items()}
    others = variants(complete)
    for name, document in sorted(complete.items()):
        entries, used = paired[name]
        reason = absence(code, name, document, editions)
        filled = filled_from_variants(name, complete, entries or [
            (text.code, map_text.fingerprint(text.data), None, 'missing: ' + reason)
            for text in document.shown()], all_entries, others[name])
        if entries is None and all(entry[2] is None for entry in filled):
            missing.append((name, len(document.shown()), reason))
            continue
        entries = filled
        if not used:
            used = [release for other in others[name] for release in paired[other][1]]
        for _, _, translation, note in entries:
            counts['translated' if translation is not None else note.split(':')[0]] += 1
        header = {'Language': code, 'Content-Type': 'text/plain; charset=UTF-8',
                  'X-Map': name, 'X-Origin': '; '.join(dict.fromkeys(
                      edition.label for edition, _ in used)) or 'none'}
        with open(os.path.join(out, name + '.po'), 'wb') as file:
            file.write(map_catalog.write_po(header, [
                (place, 'fnv:%016x' % mark, translation or '', ['#. ' + note] if note else [])
                for place, mark, translation, note in entries]))
    with open(os.path.join(out, 'missing.tsv'), 'w', encoding='utf-8') as file:
        file.write('# The maps of Complete that stay in English: the file, its texts, the reason.\n')
        file.writelines('%s\t%d\t%s\n' % line for line in missing)
    print('%-6s %5d translated, %4d the same, %4d missing in %3d maps; %3d maps with %5d texts missing'
          % (code, counts['translated'], counts['same'], counts['missing'],
             len(complete) - len(missing), len(missing), sum(line[1] for line in missing)))
    for edition in mine:
        for where, problem in edition.unreadable:
            print('       %s: %s cannot be read: %s' % (edition.label, where, problem))
        ours = {where for name, document in complete.items()
                for where, _ in edition.copies(name, document)}
        for copies in edition.maps.values():
            for where, _ in copies:
                if where not in ours:
                    print('       %s: %s is not in Complete' % (edition.label, where))


def main():
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('--english', required=True)
    parser.add_argument('--releases', required=True)
    parser.add_argument('--pack', nargs='*', choices=sorted(releases.MAPS), default=sorted(releases.MAPS))
    parser.add_argument('--out', default=os.path.join(os.path.dirname(os.path.dirname(
        os.path.abspath(__file__))), 'locales', 'maps'))
    args = parser.parse_args()
    complete = {name: map_text.read(copies[0][1]) for name, copies in map_files(args.english).items()}
    needed = dict.fromkeys(releases.ENGLISH_MAPS)
    for code in args.pack:
        needed.update(dict.fromkeys(releases.MAPS[code]))
    editions = {key: Edition(os.path.join(args.releases, releases.MAP_RELEASES[key].folder),
                             releases.MAP_RELEASES[key].label,
                             releases.MAP_RELEASES[key].codepage) for key in needed}
    for code in args.pack:
        write_pack(code, args, complete, editions)


if __name__ == '__main__':
    sys.exit(main())
