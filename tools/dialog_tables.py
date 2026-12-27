"""dialog_tables - the editors' resource scripts as C++ tables.

    python3 tools/dialog_tables.py EDITOR.rc resource.h --program map --out FOLDER

It reads the dialogs, menus, shortcuts (accelerators), toolbars and strings
of a Win32 resource script and writes FOLDER/Dialogs.cpp and
FOLDER/Commands.cpp, the rows of include/Dialogs/Resources.h. The ids keep
the names that resource.h gives them. It stops at anything it does not know,
and tells on the error stream how much it read and what it left out:
pictures, cursors, icons and the version record are files or data of other
kinds, and the styles of DROPPED say what the dialogs do anyway.

The tables of the two editors were made with it once and are edited by hand
since (docs/dialogs.md).
"""
import argparse
import collections
import os
import re
import sys

TOKEN = re.compile(r'''\s+|//[^\n]*|/\*.*?\*/
    |(?P<string>"(?:[^"\\]|\\.|"")*")
    |(?P<number>0[xX][0-9a-fA-F]+L?|-?\d+L?)
    |(?P<word>[A-Za-z_]\w*)
    |(?P<mark>[,|()])''', re.X | re.S)

# --- The styles of winuser.h and commctrl.h that the scripts name ---------

CHILD = 0x40000000
VISIBLE = 0x10000000
DISABLED = 0x08000000
BORDER = 0x00800000
VSCROLL = 0x00200000
HSCROLL = 0x00100000
GROUP = 0x00020000
TABSTOP = 0x00010000

STYLES = {
    'WS_POPUP': 0x80000000, 'WS_CHILD': CHILD, 'WS_VISIBLE': VISIBLE, 'WS_DISABLED': DISABLED,
    'WS_CAPTION': 0x00C00000, 'WS_BORDER': BORDER, 'WS_SYSMENU': 0x00080000,
    'WS_VSCROLL': VSCROLL, 'WS_HSCROLL': HSCROLL, 'WS_GROUP': GROUP, 'WS_TABSTOP': TABSTOP,
    'DS_MODALFRAME': 0x80, 'DS_CONTROL': 0x400,
    'WS_EX_RIGHT': 0x1000, 'WS_EX_CLIENTEDGE': 0x200,
    'BS_AUTOCHECKBOX': 3, 'BS_3STATE': 5, 'BS_AUTORADIOBUTTON': 9, 'BS_MULTILINE': 0x2000, 'BS_NOTIFY': 0x4000,
    'SS_BLACKRECT': 4, 'SS_BITMAP': 0xE, 'SS_LEFTNOWORDWRAP': 0xC, 'SS_NOTIFY': 0x100, 'SS_SUNKEN': 0x1000,
    'ES_MULTILINE': 4, 'ES_AUTOVSCROLL': 0x40, 'ES_AUTOHSCROLL': 0x80, 'ES_READONLY': 0x800,
    'ES_WANTRETURN': 0x1000, 'ES_NUMBER': 0x2000,
    'CBS_DROPDOWN': 2, 'CBS_DROPDOWNLIST': 3, 'CBS_SORT': 0x100,
    'LBS_SORT': 2, 'LBS_OWNERDRAWFIXED': 0x10, 'LBS_HASSTRINGS': 0x40, 'LBS_USETABSTOPS': 0x80,
    'LBS_NOINTEGRALHEIGHT': 0x100, 'LBS_MULTICOLUMN': 0x200, 'LBS_WANTKEYBOARDINPUT': 0x400,
    'LBS_DISABLENOSCROLL': 0x1000,
}

# --- One control -----------------------------------------------------------

# A statement of a dialog: its window class, the styles it has unsaid, and
# whether a text comes first.
STATEMENTS = {
    'LTEXT': ('static', 0 | GROUP, True),
    'CTEXT': ('static', 1 | GROUP, True),
    'RTEXT': ('static', 2 | GROUP, True),
    'ICON': ('static', 3, True),
    'PUSHBUTTON': ('button', 0 | TABSTOP, True),
    'DEFPUSHBUTTON': ('button', 1 | TABSTOP, True),
    'GROUPBOX': ('button', 7, True),
    'EDITTEXT': ('edit', BORDER | TABSTOP, False),
    'COMBOBOX': ('combobox', 0, False),
    'LISTBOX': ('listbox', 1 | BORDER, False),
    'CONTROL': (None, 0, True),
}

Control = collections.namedtuple('Control', 'kind id units styles text')


