#include <direct.h>
#include <fcntl.h>
#include <io.h>
#include <stdarg.h>
#include <stdlib.h>

#include "misc.h"

#include "crt_stdio.h"
#include "kb.h"
#include "kbwin.h"
#include "prefs.h"
#include "smackmgr.h"
#include "terrain.h"
#include "wingraph.h"

static void ReadPrefsFromRegistry();

// Use the timer during video playback so the game RNG sequence stays unchanged.
int SafeRandom(int min, int max)
{
    if (!gbRemoteOn)
        return Random(min, max);
    if (max == min)
        return max;
    if (max < min)
        return min;
    return min + static_cast<int>(GameTime::Get()
                                  % static_cast<unsigned>(max - min + 1));
}

int Random(int min, int max)
{
    if (min == max)
        return max;
    if (max < min)
        return min;
    return min + rand() % (max - min + 1);
}

void GenerateUniqueSystemID()
{
    long value;
    const char* characters =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";

    memset(gConfig.cUniqueSystemID, 0, sizeof(gConfig.cUniqueSystemID));
    value = Random(1, 999999) + GameTime::Get();
    gConfig.cUniqueSystemID[2] = characters[value % 36];
    value += Random(1, 999999) + GameTime::Get();
    gConfig.cUniqueSystemID[1] = characters[value % 36];
    value += Random(1, 999999) + GameTime::Get();
    gConfig.cUniqueSystemID[0] = static_cast<char>(value % 26 + 'A');
}

// The final four are window menu/fullscreen, first-time, then
// first-install. The settings are direct global accesses.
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

    if (gConfig.iCombatViewArmy < 0 ||
            gConfig.iCombatViewArmy > 2)
        gConfig.iCombatViewArmy = 0;
    if (gConfig.iCombatSpeed < 0 ||
            gConfig.iCombatSpeed > 2)
        gConfig.iCombatSpeed = 0;
    if (gConfig.WindowScrollSpeed < 0 ||
            gConfig.WindowScrollSpeed > 2)
        gConfig.WindowScrollSpeed = 1;
    if (gConfig.walkSpeed[0] < 2 ||
            gConfig.walkSpeed[0] > 5)
        gConfig.walkSpeed[0] = 3;
    if (gConfig.walkSpeed[1] <= 0 ||
            gConfig.walkSpeed[1] > 4)
        gConfig.walkSpeed[1] = 2;
    if (gConfig.musicOn < 0 ||
            gConfig.musicOn > 9)
        gConfig.musicOn = 5;
    if (gConfig.soundOn < 0 ||
            gConfig.soundOn > 9)
        gConfig.soundOn = 5;

    gConfig.lastMusicVolume = gConfig.musicOn;
    gConfig.lastSoundVolume = gConfig.soundOn;
    if (strlen(gConfig.cUniqueSystemID) < 3)
        GenerateUniqueSystemID();
}

void SetDefaultSystemOptions()
{
    gConfig.AnimateSpellBook = 1;
    gConfig.ShowRoute = 1;
    gConfig.MoveReminder = 1;
    gConfig.QuickCombat = 0;
    gConfig.VideoSubtitles = 1;
    gConfig.TownOutlines = 1;
    gConfig.WindowScrollSpeed = 1;
    gConfig.walkSpeed[0] = 3;
    gConfig.walkSpeed[1] = 2;
}

// The prefs block type and the four sibling dwords are declared in
// include/Game/prefs.h; the dwords are defined in kb.cpp's explicit-zero
// tail.

// The registry key and value-name table.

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

void SetGameDefaults()
{
    gConfig.musicOn = 5;
    gConfig.lastMusicVolume = 5;
    gConfig.soundOn = 5;
    gConfig.lastSoundVolume = 5;
    gConfig.wc.winX = 10;
    gConfig.wc.winY = 10;
    SetDefaultSystemOptions();
    SetDefaultCombatOptions();
    gConfig.AutoSave = 1;
    gConfig.BlackoutComputer = 0;
    gConfig.wc.bShowMenu = 1;
    gConfig.wc.bFullScreen = 1;
    gbFirstTimeThrough = 1;
    strcpy(gConfig.cNetName, "Player");
    GenerateUniqueSystemID();
    gConfig.bFirstInstall = 0;

    getcwd(gcRegAppPath, sizeof(gcRegAppPath));
    strcat(gcRegAppPath,
        "\\");

    HKEY key = NULL;
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, g_prefRegKey, 0,
            KEY_ALL_ACCESS, &key) == ERROR_SUCCESS) {
        RegSetValueExA(key, g_prefAppPath, 0, REG_SZ,
            static_cast<const BYTE*>(static_cast<const void*>(
                gcRegAppPath)), strlen(gcRegAppPath));
        RegCloseKey(key);
    }
}

