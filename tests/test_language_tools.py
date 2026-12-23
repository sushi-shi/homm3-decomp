#!/usr/bin/env python3
"""The tools of the languages catch what they are for, on small cases
without game data. After the Heroes II port's test_validate_catalog.py."""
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


class Buttons(unittest.TestCase):
    """The same button made on two titles: taken off the first and put on
    the second, it is the one made on the second."""
    PLACE = 60, 50
    SIZE = 120, 90

    def titles(self):
        ys, xs = numpy.mgrid[0:200, 0:240].astype(float)
        return (numpy.stack([60 + xs / 4, 120 + ys / 5, 110 + xs / 6], 2),
                numpy.stack([190 - ys / 5, 70 + xs / 8, 80 + ys / 6], 2))

    def drawing(self, moved):
        """(mask, colors): a disc of bands, on the button's rectangle."""
        width, height = self.SIZE
        ys, xs = numpy.mgrid[0:height, 0:width]
        ys, xs = ys - moved, xs - moved
        mask = (xs - 55) ** 2 + ((ys - 42) * 1.4) ** 2 < 32 ** 2
        band = ((xs + 2 * ys) // 6) % 4
        colors = numpy.array([(230, 200, 90), (60, 70, 160), (240, 240, 235), (30, 90, 40)], float)
        return mask, colors[band]

    def button(self, title):
        """Its states with a shadow below and right, and a light around."""
        x, y = self.PLACE
        width, height = self.SIZE
        ground = title[y:y + height, x:x + width]
        states = []
        for moved in (0, 3):
            mask, colors = self.drawing(moved)
            away = button_layers.distance(button_layers.shifted(mask, 2, 2))
            shade = numpy.clip(0.5 - away / 10, 0, 1)
            state = ground * (1 - shade)[:, :, None]
            state[mask] = colors[mask]
            states.append(state)
        mask, colors = self.drawing(0)
        glow = numpy.clip(0.7 - button_layers.distance(mask) / 10, 0, 1)[:, :, None]
        light = states[0] * (1 - glow) + 255 * glow
        light[mask] = colors[mask] * 0.8 + 51
        palette, frames = button_layers.paletted(states + [light], ground, mask)
        return palette.astype(float), [frames[0], frames[1], frames[0], frames[2]]

    def test_a_button_changes_its_title(self):
        first, second = self.titles()
        made, wanted = (button_layers.Layers(t, self.button(t), self.PLACE)
                        for t in (first, second))
        self.assertEqual(made.made, self.PLACE)
        self.assertEqual(made.pressed_by, (3, 3))
        self.assertEqual(button_layers.placed(made, wanted), self.PLACE)
        states, _ = button_layers.recomposed(
            made, self.PLACE, second, button_layers.shadow_curves([made]),
            button_layers.light_curve([wanted]), wanted)
        for state, right in zip(states, wanted.states):
            self.assertLess(numpy.abs(state - right).mean(), 2)
        # Left as it is, it shows its first title.
        palette, frames = self.button(first)
        there = button_layers.seam(frames, palette, first, self.PLACE)
        moved = button_layers.seam(frames, palette, second, self.PLACE)
        self.assertLess(there, 10)
        self.assertGreater(moved, 40)
        palette, frames = button_layers.paletted(states, *self.ground_and_mask(second, made))
        x, y = self.PLACE
        self.assertLess(button_layers.seam(frames, palette, second,
                                           (x - button_layers.PAD, y - button_layers.PAD)), 10)

    def ground_and_mask(self, title, button):
        big = numpy.pad(title, ((button_layers.PAD,) * 2,) * 2 + ((0, 0),), mode='edge')
        height, width = button.mask.shape
        x, y = self.PLACE
        return big[y:y + height, x:x + width], button.mask

    def test_a_strip_of_words_changes_its_title(self):
        def strip(title):
            ground = title[20:60, 10:130]
            letters = numpy.zeros((40, 120), bool)
            letters[14:26, 20:30] = letters[14:26, 40:80] = True
            glow = numpy.clip(0.9 - button_layers.distance(letters) / 9, 0, 1)[:, :, None]
            out = ground * (1 - glow) + 255 * glow
            out[letters] = 200, 160, 20
            return numpy.rint(out).astype(numpy.uint8)
        first, second = self.titles()
        width, height, colors = button_layers.strip_on(
            second, first, pictures.write_bitmap(120, 40, strip(first).tobytes()), (10, 20), (10, 20))
        ours = numpy.frombuffer(colors, numpy.uint8).reshape(height, width, 3).astype(float)
        self.assertLess(numpy.abs(ours - strip(second)).max(), 12)


if __name__ == '__main__':
    unittest.main()