def described(window_class, style, extended):
    """The kind of a control, its styles in our words and the bits that no
    word of ours stands for."""
    words = []

    def take(bits, word=None):
        nonlocal style
        if style & bits:
            style &= ~bits
            if word:
                words.append(word)
            return True
        return False

    take(CHILD)
    if not take(VISIBLE):
        words.append('kHidden')
    group, stop = take(GROUP), take(TABSTOP)
    stops = False
    if window_class == 'static':
        kind, style = {0: 'Text', 1: 'Text', 2: 'Text', 3: 'Picture', 4: 'Line', 0xC: 'Text',
                       0xE: 'Picture'}[style & 0x1F], style
        words += {1: ['kCentered'], 2: ['kRightAligned']}.get(style & 0x1F, [])
        style &= ~0x1F
        take(0x100, 'kClickable')
        take(0x1000, 'kFrame' if kind == 'Text' else None)
        # A text begins a group by itself, and nothing asks for the group of
        # a line or a picture.
        group = False
        if kind == 'Text' and stop:
            raise SystemExit('a text with a tab stop')
        stop = False
        stops = False
    elif window_class == 'button':
        kind = {0: 'PushButton', 1: 'PushButton', 3: 'CheckBox', 5: 'CheckBox', 7: 'Group',
                9: 'RadioButton'}[style & 0xF]
        words += {1: ['kDefault'], 5: ['kThreeStates']}.get(style & 0xF, [])
        style &= ~0xF
        take(0x4000)
        take(0x2000, 'kLines')
        stops = kind == 'PushButton'
    elif window_class == 'edit':
        kind = 'Edit'
        take(0x2000, 'kDigits')
        take(0x4, 'kLines')
        take(0x800, 'kReadOnly')
        take(0x1000, 'kEnterIsText')
        if not take(BORDER):
            words.append('kNoFrame')
        stops = True
    elif window_class == 'combobox':
        kind = 'Combo'
        if style & 0xF == 2:
            words.append('kTyped')
        style &= ~0xF
        take(0x100, 'kSorted')
        stops = True
    elif window_class == 'listbox':
        kind = 'CheckList' if style & 0x50 == 0x50 else 'List'
        style &= ~(0x50 | 1 | BORDER)
        take(2, 'kSorted')
        take(0x200, 'kColumns')
        stops = True
    elif window_class == 'msctls_updown32':
        kind = 'Spin'
        if style & 6 == 6:
            words.append('kInsideEdit')
        if style & 0x30 != 0x30 or style & ~0xB6:
            raise SystemExit('a spin with style %#x' % style)
        style = 0
    elif window_class == 'systreeview32':
        kind, style = 'Tree', style & ~0x37
    elif window_class == 'syslistview32':
        kind = 'Table'
        if style & 0xD != 0xD:
            raise SystemExit('a table with style %#x' % style)
        style &= ~0xD
    elif window_class == 'systabcontrol32':
        kind = 'TabStrip'
    elif window_class == 'msctls_trackbar32':
        kind = 'Slider'
        take(1, 'kTicks')
    elif window_class == 'msctls_progress32':
        kind = 'Progress'
        take(BORDER)
    else:
        raise SystemExit('unknown window class %s' % window_class)
    if extended & 0x1000:
        words.append('kRightAligned')
        extended &= ~0x1000
    if extended & 0x200:
        # Trees, tables and pictures have their frame anyway.
        extended &= ~0x200
        if kind == 'Picture':
            words.append('kFrame')
    if extended:
        raise SystemExit('unknown extended style %#x' % extended)
    if group:
        words.append('kGroupStart')
    if stops and not stop and window_class != 'listbox' and window_class != 'combobox':
        words.append('kNoTabStop')
    elif stops and not stop:
        raise SystemExit('a list without a tab stop')
    elif stop and not stops:
        words.append('kTabStop')
    return kind, words, style


# What is left of the styles, which our controls do anyway or have no use for.
DROPPED = {
    'edit': {0x40: 'ES_AUTOVSCROLL', 0x80: 'ES_AUTOHSCROLL', VSCROLL: 'WS_VSCROLL'},
    'combobox': {VSCROLL: 'WS_VSCROLL'},
    'listbox': {VSCROLL: 'WS_VSCROLL', HSCROLL: 'WS_HSCROLL', 0x80: 'LBS_USETABSTOPS',
                0x100: 'LBS_NOINTEGRALHEIGHT', 0x400: 'LBS_WANTKEYBOARDINPUT', 0x1000: 'LBS_DISABLENOSCROLL'},
}

