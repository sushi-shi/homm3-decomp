// The texts of maps and campaigns in the player's language
// (docs/localization.md). A translation is found by the original itself:
//
//     a sign's text  --->  fingerprint  --->  fr: object.12.40.0.sign.text
//                                             "Vers le chateau"
//
// so it also serves a game that was saved before the map had it, and one that
// the original program saved. For a map the game asks, one after the other
//
//     1. the section at the end of the map's own file
//     2. NAME.lang beside the map, the form in which authors work
//     3. languages\fr\maps\FILE.lang of the selected language pack
//
// first for the selected language, then in all three for English, and shows the
// map's own text where none has the original. Each text is chosen by itself.
// tools/map_texts.py and tools/map_catalog.py write all three.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <zlib.h>

#include <algorithm>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "platform.h"
#include "Platform/CodePages.h"
#include "Platform/File.h"
#include "Platform/OpenFile.h"
#include "Platform/Report.h"
#include "Platform/Settings.h"

#include "maptext.h"

#include "campaignwindow.h"
#include "charset.h"
#include "codepage.h"
#include "game.h"
#include "language.h"
#include "owntext.h"
#include "resourcemanager.h"

namespace language {
// Not an unnamed namespace: Visual C++ 6 writes the path of the source file into
// the name of each of its types, and the names of the maps below grow too long.
namespace maptext {

typedef u64 TMark;

// 64-bit FNV-1a, as tools/map_text.py has it.
TMark markOf(const char* text, u32 length)
{
    TMark mark = static_cast<TMark>(0xcbf29ce4U) << 32 | 0x84222325U;
    const TMark prime = static_cast<TMark>(0x100U) << 32 | 0x1b3U;
    for (u32 i = 0; i < length; ++i)
        mark = (mark ^ static_cast<u8>(text[i])) * prime;
    return mark;
}

std::string lowerCase(const std::string& text)
{
    std::string result = text;
    for (u32 i = 0; i < result.size(); ++i)
        if (result[i] >= 'A' && result[i] <= 'Z')
            result[i] += 'a' - 'A';
    return result;
}

bool startsWith(const std::string& text, const char* beginning)
{
    return strncmp(text.c_str(), beginning, strlen(beginning)) == 0;
}

struct TTranslation {
    std::string code;
    EMapText kind;
    i32 scenario;
    // Of an object or town; x is -1 for the other texts.
    i32 x, y, z;
    TMark mark;
    std::string text;
};

// scenario.2.town.12.40.0.event.1.message: the numbers say where, the words
// what it is.
void readCode(TTranslation& entry)
{
    static const struct {
        const char* words;
        EMapText kind;
    } kinds[] = {
        { "map.name", MAP_TEXT_NAME },
        { "map.description", MAP_TEXT_DESCRIPTION },
        { "player.start.name", MAP_TEXT_HERO_NAME },
        { "player.hero.name", MAP_TEXT_HERO_NAME },
        { "hero.name", MAP_TEXT_HERO_NAME },
        { "object.hero.name", MAP_TEXT_HERO_NAME },
        { "object.prison.name", MAP_TEXT_HERO_NAME },
        { "hero.biography", MAP_TEXT_BIOGRAPHY },
        { "object.hero.biography", MAP_TEXT_BIOGRAPHY },
        { "object.prison.biography", MAP_TEXT_BIOGRAPHY },
        { "rumour", MAP_TEXT_RUMOUR },
        { "event.message", MAP_TEXT_EVENT },
        { "town.name", MAP_TEXT_TOWN_NAME },
        { "town.event.message", MAP_TEXT_TOWN_EVENT },
        { "object.sign.text", MAP_TEXT_SIGN },
        { "object.bottle.text", MAP_TEXT_SIGN },
        { "object.seer.proposal", MAP_TEXT_PROPOSAL },
        { "object.guard.proposal", MAP_TEXT_PROPOSAL },
        { "object.seer.progress", MAP_TEXT_PROGRESS },
        { "object.guard.progress", MAP_TEXT_PROGRESS },
        { "object.seer.completion", MAP_TEXT_COMPLETION },
        { "object.guard.completion", MAP_TEXT_COMPLETION },
        { "campaign.name", MAP_TEXT_CAMPAIGN_NAME },
        { "campaign.description", MAP_TEXT_CAMPAIGN_DESCRIPTION },
        { "region", MAP_TEXT_REGION },
        { "prologue", MAP_TEXT_PROLOGUE },
        { "epilogue", MAP_TEXT_EPILOGUE }
    };

    std::string words;
    i32 numbers[3];
    i32 count = 0;
    entry.scenario = 0;
    entry.kind = MAP_TEXT_UNKNOWN;
    entry.x = entry.y = entry.z = -1;
    std::string rest = entry.code.substr(0, entry.code.find('#'));
    while (!rest.empty()) {
        std::string::size_type dot = rest.find('.');
        std::string part = rest.substr(0, dot);
        rest = dot == std::string::npos ? std::string() : rest.substr(dot + 1);
        if (part[0] >= '0' && part[0] <= '9') {
            if (words == "scenario") {
                entry.scenario = atoi(part.c_str());
                words.erase();
            } else if (count < 3) {
                numbers[count++] = atoi(part.c_str());
            }
        } else {
            words += (words.empty() ? "" : ".") + part;
        }
    }
    if (count == 3) {
        entry.x = numbers[0];
        entry.y = numbers[1];
        entry.z = numbers[2];
    }
    u32 i;
    for (i = 0; i < sizeof(kinds) / sizeof(kinds[0]); ++i)
        if (words == kinds[i].words)
            entry.kind = kinds[i].kind;
    // Every other object of a map has a message.
    if (entry.kind == MAP_TEXT_UNKNOWN && startsWith(words, "object.") && words.size() > 8
            && words.compare(words.size() - 8, 8, ".message") == 0)
        entry.kind = MAP_TEXT_MESSAGE;
}

// A character as the selected language's texts hold it or, where its fonts do
// not draw it, as a letter of another page that an installed language draws
// (charset.h). Nothing where none does.
std::string bytesOf(u32 character)
{
    const CharacterSet* own = CharacterSet::selected();
    i32 code = own ? own->fromUnicode(character)
        : platform::byteOfCharacter(CodePage(), character);
    std::string bytes;
    if (code > 0xff)
        bytes += static_cast<char>(code >> 8);
    if (code)
        bytes += static_cast<char>(code);
    if (code && (code < 0x80 || (own ? own->draws(code) : Draws(code))))
        return bytes;
    static const i32 pages[] = {
        codepage::WESTERN, codepage::CENTRAL_EUROPE, codepage::CYRILLIC,
        codepage::SIMPLIFIED_CHINESE, codepage::TRADITIONAL_CHINESE
    };
    for (u32 i = 0; i < sizeof(pages) / sizeof(pages[0]); ++i) {
        i32 foreign;
        if (codepage::isDoubleByte(pages[i])) {
            const CharacterSet* characters = CharactersOf(pages[i]);
            foreign = characters ? characters->fromUnicode(character) : 0;
        } else {
            foreign = platform::byteOfCharacter(pages[i], character);
        }
        if (foreign && DrawsForeign(pages[i], foreign))
            return CharacterSet::foreign(pages[i], foreign);
    }
    // The game's own fonts have the letters of Western Europe, but a box in
    // place of these three: the euro sign and the Z with a caron.
    i32 western = platform::byteOfCharacter(codepage::WESTERN, character);
    if (western && western != 0x80 && western != 0x8e && western != 0x9e)
        return !own && CodePage() == codepage::WESTERN ? bytes
            : CharacterSet::foreign(codepage::WESTERN, western);
    return std::string();
}

// One language of a .lang text (tools/map_catalog.py describes it).
class TCatalog {
public:
    std::string name;           // for reports
    std::string language;       // of the map itself
    i32 codePage;
    std::vector<TTranslation> texts;
    // Of all languages in the text: their names, and the texts they have.
    std::vector<std::string> languages;
    std::set<std::string> codes;

