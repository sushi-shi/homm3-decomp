#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "Platform/File.h"

#include "misc.h"

#include "combatoptionswindow.h"
#include "kb.h"
#include "kbwin.h"
#include "prefs.h"
#include "screen.h"
#include "smackmgr.h"
#include "systemoptionswindow.h"
#include "terrain.h"
#include "charset.h"
#include "codepage.h"
#include "wingraph.h"
#include "Platform/Clock.h"
#include "Platform/CodePages.h"
#include "Platform/Keyboard.h"
#include "Platform/Random.h"
#include "Platform/Settings.h"
#include "Platform/Folder.h"
#include "Platform/OpenFile.h"
#include "language.h"

void SetDefaultSystemOptions();

// In network games use the clock for local effects such as creature
// fidgets. That leaves the shared sequence of game rolls unchanged.
i32 SafeRandom(i32 min, i32 max)
{
    if (!gbRemoteOn)
        return Random(min, max);
    if (max == min)
        return max;
    if (max < min)
        return min;
    i32 result = static_cast<i32>(GameTime::Get()
                                  % static_cast<u32>(max - min + 1)) + min;
    return result;
}

i32 Random(i32 min, i32 max)
{
    if (max == min)
        return max;
    if (max < min)
        return min;
    i32 result = platform::msvcRand() % (max - min + 1) + min;
    return result;
}

void GenerateUniqueSystemID()
{
    const i32 numCharacters = 36;
    const char* characters =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";

    memset(gConfig.cUniqueSystemID, 0, sizeof(gConfig.cUniqueSystemID));
    i32 value = 0;
    value += Random(1, 999999) + GameTime::Get();
    gConfig.cUniqueSystemID[2] = characters[value % numCharacters];
    value += Random(1, 999999) + GameTime::Get();
    gConfig.cUniqueSystemID[1] = characters[value % numCharacters];
    value += Random(1, 999999) + GameTime::Get();
    gConfig.cUniqueSystemID[0] = static_cast<char>(value % 26 + 'A');
}

// Mask the switches and restore invalid speed and volume settings to
// their defaults. Human and computer movement speeds have different ranges.
void CheckConfigFile()
{
    gConfig.AnimateSpellBook &= 1;
    gConfig.ShowRoute &= 1;
    gConfig.MoveReminder &= 1;
    gConfig.QuickCombat &= 1;
    gConfig.VideoSubtitles &= 1;
    gConfig.TownOutlines &= 1;
    gConfig.AnimateSpellBook &= 1;
    gConfig.bCombatShowEntireGrid &= 1;
    gConfig.bCombatShowMouseHex &= 1;
    gConfig.iCombatGridLevel &= 1;
    gConfig.AutoCreatures &= 1;
    gConfig.AutoSpells &= 1;
    gConfig.AutoCatapult &= 1;
    gConfig.AutoBallista &= 1;
    gConfig.AutoFirstAidTent &= 1;
    gConfig.AutoSave &= 1;
    gConfig.BlackoutComputer &= 1;
    gConfig.wc.bFullScreen &= 1;
    gbFirstTimeThrough &= 1;
    gConfig.bFirstInstall &= 1;

    switch (gConfig.iCombatViewArmy) {
    case TCombatOptionsWindow::CREATURE_INFO_LEVEL_NONE:
    case TCombatOptionsWindow::CREATURE_INFO_LEVEL_VERBOSE:
    case TCombatOptionsWindow::CREATURE_INFO_LEVEL_COMPACT:
        break;
    default:
        gConfig.iCombatViewArmy = TCombatOptionsWindow::CREATURE_INFO_LEVEL_NONE;
    }
    switch (gConfig.iCombatSpeed) {
    case COMBAT_SPEED_SLOW:
    case COMBAT_SPEED_NORMAL:
    case COMBAT_SPEED_FAST:
        break;
    default:
        gConfig.iCombatSpeed = COMBAT_SPEED_SLOW;
    }
    switch (gConfig.WindowScrollSpeed) {
    case SCROLL_SPEED_SLOW:
    case SCROLL_SPEED_NORMAL:
    case SCROLL_SPEED_FAST:
        break;
    default:
        gConfig.WindowScrollSpeed = SCROLL_SPEED_NORMAL;
    }
    switch (gConfig.walkSpeed[0]) {
    case TSystemOptionsWindow::HERO_SPEED_CANTER:
    case TSystemOptionsWindow::HERO_SPEED_GALLOP:
    case TSystemOptionsWindow::HERO_SPEED_JUMP:
    case TSystemOptionsWindow::AI_SPEED_BLACKOUT_VALUE:
        break;
    default:
        gConfig.walkSpeed[0] = TSystemOptionsWindow::HERO_SPEED_GALLOP;
    }
    switch (gConfig.walkSpeed[1]) {
    case TSystemOptionsWindow::HERO_SPEED_WALK:
    case TSystemOptionsWindow::HERO_SPEED_CANTER:
    case TSystemOptionsWindow::HERO_SPEED_GALLOP:
    case TSystemOptionsWindow::HERO_SPEED_JUMP:
        break;
    default:
        gConfig.walkSpeed[1] = TSystemOptionsWindow::HERO_SPEED_CANTER;
    }
    switch (gConfig.musicOn) {
    case 0: case 1: case 2: case 3: case 4:
    case 5: case 6: case 7: case 8: case 9:
        break;
    default:
        gConfig.musicOn = 5;
    }
    switch (gConfig.soundOn) {
    case 0: case 1: case 2: case 3: case 4:
    case 5: case 6: case 7: case 8: case 9:
        break;
    default:
        gConfig.soundOn = 5;
    }

    gConfig.lastMusicVolume = gConfig.musicOn;
    gConfig.lastSoundVolume = gConfig.soundOn;
    if (strlen(gConfig.cUniqueSystemID) < 3)
        GenerateUniqueSystemID();
}

