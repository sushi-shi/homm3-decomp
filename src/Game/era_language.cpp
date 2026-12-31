#include "platform.h"
#include "includes.h"
#include "charset.h"
#include "codepage.h"
#include "expansion.h"
#include "font.h"
#include "language.h"
#include "mapcodepage.h"
#include "text_compare.h"
#include "Platform/CodePages.h"
#include "Platform/Folder.h"
#include "Platform/Settings.h"
#include "resourcemanager.h"
#include "textresource.h"
#include "misc.h"
#include "era.h"
#include "era_language.h"
#include "era_wog_text.h"
#include "era_options_window.h"
#include "era_profile.h"
#include "era_window.h"

#include <map>
#include <set>
#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace Era {
namespace {
// The rows of the message table that have no place in Wog::Message.
enum { LanguageMark = 0, LastCurseInOrder = 40, FirstEmissarySkill = 55, FirstCurse = 80, LaterCurses = 90 };

const char* messageRow(int row)
{
    static TSpreadsheetResource* messages;
    if (!messages) {
        messages = ResourceManager::ExpansionSheet("zmess00.txt");
        if (!messages) {
            report("The installed WoG message table zmess00.txt is missing.");
            return "";
        }
    }
    if (row < 0 || row >= messages->GetNumberOfRows() || !messages->GetNumberOfColumns(row))
        return "";
    return messages->GetRow(row)[0];
}
}

const char* wogText(Wog::Message message) { return messageRow(message); }

namespace Wog {
const char* emissarySkill(int kind) { return messageRow(FirstEmissarySkill + kind); }

// FillCurseStruct (0x754F71) skips ten rows after curse 40.
const char* curseName(int kind) { return messageRow(kind + (kind > LastCurseInOrder ? LaterCurses : FirstCurse)); }

const char* powerStoneName(int subtype) { return messageRow(PyramidName + subtype); }

// ZMESS00.TXT selects the matching block of SpDescr.txt (0x703F43-0x703F9A).
bool russianSpellDescriptions() { return messageRow(LanguageMark)[0] == 'R'; }
}

namespace {

typedef std::map<std::string, std::string> Texts;

void appendUnicode(std::string& text, unsigned code)
{
    if (code < 0x80) {
        text += static_cast<char>(code);
    } else if (code < 0x800) {
        text += static_cast<char>(0xc0 | code >> 6);
        text += static_cast<char>(0x80 | (code & 0x3f));
    } else {
        text += static_cast<char>(0xe0 | code >> 12);
        text += static_cast<char>(0x80 | (code >> 6 & 0x3f));
        text += static_cast<char>(0x80 | (code & 0x3f));
    }
}

// Reads the values of a JSON text by their place, such as "help.wog.hotkeys.0.keys".
// The files of the mods have comments, commas behind the last element and, in one of
// them, no comma between two elements. The original's reader accepts all three.
class JsonReader {
    const char* m_at;
    Texts& m_texts;
    bool m_good;

    void space()
    {
        for (;;) {
            while (*m_at && static_cast<unsigned char>(*m_at) <= ' ')
                ++m_at;
            if (!strncmp(m_at, "//", 2)) {
                m_at += strcspn(m_at, "\n");
            } else if (!strncmp(m_at, "/*", 2)) {
                const char* end = strstr(m_at + 2, "*/");
                m_at = end ? end + 2 : m_at + strlen(m_at);
            } else {
                return;
            }
        }
    }

    // Begins at the first quotation mark and ends behind the last.
    std::string quoted()
    {
        std::string text;
        for (++m_at; *m_at && *m_at != '"'; ++m_at) {
            if (*m_at != '\\') {
                text += *m_at;
                continue;
            }
            // era.dll Json.strSpecialChars, 0x437996. Keep control characters
            // as data so exporting a translation and reading it back is lossless.
            switch (*++m_at) {
            case 'b': text += '\b'; break;
            case 'f': text += '\f'; break;
            case 'n': text += '\n'; break;
            case 'r': text += '\r'; break;
            case 't': text += '\t'; break;
            case '"': case '\'': case '\\': case '/': text += *m_at; break;
            case 'u': {
                unsigned code = 0;
                int digits = 0;
                while (digits < 4 && isxdigit(static_cast<unsigned char>(m_at[1]))) {
                    const char c = *++m_at;
                    code = code * 16 + (isdigit(static_cast<unsigned char>(c)) ? c - '0' : tolower(c) - 'a' + 10);
                    ++digits;
                }
                m_good = digits == 4;
                appendUnicode(text, code);
                break;
            }
            default:
                m_good = false;
            }
            if (!m_good)
                return text;
        }
        if (*m_at)
            ++m_at;
        else
            m_good = false;
        return text;
    }

