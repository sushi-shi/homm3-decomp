#include <direct.h>
#include <fcntl.h>
#include <io.h>
#include <limits.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "misc.h"

#include "combatoptionswindow.h"
#include "gamefolders.h"
#include "hdoptions.h"
#include "kb.h"
#include "kbwin.h"
#include "prefs.h"
#include "screen.h"
#include "screengeometry.h"
#include "smackmgr.h"
#include "systemoptionswindow.h"
#include "terrain.h"
#include "wingraph.h"

static void ReadPrefsFromRegistry();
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

// A roll that only changes what this machine shows or plays: battle
// music, fidgets, lightning, animated icons. Every machine of a network
// game must draw the game's rolls in the same order, but these run a
// different number of times on each (another frame rate, the music
// switched off), so the original fell out of step. With HD+ they draw
// from a sequence of their own in network games, made like the C
// library's, seeded from the clock.
i32 DisplayRandom(i32 min, i32 max)
{
    if (!gbRemoteOn || !gHDOptions.hdPlus)
        return Random(min, max);
    if (max == min)
        return max;
    if (max < min)
        return min;
    // The C library's rand multiplies its state, adds to it and answers
    // the bits from the 16th up.
    const u32 multiplier = 214013U;
    const u32 increment = 2531011U;
    const i32 answerShift = 16;
    static u32 state = GameTime::Get();
    state = state * multiplier + increment;
    const i32 value = static_cast<i32>((state >> answerShift) & RAND_MAX);
    return value % (max - min + 1) + min;
}

i32 Random(i32 min, i32 max)
{
    if (max == min)
        return max;
    if (max < min)
        return min;
    i32 result = rand() % (max - min + 1) + min;
    return result;
}

