#ifndef HOMM3_HDTEXT_H
#define HOMM3_HDTEXT_H

#include <string>

#include "fixed_ints.h"

// HD's own interface texts. They come from the language file the
// settings choose (Language, _HD3_Data\Lang\#en.ini by default), then
// from the English file, then from the English text the caller gives:
//
//     HDText("BQ_bq", "Battle queue")
//
// The files are settings files (hdini.h) of string keys; the game's own
// texts are not among them. A language file older than this edition of
// the game expects is passed over for the English one.
const char* HDText(const char* key, const char* english);
// A number of the language file, 0 when it has none by that name.
i32 HDTextNumber(const char* key);
// The Windows code page the texts are written in (CODE_PAGE_WESTERN for
// English).
i32 HDTextCodePage();
// The Windows code pages of the Cyrillic letters and of Western Europe.
enum { CODE_PAGE_CYRILLIC = 1251, CODE_PAGE_WESTERN = 1252 };
// UTF-8 text, as the clipboard has it, in the code page the player writes in:
// the selected language's, or that of the texts above in the game's own
// language. When the page lacks one of the characters the whole text is
// written in the other page, if that has them all, else with the nearest
// characters there are.
std::string HDTextFromUtf8(const std::string& text, i32 otherCodePage);
// The other way: a text the player wrote, in UTF-8.
std::string HDTextToUtf8(const std::string& text);
// Read the language files; called once from HDStartUp.
void HDLoadTexts();

// Repair the game's own text files before the first of them is used
// (Fix.Crit.TextFilesBugs). The repaired files stay loaded.
void HDRepairTextFiles();

#endif
