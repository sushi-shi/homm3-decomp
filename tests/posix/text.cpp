// The text layer without game data: characters of a double-byte code
// page, line breaking, the messages' catalog and numbered arguments.
#include <stdio.h>
#include <string.h>

#include <string>
#include <vector>

#include "charset.h"
#include "font.h"
#include "messages.h"

namespace {

int g_failures = 0;

void check(bool good, const char* what)
{
    if (!good) {
        printf("FAILED: %s\n", what);
        ++g_failures;
    }
}

std::string g_file;

void word(unsigned value)
{
    g_file += static_cast<char>(value);
    g_file += static_cast<char>(value >> 8);
}

void dword(unsigned value)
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
    const unsigned short list[][3] = {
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
        for (unsigned short value : entry)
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
    for (int i = 0; i < 8; ++i)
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
    check(CharacterSet::length("\xa7\xf0") == 1, "without a set each byte is a character");
    CharacterSet::select(&set);
    const char* text = "A\xa5\x5c\xa7\xf0";
    check(CharacterSet::length(text) == 1 && CharacterSet::length(text + 1) == 2
              && CharacterSet::length("") == 0, "the length of a character");
    check(CharacterSet::length("\xa7") == 1, "a lead byte at the end is alone");
    check(CharacterSet::lengthBefore(text, 5) == 2 && CharacterSet::lengthBefore(text, 3) == 2
              && CharacterSet::lengthBefore(text, 1) == 1
              && CharacterSet::lengthBefore(text, 0) == 0, "the length of the one before");
    check(CharacterSet::fit(text, 4) == 3 && CharacterSet::fit(text, 5) == 5, "a whole beginning");
    char field[5];
    memset(field, 'x', sizeof(field));
    CharacterSet::copy(field, text, 4);
    check(memcmp(field, "A\xa5\x5c\0x", 5) == 0, "a copy ends between two characters");
    std::string mixed = "AB\xa7\xf0" "C";
    CharacterSet::lower(mixed);
    check(mixed == "ab\xa7\xf0" "c", "lower case leaves a character's bytes alone");
    check(set.unicode(0xa7f0) == 0x653b && set.fromUnicode(0x529f) == 0xa55c, "Unicode both ways");
    check(set.sheet("TEST.FNT") && !set.sheet("other.fnt"), "a sheet for a font");
    check(set.glyph(*set.sheet("test.fnt"), 0xa7f0) && !set.glyph(*set.sheet("test.fnt"), 0xb35c),
          "a character may have no glyph");
    check(CharacterSet::mayBreakBetween(0xa7f0, 0xa55c)
              && !CharacterSet::mayBreakBetween('a', 'b')
              && !CharacterSet::mayBreakBetween(0xa7f0, 0xa141)
              && !CharacterSet::mayBreakBetween(0xa15d, 0xa7f0), "where a line may end");
}

// Letters 5 wide, spaces 4, double-byte characters 11.
void lines()
{
    font::TFontSpec spec;
    memset(&spec, 0, sizeof(spec));
    spec.height = 12;
    for (int i = 0x21; i < 0x7f; ++i)
        spec.abc[i].abcB = 5;
    spec.abc[' '].abcB = 4;
    unsigned char pixels[1] = { 0 };
    font test("test.fnt", spec, 1, pixels);
    const char* const attack = "\xa7\xf0";
    std::string six;
    for (int i = 0; i < 6; ++i)
        six += attack;
    check(test.get_string_width(six.c_str()) == 66, "a line's width");
    check(test.LineLength(six.c_str(), 33) == 2, "two lines of three");
    check(test.LongestWrappedLineWidth(six.c_str(), 40) == 33, "the widest of them");
    check(test.longest_word_length(six.c_str()) == 11, "a line can end after each");
    std::vector<std::string> result;
    // The comma would start the second line, so the character before it
    // goes with it.
    std::string comma = std::string(attack) + attack + attack + "\xa1\x41" + attack;
    test.wrap_text(comma.c_str(), 33, result);
    check(result.size() == 2 && result[0] == std::string(attack) + attack,
          "a comma does not start a line");
    test.wrap_text((std::string("{") + six + "}").c_str(), 33, result);
    check(result.size() == 2 && result[1][0] == '{', "a highlight goes on in the next line");
    // A trail byte that is a brace belongs to its character.
    check(test.LineWidth("ab cd") == 24, "Western text beside it");
    test.wrap_text((std::string("abc") + attack + "def ghi").c_str(), 34, result);
    check(result.size() == 2 && result[1] == "def ghi", "words stay whole beside Chinese");
}

void entry(std::vector<std::string>& originals, std::vector<std::string>& translations,
           const char* code, const char* english, const char* text)
{
    originals.push_back(*code ? std::string(code) + '\4' + english : std::string());
    translations.push_back(text);
}

bool loadCatalog(const std::vector<std::string>& originals,
                 const std::vector<std::string>& translations,
                 language::MessageCatalog& catalog, std::string& problem)
{
    unsigned count = originals.size();
    g_file.clear();
    dword(0x950412de);
    dword(0);
    dword(count);
    dword(28);
    dword(28 + 8 * count);
    dword(0);
    dword(0);
    unsigned offset = 28 + 16 * count;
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
    check(strcmp(language::Tr("combat.luck.always"), "%s are always lucky") == 0, "English");
    std::vector<std::string> originals;
    std::vector<std::string> translations;
    entry(originals, translations, "", "", "Language: xx\n");
    entry(originals, translations, "combat.luck.always", "%s are always lucky", "lucky %s");
    static language::MessageCatalog catalog;
    std::string problem;
    check(loadCatalog(originals, translations, catalog, problem) && problem.empty(), "a catalog");
    language::SelectMessages(&catalog);
    check(strcmp(language::Tr("combat.luck.always"), "lucky %s") == 0, "a translation");
    check(strcmp(language::English("combat.luck.always"), "%s are always lucky") == 0,
          "the English text beside it");
    language::SelectMessages(NULL);
    language::MessageCatalog stale;
    entry(originals, translations, "kingdom.golems", "Golem", "x");
    check(!loadCatalog(originals, translations, stale, problem)
              && problem.find("kingdom.golems") != std::string::npos,
          "a catalog for another English text is refused");

    char buffer[128];
    language::FormatText(buffer, "Level %d %s", 7, "Knight");
    check(strcmp(buffer, "Level 7 Knight") == 0, "arguments in the game's order");
    language::FormatText(buffer, "%2$s %1$02d 100%%", 7, "Knight");
    check(strcmp(buffer, "Knight 07 100%") == 0, "numbered arguments");
    language::FormatText(buffer, "%3$s: %1$s", "a", 5, "c");
    check(strcmp(buffer, "c: a") == 0, "an argument left out");
}

}

int main()
{
    characters();
    lines();
    messages();
    CharacterSet::select(NULL);
    if (!g_failures)
        printf("text: all checks passed\n");
    return g_failures ? 1 : 0;
}