# --- The script --------------------------------------------------------------


class Script:
    def __init__(self, text):
        # The first branch of every condition, as the resource compiler
        # reads it: the scripts only ask for the language.
        text = re.sub(r'^\s*#.*$', '', text, flags=re.M)
        self.tokens = []
        place = 0
        while place < len(text):
            match = TOKEN.match(text, place)
            if not match:
                raise SystemExit('not understood: %r' % text[place:place + 40])
            if match.lastgroup:
                self.tokens.append((match.lastgroup, match.group(match.lastgroup)))
            place = match.end()
        self.place = 0
        self.dialogs = []
        self.menus = []
        self.shortcuts = []
        self.toolbars = []
        self.strings = []
        self.left_out = collections.Counter()
        self.read()

    # --- Tokens ---

    def peek(self, ahead=0):
        return self.tokens[self.place + ahead] if self.place + ahead < len(self.tokens) else (None, None)

    def next(self):
        token = self.peek()
        self.place += 1
        return token

    def accept(self, value):
        if self.peek()[1] == value:
            self.place += 1
            return True
        return False

    def expect(self, value):
        if not self.accept(value):
            raise SystemExit('expected %s, not %s' % (value, self.peek()[1]))

    def string(self):
        kind, value = self.next()
        if kind != 'string':
            raise SystemExit('expected a text, not %s' % value)
        return value[1:-1].replace('""', '"')

    def number(self):
        kind, value = self.next()
        if kind != 'number':
            raise SystemExit('expected a number, not %s' % value)
        return int(value.rstrip('L'), 0)

    def style(self, style=0):
        """A | B | NOT C over the styles that the statement has unsaid."""
        while True:
            inverted = self.accept('NOT')
            kind, value = self.next()
            bits = int(value, 0) if kind == 'number' else STYLES.get(value)
            if bits is None:
                raise SystemExit('unknown style %s' % value)
            style = style & ~bits if inverted else style | bits
            if not self.accept('|'):
                return style

    # --- Statements ---

    def read(self):
        while self.place < len(self.tokens):
            kind, value = self.next()
            if value == 'LANGUAGE':
                self.next(), self.expect(','), self.next()
            elif value == 'STRINGTABLE':
                self.accept('DISCARDABLE')
                self.expect('BEGIN')
                while not self.accept('END'):
                    self.strings.append((self.number(), self.string()))
            elif kind == 'number':
                self.resource(int(value, 0))
            else:
                raise SystemExit('not understood: %s' % value)

    def resource(self, number):
        kind = self.next()[1]
        while self.peek()[1] in ('DISCARDABLE', 'PRELOAD', 'MOVEABLE', 'PURE'):
            self.next()
        if kind in ('ICON', 'BITMAP', 'CURSOR'):
            self.string()
            self.left_out[kind] += 1
        elif kind == 'VERSIONINFO':
            self.skip_block()
            self.left_out[kind] += 1
        elif kind == 'TOOLBAR':
            self.toolbar(number)
        elif kind == 'MENU':
            items = []
            self.menu(items, 0)
            self.menus.append((number, items))
        elif kind == 'ACCELERATORS':
            self.accelerators(number)
        elif kind in ('DIALOG', 'DIALOGEX'):
            self.dialog(number)
        else:
            raise SystemExit('unknown resource %s' % kind)

    def skip_block(self):
        while self.next()[1] != 'BEGIN':
            pass
        depth = 1
        while depth:
            depth += {'BEGIN': 1, 'END': -1}.get(self.next()[1], 0)

    def toolbar(self, number):
        width = self.number()
        self.expect(',')
        height = self.number()
        self.expect('BEGIN')
        commands = []
        while not self.accept('END'):
            commands.append(0 if self.next()[1] == 'SEPARATOR' else self.number())
        self.toolbars.append((number, width, height, commands))

    def menu(self, items, level):
        self.expect('BEGIN')
        while not self.accept('END'):
            kind = self.next()[1]
            if kind == 'POPUP':
                self.placeholder()
                items.append((level, 'Submenu', 0))
                self.menu(items, level + 1)
            elif self.accept('SEPARATOR'):
                items.append((level, 'Separator', 0))
            else:
                self.placeholder()
                self.expect(',')
                items.append((level, 'Command', self.number()))
                # Whether a command can be used now is asked of the program.
                if self.accept(','):
                    self.expect('GRAYED')
                    self.left_out['GRAYED'] += 1

    def placeholder(self):
        if self.string() != '.':
            raise SystemExit('a menu item with a text of its own')

    def accelerators(self, number):
        rows = []
        self.expect('BEGIN')
        while not self.accept('END'):
            kind, key = self.next()
            key = "Key('%s')" % key[1:-1] if kind == 'string' else 'Key::' + VIRTUAL_KEYS[key]
            self.expect(',')
            command = self.number()
            modifiers = []
            while self.accept(','):
                word = self.next()[1]
                if word in ('CONTROL', 'SHIFT', 'ALT'):
                    modifiers.append('k' + word.capitalize())
                elif word not in ('VIRTKEY', 'NOINVERT'):
                    raise SystemExit('unknown accelerator option %s' % word)
            rows.append((key, modifiers, command))
        self.shortcuts.append((number, rows))

    def dialog(self, number):
        for corner in range(2):
            if self.number() != 0:
                raise SystemExit('dialog %d does not start at 0, 0' % number)
            self.expect(',')
        width = self.number()
        self.expect(',')
        height = self.number()
        style, caption = 0, ''
        while not self.accept('BEGIN'):
            word = self.next()[1]
            if word == 'STYLE':
                style = self.style()
            elif word == 'CAPTION':
                caption = self.string()
            elif word == 'FONT':
                size, comma, face = self.number(), self.expect(','), self.string()
                if (size, face) != (8, 'MS Sans Serif'):
                    raise SystemExit('dialog %d has another font: %d, %s' % (number, size, face))
                while self.accept(','):
                    self.number()
            else:
                raise SystemExit('unknown dialog statement %s' % word)
        controls = []
        while not self.accept('END'):
            controls.append(self.control(number))
        words = []
        if style & CHILD:
            words.append('kInside')
            if not style & VISIBLE:
                words.append('kHidden')
        elif not style & 0x00080000:
            words.append('kNoClose')
        self.dialogs.append((number, width, height, words, caption, controls))

    def control(self, dialog):
        statement = self.next()[1]
        if statement not in STATEMENTS:
            raise SystemExit('unknown control statement %s in dialog %d' % (statement, dialog))
        window_class, style, has_text = STATEMENTS[statement]
        style |= CHILD | VISIBLE
        text = ''
        if has_text:
            # An icon's text is its number.
            text = '' if self.peek()[0] == 'number' and self.next() else self.string()
            self.expect(',')
        number = self.number()
        self.expect(',')
        if statement == 'CONTROL':
            window_class = self.string().lower()
            self.expect(',')
            style = self.style(style)
            self.expect(',')
        units = []
        for i in range(4):
            units.append(self.number())
            if i < 3:
                self.expect(',')
        extended = 0
        if statement != 'CONTROL' and self.accept(','):
            style = self.style(style)
        if self.accept(','):
            extended = self.style()
        kind, words, rest = described(window_class, style, extended)
        for bit, name in DROPPED.get(window_class, {}).items():
            if rest & bit:
                rest &= ~bit
                self.left_out[name] += 1
        if rest:
            raise SystemExit('dialog %d, control %d: unknown style %#x' % (dialog, number, rest))
        # The texts of these are leftovers of the dialog editor.
        if kind in ('Spin', 'Tree', 'Table', 'TabStrip', 'Slider', 'Progress'):
            text = ''
        return Control(kind, number, units, words, text)


