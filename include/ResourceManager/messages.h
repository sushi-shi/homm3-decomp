#ifndef HOMM3_MESSAGES_H
#define HOMM3_MESSAGES_H

#include <initializer_list>
#include <type_traits>
#include <variant>
#include <vector>
#include <stdio.h>

#include <map>
#include <string>

#include "Platform/Utf8.h"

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
utf8::View Tr(utf8::View code);

// The English text, whatever the language.
utf8::View English(utf8::View code);

// A translated format can number its arguments, e.g. "%2$s %1$02d".
// Keep the type of every argument until its conversion is rendered.
namespace detail {
using Argument = std::variant<utf8::View, i64, double>;
inline Argument argument(utf8::View text) { return text; }
template<class T, std::enable_if_t<std::is_arithmetic_v<T> || std::is_enum_v<T>, int> = 0>
Argument argument(T number)
{
    if constexpr (std::is_floating_point_v<T>)
        return static_cast<double>(number);
    else
        return static_cast<i64>(number);
}
utf8::Text format(utf8::View pattern, std::initializer_list<Argument> args);
}

template<class... Args>
utf8::Text FormatText(utf8::View pattern, Args&&... args)
{
    return detail::format(pattern, {detail::argument(std::forward<Args>(args))...});
}

// Recognizing a formatted message uses the same numbered conversions.
struct FormatPiece {
    utf8::Text literal;
    i32 argument; // zero-based, -1 for the trailing literal
};
std::vector<FormatPiece> formatPieces(utf8::View pattern);

// The messages of a language pack: messages.mo, in GNU gettext's binary
// form with the code as context, and untranslated.txt, what stays English:
//
//     code<TAB>reason                  a message
//     code<TAB>reason<TAB>English      a text of the game's text files, with
//                                      \\n for a line break
class MessageCatalog {
public:
    // False, with a line for the player, when the file is not a catalog.
    bool load(FILE* file, utf8::Text& problem);
    void loadUntranslated(FILE* file);

    utf8::View find(utf8::View code) const;
    // Why the release has no text for the code, or NULL.
    utf8::View reason(utf8::View code) const;
    // Notes, once, that a text of the text files is shown in English.
    void noteShown(utf8::View text) const;

private:
    using TTexts = std::map<utf8::Text, utf8::Text, std::less<>>;
    TTexts m_texts;
    TTexts m_reasons;
    // The English texts, each with its code.
    TTexts m_english;
};

// The catalog Tr answers from, or NULL for English.
void SelectMessages(const MessageCatalog* catalog);

}

#endif
