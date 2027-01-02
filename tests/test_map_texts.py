"""Tests of the readers and catalogs of map texts (docs/localization.md).

    test_map_texts.py [GAME]

With the folder of an installed game it also reads every map and campaign
there."""
import contextlib
import io
import os
import pathlib
import re
import sys
import tempfile
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
sys.path[:0] = [str(ROOT / 'tools'), str(ROOT / 'tests')]

import map_catalog
import map_text
import map_texts
import release_maps
from language_pack import map_files
from synthetic_map import AB, ROE, SOD, CampaignWriter, MapWriter, member

GAME = None


def texts(document):
    return {code: text.data for code, text in document.texts.items()}


class Codes(unittest.TestCase):
    """Every text of a map has the code that its place says."""

    def test_every_field(self):
        for version in (ROE, AB, SOD):
            written = MapWriter(version)
            for data in (written.out, member(written.out)):
                document = map_text.read(data)
                self.assertEqual(texts(document), written.codes, version)
                self.assertEqual(document.extra, b'')

    def test_campaigns(self):
        for version in (1, 4, 5, 6):
            written = CampaignWriter(version)
            self.assertEqual(texts(map_text.read(written.file_data)), written.codes, version)

    def test_a_field_without_a_code_is_an_error(self):
        # A string where the reader knows of none, before and after each text.
        plain = MapWriter().out
        document = map_text.read(plain)
        text = b'\x0b\0\0\0Forgotten!!'
        for known in document.texts.values():
            for at in (known.start, known.start + 4 + len(known.data)):
                try:
                    changed = map_text.read(plain[:at] + text + plain[at:])
                except map_text.Unreadable:
                    continue
                self.assertTrue(changed.extra, (known.code, at))

    def test_the_only_way_to_read_a_string_takes_a_code(self):
        source = (ROOT / 'tools/map_text.py').read_text(encoding='utf-8')
        # One place reads a length and takes that many bytes.
        self.assertEqual(re.findall(r'take\(length\)|take\(self\.number', source), ['take(length)'])
        with self.assertRaises(TypeError):
            map_text.Reader(b'', None).text()

    def test_unrelated_changes_keep_the_codes(self):
        before, after = MapWriter(), MapWriter(gold=2000, words={'map.name': 'Longer than before'})
        self.assertEqual(set(before.codes), set(after.codes))
        changed = [name for name, part in map_text.read(before.out).parts.items()
                   if part != map_text.read(after.out).parts[name]]
        self.assertEqual(changed, ['object.1.2.0.54'])

    def test_damaged_files(self):
        plain = MapWriter().out
        for data in (b'', b'ab', b'\x1f\x8b\x08', plain[:200], b'\x07\0\0\0' + plain[4:],
                     member(plain)[:-20]):
            with self.assertRaises(map_text.Unreadable):
                document = map_text.read(data)
                if document.texts:
                    raise map_text.Unreadable('only part of it')

    def test_fingerprint(self):
        # The values that src/Game/maptext.cpp must find too.
        self.assertEqual(map_text.fingerprint(b''), 0xcbf29ce484222325)
        self.assertEqual(map_text.fingerprint(b'a'), 0xaf63dc4c8601ec8c)
        self.assertEqual(map_text.fingerprint(b'foobar'), 0x85944171f73967e8)
        self.assertEqual(map_text.fingerprint(b'foobar\0left over'), 0x85944171f73967e8)