VIRTUAL_KEYS = {
    'VK_BACK': 'Backspace', 'VK_DELETE': 'Delete', 'VK_DOWN': 'Down', 'VK_F1': 'F1', 'VK_F3': 'F3',
    'VK_F6': 'F6', 'VK_INSERT': 'Insert', 'VK_LEFT': 'Left', 'VK_RETURN': 'Enter', 'VK_RIGHT': 'Right',
    'VK_UP': 'Up',
}

# --- Names -----------------------------------------------------------------

STANDARD = {
    -1: 'IDC_STATIC', 1: 'IDOK', 2: 'IDCANCEL',
    0xE100: 'ID_FILE_NEW', 0xE101: 'ID_FILE_OPEN', 0xE103: 'ID_FILE_SAVE', 0xE104: 'ID_FILE_SAVE_AS',
    0xE110: 'ID_FILE_MRU_FILE1', 0xE122: 'ID_EDIT_COPY', 0xE123: 'ID_EDIT_CUT', 0xE124: 'ID_EDIT_FIND',
    0xE125: 'ID_EDIT_PASTE', 0xE12B: 'ID_EDIT_UNDO', 0xE12C: 'ID_EDIT_REDO', 0xE140: 'ID_APP_ABOUT',
    0xE141: 'ID_APP_EXIT', 0xE143: 'ID_HELP_FINDER', 0xE145: 'ID_CONTEXT_HELP', 0xE146: 'ID_HELP',
    0xE150: 'ID_NEXT_PANE', 0xE151: 'ID_PREV_PANE', 0xE800: 'ID_VIEW_TOOLBAR',
    0xE801: 'ID_VIEW_STATUS_BAR', 0xE804: 'ID_VIEW_REBAR',
}

