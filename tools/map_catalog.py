"""map_catalog - the translations of a map's texts, in the forms they take.

A Catalog holds, for each language, a translation for each code of
map_text.py, and with it the fingerprint of the original it was made from. An
entry whose original has changed since is not used.

  .lang   what the game reads (src/Game/maptext.cpp): UTF-8 lines. It lies
          beside the map as NAME.lang, in a language pack as
          maps/FILE.lang, or in the map itself.

              HOMM3 MAP TEXTS 2
              map<TAB>en<TAB>1252
              language<TAB>fr
              map.name<TAB>0123456789abcdef<TAB>0123456789abcdef<TAB>Arrogance
              ...
              language<TAB>de

          The second line names the map's own language and code page. The
          two fingerprints identify the field on disk and in UTF-8. In a
          translation \\n, \\t, \\r and \\\\ stand for a line break, a tab, a
          carriage return and a backslash. A line that starts with # is a comment.

  .po     what a translator edits: one file for a language, with the code as
          the context and the original as msgid. In locales/maps the msgid is
          "fnv:" and the fingerprint, since the original is the game's.

In the map, the .lang text follows the map's data in the same gzip stream, and
a footer follows it, so that it is found from the end:

    | map data | 124 zero bytes | .lang text | length crc32 version | H3MTEXTS |
      the game reads this much                 4      4     4         8 bytes

A campaign's file is a chain of gzip streams, one for the header and one for
each scenario's map. The game finds a map by the sizes in the header, so the
texts are a last stream of their own, and nothing before them moves:

    | header | map 1 | map 2 | ... | .lang text and footer |
"""
import re
import struct
import zlib

import character_set
import map_text

FORMAT = 2
FIRST_LINE = 'HOMM3 MAP TEXTS %d' % FORMAT
FOOTER = struct.Struct('<3I8s')
MAGIC = b'H3MTEXTS'

# The languages a map can name, with the code pages of their releases. The
# code is that of the language's pack.
CODEPAGES = {'en': 1252, 'cs': 1250, 'de': 1252, 'es': 1252, 'fr': 1252, 'it': 1252,
             'pl': 1250, 'ru': 1251, 'zh-cn': 936, 'zh-tw': 950}
# Punctuation of code page 1252.
WESTERN = (0x85, 0x91, 0x92, 0x93, 0x94, 0x96, 0x97)
LANGUAGE = re.compile(r'[a-z]{2,3}(-[a-z]{2,4})?$')


# THeroName in include/Game/heroid.h counts Unicode scalar values.
HERO_NAME = 12


def is_hero_name(code):
    return code.split('#')[0].endswith('.name') and re.search(r'\.(hero|start|prison)\.|\bhero\.', code) \
        is not None


class Damaged(Exception):
    """The catalog cannot be read."""


def decode(data, codepage):
    """The text that the game keeps of a string of a map. Chinese releases
    have Western quotation marks here and there. One byte of them and the next
    character's first look like a pair, but not one that a release has a glyph for:

        93 | CC EC | CA B9 | 94        a mark, two characters, a mark
        93 CC | EC CA | B9 94          the same bytes, read wrongly
    """
    data, encoding = map_text.seen(data), 'cp%d' % codepage
    index = {936: character_set.gb_index, 950: character_set.big5_index}.get(codepage)
    if not index:
        return data.decode(encoding)
    text, at = [], 0
    while at < len(data):
        size = 1
        if data[at] >= 0x80:
            pair = data[at] << 8 | data[at + 1] if at + 1 < len(data) else 0
            if data[at] in WESTERN and index(pair) is None:
                text.append(data[at:at + 1].decode('cp1252'))
                at += 1
                continue
            size = 2
        text.append(data[at:at + size].decode(encoding))
        at += size
    return ''.join(text)


def escaped(text):
    return text.replace('\\', '\\\\').replace('\n', '\\n').replace('\t', '\\t').replace('\r', '\\r')


def unescaped(text, line):
    def one(match):
        if match.group(1) not in 'nrt\\':
            raise Damaged('line %d: \\%s means nothing' % (line, match.group(1)))
        return {'n': '\n', 'r': '\r', 't': '\t', '\\': '\\'}[match.group(1)]
    if text.endswith('\\') and (len(text) - len(text.rstrip('\\'))) % 2:
        raise Damaged('line %d ends inside a character' % line)
    return re.sub(r'\\(.)', one, text)