class Catalogs(unittest.TestCase):
    def catalog(self):
        catalog = map_catalog.Catalog('en', 1252)
        catalog.languages['fr'] = {'map.name': (1, 'Tab\there, a line\nand a \\ sign'),
                                   'event.1.message': (0xfedcba9876543210, 'D\xe9j\xe0 vu')}
        catalog.languages['ru'] = {'map.name': (1, '\u041a\u0430\u0440\u0442\u0430')}
        return catalog

    def test_text_form(self):
        catalog = self.catalog()
        data = catalog.write()
        self.assertEqual(map_catalog.read(data), catalog)
        self.assertEqual(map_catalog.read(b'\xef\xbb\xbf' + data.replace(b'\n', b'\r\n')), catalog)

    def test_western_marks_in_a_chinese_text(self):
        angels = '\u5929\u4f7f'
        self.assertEqual(map_catalog.decode(b'\x93' + angels.encode('cp936') + b'\x94', 936),
                         '\u201c' + angels + '\u201d')
        self.assertEqual(map_catalog.decode((angels + ' A{b}').encode('cp950'), 950), angels + ' A{b}')
        with self.assertRaises(UnicodeDecodeError):
            map_catalog.decode(b'\xcc', 936)

    def test_what_cannot_be_read_is_an_error(self):
        good = self.catalog().write()
        for bad in (b'', good.replace(b'TEXTS 2', b'TEXTS 1'), good.replace(b'map\ten', b'maps\ten'),
                    good.replace(b'\\\\', b'\\x'), good + b'map.name\t1\tshort mark\n',
                    good + b'map.name\t0000000000000001\t0000000000000001\ttwice\n', good + b'\xff\n',
                    b'HOMM3 MAP TEXTS 2\nmap.name\t0000000000000001\t0000000000000001\tno language\n'):
            with self.assertRaises(map_catalog.Damaged, msg=bad[:60]):
                map_catalog.read(bad)

    def test_in_a_map(self):
        catalog = self.catalog()
        for version in (ROE, AB, SOD):
            plain = MapWriter(version).out
            for data in (plain, member(plain)):
                self.assertIsNone(map_catalog.in_file(data))
                held = map_catalog.with_catalog(data, catalog)
                self.assertEqual(map_catalog.in_file(held), catalog)
                self.assertTrue(map_text.inflated(held)[0].startswith(plain))
                self.assertEqual(texts(map_text.read(held)), texts(map_text.read(data)))
                # Another one takes the first one's place.
                self.assertEqual(map_catalog.with_catalog(held, catalog), held)
                bare = map_catalog.with_catalog(held, None)
                self.assertEqual(map_text.inflated(bare)[0], plain)

    def test_in_a_campaign(self):
        catalog = self.catalog()
        for version in (1, 6):
            data = CampaignWriter(version).file_data
            held = map_catalog.with_catalog(data, catalog)
            self.assertTrue(held.startswith(data))
            self.assertEqual(map_catalog.in_file(held), catalog)
            self.assertEqual(texts(map_text.read(held)), texts(map_text.read(data)))
            self.assertEqual(map_catalog.with_catalog(held, None), data)

    def test_a_damaged_section_is_reported(self):
        plain = map_text.inflated(map_catalog.with_catalog(MapWriter().out, self.catalog()))[0]
        for bad in (plain.replace(b'Tab', b'Tub'), plain[:-9] + b'\x09' + plain[-8:],
                    plain[:-20] + b'\xff\xff\xff\x00' + plain[-16:], plain + b'unknown'):
            with self.assertRaises(map_catalog.Damaged):
                map_catalog.in_file(member(bad))

    def test_po(self):
        entries = [('map.name', 'A "name"\nof two lines', 'Un \\ nom\t.', ['note']),
                   ('event.1.message', 'fnv:00000000000000ff', '', [])]
        header, read = map_catalog.read_po(map_catalog.write_po({'Language': 'fr'}, entries))
        self.assertEqual(header, {'Language': 'fr'})
        self.assertEqual(read, entries)
        self.assertEqual(map_catalog.mark_of('fnv:00000000000000ff', 1252), 255)
        self.assertEqual(map_catalog.mark_of('a', 1252), 0xaf63dc4c8601ec8c)
        fuzzy = b'#, fuzzy\nmsgctxt "a"\nmsgid "b"\nmsgstr "c"\n\nmsgctxt "d"\nmsgid "e"\nmsgstr "f"\n'
        self.assertEqual(map_catalog.read_po(fuzzy)[1], [('d', 'e', 'f', [])])


RUSSIAN = {'map.name': '\u041a\u0430\u0440\u0442\u0430',
           'event.1.message': '\u042f, \u0442\u044b\n\u0438 \u043e\u043d',
           'object.0.2.0.sign.text': '\u0417\u043d\u0430\u043a'}