void GenerateUniqueSystemID()
{
    const i32 numCharacters = 36;
    const char* characters =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";

    memset(gConfig.cUniqueSystemID, 0, sizeof(gConfig.cUniqueSystemID));
    // The original added the clock three times into a signed number. On a
    // computer up for more than eight days that turned negative, and the
    // characters were read from in front of the table.
    u32 value = 0;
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
    gConfig.wc.bShowMenu &= 1;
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

// Registry names shared by the Windows preference reader and writer.
static const char* const g_prefRegKey =
    "SOFTWARE\\New World Computing\\Heroes of Might and Magic\xae" " III\\1.0";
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
static const char* const g_prefMainGameShowMenu =
    "Main Game Show Menu";
static const char* const g_prefMainGameX =
    "Main Game X";
static const char* const g_prefMainGameY =
    "Main Game Y";
static const char* const g_prefMainGameFullScreen =
    "Main Game Full Screen";
static const char* const g_prefAppPath =
    "AppPath";
static const char* const g_prefCdDrive =
    "CDDrive";
static const char* const g_prefUniqueSystemId =
    "Unique System ID";
static const char* const g_prefShowIntro =
    "Show Intro";

// Where the preferences are kept. The original game keeps them under
// the registry key above. With the HD data folder and its setting
// Sys.WriteToIniInsteadRegistry (on by default) every value name is a
// key of the player's settings file instead, _HD3_Data\Settings\sod.ini:
//
//     <Music Volume> = 5
//     <Network Default Name> = "Player"
//
// A value the file lacks, or a key without a value, reads as missing, so
// the game keeps its default. As with the registry, opening rereads the
// file and closing writes it, so copies of the game running side by side
// see each other's preferences.
//
// access is for a key that exists: one made here asks for no rights.
static LONG OpenPreferences(bool create, REGSAM access, HKEY* key)
{
    if (gHDOptions.PreferencesInSettingsFile()) {
        *key = NULL;
        gHDOptions.ReloadSettings();
        return ERROR_SUCCESS;
    }
    if (create)
        return RegCreateKeyA(HKEY_LOCAL_MACHINE, g_prefRegKey, key);
    return RegOpenKeyExA(HKEY_LOCAL_MACHINE, g_prefRegKey, 0, access, key);
}

// A number in the file reads as a DWORD of up to *size bytes, a string
// as up to *size bytes, its terminator included when there is room.
// *size becomes the count copied.
static LONG ReadPreference(HKEY key, const char* name, DWORD* type,
                           void* data, DWORD* size)
{
    if (!gHDOptions.PreferencesInSettingsFile())
        return RegQueryValueExA(key, name, NULL, type,
                                static_cast<BYTE*>(data), size);
    const THDIni& settings = gHDOptions.Settings();
    if (settings.ValueCount(name) <= 0)
        return ERROR_FILE_NOT_FOUND;
    const char* text = settings.GetString(name, ONLY_VALUE, NULL);
    if (text) {
        if (data && size) {
            const DWORD length = strlen(text) + 1;
            *size = length < *size ? length : *size;
            memcpy(data, text, *size);
        }
        if (type)
            *type = REG_SZ;
    } else {
        const i32 number = settings.GetInt(name, ONLY_VALUE, 0);
        if (data && size) {
            *size = sizeof(number) < *size ? sizeof(number) : *size;
            memcpy(data, &number, *size);
        }
        if (type)
            *type = REG_DWORD;
    }
    return ERROR_SUCCESS;
}

// Strings are written as strings, everything else as the number in the
// first four bytes.
static LONG WritePreference(HKEY key, const char* name, DWORD type,
                            const void* data, DWORD size)
{
    if (!gHDOptions.PreferencesInSettingsFile())
        return RegSetValueExA(key, name, 0, type,
                              static_cast<const BYTE*>(data), size);
    if (!data)
        return ERROR_FILE_NOT_FOUND;
    THDIni& settings = gHDOptions.Settings();
    if (type == REG_SZ)
        settings.SetString(name, ONLY_VALUE, static_cast<const char*>(data));
    else
        settings.SetInt(name, ONLY_VALUE, *static_cast<const i32*>(data));
    return ERROR_SUCCESS;
}

static LONG ClosePreferences(HKEY key)
{
    if (!gHDOptions.PreferencesInSettingsFile())
        return RegCloseKey(key);
    gHDOptions.SaveSettings();
    return ERROR_SUCCESS;
}

void SetGameDefaults()
{
    LONG result;

    SetDefaultSystemOptions();
    SetDefaultCombatOptions();
    gConfig.lastMusicVolume = gConfig.musicOn = 5;
    gConfig.lastSoundVolume = gConfig.soundOn = 5;
    gConfig.AutoSave = 1;
    gConfig.BlackoutComputer = 0;
    gConfig.wc.bShowMenu = 1;
    gConfig.wc.winX = 10;
    gConfig.wc.winY = 10;
    gConfig.wc.bFullScreen = 1;
    gbFirstTimeThrough = 1;
    strcpy(gConfig.cNetName, "Player");
    GenerateUniqueSystemID();
    gConfig.bFirstInstall = 0;

    _getcwd(gcRegAppPath, sizeof(gcRegAppPath));
    strcat(gcRegAppPath,
        "\\");

    HKEY key = NULL;
    result = OpenPreferences(false, KEY_ALL_ACCESS, &key);
    if (result == ERROR_SUCCESS) {
        WritePreference(key, g_prefAppPath, REG_SZ, gcRegAppPath,
            strlen(gcRegAppPath));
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

// Save the default value when the setting does not exist.
static DWORD readRegistryDword(HKEY key, const char* name, DWORD defaultValue)
{
    DWORD value;
    DWORD size = sizeof(value);
    if (ReadPreference(key, name, NULL, &value, &size) != ERROR_SUCCESS) {
        value = defaultValue;
        WritePreference(key, name, REG_DWORD, &value, sizeof(value));
    }
    return value;
}

// The first music volume query checks whether preferences exist at all.
// If it fails, install the defaults. Otherwise reread it with the other
// settings, reusing cbData for values of the same size.
static void ReadPrefsFromRegistry()
{
    LONG result;
    DWORD type;
    HKEY key;
    DWORD cbData;
    char appPath[260];

    result = OpenPreferences(true, 0, &key);
    if (result == ERROR_SUCCESS) {
        giShowIntro = readRegistryDword(key, g_prefShowIntro, 1);

        cbData = 4;
        if (ReadPreference(key, g_prefMusicVolume, &type,
                &gConfig.musicOn, &cbData) != ERROR_SUCCESS) {
            memset(&gConfig, 0, sizeof(gConfig));
            SetGameDefaults();
            ClosePreferences(key);
            WritePrefs();
            return;
        }

        ReadPreference(key, g_prefMusicVolume, &type,
            &gConfig.musicOn, &cbData);
        ReadPreference(key, g_prefSoundVolume, &type,
            &gConfig.soundOn, &cbData);
        ReadPreference(key, g_prefLastMusicVolume, &type,
            &gConfig.lastMusicVolume, &cbData);
        ReadPreference(key, g_prefLastSoundVolume, &type,
            &gConfig.lastSoundVolume, &cbData);
        ReadPreference(key, g_prefWalkSpeed, &type,
            &gConfig.walkSpeed[WALK_SPEED_HUMAN], &cbData);
        ReadPreference(key, g_prefComputerWalkSpeed, &type,
            &gConfig.walkSpeed[WALK_SPEED_COMPUTER], &cbData);
        ReadPreference(key, g_prefShowRoute, &type,
            &gConfig.ShowRoute, &cbData);
        ReadPreference(key, g_prefMoveReminder, &type,
            &gConfig.MoveReminder, &cbData);
        ReadPreference(key, g_prefQuickCombat, &type,
            &gConfig.QuickCombat, &cbData);
        ReadPreference(key, g_prefVideoSubtitles, &type,
            &gConfig.VideoSubtitles, &cbData);
        ReadPreference(key, g_prefTownOutlines, &type,
            &gConfig.TownOutlines, &cbData);
        ReadPreference(key, g_prefAnimateSpellBook, &type,
            &gConfig.AnimateSpellBook, &cbData);
        ReadPreference(key, g_prefWindowScrollSpeed, &type,
            &gConfig.WindowScrollSpeed, &cbData);
        ReadPreference(key, g_prefBlackoutComputer, &type,
            &gConfig.BlackoutComputer, &cbData);
        ReadPreference(key, g_prefFirstTime, &type,
            &gbFirstTimeThrough, &cbData);
        ReadPreference(key, g_prefTestDecomp, &type,
            &giTestDecomp, &cbData);
        ReadPreference(key, g_prefTestRead, &type,
            &giTestRead, &cbData);
        ReadPreference(key, g_prefTestBlit, &type,
            &giTestBlit, &cbData);
        ReadPreference(key, g_prefBinkVideo, &type,
            &gConfig.PreferBink, &cbData);

        cbData = 4;
        ReadPreference(key, g_prefUniqueSystemId, &type,
            gConfig.cUniqueSystemID, &cbData);
        gConfig.cUniqueSystemID[3] = 0;
        // Retail bug: the game accepted up to 31 bytes from the registry
        // even though player names have room for only 20 characters.
        cbData = kNetworkNameReadBytes;
        ReadPreference(key, g_prefNetworkDefaultName, &type,
            gConfig.cNetName, &cbData);
#if HOMM3_FIX_BUGS
        gConfig.cNetName[kMaxPlayerNameLength] = '\0';
#else
        gConfig.cNetName[kNetworkNameReadBytes] = '\0';
#endif
        cbData = 4;
        ReadPreference(key, g_prefAutosave, &type,
            &gConfig.AutoSave, &cbData);
        ReadPreference(key, g_prefShowCombatGrid, &type,
            &gConfig.bCombatShowEntireGrid, &cbData);
        ReadPreference(key, g_prefShowCombatMouseHex, &type,
            &gConfig.bCombatShowMouseHex, &cbData);
        ReadPreference(key, g_prefCombatShadeLevel, &type,
            &gConfig.iCombatGridLevel, &cbData);
        ReadPreference(key, g_prefCombatArmyInfoLevel, &type,
            &gConfig.iCombatViewArmy, &cbData);
        ReadPreference(key, g_prefCombatAutoCreatures, &type,
            &gConfig.AutoCreatures, &cbData);
        ReadPreference(key, g_prefCombatAutoSpells, &type,
            &gConfig.AutoSpells, &cbData);
        ReadPreference(key, g_prefCombatCatapult, &type,
            &gConfig.AutoCatapult, &cbData);
        ReadPreference(key, g_prefCombatBallista, &type,
            &gConfig.AutoBallista, &cbData);
        ReadPreference(key, g_prefCombatFirstAidTent, &type,
            &gConfig.AutoFirstAidTent, &cbData);
        ReadPreference(key, g_prefCombatSpeed, &type,
            &gConfig.iCombatSpeed, &cbData);
        ReadPreference(key, g_prefMainGameShowMenu, &type,
            &gConfig.wc.bShowMenu, &cbData);
        ReadPreference(key, g_prefMainGameX, &type,
            &gConfig.wc.winX, &cbData);
        ReadPreference(key, g_prefMainGameY, &type,
            &gConfig.wc.winY, &cbData);
        ReadPreference(key, g_prefMainGameFullScreen, &type,
            &gConfig.wc.bFullScreen, &cbData);

        // The game reads at most 350 bytes into the 351-byte path buffer.
        cbData = sizeof(gcRegAppPath) - 1;
        _getcwd(appPath, sizeof(appPath));
        strcat(appPath, "\\");
        if (ReadPreference(key, g_prefAppPath, &type, gcRegAppPath, &cbData)
                != ERROR_SUCCESS ||
                stricmp(gcRegAppPath, appPath) != 0) {
            strcpy(gcRegAppPath, appPath);
            WritePreference(key, g_prefAppPath, REG_SZ,
                gcRegAppPath, strlen(gcRegAppPath));
        }

        cbData = sizeof(gcRegCDRomPath);
        if (ReadPreference(key, g_prefCdDrive, &type, gcRegCDRomPath,
                &cbData) != ERROR_SUCCESS)
            strcpy(gcRegCDRomPath,
                "");
        ClosePreferences(key);

        if (gConfig.wc.winX > GetDesktopWidth() - gScreen.width)
            gConfig.wc.winX = GetDesktopWidth() - gScreen.width;
        if (gConfig.wc.winY > GetDesktopHeight() - gScreen.height)
            gConfig.wc.winY = GetDesktopHeight() - gScreen.height;
        if (gConfig.wc.winX < 0)
            gConfig.wc.winX = 0;
        if (gConfig.wc.winY < 0)
            gConfig.wc.winY = 0;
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
    LONG result;
    HKEY key = NULL;
    result = OpenPreferences(false, KEY_ALL_ACCESS, &key);
    if (result == ERROR_SUCCESS) {
        WritePreference(key, g_prefMusicVolume, REG_DWORD,
            &gConfig.musicOn, sizeof(DWORD));
        WritePreference(key, g_prefSoundVolume, REG_DWORD,
            &gConfig.soundOn, sizeof(DWORD));
        WritePreference(key, g_prefLastMusicVolume, REG_DWORD,
            &gConfig.lastMusicVolume, sizeof(DWORD));
        WritePreference(key, g_prefLastSoundVolume, REG_DWORD,
            &gConfig.lastSoundVolume, sizeof(DWORD));
        WritePreference(key, g_prefWalkSpeed, REG_DWORD,
            &gConfig.walkSpeed[WALK_SPEED_HUMAN], sizeof(DWORD));
        WritePreference(key, g_prefComputerWalkSpeed, REG_DWORD,
            &gConfig.walkSpeed[WALK_SPEED_COMPUTER], sizeof(DWORD));
        WritePreference(key, g_prefShowRoute, REG_DWORD,
            &gConfig.ShowRoute, sizeof(DWORD));
        WritePreference(key, g_prefMoveReminder, REG_DWORD,
            &gConfig.MoveReminder, sizeof(DWORD));
        WritePreference(key, g_prefQuickCombat, REG_DWORD,
            &gConfig.QuickCombat, sizeof(DWORD));
        WritePreference(key, g_prefVideoSubtitles, REG_DWORD,
            &gConfig.VideoSubtitles, sizeof(DWORD));
        WritePreference(key, g_prefTownOutlines, REG_DWORD,
            &gConfig.TownOutlines, sizeof(DWORD));
        WritePreference(key, g_prefAnimateSpellBook, REG_DWORD,
            &gConfig.AnimateSpellBook, sizeof(DWORD));
        WritePreference(key, g_prefWindowScrollSpeed, REG_DWORD,
            &gConfig.WindowScrollSpeed, sizeof(DWORD));
        WritePreference(key, g_prefBinkVideo, REG_DWORD,
            &gConfig.PreferBink, sizeof(DWORD));
        WritePreference(key, g_prefBlackoutComputer, REG_DWORD,
            &gConfig.BlackoutComputer, sizeof(DWORD));
        WritePreference(key, g_prefFirstTime, REG_DWORD,
            &gbFirstTimeThrough, sizeof(DWORD));
        WritePreference(key, g_prefTestDecomp, REG_DWORD,
            &giTestDecomp, sizeof(DWORD));
        WritePreference(key, g_prefTestRead, REG_DWORD,
            &giTestRead, sizeof(DWORD));
        WritePreference(key, g_prefTestBlit, REG_DWORD,
            &giTestBlit, sizeof(DWORD));
        WritePreference(key, g_prefUniqueSystemId, REG_SZ,
            gConfig.cUniqueSystemID, sizeof(gConfig.cUniqueSystemID));
        WritePreference(key, g_prefNetworkDefaultName, REG_SZ,
            gConfig.cNetName, kNetworkNameBytes);
        WritePreference(key, g_prefAutosave, REG_DWORD,
            &gConfig.AutoSave, sizeof(DWORD));
        WritePreference(key, g_prefShowCombatGrid, REG_DWORD,
            &gConfig.bCombatShowEntireGrid, sizeof(DWORD));
        WritePreference(key, g_prefShowCombatMouseHex, REG_DWORD,
            &gConfig.bCombatShowMouseHex, sizeof(DWORD));
        WritePreference(key, g_prefCombatShadeLevel, REG_DWORD,
            &gConfig.iCombatGridLevel, sizeof(DWORD));
        WritePreference(key, g_prefCombatArmyInfoLevel, REG_DWORD,
            &gConfig.iCombatViewArmy, sizeof(DWORD));
        WritePreference(key, g_prefCombatAutoCreatures, REG_DWORD,
            &gConfig.AutoCreatures, sizeof(DWORD));
        WritePreference(key, g_prefCombatAutoSpells, REG_DWORD,
            &gConfig.AutoSpells, sizeof(DWORD));
        WritePreference(key, g_prefCombatCatapult, REG_DWORD,
            &gConfig.AutoCatapult, sizeof(DWORD));
        WritePreference(key, g_prefCombatBallista, REG_DWORD,
            &gConfig.AutoBallista, sizeof(DWORD));
        WritePreference(key, g_prefCombatFirstAidTent, REG_DWORD,
            &gConfig.AutoFirstAidTent, sizeof(DWORD));
        WritePreference(key, g_prefCombatSpeed, REG_DWORD,
            &gConfig.iCombatSpeed, sizeof(DWORD));
        WritePreference(key, g_prefMainGameShowMenu, REG_DWORD,
            &gConfig.wc.bShowMenu, sizeof(DWORD));
        WritePreference(key, g_prefMainGameX, REG_DWORD,
            &gConfig.wc.winX, sizeof(DWORD));
        WritePreference(key, g_prefMainGameY, REG_DWORD,
            &gConfig.wc.winY, sizeof(DWORD));
        WritePreference(key, g_prefMainGameFullScreen, REG_DWORD,
            &gConfig.wc.bFullScreen, sizeof(DWORD));
        ClosePreferences(key);
    }
}

void WritePrefs()
{
    WritePrefsToRegistry();
}

#if HOMM3_CHECK_GAME_DISC
static char g_driveRoot[] = "A:\\";

// Drive numbers start at zero for A.
static i32 IsCDDrive(i32 drive)
{
    g_driveRoot[0] = static_cast<char>(drive + 'A');
    return GetDriveTypeA(g_driveRoot) == DRIVE_CDROM;
}

// Try the registered drive first, then scan CD-ROM drives from C onward
// twice with a three-second pause. Save the first drive with the archive.
static i32 FindGameDisc()
{
    i32 file;
    char numDrives;

    DWORD drives = 0;
    i32 drive;
    drives = GetLogicalDrives();
    if (strlen(gcRegCDRomPath) > 0) {
        g_archiveDriveLetter = gcRegCDRomPath[0];
        drive = toupper(g_archiveDriveLetter) - 'A';
        if ((drives & (1 << drive)) && IsCDDrive(drive)) {
            file = open(get_video_file_name().c_str(), _O_BINARY);
            if (file != -1) {
                close(file);
                return CD_ROM_READY;
            }
        }
    }

    char cdDrives[26] = { 0 };
    i32 count = 0;
    MCIERROR mciResult;
    i32 attempt;
    char result[256];
    char command[256];
    for (drive = 2; drive < 26; drive++) {
        if ((drives & (1 << drive)) && IsCDDrive(drive))
            cdDrives[count++] = static_cast<char>(drive);
    }

    numDrives = static_cast<char>(count);
    for (attempt = 0; attempt < 2; attempt++) {
        for (drive = 0; drive < numDrives; drive++) {
            wsprintfA(command, "open %c: type cdaudio alias CD", cdDrives[drive] + 'A');
            mciResult = mciSendStringA(command, result, 255, NULL);
            if (!mciResult) {
                wsprintfA(command, "info CD UPC wait");
                mciResult = mciSendStringA(command, result, 255, NULL);
                wsprintfA(command, "info CD identity wait");
                mciResult = mciSendStringA(command, result, 255, NULL);
                wsprintfA(command, "close CD");
                mciResult = mciSendStringA(command, result, 255, NULL);
            }
            g_archiveDriveLetter = static_cast<char>(cdDrives[drive] + 'A');
            file = open(get_video_file_name().c_str(), _O_BINARY);
            if (file == -1)
                continue;
            i32 position = _lseek(file, 0, SEEK_END);
            if (position != -1) {
                position = _lseek(file, -100, SEEK_CUR);
                if (position != -1)
                    position = read(file, result, 100);
            }
            close(file);
            LONG status;
            HKEY key = NULL;
            status = OpenPreferences(false, KEY_WRITE, &key);
            if (status == ERROR_SUCCESS) {
                gcRegCDRomPath[0] = static_cast<char>(cdDrives[drive] + 'A');
                gcRegCDRomPath[1] = ':';
                gcRegCDRomPath[2] = '\0';
                attempt = WritePreference(key, g_prefCdDrive, REG_SZ,
                    gcRegCDRomPath, strlen(gcRegCDRomPath));
                ClosePreferences(key);
            }
            return CD_ROM_READY;
        }
        Sleep(3000);
    }
    return CD_ROM_DISC_MISSING;
}
#endif

i32 SetupCDDrive()
{
    i32 file;
    strcpy(gText, "DATA\\H3BITMAP.LOD");
    file = open(gText, _O_BINARY);
    if (file == -1) {
        if (_chdir(gcRegAppPath) == -1)
            return CD_ROM_GAME_DIRECTORY_MISSING;
        file = open(gText, _O_BINARY);
        if (file == -1)
            return CD_ROM_DATA_FILES_MISSING;
    }
    close(file);

#if HOMM3_CHECK_GAME_DISC
    return FindGameDisc();
#else
    return CD_ROM_NOT_REQUIRED;
#endif
}

i32 FileSize(char* filename)
{
    FILE* stream = fopen(filename, "r+b");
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
    srand(iSeed);
}

i32 SRandom(i32 iLower, i32 iUpper)
{
    if (iUpper == iLower)
        return iUpper;
    if (iUpper < iLower)
        return iLower;
    i32 value = rand();
    i32 result = value % (iUpper - iLower + 1) + iLower;
    return result;
}

std::string format_string(const char* format, ...)
{
    // Retail bug: vsprintf does not check whether the result fits here.
    static char buffer[512];
    va_list marker;
    va_start(marker, format);
    vsprintf(buffer, format, marker);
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
    DWORD sectorsPerCluster = 0;
    DWORD bytesPerSector = 0;
    DWORD numberOfFreeClusters = 0;
    DWORD totalNumberOfClusters = 0;
    u32 space = 0;

    BOOL ok = GetDiskFreeSpaceA(NULL, &sectorsPerCluster, &bytesPerSector,
                                &numberOfFreeClusters, &totalNumberOfClusters);
    if (gHDOptions.active) {
        // The HD edition takes the product in 64 bits, capped at the
        // largest value, and lets a disk whose free space cannot be read
        // save too.
        if (!ok)
            return ULONG_MAX;
        u64 bytes = static_cast<u64>(numberOfFreeClusters)
            * sectorsPerCluster * bytesPerSector;
        if (bytes > ULONG_MAX)
            bytes = ULONG_MAX;
        return static_cast<u32>(bytes);
    }
    if (!ok)
        return 0;
    // Retail bug: the 32-bit product wraps once 4 GiB or more is free.
    space = numberOfFreeClusters * sectorsPerCluster * bytesPerSector;
    return space;
}
