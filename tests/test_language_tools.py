#!/usr/bin/env python3
"""The tools of the languages catch what they are for, on small cases
without game data. After the Heroes II port's test_validate_catalog.py."""
import functools
import itertools
import os
import struct
import sys
import tempfile
import unittest

sys.dont_write_bytecode = True
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'tools'))
import numpy

import button_layers
import button_plates
import character_set
import check_messages
import fonts
import language_pack
import pictures
import validate_pack


class Sources(unittest.TestCase):
    def literals(self, text):
        with tempfile.NamedTemporaryFile('w', suffix='.cpp', delete=False) as file:
            file.write(text)
        try:
            return [value for _, _, value in check_messages.literals(file.name)]
        finally:
            os.unlink(file.name)

    def test_comments_includes_and_debug_code_do_not_count(self):
        self.assertEqual(self.literals('#include "a.h"\n// "no"\n/* "no" */\n#ifdef _DEBUG\n'
                                       'f("no");\n#else\nf("yes");\n#endif\ng("a" /**/ "b");\n'),
                         ['yes', 'ab'])

    def test_what_is_text(self):
        self.assertTrue(check_messages.is_text(' underground'))
        self.assertFalse(check_messages.is_text('%s, %d'))
        self.assertFalse(check_messages.is_text('smalfont.fnt'))

    def test_escapes(self):
        self.assertEqual(check_messages.unescape('a\\n\\xae\\"'), 'a\n\xae"')

    def test_what_takes_a_code(self):
        for before in ('x = Tr(', 'MessageOf(language, ', 'if (!IsMessage(name, '):
            self.assertTrue(check_messages.TAKES_CODE.search(before), before)
        for before in ('Show(', 'IsMessage(', 'NotTr('):
            self.assertFalse(check_messages.TAKES_CODE.search(before), before)

    def test_registry_has_each_code_once(self):
        codes = [code for code, _ in check_messages.registry()]
        self.assertEqual(len(codes), len(set(codes)))


class Formats(unittest.TestCase):
    def test_same_order_is_left_alone(self):
        self.assertEqual(language_pack.fitted('x.txt:1', b'%s %d', b'%s: %d'), b'%s: %d')

    def test_another_order_is_numbered_where_the_game_can(self):
        self.assertEqual(language_pack.fitted('genrltxt.txt:343', b'Level %d %s', b'%s %d lvl'),
                         b'%2$s %1$d lvl')
        self.assertIsNone(language_pack.fitted('x.txt:1', b'Level %d %s', b'%s %d lvl'))

    def test_more_than_the_game_passes_is_refused(self):
        self.assertIsNone(language_pack.fitted('genrltxt.txt:343', b'Level %d %s', b'%s %s %d'))
        self.assertIsNone(language_pack.fitted('x.txt:1', b'no arguments', b'%s'))


class Characters(unittest.TestCase):
    def test_big5_order(self):
        self.assertIsNone(character_set.big5_index(0xa140))
        self.assertEqual(character_set.big5_index(0xa141), 0)
        # The gap after A3 BF.
        self.assertIsNone(character_set.big5_index(0xa3c0))
        self.assertEqual(character_set.big5_index(0xa440),
                         character_set.big5_index(0xa3bf) + 1)
        self.assertEqual(character_set.big5_index(0xf9fe), 13908)

    def test_gb2312_order(self):
        self.assertEqual(character_set.gb_index(0xa1a1), 0)
        self.assertEqual(character_set.gb_index(0xb0a1), 15 * 94)
        self.assertIsNone(character_set.gb_index(0x8140))


