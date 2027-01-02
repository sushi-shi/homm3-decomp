// The texts of maps and campaigns in the player's language
// (docs/localization.md). A translation is found by the original itself:
//
//     a sign's text  --->  fingerprint  --->  fr: object.12.40.0.sign.text
//                                             "Vers le chateau"
//
// For a map the game asks, one after the other
//
//     1. the section at the end of the map's own file
//     2. NAME.lang beside the map, the form in which authors work
//     3. languages\fr\maps\FILE.lang of the selected language pack
//
// first for the selected language, then in all three for English, and shows the
// map's own text where none has the original. Each text is chosen by itself.
// tools/map_texts.py and tools/map_catalog.py write all three.
#include "messages.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <algorithm>
#include <charconv>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "platform.h"
#include "Platform/Utf8.h"
#include "Platform/Report.h"

#include "maptext.h"

#include "campaignwindow.h"
#include "MapText/MapFile.h"
#include "game.h"
#include "language.h"
#include "owntext.h"
#include "text_compare.h"

namespace language {
// Not an unnamed namespace: Visual C++ 6 writes the path of the source file into
// the name of each of its types, and the names of the maps below grow too long.
namespace maptext {

struct TTranslation {
    utf8::Text code;
    EMapText kind;
    i32 scenario;
    // Of an object or town; x is -1 for the other texts.
    i32 x, y, z;
    TMark source; // identifies the field on disk
    TMark mark;   // identifies the UTF-8 original in the game
    utf8::Text text;
};

// scenario.2.town.12.40.0.event.1.message: the numbers say where, the words
// what it is.
void readCode(TTranslation& entry)
{
    static const struct {
        utf8::View words;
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

    utf8::Text words;
    i32 numbers[3];
    i32 count = 0;
    entry.scenario = 0;
    entry.kind = MAP_TEXT_UNKNOWN;
    entry.x = entry.y = entry.z = -1;
    utf8::Text rest = entry.code.substr(0, entry.code.find('#'));
    while (!rest.empty()) {
        size_t dot = rest.find('.');
        utf8::Text part = rest.substr(0, dot);
        rest = dot == utf8::Text::npos ? utf8::Text() : rest.substr(dot + 1);
        if (part.bytes()[0] >= '0' && part.bytes()[0] <= '9') {
            if (words == "scenario") {
                entry.scenario = utf8::integer(part);
                words.clear();
            } else if (count < 3) {
                numbers[count++] = utf8::integer(part);
            }
        } else {
            if (!words.empty())
                words += ".";
            words += part;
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
    if (entry.kind == MAP_TEXT_UNKNOWN && utf8::View(words).startsWith("object.") && words.size() > 8
            && utf8::View(words).suffix(words.size() - 8) == ".message")
        entry.kind = MAP_TEXT_MESSAGE;
}

// One language of a .lang text (tools/map_catalog.py describes it).
class TCatalog {
public:
    utf8::Text name;           // for reports
    utf8::Text language;       // of the map itself
    bool hasHeader = false;
    std::vector<TTranslation> texts;
    // Of all languages in the text: their names, and the texts they have.
    std::vector<utf8::Text> languages;
    std::set<utf8::Text> codes;

    bool there() const { return hasHeader; }
    // wanted may be missing in the text; then there are no translations.
    void read(const utf8::Text& from, const utf8::Text& data, const utf8::Text& wanted);
    // Drops the translations of other originals than these; their codes.
    std::vector<utf8::Text> keepOnly(const std::set<TMark>& originals);
    const TTranslation* find(TMark mark, EMapText kind, i32 scenario,
                             i32 x, i32 y, i32 z) const;

private:
    std::map<TMark, std::vector<i32> > m_byMark;

    bool readTranslation(const utf8::Text& line);
    bool decode(const utf8::Text& text, utf8::Text& result);
};

bool TCatalog::decode(const utf8::Text& text, utf8::Text& result)
{
    utf8::View input = text;
    size_t at = 0;
    while (at < text.size()) {
        u32 character = input.nextCharacter(at);
        if (character == '\\') {
            if (at == text.size())
                return false;
            switch (input.nextCharacter(at)) {
            case 'n': character = '\n'; break;
            case 't': character = '\t'; break;
            case 'r': character = '\r'; break;
            case '\\': break;
            default: return false;
            }
        } else if (character < ' ' && character != '\t') {
            return false;
        }
        result.append(character);
    }
    return true;
}

static bool readMark(std::string_view bytes, TMark& mark)
{
    const char* end = bytes.data() + bytes.size();
    const auto result = std::from_chars(bytes.data(), end, mark, 16);
    return result.ec == std::errc{} && result.ptr == end;
}

// code<TAB>mark on disk<TAB>mark in UTF-8<TAB>translation
bool TCatalog::readTranslation(const utf8::Text& line)
{
    const size_t first = line.find('\t');
    const std::string_view bytes = line.bytes();
    if (first == utf8::Text::npos || bytes.size() < first + 35
            || bytes[first + 17] != '\t' || bytes[first + 34] != '\t')
        return false;
    TTranslation entry;
    entry.code = line.substr(0, first);
    if (!readMark(bytes.substr(first + 1, 16), entry.source)
            || !readMark(bytes.substr(first + 18, 16), entry.mark)
            || !decode(line.substr(first + 35), entry.text))
        return false;
    readCode(entry);
    m_byMark[entry.mark].push_back(texts.size());
    texts.push_back(entry);
    return true;
}

void TCatalog::read(const utf8::Text& from, const utf8::Text& data, const utf8::Text& wanted)
{
    name = from;
    bool mine = false;
    bool good = true;
    i32 number = 0;
    size_t start = 0;
    while (good && start < data.size()) {
        size_t end = data.find('\n', start);
        if (end == utf8::Text::npos)
            end = data.size();
        utf8::Text line = data.substr(start, end - start);
        start = end + 1;
        if (!line.empty() && line.bytes()[line.size() - 1] == '\r')
            line.popBack();
        if (++number == 1) {
            if (utf8::View(line).startsWith("\xef\xbb\xbf"))
                line = line.substr(3);
            good = line == "HOMM3 MAP TEXTS 2";
            continue;
        }
        if (line.empty() || line.bytes()[0] == '#')
            continue;
        if (utf8::View(line).startsWith("map\t")) {
            good = hasHeader = readMapLine(line, language);
        } else if (utf8::View(line).startsWith("language\t")) {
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
    auto where = language::FormatText(": line %d cannot be read; its translations are not used", number);
    platform::reportProblem(name.c_str(), (name + where).c_str());
    hasHeader = false;
    texts.clear();
    m_byMark.clear();
}

std::vector<utf8::Text> TCatalog::keepOnly(const std::set<TMark>& originals)
{
    std::vector<utf8::Text> dropped;
    std::vector<TTranslation> kept;
    m_byMark.clear();
    for (u32 i = 0; i < texts.size(); ++i) {
        if (originals.count(texts[i].source)) {
            m_byMark[texts[i].mark].push_back(kept.size());
            kept.push_back(texts[i]);
        } else {
            dropped.push_back(texts[i].code);
        }
    }
    texts.swap(kept);
    return dropped;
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
    std::shared_ptr<const TMapFile> file;
    i32 language;
    // In the order in which they are asked: the selected language, English.
    std::vector<TCatalog> catalogs;
    std::vector<TCatalog> english;
    void read(const TMapOfText& of);
    void add(const utf8::Text& name, const utf8::Text& data, bool ofPack);
    bool addLanguage(const utf8::Text& name, const utf8::Text& data, bool ofPack,
                     const utf8::Text& wanted, std::vector<TCatalog>& to);
    void watch(const std::vector<TCatalog>& from, bool inEnglish);
    void tellLanguages() const;
};

typedef std::map<utf8::Text, TShownMap*> TShownMaps;

// What was shown stays, since the game holds pointers to it.
TShownMaps g_shownMaps;
std::vector<TShownMap*> g_earlierMaps;

// The translations that exist, by their originals, to find one of these on the
// screen; for each language.
struct TWatched {
    utf8::Text file;
    const TTranslation* translation;
    bool inEnglish;
};
// A struct for the short name, for the same reason.
struct TWatchedTexts : std::map<TMark, std::vector<TWatched> > {};
std::map<i32, TWatchedTexts> g_watched;

const utf8::View kEnglish = "en";

void TShownMap::add(const utf8::Text& name, const utf8::Text& data, bool ofPack)
{
    if (data.empty() || !addLanguage(name, data, ofPack, Code(Current()), catalogs))
        return;
    // The player of a map in his own language wants no other one.
    if (Code(Current()) != kEnglish && catalogs.back().language != kEnglish
            && catalogs.back().language != Code(Current()))
        addLanguage(name, data, ofPack, kEnglish, english);
}

bool TShownMap::addLanguage(const utf8::Text& name, const utf8::Text& data, bool ofPack,
                            const utf8::Text& wanted, std::vector<TCatalog>& to)
{
    TCatalog catalog;
    catalog.read(name, data, wanted);
    if (!catalog.there())
        return false;
    // An entry whose original the map does not have is for another text.
    std::vector<utf8::Text> strange;
    if (file->there) {
        u32 count = catalog.texts.size();
        strange = catalog.keepOnly(file->originals);
        if (ofPack && strange.size() * 2 > count) {
            platform::noteOnce(name.c_str(), (name + ": is for another copy of the map; the map's"
                                              " own texts are shown").c_str());
            return false;
        }
    }
    for (u32 i = 0; i < strange.size(); ++i) {
        utf8::Text text = name + ": " + strange[i];
        platform::reportProblem(text.c_str(), (text + ": the map has another text there now; the"
                                               " translation is not used").c_str());
    }
    to.push_back(catalog);
    return true;
}

// A map that brings translations says in the log which language is shown.
void TShownMap::tellLanguages() const
{
    std::set<utf8::Text> texts, mine, others, languages;
    utf8::Text own;
    u32 i, j;
    for (i = 0; i < catalogs.size(); ++i) {
        const TCatalog& catalog = catalogs[i];
        own = own.empty() ? catalog.language : own;
        for (j = 0; j < catalog.languages.size(); ++j)
            languages.insert(catalog.languages[j]);
        std::set<utf8::Text>::const_iterator code = catalog.codes.begin();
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
    if (texts.empty() || own == Code(Current()) || (file->section.empty() && file->beside.empty()))
        return;
    utf8::Text line = map.file + ": the map is in " + own;
    for (std::set<utf8::Text>::const_iterator at = languages.begin(); at != languages.end(); ++at)
        line += (at == languages.begin() ? utf8::View(" and has ") : utf8::View(", ")) + *at;
    line += language::FormatText("; of its %u translated texts, %u are shown in %.20s, %u in en and %u in %.20s",
            static_cast<u32>(texts.size()), static_cast<u32>(mine.size()),
            Code(Current()),
            static_cast<u32>(others.size()),
            static_cast<u32>(texts.size() - mine.size() - others.size()), own);
    platform::noteOnce(line.c_str(), line.c_str());
}

void TShownMap::read(const TMapOfText& of)
{
    map = of;
    language = Current();
    file = catalogFile(map);
    add(map.file, file->section, false);
    add(file->besidePath, file->beside, false);
    utf8::Text packed = PackFile("maps\\" + utf8::Text::lowerAscii(map.file) + ".lang");
    utf8::Text data;
    if (!packed.empty())
        readCatalog(packed, data);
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
            watched.file = utf8::Text::lowerAscii(map.file);
            watched.translation = &from[i].texts[j];
            watched.inEnglish = inEnglish;
            watchedTexts[watched.translation->mark].push_back(watched);
        }
    }
}

TShownMap& shownMap(const TMapOfText& map)
{
    utf8::Text key = utf8::Text::lowerAscii(map.folder + "\\" + map.file) + "\n" + Code(Current());
    TShownMap*& shown = g_shownMaps[key];
    if (!shown) {
        shown = new TShownMap;
        shown->read(map);
    }
    return *shown;
}

// A text whose map is not known, as in the list of high scores: a name that
// any map of the language pack has.
utf8::View shownOfAnyMap(TMark mark, utf8::View original, EMapText kind)
{
    static std::map<utf8::Text, std::vector<TCatalog>*> read;
    std::vector<TCatalog>*& catalogs = read[Code(Current())];
    if (!catalogs) {
        catalogs = new std::vector<TCatalog>;
        std::vector<utf8::Text> files = PackMaps();
        catalogs->resize(files.size());
        for (u32 i = 0; i < files.size(); ++i) {
            utf8::Text data;
            if (readCatalog(files[i], data))
                (*catalogs)[i].read(files[i], data, Code(Current()));
        }
    }
    for (u32 i = 0; i < catalogs->size(); ++i) {
        const TTranslation* found = (*catalogs)[i].find(mark, kind, 0, -1, -1, -1);
        if (found)
            return found->text;
    }
    return NULL;
}

utf8::View translatedAt(utf8::View original, EMapText kind, const TMapOfText& map,
                         i32 x, i32 y, i32 z)
{
    if (original.empty())
        return NULL;
    TMark mark = markOf(original);
    if (map.file.empty())
        return shownOfAnyMap(mark, original, kind);
    TShownMap& shown = shownMap(map);
    for (i32 choice = 0; choice < 2; ++choice) {
        const std::vector<TCatalog>& catalogs = choice == 0 ? shown.catalogs : shown.english;
        for (u32 i = 0; i < catalogs.size(); ++i) {
            const TTranslation* found = catalogs[i].find(mark, kind, map.scenario, x, y, z);
            if (found)
                return found->text;
        }
    }
    return NULL;
}

utf8::View shownAt(utf8::View original, EMapText kind, const TMapOfText& map,
                    i32 x, i32 y, i32 z)
{
    utf8::View translated = translatedAt(original, kind, map, x, y, z);
    if (!translated && original && (kind == MAP_TEXT_NAME || kind == MAP_TEXT_DESCRIPTION))
        translated = RandomMapText(original);
    return translated ? translated : original;
}

}

using namespace maptext;

TMapOfText MapOfFile(utf8::View folder, utf8::View file)
{
    const auto dot = file.rfind('.');
    utf8::View extension = dot == utf8::Text::npos ? utf8::View() : file.suffix(dot);
    if (!extension
        || (compareIgnoringCase(extension, ".h3m") != 0
            && compareIgnoringCase(extension, ".tut") != 0))
        return TMapOfText();
    return TMapOfText(folder.empty() ? "maps" : folder, file);
}

TMapOfText MapOfCampaign(const t_campaign_state& campaign)
{
    utf8::Text file = campaign.CampaignFilename;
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

utf8::View Shown(utf8::View original, EMapText kind, const TMapOfText& map)
{
    return shownAt(original, kind, map, -1, -1, -1);
}

utf8::View Shown(utf8::View original, EMapText kind)
{
    return shownAt(original, kind, RunningMap(), -1, -1, -1);
}

utf8::View Shown(utf8::View original, EMapText kind, const type_point& place)
{
    return shownAt(original, kind, RunningMap(), place.x, place.y, place.z);
}

utf8::View Translated(utf8::View original, EMapText kind, const TMapOfText& map)
{
    return translatedAt(original, kind, map, -1, -1, -1);
}

utf8::View Translated(utf8::View original, EMapText kind)
{
    return translatedAt(original, kind, RunningMap(), -1, -1, -1);
}

utf8::View Translated(utf8::View original, EMapText kind, const type_point& place)
{
    return translatedAt(original, kind, RunningMap(), place.x, place.y, place.z);
}

void maptext::forget(const utf8::Text& file)
{
    for (TShownMaps::iterator i = g_shownMaps.begin(); i != g_shownMaps.end(); ++i) {
        TShownMap*& shown = i->second;
        if (shown && compareIgnoringCase(shown->map.file, file) == 0) {
            g_earlierMaps.push_back(shown);
            shown = NULL;
        }
    }
}

void WatchMapText(utf8::View text)
{
    const TWatchedTexts& texts = g_watched[Current()];
    TWatchedTexts::const_iterator found = texts.find(markOf(text));
    if (found == texts.end())
        return;
    utf8::Text running = utf8::Text::lowerAscii(RunningMap().file);
    for (u32 i = 0; i < found->second.size(); ++i) {
        const TWatched& watched = found->second[i];
        const TTranslation& entry = *watched.translation;
        if (entry.text == text)
            return;
        if (watched.file == running || entry.kind == MAP_TEXT_NAME
                || entry.kind == MAP_TEXT_DESCRIPTION) {
            utf8::Text line = watched.file + ": " + entry.code
                + (watched.inEnglish ? utf8::View(": shown in the map's language, but it has an English text: ")
                                     : ": shown in the map's language, but it has a translation: ");
            platform::reportProblem(line.c_str(), (line + text).c_str());
            return;
        }
    }
}

}
