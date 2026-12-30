#include <direct.h>
#include <fcntl.h>
#include <io.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "misc.h"
#include "era.h"
#include "era_plugin_random.h"
#include "era_random.h"
#include "era_profile.h"

#include "combatoptionswindow.h"
#include "kb.h"
#include "kbwin.h"
#include "prefs.h"
#include "screen.h"
#include "smackmgr.h"
#include "systemoptionswindow.h"
#include "terrain.h"
#include "wingraph.h"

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

void __cdecl Era::seedMap(unsigned value)
{
    g_gameRolls.seed(value);
}

int __cdecl Era::mapRoll()
{
    return g_gameRolls.next() & RAND_MAX;
}

// rand() returns only the low 15 bits (Tweaks.Hook_Rand, +71DFE).
// SRand additionally records the seed. srand() alone leaves that field.
int __cdecl GameRand()
{
    if (!Era::useEraRolls())
        return rand();
    return Era::ObstacleRolls::active() ? g_obstacles.next() : Era::mapRoll();
}

void GameSrand(u32 value)
{
    if (!Era::useEraRolls())
        srand(value);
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

i32 VisualRandom(i32 low, i32 high)
{
    return Era::plugins() ? g_visualRandom.between(low, high) : Random(low, high);
}

i32 CombatChoiceRandom(i32 low, i32 high)
{
    return Era::plugins() ? g_combatChoiceRandom.between(low, high) : Random(low, high);
}

i32 CombatTrackRandom(i32 low, i32 high)
{
    return Era::plugins() ? g_combatTrackRandom.between(low, high) : SRandom(low, high);
}

// In network games use the clock for local effects such as creature
// fidgets. That leaves the shared sequence of game rolls unchanged.
i32 SafeRandom(i32 min, i32 max)
{
    if (!gbRemoteOn)
        return VisualRandom(min, max);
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
    if (Era::useEraRolls()) {
        if (Era::ObstacleRolls::active())
            return g_obstacles.between(min, max);
        return g_gameRolls.between(min, max);
    }
    i32 result = rand() % (max - min + 1) + min;
    return result;
}

char Era::profileIdCharacter(u32 total, bool initial, bool installed)
{
    static const char characters[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";
    // A long uptime sets the sign bit. Keep Complete's defined results,
    // but never read before its alphabet on a negative remainder.
    if (!installed) {
        if (initial)
            return char('A' + i32(total) % 26);
        const i32 index = i32(total) % 36;
        if (index >= 0)
            return characters[index];
    }
    return characters[total % (initial ? 26u : 36u)];
}

void GenerateUniqueSystemID()
{
    memset(gConfig.cUniqueSystemID, 0, sizeof(gConfig.cUniqueSystemID));
    // Preferences can be initialized before the first scenario opens the VM.
    const bool installed = Era::installed();
    u32 value = 0;
    for (i32 i = 2; i >= 0; --i) {
        value += GameRand() + 1 + GameTime::Get();
        gConfig.cUniqueSystemID[i] = Era::profileIdCharacter(value, i == 0, installed);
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

// Registry names shared by the Windows preference reader and writer.
static const char* const g_prefRegKey =
    "SOFTWARE\\New World Computing\\Heroes of Might and Magic\xae" " III\\1.0";

// Profile launches must leave an existing installation's AppPath and
// preferences intact, including on the very first startup.
LONG openPreferences(HKEY* key, bool create)
{
    HKEY root = Era::profileDirectory() ? HKEY_CURRENT_USER : HKEY_LOCAL_MACHINE;
    const char* name = Era::profileDirectory() ? "Software\\H3ERA" : g_prefRegKey;
    if (create)
        return RegCreateKeyA(root, name, key);
    return RegOpenKeyExA(root, name, 0, KEY_ALL_ACCESS, key);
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
    result = openPreferences(&key);
    if (result == ERROR_SUCCESS) {
        RegSetValueExA(key, g_prefAppPath, 0, REG_SZ,
            static_cast<const BYTE*>(static_cast<const void*>(
                gcRegAppPath)), strlen(gcRegAppPath));
        RegCloseKey(key);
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
// Settings that somebody has stored stay as they are.
static void SetEraDefaults()
{
    SetDefaultSystemOptions();
    SetDefaultCombatOptions();
    strcpy(gConfig.cNetName, "Player");
    gConfig.AutoSave = true;
    gConfig.wc.bFullScreen = true;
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
    gConfig.wc.bShowMenu = false;
    gConfig.wc.winX = 353;
    gConfig.wc.winY = 113;
    gbFirstTimeThrough = false;
    giShowIntro = false;
}

// Save the default value when the setting does not exist.
static DWORD readRegistryDword(HKEY key, const char* name, DWORD defaultValue)
{
    DWORD value;
    DWORD size = sizeof(value);
    if (RegQueryValueExA(key, name, NULL, NULL,
            static_cast<BYTE*>(static_cast<void*>(&value)), &size) != ERROR_SUCCESS) {
        value = defaultValue;
        RegSetValueExA(key, name, 0, REG_DWORD,
            static_cast<const BYTE*>(static_cast<const void*>(&value)), sizeof(value));
    }
    return value;
}

// Complete uses Music Volume as its first-run marker. ERA fills each
// missing preference from the shipped file, keeping any other stored values.
static void ReadPrefsFromRegistry()
{
    LONG result;
    DWORD type;
    HKEY key;
    DWORD cbData;
    char appPath[260];

    const bool installed = Era::installed();
    if (installed)
        SetEraDefaults();
    result = openPreferences(&key, true);
    if (result == ERROR_SUCCESS) {
        giShowIntro = readRegistryDword(key, g_prefShowIntro, installed ? 0 : 1);

        cbData = 4;
        if (!installed && RegQueryValueExA(key, g_prefMusicVolume, NULL, &type,
                static_cast<BYTE*>(static_cast<void*>(
                    &gConfig.musicOn)), &cbData)
                != ERROR_SUCCESS) {
            memset(&gConfig, 0, sizeof(gConfig));
            SetGameDefaults();
            RegCloseKey(key);
            WritePrefs();
            return;
        }

        RegQueryValueExA(key, g_prefMusicVolume, NULL, &type,
            static_cast<BYTE*>(static_cast<void*>(
                &gConfig.musicOn)), &cbData);
        RegQueryValueExA(key, g_prefSoundVolume, NULL, &type,
            static_cast<BYTE*>(static_cast<void*>(
                &gConfig.soundOn)), &cbData);
        RegQueryValueExA(key, g_prefLastMusicVolume, NULL, &type,
            static_cast<BYTE*>(static_cast<void*>(
                &gConfig.lastMusicVolume)), &cbData);
        RegQueryValueExA(key, g_prefLastSoundVolume, NULL, &type,
            static_cast<BYTE*>(static_cast<void*>(
                &gConfig.lastSoundVolume)), &cbData);
        RegQueryValueExA(key, g_prefWalkSpeed, NULL, &type,
            static_cast<BYTE*>(static_cast<void*>(
                &gConfig.walkSpeed[1])), &cbData);
        RegQueryValueExA(key, g_prefComputerWalkSpeed, NULL, &type,
            static_cast<BYTE*>(static_cast<void*>(
                &gConfig.walkSpeed[0])), &cbData);
        RegQueryValueExA(key, g_prefShowRoute, NULL, &type,
            static_cast<BYTE*>(static_cast<void*>(
                &gConfig.ShowRoute)), &cbData);
        RegQueryValueExA(key, g_prefMoveReminder, NULL, &type,
            static_cast<BYTE*>(static_cast<void*>(
                &gConfig.MoveReminder)), &cbData);
        RegQueryValueExA(key, g_prefQuickCombat, NULL, &type,
            static_cast<BYTE*>(static_cast<void*>(
                &gConfig.QuickCombat)), &cbData);
        RegQueryValueExA(key, g_prefVideoSubtitles, NULL, &type,
            static_cast<BYTE*>(static_cast<void*>(
                &gConfig.VideoSubtitles)), &cbData);
        RegQueryValueExA(key, g_prefTownOutlines, NULL, &type,
            static_cast<BYTE*>(static_cast<void*>(
                &gConfig.TownOutlines)), &cbData);
        RegQueryValueExA(key, g_prefAnimateSpellBook, NULL, &type,
            static_cast<BYTE*>(static_cast<void*>(
                &gConfig.AnimateSpellBook)), &cbData);
        RegQueryValueExA(key, g_prefWindowScrollSpeed, NULL, &type,
            static_cast<BYTE*>(static_cast<void*>(
                &gConfig.WindowScrollSpeed)), &cbData);
        RegQueryValueExA(key, g_prefBlackoutComputer, NULL, &type,
            static_cast<BYTE*>(static_cast<void*>(
                &gConfig.BlackoutComputer)), &cbData);
        RegQueryValueExA(key, g_prefFirstTime, NULL, &type,
            static_cast<BYTE*>(static_cast<void*>(
                &gbFirstTimeThrough)), &cbData);
        RegQueryValueExA(key, g_prefTestDecomp, NULL, &type,
            static_cast<BYTE*>(static_cast<void*>(
                &giTestDecomp)), &cbData);
        RegQueryValueExA(key, g_prefTestRead, NULL, &type,
            static_cast<BYTE*>(static_cast<void*>(
                &giTestRead)), &cbData);
        RegQueryValueExA(key, g_prefTestBlit, NULL, &type,
            static_cast<BYTE*>(static_cast<void*>(
                &giTestBlit)), &cbData);
        RegQueryValueExA(key, g_prefBinkVideo, NULL, &type,
            static_cast<BYTE*>(static_cast<void*>(
                &gConfig.PreferBink)), &cbData);

        cbData = 4;
        RegQueryValueExA(key, g_prefUniqueSystemId, NULL, &type,
            static_cast<BYTE*>(static_cast<void*>(
                gConfig.cUniqueSystemID)), &cbData);
        gConfig.cUniqueSystemID[3] = 0;
        // Retail bug: the game accepted up to 31 bytes from the registry
        // even though player names have room for only 20 characters.
        cbData = kNetworkNameReadBytes;
        RegQueryValueExA(key, g_prefNetworkDefaultName, NULL, &type,
            static_cast<BYTE*>(static_cast<void*>(
                gConfig.cNetName)), &cbData);
#if HOMM3_FIX_BUGS
        gConfig.cNetName[kMaxPlayerNameLength] = '\0';
#else
        gConfig.cNetName[kNetworkNameReadBytes] = '\0';
#endif
        cbData = 4;
        RegQueryValueExA(key, g_prefAutosave, NULL, &type,
            static_cast<BYTE*>(static_cast<void*>(
                &gConfig.AutoSave)), &cbData);
        RegQueryValueExA(key, g_prefShowCombatGrid, NULL, &type,
            static_cast<BYTE*>(static_cast<void*>(
                &gConfig.bCombatShowEntireGrid)), &cbData);
        RegQueryValueExA(key, g_prefShowCombatMouseHex, NULL, &type,
            static_cast<BYTE*>(static_cast<void*>(
                &gConfig.bCombatShowMouseHex)), &cbData);
        RegQueryValueExA(key, g_prefCombatShadeLevel, NULL, &type,
            static_cast<BYTE*>(static_cast<void*>(
                &gConfig.iCombatGridLevel)), &cbData);
        RegQueryValueExA(key, g_prefCombatArmyInfoLevel, NULL, &type,
            static_cast<BYTE*>(static_cast<void*>(
                &gConfig.iCombatViewArmy)), &cbData);
        RegQueryValueExA(key, g_prefCombatAutoCreatures, NULL, &type,
            static_cast<BYTE*>(static_cast<void*>(
                &gConfig.AutoCreatures)), &cbData);
        RegQueryValueExA(key, g_prefCombatAutoSpells, NULL, &type,
            static_cast<BYTE*>(static_cast<void*>(
                &gConfig.AutoSpells)), &cbData);
        RegQueryValueExA(key, g_prefCombatCatapult, NULL, &type,
            static_cast<BYTE*>(static_cast<void*>(
                &gConfig.AutoCatapult)), &cbData);
        RegQueryValueExA(key, g_prefCombatBallista, NULL, &type,
            static_cast<BYTE*>(static_cast<void*>(
                &gConfig.AutoBallista)), &cbData);
        RegQueryValueExA(key, g_prefCombatFirstAidTent, NULL, &type,
            static_cast<BYTE*>(static_cast<void*>(
                &gConfig.AutoFirstAidTent)), &cbData);
        RegQueryValueExA(key, g_prefCombatSpeed, NULL, &type,
            static_cast<BYTE*>(static_cast<void*>(
                &gConfig.iCombatSpeed)), &cbData);
        RegQueryValueExA(key, g_prefMainGameShowMenu, NULL, &type,
            static_cast<BYTE*>(static_cast<void*>(
                &gConfig.wc.bShowMenu)), &cbData);
        RegQueryValueExA(key, g_prefMainGameX, NULL, &type,
            static_cast<BYTE*>(static_cast<void*>(
                &gConfig.wc.winX)), &cbData);
        RegQueryValueExA(key, g_prefMainGameY, NULL, &type,
            static_cast<BYTE*>(static_cast<void*>(
                &gConfig.wc.winY)), &cbData);
        RegQueryValueExA(key, g_prefMainGameFullScreen, NULL, &type,
            static_cast<BYTE*>(static_cast<void*>(
                &gConfig.wc.bFullScreen)), &cbData);

        // The game reads at most 350 bytes into the 351-byte path buffer.
        cbData = sizeof(gcRegAppPath) - 1;
        _getcwd(appPath, sizeof(appPath));
        strcat(appPath, "\\");
        if (RegQueryValueExA(key, g_prefAppPath, NULL, &type,
                static_cast<BYTE*>(static_cast<void*>(gcRegAppPath)),
                &cbData)
                != ERROR_SUCCESS ||
                stricmp(gcRegAppPath, appPath) != 0) {
            strcpy(gcRegAppPath, appPath);
            RegSetValueExA(key, g_prefAppPath, 0, REG_SZ,
                static_cast<const BYTE*>(static_cast<const void*>(
                    gcRegAppPath)),
                strlen(gcRegAppPath));
        }

        cbData = sizeof(gcRegCDRomPath);
        if (RegQueryValueExA(key, g_prefCdDrive, NULL, &type,
                static_cast<BYTE*>(static_cast<void*>(gcRegCDRomPath)),
                &cbData) != ERROR_SUCCESS)
            strcpy(gcRegCDRomPath,
                "");
        RegCloseKey(key);

        if (gConfig.wc.winX > GetDesktopWidth() - SCREEN_WIDTH)
            gConfig.wc.winX = GetDesktopWidth() - SCREEN_WIDTH;
        if (gConfig.wc.winY > GetDesktopHeight() - SCREEN_HEIGHT)
            gConfig.wc.winY = GetDesktopHeight() - SCREEN_HEIGHT;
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
    result = openPreferences(&key);
    if (result == ERROR_SUCCESS) {
        RegSetValueExA(key, g_prefMusicVolume, 0, REG_DWORD,
            static_cast<const BYTE*>(static_cast<const void*>(
                &gConfig.musicOn)), 4);
        RegSetValueExA(key, g_prefSoundVolume, 0, REG_DWORD,
            static_cast<const BYTE*>(static_cast<const void*>(
                &gConfig.soundOn)), 4);
        RegSetValueExA(key, g_prefLastMusicVolume, 0, REG_DWORD,
            static_cast<const BYTE*>(static_cast<const void*>(
                &gConfig.lastMusicVolume)), 4);
        RegSetValueExA(key, g_prefLastSoundVolume, 0, REG_DWORD,
            static_cast<const BYTE*>(static_cast<const void*>(
                &gConfig.lastSoundVolume)), 4);
        RegSetValueExA(key, g_prefWalkSpeed, 0, REG_DWORD,
            static_cast<const BYTE*>(static_cast<const void*>(
                &gConfig.walkSpeed[1])), 4);
        RegSetValueExA(key, g_prefComputerWalkSpeed, 0, REG_DWORD,
            static_cast<const BYTE*>(static_cast<const void*>(
                &gConfig.walkSpeed[0])), 4);
        RegSetValueExA(key, g_prefShowRoute, 0, REG_DWORD,
            static_cast<const BYTE*>(static_cast<const void*>(
                &gConfig.ShowRoute)), 4);
        RegSetValueExA(key, g_prefMoveReminder, 0, REG_DWORD,
            static_cast<const BYTE*>(static_cast<const void*>(
                &gConfig.MoveReminder)), 4);
        RegSetValueExA(key, g_prefQuickCombat, 0, REG_DWORD,
            static_cast<const BYTE*>(static_cast<const void*>(
                &gConfig.QuickCombat)), 4);
        RegSetValueExA(key, g_prefVideoSubtitles, 0, REG_DWORD,
            static_cast<const BYTE*>(static_cast<const void*>(
                &gConfig.VideoSubtitles)), 4);
        RegSetValueExA(key, g_prefTownOutlines, 0, REG_DWORD,
            static_cast<const BYTE*>(static_cast<const void*>(
                &gConfig.TownOutlines)), 4);
        RegSetValueExA(key, g_prefAnimateSpellBook, 0, REG_DWORD,
            static_cast<const BYTE*>(static_cast<const void*>(
                &gConfig.AnimateSpellBook)), 4);
        RegSetValueExA(key, g_prefWindowScrollSpeed, 0, REG_DWORD,
            static_cast<const BYTE*>(static_cast<const void*>(
                &gConfig.WindowScrollSpeed)), 4);
        RegSetValueExA(key, g_prefBinkVideo, 0, REG_DWORD,
            static_cast<const BYTE*>(static_cast<const void*>(
                &gConfig.PreferBink)), 4);
        RegSetValueExA(key, g_prefBlackoutComputer, 0, REG_DWORD,
            static_cast<const BYTE*>(static_cast<const void*>(
                &gConfig.BlackoutComputer)), 4);
        RegSetValueExA(key, g_prefFirstTime, 0, REG_DWORD,
            static_cast<const BYTE*>(static_cast<const void*>(
                &gbFirstTimeThrough)), 4);
        RegSetValueExA(key, g_prefTestDecomp, 0, REG_DWORD,
            static_cast<const BYTE*>(static_cast<const void*>(
                &giTestDecomp)), 4);
        RegSetValueExA(key, g_prefTestRead, 0, REG_DWORD,
            static_cast<const BYTE*>(static_cast<const void*>(
                &giTestRead)), 4);
        RegSetValueExA(key, g_prefTestBlit, 0, REG_DWORD,
            static_cast<const BYTE*>(static_cast<const void*>(
                &giTestBlit)), 4);
        RegSetValueExA(key, g_prefUniqueSystemId, 0, REG_SZ,
            static_cast<const BYTE*>(static_cast<const void*>(
                gConfig.cUniqueSystemID)), sizeof(gConfig.cUniqueSystemID));
        RegSetValueExA(key, g_prefNetworkDefaultName, 0, REG_SZ,
            static_cast<const BYTE*>(static_cast<const void*>(
                gConfig.cNetName)), kNetworkNameBytes);
        RegSetValueExA(key, g_prefAutosave, 0, REG_DWORD,
            static_cast<const BYTE*>(static_cast<const void*>(
                &gConfig.AutoSave)), 4);
        RegSetValueExA(key, g_prefShowCombatGrid, 0, REG_DWORD,
            static_cast<const BYTE*>(static_cast<const void*>(
                &gConfig.bCombatShowEntireGrid)), 4);
        RegSetValueExA(key, g_prefShowCombatMouseHex, 0, REG_DWORD,
            static_cast<const BYTE*>(static_cast<const void*>(
                &gConfig.bCombatShowMouseHex)), 4);
        RegSetValueExA(key, g_prefCombatShadeLevel, 0, REG_DWORD,
            static_cast<const BYTE*>(static_cast<const void*>(
                &gConfig.iCombatGridLevel)), 4);
        RegSetValueExA(key, g_prefCombatArmyInfoLevel, 0, REG_DWORD,
            static_cast<const BYTE*>(static_cast<const void*>(
                &gConfig.iCombatViewArmy)), 4);
        RegSetValueExA(key, g_prefCombatAutoCreatures, 0, REG_DWORD,
            static_cast<const BYTE*>(static_cast<const void*>(
                &gConfig.AutoCreatures)), 4);
        RegSetValueExA(key, g_prefCombatAutoSpells, 0, REG_DWORD,
            static_cast<const BYTE*>(static_cast<const void*>(
                &gConfig.AutoSpells)), 4);
        RegSetValueExA(key, g_prefCombatCatapult, 0, REG_DWORD,
            static_cast<const BYTE*>(static_cast<const void*>(
                &gConfig.AutoCatapult)), 4);
        RegSetValueExA(key, g_prefCombatBallista, 0, REG_DWORD,
            static_cast<const BYTE*>(static_cast<const void*>(
                &gConfig.AutoBallista)), 4);
        RegSetValueExA(key, g_prefCombatFirstAidTent, 0, REG_DWORD,
            static_cast<const BYTE*>(static_cast<const void*>(
                &gConfig.AutoFirstAidTent)), 4);
        RegSetValueExA(key, g_prefCombatSpeed, 0, REG_DWORD,
            static_cast<const BYTE*>(static_cast<const void*>(
                &gConfig.iCombatSpeed)), 4);
        RegSetValueExA(key, g_prefMainGameShowMenu, 0, REG_DWORD,
            static_cast<const BYTE*>(static_cast<const void*>(
                &gConfig.wc.bShowMenu)), 4);
        RegSetValueExA(key, g_prefMainGameX, 0, REG_DWORD,
            static_cast<const BYTE*>(static_cast<const void*>(
                &gConfig.wc.winX)), 4);
        RegSetValueExA(key, g_prefMainGameY, 0, REG_DWORD,
            static_cast<const BYTE*>(static_cast<const void*>(
                &gConfig.wc.winY)), 4);
        RegSetValueExA(key, g_prefMainGameFullScreen, 0, REG_DWORD,
            static_cast<const BYTE*>(static_cast<const void*>(
                &gConfig.wc.bFullScreen)), 4);
        RegCloseKey(key);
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
            status = openPreferences(&key);
            if (status == ERROR_SUCCESS) {
                gcRegCDRomPath[0] = static_cast<char>(cdDrives[drive] + 'A');
                gcRegCDRomPath[1] = ':';
                gcRegCDRomPath[2] = '\0';
                attempt = RegSetValueExA(key, g_prefCdDrive, 0, REG_SZ,
                    static_cast<const BYTE*>(static_cast<const void*>(
                        gcRegCDRomPath)),
                    strlen(gcRegCDRomPath));
                RegCloseKey(key);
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
        if (Era::profileDirectory())
            return CD_ROM_DATA_FILES_MISSING;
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
    if (Era::profileDirectory()) {
        ULARGE_INTEGER available;
        if (!GetDiskFreeSpaceExA(Era::fileDirectory("games"), &available, NULL, NULL))
            return 0;
        return available.HighPart ? MAXDWORD : available.LowPart;
    }

    DWORD sectorsPerCluster = 0;
    DWORD bytesPerSector = 0;
    DWORD numberOfFreeClusters = 0;
    DWORD totalNumberOfClusters = 0;
    u32 space = 0;

    BOOL ok = GetDiskFreeSpaceA(NULL, &sectorsPerCluster, &bytesPerSector,
                                &numberOfFreeClusters, &totalNumberOfClusters);
    if (!ok)
        return 0;
    // Retail bug: the 32-bit product wraps once 4 GiB or more is free.
    space = numberOfFreeClusters * sectorsPerCluster * bytesPerSector;
    return space;
}
