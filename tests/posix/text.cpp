// The text layer without game data. Exercise map imports, glyphs,
// line breaking, message catalogs and numbered arguments.
#include <stdio.h>
#include <string.h>
#include <zlib.h>

#include <string>
#include <type_traits>
#include <vector>

#include "bitmap16.h"
#include "charset.h"
#include "TextImport/Encoding.h"
#include "MapText/MapFile.h"
#include "heroid.h"
#include "map_input.h"
#include "netmsg.h"
#include "Platform/Utf8.h"
#include "font.h"
#include "messages.h"

namespace {

i32 g_failures = 0;

void check(bool good, const char* what)
{
    if (!good) {
        printf("FAILED: %s\n", what);
        ++g_failures;
    }
}

std::string g_file;

void word(u32 value)
{
    g_file += static_cast<char>(value);
    g_file += static_cast<char>(value >> 8);
}

void dword(u32 value)
{
    word(value & 0xffff);
    word(value >> 16);
}

FILE* written()
{
    FILE* file = tmpfile();
    fwrite(g_file.data(), 1, g_file.size(), file);
    rewind(file);
    return file;
}

// Big5: the comma A1 41, the bracket A1 5D, 攻 A7 F0, 功 A5 5C, whose
// second byte is a backslash, and 許 B3 5C without a glyph.
void loadCharacters(CharacterSet& characters)
{
    const u16 list[][3] = {
        { 0xa141, 0xff0c, 0 }, { 0xa15d, 0xff08, 1 }, { 0xa55c, 0x529f, 2 },
        { 0xa7f0, 0x653b, 3 }, { 0xb35c, 0x8a31, 0xffff }
    };
    g_file = "H3CS";
    dword(1);
    dword(950);
    dword(5);
    dword(1);
    dword(4);
    for (const auto& entry : list)
        for (u16 value : entry)
            word(value);
    char name[16] = "test.fnt";
    g_file.append(name, sizeof(name));
    g_file += static_cast<char>(2);   // rows
    g_file += static_cast<char>(10);  // cell width
    g_file += static_cast<char>(1);
    g_file += static_cast<char>(0);
    g_file += static_cast<char>(0);
    g_file += static_cast<char>(1);
    word(0);
    dword(0);
    for (i32 i = 0; i < 8; ++i)
        dword(0x3ff);
    FILE* file = written();
    check(characters.load(file), "characters.bin loads");
    fclose(file);
}

void characters()
{
    // Selected until the end.
    static CharacterSet set;
    loadCharacters(set);
    CharacterSet::select(&set);
    const char* text = "Aé攻🍎";
    check(utf8::valid(text) && !utf8::valid("\x80") && !utf8::valid("\xe2\x82")
              && utf8::valid("�"), "UTF-8 validation distinguishes U+FFFD from broken bytes");
    check(utf8::length(text) == 1 && utf8::length(text + 1) == 2
              && utf8::length(text + 3) == 3 && utf8::length(text + 6) == 4
              && utf8::length("") == 0, "the length of a character");
    check(utf8::lengthBefore(text, 10) == 4 && utf8::lengthBefore(text, 6) == 3
              && utf8::lengthBefore(text, 3) == 2 && utf8::lengthBefore(text, 1) == 1
              && utf8::lengthBefore(text, 0) == 0, "the length of the one before");
    check(utf8::fit(text, 4) == 3 && utf8::fit(text, 6) == 6
              && utf8::fit(text, 9) == 6, "a whole beginning");
    char field[5];
    memset(field, 'x', sizeof(field));
    check(utf8::count(text) == 4, "count characters, including outside the BMP");
    std::string shortened = text;
    utf8::truncate(shortened, 3);
    check(shortened == std::string(text, 6), "length-prefixed fields count characters");
    utf8::truncate(shortened, 0);
    check(shortened.empty(), "a limit of zero characters");
    utf8::copy(field, text);
    check(memcmp(field, "Aé\0\0", 5) == 0, "a copy ends between two characters");
    std::string mixed;
    utf8::append(mixed, U'許');
    utf8::append(mixed, U'🍎');
    check(mixed == "許🍎", "UTF-8 includes letters with no installed glyph");
    check(set.unicode(0xa7f0) == 0x653b && set.fromUnicode(0x529f) == 0xa55c, "Unicode both ways");
    check(set.sheet("TEST.FNT") && !set.sheet("other.fnt"), "a sheet for a font");
    check(set.glyph(*set.sheet("test.fnt"), 0xa7f0) && !set.glyph(*set.sheet("test.fnt"), 0xb35c),
          "a character may have no glyph");
    check(CharacterSet::allowsBreak(U'攻', U'功')
              && !CharacterSet::allowsBreak(U'攻', U'，')
              && !CharacterSet::allowsBreak(U'（', U'攻'), "where a line may end");
}

// The page of a map that does not name it (a player's map in an English game).
void codePages()
{
    check(codepage::decode("\xa7\xf0\xa5\x5c", codepage::TRADITIONAL_CHINESE) == "攻功",
          "Big5 with a trail byte that looks like a backslash");
    check(codepage::decode("\xd6\xd0\xce\xc4", codepage::SIMPLIFIED_CHINESE) == "中文",
          "Chinese imports without font packs");
    check(codepage::decode("\xce\xf1\xf2\xf0\xee\xe2", codepage::CYRILLIC) == "Остров"
              && codepage::decode("Gda\xf1sk", codepage::CENTRAL_EUROPE) == "Gdańsk"
              && codepage::decode("Caf\xe9", codepage::WESTERN) == "Café", "European maps");
    check(codepage::decode("\x93\xcc\xec\xca\xb9\x94", codepage::SIMPLIFIED_CHINESE) == "“天使”",
          "Western quotation marks around Chinese text");
    check(font::originalGlyph(U'’') == 0x92 && font::originalGlyph(U'é') == 0xe9
              && !font::originalGlyph(U'🍎'), "stock bitmap glyphs");
    utf8::Text why;
    std::vector<std::string> texts;
    texts.push_back("Welcome, hero!");
    check(codepage::detect(texts, why) == 0, "plain letters name no page");
    // "Dobro pozhalovat, geroi! Vash zamok osazhden.", in 1251.
    texts.push_back("\xc4\xee\xe1\xf0\xee \xef\xee\xe6\xe0\xeb\xee\xe2\xe0\xf2\xfc, "
                    "\xe3\xe5\xf0\xee\xe9! \xc2\xe0\xf8 \xe7\xe0\xec\xee\xea "
                    "\xee\xf1\xe0\xe6\xe4\xe5\xed.");
    check(codepage::detect(texts, why) == codepage::CYRILLIC && !why.empty(), "Russian");
    texts.assign(1, "H\xe9ros, le ch\xe2teau est assi\xe9g\xe9. \xc0 vous de jouer, \xeatre "
                    "fran\xe7" "ais!");
    check(codepage::detect(texts, why) == codepage::WESTERN, "French");
    texts.assign(1, "Bohaterze, zamek jest obl\xea\xbfony. Ruszaj do walki, wr\xf3g ju\xbf "
                    "nadci\xb9ga, a ja b\xea" "d\xea czeka\xe6.");
    check(codepage::detect(texts, why) == codepage::CENTRAL_EUROPE, "Polish");
    texts.assign(1, "The hero\x92s turn");
    check(codepage::detect(texts, why) == 0 && !why.empty(), "punctuation alone explains the fallback");
    texts.assign(1, "\xc6");
    check(codepage::detect(texts, why) == 0, "one letter is not enough");
    // "yingxiong, nide chengbao bei weigong le", in 936.
    texts.assign(1, "\xd3\xa2\xd0\xdb\xa3\xac\xc4\xe3\xb5\xc4\xb3\xc7\xb1\xa4\xb1\xbb"
                    "\xce\xa7\xb9\xa5\xc1\xcb\xa1\xa3\xbf\xec\xc8\xa5\xbe\xc8\xcb\xfb"
                    "\xc3\xc7\xa1\xa3");
    check(codepage::detect(texts, why) == codepage::SIMPLIFIED_CHINESE, "Chinese");
}

// Map strings carry a four-byte length. A translation catalog identifies
// them by the fingerprint of their original bytes.
void mapImports()
{
    using namespace language::maptext;
    const std::string old = "\xce\xf1\xf2\xf0\xee\xe2";
    const std::string utf = "Остров";
    const std::string mixed = "Łódź 中文 🍎";
    g_file.clear();
    dword(old.size());
    g_file += old;
    dword(mixed.size());
    g_file += mixed;
    struct Input : TAbstractFile {
        size_t at = 0;
        u32 read(void* data, u32 length) override
        {
            u32 taken = g_file.copy(static_cast<char*>(data), length, at);
            at += taken;
            return taken;
        }
        u32 write(const void* data, u32 length) override
        {
            g_file.append(static_cast<const char*>(data), length);
            return length;
        }
    } input;
    TMapFile map;
    map.readData(g_file, {});
    const TMapInput reader{&input, textimport::Map(map, {})};
    check(reader.readString().bytes() == utf && reader.readString().bytes() == mixed
              && input.at == g_file.size(),
          "one map with both Russian and UTF-8 fields, positioned by original byte lengths");

    const auto mark = [](const std::string& text) { return markOf(text.data(), text.size()); };
    check(map.originals.count(mark(old)) && map.originals.count(mark(mixed)),
          "import leaves the fingerprints of the fields on disk unchanged");
    const auto declare = [](const std::string& catalog) {
        g_file += catalog;
        dword(catalog.size());
        dword(crc32(0, reinterpret_cast<const Bytef*>(catalog.data()), catalog.size()));
        dword(2);
        g_file += "H3MTEXTS";
    };
    g_file.clear();
    dword(1);
    g_file += '\xb9';
    declare("HOMM3 MAP TEXTS 2\nmap\tpl\t1250\n");
    check(codepage::decode("a\xff", codepage::UTF8) == "a�",
          "a malformed field declared UTF-8 cannot send a broken sequence into the game");
    check(textimport::Map::fromData(g_file).decode("\xb9") == "ą",
          "embedded declaration for a short field");

    // C4 A7 is valid in both encodings and has a different meaning in each.
    g_file.clear();
    dword(2);
    g_file += "\xc4\xa7";
    check(textimport::Map::fromData(g_file).decode("\xc4\xa7") == "ħ",
          "an unmarked file passes valid UTF-8 through");
    declare("HOMM3 MAP TEXTS 2\nmap\tzh\t936\n");
    TMapFile chinese;
    chinese.readData(g_file, {});
    check(chinese.originals.count(mark("ħ")), "the catalog reads original bytes independently");
    input.at = 0;
    const TMapInput named{&input, textimport::Map(chinese, {})};
    check(named.readString() == "魔" && chinese.originals.count(mark("ħ")),
          "a named encoding applies to valid UTF-8 without changing catalog data");
    input.at = 0;
    check(read_string32(&input) == "ħ", "save text is independent of map import");

    input.at = 0;
    g_file.clear();
    utf8::Text message;
    for (i32 i = 0; i < 20000; ++i)
        message += "Я";
    check(write_string32(&input, message) && g_file.size() == 40004
              && read_string32(&input) == message,
          "a 32-bit byte count survives expansion past 32 KiB");
    g_file.clear();
}

void typedText()
{
    using namespace utf8;
    static_assert(!std::is_convertible_v<const char*, Text>);
    static_assert(!std::is_convertible_v<std::string, Text>);
    static_assert(!std::is_convertible_v<const char*, View>);
    static_assert(!std::is_convertible_v<std::string, View>);
    static_assert(!std::is_convertible_v<Text, std::string>);
    static_assert(!std::is_convertible_v<Text, const char*>);
    static_assert(!std::is_convertible_v<View, const char*>);
    static_assert(!std::is_convertible_v<View, std::string_view>);
    static_assert(!std::is_convertible_v<TAbstractFile*, TMapInput>);
    static_assert(!std::is_convertible_v<TMapInput, TAbstractFile*>);
    static_assert(std::is_trivially_copyable_v<THeroName>);

    static_assert(!std::is_convertible_v<const char (&)[32], Text>);
    static_assert(!std::is_convertible_v<const char (&)[32], View>);
    static_assert(!std::is_convertible_v<std::string_view, Text>);
    static_assert(!std::is_convertible_v<std::string_view, View>);
    static_assert(utf8::detail::literalText("Aж夏🍎�"));
    static_assert(!utf8::detail::literalText("a\0b"));
    static_assert(!utf8::detail::literalText("\x80"));
    static_assert(!utf8::detail::literalText("\xc0\x80"));
    static_assert(!utf8::detail::literalText("\xe2\x82"));
    static_assert(!utf8::detail::literalText("\xe0\x80\x80"));
    static_assert(!utf8::detail::literalText("\xed\xa0\x80"));
    static_assert(!utf8::detail::literalText("\xf0\x80\x80\x80"));
    static_assert(!utf8::detail::literalText("\xf4\x90\x80\x80"));
    static_assert(!std::is_convertible_v<char (&)[32], Text>);
    static_assert(!std::is_convertible_v<char (&)[32], View>);
    static_assert(!std::is_convertible_v<const char*, Field<16>>);
    static_assert(!std::is_convertible_v<Field<16>, const char*>);
    static_assert(std::is_trivially_copyable_v<View>);
    static_assert(sizeof(FixedText<20>) == 81);
    Text edited = "A🍎Ж";
    edited.eraseCharacter(2);
    check(edited == "AЖ", "a byte offset inside a character erases the entire character");
    edited.append(0);
    edited.append(0xd800);
    edited.append(0x110000);
    check(edited == "AЖ���", "insertion cannot produce NUL, surrogates or invalid scalars");
    const Text name = "Александр";
    const View borrowed = name;
    check(borrowed.characters() == 9 && borrowed.size() == 18 && THeroName(name) == name,
          "hero names are limited in characters, serialized in bytes");
    FixedText<3> shortName;
    shortName = "Aж🍎Z";
    check(shortName == "Aж🍎" && shortName.size() == 7, "fixed names count scalars even when bytes remain");
    shortName = "1234";
    check(shortName == "123", "one limit in every script");
    const THeroName full("🍎🍎🍎🍎🍎🍎🍎🍎🍎🍎🍎🍎Z");
    check(View(full).characters() == 12 && View(full).size() == 48,
          "twelve four-byte characters fit the network record");
    Text chat;
    for (int i = 0; i < CHAT_LINE_LIMIT + 1; ++i)
        chat += "🍎";
    const CChatMsg fullLine(chat);
    check(View(fullLine.m_sMsg).characters() == CHAT_LINE_LIMIT
              && fullLine.m_size == sizeof(CNetMsg) + 4 * CHAT_LINE_LIMIT + 1,
          "a full chat line transmits 127 four-byte characters and the terminator");
    const CChatMsg shortLine("Ж");
    check(shortLine.m_size == sizeof(CNetMsg) + 3, "a short chat line omits unused capacity");
    check(!View::parse("\xff") && Text::fromBytes("\xff") == "�", "raw bytes enter explicitly");
    check(Text::fromBytes("\xf0\x90X") == "��X", "invalid bytes leave the next character intact");

    // Exercise all four-byte prefixes, including CJK Extension B (U+20000).
    constexpr View nameExtension = "𠀀";
    check(View::parse(nameExtension.c_str()) == nameExtension,
          "literal and runtime decoding agree beyond the first two planes");
    Text scalars;
    for (u32 c = 1; c <= 0x10ffff; ++c)
        if (c < 0xd800 || c > 0xdfff)
            scalars.append(c);
    size_t at = 0;
    const auto all = View::parse(scalars.c_str());
    bool matches = bool(all);
    for (u32 c = 1; matches && c <= 0x10ffff; ++c)
        if (c < 0xd800 || c > 0xdfff)
            matches = all.nextCharacter(at) == c;
    check(matches && at == scalars.size(), "every nonzero Unicode scalar round trips through text");
}

// U+00EE is the glyph at slot 238 of the original font. Its side
// bearings are signed even though the glyph index is always positive.
void bearings()
{
    font::TFontSpec spec = {};
    spec.height = 1;
    spec.abc[0xee] = {-1, 3, -1};
    u8 pixels[3] = {0xff, 0xff, 0xff};
    font face("test.fnt", spec, sizeof(pixels), pixels);
    Bitmap16Bit canvas(12, 2);
    canvas.FillRect(0, 0, 12, 2, 7);
    face.DrawBoundedString("î", &canvas, 0, 0, 10, 2, font::WHITE, font::RIGHT_JUSTIFIED);
    const u16* row = static_cast<const u16*>(canvas.GetMap());
    check(row[6] == 7 && row[7] != 7 && row[9] != 7 && row[10] == 7,
          "negative bearings at a high glyph index");
}

font* g_cyrillic;

font::TGlyph testGlyph(const font&, u32 character)
{
    if (character == U'ж')
        return {0xe6, g_cyrillic};
    const auto* set = CharacterSet::selected();
    const auto index = set->fromUnicode(character);
    if (index && set->draws(index))
        return {index, nullptr, set};
    return {'?'};
}

// Different bitmap fonts in one ordinary UTF-8 string.
void foreignLetters()
{
    const utf8::Text zhe = "ж";
    const utf8::Text text = "aж攻b";
    font::UseGlyphs(testGlyph);

    font::TFontSpec spec;
    memset(&spec, 0, sizeof(spec));
    spec.height = 2;
    spec.abc[i32('H')].abcB = 1;
    spec.Offset[i32('H')] = 0;
    spec.abc[i32('a')].abcB = 5;
    spec.abc[i32('b')].abcB = 5;
    spec.abc[i32('?')].abcB = 3;
    // The capital's foot is in the first row of this font and in the second
    // row of the other.
    u8 pixels[2] = { 0xff, 0 };
    font own("test.fnt", spec, sizeof(pixels), pixels);
    spec.abc[0xe6].abcB = 2;
    spec.Offset[0xe6] = 2;
    u8 foreignPixels[6] = { 0, 0xff, 0, 0, 0xff, 0xff };
    g_cyrillic = new font("test.fnt", spec, sizeof(foreignPixels), foreignPixels);
    check(own.get_string_width(text) == 5 + 2 + 11 + 5, "their widths");

    Bitmap16Bit canvas(30, 4);
    canvas.FillRect(0, 0, 30, 4, 7);
    own.DrawBoundedString(zhe, &canvas, 0, 0, 30, 4, font::WHITE, font::LEFT_JUSTIFIED);
    // The letter's second row stands on the first, where this font's letters end.
    const u16* rows = static_cast<const u16*>(canvas.GetMap());
    i32 pitch = canvas.GetPitch() / 2;
    check(rows[0] != 7 && rows[1] != 7 && rows[pitch] == 7 && rows[pitch + 1] == 7,
          "drawn on one line");
    check(own.get_string_width("🍎") == 3, "one fallback glyph for one scalar");
    delete g_cyrillic;
    g_cyrillic = nullptr;
}

// Letters 5 wide, spaces 4, wide characters 11.
void lines()
{
    font::TFontSpec spec;
    memset(&spec, 0, sizeof(spec));
    spec.height = 12;
    for (i32 i = 0x21; i < 0x7f; ++i)
        spec.abc[i].abcB = 5;
    spec.abc[' '].abcB = 4;
    u8 pixels[1] = { 0 };
    font test("test.fnt", spec, 1, pixels);
    const utf8::View attack = "攻";
    utf8::Text six;
    for (i32 i = 0; i < 6; ++i)
        six += attack;
    check(test.get_string_width(six) == 66, "a line's width");
    check(test.LineLength(six, 33) == 2, "two lines of three");
    check(test.LongestWrappedLineWidth(six, 40) == 33, "the widest of them");
    check(test.longest_word_length(six) == 11, "a line can end after each");
    std::vector<utf8::Text> result;
    // The comma would start the second line, so the character before it
    // goes with it.
    utf8::Text comma = utf8::Text(attack) + attack + attack + "，" + attack;
    test.wrap_text(comma, 33, result);
    check(result.size() == 2 && result[0] == utf8::Text(attack) + attack,
          "a comma does not start a line");
    test.wrap_text((utf8::Text("{") + six + "}"), 33, result);
    check(result.size() == 2 && result[1].bytes().front() == '{', "a highlight goes on in the next line");
    check(test.LineWidth("ab cd") == 24, "Western text beside it");
    test.wrap_text((utf8::Text("abc") + attack + "def ghi"), 34, result);
    check(result.size() == 2 && result[1] == "def ghi", "words stay whole beside Chinese");
}

font* g_sizes[3];

font* nextSize(const font& wanted)
{
    return &wanted == g_sizes[0] ? g_sizes[1] : &wanted == g_sizes[1] ? g_sizes[2] : NULL;
}

// A label beside a picture takes a lower size of its font, and no other font.
void sizes()
{
    u8 pixels[1] = { 0 };
    const utf8::View names[3] = { "test.fnt", "test2.fnt", "other.fnt" };
    for (i32 i = 0; i < 3; ++i) {
        font::TFontSpec spec;
        memset(&spec, 0, sizeof(spec));
        spec.height = 12 - i;
        spec.abc['a'].abcB = 7 - i;
        g_sizes[i] = new font(names[i], spec, 1, pixels);
    }
    check(&g_sizes[0]->sizeWithin("aaaa", 24) == g_sizes[0], "the font itself in English");
    font::UseSmaller(nextSize);
    check(&g_sizes[0]->sizeWithin("aaaa", 28) == g_sizes[0], "a label that has room");
    check(&g_sizes[0]->sizeWithin("aaaa", 27) == g_sizes[1], "a label in the lower size");
    check(&g_sizes[0]->sizeWithin("aaaa", 23) == g_sizes[0], "a label no size has room for");
    // Labels of one window follow each other (TArrowButtons).
    check(&g_sizes[0]->sizeWithin("aaaa", 27).sizeWithin("a", 27) == g_sizes[1],
          "a short label in the size of a long one");
    check(&g_sizes[0]->sizeWithin("a", 27).sizeWithin("aaaa", 27) == g_sizes[1],
          "in any order");
    font::UseSmaller(nullptr);
}

void entry(std::vector<std::string>& originals, std::vector<std::string>& translations,
           const char* code, const char* english, const char* text)
{
    originals.push_back(*code ? std::string(code) + '\4' + english : std::string());
    translations.push_back(text);
}

bool loadCatalog(const std::vector<std::string>& originals,
                 const std::vector<std::string>& translations,
                 language::MessageCatalog& catalog, utf8::Text& problem)
{
    u32 count = originals.size();
    g_file.clear();
    dword(0x950412de);
    dword(0);
    dword(count);
    dword(28);
    dword(28 + 8 * count);
    dword(0);
    dword(0);
    u32 offset = 28 + 16 * count;
    std::string pool;
    for (const auto* table : { &originals, &translations }) {
        for (const std::string& text : *table) {
            dword(text.size());
            dword(offset + pool.size());
            pool += text;
            pool += '\0';
        }
    }
    g_file += pool;
    FILE* file = written();
    bool loaded = catalog.load(file, problem);
    fclose(file);
    return loaded;
}

void messages()
{
    check(language::Tr("combat.luck.always") == "%s are always lucky", "English");
    std::vector<std::string> originals;
    std::vector<std::string> translations;
    entry(originals, translations, "", "", "Language: xx\n");
    entry(originals, translations, "combat.luck.always", "%s are always lucky", "lucky %s");
    static language::MessageCatalog catalog;
    utf8::Text problem;
    check(loadCatalog(originals, translations, catalog, problem) && problem.empty(), "a catalog");
    language::SelectMessages(&catalog);
    check(language::Tr("combat.luck.always") == "lucky %s", "a translation");
    check(language::English("combat.luck.always") == "%s are always lucky",
          "the English text beside it");
    language::SelectMessages(NULL);
    language::MessageCatalog invalid;
    translations.back() = "\xff";
    check(!loadCatalog(originals, translations, invalid, problem)
              && problem.bytes().find("UTF-8") != std::string::npos, "non-UTF-8 translations are refused");
    translations.back() = "lucky %s";
    language::MessageCatalog stale;
    entry(originals, translations, "kingdom.golems", "Golem", "x");
    check(!loadCatalog(originals, translations, stale, problem)
              && problem.bytes().find("kingdom.golems") != std::string::npos,
          "a catalog for another English text is refused");

    check(language::FormatText("%6.3s %c %-3s", utf8::View("Aж🍎Z"), U'雪', utf8::View("界")) == "   Aж🍎 雪 界  ",
          "string precision, width and character conversions use Unicode scalars");
    check(language::FormatText("%+d %04X %0.1f %03d %ld", 9, 0x3a, 4.25, -2, 57L) == "+9 003A 4.2 -02 57",
          "signed numbers, glyphs, percentages, padding and random seeds");
    check(language::FormatText("%s and 100%%", utf8::View("Ж%")) == "Ж% and 100%", "text arguments stay literal");
    check(language::FormatText("Level %d %s", 7, utf8::View("Knight")) == "Level 7 Knight",
          "arguments in the game's order");
    check(language::FormatText("%2$s %1$02d 100%%", 7, utf8::View("Knight")) == "Knight 07 100%",
          "numbered arguments");
    check(language::FormatText("%3$s: %1$s", utf8::View("a"), 5, utf8::View("c")) == "c: a", "an argument left out");
    utf8::Text longText;
    for (int i = 0; i < 200; ++i)
        longText += "Ж";
    check(language::FormatText("%s%s", longText, longText).size() == 800,
          "formatted text grows past the old temporary buffers");
}

}

i32 main()
{
    characters();
    codePages();
    typedText();
    mapImports();
    bearings();
    foreignLetters();
    lines();
    sizes();
    messages();
    font::UseGlyphs(nullptr);
    CharacterSet::select(nullptr);
    if (!g_failures)
        printf("text: all checks passed\n");
    return g_failures ? 1 : 0;
}