    void list(const std::string& place, char close, int depth)
    {
        ++m_at;
        for (int i = 0; m_good; ++i) {
            space();
            if (*m_at == close) {
                ++m_at;
                return;
            }
            std::string name;
            if (close == ']') {
                char number[12];
                sprintf(number, "%d", i);
                name = number;
            } else {
                m_good = *m_at == '"';
                if (m_good)
                    name = quoted();
                space();
                if (!m_good || *m_at != ':') {
                    m_good = false;
                    return;
                }
                ++m_at;
            }
            value(place.empty() ? name : place + "." + name, depth + 1);
            space();
            if (*m_at == ',')
                ++m_at;
            else if (!*m_at)
                m_good = false;
        }
    }

    void value(const std::string& place, int depth)
    {
        if (depth > 64) {
            m_good = false;
            return;
        }
        space();
        if (*m_at == '"') {
            const std::string text = quoted();
            if (m_good)
                m_texts.insert(Texts::value_type(place, text));
        } else if (*m_at == '{') {
            list(place, '}', depth);
        } else if (*m_at == '[') {
            list(place, ']', depth);
        } else {
            const char* start = m_at;
            while (isalnum(static_cast<unsigned char>(*m_at)) || (*m_at && strchr("+-.", *m_at)))
                ++m_at;
            m_good = m_at != start;
            const std::string word(start, m_at);
            // Trans.ProcessBox at 0x488D98 skips TlkJSONnull (type 4,
            // 0x436940). A missing array item still consumes its index.
            if (m_good && word != "null")
                m_texts.insert(Texts::value_type(place, word == "true" ? "1" : word == "false" ? "0" : word));
        }
    }

public:
    JsonReader(const char* text, Texts& texts) : m_at(text), m_texts(texts), m_good(true) {}
    bool read()
    {
        value("", 0);
        return m_good;
    }
};

// The code page of a single byte above 0x7f in the fonts of now. The fonts of the mods have
// Cyrillic letters there; those of a language pack go before them.
int letterPage()
{
    return language::Current() == 0 && ResourceManager::ModsOpen() ? codepage::CYRILLIC : language::CodePage();
}

// Changes with them.
int fontsOfNow() { return 2 * language::Current() + ResourceManager::ModsOpen(); }

// The bytes that draw a character: of these fonts, or else of a language that has it.
std::string drawnLetter(int character)
{
    if (letterPage() == language::CodePage())
        return language::maptext::bytesOf(character);
    if (const int letter = platform::byteOfCharacter(letterPage(), character))
        return std::string(1, static_cast<char>(letter));
    const int western = platform::byteOfCharacter(codepage::WESTERN, character);
    return western ? CharacterSet::foreign(codepage::WESTERN, western) : language::maptext::bytesOf(character);
}

// A UTF-8 text in the letters of the game. One that no font has becomes "?".
std::string drawn(const std::string& text)
{
    std::string result;
    for (const char* at = text.c_str(); *at;) {
        const int character = codepage::nextCharacter(at);
        if (character >= 0 && character < 0x80) {
            result += static_cast<char>(character);
            continue;
        }
        const std::string letter = character < 0 ? std::string() : drawnLetter(character);
        result += letter.empty() ? "?" : letter;
    }
    return result;
}

// A profile can leave a mod's files mounted while its scripts are off.
// Keep the source alongside each definition. The next mod can then
// supply a setting when the first one is inactive.
struct Definition {
    std::string text;
    const char* mod;
    Definition(const std::string& value, const char* owner) : text(value), mod(owner) {}
};
typedef std::multimap<std::string, Definition> Dictionary;
const char* retained(const std::string& value);

// The files are UTF-8. The values get the letters of the game one by one: the second byte of
// a Chinese letter may be a backslash.
void readTexts(const std::string& path, Dictionary& texts, const char* mod)
{
    std::string bytes;
    if (!readFile(path.c_str(), bytes)) {
        report(("Cannot open the texts " + path).c_str());
        return;
    }
    const char* start = bytes.c_str();
    if (!strncmp(start, "\xef\xbb\xbf", 3))
        start += 3;
    Texts found;
    if (!JsonReader(start, found).read())
        report(("Cannot read the texts " + path).c_str());
    for (Texts::const_iterator text = found.begin(); text != found.end(); ++text)
        texts.insert(texts.upper_bound(text->first),
                     Dictionary::value_type(text->first, Definition(drawn(text->second), mod)));
}

void findNames(const std::string& pattern, bool folders, std::set<std::string>& names)
{
    platform::FoundFile found;
    const intptr_t search = platform::findFirst(pattern.c_str(), &found);
    if (search == -1)
        return;
    do {
        if (found.directory == folders && found.name[0] != '.')
            names.insert(found.name);
    } while (platform::findNext(search, &found));
    platform::closeFind(search);
}

// Where the folder "Mods" is: with the pictures of the mods, or with the game.
std::vector<std::string> roots()
{
    std::vector<std::string> result;
    if (ResourceManager::ExpansionDirectory())
        result.push_back(std::string(ResourceManager::ExpansionDirectory()) + "/");
    result.push_back("");
    return result;
}

void readFolder(const std::string& folder, Dictionary& texts, const char* mod = "")
{
    std::set<std::string> files;
    findNames(folder + "*.json", false, files);
    for (std::set<std::string>::const_iterator file = files.begin(); file != files.end(); ++file) {
        // The resource pack includes optional mods even for a profile without
        // their scripts. The 446 hero fields in this file are already in
        // ac_data and classTemplates installs and restores them with the mod.
        if (!compareIgnoringCase(mod, "Advanced Classes Mod") &&
            !compareIgnoringCase(file->c_str(), "heroesStartingParameters.json"))
            continue;
        readTexts(folder + *file, texts, retained(mod));
    }
}

// Trans.ProcessBox, era.dll 0x488DA4, keeps the first file with a given key.
// The base WoG folder is first in default_mod_list.txt, hence lowest priority.
// Every conflicting key in 2.306 is between it and a mod above it (WoG
// Scripts and ERA Scripts supply the option pages, for example).
void readFolders(const std::string& below, Dictionary& texts)
{
    const std::vector<std::string> places = roots();
    for (int i = int(places.size()) - 1; i >= 0; --i) {
        readFolder(places[i] + "Lang\\" + below, texts);
        std::set<std::string> mods;
        findNames(places[i] + "Mods\\*", true, mods);
        std::string base;
        for (std::set<std::string>::const_iterator mod = mods.begin(); mod != mods.end(); ++mod) {
            if (!compareIgnoringCase(mod->c_str(), "WoG"))
                base = *mod;
            else
                readFolder(places[i] + "Mods\\" + *mod + "\\Lang\\" + below, texts, mod->c_str());
        }
        if (!base.empty())
            readFolder(places[i] + "Mods\\" + base + "\\Lang\\" + below, texts, base.c_str());
    }
    // A mod need not supply translations. modText reports a required key
    // when it is absent from both the selected language and the common files.
}

// Only texts handed to the game have to survive a reload. Old tables, open windows
// and scripts may still have the pointers after changing languages several times.
const char* retained(const std::string& value)
{
    static std::set<std::string> strings;
    return strings.insert(value).first->c_str();
}

// WoG native dialogs loads the table through GetText. Use the same row
// reader, including its initial blank row, for this optional loose file.
void readDialogTexts(std::vector<std::string>& texts)
{
    enum { LastDialogText = 102 };
    texts.clear();
    const std::vector<std::string> places = roots();
    for (int i = int(places.size()) - 1; i >= 0; --i) {
        const char* const folders[] = { "Data", "Mods\\WoG\\Data" };
        for (int j = 0; j < 2; ++j) {
            const std::string path = places[i] + folders[j] + "\\zvs\\Lib1.res\\txtres.txt";
            std::string bytes;
            if (!readFile(path.c_str(), bytes))
                continue;
            // TTextResource steps over two bytes after each carriage return.
            if (bytes.size() > 65536 || bytes.find('\0') != std::string::npos)
                continue;
            size_t end = bytes.find('\r');
            while (end != std::string::npos && end + 1 < bytes.size() && bytes[end + 1] == '\n')
                end = bytes.find('\r', end + 2);
            if (end != std::string::npos)
                continue;
            TTextResource table("txtres.txt", int(bytes.size()), bytes.c_str());
            for (int row = 0; row < table.GetNumberOfStrings() && row <= LastDialogText; ++row)
                texts.push_back(table[row]);
            return;
        }
    }
}

struct Language {
    std::string code;
    int fonts;           // whose letters the texts have
    Dictionary common;   // of "Lang"
    Dictionary own;      // of its own folder. They go first
    std::vector<std::string> dialogs;
};

Language* readLanguage(std::string code)
{
    static Language active;
    active.code = code;
    active.fonts = fontsOfNow();
    active.common.clear();
    active.own.clear();
    readDialogTexts(active.dialogs);
    readFolders("", active.common);
    readFolders(code + "\\", active.own);
    return &active;
}

// The name of a folder: one to twenty letters or "_" (0x1000de20).
bool goodCode(const std::string& code)
{
    for (unsigned i = 0; i < code.size(); ++i) {
        const char c = code[i];
        if (!(c >= 'a' && c <= 'z') && !(c >= 'A' && c <= 'Z') && c != '_')
            return false;
    }
    return !code.empty() && code.size() <= 20;
}

Language* s_language;

// The setting "Language" is that of the game itself (language.cpp).
const char* const KeptLanguage = "ERA Language";

const Language& chosenLanguage()
{
    if (!s_language) {
        // OnLoadEraSettings at 0x489460 defaults the language to "en".
        std::string code = keptText(KeptLanguage);
        if (code.empty())
            code = "en";
        if (!goodCode(code)) {
            report(("The kept language " + code + " is not valid. The texts are English").c_str());
            code = "en";
        }
        s_language = readLanguage(code);
    } else if (s_language->fonts != fontsOfNow()) {
        s_language = readLanguage(s_language->code);
    }
    return *s_language;
}

const std::string* lookup(const Dictionary& texts, const std::string& place, const char* skip)
{
    for (Dictionary::const_iterator at = texts.lower_bound(place); at != texts.end() && at->first == place; ++at)
        if (!skip || compareIgnoringCase(at->second.mod, skip))
            return &at->second.text;
    return NULL;
}

const std::string* findText(const std::string& place, const char* skip = NULL)
{
    const Language& language = chosenLanguage();
    const std::string* found = lookup(language.own, place, skip);
    return found ? found : lookup(language.common, place, skip);
}

void addNames(const Dictionary& texts, const std::string& start, std::set<std::string>& names)
{
    for (Dictionary::const_iterator at = texts.lower_bound(start);
         at != texts.end() && !at->first.compare(0, start.size(), start); ++at)
        names.insert(at->first.substr(start.size(), at->first.find('.', start.size()) - start.size()));
}

// The menu knows the 184 languages at 0x10028C80. A different folder name such as "cn"
// enters the list only as an alternative to one of these ISO codes.
bool standardCode(const std::string& code)
{
    static const char codes[] =
        "aa ab ae af ak am an ar as av ay az ba be bg bh bi bm bn bo br bs ca ce ch co cr cs cu cv cy da de dv dz "
        "ee el en eo es et eu fa ff fi fj fo fr fy ga gd gl gn gu gv ha he hi ho hr ht hu hy hz ia id ie ig ii ik "
        "io is it iu ja jv ka kg ki kj kk kl km kn ko kr ks ku kv kw ky la lb lg li ln lo lt lu lv mg mh mi mk ml "
        "mn mr ms mt my na nb nd ne ng nl nn no nr nv ny oc oj om or os pa pi pl ps pt qu rm rn ro ru rw sa sc sd "
        "se sg si sk sl sm sn so sq sr ss st su sv sw ta te tg th ti tk tl tn to tr ts tt tw ty ug uk ur uz ve vi "
        "vo wa wo xh yi yo za zh zu";
    return code.size() == 2 && goodCode(code) && strstr(codes, code.c_str());
}

}

