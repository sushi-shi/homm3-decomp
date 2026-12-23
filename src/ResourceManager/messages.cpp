#include <stdlib.h>
#include <string.h>

#include <set>
#include <vector>

#include "messages.h"

#include "Platform/Report.h"

namespace {

struct TMessage {
    const char* code;
    const char* english;
};

const TMessage kMessages[] = {
#define HOMM3_MESSAGE(code, english) { code, english },
#include "../../locales/messages.def"
#undef HOMM3_MESSAGE
};

const int kMessageCount = sizeof(kMessages) / sizeof(kMessages[0]);

const language::MessageCatalog* s_catalog = NULL;

typedef std::map<std::string, const char*> TIndex;

// The codes in order. The registry is in the order of the game's screens.
const TIndex& index()
{
    static TIndex codes;
    if (codes.empty())
        for (int i = 0; i < kMessageCount; i++)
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

unsigned long wordAt(const std::string& bytes, unsigned long offset)
{
    if (offset > bytes.size() || bytes.size() - offset < 4)
        return 0;
    const unsigned char* p = static_cast<const unsigned char*>(
        static_cast<const void*>(bytes.data() + offset));
    return p[0] | static_cast<unsigned long>(p[1]) << 8
        | static_cast<unsigned long>(p[2]) << 16 | static_cast<unsigned long>(p[3]) << 24;
}

bool stringAt(const std::string& bytes, unsigned long entry, std::string& text)
{
    unsigned long length = wordAt(bytes, entry);
    unsigned long offset = wordAt(bytes, entry + 4);
    if (offset > bytes.size() || length > bytes.size() - offset)
        return false;
    text.assign(bytes, offset, length);
    return true;
}

// One conversion of a format: %, an argument's number and $ if it has one,
// flags, width and precision, and the letter.
struct TConversion {
    int argument;
    std::string spec;
    char letter;
};

// Reads the conversion that starts at the % of text and gives the
// character after it.
const char* readConversion(const char* text, int next, TConversion& conversion)
{
    const char* p = text + 1;
    char* end;
    long number = strtol(p, &end, 10);
    conversion.argument = next;
    conversion.spec = "%";
    if (number > 0 && *end == '$') {
        conversion.argument = number - 1;
        p = end + 1;
    }
    while (*p && strchr("-+#0 .123456789hl", *p))
        conversion.spec += *p++;
    conversion.letter = *p;
    if (*p)
        conversion.spec += *p++;
    return p;
}

bool numbersArguments(const char* format)
{
    for (const char* p = strchr(format, '%'); p; p = strchr(p, '%')) {
        ++p;
        if (*p == '%') {
            ++p;
            continue;
        }
        const char* digits = p;
        while (*p >= '0' && *p <= '9')
            ++p;
        if (p != digits && *p == '$')
            return true;
    }
    return false;
}

}

namespace language {

bool MessageCatalog::load(FILE* file, std::string& problem)
{
    std::string bytes;
    char block[4096];
    size_t count;
    while ((count = fread(block, 1, sizeof(block), file)) > 0)
        bytes.append(block, count);
    if (bytes.size() < MO_HEADER || wordAt(bytes, 0) != static_cast<unsigned long>(MO_MAGIC)) {
        problem = "not a gettext catalog";
        return false;
    }
    unsigned long strings = wordAt(bytes, 8);
    unsigned long originals = wordAt(bytes, 12);
    unsigned long translations = wordAt(bytes, 16);
    if (strings > bytes.size() / 16) {
        problem = "a damaged gettext catalog";
        return false;
    }
    for (unsigned long i = 0; i < strings; i++) {
        std::string original;
        std::string translation;
        if (!stringAt(bytes, originals + 8 * i, original)
                || !stringAt(bytes, translations + 8 * i, translation)) {
            problem = "a damaged gettext catalog";
            return false;
        }
        std::string::size_type end = original.find(static_cast<char>(CONTEXT_END));
        // The first entry, without a context, describes the catalog.
        if (end == std::string::npos)
            continue;
        std::string code = original.substr(0, end);
        TIndex::const_iterator known = index().find(code);
        if (known == index().end() || original.substr(end + 1) != known->second) {
            problem = "made for another version of the game: " + code;
            return false;
        }
        m_texts[code] = translation;
    }
    return true;
}

void MessageCatalog::loadUntranslated(FILE* file)
{
    std::string line;
    int c;
    do {
        c = getc(file);
        if (c != EOF && c != '\n') {
            if (c != '\r')
                line += static_cast<char>(c);
            continue;
        }
        std::string::size_type tab = line.find('\t');
        if (tab != std::string::npos && line[0] != ';') {
            std::string code = line.substr(0, tab);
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
                m_english[text] = code;
                reason.erase(tab);
            }
            m_reasons[code] = reason;
        }
        line.erase();
    } while (c != EOF);
}

void MessageCatalog::noteShown(const char* text) const
{
    TTexts::const_iterator found = m_english.find(text);
    if (found == m_english.end())
        return;
    const std::string& code = found->second;
    platform::noteOnce(code.c_str(), ("shown in English: " + code + " ("
        + reason(code.c_str()) + ")").c_str());
}

const char* MessageCatalog::find(const char* code) const
{
    TTexts::const_iterator found = m_texts.find(code);
    return found == m_texts.end() ? NULL : found->second.c_str();
}

const char* MessageCatalog::reason(const char* code) const
{
    TTexts::const_iterator found = m_reasons.find(code);
    return found == m_reasons.end() ? NULL : found->second.c_str();
}

void SelectMessages(const MessageCatalog* catalog)
{
    s_catalog = catalog;
}

const char* English(const char* code)
{
    TIndex::const_iterator found = index().find(code);
    if (found != index().end())
        return found->second;
    platform::reportProblem(code, (std::string("no message has the code ") + code).c_str());
    return code;
}

const char* Tr(const char* code)
{
    const char* english = English(code);
    if (!s_catalog)
        return english;
    const char* text = s_catalog->find(code);
    if (text)
        return text;
    const char* reason = s_catalog->reason(code);
    if (reason)
        platform::noteOnce(code, (std::string("shown in English: ") + code + " (" + reason + ")").c_str());
    else
        platform::reportProblem(code, (std::string("the language has no text for ") + code).c_str());
    return english;
}

int FormatTextList(char* buffer, const char* format, va_list arguments)
{
    if (!numbersArguments(format))
        return vsprintf(buffer, format, arguments);

    // The arguments come in the order the game passes them, so their
    // kinds are needed before the first can be placed.
    std::vector<char> kinds;
    TConversion conversion;
    const char* p = format;
    int next = 0;
    while ((p = strchr(p, '%')) != NULL) {
        if (p[1] == '%') {
            p += 2;
            continue;
        }
        p = readConversion(p, next++, conversion);
        if (conversion.argument >= static_cast<int>(kinds.size()))
            kinds.resize(conversion.argument + 1, 'd');
        kinds[conversion.argument] = conversion.letter;
    }
    std::vector<int> numbers(kinds.size());
    std::vector<const char*> strings(kinds.size());
    for (unsigned i = 0; i < kinds.size(); i++) {
        if (kinds[i] == 's')
            strings[i] = va_arg(arguments, const char*);
        else
            numbers[i] = va_arg(arguments, int);
    }

    char* out = buffer;
    next = 0;
    for (p = format; *p; ) {
        if (*p != '%') {
            *out++ = *p++;
        } else if (p[1] == '%') {
            *out++ = '%';
            p += 2;
        } else {
            p = readConversion(p, next++, conversion);
            if (conversion.letter == 's')
                out += sprintf(out, conversion.spec.c_str(), strings[conversion.argument]);
            else
                out += sprintf(out, conversion.spec.c_str(), numbers[conversion.argument]);
        }
    }
    *out = 0;
    return out - buffer;
}

int FormatText(char* buffer, const char* format, ...)
{
    va_list arguments;
    va_start(arguments, format);
    int count = FormatTextList(buffer, format, arguments);
    va_end(arguments);
    return count;
}

}