    TCatalog() : codePage(0) {}
    bool there() const { return codePage != 0; }
    // wanted may be missing in the text; then there are no translations.
    void read(const std::string& from, const std::string& data, const std::string& wanted);
    // Drops the translations of other originals than these; their codes.
    std::vector<std::string> keepOnly(const std::set<TMark>& originals);
    const TTranslation* find(TMark mark, EMapText kind, i32 scenario,
                             i32 x, i32 y, i32 z) const;
    // The map's own name or description.
    const TTranslation* findOnly(EMapText kind) const;

private:
    std::map<TMark, std::vector<i32> > m_byMark;

    bool readTranslation(const std::string& line);
    bool decode(const std::string& text, std::string& result);
};

bool TCatalog::decode(const std::string& text, std::string& result)
{
    const char* at = text.c_str();
    while (*at) {
        i32 character = codepage::nextCharacter(at);
        if (character == '\\') {
            char escaped = *at++;
            if (escaped != 'n' && escaped != 't' && escaped != 'r' && escaped != '\\')
                return false;
            result += escaped == 'n' ? '\n' : escaped == 't' ? '\t' : escaped == 'r' ? '\r' : '\\';
            continue;
        }
        if (character < 0 || (character < ' ' && character != '\t'))
            return false;
        std::string bytes = bytesOf(character);
        if (bytes.empty()) {
            char line[120];
            sprintf(line, ": no installed language has the character U+%04X", character);
            platform::reportProblem((name + line).c_str(), (name + line).c_str());
            bytes = "?";
        }
        result += bytes;
    }
    return true;
}

// code<TAB>16 hexadecimal digits<TAB>text
bool TCatalog::readTranslation(const std::string& line)
{
    std::string::size_type first = line.find('\t');
    if (first == std::string::npos || line.size() < first + 18 || line[first + 17] != '\t')
        return false;
    TTranslation entry;
    entry.code = line.substr(0, first);
    entry.mark = 0;
    for (u32 i = 1; i <= 16; ++i) {
        char digit = line[first + i];
        const char* digits = "0123456789abcdef";
        const char* found = strchr(digits, digit);
        if (!found || !digit)
            return false;
        entry.mark = entry.mark << 4 | static_cast<TMark>(found - digits);
    }
    if (!decode(line.substr(first + 18), entry.text))
        return false;
    readCode(entry);
    m_byMark[entry.mark].push_back(texts.size());
    texts.push_back(entry);
    return true;
}

void TCatalog::read(const std::string& from, const std::string& data, const std::string& wanted)
{
    name = from;
    bool mine = false;
    bool good = true;
    i32 number = 0;
    std::string::size_type start = 0;
    while (good && start < data.size()) {
        std::string::size_type end = data.find('\n', start);
        if (end == std::string::npos)
            end = data.size();
        std::string line = data.substr(start, end - start);
        start = end + 1;
        if (!line.empty() && line[line.size() - 1] == '\r')
            line.resize(line.size() - 1);
        if (++number == 1) {
            if (startsWith(line, "\xef\xbb\xbf"))
                line.erase(0, 3);
            good = line == "HOMM3 MAP TEXTS 1";
            continue;
        }
        if (line.empty() || line[0] == '#')
            continue;
        if (startsWith(line, "map\t")) {
            std::string::size_type tab = line.find('\t', 4);
            good = tab != std::string::npos;
            if (good) {
                language = line.substr(4, tab - 4);
                codePage = atoi(line.c_str() + tab);
                good = codepage::isKnown(codePage);
            }
        } else if (startsWith(line, "language\t")) {
            languages.push_back(line.substr(9));
            mine = languages.back() == wanted;
        } else {
            codes.insert(line.substr(0, line.find('\t')));
            if (mine)
                good = readTranslation(line);
        }
    }
    if (good && there())
        return;
    char where[80];
    sprintf(where, ": line %d cannot be read; its translations are not used", number);
    platform::reportProblem(name.c_str(), (name + where).c_str());
    codePage = 0;
    texts.clear();
    m_byMark.clear();
}

std::vector<std::string> TCatalog::keepOnly(const std::set<TMark>& originals)
{
    std::vector<std::string> dropped;
    std::vector<TTranslation> kept;
    m_byMark.clear();
    for (u32 i = 0; i < texts.size(); ++i) {
        if (originals.count(texts[i].mark)) {
            m_byMark[texts[i].mark].push_back(kept.size());
            kept.push_back(texts[i]);
        } else {
            dropped.push_back(texts[i].code);
        }
    }
    texts.swap(kept);
    return dropped;
}

const TTranslation* TCatalog::findOnly(EMapText kind) const
{
    for (u32 i = 0; i < texts.size(); ++i)
        if (texts[i].kind == kind && texts[i].scenario == 0)
            return &texts[i];
    return NULL;
}

// Several texts can have one original. The same kind of text is a condition:
// a release may translate a map's name and not the hero of that name. Then
// the campaign's scenario counts, then the distance on the map.
const TTranslation* TCatalog::find(TMark mark, EMapText kind, i32 scenario,
                                   i32 x, i32 y, i32 z) const
{
    std::map<TMark, std::vector<i32> >::const_iterator found = m_byMark.find(mark);
    if (found == m_byMark.end())
        return NULL;
    const TTranslation* best = NULL;
    i32 bestDistance = 0;
    for (u32 i = 0; i < found->second.size(); ++i) {
        const TTranslation& entry = texts[found->second[i]];
        if (entry.kind != kind)
            continue;
        i32 distance = entry.scenario == scenario ? 0 : 1000000;
        if (x >= 0 && entry.x >= 0)
            distance += 1000 * abs(entry.z - z) + abs(entry.x - x) + abs(entry.y - y);
        if (!best || distance < bestDistance) {
            best = &entry;
            bestDistance = distance;
        }
    }
    return best;
}

// --- a map's file ----------------------------------------------------------

u32 numberAt(const std::string& data, u32 at)
{
    u32 number = 0;
    for (i32 i = 3; i >= 0; --i)
        number = number << 8 | static_cast<u8>(data[at + i]);
    return number;
}

bool readWhole(const std::string& path, std::string& data)
{
    FILE* file = platform::openFile(path.c_str(), "rb");
    if (!file)
        return false;
    char buffer[4096];
    size_t count;
    while ((count = fread(buffer, 1, sizeof(buffer), file)) > 0)
        data.append(buffer, count);
    fclose(file);
    return true;
}

// The next gzip stream of a file, or all the rest of one that is not
// compressed. at moves past it.
bool nextStream(const std::string& data, u32& at, std::string& plain)
{
    plain.erase();
    if (at + 18 > data.size() || data[at] != '\x1f' || data[at + 1] != '\x8b') {
        plain = data.substr(at);
        at = data.size();
        return true;
    }
    i32 flags = static_cast<u8>(data[at + 3]);
    u32 start = at + 10;
    if (flags & 4)              // an extra field with its length in two bytes
        start += 2 + static_cast<u8>(data[start])
            + 256 * static_cast<u8>(data[start + 1]);
    for (i32 text = 8; text <= 16; text += 8)   // a name, a comment
        if (flags & text)
            while (start < data.size() && data[start++])
                ;
    if (flags & 2)              // a checksum of the header
        start += 2;
    if (start >= data.size())
        return false;

    z_stream stream;
    memset(&stream, 0, sizeof(stream));
    if (inflateInit2(&stream, -MAX_WBITS) != Z_OK)
        return false;
    stream.next_in = reinterpret_cast<Bytef*>(const_cast<char*>(data.data() + start));
    stream.avail_in = data.size() - start;
    char buffer[8192];
    i32 result;
    do {
        stream.next_out = reinterpret_cast<Bytef*>(buffer);
        stream.avail_out = sizeof(buffer);
        result = inflate(&stream, Z_SYNC_FLUSH);
        plain.append(buffer, sizeof(buffer) - stream.avail_out);
    } while (result == Z_OK && (stream.avail_in || !stream.avail_out));
    at = data.size() - stream.avail_in + 8;     // a checksum and a length follow
    inflateEnd(&stream);
    if (at > data.size())
        at = data.size();
    return result == Z_STREAM_END;
}

bool isTextByte(u8 c)
{
    return c >= ' ' || c == '\n' || c == '\r' || c == '\t';
}

std::string stampOf(const platform::FileTime& time)
{
    return std::string(reinterpret_cast<const char*>(&time), sizeof(time));
}

// FilesWereListed: the stamps by name, both in small letters.
std::string g_listedFolder;
std::map<std::string, std::string> g_listedStamps;

bool isListed(const std::string& path)
{
    return !g_listedFolder.empty()
        && lowerCase(path.substr(0, path.rfind('\\') + 1)) == g_listedFolder;
}

// Changes when the file does. Empty without a file.
std::string stampOf(const std::string& path)
{
    if (isListed(path)) {
        const u32 name = path.rfind('\\') + 1;
        std::map<std::string, std::string>::const_iterator listed =
            g_listedStamps.find(lowerCase(path.substr(name)));
        return listed == g_listedStamps.end() ? std::string() : listed->second;
    }
    std::string stamp;
    platform::FileHandle file = platform::openForReading(path.c_str());
    if (file != platform::noFile) {
        platform::FileTime time;
        platform::getFileTime(file, &time);
        stamp = stampOf(time);
        platform::closeFile(file);
    }
    return stamp;
}

struct TMapFile {
    std::string path;
    std::string besidePath;     // NAME.lang
    std::string stamp;          // of both
    bool there;
    std::string section;        // of the file, a .lang text
    std::string beside;         // the text of NAME.lang
    std::set<TMark> originals;  // all that may be a text of the map
    i32 detected;               // the code page, 0 for unknown
    std::string why;
    bool plainLetters;          // no text has a byte above 0x7f
    i32 chosen;                 // by the player
    const char* problem;        // with the section, for the log

