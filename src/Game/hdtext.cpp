#include <string.h>

#include "hdtext.h"

#include "creaturetablerows.h"
#include "hdini.h"
#include "hdoptions.h"
#include "kb.h"
#include "kbwin.h"
#include "platform.h"
#include "resourcemanager.h"
#include "textresource.h"

#include <vector>

#ifndef WC_NO_BEST_FIT_CHARS
#define WC_NO_BEST_FIT_CHARS 0x00000400
#endif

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
    if (stricmp(gHDOptions.language.c_str(), english) == 0)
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

std::string HDTextFromUnicode(const wchar_t* text, i32 length, u32 otherCodePage)
{
    if (length <= 0)
        return std::string();
    const u32 textCodePage = static_cast<u32>(HDTextCodePage());
    // Enough for any character of a Windows code page.
    const i32 bytesPerCharacter = 2;
    const i32 capacity = bytesPerCharacter * length;
    std::vector<char> converted(capacity);
    enum { TRY_TEXT_CODE_PAGE, TRY_OTHER_CODE_PAGE, ATTEMPTS };
    for (i32 attempt = TRY_TEXT_CODE_PAGE; attempt < ATTEMPTS; ++attempt) {
        BOOL missing = FALSE;
        const i32 size = WideCharToMultiByte(
            attempt == TRY_TEXT_CODE_PAGE ? textCodePage : otherCodePage, WC_NO_BEST_FIT_CHARS,
            text, length, &converted[0], capacity, NULL, &missing);
        if (size > 0 && !missing)
            return std::string(&converted[0], size);
    }
    const i32 size = WideCharToMultiByte(textCodePage, 0, text, length,
                                         &converted[0], capacity, NULL, NULL);
    return std::string(&converted[0], size);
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
        MessageBoxA(hwndApp,
                    HDText("RunWithAB", "It looks like you are trying to launch HoMM3 HD with "
                                        "Armageddon's Blade, which HoMM3 HD is not compatible with."),
                    "Error", MB_ICONHAND);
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
        if (strnicmp(traits->GetSpreadsheet(HEADING_ROW, column), "Plural2",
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