void SetDefaultCombatOptions()
{
    gConfig.AnimateSpellBook = 1;
    gConfig.bCombatShowEntireGrid = 0;
    gConfig.bCombatShowMouseHex = 0;
    gConfig.iCombatGridLevel = 0;
    gConfig.iCombatViewArmy = 0;
    gConfig.iCombatSpeed = 0;
    gConfig.AutoCreatures = 1;
    gConfig.AutoSpells = 1;
    gConfig.AutoCatapult = 1;
    gConfig.AutoBallista = 1;
    gConfig.AutoFirstAidTent = 1;
}

// Windows uses the registry helper below.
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

static void ReadPrefsFromRegistry()
{
    DWORD cbData;
    HKEY key;
    DWORD type;
    DWORD showIntro;
    DWORD showIntroSize;
    char appPath[260];

    if (RegCreateKeyA(HKEY_LOCAL_MACHINE, g_prefRegKey, &key)
            == ERROR_SUCCESS) {
        const char* showIntroName = g_prefShowIntro;
        HKEY showIntroKey = key;
        showIntroSize = 4;
        if (RegQueryValueExA(showIntroKey, showIntroName, NULL, NULL,
                static_cast<BYTE*>(static_cast<void*>(&showIntro)),
                &showIntroSize) != ERROR_SUCCESS) {
            showIntro = 1;
            RegSetValueExA(showIntroKey, showIntroName, 0, REG_DWORD,
                static_cast<const BYTE*>(static_cast<const void*>(
                    &showIntro)), 4);
        }
        giShowIntro = showIntro;

        cbData = 4;
        if (RegQueryValueExA(key, g_prefMusicVolume, NULL, &type,
                static_cast<BYTE*>(static_cast<void*>(
                    &gConfig.musicOn)), &cbData)
                != ERROR_SUCCESS) {
            memset(&gConfig, 0, sizeof(gConfig));
            SetGameDefaults();
            RegCloseKey(key);
            WritePrefsToRegistry();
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
        // Retail bug: the name field holds 21 bytes, but a longer registry
        // value may fill 31 and overrun the fields after it.
        cbData = 31;
        RegQueryValueExA(key, g_prefNetworkDefaultName, NULL, &type,
            static_cast<BYTE*>(static_cast<void*>(
                gConfig.cNetName)), &cbData);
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

        cbData = 350;
        getcwd(appPath, sizeof(appPath));
        strcat(appPath, "\\");
        if (RegQueryValueExA(key, g_prefAppPath, NULL, &type,
                static_cast<BYTE*>(static_cast<void*>(gcRegAppPath)),
                &cbData)
                != ERROR_SUCCESS ||
                strcmpi(gcRegAppPath, appPath) != 0) {
            strcpy(gcRegAppPath, appPath);
            RegSetValueExA(key, g_prefAppPath, 0, REG_SZ,
                static_cast<const BYTE*>(static_cast<const void*>(
                    gcRegAppPath)),
                strlen(gcRegAppPath));
        }

        cbData = 350;
        if (RegQueryValueExA(key, g_prefCdDrive, NULL, &type,
                static_cast<BYTE*>(static_cast<void*>(gcRegCDRomPath)),
                &cbData) != ERROR_SUCCESS)
            strcpy(gcRegCDRomPath,
                "");
        RegCloseKey(key);

        if (gConfig.wc.winX > GetDesktopWidth() - 800)
            gConfig.wc.winX = GetDesktopWidth() - 800;
        if (gConfig.wc.winY > GetDesktopHeight() - 600)
            gConfig.wc.winY = GetDesktopHeight() - 600;
        if (gConfig.wc.winX < 0)
            gConfig.wc.winX = 0;
        if (gConfig.wc.winY < 0)
            gConfig.wc.winY = 0;
    }
    CheckConfigFile();
}

void WritePrefsToRegistry()
{
    HKEY key = NULL;
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, g_prefRegKey, 0, KEY_ALL_ACCESS,
            &key) == ERROR_SUCCESS) {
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
                gConfig.cNetName)), sizeof(gConfig.cNetName));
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

// The drive root GetDriveTypeA classifies: IsCDDrive rewrites its letter.
static char g_driveRoot[] = "A:\\";

// The Windows build classifies the drive (0 = A:).
int IsCDDrive(int drive)
{
    g_driveRoot[0] = static_cast<char>(drive + 'A');
    return GetDriveTypeA(g_driveRoot) == DRIVE_CDROM;
}

