#ifndef HOMM3_MESSAGES_H
#define HOMM3_MESSAGES_H

#include <stdarg.h>
#include <stdio.h>

#include <map>
#include <string>

#include "fixed_ints.h"

// The text compiled into the game. Sources name a message by its code, and
// locales/messages.def holds its English text, the only copy:
//
//     code   "combat.luck.always"
//     English                        "%s are always lucky"
//     a pack's messages.mo           the release's text for that code
//
// Text of the game's own text files is not here: its place in the file is
// its code (docs/localization.md).

// Marks a code that a table keeps for a later language::Tr.
#define HOMM3_CODE(code) code

namespace language {

// The selected language's text of a message, or its English text. A
// language that has none for it is reported, once for each code, unless
// its pack gives the reason. The result lives as long as the game.
const char* Tr(const char* code);

// The English text, whatever the language.
const char* English(const char* code);

// sprintf, for text a language may order in its own way. Beside the usual
// conversions the format may number its arguments:
//
//     English    "Level %d %s"        level, class
//     Buka's     "%2$s %1$d ..."      the same arguments, class first
//
// Visual C++'s printf cannot. Arguments are ints and strings.
i32 FormatText(char* buffer, const char* format, ...);
i32 FormatTextList(char* buffer, const char* format, va_list arguments);

// The messages of a language pack: messages.mo, in GNU gettext's binary
// form with the code as context, and untranslated.txt, what stays English:
//
//     code<TAB>reason                  a message
//     code<TAB>reason<TAB>English      a text of the game's text files, with
//                                      \\n for a line break
class MessageCatalog {
public:
    // False, with a line for the player, when the file is not a catalog.
    bool load(FILE* file, std::string& problem);
    void loadUntranslated(FILE* file);

    const char* find(const char* code) const;
    // Why the release has no text for the code, or NULL.
    const char* reason(const char* code) const;
    // Notes, once, that a text of the text files is shown in English.
    void noteShown(const char* text) const;

private:
    typedef std::map<std::string, std::string> TTexts;
    TTexts m_texts;
    TTexts m_reasons;
    // The English texts, each with its code.
    TTexts m_english;
};

// The catalog Tr answers from, or NULL for English.
void SelectMessages(const MessageCatalog* catalog);

}

#endif
