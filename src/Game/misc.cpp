#include "va.h"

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

// DC ReadPrefsFromRegistry is a (static) procedure of this file; ReadPrefs
// calls it before its body.
static void ReadPrefsFromRegistry();
void SetDefaultSystemOptions();

// Initial contents recovered from the pinned Complete image.

// Use the timer during video playback so the game RNG sequence stays unchanged.
// GameTime::Get is timeGetTime() on Windows, inlined here.
VA(0x0050b1d0, 0x54)
DC_ADDRESS(0x0fd81c, 0x4c)
MAC_ADDRESS(0x130c68, 0x8c)
OD_ADDRESS(0x5b9bf0, 0x60)
DC_LOC(41, 13)
int SafeRandom(int min, int max)
{
    if (!gbRemoteOn)
        return Random(min, max);
    if (max == min)
        return max;
    if (max < min)
        return min;
    int result = static_cast<int>(GameTime::Get()
                                  % static_cast<unsigned>(max - min + 1)) + min;
    return result;
}

VA(0x0050b230, 0x28)
DC_ADDRESS(0x0fd868, 0x3c)
MAC_ADDRESS(0x130cf4, 0x6c)
OD_ADDRESS(0x5b9c70, 0x44)
DC_LOC(58, 10)
int Random(int min, int max)
{
    if (max == min)
        return max;
    if (max < min)
        return min;
    int result = rand() % (max - min + 1) + min;
    return result;
}

DC_ADDRESS(0x0fd8a4, 0xb4)
MAC_ADDRESS(0x130d60, 0x100)
DC_LOC(151, 17)
void GenerateUniqueSystemID()
{
    const int numCharacters = 36;
    const char* characters =
        DATA_COMPGEN(0x0067fe68, uniqueSystemIDCharacters,
            "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789");

    memset(gConfig.cUniqueSystemID, 0, sizeof(gConfig.cUniqueSystemID));
    long value = 0;
    value += Random(1, 999999) + GameTime::Get();
    gConfig.cUniqueSystemID[2] = characters[value % numCharacters];
    value += Random(1, 999999) + GameTime::Get();
    gConfig.cUniqueSystemID[1] = characters[value % numCharacters];
    value += Random(1, 999999) + GameTime::Get();
    gConfig.cUniqueSystemID[0] = static_cast<char>(value % 26 + 'A');
}

