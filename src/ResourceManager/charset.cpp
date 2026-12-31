#include <ctype.h>
#include <string.h>

#include <algorithm>

#include "platform.h"

#include "charset.h"
#include "codepage.h"
#include "text_compare.h"

const CharacterSet* CharacterSet::s_selected = NULL;
CharacterSet::TSets CharacterSet::s_sets = NULL;

namespace {

// The bytes that name the page of the character after them. No text of the
// game holds one of them. The HD edition's name of a random map starts with
// 0x12 and 0x01, but the letters of a page are all above ASCII.
enum { FIRST_FOREIGN = 0x11, FIRST_LETTER = 0x80 };
const i32 kForeignPages[] = {
    codepage::CENTRAL_EUROPE, codepage::CYRILLIC, codepage::WESTERN,
    codepage::SIMPLIFIED_CHINESE, codepage::TRADITIONAL_CHINESE
};
const i32 kForeignPageCount = sizeof(kForeignPages) / sizeof(kForeignPages[0]);

// The bytes of the character that starts with a page's byte, or 0.
i32 foreignLength(const char* text)
{
    i32 page = static_cast<u8>(text[0]) - FIRST_FOREIGN;
    if (page < 0 || page >= kForeignPageCount || static_cast<u8>(text[1]) < FIRST_LETTER)
        return 0;
    if (!codepage::isDoubleByte(kForeignPages[page]))
        return 2;
    return text[2] ? 3 : 0;
}

// characters.bin, all numbers little endian:
//
//     "H3CS"  version  code page  characters  fonts  glyphs
//     characters * { code, unicode, glyph }            sorted by code
//     fonts * { name[16], rows, cell width, left, right, top, shadow,
//               2 unused bytes, offset of its first glyph in words }
//     words, one for each row of each glyph
enum { FORMAT_VERSION = 1, FONT_NAME_SIZE = 16, MAX_ROWS = 32 };

class Reader {
public:
    explicit Reader(FILE* file) : m_file(file), m_good(true) {}

    bool good() const { return m_good; }

    void bytes(void* destination, u32 size)
    {
        if (m_good && size && fread(destination, size, 1, m_file) != 1)
            m_good = false;
        if (!m_good)
            memset(destination, 0, size);
    }

    u32 byte()
    {
        u8 value;
        bytes(&value, 1);
        return value;
    }

    i32 signedByte() { return static_cast<i8>(byte()); }

    u32 word()
    {
        u32 low = byte();
        return low | byte() << 8;
    }

    u32 dword()
    {
        u32 low = word();
        return low | static_cast<u32>(word()) << 16;
    }

private:
    FILE* m_file;
    bool m_good;
};

// Characters that do not start a line, then those that do not end one, in
// Unicode: stops, commas and closing marks; opening marks.
const u16 kNotAtStart[] = {
    '!', '%', ')', ',', '.', ':', ';', '?', ']', '}',
    0x00b7, 0x2019, 0x201d, 0x2025, 0x2026, 0x2027, 0x3001, 0x3002, 0x3009,
    0x300b, 0x300d, 0x300f, 0x3011, 0x3015, 0x301e, 0xfe50, 0xfe51, 0xfe52,
    0xfe54, 0xfe55, 0xfe56, 0xfe57, 0xfe5a, 0xfe5c, 0xfe5e, 0xff01, 0xff05,
    0xff09, 0xff0c, 0xff0e, 0xff1a, 0xff1b, 0xff1f, 0xff5d
};
const u16 kNotAtEnd[] = {
    '(', '[', '{',
    0x2018, 0x201c, 0x3008, 0x300a, 0x300c, 0x300e, 0x3010, 0x3014, 0x301d,
    0xfe59, 0xfe5b, 0xfe5d, 0xff08, 0xff5b
};

bool contains(const u16* list, i32 count, u32 character)
{
    for (i32 i = 0; i < count; i++)
        if (list[i] == character)
            return true;
    return false;
}

}

bool CharacterSet::load(FILE* file)
{
    Reader reader(file);
    char magic[4];
    reader.bytes(magic, sizeof(magic));
    if (!reader.good() || memcmp(magic, "H3CS", sizeof(magic)) != 0
            || reader.dword() != FORMAT_VERSION)
        return false;
    m_codePage = reader.dword();
    u32 characters = reader.dword();
    u32 fonts = reader.dword();
    m_glyphCount = reader.dword();
    if (!reader.good() || characters > 0x10000 || fonts > 64 || m_glyphCount > 0x10000)
        return false;

    u32 i;
    i32 previous = 0xff;
    m_characters.resize(characters);
    for (i = 0; i < characters; i++) {
        TCharacter& character = m_characters[i];
        character.code = static_cast<u16>(reader.word());
        character.unicode = static_cast<u16>(reader.word());
        character.glyph = static_cast<u16>(reader.word());
        if (character.code <= previous
                || (character.glyph != NO_GLYPH && character.glyph >= m_glyphCount))
            return false;
        previous = character.code;
        if (character.unicode >= 0x80)
            m_byUnicode.push_back(static_cast<u32>(character.unicode) << 16
                                  | character.code);
    }
    std::sort(m_byUnicode.begin(), m_byUnicode.end());

    u32 words = 0;
    for (i = 0; i < fonts; i++) {
        char name[FONT_NAME_SIZE + 1];
        reader.bytes(name, FONT_NAME_SIZE);
        name[FONT_NAME_SIZE] = 0;
        TSheet sheet;
        sheet.font = name;
        sheet.rows = reader.byte();
        sheet.cellWidth = reader.byte();
        sheet.left = reader.signedByte();
        sheet.right = reader.signedByte();
        sheet.top = reader.signedByte();
        sheet.shadow = reader.byte() != 0;
        reader.word();
        sheet.offset = reader.dword();
        if (sheet.rows < 1 || sheet.rows > MAX_ROWS || sheet.cellWidth < 1
                || sheet.cellWidth > 32 || sheet.offset > 0x1000000)
            return false;
        u32 end = sheet.offset + sheet.rows * m_glyphCount;
        if (end > words)
            words = end;
        m_sheets.push_back(sheet);
    }
    if (!reader.good())
        return false;
    m_glyphs.resize(words);
    for (i = 0; i < words; i++)
        m_glyphs[i] = reader.dword();
    return reader.good();
}

