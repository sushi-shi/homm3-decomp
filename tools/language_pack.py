#!/usr/bin/env python3
"""language_pack - make a language pack from a localized installation.

    python3 tools/language_pack.py --english DIR --english-exe HEROES3.EXE
                                   --localized DIR [--code ru] [--out languages]

DIR is an installed game: the folder with Data/ and the game's program.
--english names the English Complete installation and --english-exe its
GOG Complete 4.0 program (the build this tree reproduces). --localized
names the localized one; its program is found beside Data/. The pack goes
to OUT/CODE/ (docs/localization.md):

  language.ini  the language's name in its own code page, the code page,
                the release it came from and the keyboard of its text entry
  lang.lod      the members of the four Complete archives whose bytes
                differ from the English ones: the text resources, merged
                row by row with the English ones, the fonts, and the
                pictures (.pcx, .def)
  strings.txt   the release's text for the strings compiled into its
                program, paired with the English program's strings
  report.txt    what was taken, what stayed English and why

The text resources keep the English files' layout: a row or a cell the
release lacks stays English, and a cell that is a number in English stays
English, so that a pack changes words and never rules. Files that hold
rules only (costs, animation and movement tables) are never taken.

The pack holds the release's own text. Nothing is translated here.
"""
import argparse
import difflib
import json
import os
import re
import struct
import sys
import zlib

# Complete searches its sprites in H3sprite then H3ab_spr, its bitmaps in
# H3bitmap then H3ab_bmp (resourcemanager.cpp, g_completeSpriteArchives).
ARCHIVES = ('H3bitmap.lod', 'H3ab_bmp.lod', 'H3sprite.lod', 'H3ab_spr.lod')
SEARCH_ORDER = (('H3sprite.lod', 'H3ab_spr.lod'), ('H3bitmap.lod', 'H3ab_bmp.lod'))

# The text resources the game reads, by reader.
SPREADSHEETS = {
    'artraits.txt', 'artslots.txt', 'bldgneut.txt', 'bldgspec.txt',
    'campdiag.txt', 'camphigh.txt', 'crbanks.txt', 'crtraits.txt',
    'dwelling.txt', 'hctraits.txt', 'help.txt', 'herospec.txt',
    'hotraits.txt', 'regions.txt', 'seerhut.txt', 'sptraits.txt',
    'sstraits.txt', 'townname.txt',
}
TEXTS = {
    'advevent.txt', 'arraytxt.txt', 'artevent.txt', 'campbttn.txt',
    'camptext.txt', 'castinfo.txt', 'credits.txt', 'crgen1.txt',
    'crgen4.txt', 'genrltxt.txt', 'hallinfo.txt', 'herobios.txt',
    'heroscrn.txt', 'jktext.txt', 'lcdesc.txt', 'mineevnt.txt',
    'minename.txt', 'objnames.txt', 'overview.txt', 'plcolors.txt',
    'priskill.txt', 'randsign.txt', 'randtvrn.txt', 'restypes.txt',
    'skilllev.txt', 'tcommand.txt', 'tentcolr.txt', 'terrname.txt',
    'turndur.txt', 'tvrninfo.txt', 'vcdesc.txt', 'xtrainfo.txt',
}
PICTURES = ('.pcx', '.def')
FONTS = ('.fnt',)

# The releases this tool knows: the code page of their text and fonts, and
# the name each one's installer gives its language (the GOG installers'
# language list; docs/localization.md#language-names).
RELEASES = {
    'Russian': ('ru', 1251, 'Русский'),
    'Polish': ('pl', 1250, 'Polski'),
    'French': ('fr', 1252, 'Français'),
}

NUMBER = re.compile(rb'^\s*[-+]?(\d+[.,]?\d*|[.,]\d+)?%?\s*$')
FORMAT = re.compile(rb'%[-+ #0]*\d*(?:\.\d+)?[hlI]*[diouxXcsSfegEGp%]')


# --- LOD archives ---------------------------------------------------------

