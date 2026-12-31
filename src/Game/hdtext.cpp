#include <string.h>

#include "hdtext.h"

#include "charset.h"
#include "codepage.h"
#include "creaturetablerows.h"
#include "hdini.h"
#include "hdoptions.h"
#include "kb.h"
#include "language.h"
#include "resourcemanager.h"
#include "text_compare.h"
#include "textresource.h"
#include "Platform/CodePages.h"
#include "Platform/Keyboard.h"
#include "Platform/Notice.h"

#include <vector>

// The oldest language file this edition reads (Version).
static const i32 kHDOldestTextVersion = 5004385;

// The chosen language and the English texts behind it. Without the HD
// data folder both stay empty and every text is the caller's.
static THDIni g_texts;
static THDIni g_englishTexts;

void HDLoadTexts()
{
    if (!gHDOptions.active)
        return;
    static const char english[] = "#en.ini";
    const std::string folder = gHDOptions.DataPath("Lang\\");
    g_englishTexts.Load((folder + english).c_str());
    if (compareIgnoringCase(gHDOptions.language.c_str(), english) == 0)
        return;
    if (!g_texts.Load((folder + gHDOptions.language).c_str())
        || g_texts.GetInt("Version", ONLY_VALUE, 0) < kHDOldestTextVersion)
        g_texts.Clear();
}

const char* HDText(const char* key, const char* english)
{
    const char* text = g_texts.GetString(key, ONLY_VALUE, NULL);
    if (!text)
        text = g_englishTexts.GetString(key, ONLY_VALUE, english);
    return text;
}

i32 HDTextNumber(const char* key)
{
    return g_texts.GetInt(key, ONLY_VALUE, g_englishTexts.GetInt(key, ONLY_VALUE, 0));
}

i32 HDTextCodePage()
{
    return g_texts.GetInt("CodePage", ONLY_VALUE,
                          g_englishTexts.GetInt("CodePage", ONLY_VALUE, CODE_PAGE_WESTERN));
}

static i32 PlayersCodePage()
{
    return language::Current() > 0 ? language::CodePage() : HDTextCodePage();
}

// False when the page lacks one of the characters.
static bool WriteInCodePage(const std::string& text, i32 codePage, std::string& written)
{
    written.erase();
    const char* at = text.c_str();
    while (*at) {
        const i32 character = codepage::nextCharacter(at);
        char bytes[platform::kCharacterBytes];
        const i32 size = character < 0 ? 0 : platform::encodeCharacter(character, codePage, bytes);
        if (size == 0)
            return false;
        written.append(bytes, size);
    }
    return true;
}

// A letter without its accent, for a page that does not have it, and '?'
// for any other character.
static char NearestLetter(i32 character)
{
    const i32 firstWestern = 0xc0;
    static const char western[] =
        "AAAAAAACEEEEIIIIDNOOOOOxOUUUUYTs"
        "aaaaaaaceeeeiiiidnooooo/ouuuuyty";
    // The Latin letters of the other European languages.
    const i32 firstExtended = 0x100;
    static const char extended[] =
        "AaAaAaCcCcCcCcDdDdEeEeEeEeEeGgGg"
        "GgGgHhHhIiIiIiIiIiIiJjKkkLlLlLlL"
        "lLlNnNnNnnNnOoOoOoOoRrRrRrSsSsSs"
        "SsTtTtTtUuUuUuUuUuUuWwYyYZzZzZzs";
    const i32 westernCount = sizeof(western) - 1;
    const i32 extendedCount = sizeof(extended) - 1;
    if (character >= firstWestern && character < firstWestern + westernCount)
        return western[character - firstWestern];
    if (character >= firstExtended && character < firstExtended + extendedCount)
        return extended[character - firstExtended];
    return '?';
}

std::string HDTextFromUtf8(const std::string& text, i32 otherCodePage)
{
    const i32 codePage = PlayersCodePage();
    std::string written;
    if (WriteInCodePage(text, codePage, written))
        return written;
    // A double-byte page would take the letters of the other one in pairs.
    if (!codepage::isDoubleByte(codePage) && WriteInCodePage(text, otherCodePage, written))
        return written;

    written.erase();
    const char* at = text.c_str();
    while (*at) {
        const i32 character = codepage::nextCharacter(at);
        // Bytes that are no UTF-8.
        if (character < 0)
            continue;
        char bytes[platform::kCharacterBytes];
        const i32 size = platform::encodeCharacter(character, codePage, bytes);
        if (size > 0)
            written.append(bytes, size);
        else
            written += NearestLetter(character);
    }
    return written;
}

// The characters of the code pages are all below 0x10000.
//
//     below 0x80      0xxxxxxx
//     below 0x800     110xxxxx 10xxxxxx
//     the others      1110xxxx 10xxxxxx 10xxxxxx
static void AppendUtf8(std::string& text, u32 character)
{
    if (character < 0x80) {
        text += static_cast<char>(character);
    } else if (character < 0x800) {
        text += static_cast<char>(0xc0 | character >> 6);
        text += static_cast<char>(0x80 | (character & 0x3f));
    } else {
        text += static_cast<char>(0xe0 | character >> 12);
        text += static_cast<char>(0x80 | (character >> 6 & 0x3f));
        text += static_cast<char>(0x80 | (character & 0x3f));
    }
}