class FromSeveralReleases(unittest.TestCase):
    """A text comes from the first release that translates the same English."""

    class Release:
        def __init__(self, localized, english=None):
            self.localized = localized
            self.english = [english] if english else []

        def read(self, key):
            return self.localized

    def setUp(self):
        self.read_member = language_pack.read_member
        language_pack.read_member = lambda members, key: members

    def tearDown(self):
        language_pack.read_member = self.read_member

    def merged(self, key, complete, *releases):
        data, chosen = language_pack.merge_text(
            key, complete, [language_pack.text_of(key, complete, source) for source in releases])
        return data, {place: found[0] for place, found in chosen.items()}

    def test_the_first_that_has_it_and_the_others_for_the_rest(self):
        complete = b'one dog\r\ntwo cats\r\nthree birds\r\n'
        first = self.Release(b'ein Hund\r\ntwo cats\r\nthree birds\r\n')
        second = self.Release(b'EIN HUND\r\nzwei Katzen\r\nthree birds\r\n')
        data, status = self.merged('genrltxt.txt', complete, first, second)
        self.assertEqual(data, b'ein Hund\r\nzwei Katzen\r\nthree birds\r\n')
        self.assertEqual(status, {(0, None): 'translated', (1, None): 'translated',
                                  (2, None): 'same'})

    def test_rows_that_moved_are_found_by_their_english_text(self):
        complete = b'a new line\r\ngrey horse\r\nblack armor\r\n'
        older = self.Release(b'caballo gris\r\narmadura negra\r\n', b'grey horse\r\nblack armour\r\n')
        data, status = self.merged('genrltxt.txt', complete, older)
        self.assertEqual(data, b'a new line\r\ncaballo gris\r\narmadura negra\r\n')
        self.assertEqual(status[0, None], 'missing')

    def test_another_english_text_is_not_a_translation(self):
        complete = b'costs 5 gold\r\nyour hero wins\r\n'
        older = self.Release(b'cuesta 3 de oro\r\nel dragon pierde\r\n',
                             b'costs 3 gold\r\nthe dragon loses\r\n')
        data, status = self.merged('genrltxt.txt', complete, older)
        self.assertEqual(data, complete)
        self.assertEqual(set(status.values()), {'missing'})

    def test_pack_combines_release_and_english_cells_in_utf8(self):
        text = language_pack.Text()
        text.found[(0, 0)] = ('translated', 'Остров'.encode('cp1251'), '')
        data, _ = language_pack.merge_text(
            'crtraits.txt', b'Island\tCaf\xe9\r\n', [text], 1251)
        self.assertEqual(data, 'Остров\tCafé\r\n'.encode())

    def test_utf8_catalog_preserves_mixed_text(self):
        with tempfile.TemporaryDirectory() as folder:
            text = 'Grün Мир 中文 🍎'.encode()
            message = language_pack.Message('player.default_name', b'Player', 'translated', text)
            language_pack.write_catalog(folder, [message], 'test', 'test')
            catalog = validate_pack.read_catalog(os.path.join(folder, 'messages.mo'))
            self.assertEqual(catalog['player.default_name'], (b'Player', text))

    def test_spelling_is_not_another_text(self):
        self.assertTrue(language_pack.alike(b'a fine artefact', b'a fine artifact'))
        self.assertFalse(language_pack.alike(b'adds 2 to attack', b'adds 3 to attack'))
        self.assertFalse(language_pack.alike(b'%s attacks', b'the wolf attacks'))

    def test_pictures_of_a_window_go_together(self):
        groups = language_pack.together(
            ['a.def', 'b.def', 'c.def'], {'a.def': ['x.cpp'], 'b.def': ['x.cpp', 'y.cpp'],
                                          'c.def': ['z.cpp']})
        self.assertEqual(sorted(sorted(keys) for _, keys in groups), [['a.def', 'b.def'], ['c.def']])


def made_font(height, letters, step=4, below=0):
    """A .fnt whose `letters` (codes) are solid blocks of step - 1 pixels, with
    `below` empty rows under them, and whose other codes are empty."""
    spaces, offsets, pixels = b'', b'', b''
    for code in range(256):
        spaces += struct.pack('<3i', 0, step - 1 if code in letters else 0, 1)
        offsets += struct.pack('<I', len(pixels))
        if code in letters:
            pixels += b'\xff' * ((step - 1) * (height - below)) + bytes((step - 1) * below)
    return bytes(5) + bytes([height]) + bytes(26) + spaces + offsets + pixels


