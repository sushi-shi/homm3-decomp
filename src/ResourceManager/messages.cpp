#include <stdlib.h>
#include <string.h>

#include <charconv>
#include <iomanip>
#include <set>
#include <sstream>
#include <vector>

#include "messages.h"
#include "Platform/Utf8.h"

#include "Platform/Report.h"

namespace {

struct TMessage {
    utf8::View code;
    utf8::View english;
};

const TMessage kMessages[] = {
#define HOMM3_MESSAGE(code, english) { code, english },
#include "../../locales/messages.def"
#undef HOMM3_MESSAGE
};

const i32 kMessageCount = sizeof(kMessages) / sizeof(kMessages[0]);

const language::MessageCatalog* s_catalog = NULL;

using TIndex = std::map<utf8::View, utf8::View>;

// The codes in order. The registry is in the order of the game's screens.
const TIndex& index()
{
    static TIndex codes;
    if (codes.empty())
        for (i32 i = 0; i < kMessageCount; i++)
            codes[kMessages[i].code] = kMessages[i].english;
    return codes;
}

// GNU gettext's .mo, all words in the byte order of the magic number:
//
//     0   0x950412de     4  revision      8  number of strings
//     12  table of the originals          16  table of the translations
//
// A table has a length and an offset for each string. An original is the
// context, the byte 4 and the English text.
enum { MO_MAGIC = 0x950412de, MO_HEADER = 28, CONTEXT_END = 4 };

u32 wordAt(const std::string& bytes, u32 offset)
{
    if (offset > bytes.size() || bytes.size() - offset < 4)
        return 0;
    const u8* p = static_cast<const u8*>(
        static_cast<const void*>(bytes.data() + offset));
    return p[0] | static_cast<u32>(p[1]) << 8
        | static_cast<u32>(p[2]) << 16 | static_cast<u32>(p[3]) << 24;
}

bool stringAt(const std::string& bytes, u32 entry, std::string& text)
{
    u32 length = wordAt(bytes, entry);
    u32 offset = wordAt(bytes, entry + 4);
    if (offset > bytes.size() || length > bytes.size() - offset)
        return false;
    text.assign(bytes, offset, length);
    return true;
}

// A translation can reorder its arguments with %2$s, %1$d, etc.
// Width and precision on a string count characters.
struct TConversion {
    i32 argument;
    i32 width = 0;
    i32 precision = -1;
    char letter = 0;
    bool left = false;
    bool zeros = false;
    bool sign = false;
    bool alternate = false;
};

i32 number(std::string_view bytes, size_t& at)
{
    i32 result = 0;
    const auto end = std::from_chars(bytes.data() + at, bytes.data() + bytes.size(), result);
    at = end.ptr - bytes.data();
    return result;
}

TConversion readConversion(std::string_view bytes, size_t& at, i32 next)
{
    TConversion field{next};
    const auto start = at;
    const i32 position = number(bytes, at);
    if (position && at < bytes.size() && bytes[at] == '$') {
        field.argument = position - 1;
        ++at;
    } else {
        at = start;
    }
    while (at < bytes.size()) {
        const char flag = bytes[at];
        if (flag == '-') field.left = true;
        else if (flag == '0') field.zeros = true;
        else if (flag == '+') field.sign = true;
        else if (flag == '#') field.alternate = true;
        else break;
        ++at;
    }
    field.width = number(bytes, at);
    if (at < bytes.size() && bytes[at] == '.') {
        ++at;
        field.precision = number(bytes, at);
    }
    // A length modifier names a C type. The argument already has its type.
    while (at < bytes.size() && (bytes[at] == 'h' || bytes[at] == 'l'))
        ++at;
    if (at < bytes.size() && strchr("diouxXcsSfegEG", bytes[at]))
        field.letter = bytes[at++];
    return field;
}

// Both formatting and recognizing previously formatted messages walk the
// same sequence of literal spans, quoted percent signs and arguments.
template<class Emit>
utf8::Text walkFormat(utf8::View pattern, Emit emit)
{
    const auto bytes = pattern.bytes();
    utf8::Text result;
    size_t at = 0;
    i32 next = 0;
    while (at < bytes.size()) {
        const auto marker = bytes.find('%', at);
        result.append(pattern, at, marker - at);
        if (marker == std::string_view::npos)
            break;
        at = marker + 1;
        if (at < bytes.size() && bytes[at] == '%') {
            result += "%";
            ++at;
            continue;
        }
        const auto field = readConversion(bytes, at, next);
        if (field.letter && emit(result, field))
            ++next;
        else
            result.append(pattern, marker, at - marker);
    }
    return result;
}

void renderText(utf8::Text& out, const TConversion& field, utf8::View value)
{
    if (!field.width && field.precision < 0) {
        out += value;
        return;
    }
    utf8::Text part = value;
    if (field.precision >= 0)
        part.truncate(field.precision);
    const i32 padding = field.width - static_cast<i32>(part.characters());
    if (field.left)
        out += part;
    for (i32 i = 0; i < padding; ++i)
        out += " ";
    if (!field.left)
        out += part;
}

bool render(utf8::Text& out, const TConversion& field, const language::detail::Argument& value)
{
    if (field.letter == 's' || field.letter == 'S') {
        const auto* text = std::get_if<utf8::View>(&value);
        if (!text)
            return false;
        renderText(out, field, *text);
        return true;
    }
    const auto* integer = std::get_if<i64>(&value);
    if (field.letter == 'c') {
        if (!integer)
            return false;
        out.append(*integer);
        return true;
    }
    if (integer && !field.width && !field.sign && (field.letter == 'd' || field.letter == 'i')) {
        out += utf8::Text::number(*integer);
        return true;
    }
    std::ostringstream stream;
    if (field.sign)
        stream << std::showpos;
    if (field.left)
        stream << std::left;
    else if (field.zeros)
        stream << std::internal << std::setfill('0');
    if (field.alternate)
        stream << std::showbase << std::showpoint;
    if (field.letter == 'X' || field.letter == 'E' || field.letter == 'G')
        stream << std::uppercase;
    stream << std::setw(field.width);
    if (strchr("fegEG", field.letter)) {
        const auto* decimal = std::get_if<double>(&value);
        if (!decimal)
            return false;
        if (field.letter == 'f')
            stream << std::fixed;
        if (field.letter == 'e' || field.letter == 'E')
            stream << std::scientific;
        if (field.precision >= 0)
            stream << std::setprecision(field.precision);
        stream << *decimal;
    } else if (integer) {
        if (field.letter == 'x' || field.letter == 'X')
            stream << std::hex;
        if (field.letter == 'o')
            stream << std::oct;
        if (field.letter == 'd' || field.letter == 'i')
            stream << *integer;
        else
            stream << static_cast<u32>(*integer);
    } else {
        return false;
    }
    out += utf8::Text::fromBytes(stream.str());
    return true;
}

}