// The body LINK wrote.
int SetupCDDrive()
{
    int count;
    int attempt;
    int file;
    HKEY key;
    char command[256];
    char result[256];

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

    DWORD drives = GetLogicalDrives();
    if (strlen(gcRegCDRomPath)) {
        g_archiveDriveLetter = gcRegCDRomPath[0];
        int drive = toupper(gcRegCDRomPath[0]) - 'A';
        if ((drives & (1 << drive)) && IsCDDrive(drive)) {
            file = open(getDriveArchivePath().c_str(), _O_BINARY);
            if (file != -1) {
                close(file);
                return CD_ROM_READY;
            }
        }
    }

    char cdDrives[26] = { 0 };
    count = 0;
    for (int drive = 2; drive < 26; drive++) {
        if ((drives & (1 << drive)) && IsCDDrive(drive))
            cdDrives[count++] = static_cast<char>(drive);
    }

    char numDrives = static_cast<char>(count);
    for (attempt = 0; attempt < 2; attempt++) {
        for (count = 0; count < numDrives; count++) {
            char drive = cdDrives[count];
            wsprintfA(command, "open %c: type cdaudio alias CD", drive + 'A');
            if (!mciSendStringA(command, result, 255, NULL)) {
                wsprintfA(command, "info CD UPC wait");
                mciSendStringA(command, result, 255, NULL);
                wsprintfA(command, "info CD identity wait");
                mciSendStringA(command, result, 255, NULL);
                wsprintfA(command, "close CD");
                mciSendStringA(command, result, 255, NULL);
            }
            g_archiveDriveLetter = static_cast<char>(drive + 'A');
            file = open(getDriveArchivePath().c_str(), _O_BINARY);
            if (file != -1) {
                if (_lseek(file, 0, SEEK_END) != -1
                        && _lseek(file, -100, SEEK_CUR) != -1)
                    read(file, result, 100);
                close(file);
                key = NULL;
                if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, g_prefRegKey, 0,
                        KEY_WRITE, &key) == ERROR_SUCCESS) {
                    gcRegCDRomPath[0] = static_cast<char>(cdDrives[count] + 'A');
                    gcRegCDRomPath[1] = ':';
                    gcRegCDRomPath[2] = '\0';
                    RegSetValueExA(key, g_prefCdDrive, 0, REG_SZ,
                        static_cast<const BYTE*>(static_cast<const void*>(
                            gcRegCDRomPath)),
                        strlen(gcRegCDRomPath));
                    RegCloseKey(key);
                }
                return CD_ROM_READY;
            }
        }
        Sleep(3000);
    }
    return CD_ROM_DISC_MISSING;
}

long FileSize(char* filename)
{
    FILE* stream = fopen(filename, "r+b");
    if (!stream)
        FileError(filename);
    fseek(stream, 0, SEEK_END);
    long size = ftell(stream);
    fseek(stream, 0, SEEK_SET);
    fclose(stream);
    return size;
}

static int g_randomSeed = 0x08156a03;

void SRand(int iSeed)
{
    g_randomSeed = iSeed;
    srand(iSeed);
}

int SRandom(int iLower, int iUpper)
{
    if (iLower == iUpper)
        return iUpper;
    if (iUpper < iLower)
        return iLower;
    int value = rand();
    return iLower + value % (iUpper - iLower + 1);
}

std::string format_string(const char* format, ...)
{
    static char buffer[512];
    va_list marker;
    va_start(marker, format);
    vsprintf(buffer, format, marker);
    va_end(marker);
    return std::string(buffer);
}

// Both native constructors pass high-low+1 directly to vector<bool>.
TPickANumber::TPickANumber(int low, int high)
    : Low(low),
      NumbersLeft(high - low + 1),
      Available(high - low + 1, true)
{
}

int TPickANumber::Pick()
{
    if (NumbersLeft <= 0)
        return Low - 1;
    int m = NumbersLeft - 1;
    int skip = SRandom(0, m);
    int idx = 0;
    for (;;) {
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

void TPickANumber::MarkOut(int number)
{
    if (IsAvailable(number)) {
        --NumbersLeft;
        Available[number - Low] = false;
    }
}

unsigned long get_available_disk_space()
{
    unsigned long sectorsPerCluster = 0;
    unsigned long bytesPerSector = 0;
    unsigned long numberOfFreeClusters = 0;
    unsigned long totalNumberOfClusters = 0;

    if (!GetDiskFreeSpaceA(NULL, &sectorsPerCluster, &bytesPerSector,
                           &numberOfFreeClusters, &totalNumberOfClusters))
        return 0;
    // Retail bug: the 32-bit product wraps once 4 GiB or more is free.
    return numberOfFreeClusters * bytesPerSector * sectorsPerCluster;
}
