"""pack_maps - the texts of the game's maps and campaigns in a language pack.

    locales/maps/fr/*.po   -->   PACK/maps/arrogance.h3m.lang  ...
    the English maps       -->   PACK/coverage.tsv, a line for each text:
                                 arrogance.h3m:event.1.message

The PO files come from tools/release_maps.py. Each English text the player can
see is in the table: translated, the same in the release, or missing with the
reason that the catalogs give. Without locales/maps a pack is made all the
same, and its table says so.
"""
import os

import map_catalog
import map_text

FOLDER = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'locales', 'maps')


def catalogs(folder, code):
    """({file: (origin, {place: (mark, translation, note)})}, {file: reason})"""
    folder = os.path.join(folder, code)
    found, absent = {}, {}
    if not os.path.isdir(folder):
        return found, absent
    for name in sorted(os.listdir(folder)):
        path = os.path.join(folder, name)
        if name.endswith('.po'):
            with open(path, 'rb') as file:
                header, entries = map_catalog.read_po(file.read())
            found[name[:-3]] = header.get('X-Origin', ''), {
                place: (map_catalog.mark_of(mark, 1252), text, notes[0] if notes else '')
                for place, mark, text, notes in entries}
        elif name == 'missing.tsv':
            with open(path, encoding='utf-8') as file:
                for line in file:
                    if not line.startswith('#'):
                        name, _, reason = line.rstrip('\n').split('\t')
                        absent[name] = reason
    return found, absent


def add(out, code, encoding, maps, known, folder=FOLDER):
    """Writes the pack's catalogs. maps: {file: bytes} of the English game.
    known(text) names the letters of a text that the language cannot show.
    Returns the table's lines, [(place, status, English, detail, origin)], and
    the letters of the translations."""
    found, absent = catalogs(folder, code)
    target = os.path.join(out, 'maps')
    os.makedirs(target, exist_ok=True)
    for old in os.listdir(target):
        os.remove(os.path.join(target, old))
    coverage, letters = [], set()
    for name, data in sorted(maps.items()):
        origin, entries = found.get(name, ('', {}))
        reason = absent.get(name) or (
            'no map of this name is in locales/maps/' + code if found else
            'locales/maps/%s is not there' % code)
        catalog = map_catalog.Catalog('en', 1252)
        texts = catalog.languages[code] = {}
        document = map_text.read(data)
        for text in document.shown():
            mark, translation, note = entries.get(text.code, (None, '', reason))
            status, _, detail = note.partition(': ')
            if mark is None:
                status, detail = 'missing', note
            elif mark != map_text.fingerprint(text.data):
                status, detail = 'missing', 'the catalog is for another English text'
            elif translation and known(translation):
                status, detail = 'missing', 'the language cannot show ' + known(translation)
            elif translation:
                status, detail = 'translated', note
                texts[text.code] = mark, translation
                letters.update(translation)
            elif status == 'same':
                # Where two places have one English text, the game must know
                # that the release left it in this one.
                same = map_catalog.decode(text.data, 1252)
                if not known(same):
                    texts[text.code] = mark, same
            coverage.append(('%s:%s' % (name, text.code), status, map_text.seen(text.data),
                             detail, origin))
        if texts:
            with open(os.path.join(target, name + '.lang'), 'wb') as file:
                file.write(catalog.write(document))
    return coverage, letters
