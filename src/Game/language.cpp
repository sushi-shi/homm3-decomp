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
#include "messages.h"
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
    utf8::Text folder;
    utf8::Text name;
    // The release's text entry (inputManager::AsciiConvert): its scan code
    // table, its Shift cases and Buka's keyboard table. Empty for a
    // release that types as the English one.
    std::vector<i32> scanCodes;
    std::map<i32, TShiftCase> shiftCases;
    std::vector<i32> keyboard;
    // Read once and kept: the game holds pointers into the text.
    MessageCatalog* messages;
    // Where the release's buttons lie on Complete's title, by picture.
    std::map<utf8::Text, TPlace> places;
    // The release's smaller fonts, by the names of Complete's.
    std::map<utf8::Text, utf8::Text> smallerFonts;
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
const utf8::View kEnglishName = "English";

// The registry value of the game's settings that names the pack folder.
const char* const kSettingsKey =
    "SOFTWARE\\New World Computing\\Heroes of Might and Magic® III\\1.0";
const char* const kSettingsValue = "Language";

utf8::Text g_languagesFolder;
std::vector<TLanguagePack> g_packs;
i32 g_current = 0;
// The saved language, from ReadSettings until Startup selects it.
i32 g_pending = 0;

utf8::Text packFile(const TLanguagePack& pack, utf8::View name)
{
    return g_languagesFolder + "\\" + pack.folder + "\\" + name;
}

// One line, without its line break, or false at the end of the file.
bool readLine(FILE* file, utf8::Text& line)
{
    std::string bytes;
    i32 c;
    while ((c = getc(file)) != EOF && c != '\n')
        if (c != '\r')
            bytes += static_cast<char>(c);
    line = utf8::Text::fromBytes(std::move(bytes));
    return c != EOF || !line.empty();
}

// The keyboard tables in a pack contain Unicode values in hexadecimal.
std::vector<i32> readKeys(const utf8::Text& table)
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

void readKeyboard(TLanguagePack& pack, std::map<utf8::Text, utf8::Text>& settings)
{
    pack.scanCodes = readKeys(settings["scancodes"]);
    if (pack.scanCodes.size() != inputManager::SCAN_CODE_COUNT) {
        pack.scanCodes.clear();
        return;
    }
    const utf8::Text& cases = settings["shift"];
    size_t start = 0;
    while (start < cases.size()) {
        size_t end = cases.find(',', start);
        if (end == utf8::Text::npos)
            end = cases.size();
        utf8::Text entry = cases.substr(start, end - start);
        char* rest;
        i32 character = strtol(entry.c_str(), &rest, 16);
        if (*rest == ':') {
            TShiftCase shifted;
            shifted.character = strtol(rest + 1, &rest, 10);
            shifted.notWithControl = *rest == ':' && std::atoi(rest + 1) != 0;
            pack.shiftCases[character] = shifted;
        }
        start = end + 1;
    }
    pack.keyboard = readKeys(settings["keyboard"]);
    if (pack.keyboard.size() != 128)
        pack.keyboard.clear();
}

