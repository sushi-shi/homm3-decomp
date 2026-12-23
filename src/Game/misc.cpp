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
#include "wingraph.h"
#include "Platform/Clock.h"
#include "Platform/Random.h"
#include "Platform/Settings.h"
#include "Platform/Folder.h"
#include "Platform/OpenFile.h"
#include "language.h"

static void ReadPrefsFromRegistry();
void SetDefaultSystemOptions();

// In network games use the clock for local effects such as creature
// fidgets. That leaves the shared sequence of game rolls unchanged.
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

int Random(int min, int max)
{
    if (max == min)
        return max;
    if (max < min)
        return min;
    int result = platform::msvcRand() % (max - min + 1) + min;
    return result;
}

void GenerateUniqueSystemID()
{
    const int numCharacters = 36;
    const char* characters =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";

    memset(gConfig.cUniqueSystemID, 0, sizeof(gConfig.cUniqueSystemID));
    long value = 0;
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

// Setting names shared by the preference reader and writer.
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
    strcpy(gConfig.cNetName, language::Tr("player.default_name"));
    GenerateUniqueSystemID();
    gConfig.bFirstInstall = 0;

    platform::currentFolder(gcRegAppPath, sizeof(gcRegAppPath));
    strcat(gcRegAppPath,
        "\\");

    platform::Settings key = NULL;
    if (platform::openSettings(g_prefRegKey, &key)) {
        platform::writeText(key, g_prefAppPath, gcRegAppPath, strlen(gcRegAppPath));
        platform::closeSettings(key);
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
static unsigned long readRegistryDword(platform::Settings key, const char* name,
                                       unsigned long defaultValue)
{
    unsigned long value;
    unsigned long size = sizeof(value);
    if (!platform::readSetting(key, name, &value, &size)) {
        value = defaultValue;
        platform::writeNumber(key, name, &value);
    }
    return value;
}

// The first music volume query checks whether preferences exist at all.
// If it fails, install the defaults. Otherwise reread it with the other
// settings, reusing cbData for values of the same size.
static void ReadPrefsFromRegistry()
{
    platform::Settings key;
    unsigned long cbData;
    char appPath[260];

    if (platform::createSettings(g_prefRegKey, &key)) {
        giShowIntro = readRegistryDword(key, g_prefShowIntro, 1);

        cbData = 4;
        if (!platform::readSetting(key, g_prefMusicVolume, &gConfig.musicOn, &cbData)) {
            memset(&gConfig, 0, sizeof(gConfig));
            SetGameDefaults();
            platform::closeSettings(key);
            WritePrefs();
            return;
        }

        platform::readSetting(key, g_prefMusicVolume, &gConfig.musicOn, &cbData);
        platform::readSetting(key, g_prefSoundVolume, &gConfig.soundOn, &cbData);
        platform::readSetting(key, g_prefLastMusicVolume, &gConfig.lastMusicVolume, &cbData);
        platform::readSetting(key, g_prefLastSoundVolume, &gConfig.lastSoundVolume, &cbData);
        platform::readSetting(key, g_prefWalkSpeed, &gConfig.walkSpeed[1], &cbData);
        platform::readSetting(key, g_prefComputerWalkSpeed, &gConfig.walkSpeed[0], &cbData);
        platform::readSetting(key, g_prefShowRoute, &gConfig.ShowRoute, &cbData);
        platform::readSetting(key, g_prefMoveReminder, &gConfig.MoveReminder, &cbData);
        platform::readSetting(key, g_prefQuickCombat, &gConfig.QuickCombat, &cbData);
        platform::readSetting(key, g_prefVideoSubtitles, &gConfig.VideoSubtitles, &cbData);
        platform::readSetting(key, g_prefTownOutlines, &gConfig.TownOutlines, &cbData);
        platform::readSetting(key, g_prefAnimateSpellBook, &gConfig.AnimateSpellBook, &cbData);
        platform::readSetting(key, g_prefWindowScrollSpeed, &gConfig.WindowScrollSpeed, &cbData);
        platform::readSetting(key, g_prefBlackoutComputer, &gConfig.BlackoutComputer, &cbData);
        platform::readSetting(key, g_prefFirstTime, &gbFirstTimeThrough, &cbData);
        platform::readSetting(key, g_prefTestDecomp, &giTestDecomp, &cbData);
        platform::readSetting(key, g_prefTestRead, &giTestRead, &cbData);
        platform::readSetting(key, g_prefTestBlit, &giTestBlit, &cbData);
        platform::readSetting(key, g_prefBinkVideo, &gConfig.PreferBink, &cbData);

        cbData = 4;
        platform::readSetting(key, g_prefUniqueSystemId, gConfig.cUniqueSystemID, &cbData);
        gConfig.cUniqueSystemID[3] = 0;
        // Retail bug: the game accepted up to 31 bytes from the registry
        // even though player names have room for only 20 characters.
        cbData = kNetworkNameReadBytes;
        platform::readSetting(key, g_prefNetworkDefaultName, gConfig.cNetName, &cbData);
#if HOMM3_FIX_BUGS
        gConfig.cNetName[kMaxPlayerNameLength] = '\0';
#else
        gConfig.cNetName[kNetworkNameReadBytes] = '\0';
#endif
        cbData = 4;
        platform::readSetting(key, g_prefAutosave, &gConfig.AutoSave, &cbData);
        platform::readSetting(key, g_prefShowCombatGrid, &gConfig.bCombatShowEntireGrid, &cbData);
        platform::readSetting(key, g_prefShowCombatMouseHex, &gConfig.bCombatShowMouseHex, &cbData);
        platform::readSetting(key, g_prefCombatShadeLevel, &gConfig.iCombatGridLevel, &cbData);
        platform::readSetting(key, g_prefCombatArmyInfoLevel, &gConfig.iCombatViewArmy, &cbData);
        platform::readSetting(key, g_prefCombatAutoCreatures, &gConfig.AutoCreatures, &cbData);
        platform::readSetting(key, g_prefCombatAutoSpells, &gConfig.AutoSpells, &cbData);
        platform::readSetting(key, g_prefCombatCatapult, &gConfig.AutoCatapult, &cbData);
        platform::readSetting(key, g_prefCombatBallista, &gConfig.AutoBallista, &cbData);
        platform::readSetting(key, g_prefCombatFirstAidTent, &gConfig.AutoFirstAidTent, &cbData);
        platform::readSetting(key, g_prefCombatSpeed, &gConfig.iCombatSpeed, &cbData);
        platform::readSetting(key, g_prefMainGameShowMenu, &gConfig.wc.bShowMenu, &cbData);
        platform::readSetting(key, g_prefMainGameX, &gConfig.wc.winX, &cbData);
        platform::readSetting(key, g_prefMainGameY, &gConfig.wc.winY, &cbData);
        platform::readSetting(key, g_prefMainGameFullScreen, &gConfig.wc.bFullScreen, &cbData);

        // The game reads at most 350 bytes into the 351-byte path buffer.
        cbData = sizeof(gcRegAppPath) - 1;
        platform::currentFolder(appPath, sizeof(appPath));
        strcat(appPath, "\\");
        if (!platform::readSetting(key, g_prefAppPath, gcRegAppPath, &cbData) ||
                stricmp(gcRegAppPath, appPath) != 0) {
            strcpy(gcRegAppPath, appPath);
            platform::writeText(key, g_prefAppPath, gcRegAppPath, strlen(gcRegAppPath));
        }

        cbData = sizeof(gcRegCDRomPath);
        if (!platform::readSetting(key, g_prefCdDrive, gcRegCDRomPath, &cbData))
            strcpy(gcRegCDRomPath,
                "");
        platform::closeSettings(key);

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
    platform::Settings key = NULL;
    if (platform::openSettings(g_prefRegKey, &key)) {
        platform::writeNumber(key, g_prefMusicVolume, &gConfig.musicOn);
        platform::writeNumber(key, g_prefSoundVolume, &gConfig.soundOn);
        platform::writeNumber(key, g_prefLastMusicVolume, &gConfig.lastMusicVolume);
        platform::writeNumber(key, g_prefLastSoundVolume, &gConfig.lastSoundVolume);
        platform::writeNumber(key, g_prefWalkSpeed, &gConfig.walkSpeed[1]);
        platform::writeNumber(key, g_prefComputerWalkSpeed, &gConfig.walkSpeed[0]);
        platform::writeNumber(key, g_prefShowRoute, &gConfig.ShowRoute);
        platform::writeNumber(key, g_prefMoveReminder, &gConfig.MoveReminder);
        platform::writeNumber(key, g_prefQuickCombat, &gConfig.QuickCombat);
        platform::writeNumber(key, g_prefVideoSubtitles, &gConfig.VideoSubtitles);
        platform::writeNumber(key, g_prefTownOutlines, &gConfig.TownOutlines);
        platform::writeNumber(key, g_prefAnimateSpellBook, &gConfig.AnimateSpellBook);
        platform::writeNumber(key, g_prefWindowScrollSpeed, &gConfig.WindowScrollSpeed);
        platform::writeNumber(key, g_prefBinkVideo, &gConfig.PreferBink);
        platform::writeNumber(key, g_prefBlackoutComputer, &gConfig.BlackoutComputer);
        platform::writeNumber(key, g_prefFirstTime, &gbFirstTimeThrough);
        platform::writeNumber(key, g_prefTestDecomp, &giTestDecomp);
        platform::writeNumber(key, g_prefTestRead, &giTestRead);
        platform::writeNumber(key, g_prefTestBlit, &giTestBlit);
        platform::writeText(key, g_prefUniqueSystemId, gConfig.cUniqueSystemID, sizeof(gConfig.cUniqueSystemID));
        platform::writeText(key, g_prefNetworkDefaultName, gConfig.cNetName, kNetworkNameBytes);
        platform::writeNumber(key, g_prefAutosave, &gConfig.AutoSave);
        platform::writeNumber(key, g_prefShowCombatGrid, &gConfig.bCombatShowEntireGrid);
        platform::writeNumber(key, g_prefShowCombatMouseHex, &gConfig.bCombatShowMouseHex);
        platform::writeNumber(key, g_prefCombatShadeLevel, &gConfig.iCombatGridLevel);
        platform::writeNumber(key, g_prefCombatArmyInfoLevel, &gConfig.iCombatViewArmy);
        platform::writeNumber(key, g_prefCombatAutoCreatures, &gConfig.AutoCreatures);
        platform::writeNumber(key, g_prefCombatAutoSpells, &gConfig.AutoSpells);
        platform::writeNumber(key, g_prefCombatCatapult, &gConfig.AutoCatapult);
        platform::writeNumber(key, g_prefCombatBallista, &gConfig.AutoBallista);
        platform::writeNumber(key, g_prefCombatFirstAidTent, &gConfig.AutoFirstAidTent);
        platform::writeNumber(key, g_prefCombatSpeed, &gConfig.iCombatSpeed);
        platform::writeNumber(key, g_prefMainGameShowMenu, &gConfig.wc.bShowMenu);
        platform::writeNumber(key, g_prefMainGameX, &gConfig.wc.winX);
        platform::writeNumber(key, g_prefMainGameY, &gConfig.wc.winY);
        platform::writeNumber(key, g_prefMainGameFullScreen, &gConfig.wc.bFullScreen);
        platform::closeSettings(key);
    }
}

void WritePrefs()
{
    WritePrefsToRegistry();
}

#if HOMM3_CHECK_GAME_DISC
static char g_driveRoot[] = "A:\\";

// Drive numbers start at zero for A.
static int IsCDDrive(int drive)
{
    g_driveRoot[0] = static_cast<char>(drive + 'A');
    return GetDriveTypeA(g_driveRoot) == DRIVE_CDROM;
}

// Try the registered drive first, then scan CD-ROM drives from C onward
// twice with a three-second pause. Save the first drive with the archive.
static int FindGameDisc()
{
    int file;
    char numDrives;

    DWORD drives = 0;
    int drive;
    drives = GetLogicalDrives();
    if (strlen(gcRegCDRomPath) > 0) {
        g_archiveDriveLetter = gcRegCDRomPath[0];
        drive = toupper(g_archiveDriveLetter) - 'A';
        if ((drives & (1 << drive)) && IsCDDrive(drive)) {
            file = platform::openDescriptor(get_video_file_name().c_str());
            if (file != -1) {
                platform::closeDescriptor(file);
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
            file = platform::openDescriptor(get_video_file_name().c_str());
            if (file == -1)
                continue;
            long position = _lseek(file, 0, SEEK_END);
            if (position != -1) {
                position = _lseek(file, -100, SEEK_CUR);
                if (position != -1)
                    position = platform::readDescriptor(file, result, 100);
            }
            platform::closeDescriptor(file);
            platform::Settings key = NULL;
            if (platform::openSettings(g_prefRegKey, &key)) {
                gcRegCDRomPath[0] = static_cast<char>(cdDrives[drive] + 'A');
                gcRegCDRomPath[1] = ':';
                gcRegCDRomPath[2] = '\0';
                platform::writeText(key, g_prefCdDrive, gcRegCDRomPath, strlen(gcRegCDRomPath));
                platform::closeSettings(key);
            }
            return CD_ROM_READY;
        }
        platform::sleep(3000);
    }
    return CD_ROM_DISC_MISSING;
}
#endif

int SetupCDDrive()
{
    int file;
    strcpy(gText, "DATA\\H3BITMAP.LOD");
    file = platform::openDescriptor(gText);
    if (file == -1) {
        if (!platform::changeFolder(gcRegAppPath))
            return CD_ROM_GAME_DIRECTORY_MISSING;
        file = platform::openDescriptor(gText);
        if (file == -1)
            return CD_ROM_DATA_FILES_MISSING;
    }
    platform::closeDescriptor(file);

#if HOMM3_CHECK_GAME_DISC
    return FindGameDisc();
#else
    return CD_ROM_NOT_REQUIRED;
#endif
}

long FileSize(char* filename)
{
    FILE* stream = platform::openFile(filename, "r+b");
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

// The last seed passed to the C runtime.
static int g_randomSeed = 0x08156a03;

void SRand(int iSeed)
{
    g_randomSeed = iSeed;
    platform::msvcSrand(iSeed);
}

int SRandom(int iLower, int iUpper)
{
    if (iUpper == iLower)
        return iUpper;
    if (iUpper < iLower)
        return iLower;
    int value = platform::msvcRand();
    int result = value % (iUpper - iLower + 1) + iLower;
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
TPickANumber::TPickANumber(int low, int high)
    : Low(low),
      NumbersLeft(high - low + 1),
      Available(high - low + 1, true)
{
}

// Choose a rank among the remaining numbers and skip past used entries.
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
    unsigned long space = 0;

    bool ok = platform::diskSpace(&sectorsPerCluster, &bytesPerSector,
                                  &numberOfFreeClusters, &totalNumberOfClusters);
    if (!ok)
        return 0;
    // Retail bug: the 32-bit product wraps once 4 GiB or more is free.
    space = numberOfFreeClusters * sectorsPerCluster * bytesPerSector;
    return space;
}