// The same fields serve the options dialogs and settings.toml. The game
// holds switches in integers, but the file uses TOML booleans.
struct Preference {
    const char* section;
    const char* name;
    i32& value;
};

static const Preference kNumbers[] = {
    { "audio", "music_volume", gConfig.musicOn },
    { "audio", "sound_volume", gConfig.soundOn },
    { "adventure", "hero_speed", gConfig.walkSpeed[1] },
    { "adventure", "enemy_speed", gConfig.walkSpeed[0] },
    { "adventure", "scroll_speed", gConfig.WindowScrollSpeed },
    { "combat", "army_info", gConfig.iCombatViewArmy },
    { "combat", "speed", gConfig.iCombatSpeed },
    { "benchmark", "decompress", giTestDecomp },
    { "benchmark", "read", giTestRead },
    { "benchmark", "blit", giTestBlit },
};

static const Preference kFlags[] = {
    { "game", "first_run", gbFirstTimeThrough },
    { "game", "autosave", gConfig.AutoSave },
    { "display", "fullscreen", gConfig.wc.bFullScreen },
    { "display", "video_subtitles", gConfig.VideoSubtitles },
    { "display", "prefer_bink", gConfig.PreferBink },
    { "display", "animate_spellbook", gConfig.AnimateSpellBook },
    { "display", "town_outlines", gConfig.TownOutlines },
    { "adventure", "show_route", gConfig.ShowRoute },
    { "adventure", "move_reminder", gConfig.MoveReminder },
    { "adventure", "quick_combat", gConfig.QuickCombat },
    { "adventure", "blackout_computer", gConfig.BlackoutComputer },
    { "combat", "show_grid", gConfig.bCombatShowEntireGrid },
    { "combat", "show_mouse_hex", gConfig.bCombatShowMouseHex },
    { "combat", "shade_grid", gConfig.iCombatGridLevel },
    { "combat", "auto_creatures", gConfig.AutoCreatures },
    { "combat", "auto_spells", gConfig.AutoSpells },
    { "combat", "auto_catapult", gConfig.AutoCatapult },
    { "combat", "auto_ballista", gConfig.AutoBallista },
    { "combat", "auto_first_aid_tent", gConfig.AutoFirstAidTent },
};

static char gameFolder[351];

void SetGameDefaults()
{
    SetDefaultSystemOptions();
    SetDefaultCombatOptions();
    gConfig.lastMusicVolume = gConfig.musicOn = 5;
    gConfig.lastSoundVolume = gConfig.soundOn = 5;
    gConfig.AutoSave = 1;
    gConfig.BlackoutComputer = 0;
    gConfig.wc.bFullScreen = 1;
    strcpy(gConfig.cNetName, language::Tr("player.default_name"));
}