// DC misc.cpp:172..206 preserve the flag order, including the second
// animateSpellBook mask. The final four are window menu/fullscreen,
// first-time, then first-install (DC 201/202/204/206). The settings are
// direct global accesses. DC configStruct's windowConfig subrecord and
// plain-char bFirstInstall fix the field layout. Mac config storage differs
// (First Time inside it at +0x54, then windowConfig at +0x58); the shared
// class is kept pending a reviewed platform-layout model.
VA(0x0050b260, 0x26C)
DC_ADDRESS(0x0fd958, 0x134)
MAC_ADDRESS(0x130e60, 0x21c)  // body + sole retail caller
DC_LOC(170, 120)
void CheckConfigFile()
{
    gConfig.AnimateSpellBook &= 1;
    gConfig.ShowRoute &= 1;
    gConfig.MoveReminder &= 1;
    gConfig.QuickCombat &= 1;
    gConfig.VideoSubtitles &= 1;
    gConfig.TownOutlines &= 1;
    // DC and Mac both retain this second mask.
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
    case 0: case 1: case 2:
        break;
    default:
        gConfig.iCombatViewArmy = 0;
    }
    switch (gConfig.iCombatSpeed) {
    case 0: case 1: case 2:
        break;
    default:
        gConfig.iCombatSpeed = 0;
    }
    switch (gConfig.WindowScrollSpeed) {
    case 0: case 1: case 2:
        break;
    default:
        gConfig.WindowScrollSpeed = 1;
    }
    switch (gConfig.walkSpeed[0]) {
    case 2: case 3: case 4: case 5:
        break;
    default:
        gConfig.walkSpeed[0] = 3;
    }
    switch (gConfig.walkSpeed[1]) {
    case 1: case 2: case 3: case 4:
        break;
    default:
        gConfig.walkSpeed[1] = 2;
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

// E:\gamedcs\misc.cpp:403
// STATIC-HELPER-AFTER-CALLER again: retail emits ReadPrefs first and
// ReadPrefsFromRegistry after it, the reverse of the DC source order.
// The rel32 edges settle the whole trio without any rank argument:
//     0x0050b750 -> call 0x0050b7b0,  jmp 0x0050be10
//     0x0050b7b0 -> call 0x0050b260,  call 0x0050be10
//     ?WritePrefs@@YIXXZ (0x50c1b0, claimed) -> jmp 0x0050be10
// so 0x0050be10 is WritePrefsToRegistry (the one body WritePrefs tail-
// jumps to), 0x0050b750 is ReadPrefs (zeroes the 0x35-dword prefs block
// at 0x698758, calls the registry reader, sprintf's the three key
// strings, then tail-jumps to the writer) and 0x0050b7b0 is
// ReadPrefsFromRegistry - 1623 B of real registry work against DC's
// 16-byte stub, which is exactly what a Dreamcast port would leave
// hollow.

// The prefs block type and the four sibling dwords are declared in
// include/Game/prefs.h; the dwords are defined in kb.cpp's explicit-zero tail
// (retail 0x699524..0x699530 lie in kb.obj's .bss).

// The registry key and value-name table. Retail LOADS each of these
// (`mov ecx, dword ptr [0x63ff80]`) rather than pushing a literal
// address, so they are pointer OBJECTS in .rdata, not folded literals -
// the load is what the `const char* const` spelling has to reproduce.
// They occupy 0x63ff74..0x640010 in the order below; the three reader-only
// slots are retained alongside the writer's table because retail emitted
// one contiguous pointer-object run for this TU.

DATA(0x0063ff74)
static const char* const g_prefRegKey =
    DATA_COMPGEN(0x0067fe28, prefsNameRegKey, "SOFTWARE\\New World Computing\\Heroes of Might and Magic\xae" " III\\1.0");
DATA(0x0063ff78)
static const char* const g_prefWalkSpeed =
    DATA_COMPGEN(0x0067fe1c, prefsNameWalkSpeed, "Walk Speed");
DATA(0x0063ff7c)
static const char* const g_prefComputerWalkSpeed =
    DATA_COMPGEN(0x0067fe08, prefsNameComputerWalkSpeed, "Computer Walk Speed");
DATA(0x0063ff80)
static const char* const g_prefMusicVolume =
    DATA_COMPGEN(0x0067fdf8, prefsNameMusicVolume, "Music Volume");
DATA(0x0063ff84)
static const char* const g_prefSoundVolume =
    DATA_COMPGEN(0x0067fde8, prefsNameSoundVolume, "Sound Volume");
DATA(0x0063ff88)
static const char* const g_prefAutosave =
    DATA_COMPGEN(0x0067fddc, prefsNameAutosave, "Autosave");
DATA(0x0063ff8c)
static const char* const g_prefShowRoute =
    DATA_COMPGEN(0x0067fdd0, prefsNameShowRoute, "Show Route");
DATA(0x0063ff90)
static const char* const g_prefMoveReminder =
    DATA_COMPGEN(0x0067fdc0, prefsNameMoveReminder, "Move Reminder");
DATA(0x0063ff94)
static const char* const g_prefQuickCombat =
    DATA_COMPGEN(0x0067fdb0, prefsNameQuickCombat, "Quick Combat");
DATA(0x0063ff98)
static const char* const g_prefVideoSubtitles =
    DATA_COMPGEN(0x0067fda0, prefsNameVideoSubtitles, "Video Subtitles");
DATA(0x0063ff9c)
static const char* const g_prefTownOutlines =
    DATA_COMPGEN(0x0067fd90, prefsNameTownOutlines, "Town Outlines");
DATA(0x0063ffa0)
static const char* const g_prefAnimateSpellBook =
    DATA_COMPGEN(0x0067fd7c, prefsNameAnimateSpellBook, "Animate SpellBook");
DATA(0x0063ffa4)
static const char* const g_prefWindowScrollSpeed =
    DATA_COMPGEN(0x0067fd68, prefsNameWindowScrollSpeed, "Window Scroll Speed");
DATA(0x0063ffa8)
static const char* const g_prefBlackoutComputer =
    DATA_COMPGEN(0x0067fd54, prefsNameBlackoutComputer, "Blackout Computer");
DATA(0x0063ffac)
static const char* const g_prefLastMusicVolume =
    DATA_COMPGEN(0x0067fd40, prefsNameLastMusicVolume, "Last Music Volume");
DATA(0x0063ffb0)
static const char* const g_prefLastSoundVolume =
    DATA_COMPGEN(0x0067fd2c, prefsNameLastSoundVolume, "Last Sound Volume");
DATA(0x0063ffb4)
static const char* const g_prefBinkVideo =
    DATA_COMPGEN(0x0067fd20, prefsNameBinkVideo, "Bink Video");
DATA(0x0063ffb8)
static const char* const g_prefFirstTime =
    DATA_COMPGEN(0x0067fd14, prefsNameFirstTime, "First Time");
DATA(0x0063ffbc)
static const char* const g_prefTestDecomp =
    DATA_COMPGEN(0x0067fd08, prefsNameTestDecomp, "Test Decomp");
DATA(0x0063ffc0)
static const char* const g_prefTestRead =
    DATA_COMPGEN(0x0067fcfc, prefsNameTestRead, "Test Read");
DATA(0x0063ffc4)
static const char* const g_prefTestBlit =
    DATA_COMPGEN(0x0067fcf0, prefsNameTestBlit, "Test Blit");
DATA(0x0063ffc8)
static const char* const g_prefShowCombatGrid =
    DATA_COMPGEN(0x0067fcdc, prefsNameShowCombatGrid, "Show Combat Grid");
DATA(0x0063ffcc)
static const char* const g_prefShowCombatMouseHex =
    DATA_COMPGEN(0x0067fcc4, prefsNameShowCombatMouseHex, "Show Combat Mouse Hex");
DATA(0x0063ffd0)
static const char* const g_prefCombatShadeLevel =
    DATA_COMPGEN(0x0067fcb0, prefsNameCombatShadeLevel, "Combat Shade Level");
DATA(0x0063ffd4)
static const char* const g_prefCombatArmyInfoLevel =
    DATA_COMPGEN(0x0067fc98, prefsNameCombatArmyInfoLevel, "Combat Army Info Level");
DATA(0x0063ffd8)
static const char* const g_prefCombatSpeed =
    DATA_COMPGEN(0x0067fc88, prefsNameCombatSpeed, "Combat Speed");
DATA(0x0063ffdc)
static const char* const g_prefCombatAutoCreatures =
    DATA_COMPGEN(0x0067fc70, prefsNameCombatAutoCreatures, "Combat Auto Creatures");
DATA(0x0063ffe0)
static const char* const g_prefCombatAutoSpells =
    DATA_COMPGEN(0x0067fc5c, prefsNameCombatAutoSpells, "Combat Auto Spells");
DATA(0x0063ffe4)
static const char* const g_prefCombatCatapult =
    DATA_COMPGEN(0x0067fc4c, prefsNameCombatCatapult, "Combat Catapult");
DATA(0x0063ffe8)
static const char* const g_prefCombatBallista =
    DATA_COMPGEN(0x0067fc3c, prefsNameCombatBallista, "Combat Ballista");
DATA(0x0063ffec)
static const char* const g_prefCombatFirstAidTent =
    DATA_COMPGEN(0x0067fc24, prefsNameCombatFirstAidTent, "Combat First Aid Tent");
DATA(0x0063fff0)
static const char* const g_prefNetworkDefaultName =
    DATA_COMPGEN(0x0067fc0c, prefsNameNetworkDefaultName, "Network Default Name");
DATA(0x0063fff4)
static const char* const g_prefMainGameShowMenu =
    DATA_COMPGEN(0x0067fbf8, prefsNameMainGameShowMenu, "Main Game Show Menu");
DATA(0x0063fff8)
static const char* const g_prefMainGameX =
    DATA_COMPGEN(0x0067fbec, prefsNameMainGameX, "Main Game X");
DATA(0x0063fffc)
static const char* const g_prefMainGameY =
    DATA_COMPGEN(0x0067fbe0, prefsNameMainGameY, "Main Game Y");
DATA(0x00640000)
static const char* const g_prefMainGameFullScreen =
    DATA_COMPGEN(0x0067fbc8, prefsNameMainGameFullScreen, "Main Game Full Screen");
DATA(0x00640004)
static const char* const g_prefAppPath =
    DATA_COMPGEN(0x0067fbc0, prefsNameAppPath, "AppPath");
DATA(0x00640008)
static const char* const g_prefCdDrive =
    DATA_COMPGEN(0x0067fbb8, prefsNameCDDrive, "CDDrive");
DATA(0x0064000c)
static const char* const g_prefUniqueSystemId =
    DATA_COMPGEN(0x0067fba4, prefsNameUniqueSystemID, "Unique System ID");
DATA(0x00640010)
static const char* const g_prefShowIntro =
    DATA_COMPGEN(0x0067fb98, prefsNameShowIntro, "Show Intro");

VA(0x0050b4d0, 0x222)
DC_ADDRESS(0x0fda8c, 0xec)
MAC_ADDRESS(0x13107c, 0xc8)
DC_LOC(300, 44)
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
        DATA_COMPGEN(0x00677dac, prefsPathSeparator, "\\"));

    HKEY key = NULL;
    result = RegOpenKeyExA(HKEY_LOCAL_MACHINE, g_prefRegKey, 0,
        KEY_ALL_ACCESS, &key);
    if (result == ERROR_SUCCESS) {
        RegSetValueExA(key, g_prefAppPath, 0, REG_SZ,
            static_cast<const BYTE*>(static_cast<const void*>(
                gcRegAppPath)), strlen(gcRegAppPath));
        RegCloseKey(key);
    }
}