# The words in a name that fit a kind of control, for a number that several
# dialogs use for controls of different kinds.
NAMED_FOR = {
    'Text': ('STATIC', 'FRAME'), 'Group': ('GROUP', 'STATIC'), 'PushButton': ('BUTTON',), 'CheckBox': ('CHECK',),
    'RadioButton': ('RADIO',), 'Edit': ('EDIT',), 'Combo': ('COMBO',), 'Spin': ('SPIN',), 'Tree': ('TREE',),
    'List': ('LIST',), 'CheckList': ('LIST',),
}

# And for one that they use for controls of the same kind.
CHOSEN = {
    ('IDD_MAP_SPECS_GENERAL', 1058): 'IDC_DIFFICULTY_EXPERT_RADIO',
    ('IDD_EVENT_PROPS_GENERAL', 1299): 'IDC_EVENT_CANCEL_CHECK',
    ('IDD_EDIT_TIMED_EVENT_GENERAL', 1299): 'IDC_EVENT_HUMAN_CHECK',
    ('IDD_EDIT_RUMOR', 1670): 'IDC_RUMOR_NAME_STATIC',
}


class Names:
    def __init__(self, header):
        self.names = collections.defaultdict(list)
        self.blocks = []
        for block in re.findall(r'enum\s*\{(.*?)\}', header, re.S):
            rows = [(int(value, 0), name) for name, value in
                    re.findall(r'\b(ID[A-Z]*_\w+)\s*=\s*(-?\w+)', block)]
            self.blocks.append(rows)
            for value, name in rows:
                self.names[value].append(name)
        for value, name in STANDARD.items():
            self.names[value].append(name)

    def of(self, value, prefix):
        found = [name for name in self.names[value] if name.startswith(prefix)]
        return found[0] if found else None

    def control(self, dialog, control):
        found = [name for name in self.names[control.id] if name.startswith(('IDC_', 'IDOK', 'IDCANCEL', 'ID_HELP'))]
        if (dialog, control.id) in CHOSEN:
            return CHOSEN[dialog, control.id]
        if len(found) > 1:
            fitting = [n for n in found if any(word in n for word in NAMED_FOR.get(control.kind, ()))]
            found = fitting or found
        if len(found) > 1:
            # The names that resource.h lists with the dialog, or else the
            # first, which is that of the older and more general dialogs.
            block = next(rows for rows in self.blocks if any(name == dialog for value, name in rows))
            found = [n for n in found if (control.id, n) in block] or found
        return found[0] if found else str(control.id)


# --- Tables ----------------------------------------------------------------

HEAD = '''// The %s editor's %s, converted from its
// original Win32 resource script (%s) and edited by hand from now on.
%s#include "%s/Resources.h"
#include "%s/resource.h"
#include "Dialogs/StandardIds.h"

'''


def quoted(text):
    # The script and the table escape alike, but for a quotation mark.
    return '"%s"' % text.replace('"', '\\"')


def words(styles):
    return ' | '.join(styles) or '0'


def variable(name):
    return 'k' + ''.join(part.capitalize() for part in name.split('_')[1:])


def dialog_table(script, names, folder, program, source):
    out = [HEAD % (program, 'dialogs', source, '''// Positions and sizes are in dialog units (Dialogs/Resources.h); all dialogs
// were made for the font MS Sans Serif in 8 points. The captions come at run
// time from the editor's text file, so most rows have none.
''', folder, folder),
           'using namespace dialogs;\n\nnamespace {\n']
    rows = []
    for number, width, height, styles, caption, controls in script.dialogs:
        name = names.of(number, 'IDD_')
        array = variable(name) if name else 'kDialog%d' % number
        out.append('\nconst ControlTemplate %s[] = {\n' % array)
        for control in controls:
            out.append('    { Kind::%s, %s, { %s }, %s, %s },\n' % (
                control.kind, names.control(name, control), ', '.join(map(str, control.units)),
                words(control.styles), quoted(control.text)))
        out.append('};\n')
        rows.append('    { %s, "%s", %d, %d, %s, %s, %s },\n' % (
            name or number, name or number, width, height, words(styles), quoted(caption), array))
    out.append('\n}\n\nconst DialogTemplate k%sEditorDialogs[%d] = {\n' % (program.capitalize(), len(rows)))
    out += rows
    out.append('};\n')
    return ''.join(out)


