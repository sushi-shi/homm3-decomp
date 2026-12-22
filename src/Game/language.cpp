// Language packs (docs/localization.md). A pack is a folder of the
// languages folder, beside the game's Data folder or in the player's:
//
//     languages\ru\language.ini   its name, code page and origin
//     languages\ru\lang.lod       the members its release localized
//     languages\ru\strings.txt    the release's text for strings compiled
//                                 into the game
//
// The game loads its English data first, so the rules always come from
// it. Selecting a language reloads the cached resources the pack holds and
// points the text tables at the new rows. The numbers of the traits tables
// stay the English ones.
#include <io.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <map>
#include <string>
#include <vector>

#include "platform.h"
#include "Platform/File.h"

#include "language.h"

#include "message.h"

#include "advmgr.h"
#include "artifact.h"
#include "creaturetype.h"
#include "events.h"
#include "game.h"
#include "herodefs.h"
#include "herospec.h"
#include "objnames.h"
#include "resourcemanager.h"
#include "seerhut.h"
#include "singleselectionwindow.h"
#include "spelldefs.h"
#include "text.h"
#include "window.h"

namespace language {
namespace {

typedef std::map<std::string, std::string> TCatalog;

struct TLanguagePack {
    std::string folder;
    std::string name;
    // The release's keyboard: what each typed ASCII character becomes.
    std::string keyboard;
    TCatalog strings;
    bool stringsRead;

    TLanguagePack() : stringsRead(false) {}
};

// English is not a pack. Its name is the one the English release's
// installer gives its language.
const char* const kEnglishName = "English";

// The registry value of the game's settings that names the pack folder.
const char* const kSettingsKey =
    "SOFTWARE\\New World Computing\\Heroes of Might and Magic\xae" " III\\1.0";
const char* const kSettingsValue = "Language";

std::string g_languagesFolder;
std::vector<TLanguagePack> g_packs;
int g_current = 0;
// The saved language, from ReadSettings until Startup selects it.
int g_pending = 0;
const TCatalog* g_catalog = NULL;

std::string packFile(const TLanguagePack& pack, const char* name)
{
    return g_languagesFolder + "\\" + pack.folder + "\\" + name;
}

// One line, without its line break, or false at the end of the file.
bool readLine(FILE* file, std::string& line)
{
    line.erase();
    int c;
    while ((c = getc(file)) != EOF) {
        if (c == '\n')
            return true;
        if (c != '\r')
            line += static_cast<char>(c);
    }
    return !line.empty();
}

// strings.txt writes C escapes for the backslash, tab and line breaks.
std::string unescape(const std::string& text)
{
    std::string result;
    for (std::string::size_type i = 0; i < text.size(); i++) {
        char c = text[i];
        if (c == '\\' && i + 1 < text.size()) {
            char next = text[++i];
            if (next == 'n')
                c = '\n';
            else if (next == 't')
                c = '\t';
            else if (next == 'r')
                c = '\r';
            else
                c = next;
        }
        result += c;
    }
    return result;
}

std::string fromHex(const std::string& text)
{
    std::string result;
    for (std::string::size_type i = 0; i + 1 < text.size(); i += 2)
        result += static_cast<char>(strtol(text.substr(i, 2).c_str(), NULL, 16));
    return result;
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

// English<TAB>translation, one pair a line.
void readStrings(TLanguagePack& pack)
{
    pack.stringsRead = true;
    FILE* file = platform::openFile(packFile(pack, "strings.txt").c_str(), "rb");
    if (!file)
        return;
    std::string line;
    while (readLine(file, line)) {
        std::string::size_type tab = line.find('\t');
        if (line.empty() || line[0] == ';' || tab == std::string::npos)
            continue;
        pack.strings[unescape(line.substr(0, tab))] = unescape(line.substr(tab + 1));
    }
    fclose(file);
}

void findPacks()
{
    char folder[_MAX_PATH + 1];
    _fullpath(folder, ".\\languages", _MAX_PATH);
    g_languagesFolder = folder;

    std::vector<std::string> folders;
    _finddata_t found;
    long search = _findfirst((g_languagesFolder + "\\*").c_str(), &found);
    if (search != -1) {
        do {
            if (strcmp(found.name, ".") != 0 && strcmp(found.name, "..") != 0)
                folders.push_back(found.name);
        } while (_findnext(search, &found) == 0);
        _findclose(search);
    }

    for (std::vector<std::string>::iterator i = folders.begin(); i != folders.end(); ++i) {
        TLanguagePack pack;
        pack.folder = *i;
        std::map<std::string, std::string> settings;
        if (!readSettings(packFile(pack, "language.ini"), settings))
            continue;
        pack.name = settings["name"];
        if (pack.name.empty())
            pack.name = pack.folder;
        pack.keyboard = fromHex(settings["keyboard"]);
        if (pack.keyboard.size() != 128)
            pack.keyboard.erase();
        g_packs.push_back(pack);
    }
}

std::string savedLanguage()
{
    std::string result;
    HKEY key;
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, kSettingsKey, 0, KEY_READ, &key)
            != ERROR_SUCCESS)
        return result;
    char value[_MAX_PATH];
    DWORD size = sizeof(value) - 1;
    DWORD type;
    if (RegQueryValueExA(key, kSettingsValue, NULL, &type,
            static_cast<BYTE*>(static_cast<void*>(value)), &size) == ERROR_SUCCESS
            && type == REG_SZ) {
        value[size < sizeof(value) ? size : sizeof(value) - 1] = 0;
        result = value;
    }
    RegCloseKey(key);
    return result;
}

void saveLanguage(const std::string& folder)
{
    HKEY key;
    if (RegCreateKeyA(HKEY_LOCAL_MACHINE, kSettingsKey, &key) != ERROR_SUCCESS)
        return;
    RegSetValueExA(key, kSettingsValue, 0, REG_SZ,
        static_cast<const BYTE*>(static_cast<const void*>(folder.c_str())),
        folder.size() + 1);
    RegCloseKey(key);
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
        strncpy(lastSaveName, Tr("NEWGAME.gm1"), sizeof(lastSaveName) - 1);
        lastSaveName[sizeof(lastSaveName) - 1] = 0;
    }
}

