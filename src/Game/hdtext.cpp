#include <string.h>

#include "hdtext.h"

#include "hdini.h"
#include "hdoptions.h"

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
