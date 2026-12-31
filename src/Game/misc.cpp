#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "Platform/File.h"

#include "misc.h"
#include "era.h"
#include "era_plugin_random.h"
#include "era_random.h"
#include "era_profile.h"

#include "combatoptionswindow.h"
#include "gamefolders.h"
#include "hdoptions.h"
#include "kb.h"
#include "kbwin.h"
#include "prefs.h"
#include "screen.h"
#include "smackmgr.h"
#include "systemoptionswindow.h"
#include "terrain.h"
#include "text_compare.h"
#include "wingraph.h"
#include "Platform/Clock.h"
#include "Platform/Random.h"
#include "Platform/Settings.h"
#include "Platform/Folder.h"
#include "Platform/OpenFile.h"
#include "language.h"

static void ReadPrefsFromRegistry();
void SetDefaultSystemOptions();

// game bug fixes extended.dll keeps three private generators. The first
// two restart at the battlefield seed (0x463606). The track generator is
// independent even across battles. All three are used by the game thread.
namespace {
Era::PluginRandom g_visualRandom(123456), g_combatChoiceRandom(123456), g_combatTrackRandom(123456);
Era::PluginRandom g_obstacles;
Era::RandomStream g_gameRolls(1);
}

void PLATFORM_CALL Era::seedMap(u32 seed)
{
    g_gameRolls.seed(seed);
}

i32 PLATFORM_CALL Era::mapRoll()
{
    return g_gameRolls.next() & platform::MSVC_RAND_MAX;
}

// rand() returns only the low 15 bits (Tweaks.Hook_Rand, +71DFE).
// SRand additionally records the seed. srand() alone leaves that field.
i32 GameRand()
{
    if (!Era::useEraRolls())
        return platform::msvcRand();
    return Era::ObstacleRolls::active() ? g_obstacles.next() : Era::mapRoll();
}

void GameSrand(u32 value)
{
    if (!Era::useEraRolls())
        platform::msvcSrand(value);
    else if (Era::ObstacleRolls::active())
        g_obstacles.seed(value);
    else
        g_gameRolls.seed(value);
}

void SeedBattleRandom(i32 seed)
{
    SRand(seed);
    if (Era::plugins()) {
        gConfig.AutoSpells = gConfig.AutoSpells < 0 ? 0 : gConfig.AutoSpells > 1 ? 1 : gConfig.AutoSpells;
        g_visualRandom.seed(seed);
        g_combatChoiceRandom.seed(seed);
    }
}

i32 CombatChoiceRandom(i32 low, i32 high)
{
    return Era::plugins() ? g_combatChoiceRandom.between(low, high) : Random(low, high);
}

i32 CombatTrackRandom(i32 low, i32 high)
{
    return Era::plugins() ? g_combatTrackRandom.between(low, high) : DisplayRandom(low, high);
}

// In network games use the clock for local effects such as creature
// fidgets. That leaves the shared sequence of game rolls unchanged.
i32 SafeRandom(i32 min, i32 max)
{
    if (!gbRemoteOn)
        return DisplayRandom(min, max);
    if (max == min)
        return max;
    if (max < min)
        return min;
    i32 result = static_cast<i32>(GameTime::Get()
                                  % static_cast<u32>(max - min + 1)) + min;
    return result;
}

// A roll that only changes what this machine shows or plays: battle
// music, fidgets, lightning, animated icons. Every machine of a network
// game must draw the game's rolls in the same order, but these run a
// different number of times on each (another frame rate, the music
// switched off), so the original fell out of step. With HD+ they draw
// from a sequence of their own in network games, made like the C
// library's, seeded from the clock. The mods keep a sequence for them in
// every game.
i32 DisplayRandom(i32 min, i32 max)
{
    if (Era::plugins())
        return g_visualRandom.between(min, max);
    if (!gbRemoteOn || !gHDOptions.hdPlus)
        return Random(min, max);
    if (max == min)
        return max;
    if (max < min)
        return min;
    // The game's rand (Platform/Random.h) multiplies its state, adds to it
    // and answers the bits from the 16th up.
    const u32 multiplier = 214013U;
    const u32 increment = 2531011U;
    const i32 answerShift = 16;
    static u32 state = GameTime::Get();
    state = state * multiplier + increment;
    const i32 value = static_cast<i32>((state >> answerShift) & platform::MSVC_RAND_MAX);
    return value % (max - min + 1) + min;
}