bool selectPack(int index)
{
    std::string defaultSaveName = Tr("NEWGAME.gm1");
    std::string archive;
    if (index > 0)
        archive = packFile(g_packs[index - 1], "lang.lod");
    if (!ResourceManager::SelectLanguageArchive(index > 0 ? archive.c_str() : NULL))
        return false;
    g_current = index;
    if (index > 0) {
        TLanguagePack& pack = g_packs[index - 1];
        if (!pack.stringsRead)
            readStrings(pack);
        g_catalog = &pack.strings;
    } else {
        g_catalog = NULL;
    }
    rebindGameText();
    followDefaultSaveName(defaultSaveName);
    return true;
}

}

const char* Tr(const char* english)
{
    if (!g_catalog)
        return english;
    TCatalog::const_iterator found = g_catalog->find(english);
    if (found == g_catalog->end())
        return english;
    return found->second.c_str();
}

// Buka's Russian build passes each character it types through a table of
// the Russian keyboard unless Ctrl is held. Shift gives [ and ] their
// braces first, which the table makes capital letters.
int Typed(int character, int qualifier)
{
    if (g_current <= 0)
        return character;
    const std::string& keyboard = g_packs[g_current - 1].keyboard;
    if (keyboard.empty() || (qualifier & MESSAGE_MODIFIER_CONTROL_KEYS))
        return character;
    if (qualifier & MESSAGE_MODIFIER_SHIFT_KEYS) {
        if (character == '[')
            character = '{';
        else if (character == ']')
            character = '}';
    }
    if (character >= 0 && character < 128)
        character = static_cast<signed char>(keyboard[character]);
    return character;
}

int Count()
{
    return 1 + g_packs.size();
}

int Current()
{
    return g_current;
}

const char* Name(int index)
{
    if (index <= 0 || index > static_cast<int>(g_packs.size()))
        return kEnglishName;
    return g_packs[index - 1].name.c_str();
}

bool Select(int index)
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
    std::string saved = savedLanguage();
    if (saved.empty())
        return;
    for (unsigned i = 0; i < g_packs.size(); i++) {
        if (stricmp(g_packs[i].folder.c_str(), saved.c_str()) == 0) {
            g_pending = i + 1;
            readStrings(g_packs[i]);
            g_catalog = &g_packs[i].strings;
            followDefaultSaveName("NEWGAME.gm1");
            return;
        }
    }
}

void Startup()
{
    if (g_pending > 0 && !selectPack(g_pending))
        g_catalog = NULL;
    g_pending = 0;
}

}
