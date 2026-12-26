// The game's languages: English, which is built in, and the language
// packs of the languages folder (docs/localization.md). A pack replaces
// text, fonts and pictures with those of a localized release. The rules
// of the game stay Complete's in every language.
#ifndef HOMM3_LANGUAGE_H
#define HOMM3_LANGUAGE_H

#include <string>
#include <vector>

#include "fixed_ints.h"
#include "messages.h"

class CharacterSet;

namespace language {

// Text entry's conversion of a key's scan code to a character, as the
// selected language's release does it. False where it is the English one.
bool TypedKey(i32& code, i32 qualifier);

// The Windows code page of the selected language's text.
i32 CodePage();

// Where the selected language's button lies in its window, for a button
// that has not the English one's size, as Polish ones of the main menu. The
// button is drawn and pressed there. False where the English place serves.
bool PlaceOf(const char* picture, i32& x, i32& y, i32& width, i32& height);

// English is language 0.
i32 Count();
i32 Current();

// The language's name as its release writes it, in its code page.
const char* Name(i32 index);

// The language's code, such as "fr" or "zh-cn", the folder of its pack in small
// letters; "en" for English.
std::string Code(i32 index);

// A file of a language's pack, or nothing in English.
std::string FileOf(i32 index, const std::string& name);
// The same of the selected language.
std::string PackFile(const std::string& name);
// A message of the program in a language (messages.h), or in English where the
// language has none.
const char* MessageOf(i32 index, const char* code);
// The catalogs of maps in that pack.
std::vector<std::string> PackMaps();

// The characters of a double-byte code page from an installed pack, or NULL.
const CharacterSet* CharactersOf(i32 codePage);
// Whether an installed language draws this character of a code page that is not
// the selected one's.
bool DrawsForeign(i32 codePage, i32 code);
// Whether the selected language's fonts are known to draw this letter above
// 0x7F. English says no: its title font has damaged small letters with accents.
bool Draws(i32 letter);

// Switch the game's text, fonts and pictures now and remember the choice.
// Open windows show the change when they are drawn again.
bool Select(i32 index);

// Find the language packs and read the settings. From here on the
// strings compiled into the game appear in the saved language. Call it
// once the game's settings are read.
void ReadSettings();

// Select the saved language's text, fonts and pictures. Call it once the
// game has loaded its English data, from which the rules come.
void Startup();

}

#endif