const std::string& modLanguage() { return chosenLanguage().code; }

std::string unicodeText(const char* text)
{
    std::string result;
    for (int length; (length = CharacterSet::length(text)) > 0; text += length) {
        int code = 0;
        for (int i = 0; i < length; ++i)
            code = code << 8 | static_cast<unsigned char>(text[i]);
        // A single letter of another language leaves the place of the first of two bytes empty.
        if (length == 2 && static_cast<unsigned char>(text[0]) < 0x80)
            code = static_cast<unsigned char>(text[0]) << 16 | static_cast<unsigned char>(text[1]);
        unsigned character;
        if (CharacterSet::isWide(code)) {
            const CharacterSet* letters = CharacterSet::setOf(code);
            character = letters ? letters->unicode(code & 0xffff) : 0;
        } else {
            character = platform::characterOfByte(
                CharacterSet::isForeign(code) ? CharacterSet::foreignPage(code) : letterPage(),
                static_cast<u8>(code));
        }
        appendUnicode(result, character ? character : '?');
    }
    return result;
}

std::string featureDescription(const std::string& header)
{
    Texts fields;
    if (header.empty() || !JsonReader(header.c_str(), fields).read())
        return "";
    std::string body = fields["description"];
    if (body.size() > 220)
        return "";
    // These are plain labels. Do not interpret font tags or images from
    // a description. Convert each time in case the player changed language.
    for (unsigned i = 0; i < body.size(); ++i)
        if (body[i] == '{' || body[i] == '}' || static_cast<unsigned char>(body[i]) < 32)
            body[i] = ' ';
    return drawn(body);
}