class Fonts(unittest.TestCase):
    ASCII = set(range(0x21, 0x7f))

    def test_the_games_own_font_stays_while_it_has_the_letters(self):
        own = fonts.Font(made_font(20, self.ASCII | {0xe9}), 1252)
        other = fonts.Font(made_font(15, self.ASCII | {0xe9, 0xe8}), 1252)
        self.assertEqual(fonts.closest(own, [('release', other)], '\xe9')[0], None)
        self.assertEqual(fonts.closest(own, [('release', other)], '\xe8')[:2], ('release', other))

    def test_the_font_most_like_the_games_own_replaces_it(self):
        own = fonts.Font(made_font(20, self.ASCII), 1252)
        small, near = (fonts.Font(made_font(height, self.ASCII | {0xe9}), 1252) for height in (12, 19))
        self.assertEqual(fonts.closest(own, [('small', small), ('near', near)], '\xe9')[0], 'near')

    def test_a_smaller_font_is_lower_and_whole(self):
        own, small, lame = (fonts.Font(made_font(height, letters), 1252) for height, letters in
                            ((20, self.ASCII | {0xe9}), (15, self.ASCII | {0xe9}), (12, self.ASCII)))
        self.assertEqual(fonts.smaller(own, [('own', own), ('lame', lame), ('small', small)], '\xe9'),
                         ('small', small))
        self.assertIsNone(fonts.smaller(small, [('own', own)], '\xe9'))

    def face(self, below=0):
        class Bytes:
            def split(self, text):
                return [(bytes([c]), True) for c in text]
        return validate_pack.Face(made_font(10, self.ASCII, 5, below), Bytes())

    def test_a_field_holds_what_wraps_into_it(self):
        def holds(text, field):
            return validate_pack.holds(self.face(), text, field)
        self.assertTrue(holds(b'{abcd} efgh', (45, 10)))
        self.assertFalse(holds(b'abcd efgh', (40, 10)))
        self.assertTrue(holds(b'abcd efgh', (40, 20)))
        self.assertFalse(holds(b'abcd', (40, 8)))
        # A word is not split.
        self.assertFalse(holds(b'abcdefghi', (40, 30)))

    def test_a_text_that_is_too_high_gets_closer_lines(self):
        def way(text, field):
            return validate_pack.way_to_hold([('own', self.face(below=2))], text, field, 'cp1252')
        self.assertEqual(way(b'abcd efgh', (39, 20)), 'in own')
        # Two lines nine rows apart, the second with eight rows of ink.
        self.assertEqual(way(b'abcd efgh', (39, 17)), 'in own, set tighter')
        self.assertIsNone(way(b'abcd efgh', (39, 14)))
        # A blank line before the text goes first.
        self.assertEqual(way(b'\nabcd efgh', (39, 20)), 'in own, without a blank line before it')

    def test_the_faces_of_a_text_come_one_after_the_other(self):
        heights = {'bigfont.fnt': 24, 'bigfont2.fnt': 15, 'medfont.fnt': 20, 'medfont2.fnt': 15,
                   'smalfont.fnt': 16, 'smalfont2.fnt': 14, 'tiny.fnt': 11}
        own = {'bigfont.fnt': 'bigfont2.fnt', 'medfont.fnt': 'medfont2.fnt',
               'smalfont.fnt': 'smalfont2.fnt'}
        self.assertEqual(language_pack.next_faces(own, heights),
                         {'bigfont2.fnt': 'smalfont2.fnt', 'medfont2.fnt': 'smalfont2.fnt',
                          'smalfont2.fnt': 'tiny.fnt'})
        self.assertEqual(language_pack.next_faces({}, {'medfont.fnt': 18, 'smalfont.fnt': 16,
                                                       'tiny.fnt': 12}),
                         {'medfont.fnt': 'smalfont.fnt', 'smalfont.fnt': 'tiny.fnt'})

    def test_a_word_that_is_too_wide_is_divided(self):
        def way(word, wide):
            return validate_pack.way_to_hold([('own', self.face())], word.encode('cp1252'),
                                             (wide, 30), 'cp1252')
        self.assertEqual(way('Donnervogel', 40), 'in own, divided: Donner- vogel')
        self.assertEqual(way('Ur-Behemoth', 45), 'in own, divided: Ur- Behemoth')
        self.assertIsNone(way('Donnervogelnest', 25))

    def test_a_word_is_divided_between_syllables(self):
        def parts(word):
            return '-'.join(word[i:j] for i, j in itertools.pairwise(
                [0] + [i for i in range(2, len(word) - 1) if validate_pack.may_divide(word, i)]
                + [len(word)]))
        self.assertEqual(parts('Knochendrache'), 'Kno-chen-dra-che')
        self.assertEqual(parts('Meisterdschinn'), 'Meis-ter-dschinn')
        self.assertEqual(parts('\u044d\u043b\u0435\u043c\u0435\u043d\u0442\u0430\u043b\u043e\u0432'),
                         '\u044d\u043b\u0435-\u043c\u0435\u043d-\u0442\u0430-\u043b\u043e\u0432')

    def test_every_label_of_the_sources_has_its_field(self):
        found = {(code, font, wide, high) for _, wide, high, code, font, _ in validate_pack.fields()}
        self.assertTrue({('genrltxt.txt:441', 'medfont.fnt', 90, 30),
                         ('herospec.txt:2:0', 'smalfont.fnt', 90, 18),
                         ('crtraits.txt:2:0', 'tiny.fnt', 52, 32)} <= found)