void SetDefaultSystemOptions()
{
    gConfig.AnimateSpellBook = 1;
    gConfig.ShowRoute = 1;
    gConfig.MoveReminder = 1;
    gConfig.QuickCombat = 0;
    gConfig.VideoSubtitles = 1;
    gConfig.TownOutlines = 1;
    gConfig.WindowScrollSpeed = SCROLL_SPEED_NORMAL;
    gConfig.walkSpeed[0] = TSystemOptionsWindow::HERO_SPEED_GALLOP;
    gConfig.walkSpeed[1] = TSystemOptionsWindow::HERO_SPEED_CANTER;
}

void SetDefaultCombatOptions()
{
    gConfig.AnimateSpellBook = 1;
    gConfig.bCombatShowEntireGrid = 0;
    gConfig.bCombatShowMouseHex = 0;
    gConfig.iCombatGridLevel = 0;
    gConfig.iCombatViewArmy = TCombatOptionsWindow::CREATURE_INFO_LEVEL_NONE;
    gConfig.iCombatSpeed = COMBAT_SPEED_SLOW;
    gConfig.AutoCreatures = 1;
    gConfig.AutoSpells = 1;
    gConfig.AutoCatapult = 1;
    gConfig.AutoBallista = 1;
    gConfig.AutoFirstAidTent = 1;
}

// A name can come from an earlier language. Keep its original spelling
// in the file until the player changes it.
static std::string savedPlayerName;

static bool readName(const std::string& name, i32 page)
{
    std::string bytes;
    const char* at = name.c_str();
    while (*at) {
        char encoded[platform::kCharacterBytes];
        const i32 count = platform::encodeCharacter(codepage::nextCharacter(at), page, encoded);
        if (!count)
            return false;
#if HOMM3_FIX_BUGS
        if (bytes.size() + count > kMaxPlayerNameLength)
            break;
#else
        if (bytes.size() + count >= kNetworkNameReadBytes)
            return false;
#endif
        bytes.append(encoded, count);
    }
    strcpy(gConfig.cNetName, bytes.c_str());
    return true;
}

// The selected language's keyboard and double-byte character set are
// available only after language::Startup.
void ReadPlayerName()
{
    auto& settings = platform::gameSettings();
    const auto name = settings.text("network", "player_name", gConfig.cNetName);
    if (!readName(name, language::CodePage())) {
        for (const auto& page : platform::kCodePages)
            if (readName(name, page.number))
                break;
    }
    savedPlayerName = gConfig.cNetName;
    settings.setText("network", "player_name", name);
}

static std::string playerNameUtf8()
{
    std::string name;
    for (const char* at = gConfig.cNetName; *at;) {
        const u8 first = static_cast<u8>(*at);
        const i32 length = first >= 0x81 ? CharacterSet::length(at) : 1;
        const u32 letter = length == 2
            ? CharacterSet::selected()->unicode(first << 8 | static_cast<u8>(at[1]))
            : platform::characterOfByte(language::CodePage(), first);
        platform::appendUtf8(name, letter ? letter : first);
        at += length;
    }
    return name;
}