// 0x1000cea0: the codes of ISO 639-1. A text may give one of them another name for its folder,
// as "cn" for "zh".
std::vector<ModLanguage> modLanguages()
{
    std::vector<ModLanguage> result;
    const std::string list = "era.locale.list.";
    const std::vector<std::string> codes = modNames("era.locale.list");
    std::set<std::string> folders;
    unsigned i;
    for (i = 0; i < codes.size(); ++i)
        if (standardCode(codes[i]) && hasModText(list + codes[i] + ".alternative"))
            folders.insert(modText(list + codes[i] + ".alternative"));
    for (i = 0; i < codes.size(); ++i) {
        if (!standardCode(codes[i]) || folders.count(codes[i]))
            continue;
        ModLanguage one;
        one.code = codes[i];
        if (hasModText(list + codes[i] + ".alternative")) {
            one.code = modText(list + codes[i] + ".alternative");
            if (!goodCode(one.code)) {
                report(fillText(modText("era.locale.error.alternative"), codes[i], one.code).c_str());
                continue;
            }
        }
        const char* name = findModText(list + one.code + ".name");
        if (!name || !*name)
            continue;
        one.name = name;
        result.push_back(one);
    }
    return result;
}

bool setModLanguage(const ModLanguage& chosen)
{
    if (!installed() || !goodCode(chosen.code) || !keepText(KeptLanguage, chosen.code))
        return false;
    s_language = readLanguage(chosen.code);
    return true;
}