class Catalog:
    """languages: {language: {code: (fingerprint, translation)}}"""

    def __init__(self, language='en', codepage=1252):
        self.language = language
        self.codepage = codepage
        self.languages = {}
        # Only the fields whose spelling changes at import need a second mark.
        self.utf8_marks = {}

    def __eq__(self, other):
        return vars(self) == vars(other)

    def lines(self, document=None):
        out = [FIRST_LINE, 'map\t%s\t%d' % (self.language, self.codepage)]
        marks = self.utf8_marks.copy()
        if document:
            translated = {code for texts in self.languages.values() for code in texts}
            for field in document.shown():
                if field.code not in translated:
                    continue
                hero = is_hero_name(field.code)
                if not hero and (self.codepage == 65001 or field.data.isascii()):
                    continue
                source = map_text.fingerprint(field.data)
                text = decode(field.data, self.codepage)
                if hero:
                    text = text[:HERO_NAME]
                # The same bytes can also occur in an uncapped field.
                marks[field.code, source] = map_text.fingerprint(text.encode())
        for language, texts in sorted(self.languages.items()):
            out.append('language\t' + language)
            for code, (mark, text) in texts.items():
                converted = marks.get((code, mark), mark)
                out.append('%s\t%016x\t%016x\t%s' % (code, mark, converted, escaped(text)))
        return out

    def write(self, document=None):
        return ('\n'.join(self.lines(document)) + '\n').encode('utf-8')


def read(data):
    """The Catalog of .lang bytes."""
    try:
        lines = data.decode('utf-8-sig').split('\n')
    except UnicodeDecodeError as error:
        raise Damaged('not UTF-8: %s' % error)
    lines = [line.rstrip('\r') for line in lines]
    match = re.match(r'HOMM3 MAP TEXTS (\d+)$', lines[0])
    if not match:
        raise Damaged('it does not start with "%s"' % FIRST_LINE)
    if int(match.group(1)) != FORMAT:
        raise Damaged('it has format %s and this tool reads format %d' % (match.group(1), FORMAT))
    catalog, texts = Catalog(None, None), None
    for number, line in enumerate(lines[1:], 2):
        if not line or line.startswith('#'):
            continue
        fields = line.split('\t')
        if fields[0] == 'map' and len(fields) == 3 and fields[2].isdigit():
            catalog.language, catalog.codepage = fields[1], int(fields[2])
        elif fields[0] == 'language' and len(fields) == 2 and LANGUAGE.match(fields[1]):
            texts = catalog.languages.setdefault(fields[1], {})
        elif len(fields) == 4 and texts is not None and all(
                re.fullmatch(r'[0-9a-f]{16}', mark) for mark in fields[1:3]):
            if fields[0] in texts:
                raise Damaged('line %d: %s twice' % (number, fields[0]))
            source, utf8 = int(fields[1], 16), int(fields[2], 16)
            if source != utf8:
                catalog.utf8_marks[fields[0], source] = utf8
            texts[fields[0]] = source, unescaped(fields[3], number)
        else:
            raise Damaged('line %d cannot be read' % number)
    if catalog.language is None:
        raise Damaged('it does not name the language of the map')
    return catalog


# --- in the map -----------------------------------------------------------

def split(plain):
    """(the stream without the section, the .lang bytes or None)"""
    if len(plain) < FOOTER.size or not plain.endswith(MAGIC):
        return plain, None
    length, checksum, version, _ = FOOTER.unpack(plain[-FOOTER.size:])
    start = len(plain) - FOOTER.size - length
    if start < 0:
        raise Damaged('the section is longer than the file')
    text = plain[start:-FOOTER.size]
    if zlib.crc32(text) != checksum:
        raise Damaged('the checksum of the section is wrong')
    if version != FORMAT:
        raise Damaged('the section has version %d and this tool reads version %d'
                      % (version, FORMAT))
    return plain[:start], text


def packed(plain):
    """A gzip member with nothing of this computer or day in it."""
    stream = zlib.compressobj(9, zlib.DEFLATED, -15)
    return (b'\x1f\x8b\x08\0\0\0\0\0\0\x0b' + stream.compress(plain) + stream.flush()
            + struct.pack('<2I', zlib.crc32(plain), len(plain) & 0xffffffff))


