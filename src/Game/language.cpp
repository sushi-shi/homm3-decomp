// Language packs (docs/localization.md). A pack is a folder of the
// languages folder, beside the game's Data folder or in the player's:
//
//     languages\ru\pack.ini       its format, name, glyphs and origin
//     languages\ru\lang.lod       the members its release localized
//     languages\ru\messages.mo   the release's text for the messages compiled
//                                 into the game, by their codes (messages.h)
//     languages\ru\untranslated.txt   the messages it has no text for, and why
//     languages\zh\characters.bin the wide glyphs (charset.h)
//     languages\ru\maps\        the release's texts of the game's maps and
//                                 campaigns (maptext.cpp)
//
// The game loads its English data first, so the rules always come from
// it. Selecting a language reloads the cached resources the pack holds and
// points the text tables at the new rows. The numbers of the traits tables
// stay the English ones.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <map>
#include <string>
#include <vector>

#include "Platform/Utf8.h"
#include "platform.h"
#include "Platform/File.h"
#include "Platform/Settings.h"
#include "Platform/Folder.h"
#include "Platform/Report.h"

#include "language.h"

#include "inputmgr.h"
#include "message.h"

#include "advmgr.h"
#include "artifact.h"
#include "charset.h"
#include "creaturetype.h"
#include "events.h"
#include "font.h"
#include "game.h"
#include "herodefs.h"
#include "herospec.h"
#include "maptext.h"
#include "objnames.h"
#include "resourcemanager.h"
#include "seerhut.h"
#include "singleselectionwindow.h"
#include "spelldefs.h"
#include "text.h"
#include "text_compare.h"
#include "window.h"

namespace language {
namespace {

struct TShiftCase {
    i32 character;
    // Buka gives Shift with [ and ] their braces only without Ctrl.
    bool notWithControl;
};

struct TPlace {
    i32 x, y, width, height;
};

struct TLanguagePack {
    std::string folder;
    std::string name;
    // The release's text entry (inputManager::AsciiConvert): its scan code
    // table, its Shift cases and Buka's keyboard table. Empty for a
    // release that types as the English one.
    std::vector<i32> scanCodes;
    std::map<i32, TShiftCase> shiftCases;
    std::vector<i32> keyboard;
    // Read once and kept: the game holds pointers into the text.
    MessageCatalog* messages;
    // Where the release's buttons lie on Complete's title, by picture.
    std::map<std::string, TPlace> places;
    // The release's smaller fonts, by the names of Complete's.
    std::map<std::string, std::string> smallerFonts;
    // Unicode to index in this pack's bitmap fonts.
    std::map<u32, i32> glyphs;
    bool wide;
    CharacterSet* characters;