    TMapFile() : there(false), detected(0), plainLetters(true), chosen(0), problem(NULL) {}

    void read(const TMapOfText& map);
    void readData(const std::string& data, std::string* beginning);
    void readSection(std::string& plain);
    void swapData(TMapFile& other);
    void collect(const std::string& plain, std::vector<std::string>& foreign);
};

// The section ends the last stream of a file: a map's only one, or one of its
// own behind a campaign's maps.
//
//     | map or nothing | .lang text | length  crc32  version  H3MTEXTS |
void TMapFile::readSection(std::string& plain)
{
    const u32 footer = 20;
    if (plain.size() < footer || plain.compare(plain.size() - 8, 8, "H3MTEXTS") != 0)
        return;
    u32 at = plain.size() - footer;
    u32 length = numberAt(plain, at);
    if (numberAt(plain, at + 8) != 1)
        problem = ": its texts have a format that this version of the game does not read";
    else if (length > at || crc32(0, reinterpret_cast<const Bytef*>(plain.data() + at - length),
                                  length) != numberAt(plain, at + 4))
        problem = ": its texts are damaged and are not used";
    if (problem)
        return;
    section = plain.substr(at - length, length);
    plain.resize(at - length);
}

// Every string of the map, wherever it is: four bytes of length and that many
// bytes of text. Some other numbers look the same and do no harm.
void TMapFile::collect(const std::string& plain, std::vector<std::string>& foreign)
{
    for (u32 i = 0; i + 4 < plain.size(); ++i) {
        // The high bytes first: nearly all places end here.
        if (plain[i + 3] || plain[i + 2])
            continue;
        u32 length = numberAt(plain, i);
        if (!length || length > plain.size() - i - 4)
            continue;
        const char* text = plain.data() + i + 4;
        u32 end = 0;
        bool high = false;
        for (; end < length && isTextByte(static_cast<u8>(text[end])); ++end)
            high = high || static_cast<u8>(text[end]) >= 0x80;
        // The game keeps a string up to a NUL.
        if (!end || (end < length && text[end]))
            continue;
        originals.insert(markOf(text, end));
        // Bits that stand for creatures or cells are no letters.
        std::string whole(text, end);
        if (high && end == length && length > 3 && whole.find("\xff\xff") == std::string::npos)
            foreign.push_back(whole);
    }
}

const char* const kChoicesKey =
    "SOFTWARE\\New World Computing\\Heroes of Might and Magic\xae" " III\\1.0\\MapCodePages";

// The first bytes that a header may take. A file whose header goes on beyond
// them is opened for it.
const u32 kBeginning = 0x8000;

// All that depends on nothing but the file.
void TMapFile::readData(const std::string& data, std::string* beginning)
{
    there = !data.empty();
    std::vector<std::string> foreign;
    u32 at = 0;
    while (at < data.size()) {
        const bool first = at == 0;
        std::string plain;
        bool good = nextStream(data, at, plain);
        if (first && beginning)
            *beginning = plain.substr(0, kBeginning);
        if (at >= data.size())
            readSection(plain);
        collect(plain, foreign);
        if (!good)
            break;
    }
    plainLetters = foreign.empty();
    detected = codepage::detect(foreign, why);
}

void TMapFile::swapData(TMapFile& other)
{
    std::swap(there, other.there);
    section.swap(other.section);
    originals.swap(other.originals);
    std::swap(detected, other.detected);
    why.swap(other.why);
    std::swap(plainLetters, other.plainLetters);
    std::swap(problem, other.problem);
}

// The rest, and the file itself when readData has not been given it.
void TMapFile::read(const TMapOfText& map)
{
    path = map.folder + "\\" + map.file;
    besidePath = path.substr(0, path.size() - map.file.size() + map.file.rfind('.')) + ".lang";
    const std::string besideStamp = stampOf(besidePath);
    stamp = stampOf(path) + besideStamp;
    std::string data;
    const bool isRead = there;
    if (!isRead && !readWhole(path, data)) {
        // The game's own campaigns lie in its archives.
        LODFile* resource = ResourceManager::PointToBitmapResource(map.file.c_str());
        if (resource) {
            data.resize(ResourceManager::GetBitmapResourceSize(map.file.c_str()));
            if (!data.empty())
                ResourceManager::ReadFromResource(resource, &data[0], data.size());
        }
    }
    if (!isRead)
        readData(data, NULL);
    if (problem)
        platform::reportProblem(map.file.c_str(), (map.file + problem).c_str());
    if (!besideStamp.empty())
        readWhole(besidePath, beside);

    platform::Settings key;
    if (platform::openSettingsToRead(kChoicesKey, &key)) {
        u32 size = sizeof(chosen);
        if (!platform::readSetting(key, lowerCase(map.file).c_str(), &chosen, &size)
                || !codepage::isKnown(chosen))
            chosen = 0;
        platform::closeSettings(key);
    }
}

// --- a map in the selected language ----------------------------------------

struct TShownMap {
    TMapOfText map;
    TMapFile file;
    i32 language;
    // The g_mapsCheck at which its files were last known to be the same.
    u32 check;
    // In the order in which they are asked: the selected language, English.
    std::vector<TCatalog> catalogs;
    std::vector<TCatalog> english;
    i32 codePage;
    EMapCodePage source;
    std::map<std::string, std::string> converted;