const char* translatedText(const std::string& place)
{
    const std::string* found = lookup(chosenLanguage().own, place, NULL);
    return found ? retained(*found) : NULL;
}

const char* findModText(const std::string& place)
{
    const std::string* text = findText(place);
    return text ? retained(*text) : NULL;
}

const char* dialogText(unsigned row, const char* fallback)
{
    const std::vector<std::string>& texts = chosenLanguage().dialogs;
    return row < texts.size() ? retained(texts[row]) : fallback;
}

// WoG native dialogs reads these at language load. Keep the names with
// the language so a reload also refreshes subsequent windows.
const char* dialogFont(DialogFont face)
{
    static const char* const places[] = {
        "wnd.fonts.small_font", "wnd.fonts.med_font", "wnd.fonts.big_font"
    };
    static const char* const defaults[] = { "smalfont.fnt", "medfont2.fnt", "bigfont2.fnt" };
    const char* name = findModText(places[face]);
    if (name && compareIgnoringCase(name, defaults[face]) && ResourceManager::HasFont(name))
        return name;
    return defaults[face];
}

bool hasModText(const std::string& place) { return findText(place) != NULL; }

const char* modText(const std::string& place)
{
    const char* found = findModText(place);
    if (found)
        return found;
    static std::set<std::string> missing;
    if (missing.insert(place).second)
        report(("No file of the mods has the text " + place).c_str());
    return missing.find(place)->c_str();
}

