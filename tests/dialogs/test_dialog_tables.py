#!/usr/bin/env python3
"""tools/dialog_tables.py reads a resource script right: a small one here,
and the size of the editors' two while they are in the tree."""
import os
import sys
import unittest

sys.dont_write_bytecode = True
ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..')
sys.path.insert(0, os.path.join(ROOT, 'tools'))
import dialog_tables

HEADER = '''enum {
    IDD_SAMPLE = 200,
    IDC_NAME_EDIT = 1001,
    IDC_AGE_EDIT = 1002,
    IDC_AGE_SPIN = 1003,
    IDC_LIST = 1004,
    IDC_CLASS_COMBO = 1005,
    IDC_OTHER_BUTTON = 1005,
    IDR_MAINFRAME = 128,
    ID_TOOLS_GRID = 32775
};'''

SCRIPT = r'''
#include "afxres.h"
#if defined(ANYTHING)
LANGUAGE LANG_ENGLISH, SUBLANG_ENGLISH_US
#endif
// A comment with "text" in it.
128 ICON DISCARDABLE "res\\Editor.ico"

128 TOOLBAR DISCARDABLE  16, 15
BEGIN
    BUTTON      57600
    SEPARATOR
    BUTTON      32775
END

128 MENU DISCARDABLE
BEGIN
    POPUP "."
    BEGIN
        MENUITEM ".", 57600
        MENUITEM SEPARATOR
        MENUITEM ".", 57616, GRAYED
    END
    MENUITEM ".", 32775
END

128 ACCELERATORS PRELOAD MOVEABLE PURE
BEGIN
    "G",            32775, VIRTKEY, CONTROL, SHIFT, NOINVERT
    VK_DELETE,      57600, VIRTKEY, NOINVERT
END

200 DIALOGEX 0, 0, 120, 90
STYLE DS_CONTROL | WS_CHILD
CAPTION "A ""title"""
FONT 8, "MS Sans Serif", 0, 0, 0x1
BEGIN
    LTEXT           "Name:", -1, 7, 7, 40, 8, SS_SUNKEN | NOT WS_VISIBLE
    EDITTEXT        1001, 50, 7, 60, 14, ES_AUTOHSCROLL
    EDITTEXT        1002, 50, 24, 40, 14, ES_NUMBER | NOT WS_TABSTOP
    CONTROL         "Spin1", 1003, "msctls_updown32", 0xb6, 80, 24, 9, 14
    LISTBOX         1004, 7, 40, 50, 30, LBS_SORT | LBS_OWNERDRAWFIXED | LBS_HASSTRINGS | WS_VSCROLL | WS_TABSTOP
    COMBOBOX        1005, 60, 40, 50, 80, CBS_DROPDOWN | WS_VSCROLL | WS_TABSTOP, WS_EX_RIGHT
    CONTROL         "&On", 1006, "Button", BS_AUTORADIOBUTTON | BS_NOTIFY | WS_GROUP, 7, 72, 40, 10
    DEFPUSHBUTTON   "", 1, 60, 72, 50, 14
END

STRINGTABLE DISCARDABLE
BEGIN
    128             "\n.h3m\n"
END
'''


class Conversion(unittest.TestCase):
    def setUp(self):
        self.script = dialog_tables.Script(SCRIPT)
        self.names = dialog_tables.Names(HEADER)

    def test_dialog(self):
        (number, width, height, styles, caption, controls), = self.script.dialogs
        self.assertEqual((number, width, height), (200, 120, 90))
        self.assertEqual(styles, ['kInside', 'kHidden'])
        self.assertEqual(caption, 'A "title"')
        self.assertEqual([control.kind for control in controls],
                         ['Text', 'Edit', 'Edit', 'Spin', 'CheckList', 'Combo', 'RadioButton', 'PushButton'])
        self.assertEqual(controls[1].units, [50, 7, 60, 14])

    def test_styles(self):
        styles = [control.styles for control in self.script.dialogs[0][5]]
        self.assertEqual(styles, [['kHidden', 'kFrame'], [], ['kDigits', 'kNoTabStop'], ['kInsideEdit'], ['kSorted'],
                                  ['kTyped', 'kRightAligned'], ['kGroupStart'], ['kDefault']])

    def test_names(self):
        table = dialog_tables.dialog_table(self.script, self.names, 'Editor', 'map', 'Sample.rc')
        self.assertIn('{ Kind::Combo, IDC_CLASS_COMBO, { 60, 40, 50, 80 }, kTyped | kRightAligned, "" },', table)
        self.assertIn('{ Kind::Text, IDC_STATIC, { 7, 7, 40, 8 }, kHidden | kFrame, "Name:" },', table)
        self.assertIn('{ Kind::PushButton, IDOK, ', table)
        self.assertIn(r'120, 90, kInside | kHidden, "A \"title\"", kSample', table)
        # A control that resource.h does not name keeps its number.
        self.assertIn('{ Kind::RadioButton, 1006, ', table)
        self.assertIn('const DialogTemplate kMapEditorDialogs[1] = {', table)

    def test_commands(self):
        self.assertEqual(self.script.menus, [(128, [(0, 'Submenu', 0), (1, 'Command', 57600), (1, 'Separator', 0),
                                                    (1, 'Command', 57616), (0, 'Command', 32775)])])
        self.assertEqual(self.script.toolbars, [(128, 16, 15, [57600, 0, 32775])])
        self.assertEqual(self.script.shortcuts, [(128, [("Key('G')", ['kControl', 'kShift'], 32775),
                                                        ('Key::Delete', [], 57600)])])
        self.assertEqual(self.script.strings, [(128, r'\n.h3m\n')])
        table = dialog_tables.command_tables(self.script, self.names, 'Editor', 'map', 'Sample.rc')
        self.assertIn("{ { Key('G'), kControl | kShift }, ID_TOOLS_GRID },", table)
        self.assertIn('        { 1, MenuItemKind::Command, ID_FILE_NEW },', table)

    def test_what_is_left_out_is_counted(self):
        self.assertEqual(self.script.left_out['ICON'], 1)
        self.assertEqual(self.script.left_out['WS_VSCROLL'], 2)

    def test_what_is_unknown_is_an_error(self):
        for wrong in ('LBS_SORT |', 'LBS_SORT | LBS_NOSEL |'), ('"MS Sans Serif"', '"Tahoma"'), \
                ('"msctls_updown32", 0xb6', '"msctls_updown32", 0xb7'), ('GRAYED', 'CHECKED'):
            with self.assertRaises(SystemExit):
                dialog_tables.Script(SCRIPT.replace(*wrong))


class Editors(unittest.TestCase):
    def counts(self, path):
        path = os.path.join(ROOT, 'src', path)
        if not os.path.exists(path):
            self.skipTest('the script has left the tree')
        with open(path, encoding='cp1252') as file:
            script = dialog_tables.Script(file.read())
        return (len(script.dialogs), sum(len(dialog[5]) for dialog in script.dialogs), len(script.menus),
                len(script.shortcuts), len(script.toolbars), len(script.strings))

    def test_map_editor(self):
        self.assertEqual(self.counts('Editor/MapEditor.rc'), (132, 1084, 2, 1, 8, 2))

    def test_campaign_editor(self):
        self.assertEqual(self.counts('CampaignEditor/CampaignEditor.rc'), (20, 166, 2, 1, 1, 2))


if __name__ == '__main__':
    unittest.main()