std::string HDTextToUtf8(const std::string& text)
{
    std::string result;
    const char* at = text.c_str();
    i32 length;
    while ((length = CharacterSet::length(at)) > 0) {
        i32 code = static_cast<u8>(at[0]);
        // The byte that names another page goes above the character's two.
        if (length == 2 && code < 0x80)
            code <<= 8;
        for (i32 i = 1; i < length; ++i)
            code = code << 8 | static_cast<u8>(at[i]);
        u32 character = 0;
        if (CharacterSet::isWide(code)) {
            const CharacterSet* characters = CharacterSet::setOf(code);
            if (characters)
                character = characters->unicode(code & 0xffff);
        } else {
            const i32 codePage = CharacterSet::isForeign(code)
                ? CharacterSet::foreignPage(code) : PlayersCodePage();
            character = platform::characterOfByte(codePage, static_cast<u8>(code));
        }
        if (character)
            AppendUtf8(result, character);
        at += length;
    }
    return result;
}

// Whether the values a line takes, its "%s" and "%d", stand in the
// reference line in the same places. The reference may have more.
static bool TakesValuesOf(const char* line, const char* reference)
{
    std::vector<char> wanted;
    const char* at;
    for (at = reference; *at; ++at) {
        if (at[0] == '%' && (at[1] == 's' || at[1] == 'd'))
            wanted.push_back(at[1]);
    }
    u32 taken = 0;
    for (at = line; *at; ++at) {
        if (at[0] == '%' && (at[1] == 's' || at[1] == 'd')) {
            if (taken >= wanted.size() || wanted[taken] != at[1])
                return false;
            ++taken;
        }
    }
    return true;
}

static bool HasNationalLetters(const char* line)
{
    // The characters below are ASCII in every code page.
    const u8 firstNational = 0x80;
    for (; *line; ++line) {
        if (static_cast<u8>(*line) >= firstNational)
            return true;
    }
    return false;
}

// Some translations ask for other values in a line of GENRLTXT.TXT than
// the game gives it, and the game crashed when it showed the line. HD
// comes with a good Russian file; its line then takes the place of the
// broken one. A shorter file is that of Armageddon's Blade, whose rows
// this game reads past the end.
static void RepairGeneralText()
{
    static const char referenceName[] = "GENRLTXT.RUS";
    if (!ResourceManager::FindOverrideFile(referenceName))
        return;
    TTextResource* text = ResourceManager::GetText("genrltxt.txt");
    TTextResource* reference = ResourceManager::GetText(referenceName);
    if (!text || !reference)
        return;
    if (text->GetNumberOfStrings() < reference->GetNumberOfStrings()) {
        platform::showNotice(NULL,
                             HDText("RunWithAB",
                                    "It looks like you are trying to launch HoMM3 HD with "
                                    "Armageddon's Blade, which HoMM3 HD is not compatible with."),
                             language::Tr("hd.error.title"), platform::noticeError);
        ShutDown(NULL);
        return;
    }
    // The English file itself has a line with more values than HD's, so
    // only lines with letters of another alphabet are compared.
    for (i32 row = 0; row < reference->GetNumberOfStrings(); ++row) {
        if (HasNationalLetters(text->GetText(row))
            && !TakesValuesOf(text->GetText(row), reference->GetText(row)))
            text->ShowLineOf(*reference, row);
    }
}

// A Russian CRTRAITS.TXT has two plural names, "Plural1" for two to four
// creatures and "Plural2" for more. The second heading is in the sheet's
// second row. The game reads one plural name and takes every column after
// it by its number, so the first of the two goes.
//
//     Singular | Plural1 | Plural2 | Wood | ...
//     Singular | Plural2 | Wood | ...
static void RepairCreatureTraits()
{
    const i32 columns = 25;  // of the game's own file
    enum { TITLE_ROW, HEADING_ROW };

    TSpreadsheetResource* traits = ResourceManager::GetSpreadsheet("crtraits.txt");
    if (!traits || traits->GetNumberOfRows() < CREATURE_SHEET_HEADER_ROWS
        || traits->GetNumberOfColumns(TITLE_ROW) <= columns)
        return;
    for (i32 column = 1; column < traits->GetNumberOfColumns(HEADING_ROW); ++column) {
        if (compareIgnoringCase(traits->GetSpreadsheet(HEADING_ROW, column), "Plural2",
                                sizeof("Plural2") - 1) == 0) {
            traits->MoveColumnToEnd(column - 1);
            return;
        }
    }
}

void HDRepairTextFiles()
{
    if (!gHDOptions.active || !kHDFixTextFiles)
        return;
    RepairGeneralText();
    RepairCreatureTraits();
}