i32 Random(i32 min, i32 max)
{
    if (max == min)
        return max;
    if (max < min)
        return min;
    if (Era::useEraRolls()) {
        if (Era::ObstacleRolls::active())
            return g_obstacles.between(min, max);
        return g_gameRolls.between(min, max);
    }
    i32 result = platform::msvcRand() % (max - min + 1) + min;
    return result;
}

// The first character of a system ID is a letter.
char Era::profileIdCharacter(u32 total, bool initial)
{
    static const char characters[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";
    return characters[total % (initial ? 26u : 36u)];
}

void GenerateUniqueSystemID()
{
    memset(gConfig.cUniqueSystemID, 0, sizeof(gConfig.cUniqueSystemID));
    // The original added the clock three times into a signed number. On a
    // computer up for more than eight days that turned negative, and the
    // characters were read from in front of the table.
    u32 value = 0;
    for (i32 i = 2; i >= 0; --i) {
        value += GameRand() + 1 + GameTime::Get();
        gConfig.cUniqueSystemID[i] = Era::profileIdCharacter(value, i == 0);
    }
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
    const bool installed = Era::installed();
    if (gConfig.iCombatSpeed < COMBAT_SPEED_SLOW
            || gConfig.iCombatSpeed > (installed ? COMBAT_SPEED_ERA_FASTEST : COMBAT_SPEED_FAST))
        gConfig.iCombatSpeed = COMBAT_SPEED_SLOW;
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

    // A muted ERA slider retains the last nonzero volume after a restart.
    if (!installed || gConfig.musicOn || gConfig.lastMusicVolume < 1 || gConfig.lastMusicVolume > 9)
        gConfig.lastMusicVolume = gConfig.musicOn;
    if (!installed || gConfig.soundOn || gConfig.lastSoundVolume < 1 || gConfig.lastSoundVolume > 9)
        gConfig.lastSoundVolume = gConfig.soundOn;
    if (strlen(gConfig.cUniqueSystemID) < 3)
        GenerateUniqueSystemID();
}

// Setting names shared by the preference reader and writer.
static const char* const g_prefRegKey =
    "SOFTWARE\\New World Computing\\Heroes of Might and Magic\xae" " III\\1.0";

// The settings that the mods add stay under this key, also when the game
// keeps its own in the HD settings file.
bool openPreferences(platform::Settings* key, bool create)
{
    return create ? platform::createSettings(g_prefRegKey, key) : platform::openSettings(g_prefRegKey, key);
}

static const char* const g_prefWalkSpeed =
    "Walk Speed";
static const char* const g_prefComputerWalkSpeed =
    "Computer Walk Speed";
static const char* const g_prefMusicVolume =
    "Music Volume";
static const char* const g_prefSoundVolume =
    "Sound Volume";
static const char* const g_prefAutosave =
    "Autosave";
static const char* const g_prefShowRoute =
    "Show Route";
static const char* const g_prefMoveReminder =
    "Move Reminder";
static const char* const g_prefQuickCombat =
    "Quick Combat";
static const char* const g_prefVideoSubtitles =
    "Video Subtitles";
static const char* const g_prefTownOutlines =
    "Town Outlines";
static const char* const g_prefAnimateSpellBook =
    "Animate SpellBook";
static const char* const g_prefWindowScrollSpeed =
    "Window Scroll Speed";
static const char* const g_prefBlackoutComputer =
    "Blackout Computer";
static const char* const g_prefLastMusicVolume =
    "Last Music Volume";
static const char* const g_prefLastSoundVolume =
    "Last Sound Volume";
static const char* const g_prefBinkVideo =
    "Bink Video";
static const char* const g_prefFirstTime =
    "First Time";
static const char* const g_prefTestDecomp =
    "Test Decomp";
static const char* const g_prefTestRead =
    "Test Read";
static const char* const g_prefTestBlit =
    "Test Blit";
static const char* const g_prefShowCombatGrid =
    "Show Combat Grid";
static const char* const g_prefShowCombatMouseHex =
    "Show Combat Mouse Hex";
static const char* const g_prefCombatShadeLevel =
    "Combat Shade Level";
static const char* const g_prefCombatArmyInfoLevel =
    "Combat Army Info Level";
static const char* const g_prefCombatSpeed =
    "Combat Speed";
static const char* const g_prefCombatAutoCreatures =
    "Combat Auto Creatures";
static const char* const g_prefCombatAutoSpells =
    "Combat Auto Spells";
static const char* const g_prefCombatCatapult =
    "Combat Catapult";
static const char* const g_prefCombatBallista =
    "Combat Ballista";
static const char* const g_prefCombatFirstAidTent =
    "Combat First Aid Tent";
static const char* const g_prefNetworkDefaultName =
    "Network Default Name";
static const char* const g_prefMainGameFullScreen =
    "Main Game Full Screen";
static const char* const g_prefAppPath =
    "AppPath";
static const char* const g_prefUniqueSystemId =
    "Unique System ID";
static const char* const g_prefShowIntro =
    "Show Intro";

// Where the preferences are kept. The original game keeps them under
// the settings key above. With the HD data folder and its setting
// Sys.WriteToIniInsteadRegistry (on by default) every value name is a
// key of the player's settings file instead, _HD3_Data\Settings\sod.ini:
//
//     <Music Volume> = 5
//     <Network Default Name> = "Player"
//
// A value the file lacks, or a key without a value, reads as missing, so
// the game keeps its default. Opening rereads the file and closing writes
// it, so copies of the game running side by side see each other's
// preferences.
static bool OpenPreferences(bool create, platform::Settings* key)
{
    if (gHDOptions.PreferencesInSettingsFile()) {
        *key = NULL;
        gHDOptions.ReloadSettings();
        return true;
    }
    return openPreferences(key, create);
}

// A number in the file reads as up to *size bytes, a string as up to
// *size bytes, its terminator included when there is room. *size becomes
// the count copied.
static bool ReadPreference(platform::Settings key, const char* name, void* data, u32* size)
{
    if (!gHDOptions.PreferencesInSettingsFile())
        return platform::readSetting(key, name, data, size);
    const THDIni& settings = gHDOptions.Settings();
    if (settings.ValueCount(name) <= 0)
        return false;
    const char* text = settings.GetString(name, ONLY_VALUE, NULL);
    if (text) {
        const u32 length = strlen(text) + 1;
        *size = length < *size ? length : *size;
        memcpy(data, text, *size);
    } else {
        const i32 number = settings.GetInt(name, ONLY_VALUE, 0);
        const u32 length = sizeof(number);
        *size = length < *size ? length : *size;
        memcpy(data, &number, *size);
    }
    return true;
}

// The number is in the four bytes that the pointer names.
static void WriteNumberPreference(platform::Settings key, const char* name, const void* number)
{
    if (gHDOptions.PreferencesInSettingsFile())
        gHDOptions.Settings().SetInt(name, ONLY_VALUE, *static_cast<const i32*>(number));
    else
        platform::writeNumber(key, name, number);
}

static void WriteTextPreference(platform::Settings key, const char* name, const char* text,
                                u32 size)
{
    if (gHDOptions.PreferencesInSettingsFile())
        gHDOptions.Settings().SetString(name, ONLY_VALUE, text);
    else
        platform::writeText(key, name, text, size);
}

static void ClosePreferences(platform::Settings key)
{
    if (gHDOptions.PreferencesInSettingsFile())
        gHDOptions.SaveSettings();
    else
        platform::closeSettings(key);
}

void SetGameDefaults()
{
    SetDefaultSystemOptions();
    SetDefaultCombatOptions();
    gConfig.lastMusicVolume = gConfig.musicOn = 5;
    gConfig.lastSoundVolume = gConfig.soundOn = 5;
    gConfig.AutoSave = 1;
    gConfig.BlackoutComputer = 0;
    gConfig.wc.bFullScreen = 1;
    gbFirstTimeThrough = 1;
    strcpy(gConfig.cNetName, language::Tr("player.default_name"));
    GenerateUniqueSystemID();
    gConfig.bFirstInstall = 0;

    platform::currentFolder(gcRegAppPath, sizeof(gcRegAppPath));
    strcat(gcRegAppPath,
        "\\");

    platform::Settings key = NULL;
    if (OpenPreferences(false, &key)) {
        WriteTextPreference(key, g_prefAppPath, gcRegAppPath, strlen(gcRegAppPath));
        ClosePreferences(key);
    }

    // A new installation of the HD edition starts in a window unless its
    // settings say otherwise, with the fastest combat, the hex grid, the
    // movement shadow and the hex under the pointer shown, the verbose
    // creature panel and no automatic spells. It skips the first-run
    // video speed test and the compulsory intro.
    if (gHDOptions.active) {
        gConfig.wc.bFullScreen = gHDOptions.Settings().GetInt(g_prefMainGameFullScreen,
                                                               ONLY_VALUE, false);
        gConfig.iCombatSpeed = COMBAT_SPEED_FAST;
        gConfig.AutoSpells = false;
        gConfig.iCombatViewArmy = TCombatOptionsWindow::CREATURE_INFO_LEVEL_VERBOSE;
        gConfig.iCombatGridLevel = COMBAT_SHADE_MOVEMENT;
        gConfig.bCombatShowMouseHex = true;
        gConfig.bCombatShowEntireGrid = true;
        gbFirstTimeThrough = false;
    }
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

// The [Settings] of "default heroes3.ini", with which the released ERA starts.
// Settings that somebody has stored stay as they are. The HD edition starts
// in a window here too.
static void SetEraDefaults()
{
    SetDefaultSystemOptions();
    SetDefaultCombatOptions();
    strcpy(gConfig.cNetName, "Player");
    gConfig.AutoSave = true;
    gConfig.wc.bFullScreen = !gHDOptions.active;
    gConfig.AnimateSpellBook = false;
    gConfig.MoveReminder = false;
    gConfig.WindowScrollSpeed = SCROLL_SPEED_SLOW;
    gConfig.walkSpeed[0] = TSystemOptionsWindow::HERO_SPEED_GALLOP;
    gConfig.walkSpeed[1] = TSystemOptionsWindow::HERO_SPEED_GALLOP;
    gConfig.PreferBink = true;
    gConfig.bCombatShowEntireGrid = true;
    gConfig.bCombatShowMouseHex = true;
    gConfig.iCombatGridLevel = true;
    gConfig.iCombatViewArmy = TCombatOptionsWindow::CREATURE_INFO_LEVEL_VERBOSE;
    gConfig.iCombatSpeed = COMBAT_SPEED_FAST;
    gConfig.AutoSpells = false;
    gConfig.lastMusicVolume = gConfig.musicOn = 1;
    gConfig.lastSoundVolume = gConfig.soundOn = 1;
    gbFirstTimeThrough = false;
    giShowIntro = false;
}

// Save the default value when the setting does not exist.
static u32 readRegistryDword(platform::Settings key, const char* name,
                             u32 defaultValue)
{
    u32 value;
    u32 size = sizeof(value);
    if (!ReadPreference(key, name, &value, &size)) {
        value = defaultValue;
        WriteNumberPreference(key, name, &value);
    }
    return value;
}

// Complete uses Music Volume as its first-run marker. ERA fills each
// missing preference from the shipped file, keeping any other stored values.
static void ReadPrefsFromRegistry()
{
    platform::Settings key;
    u32 cbData;
    char appPath[260];

    const bool installed = Era::installed();
    if (installed)
        SetEraDefaults();
    if (OpenPreferences(true, &key)) {
        giShowIntro = readRegistryDword(key, g_prefShowIntro, installed ? 0 : 1);

        cbData = 4;
        if (!installed && !ReadPreference(key, g_prefMusicVolume, &gConfig.musicOn, &cbData)) {
            memset(&gConfig, 0, sizeof(gConfig));
            SetGameDefaults();
            ClosePreferences(key);
            WritePrefs();
            return;
        }

        ReadPreference(key, g_prefMusicVolume, &gConfig.musicOn, &cbData);
        ReadPreference(key, g_prefSoundVolume, &gConfig.soundOn, &cbData);
        ReadPreference(key, g_prefLastMusicVolume, &gConfig.lastMusicVolume, &cbData);
        ReadPreference(key, g_prefLastSoundVolume, &gConfig.lastSoundVolume, &cbData);
        ReadPreference(key, g_prefWalkSpeed, &gConfig.walkSpeed[WALK_SPEED_HUMAN], &cbData);
        ReadPreference(key, g_prefComputerWalkSpeed, &gConfig.walkSpeed[WALK_SPEED_COMPUTER], &cbData);
        ReadPreference(key, g_prefShowRoute, &gConfig.ShowRoute, &cbData);
        ReadPreference(key, g_prefMoveReminder, &gConfig.MoveReminder, &cbData);
        ReadPreference(key, g_prefQuickCombat, &gConfig.QuickCombat, &cbData);
        ReadPreference(key, g_prefVideoSubtitles, &gConfig.VideoSubtitles, &cbData);
        ReadPreference(key, g_prefTownOutlines, &gConfig.TownOutlines, &cbData);
        ReadPreference(key, g_prefAnimateSpellBook, &gConfig.AnimateSpellBook, &cbData);
        ReadPreference(key, g_prefWindowScrollSpeed, &gConfig.WindowScrollSpeed, &cbData);
        ReadPreference(key, g_prefBlackoutComputer, &gConfig.BlackoutComputer, &cbData);
        ReadPreference(key, g_prefFirstTime, &gbFirstTimeThrough, &cbData);
        ReadPreference(key, g_prefTestDecomp, &giTestDecomp, &cbData);
        ReadPreference(key, g_prefTestRead, &giTestRead, &cbData);
        ReadPreference(key, g_prefTestBlit, &giTestBlit, &cbData);
        ReadPreference(key, g_prefBinkVideo, &gConfig.PreferBink, &cbData);

        cbData = 4;
        ReadPreference(key, g_prefUniqueSystemId, gConfig.cUniqueSystemID, &cbData);
        gConfig.cUniqueSystemID[3] = 0;
        // Retail bug: the game accepted up to 31 bytes from the registry
        // even though player names have room for only 20 characters.
        cbData = kNetworkNameReadBytes;
        ReadPreference(key, g_prefNetworkDefaultName, gConfig.cNetName, &cbData);
#if HOMM3_FIX_BUGS
        gConfig.cNetName[kMaxPlayerNameLength] = '\0';
#else
        gConfig.cNetName[kNetworkNameReadBytes] = '\0';
#endif
        cbData = 4;
        ReadPreference(key, g_prefAutosave, &gConfig.AutoSave, &cbData);
        ReadPreference(key, g_prefShowCombatGrid, &gConfig.bCombatShowEntireGrid, &cbData);
        ReadPreference(key, g_prefShowCombatMouseHex, &gConfig.bCombatShowMouseHex, &cbData);
        ReadPreference(key, g_prefCombatShadeLevel, &gConfig.iCombatGridLevel, &cbData);
        ReadPreference(key, g_prefCombatArmyInfoLevel, &gConfig.iCombatViewArmy, &cbData);
        ReadPreference(key, g_prefCombatAutoCreatures, &gConfig.AutoCreatures, &cbData);
        ReadPreference(key, g_prefCombatAutoSpells, &gConfig.AutoSpells, &cbData);
        ReadPreference(key, g_prefCombatCatapult, &gConfig.AutoCatapult, &cbData);
        ReadPreference(key, g_prefCombatBallista, &gConfig.AutoBallista, &cbData);
        ReadPreference(key, g_prefCombatFirstAidTent, &gConfig.AutoFirstAidTent, &cbData);
        ReadPreference(key, g_prefCombatSpeed, &gConfig.iCombatSpeed, &cbData);
        ReadPreference(key, g_prefMainGameFullScreen, &gConfig.wc.bFullScreen, &cbData);

        // The game reads at most 350 bytes into the 351-byte path buffer.
        cbData = sizeof(gcRegAppPath) - 1;
        platform::currentFolder(appPath, sizeof(appPath));
        strcat(appPath, "\\");
        if (!ReadPreference(key, g_prefAppPath, gcRegAppPath, &cbData) ||
                compareIgnoringCase(gcRegAppPath, appPath) != 0) {
            strcpy(gcRegAppPath, appPath);
            WriteTextPreference(key, g_prefAppPath, gcRegAppPath, strlen(gcRegAppPath));
        }

        ClosePreferences(key);
    }
    CheckConfigFile();
}

// Name the three network transfer files using the local system ID.
void ReadPrefs()
{
    memset(&gConfig, 0, sizeof(gConfig));
    ReadPrefsFromRegistry();
    // The HD edition replaces what a file name cannot hold in the stored
    // ID, so that the transfer files can always be made.
    if (gHDOptions.active)
        strcpy(gConfig.cUniqueSystemID, FileSystemName(gConfig.cUniqueSystemID).c_str());
    sprintf(gConfig.cCurRemoteReceive,
        "RMT%sRC.BIN",
        gConfig.cUniqueSystemID);
    sprintf(gConfig.cRemoteReceiveDiff,
        "RMT%sRD.BIN",
        gConfig.cUniqueSystemID);
    sprintf(gConfig.cCurRemoteSend,
        "RMT%sSC.BIN",
        gConfig.cUniqueSystemID);
    WritePrefsToRegistry();
}

void WritePrefsToRegistry()
{
    platform::Settings key = NULL;
    if (OpenPreferences(false, &key)) {
        WriteNumberPreference(key, g_prefMusicVolume, &gConfig.musicOn);
        WriteNumberPreference(key, g_prefSoundVolume, &gConfig.soundOn);
        WriteNumberPreference(key, g_prefLastMusicVolume, &gConfig.lastMusicVolume);
        WriteNumberPreference(key, g_prefLastSoundVolume, &gConfig.lastSoundVolume);
        WriteNumberPreference(key, g_prefWalkSpeed, &gConfig.walkSpeed[WALK_SPEED_HUMAN]);
        WriteNumberPreference(key, g_prefComputerWalkSpeed, &gConfig.walkSpeed[WALK_SPEED_COMPUTER]);
        WriteNumberPreference(key, g_prefShowRoute, &gConfig.ShowRoute);
        WriteNumberPreference(key, g_prefMoveReminder, &gConfig.MoveReminder);
        WriteNumberPreference(key, g_prefQuickCombat, &gConfig.QuickCombat);
        WriteNumberPreference(key, g_prefVideoSubtitles, &gConfig.VideoSubtitles);
        WriteNumberPreference(key, g_prefTownOutlines, &gConfig.TownOutlines);
        WriteNumberPreference(key, g_prefAnimateSpellBook, &gConfig.AnimateSpellBook);
        WriteNumberPreference(key, g_prefWindowScrollSpeed, &gConfig.WindowScrollSpeed);
        WriteNumberPreference(key, g_prefBinkVideo, &gConfig.PreferBink);
        WriteNumberPreference(key, g_prefBlackoutComputer, &gConfig.BlackoutComputer);
        WriteNumberPreference(key, g_prefFirstTime, &gbFirstTimeThrough);
        WriteNumberPreference(key, g_prefTestDecomp, &giTestDecomp);
        WriteNumberPreference(key, g_prefTestRead, &giTestRead);
        WriteNumberPreference(key, g_prefTestBlit, &giTestBlit);
        WriteTextPreference(key, g_prefUniqueSystemId, gConfig.cUniqueSystemID, sizeof(gConfig.cUniqueSystemID));
        WriteTextPreference(key, g_prefNetworkDefaultName, gConfig.cNetName, kNetworkNameBytes);
        WriteNumberPreference(key, g_prefAutosave, &gConfig.AutoSave);
        WriteNumberPreference(key, g_prefShowCombatGrid, &gConfig.bCombatShowEntireGrid);
        WriteNumberPreference(key, g_prefShowCombatMouseHex, &gConfig.bCombatShowMouseHex);
        WriteNumberPreference(key, g_prefCombatShadeLevel, &gConfig.iCombatGridLevel);
        WriteNumberPreference(key, g_prefCombatArmyInfoLevel, &gConfig.iCombatViewArmy);
        WriteNumberPreference(key, g_prefCombatAutoCreatures, &gConfig.AutoCreatures);
        WriteNumberPreference(key, g_prefCombatAutoSpells, &gConfig.AutoSpells);
        WriteNumberPreference(key, g_prefCombatCatapult, &gConfig.AutoCatapult);
        WriteNumberPreference(key, g_prefCombatBallista, &gConfig.AutoBallista);
        WriteNumberPreference(key, g_prefCombatFirstAidTent, &gConfig.AutoFirstAidTent);
        WriteNumberPreference(key, g_prefCombatSpeed, &gConfig.iCombatSpeed);
        WriteNumberPreference(key, g_prefMainGameFullScreen, &gConfig.wc.bFullScreen);
        ClosePreferences(key);
    }
}

void WritePrefs()
{
    WritePrefsToRegistry();
}

EInstallation FindInstallation()
{
    i32 file;
    strcpy(gText, "DATA\\H3BITMAP.LOD");
    file = platform::openDescriptor(gText);
    if (file == -1) {
        if (!platform::changeFolder(gcRegAppPath))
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

// The last seed set through the game, shared with the obstacle phase.
static i32 iLastSeed = 0x08156a03;

// Retail bug: the game has only one sequence of random numbers. The puzzle
// map, a new hero level and every fight start it again from a fixed number.
// Whoever does the same things before the week ends can get the same week,
// month and tavern heroes again.
void SRand(i32 iSeed)
{
    iLastSeed = iSeed;
    GameSrand(iSeed);
}

i32 lastSeed() { return iLastSeed; }

i32 SRandom(i32 iLower, i32 iUpper)
{
    return Random(iLower, iUpper);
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
    // The game inlined the 15-bit rand() here. ERA redirects that
    // entry point separately from its full-range Random function.
    i32 skip = NumbersLeft > 1 ? GameRand() % NumbersLeft : 0;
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
    if (gHDOptions.active) {
        // The HD edition takes the product in 64 bits, capped at the
        // largest value, and lets a disk whose free space cannot be read
        // save too.
        const u32 mostBytes = ~0u;
        if (!ok)
            return mostBytes;
        const u64 bytes = static_cast<u64>(numberOfFreeClusters)
            * sectorsPerCluster * bytesPerSector;
        return bytes > mostBytes ? mostBytes : static_cast<u32>(bytes);
    }
    if (!ok)
        return 0;
    // Retail bug: the 32-bit product wraps once 4 GiB or more is free.
    space = numberOfFreeClusters * sectorsPerCluster * bytesPerSector;
    return space;
}
