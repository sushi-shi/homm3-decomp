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

#include <algorithm>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "platform.h"
#include "Platform/CodePages.h"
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
#include "text_compare.h"

namespace language {
// Not an unnamed namespace: Visual C++ 6 writes the path of the source file into
// the name of each of its types, and the names of the maps below grow too long.
namespace maptext {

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
            good = readMapLine(line, language, codePage);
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

// --- a map in the selected language ----------------------------------------

struct TShownMap {
    TMapOfText map;
    TMapFile file;
    i32 language;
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
    // The selected page has the letters of its language only, so that it is no
    // better guess than the first game's for a double-byte one.
    const i32 selected = codepage::isDoubleByte(CodePage()) ? codepage::WESTERN : CodePage();
    codePage = file.codePage(catalogs.empty() ? 0 : catalogs[0].codePage, selected, source);
    char line[120];
    switch (source) {
    case MAP_CODE_PAGE_CHOSEN:
        sprintf(line, ": code page %d, chosen by the player", codePage);
        break;
    case MAP_CODE_PAGE_DETECTED:
        sprintf(line, ": code page %d: ", codePage);
        break;
    case MAP_CODE_PAGE_UNKNOWN:
        sprintf(line, ": code page %d is taken, as nothing tells which one it is: ", codePage);
        break;
    default:
        return;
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
    file.read(map.folder + "\\" + map.file, map.file);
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

TShownMap& shownMap(const TMapOfText& map)
{
    std::string key = lowerCase(map.folder + "\\" + map.file) + "\n" + Code(Current());
    TShownMap*& shown = g_shownMaps[key];
    if (!shown) {
        shown = new TShownMap;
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
    if (!extension
        || (compareIgnoringCase(extension, ".h3m") != 0
            && compareIgnoringCase(extension, ".tut") != 0))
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
        if (shown && compareIgnoringCase(shown->map.file.c_str(), map.file.c_str()) == 0) {
            g_earlierMaps.push_back(shown);
            shown = NULL;
        }
    }
}

void MapsMayHaveChanged()
{
    for (TShownMaps::iterator i = g_shownMaps.begin(); i != g_shownMaps.end(); ++i) {
        TShownMap*& shown = i->second;
        if (shown && shown->file.stamp
                != stampOf(shown->file.path) + stampOf(shown->file.besidePath)) {
            g_earlierMaps.push_back(shown);
            shown = NULL;
        }
    }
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