// No retail body: its one call site expands it and /OPT:REF drops the
// unreferenced copy. Dreamcast records an external (S_GPROC32) misc.obj
// procedure. Mac retains this helper; SetGameDefaults calls it there. Its
// first store initializes animateSpellBook; SetDefaultCombatOptions repeats
// that initialization.
DC_ADDRESS(0x0fdb78, 0x20)
MAC_ADDRESS(0x131144, 0x3c)
DC_LOC(352, 10)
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

VA(0x0050b700, 0x44)
DC_ADDRESS(0x0fdb98, 0x28)
MAC_ADDRESS(0x131180, 0x3c)
OD_ADDRESS(0x5ba2f0, 0x7e)
DC_LOC(371, 13)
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

// SoD 3.1 at 0x5bac60 has one direct call from ReadPrefsFromRegistry.
// Complete expands the query and the write of the missing default.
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

// E:\gamedcs\misc.cpp:525
// Retail's query order is deliberately kept distinct from the writer's
// order. One shared cbData is reused without being reset after every
// call; only the three differently-sized values reset it. The first music
// query is a probe, so it appears once in the guard and again in the normal
// read run. An unreadable CDDrive value clears the path (LINK's bytes:
// `test eax,eax; je` over an inline strcpy of the empty literal). The
// pinned GOG image replaces that test after linking with a four-byte copy
// of AppPath's first word and a jump over NOP fill
// (config/retail/post-link-edits.tsv); the target is LINK's bytes.
VA(0x0050b7b0, 0x657)  // anchor-callgraph (called by ReadPrefs)
DC_ADDRESS(0x0fdbc0, 0x10)
OD_ADDRESS(0x5ba420, 0x691)
DC_LOC(403, 120)
static void ReadPrefsFromRegistry()
{
    LONG result;
    DWORD type;
    HKEY key;
    DWORD cbData;
    char appPath[260];

    result = RegCreateKeyA(HKEY_LOCAL_MACHINE, g_prefRegKey, &key);
    if (result == ERROR_SUCCESS) {
        giShowIntro = readRegistryDword(key, g_prefShowIntro, 1);

        cbData = 4;
        if (RegQueryValueExA(key, g_prefMusicVolume, NULL, &type,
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

        cbData = 350;
        if (RegQueryValueExA(key, g_prefCdDrive, NULL, &type,
                static_cast<BYTE*>(static_cast<void*>(gcRegCDRomPath)),
                &cbData) != ERROR_SUCCESS)
            strcpy(gcRegCDRomPath,
                DATA_COMPGEN(0x00691210, cdDrivePathCleared, ""));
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

// Mac reads a native preferences file: its branches call CheckConfigFile
// twice and SetGameDefaults once. Windows uses the registry helper below.
VA(0x0050b750, 0x59)
DC_ADDRESS(0x0fdbd0, 0x7c)
MAC_ADDRESS(0x1311bc, 0x10c)
OD_ADDRESS(0x5ba390, 0x73)
DC_LOC(525, 11)
void ReadPrefs()
{
    memset(&gConfig, 0, sizeof(gConfig));
    ReadPrefsFromRegistry();
    sprintf(gConfig.cCurRemoteReceive,
        DATA_COMPGEN(0x0067fea8, readPrefsRcFileFormat, "RMT%sRC.BIN"),
        gConfig.cUniqueSystemID);
    sprintf(gConfig.cRemoteReceiveDiff,
        DATA_COMPGEN(0x0067fe9c, readPrefsRdFileFormat, "RMT%sRD.BIN"),
        gConfig.cUniqueSystemID);
    sprintf(gConfig.cCurRemoteSend,
        DATA_COMPGEN(0x0067fe90, readPrefsScFileFormat, "RMT%sSC.BIN"),
        gConfig.cUniqueSystemID);
    WritePrefsToRegistry();
}

VA(0x0050be10, 0x399)
DC_ADDRESS(0x0fdc4c, 0x404)
MAC_ADDRESS(0x1312c8, 0xb4)
OD_ADDRESS(0x5bacd0, 0x42f)
DC_LOC(538, 58)
void WritePrefsToRegistry()
{
    LONG result;
    HKEY key = NULL;
    result = RegOpenKeyExA(HKEY_LOCAL_MACHINE, g_prefRegKey, 0, KEY_ALL_ACCESS, &key);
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

VA(0x0050c1b0, 0x5)
DC_ADDRESS(0x0fe050, 0x10)
OD_ADDRESS(0x5bb210, 0x15)
DC_LOC(598, 3)
void WritePrefs()
{
    WritePrefsToRegistry();
}

// The drive root GetDriveTypeA classifies: IsCDDrive rewrites its letter.
// Retail .data 0x67fb90, just ahead of g_randomSeed.
DATA(0x0067fb90)
static char g_driveRoot[] = "A:\\";

// DC IsCDDrive (misc.cpp:603, `int IsCDDrive(int drive)`) returns 1 for
// every drive. The Windows build classifies the drive (0 = A:): both of
// SetupCDDrive's tests store the letter into the root and compare
// GetDriveTypeA with DRIVE_CDROM. /Ob2 expands both calls and /OPT:REF
// drops the unreferenced body, so retail keeps no standalone copy.
DC_ADDRESS(0x0fe060, 0x4)
DC_LOC(603, 9)  // DC stub
int IsCDDrive(int drive)
{
    g_driveRoot[0] = static_cast<char>(drive + 'A');
    return GetDriveTypeA(g_driveRoot) == DRIVE_CDROM;
}

// The body LINK wrote (0x50c1c0..0x50c599). The pinned GOG image patches
// its entry to `mov eax,7; ret` and three bytes inside it after linking
// (config/retail/post-link-edits.tsv); its target is LINK's bytes. DC keeps
// only the final return of CD_ROM_NOT_REQUIRED (misc.cpp:758) behind 123
// unrecorded lines from 634; Mac scans its own volumes for the CD.
// Find the data files (from the registered AppPath when the current
// directory lacks them), then the disc: the registered CD drive first, else
// every CD-ROM drive from C: on, each probed through MCI and tried for the
// video archive twice, three seconds apart. The drive found is registered.
// `_chdir` and `_lseek` keep their CRT spellings: retail pulls LIBCMT's
// lseek.obj and chdir.obj in that order at misc.obj's place in the first
// library pass (0x6193f8, 0x6194d0); the POSIX names resolve through
// OLDNAMES and are pulled a pass later. open, close and read are pulled
// with the other objects' POSIX references.
// The Chinese SoD 3.1 image has both tests of the registered drive patched
// out (two `nop` pairs at 0x5bb373 and 0x5bb3cf, config/od_post_link_edits.tsv);
// its body is otherwise this source.
VA(0x0050c1c0, 0x3d9)
DC_ADDRESS(0x0fe064, 0x4)
MAC_ADDRESS(0x13137c, 0x114)
DC_LOC(634, 125)  // DC stub
int SetupCDDrive()
{
    int file;
    char numDrives;

    strcpy(gText, DATA_COMPGEN(0x0067ff0c, cdCheckDataFile,
        "DATA\\H3BITMAP.LOD"));
    file = open(gText, _O_BINARY);
    if (file == -1) {
        if (_chdir(gcRegAppPath) == -1)
            return CD_ROM_GAME_DIRECTORY_MISSING;
        file = open(gText, _O_BINARY);
        if (file == -1)
            return CD_ROM_DATA_FILES_MISSING;
    }
    close(file);

    DWORD drives = 0;
    int drive;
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
    int count = 0;
    MCIERROR mciResult;
    int attempt;
    char result[256];
    char command[256];
    for (drive = 2; drive < 26; drive++) {
        if ((drives & (1 << drive)) && IsCDDrive(drive))
            cdDrives[count++] = static_cast<char>(drive);
    }

    numDrives = static_cast<char>(count);
    for (attempt = 0; attempt < 2; attempt++) {
        for (drive = 0; drive < numDrives; drive++) {
            wsprintfA(command, DATA_COMPGEN(0x0067feec, cdOpenCommand,
                "open %c: type cdaudio alias CD"), cdDrives[drive] + 'A');
            mciResult = mciSendStringA(command, result, 255, NULL);
            if (!mciResult) {
                wsprintfA(command, DATA_COMPGEN(0x0067fed8, cdUpcCommand,
                    "info CD UPC wait"));
                mciResult = mciSendStringA(command, result, 255, NULL);
                wsprintfA(command, DATA_COMPGEN(0x0067fec0, cdIdentityCommand,
                    "info CD identity wait"));
                mciResult = mciSendStringA(command, result, 255, NULL);
                wsprintfA(command, DATA_COMPGEN(0x0067feb4, cdCloseCommand,
                    "close CD"));
                mciResult = mciSendStringA(command, result, 255, NULL);
            }
            g_archiveDriveLetter = static_cast<char>(cdDrives[drive] + 'A');
            file = open(get_video_file_name().c_str(), _O_BINARY);
            if (file == -1)
                continue;
            long position = _lseek(file, 0, SEEK_END);
            if (position != -1) {
                position = _lseek(file, -100, SEEK_CUR);
                if (position != -1)
                    position = read(file, result, 100);
            }
            close(file);
            LONG status;
            HKEY key = NULL;
            status = RegOpenKeyExA(HKEY_LOCAL_MACHINE, g_prefRegKey, 0,
                KEY_WRITE, &key);
            if (status == ERROR_SUCCESS) {
                gcRegCDRomPath[0] = static_cast<char>(cdDrives[drive] + 'A');
                gcRegCDRomPath[1] = ':';
                gcRegCDRomPath[2] = '\0';
                // The store's result lands in the retry counter
                // (SoD 3.1 /Od 0x5bb6c8 writes the frame slot the outer
                // loop counts in).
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

VA(0x0050c5a0, 0x49)
DC_ADDRESS(0x0fe068, 0x50)
DC_LOC(764, 14)
long FileSize(char* filename)
{
    FILE* stream = fopen(filename, DATA_COMPGEN(0x0067ff20, fileSizeOpenMode, "r+b"));
    // SoD 3.1 /Od 0x5bb84b tests the stream twice before the error call.
    if (!stream) {
        if (!stream)
            FileError(filename);
    }
    fseek(stream, 0, SEEK_END);
    long size = ftell(stream);
    fseek(stream, 0, SEEK_SET);
    fclose(stream);
    return size;
}

// The seed SRand records before handing it to the CRT. Retail .data
// 0x67fb94, and the store below is its ONLY reference in the whole
// image (one row in config/retail/reloc-evidence.tsv), so nothing
// attests an original name or linkage. The descriptive name follows the
// stored seed; storage stays private to the only TU that touches it.
DATA(0x0067fb94)
static int g_randomSeed = 0x08156a03;

VA(0x0050c5f0, 0xE)
DC_ADDRESS(0x0fe0b8, 0x18)
MAC_ADDRESS(0x131490, 0x24)
OD_ADDRESS(0x5bb8d0, 0x24)
DC_LOC(784, 8)
void SRand(int iSeed)
{
    g_randomSeed = iSeed;
    srand(iSeed);
}

// CodeView proves both degenerate-range returns, then rand at line 805 and
// the inclusive remainder at 806. This ordinary source body shares
// Random's retained code; no second RVA is claimed.
DC_ADDRESS(0x0fe0d0, 0x3c)
MAC_ADDRESS(0x1314b4, 0x6c)
DC_LOC(796, 17)
int SRandom(int iLower, int iUpper)
{
    if (iUpper == iLower)
        return iUpper;
    if (iUpper < iLower)
        return iLower;
    int value = rand();
    int result = value % (iUpper - iLower + 1) + iLower;
    return result;
}

VA(0x0050c600, 0xDD)
DC_ADDRESS(0x0fe10c, 0x42)
MAC_ADDRESS(0x131520, 0x70)
OD_ADDRESS(0x5bb960, 0x56)
DC_LOC(820, 8)
std::string format_string(const char* format, ...)
{
    // Dreamcast CodeView types format_string's function static `buffer` as
    // char[512].
    DATA(0x006996cc)
    static char buffer[512];
    va_list marker;
    va_start(marker, format);
    vsprintf(buffer, format, marker);
    va_end(marker);
    return std::string(buffer);
}

// Both native constructors pass high-low+1 directly to vector<bool>.
VA(0x0050c6e0, 0x55)
DC_ADDRESS(0x0fe150, 0x3e)
MAC_ADDRESS(0x131590, 0x60)
OD_ADDRESS(0x5bb9d0, 0x50)
DC_LOC(838, 3)
TPickANumber::TPickANumber(int low, int high)
    : Low(low),
      NumbersLeft(high - low + 1),
      Available(high - low + 1, true)
{
}

VA(0x0050c740, 0x52)
DC_ADDRESS(0x0fe190, 0x78)
MAC_ADDRESS(0x1315f0, 0xcc)
DC_LOC(849, 26)
int TPickANumber::Pick()
{
    if (NumbersLeft <= 0)
        return Low - 1;
    int skip = SRandom(0, NumbersLeft - 1);
    int idx = 0;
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

DC_ADDRESS(0x0fe208, 0x40)
DC_LOC(884, 7)
void TPickANumber::MarkOut(int number)
{
    if (IsAvailable(number)) {
        --NumbersLeft;
        Available[number - Low] = false;
    }
}

VA(0x0050c7a0, 0x42)
DC_ADDRESS(0x0fe248, 0x70)
MAC_ADDRESS(0x1316bc, 0x4c)
DC_LOC(893, 15)
unsigned long get_available_disk_space()
{
    unsigned long sectorsPerCluster = 0;
    unsigned long bytesPerSector = 0;
    unsigned long numberOfFreeClusters = 0;
    unsigned long totalNumberOfClusters = 0;
    unsigned long space = 0;

    BOOL ok = GetDiskFreeSpaceA(NULL, &sectorsPerCluster, &bytesPerSector,
                                &numberOfFreeClusters, &totalNumberOfClusters);
    if (!ok)
        return 0;
    // Retail bug: the 32-bit product wraps once 4 GiB or more is free.
    space = numberOfFreeClusters * sectorsPerCluster * bytesPerSector;
    return space;
}