class AuthorsTool(unittest.TestCase):
    """extract, translate, insert and merge, on a small map."""

    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.folder = pathlib.Path(folder.name)
        self.map = self.folder / 'Small.h3m'
        self.map.write_bytes(member(MapWriter().out))
        self.before = map_text.inflated(self.map.read_bytes())[0]

    def run_tool(self, *arguments, fails=False):
        out = io.StringIO()
        with contextlib.redirect_stdout(out):
            result = map_texts.main([str(argument) for argument in arguments])
        self.assertEqual(result, int(fails), out.getvalue())
        return out.getvalue()

    def translated(self, path, translations):
        header, entries = map_catalog.read_po(path.read_bytes())
        path.write_bytes(map_catalog.write_po(header, [
            (code, original, translations.get(code, translation), [])
            for code, original, translation, _ in entries]))

    def test_round_trip(self):
        self.run_tool('extract', self.map, '--to', 'fr')
        po = self.folder / 'Small.fr.po'
        entries = map_catalog.read_po(po.read_bytes())[1]
        shown = {code for code, text in map_text.read(self.before).texts.items()
                 if text.reader == map_text.PLAYER}
        self.assertEqual({code for code, _, _, _ in entries}, shown)
        french = {code: 'Fran\xe7ais %d' % n for n, code in enumerate(sorted(shown))}
        self.translated(po, french)
        self.run_tool('insert', self.map, po)
        catalog = map_catalog.in_file(self.map.read_bytes())
        self.assertEqual({code: text for code, (_, text) in catalog.languages['fr'].items()}, french)
        self.assertTrue(map_text.inflated(self.map.read_bytes())[0].startswith(self.before))
        # A second language joins the first, and extract finds both.
        self.run_tool('extract', self.map, '--to', 'de')
        self.translated(self.folder / 'Small.de.po', {'map.name': 'Gro\xdf'})
        self.run_tool('insert', self.map, self.folder / 'Small.de.po')
        self.assertIn('fr', self.run_tool('show', self.map))
        po.unlink()
        self.run_tool('extract', self.map, '--to', 'fr')
        self.assertEqual({code: text for code, _, text, _ in map_catalog.read_po(po.read_bytes())[1]}, french)
        self.run_tool('remove', self.map)
        self.assertEqual(map_text.inflated(self.map.read_bytes())[0], self.before)

    def test_beside_the_map(self):
        self.run_tool('extract', self.map, '--to', 'fr')
        self.translated(self.folder / 'Small.fr.po', {'rumour.2': 'Une rumeur'})
        self.run_tool('insert', self.map, self.folder / 'Small.fr.po', '--beside')
        catalog = map_catalog.read((self.folder / 'Small.lang').read_bytes())
        self.assertEqual(catalog.languages['fr']['rumour.2'][1], 'Une rumeur')
        self.assertIsNone(map_catalog.in_file(self.map.read_bytes()))

    def test_a_changed_original_drops_its_translation(self):
        self.run_tool('extract', self.map, '--to', 'fr')
        po = self.folder / 'Small.fr.po'
        self.translated(po, {'map.name': 'Un', 'rumour.1': 'Deux'})
        self.run_tool('insert', self.map, po, '--beside')
        self.map.write_bytes(member(MapWriter(words={'rumour.1': 'Another rumour'}).out))
        self.assertIn('rumour.1', self.run_tool('show', self.map))
        self.assertIn('another text', self.run_tool('check', self.map, po, fails=True))
        self.assertIn('not used: rumour.1', self.run_tool('extract', self.map, '--to', 'fr'))
        self.assertEqual({code: text for code, _, text, _ in map_catalog.read_po(po.read_bytes())[1]
                          if text}, {'map.name': 'Un'})

    def test_merge_from_a_localized_copy(self):
        copy = self.folder / 'Russian.h3m'
        for gold, expected in ((1000, set(RUSSIAN)), (2000, set(RUSSIAN))):
            words = dict(RUSSIAN, **{'object.1.2.0.monster.message': '\u0412\u0440\u0430\u0433'})
            copy.write_bytes(member(MapWriter(words=words, codepage='cp1251', gold=gold).out))
            self.run_tool('merge', self.map, copy, '--to', 'ru')
            entries = map_catalog.read_po((self.folder / 'Small.ru.po').read_bytes())[1]
            found = {code: text for code, _, text, _ in entries if text}
            # The monster holds other gold in the second copy, so its message
            # is not proved to be this one's.
            if gold == 1000:
                expected.add('object.1.2.0.monster.message')
            self.assertEqual(set(found), expected)
            self.assertEqual(found['event.1.message'], RUSSIAN['event.1.message'])
        self.run_tool('insert', self.map, self.folder / 'Small.ru.po')

    def test_merge_utf8_without_a_release_codepage(self):
        copy = self.folder / 'Japanese.h3m'
        title = 'Łódź 世界 😃'
        copy.write_bytes(member(MapWriter(words={'map.name': title}, codepage='utf-8').out))
        self.run_tool('merge', self.map, copy, '--to', 'ja')
        _, entries = map_catalog.read_po((self.folder / 'Small.ja.po').read_bytes())
        self.assertIn(('map.name', title), [(code, text) for code, _, text, _ in entries])

    def test_what_check_finds(self):
        self.run_tool('extract', self.map, '--to', 'fr')
        po = self.folder / 'Small.fr.po'
        for code, text, problem in (
                ('map.name', 'Un {nom', 'braces'), ('map.name', 'Un %s', 'conversions'),
                ('hero.7.name', 'Bien trop long', 'at most 12'),
                ('no.such.text', 'Rien', 'no such text')):
            self.run_tool('extract', self.map, '--to', 'fr')
            self.translated(po, {code: text})
            if code == 'no.such.text':
                po.write_bytes(po.read_bytes() + map_catalog.write_po({}, [(code, 'x', text, [])])
                               .split(b'\n\n', 1)[1])
            self.assertIn(problem, self.run_tool('check', self.map, po, fails=True))
            self.assertIn('nothing was written', self.run_tool('insert', self.map, po, fails=True))
            po.unlink()

    def test_explicit_codepage_applies_to_bytes_that_also_form_utf8(self):
        title = '魔'
        data = member(MapWriter(words={'map.name': title}, codepage='cp936').out)
        self.map.write_bytes(data)
        self.assertEqual(map_texts.Map(self.map).originals['map.name'], 'ħ')
        self.assertEqual(map_texts.Map(self.map, codepage=936).originals['map.name'], title)
        self.map.write_bytes(map_catalog.with_catalog(data, map_catalog.Catalog('zh', 936)))
        self.assertEqual(map_texts.Map(self.map).originals['map.name'], title)

    def test_catalog_matches_the_original_on_disk_and_in_a_utf8_save(self):
        title = '魔'
        raw = map_text.fingerprint(title.encode('cp936'))
        converted = map_text.fingerprint(title.encode())
        data = member(MapWriter(words={'map.name': title}, codepage='cp936').out)
        catalog = map_catalog.Catalog('zh', 936)
        catalog.languages['en'] = {'map.name': (raw, 'Magic')}
        held = map_catalog.in_file(map_catalog.with_catalog(data, catalog))
        self.assertEqual(held.languages['en']['map.name'], (raw, 'Magic'))
        self.assertEqual(held.utf8_marks, {('map.name', raw): converted})
        self.assertEqual(map_catalog.read(held.write()), held)

    def test_hero_mark_uses_the_same_scalar_limit_as_the_game(self):
        for encoding, page in (('utf-8', 65001), ('cp1251', 1251)):
            with self.subTest(page=page):
                name = 'Александровна'
                raw = map_text.fingerprint(name.encode(encoding))
                words = {'hero.7.name': name, 'map.name': name}
                data = member(MapWriter(words=words, codepage=encoding).out)
                catalog = map_catalog.Catalog('ru', page)
                catalog.languages['en'] = {code: (raw, 'Alex') for code in words}
                held = map_catalog.in_file(map_catalog.with_catalog(data, catalog))
                self.assertEqual(held.utf8_marks['hero.7.name', raw], map_text.fingerprint(name[:12].encode()))
                self.assertEqual(held.utf8_marks.get(('map.name', raw), raw), map_text.fingerprint(name.encode()))
                self.assertEqual(map_catalog.read(held.write()), held)

    def test_utf8_map_and_translation_with_mixed_scripts(self):
        title = 'Łódź 世界 😃'
        words = {'map.name': title}
        self.map.write_bytes(member(MapWriter(words=words, codepage='utf-8').out))
        self.run_tool('extract', self.map, '--to', 'fr')
        po = self.folder / 'Small.fr.po'
        header, entries = map_catalog.read_po(po.read_bytes())
        self.assertEqual(header['X-Map-Codepage'], '65001')
        self.assertEqual(dict((code, text) for code, text, _, _ in entries)['map.name'], title)
        translated = 'Île Ж 🏰'
        self.translated(po, {'map.name': translated})
        self.run_tool('insert', self.map, po)
        catalog = map_catalog.in_file(self.map.read_bytes())
        self.assertEqual(catalog.languages['fr']['map.name'], (map_text.fingerprint(title.encode()), translated))

    def test_a_map_in_another_language(self):
        data = member(MapWriter(words=RUSSIAN, codepage='cp1251').out)
        self.map.write_bytes(data)
        self.run_tool('extract', self.map, '--to', 'en', '--language', 'ru')
        po = self.folder / 'Small.en.po'
        entries = {code: original for code, original, _, _ in map_catalog.read_po(po.read_bytes())[1]}
        self.assertEqual(entries['map.name'], RUSSIAN['map.name'])
        self.translated(po, {'map.name': 'A map'})
        self.run_tool('insert', self.map, po, '--language', 'ru')
        catalog = map_catalog.in_file(self.map.read_bytes())
        self.assertEqual((catalog.language, catalog.codepage), ('ru', 1251))

    def test_every_code_has_a_note(self):
        for code in (*MapWriter().codes, *CampaignWriter().codes):
            self.assertTrue(map_texts.note_of(code), code)


