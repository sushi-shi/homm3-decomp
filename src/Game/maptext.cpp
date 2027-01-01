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
#include "Platform/Utf8.h"
#include "Platform/Report.h"

#include "maptext.h"

#include "campaignwindow.h"
#include "TextImport/MapFile.h"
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

// One language of a .lang text (tools/map_catalog.py describes it).
class TCatalog {
public:
    std::string name;           // for reports
    std::string language;       // of the map itself
    bool hasHeader = false;
    std::vector<TTranslation> texts;
    // Of all languages in the text: their names, and the texts they have.
    std::vector<std::string> languages;
    std::set<std::string> codes;

    bool there() const { return hasHeader; }
    // wanted may be missing in the text; then there are no translations.
    void read(const std::string& from, const std::string& data, const std::string& wanted);
    // Drops the translations of other originals than these; their codes.
    std::vector<std::string> keepOnly(const std::map<TMark, TMark>& originals);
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
        i32 character = utf8::next(at);
        if (character == '\\') {
            char escaped = *at++;
            if (escaped != 'n' && escaped != 't' && escaped != 'r' && escaped != '\\')
                return false;
            result += escaped == 'n' ? '\n' : escaped == 't' ? '\t' : escaped == 'r' ? '\r' : '\\';
            continue;
        }
        if (character < 0 || (character < ' ' && character != '\t'))
            return false;
        utf8::append(result, character);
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
            good = hasHeader = readMapLine(line, language);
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
    hasHeader = false;
    texts.clear();
    m_byMark.clear();
}

std::vector<std::string> TCatalog::keepOnly(const std::map<TMark, TMark>& originals)
{
    std::vector<std::string> dropped;
    std::vector<TTranslation> kept;
    m_byMark.clear();
    for (u32 i = 0; i < texts.size(); ++i) {
        auto original = originals.find(texts[i].mark);
        if (original != originals.end()) {
            texts[i].mark = original->second;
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
    void read(const TMapOfText& of);
    void add(const std::string& name, const std::string& data, bool ofPack);
    bool addLanguage(const std::string& name, const std::string& data, bool ofPack,
                     const std::string& wanted, std::vector<TCatalog>& to);
    void watch(const std::vector<TCatalog>& from, bool inEnglish);
    void tellLanguages() const;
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

void TShownMap::read(const TMapOfText& of)
{
    map = of;
    language = Current();
    file.read(map.folder + "\\" + map.file, map.file);
    if (!file.there) {
        // Built-in campaigns live in the game's bitmap archives.
        if (LODFile* archive = ResourceManager::PointToBitmapResource(map.file.c_str())) {
            std::string bytes(ResourceManager::GetBitmapResourceSize(map.file.c_str()), '\0');
            ResourceManager::ReadFromResource(archive, bytes.data(), bytes.size());
            file.readData(bytes, map.file);
            file.there = true;
        }
    }
    add(map.file, file.section, false);
    add(file.besidePath, file.beside, false);
    std::string packed = PackFile("maps\\" + lowerCase(map.file) + ".lang");
    std::string data;
    if (!packed.empty())
        readWhole(packed, data);
    add(packed, data, true);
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
    return translated ? translated : original;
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

std::string ImportLabel(const TMapOfText& map)
{
    return map.file.empty() ? std::string() : shownMap(map).file.importLabel();
}

void SelectNextImport(const TMapOfText& map)
{
    if (map.file.empty())
        return;
    shownMap(map).file.selectNext(map.file);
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