    void read(const TMapOfText& of);
    void add(const std::string& name, const std::string& data, bool ofPack);
    bool addLanguage(const std::string& name, const std::string& data, bool ofPack,
                     const std::string& wanted, std::vector<TCatalog>& to);
    void watch(const std::vector<TCatalog>& from, bool inEnglish);
    void tellLanguages() const;
    void choosePage();
    const char* convert(const std::string& original);
};

typedef std::map<std::string, TShownMap*> TShownMaps;

// What was shown stays, since the game holds pointers to it.
TShownMaps g_shownMaps;
std::vector<TShownMap*> g_earlierMaps;
// Counts the calls of MapsMayHaveChanged.
u32 g_mapsCheck = 0;

// The translations that exist, by their originals, to find one of these on the
// screen; for each language.
struct TWatched {
    std::string file;
    const TTranslation* translation;
    bool inEnglish;
};
// A struct for the short name, for the same reason.
struct TWatchedTexts : std::map<TMark, std::vector<TWatched> > {};
std::map<i32, TWatchedTexts> g_watched;

const char* const kEnglish = "en";

void TShownMap::add(const std::string& name, const std::string& data, bool ofPack)
{
    if (data.empty() || !addLanguage(name, data, ofPack, Code(Current()), catalogs))
        return;
    // The player of a map in his own language wants no other one.
    if (Code(Current()) != kEnglish && catalogs.back().language != kEnglish
            && catalogs.back().language != Code(Current()))
        addLanguage(name, data, ofPack, kEnglish, english);
}

bool TShownMap::addLanguage(const std::string& name, const std::string& data, bool ofPack,
                            const std::string& wanted, std::vector<TCatalog>& to)
{
    TCatalog catalog;
    catalog.read(name, data, wanted);
    if (!catalog.there())
        return false;
    // An entry whose original the map does not have is for another text.
    std::vector<std::string> strange;
    if (file.there) {
        u32 count = catalog.texts.size();
        strange = catalog.keepOnly(file.originals);
        if (ofPack && strange.size() * 2 > count) {
            platform::noteOnce(name.c_str(), (name + ": is for another copy of the map; the map's"
                                              " own texts are shown").c_str());
            return false;
        }
    }
    for (u32 i = 0; i < strange.size(); ++i) {
        std::string text = name + ": " + strange[i];
        platform::reportProblem(text.c_str(), (text + ": the map has another text there now; the"
                                               " translation is not used").c_str());
    }
    to.push_back(catalog);
    return true;
}

// A map that brings translations says in the log which language is shown.
void TShownMap::tellLanguages() const
{
    std::set<std::string> texts, mine, others, languages;
    std::string own;
    u32 i, j;
    for (i = 0; i < catalogs.size(); ++i) {
        const TCatalog& catalog = catalogs[i];
        own = own.empty() ? catalog.language : own;
        for (j = 0; j < catalog.languages.size(); ++j)
            languages.insert(catalog.languages[j]);
        std::set<std::string>::const_iterator code = catalog.codes.begin();
        for (; code != catalog.codes.end(); ++code)
            texts.insert(*code);
        for (j = 0; j < catalog.texts.size(); ++j)
            mine.insert(catalog.texts[j].code);
    }
    for (i = 0; i < english.size(); ++i)
        for (j = 0; j < english[i].texts.size(); ++j)
            if (!mine.count(english[i].texts[j].code))
                others.insert(english[i].texts[j].code);
    languages.erase(own);
    if (texts.empty() || own == Code(Current()) || (file.section.empty() && file.beside.empty()))
        return;
    std::string line = map.file + ": the map is in " + own;
    for (std::set<std::string>::const_iterator at = languages.begin(); at != languages.end(); ++at)
        line += (at == languages.begin() ? " and has " : ", ") + *at;
    char counts[160];
    sprintf(counts, "; of its %u translated texts, %u are shown in %.20s, %u in en and %u in %.20s",
            static_cast<u32>(texts.size()), static_cast<u32>(mine.size()),
            Code(Current()).c_str(),
            static_cast<u32>(others.size()),
            static_cast<u32>(texts.size() - mine.size() - others.size()), own.c_str());
    line += counts;
    platform::noteOnce(line.c_str(), line.c_str());
}

void TShownMap::choosePage()
{
    codePage = 0;
    source = MAP_CODE_PAGE_NONE;
    for (u32 i = 0; i < catalogs.size() && !codePage; ++i) {
        codePage = catalogs[i].codePage;
        source = MAP_CODE_PAGE_NAMED;
    }
    if (codePage || file.plainLetters)
        return;
    char line[120];
    if (file.chosen) {
        codePage = file.chosen;
        source = MAP_CODE_PAGE_CHOSEN;
        sprintf(line, ": code page %d, chosen by the player", codePage);
    } else if (file.detected) {
        codePage = file.detected;
        source = MAP_CODE_PAGE_DETECTED;
        sprintf(line, ": code page %d: ", codePage);
    } else {
        // The selected page has the letters of its language only, so that it
        // is no better guess than the first game's for a double-byte one.
        codePage = codepage::isDoubleByte(CodePage()) ? codepage::WESTERN : CodePage();
        source = MAP_CODE_PAGE_UNKNOWN;
        sprintf(line, ": code page %d is taken, as nothing tells which one it is: ", codePage);
    }
    std::string text = map.file + line;
    if (source != MAP_CODE_PAGE_CHOSEN)
        text += file.why;
    platform::noteOnce(text.c_str(), text.c_str());
}

void TShownMap::read(const TMapOfText& of)
{
    map = of;
    language = Current();
    file.read(map);
    add(map.file, file.section, false);
    add(file.besidePath, file.beside, false);
    std::string packed = PackFile("maps\\" + lowerCase(map.file) + ".lang");
    std::string data;
    if (!packed.empty())
        readWhole(packed, data);
    add(packed, data, true);
    choosePage();
    tellLanguages();
    watch(catalogs, false);
    watch(english, true);
}

void TShownMap::watch(const std::vector<TCatalog>& from, bool inEnglish)
{
    TWatchedTexts& watchedTexts = g_watched[language];
    for (u32 i = 0; i < from.size(); ++i) {
        for (u32 j = 0; j < from[i].texts.size(); ++j) {
            TWatched watched;
            watched.file = lowerCase(map.file);
            watched.translation = &from[i].texts[j];
            watched.inEnglish = inEnglish;
            watchedTexts[watched.translation->mark].push_back(watched);
        }
    }
}

// The map's own text in the selected language's code page. A letter that this
// page has not is drawn with the font of an installed language that has it;
// without one the bytes stay as they are, and that is reported.
const char* TShownMap::convert(const std::string& original)
{
    std::map<std::string, std::string>::iterator known = converted.find(original);
    if (known != converted.end())
        return known->second.c_str();
    std::string& result = converted[original];
    const CharacterSet* characters = codepage::isDoubleByte(codePage) ? CharactersOf(codePage) : NULL;
    const char* at = original.c_str();
    while (*at) {
        const char* start = at;
        i32 character = static_cast<u8>(*at);
        if (character < 0x80) {
            ++at;
        } else if (codePage == codepage::UTF8) {
            character = codepage::nextCharacter(at);
        } else if (codepage::isDoubleByte(codePage)) {
            character = characters ? characters->unicode(
                character << 8 | static_cast<u8>(at[1])) : 0;
            at += character && at[1] ? 2 : 1;
        } else {
            character = platform::characterOfByte(codePage, *at++);
        }
        std::string bytes;
        if (character > 0)
            bytes = bytesOf(character);
        if (bytes.empty()) {
            char line[160];
            sprintf(line, ": code page %d: the letter that starts with %02X cannot be shown; no"
                          " installed language has it", codePage,
                    static_cast<u8>(*start));
            platform::reportProblem((map.file + line).c_str(), (map.file + line).c_str());
            bytes.assign(start, at - start);
        }
        result += bytes;
    }
    return result.c_str();
}

// read is the map's file where that is known already.
void forgetIfChanged(TShownMap*& shown)
{
    shown->check = g_mapsCheck;
    if (shown->file.stamp != stampOf(shown->file.path) + stampOf(shown->file.besidePath)) {
        g_earlierMaps.push_back(shown);
        shown = NULL;
    }
}

TShownMap& shownMap(const TMapOfText& map, TMapFile* read = NULL)
{
    std::string key = lowerCase(map.folder + "\\" + map.file) + "\n" + Code(Current());
    TShownMap*& shown = g_shownMaps[key];
    if (shown && shown->check != g_mapsCheck)
        forgetIfChanged(shown);
    if (!shown) {
        shown = new TShownMap;
        shown->check = g_mapsCheck;
        if (read)
            shown->file.swapData(*read);
        shown->read(map);
    }
    return *shown;
}

// A text whose map is not known, as in the list of high scores: a name that
// any map of the language pack has.
const char* shownOfAnyMap(TMark mark, const char* original, EMapText kind)
{
    static std::map<std::string, std::vector<TCatalog>*> read;
    std::vector<TCatalog>*& catalogs = read[Code(Current())];
    if (!catalogs) {
        catalogs = new std::vector<TCatalog>;
        std::vector<std::string> files = PackMaps();
        catalogs->resize(files.size());
        for (u32 i = 0; i < files.size(); ++i) {
            std::string data;
            if (readWhole(files[i], data))
                (*catalogs)[i].read(files[i], data, Code(Current()));
        }
    }
    for (u32 i = 0; i < catalogs->size(); ++i) {
        const TTranslation* found = (*catalogs)[i].find(mark, kind, 0, -1, -1, -1);
        if (found)
            return found->text.c_str();
    }
    return NULL;
}

const char* translatedAt(const char* original, EMapText kind, const TMapOfText& map,
                         i32 x, i32 y, i32 z)
{
    if (!original || !*original)
        return NULL;
    TMark mark = markOf(original, strlen(original));
    if (map.file.empty())
        return shownOfAnyMap(mark, original, kind);
    TShownMap& shown = shownMap(map);
    // A game keeps 60 bytes of a scenario's name and 300 of its description.
    u32 length = strlen(original);
    bool cut = (kind == MAP_TEXT_NAME && length >= kKeptMapName)
        || (kind == MAP_TEXT_DESCRIPTION && length >= kKeptMapDescription);
    for (i32 choice = 0; choice < 2; ++choice) {
        const std::vector<TCatalog>& catalogs = choice == 0 ? shown.catalogs : shown.english;
        for (u32 i = 0; i < catalogs.size(); ++i) {
            const TTranslation* found = catalogs[i].find(mark, kind, map.scenario, x, y, z);
            if (!found && cut && !map.scenario && !shown.file.originals.count(mark))
                found = catalogs[i].findOnly(kind);
            if (found)
                return found->text.c_str();
        }
    }
    return NULL;
}

const char* shownAt(const char* original, EMapText kind, const TMapOfText& map,
                    i32 x, i32 y, i32 z)
{
    const char* translated = translatedAt(original, kind, map, x, y, z);
    if (!translated && original && (kind == MAP_TEXT_NAME || kind == MAP_TEXT_DESCRIPTION))
        translated = RandomMapText(original);
    if (translated)
        return translated;
    if (!original || !*original || map.file.empty())
        return original;
    TShownMap& shown = shownMap(map);
    // What the game wrote itself, such as the name of a town that has none in
    // the map, is not in the map's code page.
    if (shown.codePage == 0 || shown.codePage == CodePage()
            || (shown.file.there
                && !shown.file.originals.count(markOf(original, strlen(original)))))
        return original;
    for (const char* at = original; *at; ++at)
        if (*at & 0x80)
            return shown.convert(original);
    return original;
}

}

using namespace maptext;

TMapOfText MapOfFile(const char* folder, const char* file)
{
    const char* extension = strrchr(file, '.');
    if (!extension || (stricmp(extension, ".h3m") != 0 && stricmp(extension, ".tut") != 0))
        return TMapOfText();
    return TMapOfText(folder && *folder ? folder : "maps", file);
}

TMapOfText MapOfCampaign(const t_campaign_state& campaign)
{
    std::string file = campaign.CampaignFilename;
    if (file.empty() && campaign.iCurrentCampaign >= 0
            && campaign.iCurrentCampaign < CAMPAIGN_CUSTOM)
        file = campaignMapNames[campaign.iCurrentCampaign];
    return TMapOfText("maps", file, campaign.iCurMap + 1);
}

TMapOfText RunningMap()
{
    if (gbInCampaign)
        return MapOfCampaign(gpGame->sCampaign);
    return MapOfFile(gpGame->sSetup.m_path, gpGame->sSetup.cFilename);
}

const char* Shown(const char* original, EMapText kind, const TMapOfText& map)
{
    return shownAt(original, kind, map, -1, -1, -1);
}

const char* Shown(const char* original, EMapText kind)
{
    return shownAt(original, kind, RunningMap(), -1, -1, -1);
}

const char* Shown(const char* original, EMapText kind, const type_point& place)
{
    return shownAt(original, kind, RunningMap(), place.x, place.y, place.z);
}

const char* Translated(const char* original, EMapText kind, const TMapOfText& map)
{
    return translatedAt(original, kind, map, -1, -1, -1);
}

const char* Translated(const char* original, EMapText kind)
{
    return translatedAt(original, kind, RunningMap(), -1, -1, -1);
}

const char* Translated(const char* original, EMapText kind, const type_point& place)
{
    return translatedAt(original, kind, RunningMap(), place.x, place.y, place.z);
}

i32 CodePageOf(const TMapOfText& map, EMapCodePage& source)
{
    source = MAP_CODE_PAGE_NONE;
    if (map.file.empty())
        return 0;
    const TShownMap& shown = shownMap(map);
    source = shown.source;
    return shown.codePage;
}

std::string LettersOf(i32 codePage)
{
    static const struct {
        i32 codePage;
        const char* letters;    // UTF-8
    } pages[] = {
        { codepage::CENTRAL_EUROPE, "\xc4\x84\xc4\x8d\xc4\x99" },        // Ace, Polish and Czech
        { codepage::CYRILLIC, "\xd0\x90\xd0\xb1\xd0\xb2" },              // Abv
        { codepage::WESTERN, "\xc3\x84\xc3\xa9\xc3\xb1" },               // Aen
        { codepage::SIMPLIFIED_CHINESE, "\xe6\xb1\x89\xe5\xad\x97" },    // Hanzi
        { codepage::TRADITIONAL_CHINESE, "\xe6\xbc\xa2\xe5\xad\x97" }
    };
    char number[16];
    sprintf(number, "%d", codePage);
    std::string label = number;
    for (u32 i = 0; i < sizeof(pages) / sizeof(pages[0]); ++i) {
        if (pages[i].codePage != codePage)
            continue;
        std::string letters;
        const char* at = pages[i].letters;
        while (*at) {
            std::string bytes = bytesOf(codepage::nextCharacter(at));
            if (bytes.empty())
                return label;
            letters += bytes;
        }
        label += "  " + letters;
    }
    return label;
}

void ChooseNextCodePage(const TMapOfText& map)
{
    static const i32 pages[] = {
        codepage::CENTRAL_EUROPE, codepage::CYRILLIC, codepage::WESTERN,
        codepage::SIMPLIFIED_CHINESE, codepage::TRADITIONAL_CHINESE, 0
    };
    const u32 count = sizeof(pages) / sizeof(pages[0]);
    if (map.file.empty())
        return;
    const TShownMap& shown = shownMap(map);
    u32 next = std::find(pages, pages + count, shown.file.chosen) - pages;
    // Each press shows other letters.
    do
        next = (next + 1) % count;
    while (pages[next] == shown.codePage);
    i32 codePage = pages[next];
    platform::Settings key;
    if (platform::createSettings(kChoicesKey, &key)) {
        platform::writeNumber(key, lowerCase(map.file).c_str(), &codePage);
        platform::closeSettings(key);
    }
    for (TShownMaps::iterator i = g_shownMaps.begin(); i != g_shownMaps.end(); ++i) {
        TShownMap*& shown = i->second;
        if (shown && stricmp(shown->map.file.c_str(), map.file.c_str()) == 0) {
            g_earlierMaps.push_back(shown);
            shown = NULL;
        }
    }
}

// Looking for the files of all maps takes seconds on a slow card. Those of the
// listed folder are known; another map's are looked for when it is asked for.
void MapsMayHaveChanged()
{
    ++g_mapsCheck;
    for (TShownMaps::iterator i = g_shownMaps.begin(); i != g_shownMaps.end(); ++i) {
        TShownMap*& shown = i->second;
        if (shown && isListed(shown->file.path))
            forgetIfChanged(shown);
    }
}

void FilesWereListed(const std::string& folder, const std::vector<platform::FoundFile>& files)
{
    g_listedStamps.clear();
    g_listedFolder = files.empty() ? std::string() : lowerCase(folder) + "\\";
    for (u32 i = 0; i < files.size(); ++i)
        g_listedStamps[lowerCase(files[i].name)] = stampOf(files[i].changed);
}

TReadFile::TReadFile() : m_map(NULL)
{
}

TReadFile::~TReadFile()
{
    delete m_map;
}

void TReadFile::readMap(const std::string& data)
{
    m_map = new TMapFile;
    m_map->readData(data, &m_beginning);
}

void UseReadMap(const TMapOfText& from, TReadFile& read)
{
    if (read.m_map && read.m_map->there && !from.file.empty())
        shownMap(from, read.m_map);
}

void WatchMapText(const char* text)
{
    const TWatchedTexts& texts = g_watched[Current()];
    TWatchedTexts::const_iterator found = texts.find(markOf(text, strlen(text)));
    if (found == texts.end())
        return;
    std::string running = lowerCase(RunningMap().file);
    for (u32 i = 0; i < found->second.size(); ++i) {
        const TWatched& watched = found->second[i];
        const TTranslation& entry = *watched.translation;
        if (entry.text == text)
            return;
        if (watched.file == running || entry.kind == MAP_TEXT_NAME
                || entry.kind == MAP_TEXT_DESCRIPTION) {
            std::string line = watched.file + ": " + entry.code
                + (watched.inEnglish ? ": shown in the map's language, but it has an English text: "
                                     : ": shown in the map's language, but it has a translation: ");
            platform::reportProblem(line.c_str(), (line + text).c_str());
            return;
        }
    }
}

}