void ReadPrefs()
{
    memset(&gConfig, 0, sizeof(gConfig));
    SetGameDefaults();
    platform::currentFolder(gameFolder, sizeof(gameFolder));
    auto& settings = platform::gameSettings();
    gbFirstTimeThrough = settings.empty();
    for (const auto& pref : kNumbers)
        pref.value = settings.number(pref.section, pref.name).value_or(pref.value);
    for (const auto& pref : kFlags)
        pref.value = settings.flag(pref.section, pref.name, pref.value != 0);

    // /i overrides the intro for this run alone.
    giShowIntro = settings.flag("game", "show_intro", true);
    settings.setFlag("game", "show_intro", giShowIntro != 0);
    settings.setText("game", "language", settings.text("game", "language"));

    const std::string id = settings.text("network", "system_id");
    if (id.size() == 3 && id[0] >= 'A' && id[0] <= 'Z'
            && id.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789") == std::string::npos)
        strcpy(gConfig.cUniqueSystemID, id.c_str());
    CheckConfigFile();

    // Name the three network transfer files using the local system ID.
    sprintf(gConfig.cCurRemoteReceive, "RMT%sRC.BIN", gConfig.cUniqueSystemID);
    sprintf(gConfig.cRemoteReceiveDiff, "RMT%sRD.BIN", gConfig.cUniqueSystemID);
    sprintf(gConfig.cCurRemoteSend, "RMT%sSC.BIN", gConfig.cUniqueSystemID);
}

void WritePrefs()
{
    auto& settings = platform::gameSettings();
    for (const auto& pref : kNumbers)
        settings.setNumber(pref.section, pref.name, pref.value);
    for (const auto& pref : kFlags)
        settings.setFlag(pref.section, pref.name, pref.value != 0);
    settings.setText("network", "system_id", gConfig.cUniqueSystemID);
    if (gConfig.cNetName != savedPlayerName) {
        settings.setText("network", "player_name", playerNameUtf8());
        savedPlayerName = gConfig.cNetName;
    }
    settings.save();
}

EInstallation FindInstallation()
{
    i32 file;
    strcpy(gText, "DATA\\H3BITMAP.LOD");
    file = platform::openDescriptor(gText);
    if (file == -1) {
        if (!platform::changeFolder(gameFolder))
            return INSTALLATION_DIRECTORY_MISSING;
        file = platform::openDescriptor(gText);
        if (file == -1)
            return INSTALLATION_DATA_MISSING;
    }
    platform::closeDescriptor(file);
    return INSTALLATION_FOUND;
}

i32 FileSize(char* filename)
{
    FILE* stream = platform::openFile(filename, "r+b");
    if (!stream) {
        if (!stream)
            FileError(filename);
    }
    fseek(stream, 0, SEEK_END);
    i32 size = ftell(stream);
    fseek(stream, 0, SEEK_SET);
    fclose(stream);
    return size;
}

// The last seed passed to the C runtime.
static i32 iLastSeed = 0x08156a03;

// Retail bug: the game has only one sequence of random numbers. The puzzle
// map, a new hero level and every fight start it again from a fixed number.
// Whoever does the same things before the week ends can get the same week,
// month and tavern heroes again.
void SRand(i32 iSeed)
{
    iLastSeed = iSeed;
    platform::msvcSrand(iSeed);
}

i32 SRandom(i32 iLower, i32 iUpper)
{
    if (iUpper == iLower)
        return iUpper;
    if (iUpper < iLower)
        return iLower;
    i32 value = platform::msvcRand();
    i32 result = value % (iUpper - iLower + 1) + iLower;
    return result;
}

std::string format_string(const char* format, ...)
{
    // Retail bug: vsprintf does not check whether the result fits here.
    static char buffer[512];
    va_list marker;
    va_start(marker, format);
    language::FormatTextList(buffer, format, marker);
    va_end(marker);
    return std::string(buffer);
}

// Initially every number in the inclusive range is available.
TPickANumber::TPickANumber(i32 low, i32 high)
    : Low(low),
      NumbersLeft(high - low + 1),
      Available(high - low + 1, true)
{
}

// Choose a rank among the remaining numbers and skip past used entries.
i32 TPickANumber::Pick()
{
    if (NumbersLeft <= 0)
        return Low - 1;
    i32 skip = SRandom(0, NumbersLeft - 1);
    i32 idx = 0;
    while (true) {
        if (Available[idx]) {
            if (skip == 0)
                break;
            skip--;
        }
        idx++;
    }
    NumbersLeft--;
    Available[idx] = false;
    return Low + idx;
}

void TPickANumber::MarkOut(i32 number)
{
    if (IsAvailable(number)) {
        --NumbersLeft;
        Available[number - Low] = false;
    }
}

u32 get_available_disk_space()
{
    u32 sectorsPerCluster = 0;
    u32 bytesPerSector = 0;
    u32 numberOfFreeClusters = 0;
    u32 totalNumberOfClusters = 0;
    u32 space = 0;

    bool ok = platform::diskSpace(&sectorsPerCluster, &bytesPerSector,
                                  &numberOfFreeClusters, &totalNumberOfClusters);
    if (!ok)
        return 0;
    // Retail bug: the 32-bit product wraps once 4 GiB or more is free.
    space = numberOfFreeClusters * sectorsPerCluster * bytesPerSector;
    return space;
}