class Lod:
    """A LOD archive: a 92-byte header ('LOD\\0', entry count at 8), then
    32-byte records {name[16], offset, size, attributes, packed size}. A
    member with a packed size is a zlib stream."""

    def __init__(self, path):
        self.data = open(path, 'rb').read()
        if self.data[:3] != b'LOD':
            raise SystemExit('%s: not a LOD archive' % path)
        count = struct.unpack_from('<I', self.data, 8)[0]
        self.members = {}
        for i in range(count):
            record = self.data[0x5c + 32 * i:0x5c + 32 * i + 32]
            name = record[:16].split(b'\0', 1)[0].decode('latin-1')
            offset, size, attributes, packed = struct.unpack_from('<4I', record, 16)
            if name:
                self.members[name.lower()] = (name, offset, size, attributes, packed)

    def read(self, key):
        name, offset, size, attributes, packed = self.members[key]
        if packed:
            return zlib.decompress(self.data[offset:offset + packed])
        return self.data[offset:offset + size]


def write_lod(path, members):
    """members: [(name, attributes, bytes)]. The directory is sorted by
    name without case, as LODFile::Find searches it."""
    members = sorted(members, key=lambda m: m[0].lower().encode('latin-1'))
    header = struct.pack('<4sII80s', b'LOD\0', 200, len(members), b'')
    directory = b''
    body = b''
    offset = len(header) + 32 * len(members)
    for name, attributes, data in members:
        packed = zlib.compress(data, 9)
        directory += struct.pack('<16sIIII', name.encode('latin-1'),
                                 offset + len(body), len(data), attributes,
                                 len(packed))
        body += packed
    with open(path, 'wb') as out:
        out.write(header + directory + body)


def find(folder, name):
    """The entry of folder that is name without regard to case."""
    for entry in os.listdir(folder):
        if entry.lower() == name.lower():
            return os.path.join(folder, entry)
    return None


def installed_members(install):
    """{key: (name, attributes, bytes getter)} as Complete finds them."""
    data = find(install, 'Data')
    if not data:
        raise SystemExit('%s: no Data folder' % install)
    lods = {}
    for archive in ARCHIVES:
        path = find(data, archive)
        if path:
            lods[archive] = Lod(path)
    found = {}
    for order in SEARCH_ORDER:
        for archive in reversed(order):
            lod = lods.get(archive)
            if not lod:
                continue
            for key, member in lod.members.items():
                found[key] = (member[0], member[3], lod, key)
    return found


# --- Text resources -------------------------------------------------------

def rows_of(data):
    """The rows the game's readers count: CR ends a row and the byte after
    it is skipped (docs/formats/text.md)."""
    rows = []
    start = 0
    while True:
        cr = data.find(b'\r', start)
        if cr < 0:
            break
        rows.append(data[start:cr])
        start = cr + 2
    return rows, data[start:]


def joined_rows(rows):
    """Rows with a quoted field that spans lines, joined by LF. The English
    files break such a field with LF alone; a release may use CR LF, as
    CD Projekt's mineevnt.txt does, which splits it for the game's readers."""
    out = []
    pending = None
    for row in rows:
        if pending is not None:
            pending += b'\n' + row
            if pending.count(b'"') % 2 == 0:
                out.append(pending)
                pending = None
        elif row.count(b'"') % 2:
            pending = row
        else:
            out.append(row)
    if pending is not None:
        out.append(pending)
    return out


def numeric(cell):
    return NUMBER.match(cell) is not None


def cell_kind(cell):
    if not cell.strip():
        return 'E'
    return 'N' if numeric(cell) else 'T'


def merge_row(i, erow, lrow, english_kept, rules_kept):
    """Align the cells of a spreadsheet row by kind (number, empty, text):
    a release may add a column, as Buka's crtraits.txt adds a third name
    form. A text cell takes the release's text; every other cell stays
    English."""
    ecells = erow.split(b'\t')
    lcells = lrow.split(b'\t')
    ekinds = [cell_kind(c) for c in ecells]
    lkinds = [cell_kind(c) for c in lcells]
    cells = list(ecells)
    matched = set()
    matcher = difflib.SequenceMatcher(None, ekinds, lkinds, autojunk=False)
    for tag, a1, a2, b1, b2 in matcher.get_opcodes():
        if tag != 'equal':
            continue
        for k in range(a2 - a1):
            j = a1 + k
            matched.add(j)
            mine, theirs = ecells[j], lcells[b1 + k]
            if ekinds[j] == 'T':
                cells[j] = theirs
            elif ekinds[j] == 'N' and theirs.strip() != mine.strip():
                rules_kept.append((i, j, mine, theirs))
    for j, ecell in enumerate(ecells):
        if j not in matched and ekinds[j] == 'T':
            english_kept.append((i, j))
        elif j not in matched and ekinds[j] == 'N':
            rules_kept.append((i, j, ecell, None))
    return b'\t'.join(cells)


