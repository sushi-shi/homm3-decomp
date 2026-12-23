#!/usr/bin/env python3
"""The tools of the languages catch what they are for, on small cases
without game data. After the Heroes II port's test_validate_catalog.py."""
import os
import sys
import tempfile
import unittest

sys.dont_write_bytecode = True
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'tools'))
import character_set
import check_messages
import language_pack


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

    def test_columns_become_rows(self):
        # Two columns of 12 pixels, the first of a 12 by 12 glyph: its top
        # and its last pixel.
        data = bytes([0x80, 0x10]) + bytes(22)
        glyphs = character_set.hzk_glyphs(data, 12)
        self.assertEqual(glyphs.rows_of(0), [1] + [0] * 10 + [1])


if __name__ == '__main__':
    unittest.main()
