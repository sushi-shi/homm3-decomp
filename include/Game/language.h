// The game's languages: English, which is built in, and the language
// packs of the languages folder (docs/localization.md). A pack replaces
// text, fonts and pictures with those of a localized release. The rules
// of the game stay Complete's in every language.
#ifndef HOMM3_LANGUAGE_H
#define HOMM3_LANGUAGE_H

namespace language {

// The selected pack's translation of a string compiled into the game,
// or the string itself in English or when the pack has none for it.
// The result lives as long as the game.
const char* Tr(const char* english);

// Text entry's conversion of a key's scan code to a character, as the
// selected language's release does it. False where it is the English one.
bool TypedKey(int& code, int qualifier);

// The Windows code page of the selected language's text.
int CodePage();

// English is language 0.
int Count();
int Current();

// The language's name as its release writes it, in its code page.
const char* Name(int index);

// Switch the game's text, fonts and pictures now and remember the choice.
// Open windows show the change when they are drawn again.
bool Select(int index);

// Find the language packs and read the settings. From here on the
// strings compiled into the game appear in the saved language. Call it
// once the game's settings are read.
void ReadSettings();

// Select the saved language's text, fonts and pictures. Call it once the
// game has loaded its English data, from which the rules come.
void Startup();

}

#endif