def section_of(data):
    """(the file without its section, the .lang bytes or None)"""
    document = map_text.read(data)
    if document.kind == 'campaign':
        if not document.extra:
            return data, None
        text = split(map_text.inflated(document.extra)[0])[1]
        if text is None:
            raise Damaged('%d unknown bytes follow the last scenario' % len(document.extra))
        return data[:document.end], text
    if not document.extra.strip(b'\0'):
        return data, None
    plain, rest = map_text.inflated(data)
    plain, text = split(plain)
    if text is None:
        raise Damaged('%d unknown bytes follow the map' % len(document.extra))
    return packed(plain) + rest, text


def in_file(data):
    """The Catalog in a map's or campaign's file, or None."""
    text = section_of(data)[1]
    return None if text is None else read(text)


def with_catalog(data, catalog):
    """The file with the catalog in it, or without one for None. The map's
    own data stays as it is, byte by byte."""
    data, _ = section_of(data)
    if catalog is None:
        return data
    document = map_text.read(data)
    text = catalog.write(document)
    section = text + FOOTER.pack(len(text), zlib.crc32(text), FORMAT, MAGIC)
    if document.kind == 'campaign':
        return data + packed(section)
    plain, rest = map_text.inflated(data)
    return packed(plain + section) + rest


# --- .po files ------------------------------------------------------------

def quoted(keyword, text):
    text = text.replace('\\', '\\\\').replace('"', '\\"').replace('\t', '\\t').replace('\r', '\\r')
    lines = text.split('\n')
    if len(lines) == 1:
        return '%s "%s"' % (keyword, text)
    lines = [line + '\\n' for line in lines[:-1]] + lines[-1:]
    return '%s ""\n%s' % (keyword, '\n'.join('"%s"' % line for line in lines if line))


def write_po(header, entries):
    """header: {field: value}. entries: [(code, msgid, translation, comments)]"""
    out = [quoted('msgid', ''), quoted('msgstr', ''.join('%s: %s\n' % item
                                                         for item in header.items())), '']
    for code, original, translation, comments in entries:
        out.extend('#. ' + comment for comment in comments)
        out += [quoted('msgctxt', code), quoted('msgid', original),
                quoted('msgstr', translation), '']
    return '\n'.join(out).encode('utf-8')


def read_po(data):
    """({field: value}, [(code, msgid, translation, notes)]) of a .po file. The
    notes are its "#." lines. A fuzzy entry is one the translator has not
    confirmed, and is left out."""
    entries, fields, keyword, fuzzy, notes = [], {}, None, False, []
    lines = data.decode('utf-8-sig').split('\n') + ['msgctxt ""']
    unquote = {'n': '\n', 't': '\t', 'r': '\r', '"': '"', '\\': '\\'}

    def end():
        if 'msgid' in fields and not fields.get('fuzzy'):
            entries.append((fields.get('msgctxt', ''), fields['msgid'], fields.get('msgstr', ''),
                            fields['notes']))

    for number, line in enumerate(lines, 1):
        line = line.strip()
        if line.startswith('#'):
            if keyword == 'msgstr':
                end()
                fields, keyword = {}, None
            fuzzy = fuzzy or (line.startswith('#,') and 'fuzzy' in line)
            if line.startswith('#. '):
                notes.append(line[3:])
            continue
        if not line:
            continue
        match = re.match(r'(?:(msgctxt|msgid|msgstr)\s+)?"((?:[^"\\]|\\.)*)"$', line)
        if not match or (match.group(1) is None and keyword is None):
            raise Damaged('line %d of the .po file cannot be read: %s' % (number, line[:60]))
        if match.group(1):
            if keyword == 'msgstr':
                end()
                fields = {}
            keyword = match.group(1)
            fields[keyword] = ''
            if 'notes' not in fields:
                fields['notes'], notes = notes, []
            if fuzzy:
                fields['fuzzy'], fuzzy = True, False
        try:
            fields[keyword] += re.sub(r'\\(.)', lambda one: unquote[one.group(1)], match.group(2))
        except KeyError:
            raise Damaged('line %d of the .po file has an unknown \\ sign' % number)
    header = {}
    if entries and entries[0][0] == '' and entries[0][1] == '':
        header = dict(line.split(': ', 1) for line in entries.pop(0)[2].split('\n') if ': ' in line)
    return header, entries


def mark_of(msgid, codepage):
    """The fingerprint an msgid stands for."""
    if msgid.startswith('fnv:'):
        return int(msgid[4:], 16)
    return map_text.fingerprint(msgid.encode('cp%d' % codepage))