// key=value lines; a semicolon starts a comment line.
bool readSettings(const utf8::Text& path, std::map<utf8::Text, utf8::Text>& values)
{
    FILE* file = platform::openFile(path.c_str(), "rb");
    if (!file)
        return false;
    utf8::Text line;
    while (readLine(file, line)) {
        if (line.empty() || line.bytes()[0] == ';')
            continue;
        size_t equals = line.find('=');
        if (equals != utf8::Text::npos)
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
    utf8::Text path = packFile(pack, "messages.mo");
    utf8::Text problem;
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
void watchText(utf8::View text, bool cut, const font& with, i32 width, i32 height)
{
    if (g_current > 0) {
        if (cut) {
            auto field = FormatText("cut off in a field of %d by %d (%.20s): ", width, height, with.get_Name());
            platform::reportProblem(text.c_str(), (field + text).c_str());
        }
        if (g_packs[g_current - 1].messages)
            g_packs[g_current - 1].messages->noteShown(text);
    }
    WatchMapText(text);
}

// The selected pack's smaller fonts, by the names of the game's.
std::map<utf8::Text, font*> g_smallerFonts;

// Loaded when a text first needs one: a font takes its colors from the
// display, which is not there yet when the game starts in the saved language.
font* smallerFont(const font& wanted)
{
    if (g_current == 0)
        return NULL;
    const TLanguagePack& pack = g_packs[g_current - 1];
    utf8::Text name = utf8::Text::lowerAscii(wanted.get_Name());
    std::map<utf8::Text, utf8::Text>::const_iterator named = pack.smallerFonts.find(name);
    if (named == pack.smallerFonts.end())
        return NULL;
    std::map<utf8::Text, font*>::iterator found = g_smallerFonts.find(name);
    if (found == g_smallerFonts.end()) {
        font* smaller = ResourceManager::GetFont(named->second);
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
    std::map<utf8::Text, font*>::iterator i = g_smallerFonts.begin();
    for (; i != g_smallerFonts.end(); ++i)
        if (i->second)
            ResourceManager::Dispose(i->second);
    g_smallerFonts.clear();
}

// Why this build cannot show the pack, or nothing.
utf8::Text refusal(std::map<utf8::Text, utf8::Text>& settings)
{
    i32 format = utf8::integer(settings["format"]);
    if (format < kPackFormat)
        return FormatText("the pack has format %d and this game reads format %d. Make the pack"
                          " again with this version's tools/language_pack.py", format, kPackFormat);
    if (format > kPackFormat)
        return FormatText("the pack has format %d and this game reads format %d. It needs a newer"
                          " version of the game", format, kPackFormat);
    return {};
}

// place.mmenulg.def=519,132,252,121: left, top, width and height.
void readPlaces(TLanguagePack& pack, const std::map<utf8::Text, utf8::Text>& settings)
{
    const utf8::Text prefix = "place.";
    std::map<utf8::Text, utf8::Text>::const_iterator i = settings.lower_bound(prefix);
    for (; i != settings.end() && utf8::View(i->first).startsWith(prefix); ++i) {
        TPlace place;
        if (sscanf(i->second.c_str(), "%d,%d,%d,%d",
                   &place.x, &place.y, &place.width, &place.height) == 4)
            pack.places[i->first.substr(prefix.size())] = place;
    }
}

// The name that a loaded file has: resource::resource keeps 12 characters, so
// smalfont2.fnt becomes "smalfont2.fn".
utf8::Text loadedName(const utf8::Text& file)
{
    return file.substr(0, sizeof(resource::TResourceName) - 1);
}

// smaller.medfont.fnt=medfont2.fnt: in what a text is drawn that does not fit
// its field in Complete's font. The smaller font can have a smaller one too.
void readSmallerFonts(TLanguagePack& pack, const std::map<utf8::Text, utf8::Text>& settings)
{
    const utf8::Text prefix = "smaller.";
    std::map<utf8::Text, utf8::Text>::const_iterator i = settings.lower_bound(prefix);
    for (; i != settings.end() && utf8::View(i->first).startsWith(prefix); ++i)
        pack.smallerFonts[loadedName(i->first.substr(prefix.size()))] = i->second;
}

void findPacks()
{
    g_languagesFolder = utf8::Text::fromBytes(platform::absolutePath(".\\languages"));

    std::vector<utf8::Text> folders;
    platform::FoundFile found;
    intptr_t search = platform::findFirst((g_languagesFolder + "\\*").c_str(), &found);
    if (search != -1) {
        do {
            if (strcmp(found.name, ".") != 0 && strcmp(found.name, "..") != 0)
                folders.push_back(utf8::Text::fromBytes(found.name));
        } while (platform::findNext(search, &found));
        platform::closeFind(search);
    }

    for (std::vector<utf8::Text>::iterator i = folders.begin(); i != folders.end(); ++i) {
        TLanguagePack pack;
        pack.folder = *i;
        std::map<utf8::Text, utf8::Text> settings;
        utf8::Text path = packFile(pack, "pack.ini");
        if (!readSettings(path, settings)) {
            path = packFile(pack, "language.ini");
            if (!readSettings(path, settings))
                continue;
            settings["format"] = "2";
        }
        utf8::Text problem = refusal(settings);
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

utf8::Text savedLanguage()
{
    utf8::Text result;
    platform::Settings key;
    if (!platform::openSettingsToRead(kSettingsKey, &key))
        return result;
    char value[260];
    u32 size = sizeof(value) - 1;
    if (platform::settingIsText(key, kSettingsValue)
            && platform::readSetting(key, kSettingsValue, value, &size)) {
        value[size < sizeof(value) ? size : sizeof(value) - 1] = 0;
        result = utf8::Text::fromBytes(value);
    }
    platform::closeSettings(key);
    return result;
}

void saveLanguage(const utf8::Text& folder)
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
void followDefaultSaveName(const utf8::Text& before)
{
    utf8::Text shown = before.substr(0, before.find('.'));
    if (before == lastSaveName || shown == lastSaveName) {
        lastSaveName = Tr("save.default_name");
    }
}

// Wide glyph sheets are loaded only when a font needs them.
bool readCharacters(TLanguagePack& pack)
{
    if (!pack.wide || pack.characters)
        return true;
    utf8::Text path = packFile(pack, "characters.bin");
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
std::map<utf8::Text, font*> g_foreignFonts;

const font* foreignFont(const font& wanted, i32 pack)
{
    auto prefix = FormatText("%d ", pack);
    utf8::Text name = utf8::Text::lowerAscii(wanted.get_Name());
    // A smaller font of the selected pack stands for the game's of that name.
    if (g_current > 0) {
        const std::map<utf8::Text, utf8::Text>& smaller = g_packs[g_current - 1].smallerFonts;
        std::map<utf8::Text, utf8::Text>::const_iterator i = smaller.begin();
        for (; i != smaller.end(); ++i)
            if (loadedName(i->second) == name && name.find("2.fn") != utf8::Text::npos)
                name = i->first;
    }
    std::map<utf8::Text, font*>::iterator known = g_foreignFonts.find(prefix + name);
    if (known != g_foreignFonts.end())
        return known->second;
    font* found = NULL;
    if (pack >= 0)
        found = ResourceManager::LoadFontOf(packFile(g_packs[pack], "lang.lod"), name);
    else
        found = ResourceManager::LoadFontOf(nullptr, name);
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
    utf8::Text defaultSaveName = Tr("save.default_name");
    utf8::Text archive;
    if (index > 0)
        archive = packFile(g_packs[index - 1], "lang.lod");
    // Before the archives change: the next one need not hold these fonts.
    releaseSmallerFonts();
    if (!ResourceManager::SelectLanguageArchive(index > 0 ? utf8::View(archive) : utf8::View()))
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

bool PlaceOf(utf8::View picture, i32& x, i32& y, i32& width, i32& height)
{
    if (g_current <= 0)
        return false;
    const std::map<utf8::Text, TPlace>& places = g_packs[g_current - 1].places;
    // The pack names files in small letters, the campaign page CSSexit.def.
    std::map<utf8::Text, TPlace>::const_iterator place = places.find(utf8::Text::lowerAscii(picture));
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

utf8::View Name(i32 index)
{
    if (index <= 0 || index > static_cast<i32>(g_packs.size()))
        return kEnglishName;
    return g_packs[index - 1].name;
}

utf8::Text Code(i32 index)
{
    return index > 0 ? utf8::Text::lowerAscii(g_packs[index - 1].folder) : utf8::Text("en");
}

utf8::Text FileOf(i32 index, const utf8::Text& name)
{
    return index > 0 ? packFile(g_packs[index - 1], name) : utf8::Text();
}

utf8::Text PackFile(const utf8::Text& name)
{
    return FileOf(g_current, name);
}

utf8::View MessageOf(i32 index, utf8::View code)
{
    if (index <= 0)
        return English(code);
    readMessages(g_packs[index - 1]);
    utf8::View text = g_packs[index - 1].messages->find(code);
    return text ? text : English(code);
}

std::vector<utf8::Text> PackMaps()
{
    std::vector<utf8::Text> files;
    if (g_current <= 0)
        return files;
    platform::FoundFile found;
    intptr_t search = platform::findFirst(PackFile("maps\\*.lang").c_str(), &found);
    if (search != -1) {
        do {
            files.push_back(PackFile(utf8::Text("maps\\") + utf8::View::parse(found.name)));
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
    saveLanguage(index > 0 ? g_packs[index - 1].folder : utf8::Text());
    return true;
}

void ReadSettings()
{
    findPacks();
    font::UseGlyphs(glyphOf);
    font::Watch(watchText);
    utf8::Text saved = savedLanguage();
    if (saved.empty())
        return;
    for (u32 i = 0; i < g_packs.size(); i++) {
        if (compareIgnoringCase(g_packs[i].folder, saved) == 0) {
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
