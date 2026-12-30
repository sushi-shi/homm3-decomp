#include <string.h>

#include "hdtext.h"

#include "hdini.h"
#include "hdoptions.h"
#include "platform.h"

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
        || g_texts.GetInt("Version", 0, 0) < kHDOldestTextVersion)
        g_texts.Clear();
}

const char* HDText(const char* key, const char* english)
{
    const char* text = g_texts.GetString(key, 0, NULL);
    if (!text)
        text = g_englishTexts.GetString(key, 0, english);
    return text;
}

i32 HDTextCodePage()
{
    return g_texts.GetInt("CodePage", 0, g_englishTexts.GetInt("CodePage", 0, 1252));
}

std::string HDTextFromUnicode(const wchar_t* text, i32 length, u32 otherCodePage)
{
    if (length <= 0)
        return std::string();
    const u32 textCodePage = static_cast<u32>(HDTextCodePage());
    // Two bytes hold any character of a Windows code page.
    const i32 capacity = 2 * length;
    std::vector<char> converted(capacity);
    for (i32 attempt = 0; attempt < 2; ++attempt) {
        BOOL missing = FALSE;
        const i32 size = WideCharToMultiByte(
            attempt == 0 ? textCodePage : otherCodePage, WC_NO_BEST_FIT_CHARS,
            text, length, &converted[0], capacity, NULL, &missing);
        if (size > 0 && !missing)
            return std::string(&converted[0], size);
    }
    const i32 size = WideCharToMultiByte(textCodePage, 0, text, length,
                                         &converted[0], capacity, NULL, NULL);
    return std::string(&converted[0], size);
}