const char* modText(const char* place) { return modText(std::string(place)); }

// EraJS::readInt and AtEnd (0x10001E10, 0x10001DE0) accept space
// around a decimal integer and reject overflow or trailing text.
// The place reader also accepts an explicit hexadecimal prefix.
bool parseModNumber(const char* text, int& number)
{
    if (!text)
        return false;
    while (isspace(static_cast<unsigned char>(*text)))
        ++text;
    const int base = text[0] == '0' && (text[1] == 'x' || text[1] == 'X') ? 16 : 10;
    char* end;
    errno = 0;
    const long long value = strtoll(text, &end, base);
    if (errno == ERANGE || end == text || value < INT_MIN || value > INT_MAX)
        return false;
    while (isspace(static_cast<unsigned char>(*end)))
        ++end;
    if (*end)
        return false;
    number = int(value);
    return true;
}

int modNumber(const std::string& place, int otherwise, const char* skip)
{
    const std::string* found = findText(place, skip);
    int number;
    return found && parseModNumber(found->c_str(), number) ? number : otherwise;
}

static std::string fillFields(const std::string& form, const std::string* const* values, int count)
{
    std::string result;
    int next = 0;
    for (unsigned i = 0; i < form.size(); ++i) {
        if (form[i] == '%' && i + 1 < form.size() && form[i + 1] == '%') {
            result += '%';
            ++i;
            continue;
        }
        const bool mark = form[i] == '%' && i + 1 < form.size() &&
                          (form[i + 1] == 's' || form[i + 1] == 'd' || form[i + 1] == 'i');
        if (mark && next < count) {
            result += *values[next++];
            ++i;
        } else {
            result += form[i];
        }
    }
    return result;
}

std::string fillText(const std::string& form, const std::string& a, const std::string& b, const std::string& c)
{
    const std::string* values[] = { &a, &b, &c };
    return fillFields(form, values, 3);
}

std::string fillText(const std::string& form, const std::string& a, const std::string& b,
                     const std::string& c, const std::string& d, const std::string& e)
{
    const std::string* values[] = { &a, &b, &c, &d, &e };
    return fillFields(form, values, 5);
}

std::string numberText(int value)
{
    char text[12];
    sprintf(text, "%d", value);
    return text;
}

std::vector<std::string> modNames(const std::string& place)
{
    std::set<std::string> names;
    addNames(chosenLanguage().common, place + ".", names);
    addNames(chosenLanguage().own, place + ".", names);
    std::vector<std::string> result;
    for (std::set<std::string>::const_iterator name = names.begin(); name != names.end(); ++name)
        result.push_back(*name);
    return result;
}

std::vector<std::string> installedMods()
{
    std::set<std::string> mods;
    const std::vector<std::string> places = roots();
    for (unsigned i = 0; i < places.size(); ++i)
        findNames(places[i] + "Mods\\*", true, mods);
    std::vector<std::string> result;
    for (std::set<std::string>::const_iterator mod = mods.begin(); mod != mods.end(); ++mod)
        result.push_back(*mod);
    return result;
}

std::vector<std::string> pluginNames(const std::string& folder, const std::string& directory)
{
    std::set<std::string> files;
    const std::vector<std::string> places = roots();
    for (unsigned i = 0; i < places.size(); ++i)
        findNames(places[i] + "Mods/" + folder + "/" + directory + "/*", false, files);
    std::vector<std::string> result;
    for (std::set<std::string>::const_iterator file = files.begin(); file != files.end(); ++file) {
        const char* ext = strrchr(file->c_str(), '.');
        if (ext && (!compareIgnoringCase(ext, ".era") || !compareIgnoringCase(ext, ".dll") ||
                    !compareIgnoringCase(ext, ".bin")))
            result.push_back(*file);
    }
    return result;
}