class Slips(unittest.TestCase):
    def test_a_slip_takes_the_words_of_the_right_place(self):
        class Release:
            def read(self, name):
                return {'right.txt': b'one\r\ntwo\tthree\r\n'}.get(name)

        class Text:
            def __init__(self, status):
                self.found = {(4, None): (status, b'thr ee', None)}
        texts = [Text('translated'), Text('same')]
        language_pack.mend('wrong.txt', texts, [Release(), Release()],
                           {('wrong.txt', 4, None): ('right.txt', 1, 1, 'a space')})
        self.assertEqual(texts[0].found[4, None][:2], ('translated', b'three'))
        self.assertEqual(texts[1].found[4, None][:2], ('same', b'thr ee'))

    def test_the_list_of_slips_is_read(self):
        self.assertIn(('genrltxt.txt', 441, None), language_pack.slips('de'))
        self.assertEqual(language_pack.slips('fr'), {})


class Pictures(unittest.TestCase):
    def test_a_written_sprite_reads_back(self):
        rows = bytes([0, 0, 0, 0, 8, 255, 255, 255, 9, 9])
        data = pictures.write_sprite(0x47, bytes(range(256)) * 3,
                                     [('a.pcx', 5, 2, rows), ('b.pcx', 5, 2, rows)])
        self.assertEqual(pictures.sprite_frames(data),
                         (0x47, bytes(range(256)) * 3,
                          [(0, 'a.pcx', 5, 2, rows), (0, 'b.pcx', 5, 2, rows)]))

    def test_only_special_colors_are_written_as_runs(self):
        # The game draws no other kind of run in a button.
        self.assertEqual(pictures.packed_row(bytes([0, 0, 0, 9, 9, 9, 9, 200, 1])),
                         bytes([0, 2, 0xff, 4, 9, 9, 9, 9, 200, 1, 0]))

    def test_a_written_bitmap_reads_back(self):
        colors = bytes(range(18))
        self.assertEqual(pictures.bitmap_pixels(pictures.write_bitmap(3, 2, colors)),
                         [(3, 2, colors)])


class FlatPlates(unittest.TestCase):
    """The plates that cover the old words of a picture."""

    def leather(self):
        noise = numpy.random.RandomState(3).randint(-9, 10, (40, 100))
        return numpy.stack([70 + noise, 40 + noise, 20 + noise], 2).astype(float)

    def test_a_plate_without_texture_is_found(self):
        english, mine = self.leather(), self.leather()
        mine[10:30, 30:60] = 66, 38, 19
        (x, y, width, height), = button_layers.flat_patches(mine, english)
        self.assertLess(abs(x - 30) + abs(y - 10) + abs(width - 30) + abs(height - 20), 8)

    def test_a_large_letter_is_not_a_plate(self):
        english, mine = self.leather(), self.leather()
        mine[10:30, 30:60] = 230, 200, 90
        self.assertEqual(button_layers.flat_patches(mine, english), [])

    def test_the_panel_itself_is_not_a_plate(self):
        self.assertEqual(button_layers.flat_patches(self.leather(), self.leather()), [])