def command_tables(script, names, folder, program, source):
    title = program.capitalize()

    def command(value):
        return names.of(value, 'ID_') if value else '0'

    def resource(value):
        return names.of(value, 'IDR_') or str(value)

    out = [HEAD % (program, 'menus, shortcuts, toolbars and strings', source,
                   '// The words of the menus come at run time from the editor\'s text file.\n', folder, folder),
           'using namespace dialogs;\n\nnamespace {\n']
    menus, shortcuts, toolbars = [], [], []
    for number, items in script.menus:
        array = 'kMenu%d' % number
        out.append('\nconst MenuItemTemplate %s[] = {\n' % array)
        for level, kind, value in items:
            out.append('    %s{ %d, MenuItemKind::%s, %s },\n' % ('    ' * level, level, kind, command(value)))
        out.append('};\n')
        menus.append('    { %s, "%s", %s },\n' % (resource(number), resource(number), array))
    out.append('\nconst MenuTemplate kMenus[] = {\n%s};\n' % ''.join(menus))
    for number, rows in script.shortcuts:
        array = 'kShortcuts%d' % number
        out.append('\nconst ShortcutTemplate %s[] = {\n' % array)
        for key, modifiers, value in rows:
            out.append('    { { %s, %s }, %s },\n' % (key, words(modifiers), command(value)))
        out.append('};\n')
        shortcuts.append('    { %s, "%s", %s },\n' % (resource(number), resource(number), array))
    out.append('\nconst ShortcutsTemplate kShortcuts[] = {\n%s};\n' % ''.join(shortcuts))
    for number, width, height, commands in script.toolbars:
        array = 'kToolbar%d' % number
        out.append('\nconst i32 %s[] = {\n' % array)
        for value in commands:
            out.append('    %s,\n' % command(value))
        out.append('};\n')
        toolbars.append('    { %s, "%s", %d, %d, %s },\n' % (resource(number), resource(number), width, height, array))
    out.append('\nconst ToolbarTemplate kToolbars[] = {\n%s};\n' % ''.join(toolbars))
    out.append('\nconst StringTemplate kStrings[] = {\n')
    for number, text in script.strings:
        found = names.of(number, 'IDS_') or names.of(number, 'IDR_') or str(number)
        out.append('    { %s, %s },\n' % (found, quoted(text)))
    out.append('};\n\n}\n\nconst Resources k%sEditorResources = {\n'
               '    kEditorDialogs, kMenus, kShortcuts, kToolbars, kStrings\n};\n'
               .replace('kEditor', 'k%sEditor') % (title, title))
    return ''.join(out)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('script')
    parser.add_argument('header')
    parser.add_argument('--program', choices=['map', 'campaign'], required=True)
    parser.add_argument('--out', required=True)
    options = parser.parse_args()
    with open(options.script, encoding='cp1252') as file:
        script = Script(file.read())
    with open(options.header, encoding='cp1252') as file:
        names = Names(file.read())
    folder = {'map': 'Editor', 'campaign': 'CampaignEditor'}[options.program]
    source = os.path.basename(options.script)
    for name, table in ('Dialogs.cpp', dialog_table), ('Commands.cpp', command_tables):
        with open(os.path.join(options.out, name), 'w', newline='\n') as file:
            file.write(table(script, names, folder, options.program, source))
    print('%s: %d dialogs with %d controls, %d of them panels, %d menus, %d shortcut tables, %d toolbars, %d strings'
          % (source, len(script.dialogs), sum(len(dialog[5]) for dialog in script.dialogs),
             sum('kInside' in dialog[3] for dialog in script.dialogs), len(script.menus),
             len(script.shortcuts), len(script.toolbars), len(script.strings)), file=sys.stderr)
    print('left out: ' + ', '.join('%s %d' % item for item in sorted(script.left_out.items())), file=sys.stderr)


if __name__ == '__main__':
    main()