const CharacterSet::TCharacter* CharacterSet::find(i32 code) const
{
    i32 low = 0;
    i32 high = m_characters.size();
    while (low < high) {
        i32 middle = (low + high) / 2;
        if (m_characters[middle].code < code)
            low = middle + 1;
        else
            high = middle;
    }
    if (low < static_cast<i32>(m_characters.size()) && m_characters[low].code == code)
        return &m_characters[low];
    return NULL;
}

i32 CharacterSet::length(const char* text)
{
    u8 lead = static_cast<u8>(text[0]);
    if (!lead)
        return 0;
    i32 foreign = foreignLength(text);
    if (foreign)
        return foreign;
    if (!s_selected || lead < 0x81)
        return 1;
    u8 trail = static_cast<u8>(text[1]);
    return trail && s_selected->find(lead << 8 | trail) ? 2 : 1;
}

i32 CharacterSet::lengthBefore(const char* text, i32 position)
{
    if (position <= 0)
        return 0;
    // A byte before position can be a lead, a trail or a character of its
    // own, so read from the start.
    i32 start = 0;
    i32 size = 1;
    while (start < position && (size = length(text + start)) > 0)
        start += size;
    return size > 0 ? size : 1;
}

i32 CharacterSet::fit(const char* text, i32 size)
{
    i32 end = 0;
    i32 step;
    while ((step = length(text + end)) > 0 && end + step <= size)
        end += step;
    return end;
}

void CharacterSet::copy(char* destination, const char* text, i32 size)
{
    strncpy(destination, text, size);
    if (static_cast<i32>(strlen(text)) > size) {
        i32 end = fit(text, size);
        memset(destination + end, 0, size - end);
    }
}

void CharacterSet::lower(std::string& text)
{
    i32 step;
    for (u32 i = 0; (step = length(text.c_str() + i)) > 0; i += step)
        if (step == 1)
            text[i] = static_cast<char>(tolower(text[i]));
}

u32 CharacterSet::unicode(i32 code) const
{
    if (!isWide(code))
        return code;
    const TCharacter* character = find(code);
    return character ? character->unicode : 0;
}

i32 CharacterSet::fromUnicode(u32 character) const
{
    if (character < 0x80)
        return character;
    if (character > 0xffff)
        return 0;
    // The first code, where Big5 has a character twice.
    std::vector<u32>::const_iterator found = std::lower_bound(
        m_byUnicode.begin(), m_byUnicode.end(), static_cast<u32>(character) << 16);
    return found != m_byUnicode.end() && *found >> 16 == character
        ? static_cast<i32>(*found & 0xffff) : 0;
}

i32 CharacterSet::foreignPage(i32 code)
{
    return kForeignPages[(code >> 16) - FIRST_FOREIGN];
}

std::string CharacterSet::foreign(i32 codePage, i32 code)
{
    std::string bytes;
    for (i32 page = 0; page < kForeignPageCount; ++page) {
        if (kForeignPages[page] == codePage) {
            bytes += static_cast<char>(FIRST_FOREIGN + page);
            if (codepage::isDoubleByte(codePage))
                bytes += static_cast<char>(code >> 8);
            bytes += static_cast<char>(code);
        }
    }
    return bytes;
}

const CharacterSet::TSheet* CharacterSet::sheet(const char* font) const
{
    for (u32 i = 0; i < m_sheets.size(); i++)
        if (compareIgnoringCase(m_sheets[i].font.c_str(), font) == 0)
            return &m_sheets[i];
    return NULL;
}

bool CharacterSet::draws(i32 code) const
{
    const TCharacter* character = find(code);
    return character && character->glyph != NO_GLYPH;
}

const u32* CharacterSet::glyph(const TSheet& sheet, i32 code) const
{
    const TCharacter* character = find(code);
    if (!character || character->glyph == NO_GLYPH)
        return NULL;
    return &m_glyphs[sheet.offset + character->glyph * sheet.rows];
}

// The set that a wide character is from.
const CharacterSet* CharacterSet::setOf(i32 code)
{
    if (!isForeign(code))
        return s_selected;
    return s_sets ? s_sets(foreignPage(code)) : NULL;
}

u32 CharacterSet::unicodeOf(i32 code)
{
    if (!isWide(code))
        return isForeign(code) ? 0 : code;
    const CharacterSet* characters = setOf(code);
    return characters ? characters->unicode(code & 0xffff) : 0;
}

bool CharacterSet::mayBreakBetween(i32 before, i32 after)
{
    if (!isWide(before) && !isWide(after))
        return false;
    return !contains(kNotAtEnd, sizeof(kNotAtEnd) / sizeof(kNotAtEnd[0]), unicodeOf(before))
        && !contains(kNotAtStart, sizeof(kNotAtStart) / sizeof(kNotAtStart[0]),
                     unicodeOf(after));
}