class ManySets(button_plates.Sets):
    """One icon, a banded disc with its shadow, under four words, each on a
    title of its own; drawn by the laws of the English buttons."""
    KEY = 'mmenung.def'
    SIZE = 120, 90
    #        left, right, top, bottom of the strokes of each word
    WORDS = {'en': ((8, 38, 40, 52), (70, 112, 40, 52)), 'one': ((30, 50, 30, 60), (62, 74, 30, 60)),
             'two': ((14, 106, 56, 64),), 'three': ((20, 64, 26, 34), (56, 100, 44, 52))}

    def __init__(self):
        self.missing, self._titles = [], {}
        home = button_layers.BUTTONS[self.KEY][0]
        self.places = {self.KEY: {name: button_plates.Place(
            home, 'plate', 'lit', (0, 0), (0, 0), (0, 0), None) for name in self.WORDS}}
        ys, xs = numpy.mgrid[0:600, 0:800].astype(float)
        slopes = {'en': (150, 60, 55), 'one': (40, 110, 160), 'two': (60, 150, 70), 'three': (90, 90, 90)}
        for name, color in slopes.items():
            wave = 25 * numpy.sin(xs / 31 + len(name)) + 20 * numpy.cos(ys / 23)
            self._titles[name] = (numpy.array(color) + wave[..., None]).clip(0, 255).astype(numpy.uint8)

    def drawn(self, name, title):
        """{state: the title with this button}"""
        width, height = self.SIZE
        ys, xs = numpy.mgrid[0:height, 0:width]
        icon = ((xs - 58) ** 2 + ((ys - 44) * 1.3) ** 2 < 34 ** 2).astype(float)
        band = ((xs + 2 * ys) // 9) % 3
        colors = numpy.array([(60, 80, 190), (30, 120, 50), (150, 60, 120)], float)[band]
        word = numpy.zeros(icon.shape)
        for left, right, top, bottom in self.WORDS[name]:
            word[top:bottom, left:right] = 1
        gold = numpy.array((225, 190, 80)) + (ys % 12)[..., None] * numpy.array((2, 3, 5))
        room = ((button_layers.MARGIN,) * 2,) * 2
        icon, word = numpy.pad(icon, room), numpy.pad(word, room)
        colors, gold = (numpy.pad(v, room + ((0, 0),), 'edge') for v in (colors, gold))
        shade, glow = button_layers.shade, button_layers.glow
        x, y = self.places[self.KEY]['en'].place
        x, y = x - button_layers.MARGIN, y - button_layers.MARGIN
        ground = button_layers.cut(title, x, y, icon.shape[1], icon.shape[0])
        found = {}
        for state in 'nph':
            under = ground
            if state == 'h':
                light = glow(1 - (1 - icon) * (1 - word))[..., None]
                under = ground * (1 - light) + 255 * light
            under = under * ((1 - icon) * (1 - shade(icon)))[..., None] + colors * icon[..., None]
            shot = under * ((1 - word) * (1 - shade(word)))[..., None] + gold * word[..., None]
            found[state] = title.copy()
            part = found[state][max(y, 0):y + len(shot), x:x + shot.shape[1]]
            part[:] = shot[max(-y, 0):].clip(0, 255)
        return found

    @functools.lru_cache(None)
    def shots(self, name, key):
        return self.drawn(name, self.title(name))

    def sprite(self, shots, title):
        """The button cut out of its title, as the original ones are."""
        x, y = button_layers.BUTTONS[self.KEY][0]
        more = button_layers.EDGE
        width, height = self.SIZE
        at = max(x - more, 0), max(y - more, 0), width + 2 * more, height + 2 * more
        states = [button_layers.cut(shots[state], *at) for state in 'nph']
        palette, frames = button_layers.paletted(states, button_layers.cut(title, *at),
                                                 numpy.zeros(states[0].shape[:2], bool))
        return pictures.write_sprite(
            0x47, palette.astype(numpy.uint8).tobytes(),
            [('%d' % i, at[2], at[3], frames[i % 3].tobytes()) for i in (0, 1, 0, 2)]), at

    def read(self, name, key):
        width, height = self.SIZE
        return pictures.write_sprite(0x47, bytes(768), [
            ('%d' % i, width, height, bytes(width * height)) for i in range(4)])


class Buttons(unittest.TestCase):
    """The words of a release on the icon that all releases show."""

    @classmethod
    def setUpClass(cls):
        cls.sets = ManySets()
        cls.plates = button_plates.Plates.__new__(button_plates.Plates)
        cls.plates.sets, cls.plates.made = cls.sets, {}
        cls.plates.make(lambda note: None, [ManySets.KEY])
        cls.button = button_layers.Button(cls.plates, ManySets.KEY)
        cls.title = cls.sets.title('en')

    def shown(self, sprite, place):
        palette, frames, _ = button_layers.button_of(sprite)
        found = {}
        for state, number in button_plates.STATES.items():
            found[state] = self.title.copy()
            frame, (x, y) = frames[number], place[:2]
            part = found[state][y:y + len(frame), x:x + frame.shape[1]]
            part[frame != 0] = palette[frame[frame != 0]]
        return found

    def worst(self, sprite, place):
        return {where: one.much for where, one in button_layers.worst_blemishes(
            button_layers.blemishes(self.button, sprite, self.title, place)).items()}

    def test_the_words_of_another_title_come_out_as_if_made_for_this_one(self):
        for name in ('one', 'two', 'three'):
            sprite, place = button_layers.on_title(
                self.plates, (name,), 'en', [ManySets.KEY])[ManySets.KEY]
            shown = self.shown(sprite, place or button_layers.BUTTONS[ManySets.KEY][0])
            for state, right in self.sets.drawn(name, self.title).items():
                off = numpy.abs(shown[state].astype(float) - right).max(2)
                changed = numpy.abs(right.astype(float) - self.title).max(2) > 3
                self.assertLess(off[changed].mean(), 8, (name, state))
                self.assertLess(numpy.percentile(off[changed], 99), 60, (name, state))

    def test_a_title_may_differ_where_no_button_lies(self):
        def reader(title):
            height, width = title.shape[:2]
            data = pictures.write_bitmap(width, height, title.astype(numpy.uint8).tobytes())
            return lambda key: data if key == button_layers.TITLE else self.sets.read('en', key)

        keys, (x, y) = [ManySets.KEY], button_layers.BUTTONS[ManySets.KEY][0]
        print_line, under = self.title.copy(), self.title.copy()
        print_line[-20:, :100] = 0
        under[y + 10, x + 10] += 40
        ours = reader(self.title)
        self.assertTrue(button_layers.same_ground(keys, ours, ours, reader(print_line)))
        self.assertFalse(button_layers.same_ground(keys, ours, ours, reader(under)))

    def test_what_is_left_of_another_title_is_found(self):
        good, place = self.sets.sprite(self.sets.drawn('one', self.title), self.title)
        clean = self.worst(good, place)
        other = self.sets.title('two')
        bad, place = self.sets.sprite(self.sets.drawn('one', other), other)
        self.assertGreater(self.worst(bad, place)['around'], clean['around'] + 20)

    def test_one_pixel_is_enough(self):
        shots = self.sets.drawn('one', self.title)
        good, place = self.sets.sprite(shots, self.title)
        clean = self.worst(good, place)
        x, y = button_layers.BUTTONS[ManySets.KEY][0]
        # Below and right of the disc, in its shadow; a seam's mean hides it.
        shots['n'][y + 74, x + 74] = 90, 220, 250
        bad, place = self.sets.sprite(shots, self.title)
        self.assertGreater(self.worst(bad, place)['beside'], clean['beside'] + 60)

    def test_a_faint_rectangle_is_found(self):
        shots = self.sets.drawn('one', self.title)
        clean = self.worst(*self.sets.sprite(shots, self.title))
        x, y = button_layers.BUTTONS[ManySets.KEY][0]
        for shot in shots.values():
            shot[y + 60:y + 100, x - 14:x + 14] += 9
        # The box is found with its whole strength; the clean button has half.
        self.assertLess(clean['around'], 5)
        self.assertGreaterEqual(self.worst(*self.sets.sprite(shots, self.title))['around'], 9)

    def test_a_strip_of_words_changes_its_title(self):
        letters = numpy.zeros((40, 120), numpy.float32)
        letters[14:26, 20:30] = letters[14:26, 40:80] = 1

        def strip(name):
            ground = self.sets.title(name)[20:60, 10:130].astype(float)
            light = button_layers.glow(letters, button_layers.STRIP_GLOW)[..., None]
            dark = button_layers.shade(letters, button_layers.STRIP_SHADE)[..., None]
            out = (1 - dark) * (ground * (1 - light) + 255 * light)
            out[letters > 0] = 200, 160, 20
            return ground, numpy.rint(out)
        ground, words = strip('two')
        k, a = button_layers.strip_layers(words, ground)
        ground, right = strip('en')
        off = numpy.abs(k[..., None] * ground + a - right).max(2)
        self.assertLess(off.mean(), 4)
        self.assertLess(off.max(), 45)


if __name__ == '__main__':
    unittest.main()