def merge_text(key, english, localized, notes):
    """English layout, the release's words."""
    erows, etail = rows_of(english)
    lrows, _ = rows_of(localized)
    if len(lrows) != len(erows) and len(joined_rows(lrows)) == len(erows):
        lrows = joined_rows(lrows)
        notes.append('%s: quoted fields broken by CR LF, joined by LF' % key)
    english_kept = []
    rules_kept = []
    out = []
    for i, erow in enumerate(erows):
        if i >= len(lrows):
            out.append(erow)
            if erow.strip():
                english_kept.append((i, None))
            continue
        lrow = lrows[i]
        if key in SPREADSHEETS:
            out.append(merge_row(i, erow, lrow, english_kept, rules_kept))
        elif numeric(erow) and lrow.strip() != erow.strip():
            out.append(erow)
            rules_kept.append((i, None, erow, lrow))
        else:
            out.append(lrow)
    if len(lrows) != len(erows):
        notes.append('%s: %d rows, English %d' % (key, len(lrows), len(erows)))
    return b''.join(row + b'\r\n' for row in out) + etail, english_kept, rules_kept


# --- Strings compiled into the program ------------------------------------

def pe_sections(data):
    pe = struct.unpack_from('<I', data, 0x3c)[0]
    count = struct.unpack_from('<H', data, pe + 6)[0]
    optional = struct.unpack_from('<H', data, pe + 20)[0]
    base = struct.unpack_from('<I', data, pe + 24 + 28)[0]
    table = pe + 24 + optional
    sections = []
    for i in range(count):
        name, vsize, va, rsize, raw = struct.unpack_from('<8sIIII', data, table + 40 * i)
        sections.append((name.rstrip(b'\0').decode(), base + va, vsize, raw, rsize))
    return sections


def program_strings(path):
    """[(address, bytes, references)] for each terminated string of the
    data sections that code or a data table points at, in address order."""
    data = open(path, 'rb').read()
    sections = pe_sections(data)
    low = min(s[1] for s in sections if s[0] in ('.rdata', '.data'))
    high = max(s[1] + s[2] for s in sections if s[0] in ('.rdata', '.data'))
    references = {}
    for name, va, vsize, raw, rsize in sections:
        body = data[raw:raw + min(vsize, rsize)]
        step = 1 if name == '.text' else 4
        if name not in ('.text', '.rdata', '.data'):
            continue
        for i in range(0, len(body) - 3, step):
            value = struct.unpack_from('<I', body, i)[0]
            if low <= value < high:
                references[value] = references.get(value, 0) + 1
    strings = []
    for name, va, vsize, raw, rsize in sections:
        if name not in ('.rdata', '.data'):
            continue
        body = data[raw:raw + min(vsize, rsize)]
        i = 0
        while i < len(body):
            end = body.find(b'\0', i)
            if end < 0:
                break
            text = body[i:end]
            if len(text) >= 2 and va + i in references and looks_like_text(text):
                strings.append((va + i, text, references[va + i]))
            i = end + 1
    return strings


def looks_like_text(s):
    if s.startswith(b'\xff\xff') or any(c < 0x20 and c not in (9, 10, 13) for c in s):
        return False
    # Three bytes and the terminator are often a pointer or an offset.
    if len(s) <= 3 and any(c >= 0x80 for c in s):
        return False
    if len(s) == 3 and 0x400000 <= struct.unpack('<I', s + b'\0')[0] < 0x6c0000:
        return False
    good = sum(1 for c in s if 48 <= c <= 57 or 65 <= c <= 90 or 97 <= c <= 122
               or c >= 0xc0 or c in b' .,:;!?%\'"-()/\\_\n\t\r[]+*=<>&#@$')
    if good < 0.75 * len(s):
        return False
    letters = sum(1 for c in s if 65 <= c <= 90 or 97 <= c <= 122 or c >= 0xc0)
    return letters >= 2 or FORMAT.search(s) is not None


