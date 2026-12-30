#ifndef HOMM3_HDTEXT_H
#define HOMM3_HDTEXT_H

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
// The Windows code page the texts are written in (1252 for English).
i32 HDTextCodePage();
// Read the language files; called once from HDStartUp.
void HDLoadTexts();

#endif