namespace language {

bool MessageCatalog::load(FILE* file, utf8::Text& problem)
{
    std::string bytes;
    char block[4096];
    size_t count;
    while ((count = fread(block, 1, sizeof(block), file)) > 0)
        bytes.append(block, count);
    if (bytes.size() < MO_HEADER || wordAt(bytes, 0) != static_cast<u32>(MO_MAGIC)) {
        problem = "not a gettext catalog";
        return false;
    }
    u32 strings = wordAt(bytes, 8);
    u32 originals = wordAt(bytes, 12);
    u32 translations = wordAt(bytes, 16);
    if (strings > bytes.size() / 16) {
        problem = "a damaged gettext catalog";
        return false;
    }
    for (u32 i = 0; i < strings; i++) {
        std::string original;
        std::string translation;
        if (!stringAt(bytes, originals + 8 * i, original)
                || !stringAt(bytes, translations + 8 * i, translation)) {
            problem = "a damaged gettext catalog";
            return false;
        }
        const auto text = utf8::View::parse(translation.c_str());
        if (!utf8::valid(original.c_str()) || !text) {
            problem = "the gettext catalog is not UTF-8";
            return false;
        }
        std::string::size_type end = original.find(static_cast<char>(CONTEXT_END));
        // The first entry, without a context, describes the catalog.
        if (end == std::string::npos)
            continue;
        const auto code = utf8::Text::fromBytes(original.substr(0, end));
        TIndex::const_iterator known = index().find(code);
        if (known == index().end() || original.substr(end + 1) != known->second.bytes()) {
            problem = "made for another version of the game: " + code;
            return false;
        }
        m_texts[code] = text;
    }
    return true;
}

void MessageCatalog::loadUntranslated(FILE* file)
{
    std::string line;
    i32 c;
    do {
        c = getc(file);
        if (c != EOF && c != '\n') {
            if (c != '\r')
                line += static_cast<char>(c);
            continue;
        }
        std::string::size_type tab = line.find('\t');
        if (tab != std::string::npos && line[0] != ';') {
            const auto code = utf8::Text::fromBytes(line.substr(0, tab));
            std::string reason = line.substr(tab + 1);
            tab = reason.find('\t');
            if (tab != std::string::npos) {
                std::string text;
                for (std::string::size_type i = tab + 1; i < reason.size(); i++) {
                    if (reason[i] == '\\' && i + 1 < reason.size())
                        text += reason[++i] == 'n' ? '\n' : reason[i];
                    else
                        text += reason[i];
                }
                m_english[utf8::Text::fromBytes(std::move(text))] = code;
                reason.erase(tab);
            }
            m_reasons[code] = utf8::Text::fromBytes(std::move(reason));
        }
        line.erase();
    } while (c != EOF);
}

void MessageCatalog::noteShown(utf8::View text) const
{
    TTexts::const_iterator found = m_english.find(text);
    if (found == m_english.end())
        return;
    const utf8::Text& code = found->second;
    platform::noteOnce(code.c_str(), ("shown in English: " + code + " ("
        + reason(code) + ")").c_str());
}

utf8::View MessageCatalog::find(utf8::View code) const
{
    TTexts::const_iterator found = m_texts.find(code);
    return found == m_texts.end() ? utf8::View{} : utf8::View(found->second);
}

utf8::View MessageCatalog::reason(utf8::View code) const
{
    TTexts::const_iterator found = m_reasons.find(code);
    return found == m_reasons.end() ? utf8::View{} : utf8::View(found->second);
}

void SelectMessages(const MessageCatalog* catalog)
{
    s_catalog = catalog;
}

utf8::View English(utf8::View code)
{
    TIndex::const_iterator found = index().find(code);
    if (found != index().end())
        return found->second;
    platform::reportProblem(code.c_str(), (utf8::Text("no message has the code ") + code).c_str());
    return code;
}

utf8::View Tr(utf8::View code)
{
    utf8::View english = English(code);
    if (!s_catalog)
        return english;
    utf8::View text = s_catalog->find(code);
    if (text)
        return text;
    utf8::View reason = s_catalog->reason(code);
    if (reason)
        platform::noteOnce(code.c_str(), (utf8::Text("shown in English: ") + code + " (" + reason + ")").c_str());
    else
        platform::reportProblem(code.c_str(), (utf8::Text("the language has no text for ") + code).c_str());
    return english;
}

std::vector<FormatPiece> formatPieces(utf8::View pattern)
{
    std::vector<FormatPiece> pieces;
    auto last = walkFormat(pattern, [&pieces](utf8::Text& literal, const TConversion& field) {
        pieces.push_back({std::move(literal), field.argument});
        literal.clear();
        return true;
    });
    pieces.push_back({std::move(last), -1});
    return pieces;
}

utf8::Text detail::format(utf8::View pattern, std::initializer_list<Argument> args)
{
    return walkFormat(pattern, [args](utf8::Text& out, const TConversion& field) {
        return static_cast<size_t>(field.argument) < args.size() && render(out, field, args.begin()[field.argument]);
    });
}

}