def kind(s):
    """What a string is, for pairing within a gap: its printf arguments and
    whether it names a file."""
    is_file = re.search(rb'\.\w{2,3}$', s) is not None
    return (tuple(FORMAT.findall(s)), is_file)


def pair_strings(english, localized):
    """Pair the strings of two builds of the same source. Strings that occur
    once in each and are equal anchor the two lists; between two anchors
    that follow each other in both, the strings pair by position, or by
    their kind where the counts differ."""
    from collections import Counter
    ecount = Counter(s for _, s, _ in english)
    lcount = Counter(s for _, s, _ in localized)
    anchors = {s for s in ecount if ecount[s] == 1 and lcount.get(s) == 1}
    epos = {s: i for i, (_, s, _) in enumerate(english) if s in anchors}
    lpos = {s: i for i, (_, s, _) in enumerate(localized) if s in anchors}
    order = sorted(anchors, key=lambda s: epos[s])
    pairs = []
    unpaired = []
    for first, second in zip(order, order[1:]):
        i1, i2 = epos[first], epos[second]
        j1, j2 = lpos[first], lpos[second]
        if j1 >= j2 or any(localized[k][1] in anchors for k in range(j1 + 1, j2)):
            continue
        egap = english[i1 + 1:i2]
        lgap = localized[j1 + 1:j2]
        if not egap:
            continue
        if len(egap) == len(lgap) and all(kind(a[1]) == kind(b[1]) for a, b in zip(egap, lgap)):
            pairs.extend(zip(egap, lgap))
            continue
        matcher = difflib.SequenceMatcher(None, [kind(a[1]) for a in egap],
                                          [kind(b[1]) for b in lgap], autojunk=False)
        taken = set()
        for tag, a1, a2, b1, b2 in matcher.get_opcodes():
            if tag == 'equal':
                for k in range(a2 - a1):
                    pairs.append((egap[a1 + k], lgap[b1 + k]))
                    taken.add(a1 + k)
        unpaired.extend(e for k, e in enumerate(egap) if k not in taken)
    return pairs, unpaired


def escape(text):
    return (text.replace(b'\\', b'\\\\').replace(b'\t', b'\\t')
            .replace(b'\r', b'\\r').replace(b'\n', b'\\n'))


def compiled_strings(english_exe, localized_exe):
    english = program_strings(english_exe)
    localized = program_strings(localized_exe)
    pairs, unpaired = pair_strings(english, localized)
    catalog = []
    for (eva, etext, eref), (lva, ltext, lref) in pairs:
        # The English program's text is ASCII; anything else is a number
        # or an address the scan took for a string.
        if etext == ltext or any(c >= 0x80 for c in etext):
            continue
        # Paths the build recorded and the settings' registry key are not
        # text the game shows.
        if b':\\' in etext or etext.startswith(b'SOFTWARE\\'):
            continue
        if FORMAT.findall(etext) != FORMAT.findall(ltext):
            continue
        catalog.append((eva, lva, etext, ltext))
    return catalog, unpaired


# --- Text entry -----------------------------------------------------------

def keyboard_table(path):
    """The 128 bytes through which a localized inputManager::AsciiConvert
    passes each typed ASCII character, or None. Buka's ends with

        cmp ecx, 0x80 / jge done / movsx ecx, byte ptr [ecx+table]

    and types Cyrillic unless Ctrl is held (docs/localization.md)."""
    data = open(path, 'rb').read()
    found = re.search(rb'\x81\xf9\x80\x00\x00\x00\x7d.\x0f\xbe\x89(....)', data, re.S)
    if not found:
        return None
    address = struct.unpack('<I', found.group(1))[0]
    for name, va, vsize, raw, rsize in pe_sections(data):
        if va <= address and address + 128 <= va + min(vsize, rsize):
            table = data[raw + address - va:raw + address - va + 128]
            return table if table != bytes(range(128)) else None
    return None


# --- The pack -------------------------------------------------------------