// ------------------------------------------------------------ tags

static bool hexColor(const std::string& name, unsigned& rgb)
{
    if (name.size() != 6 && name.size() != 8)
        return false;
    char* end;
    rgb = strtoul(name.c_str(), &end, 16) & 0xffffff;
    return !*end;
}

// "name.def:0:5 valign=top", the group and the frame may be missing.
static std::string pictureTag(const std::string& tag)
{
    const std::string file = tag.substr(0, tag.find_first_of(": "));
    int group = 0, frame = 0;
    std::string style;
    if (file.size() < tag.size()) {
        const char* rest = tag.c_str() + file.size();
        const int numbers = sscanf(rest, ":%d:%d", &group, &frame);
        if (numbers == 1) {     // the only number is the frame
            frame = group;
            group = 0;
        }
        const char* blank = strchr(rest, ' ');
        if (blank)
            style = blank + 1;
    }
    const std::string text = font::PictureText(file.c_str(), group, frame, style.c_str());
    if (text.empty())
        report(("The picture " + tag + " in a text is missing").c_str());
    return text;
}

std::string richText(const std::string& text)
{
    std::string result;
    for (unsigned at = 0; at < text.size(); ++at) {
        const std::string::size_type end = text.compare(at, 2, "{~") ? std::string::npos : text.find('}', at);
        if (end == std::string::npos) {
            result += text[at];
            continue;
        }
        const std::string tag = text.substr(at + 2, end - at - 2);
        unsigned rgb;
        if (!tag.compare(0, 1, ">"))
            result += pictureTag(tag.substr(1));
        else if (tag.find("align=center") != std::string::npos)
            result += font::AlignmentText(font::CENTER_JUSTIFIED);
        else if (tag.find("align=right") != std::string::npos)
            result += font::AlignmentText(font::RIGHT_JUSTIFIED);
        else if (tag.find("align=left") != std::string::npos)
            result += font::AlignmentText(font::LEFT_JUSTIFIED);
        else if (hexColor(tag, rgb)) {
            const std::string color = font::ColorText(rgb);
            if (color.empty())
                report(("The texts use too many colours for " + tag).c_str());
            result += color.empty() ? colorTags("{~white}") : color;
        } else
            result += colorTags(text.substr(at, end + 1 - at).c_str());
        at = end;
    }
    return result;
}

std::string richText(const char* text) { return richText(std::string(text)); }

// ------------------------------------------------------------ kept values

int keptNumber(const char* name, int otherwise)
{
    platform::Settings key;
    if (!openPreferences(&key))
        return otherwise;
    i32 found;
    u32 size = sizeof(found);
    const bool number = !platform::settingIsText(key, name) && platform::readSetting(key, name, &found, &size) &&
                        size == sizeof(found);
    platform::closeSettings(key);
    return number ? found : otherwise;
}

static bool openToKeep(const char* name, platform::Settings* key)
{
    if (openPreferences(key, true))
        return true;
    report((std::string("Cannot keep the setting ") + name).c_str());
    return false;
}

bool keepNumber(const char* name, int value)
{
    platform::Settings key;
    if (!openToKeep(name, &key))
        return false;
    platform::writeNumber(key, name, &value);
    platform::closeSettings(key);
    return true;
}

std::string keptText(const char* name)
{
    platform::Settings key;
    if (!openPreferences(&key))
        return "";
    char text[256];
    memset(text, 0, sizeof(text));
    u32 size = sizeof(text) - 1;
    const bool found = platform::settingIsText(key, name) && platform::readSetting(key, name, text, &size);
    platform::closeSettings(key);
    return found ? text : "";
}

bool keepText(const char* name, const std::string& value)
{
    platform::Settings key;
    if (!openToKeep(name, &key))
        return false;
    platform::writeText(key, name, value.c_str(), value.size() + 1);
    platform::closeSettings(key);
    return true;
}

}