    TLanguagePack() : messages(nullptr), wide(false), characters(nullptr) {}
};

// The format of the packs this build reads: format= of pack.ini. The tool
// (tools/language_pack.py, PACK_FORMAT) and this number change together, when an
// older build would show a pack wrongly or a newer one needs more of it.
// Packs before format 3 have language.ini in place of pack.ini, so that the
// builds which did not check a format do not list the newer ones.
const i32 kPackFormat = 6;

// English is not a pack. Its name is the one the English release's
// installer gives its language.
const char* const kEnglishName = "English";

// The registry value of the game's settings that names the pack folder.
const char* const kSettingsKey =
    "SOFTWARE\\New World Computing\\Heroes of Might and Magic® III\\1.0";
const char* const kSettingsValue = "Language";

std::string g_languagesFolder;
std::vector<TLanguagePack> g_packs;
i32 g_current = 0;
// The saved language, from ReadSettings until Startup selects it.
i32 g_pending = 0;

std::string packFile(const TLanguagePack& pack, const char* name)
{
    return g_languagesFolder + "\\" + pack.folder + "\\" + name;
}

// One line, without its line break, or false at the end of the file.
bool readLine(FILE* file, std::string& line)
{
    line.erase();
    i32 c;
    while ((c = getc(file)) != EOF) {
        if (c == '\n')
            return true;
        if (c != '\r')
            line += static_cast<char>(c);
    }
    return !line.empty();
}

// The keyboard tables in a pack contain Unicode values in hexadecimal.
std::vector<i32> readKeys(const std::string& table)
{
    std::vector<i32> result;
    const char* at = table.c_str();
    while (*at) {
        char* end;
        result.push_back(strtol(at, &end, 16));
        if (*end != ',')
            break;
        at = end + 1;
    }
    return result;
}

void readKeyboard(TLanguagePack& pack, std::map<std::string, std::string>& settings)
{
    pack.scanCodes = readKeys(settings["scancodes"]);
    if (pack.scanCodes.size() != inputManager::SCAN_CODE_COUNT) {
        pack.scanCodes.clear();
        return;
    }
    const std::string& cases = settings["shift"];
    std::string::size_type start = 0;
    while (start < cases.size()) {
        std::string::size_type end = cases.find(',', start);
        if (end == std::string::npos)
            end = cases.size();
        std::string entry = cases.substr(start, end - start);
        char* rest;
        i32 character = strtol(entry.c_str(), &rest, 16);
        if (*rest == ':') {
            TShiftCase shifted;
            shifted.character = strtol(rest + 1, &rest, 10);
            shifted.notWithControl = *rest == ':' && atoi(rest + 1) != 0;
            pack.shiftCases[character] = shifted;
        }
        start = end + 1;
    }
    pack.keyboard = readKeys(settings["keyboard"]);
    if (pack.keyboard.size() != 128)
        pack.keyboard.clear();
}

// key=value lines; a semicolon starts a comment line.
bool readSettings(const std::string& path, std::map<std::string, std::string>& values)
{
    FILE* file = platform::openFile(path.c_str(), "rb");
    if (!file)
        return false;
    std::string line;
    while (readLine(file, line)) {
        if (line.empty() || line[0] == ';')
            continue;
        std::string::size_type equals = line.find('=');
        if (equals != std::string::npos)
            values[line.substr(0, equals)] = line.substr(equals + 1);
    }
    fclose(file);
    return true;
}

// The pack's messages.
void readMessages(TLanguagePack& pack)
{
    if (pack.messages)
        return;
    pack.messages = new MessageCatalog;
    std::string path = packFile(pack, "messages.mo");
    std::string problem;
    FILE* file = platform::openFile(path.c_str(), "rb");
    if (file) {
        pack.messages->load(file, problem);
        fclose(file);
    } else {
        problem = "missing";
    }
    if (!problem.empty())
        platform::reportProblem(path.c_str(), (path + ": " + problem
            + ". Make the language pack again with this version's tools/language_pack.py").c_str());
    file = platform::openFile(packFile(pack, "untranslated.txt").c_str(), "rb");
    if (file) {
        pack.messages->loadUntranslated(file);
        fclose(file);
    }
}

// What a field of the game shows in another language than English.
void watchText(const char* text, bool cut, const font& with, i32 width, i32 height)
{
    if (g_current > 0) {
        if (cut) {
            char field[120];
            sprintf(field, "cut off in a field of %d by %d (%.20s): ", width, height, with.get_Name());
            platform::reportProblem(text, (std::string(field) + text).c_str());
        }
        if (g_packs[g_current - 1].messages)
            g_packs[g_current - 1].messages->noteShown(text);
    }
    WatchMapText(text);
}

// The selected pack's smaller fonts, by the names of the game's.
std::map<std::string, font*> g_smallerFonts;

std::string lowerCase(const char* name)
{
    std::string result = name;
    for (std::string::size_type i = 0; i < result.size(); ++i)
        if (result[i] >= 'A' && result[i] <= 'Z')
            result[i] += 'a' - 'A';
    return result;
}

// Loaded when a text first needs one: a font takes its colors from the
// display, which is not there yet when the game starts in the saved language.
font* smallerFont(const font& wanted)
{
    if (g_current == 0)
        return NULL;
    const TLanguagePack& pack = g_packs[g_current - 1];
    std::string name = lowerCase(wanted.get_Name());
    std::map<std::string, std::string>::const_iterator named = pack.smallerFonts.find(name);
    if (named == pack.smallerFonts.end())
        return NULL;
    std::map<std::string, font*>::iterator found = g_smallerFonts.find(name);
    if (found == g_smallerFonts.end()) {
        font* smaller = ResourceManager::GetFont(named->second.c_str());
        if (!smaller)
            platform::reportProblem(named->second.c_str(),
                                    (pack.folder + " lacks its font " + named->second).c_str());
        found = g_smallerFonts.insert(std::make_pair(name, smaller)).first;
    }
    // Only a lower one, so that asking on and on comes to an end.
    font* smaller = found->second;
    return smaller && smaller->fs.height < wanted.fs.height ? smaller : NULL;
}

void releaseSmallerFonts()
{
    std::map<std::string, font*>::iterator i = g_smallerFonts.begin();
    for (; i != g_smallerFonts.end(); ++i)
        if (i->second)
            ResourceManager::Dispose(i->second);
    g_smallerFonts.clear();
}

// Why this build cannot show the pack, or nothing.
std::string refusal(std::map<std::string, std::string>& settings)
{
    char text[200];
    i32 format = atoi(settings["format"].c_str());
    if (format < kPackFormat)
        sprintf(text, "the pack has format %d and this game reads format %d. Make the pack"
                      " again with this version's tools/language_pack.py", format, kPackFormat);
    else if (format > kPackFormat)
        sprintf(text, "the pack has format %d and this game reads format %d. It needs a newer"
                      " version of the game", format, kPackFormat);
    else if (!utf8::valid(settings["name"].c_str()))
        return "the language name is not UTF-8";
    else
        return std::string();
    return text;
}

// place.mmenulg.def=519,132,252,121: left, top, width and height.
void readPlaces(TLanguagePack& pack, const std::map<std::string, std::string>& settings)
{
    const std::string prefix = "place.";
    std::map<std::string, std::string>::const_iterator i = settings.lower_bound(prefix);
    for (; i != settings.end() && i->first.compare(0, prefix.size(), prefix) == 0; ++i) {
        TPlace place;
        if (sscanf(i->second.c_str(), "%d,%d,%d,%d",
                   &place.x, &place.y, &place.width, &place.height) == 4)
            pack.places[i->first.substr(prefix.size())] = place;
    }
}

// The name that a loaded file has: resource::resource keeps 12 characters, so
// smalfont2.fnt becomes "smalfont2.fn".
std::string loadedName(const std::string& file)
{
    return file.substr(0, sizeof(resource::TResourceName) - 1);
}

// smaller.medfont.fnt=medfont2.fnt: in what a text is drawn that does not fit
// its field in Complete's font. The smaller font can have a smaller one too.
void readSmallerFonts(TLanguagePack& pack, const std::map<std::string, std::string>& settings)
{
    const std::string prefix = "smaller.";
    std::map<std::string, std::string>::const_iterator i = settings.lower_bound(prefix);
    for (; i != settings.end() && i->first.compare(0, prefix.size(), prefix) == 0; ++i)
        pack.smallerFonts[loadedName(i->first.substr(prefix.size()))] = i->second;
}

void findPacks()
{
    g_languagesFolder = platform::absolutePath(".\\languages");

    std::vector<std::string> folders;
    platform::FoundFile found;
    intptr_t search = platform::findFirst((g_languagesFolder + "\\*").c_str(), &found);
    if (search != -1) {
        do {
            if (strcmp(found.name, ".") != 0 && strcmp(found.name, "..") != 0)
                folders.push_back(found.name);
        } while (platform::findNext(search, &found));
        platform::closeFind(search);
    }

    for (std::vector<std::string>::iterator i = folders.begin(); i != folders.end(); ++i) {
        TLanguagePack pack;
        pack.folder = *i;
        std::map<std::string, std::string> settings;
        std::string path = packFile(pack, "pack.ini");
        if (!readSettings(path, settings)) {
            path = packFile(pack, "language.ini");
            if (!readSettings(path, settings))
                continue;
            settings["format"] = "2";
        }
        std::string problem = refusal(settings);
        if (!problem.empty()) {
            platform::reportProblem(path.c_str(),
                (path + ": " + problem + ". The language is left out.").c_str());
            continue;
        }
        pack.name = settings["name"];
        pack.wide = settings["wide"] == "1";
        // The high half of a bitmap font starts at index 128.
        const auto letters = readKeys(settings["glyphs"]);
        for (size_t j = 0; j < letters.size() && j < 128; ++j)
            if (letters[j])
                pack.glyphs[letters[j]] = 128 + j;
        if (pack.name.empty())
            pack.name = pack.folder;
        readKeyboard(pack, settings);
        readPlaces(pack, settings);
        readSmallerFonts(pack, settings);
        g_packs.push_back(pack);
    }
}

std::string savedLanguage()
{
    std::string result;
    platform::Settings key;
    if (!platform::openSettingsToRead(kSettingsKey, &key))
        return result;
    char value[260];
    u32 size = sizeof(value) - 1;
    if (platform::settingIsText(key, kSettingsValue)
            && platform::readSetting(key, kSettingsValue, value, &size)) {
        value[size < sizeof(value) ? size : sizeof(value) - 1] = 0;
        result = value;
    }
    platform::closeSettings(key);
    return result;
}

void saveLanguage(const std::string& folder)
{
    platform::Settings key;
    if (!platform::createSettings(kSettingsKey, &key))
        return;
    platform::writeText(key, kSettingsValue, folder.c_str(), folder.size() + 1);
    platform::closeSettings(key);
}

// Point every table that holds text at the selected language. Each traits
// table keeps its numbers and takes only its text.
void rebindGameText()
{
    RebindText();
    InitializeSeerHutText();
    InitializeAdventureEventText();
    InitializeArtifactEventText();
    InitializeRandomSignText();
    InitializeRandomTavernText();
    InitializeCreatureGeneratorNames();
    InitializeExtraInfoText();
    InitializeVCDescriptions();
    InitializeLCDescriptions();
    InitializeTurnDurationText();
    InitializeWinSetupText();
    InitializeHeroSpecificAbilitiesTable();
    RefreshCreatureTypeTraitsText();
    RefreshArtifactTraitsText();
    RefreshSpellTraitsText();
    RefreshHeroTraitsText();
    RefreshHeroClassTraitsText();
    RefreshSSkillTraitsText();
    RefreshAdvObjectTypeNames();
}

// The save dialog proposes the release's default name (NEWGAME.gm1 in
// English) until the player names a save; it drops the extension once
// shown. Follow the language while the name is still the default.
void followDefaultSaveName(const std::string& before)
{
    std::string shown = before.substr(0, before.find('.'));
    if (before == lastSaveName || shown == lastSaveName) {
        utf8::copy(lastSaveName, Tr("save.default_name"));
    }
}

// Wide glyph sheets are loaded only when a font needs them.
bool readCharacters(TLanguagePack& pack)
{
    if (!pack.wide || pack.characters)
        return true;
    std::string path = packFile(pack, "characters.bin");
    FILE* file = platform::openFile(path.c_str(), "rb");
    if (file) {
        CharacterSet* characters = new CharacterSet;
        if (characters->load(file))
            pack.characters = characters;
        else
            delete characters;
        fclose(file);
    }
    if (!pack.characters)
        platform::reportProblem(path.c_str(),
            (path + ": missing or damaged; the language cannot be shown").c_str());
    return pack.characters != NULL;
}

// A smaller font in the selected pack stands for the original face in
// another language. Cache those faces by pack and name.
std::map<std::string, font*> g_foreignFonts;

const font* foreignFont(const font& wanted, i32 pack)
{
    char prefix[16];
    sprintf(prefix, "%d ", pack);
    std::string name = lowerCase(wanted.get_Name());
    // A smaller font of the selected pack stands for the game's of that name.
    if (g_current > 0) {
        const std::map<std::string, std::string>& smaller = g_packs[g_current - 1].smallerFonts;
        std::map<std::string, std::string>::const_iterator i = smaller.begin();
        for (; i != smaller.end(); ++i)
            if (loadedName(i->second) == name && name.find("2.fn") != std::string::npos)
                name = i->first;
    }
    std::map<std::string, font*>::iterator known = g_foreignFonts.find(prefix + name);
    if (known != g_foreignFonts.end())
        return known->second;
    font* found = NULL;
    if (pack >= 0)
        found = ResourceManager::LoadFontOf(packFile(g_packs[pack], "lang.lod").c_str(),
                                            name.c_str());
    else
        found = ResourceManager::LoadFontOf(NULL, name.c_str());
    g_foreignFonts[prefix + name] = found;
    return found;
}

// Resolve a scalar to a bitmap slot, first in the current language and
// then in the other installed fonts. Index 0 is the English game.
font::TGlyph glyphIn(const font& wanted, u32 character, i32 index)
{
    i32 glyph = 0;
    if (index == 0) {
        glyph = font::originalGlyph(character);
    } else {
        TLanguagePack& pack = g_packs[index - 1];
        if (pack.wide) {
            if (readCharacters(pack)) {
                glyph = pack.characters->fromUnicode(character);
                if (glyph && pack.characters->draws(glyph))
                    return {glyph, nullptr, pack.characters};
            }
            return {};
        }
        const auto found = pack.glyphs.find(character);
        if (found != pack.glyphs.end())
            glyph = found->second;
    }
    if (!glyph || index == g_current)
        return {glyph};
    const font* face = foreignFont(wanted, index - 1);
    return face ? font::TGlyph{glyph, face} : font::TGlyph{};
}

font::TGlyph glyphOf(const font& wanted, u32 character)
{
    auto glyph = glyphIn(wanted, character, g_current);
    for (i32 i = 0; !glyph.index && i <= static_cast<i32>(g_packs.size()); ++i)
        if (i != g_current)
            glyph = glyphIn(wanted, character, i);
    return glyph.index ? glyph : font::TGlyph{'?'};
}

bool selectPack(i32 index)
{
    if (index > 0 && !readCharacters(g_packs[index - 1]))
        return false;
    std::string defaultSaveName = Tr("save.default_name");
    std::string archive;
    if (index > 0)
        archive = packFile(g_packs[index - 1], "lang.lod");
    // Before the archives change: the next one need not hold these fonts.
    releaseSmallerFonts();
    if (!ResourceManager::SelectLanguageArchive(index > 0 ? archive.c_str() : NULL))
        return false;
    g_current = index;
    CharacterSet::select(index > 0 ? g_packs[index - 1].characters : NULL);
    font::UseSmaller(index > 0 ? smallerFont : nullptr);
    if (index > 0) {
        readMessages(g_packs[index - 1]);
        SelectMessages(g_packs[index - 1].messages);
    } else {
        SelectMessages(NULL);
    }
    rebindGameText();
    followDefaultSaveName(defaultSaveName);
    return true;
}

}

// inputManager::AsciiConvert as the selected release compiled it, from
// its pack: the scan code table, the step to lower case, the Shift cases,
// then Buka's keyboard table unless Ctrl is held.
bool TypedKey(i32& code, i32 qualifier)
{
    if (g_current <= 0)
        return false;
    const TLanguagePack& pack = g_packs[g_current - 1];
    if (pack.scanCodes.empty() || code < 0
            || code >= static_cast<i32>(pack.scanCodes.size()))
        return false;

    i32 character = pack.scanCodes[code];
    if ((qualifier & MESSAGE_MODIFIER_SHIFT_KEYS) == 0) {
        if (character > '@' && character < '[')
            character += 'a' - 'A';
    } else {
        std::map<i32, TShiftCase>::const_iterator shifted =
            pack.shiftCases.find(character);
        if (shifted != pack.shiftCases.end()
                && !(shifted->second.notWithControl
                     && (qualifier & MESSAGE_MODIFIER_CONTROL_KEYS)))
            character = shifted->second.character;
    }
    if (!pack.keyboard.empty() && !(qualifier & MESSAGE_MODIFIER_CONTROL_KEYS)
            && character >= 0 && character < 128)
        character = pack.keyboard[character];
    code = character;
    return true;
}

bool PlaceOf(const char* picture, i32& x, i32& y, i32& width, i32& height)
{
    if (g_current <= 0)
        return false;
    const std::map<std::string, TPlace>& places = g_packs[g_current - 1].places;
    // The pack names files in small letters, the campaign page CSSexit.def.
    std::map<std::string, TPlace>::const_iterator place = places.find(lowerCase(picture));
    if (place == places.end())
        return false;
    x = place->second.x;
    y = place->second.y;
    width = place->second.width;
    height = place->second.height;
    return true;
}

i32 Count()
{
    return 1 + g_packs.size();
}

i32 Current()
{
    return g_current;
}

const char* Name(i32 index)
{
    if (index <= 0 || index > static_cast<i32>(g_packs.size()))
        return kEnglishName;
    return g_packs[index - 1].name.c_str();
}

std::string Code(i32 index)
{
    return index > 0 ? lowerCase(g_packs[index - 1].folder.c_str()) : std::string("en");
}

std::string FileOf(i32 index, const std::string& name)
{
    return index > 0 ? packFile(g_packs[index - 1], name.c_str()) : std::string();
}

std::string PackFile(const std::string& name)
{
    return FileOf(g_current, name);
}

const char* MessageOf(i32 index, const char* code)
{
    if (index <= 0)
        return English(code);
    readMessages(g_packs[index - 1]);
    const char* text = g_packs[index - 1].messages->find(code);
    return text ? text : English(code);
}

std::vector<std::string> PackMaps()
{
    std::vector<std::string> files;
    if (g_current <= 0)
        return files;
    platform::FoundFile found;
    intptr_t search = platform::findFirst(PackFile("maps\\*.lang").c_str(), &found);
    if (search != -1) {
        do {
            files.push_back(PackFile(std::string("maps\\") + found.name));
        } while (platform::findNext(search, &found));
        platform::closeFind(search);
    }
    return files;
}

bool Select(i32 index)
{
    if (index < 0 || index >= Count() || index == g_current)
        return index == g_current;
    if (!selectPack(index))
        return false;
    saveLanguage(index > 0 ? g_packs[index - 1].folder : std::string());
    return true;
}

void ReadSettings()
{
    findPacks();
    font::UseGlyphs(glyphOf);
    font::Watch(watchText);
    std::string saved = savedLanguage();
    if (saved.empty())
        return;
    for (u32 i = 0; i < g_packs.size(); i++) {
        if (compareIgnoringCase(g_packs[i].folder.c_str(), saved.c_str()) == 0) {
            g_pending = i + 1;
            readMessages(g_packs[i]);
            SelectMessages(g_packs[i].messages);
            followDefaultSaveName(English("save.default_name"));
            return;
        }
    }
}

void Startup()
{
    if (g_pending > 0 && !selectPack(g_pending))
        SelectMessages(NULL);
    g_pending = 0;
}

}