def release_of(install):
    info = [f for f in os.listdir(install) if re.match(r'goggame-\d+\.info$', f)]
    if info:
        language = json.load(open(os.path.join(install, info[0]))).get('language')
        if language in RELEASES:
            return language
    return None


def program_of(install):
    for name in ('Heroes3.exe', 'HEROES3.EXE'):
        path = find(install, name)
        if path:
            return path
    raise SystemExit('%s: no Heroes3.exe' % install)


def main():
    parser = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    parser.add_argument('--english', required=True)
    parser.add_argument('--english-exe', required=True)
    parser.add_argument('--localized', required=True)
    parser.add_argument('--code')
    parser.add_argument('--out', default='languages')
    args = parser.parse_args()

    release = release_of(args.localized)
    if not release:
        raise SystemExit('%s: not a release this tool knows (%s)'
                         % (args.localized, ', '.join(sorted(RELEASES))))
    code, codepage, name = RELEASES[release]
    code = args.code or code
    out = os.path.join(args.out, code)
    os.makedirs(out, exist_ok=True)

    english = installed_members(args.english)
    localized = installed_members(args.localized)
    taken = []
    report = []
    notes = []
    counts = {'text': 0, 'font': 0, 'picture': 0}
    skipped = []
    for key in sorted(localized):
        if key not in english:
            continue
        lname, lattributes, llod, lkey = localized[key]
        ename, eattributes, elod, ekey = english[key]
        ldata = llod.read(lkey)
        edata = elod.read(ekey)
        if ldata == edata:
            continue
        extension = os.path.splitext(key)[1]
        if key in SPREADSHEETS or key in TEXTS:
            merged, english_kept, rules_kept = merge_text(key, edata, ldata, notes)
            taken.append((ename, eattributes, merged))
            counts['text'] += 1
            for row, cell in english_kept:
                report.append('english %s row %d cell %s' % (key, row, cell))
            for i, j, e, l in rules_kept:
                report.append('rule %s row %d cell %s: release %r, kept %r'
                              % (key, i, j, l, e))
        elif extension in FONTS:
            taken.append((ename, eattributes, ldata))
            counts['font'] += 1
        elif extension in PICTURES:
            taken.append((ename, eattributes, ldata))
            counts['picture'] += 1
        else:
            skipped.append(key)
    write_lod(os.path.join(out, 'lang.lod'), taken)

    catalog, unpaired = compiled_strings(args.english_exe, program_of(args.localized))
    with open(os.path.join(out, 'strings.txt'), 'wb') as strings:
        strings.write(b'; English<TAB>the release\'s text, C escapes for \\ TAB CR LF\n')
        for eva, lva, etext, ltext in catalog:
            strings.write(escape(etext) + b'\t' + escape(ltext) + b'\n')

    with open(os.path.join(out, 'language.ini'), 'wb') as ini:
        ini.write(b'; made by tools/language_pack.py\n')
        ini.write(b'name=' + name.encode('cp%d' % codepage) + b'\n')
        ini.write(b'codepage=%d\n' % codepage)
        table = keyboard_table(program_of(args.localized))
        if table:
            ini.write(b'keyboard=' + table.hex().encode() + b'\n')
        ini.write(('release=GOG Heroes of Might and Magic 3 Complete (%s)\n' % release).encode())

    with open(os.path.join(out, 'report.txt'), 'w', encoding='utf-8') as text:
        text.write('%s: %d text resources, %d fonts, %d pictures; %d compiled strings\n'
                   % (release, counts['text'], counts['font'], counts['picture'], len(catalog)))
        for note in notes:
            text.write('layout %s\n' % note)
        for key in skipped:
            text.write('not taken (rules or other data) %s\n' % key)
        for line in report:
            text.write(line + '\n')
        for eva, lva, etext, ltext in catalog:
            text.write('string %08x %08x %r -> %s\n' % (eva, lva, etext,
                       ltext.decode('cp%d' % codepage, 'replace')))
        for va, s, refs in unpaired:
            text.write('string unpaired %08x %r\n' % (va, s))
    print('%s: %d text resources, %d fonts, %d pictures, %d compiled strings -> %s'
          % (release, counts['text'], counts['font'], counts['picture'], len(catalog), out))


if __name__ == '__main__':
    main()