class Pairing(unittest.TestCase):
    """What release_maps.py takes for proved."""

    def pair(self, theirs, english=None):
        def edition(document):
            made = release_maps.Edition.__new__(release_maps.Edition)
            made.label, made.codepage, made.tables = 'a release', 1251, {}
            made.maps, made.shapes = {'small.h3m': [('Small.h3m', document)]}, {}
            return made
        complete = map_text.read(MapWriter().out)
        entries, _ = release_maps.pair('small.h3m', complete, [edition(theirs)],
                                       [edition(english)] if english else [])
        return {code: (text, note) for code, _, text, note in entries}

    def test_the_same_map(self):
        words = dict(RUSSIAN)
        found = self.pair(map_text.read(MapWriter(words=words, codepage='cp1251').out))
        for code, text in words.items():
            self.assertEqual(found[code], (text, None))
        self.assertEqual(found['rumour.1'], (None, 'same: the release has the same text'))

    def test_a_changed_object_is_not_paired(self):
        code = 'object.1.2.0.monster.message'
        words = dict(RUSSIAN, **{code: '\u0412\u0440\u0430\u0433'})
        document = map_text.read(MapWriter(words=words, codepage='cp1251', gold=2000).out)
        found = self.pair(document)
        self.assertIsNone(found[code][0])
        self.assertIn('another map here', found[code][1])
        self.assertEqual(found['map.name'], (RUSSIAN['map.name'], None))
        # The English edition the release was made from proves it, if its
        # text there is the one of Complete.
        found = self.pair(document, map_text.read(MapWriter(gold=2000).out))
        self.assertEqual(found[code], (words[code], None))
        found = self.pair(document, map_text.read(MapWriter(
            gold=2000, words={code: 'Quite another text'}).out))
        self.assertIsNone(found[code][0])


class InstalledGame(unittest.TestCase):
    """What the reader says of the game's own files."""

    def files(self):
        if GAME is None:
            self.skipTest('no installed game is named')
        for copies in map_files(str(GAME)).values():
            yield from copies

    def test_every_file_is_read_to_its_end(self):
        count = 0
        for name, data in self.files():
            with self.subTest(name):
                document = map_text.read(data)
                self.assertEqual(document.extra.strip(b'\0'), b'')
                count += len(document.texts)
                # No text is left in the parts. The names of images and of a
                # campaign's maps are, as the texts that are no texts.
                for part, rest in document.parts.items():
                    if part.split('.')[-1] == 'templates' or part.startswith('scenario') and '.' \
                            not in part[9:]:
                        continue
                    words = re.search(rb'[A-Za-z][a-z]{3,} [a-z]{2,}', rest)
                    self.assertIsNone(words, part)
        self.assertGreater(count, 10000)


if __name__ == '__main__':
    if len(sys.argv) > 1 and os.path.isdir(sys.argv[1]):
        GAME = pathlib.Path(sys.argv.pop(1))
    elif len(sys.argv) > 1 and not sys.argv[1]:
        del sys.argv[1]
    unittest.main()
