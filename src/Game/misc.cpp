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
    i32 result = platform::msvcRand() % (max - min + 1) + min;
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
    if (openPreferences(&key)) {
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
    gbFirstTimeThrough = false;
    giShowIntro = false;
}

// Save the default value when the setting does not exist.
static u32 readRegistryDword(platform::Settings key, const char* name,
                             u32 defaultValue)
{
    u32 value;
    u32 size = sizeof(value);
    if (!platform::readSetting(key, name, &value, &size)) {
        value = defaultValue;
        platform::writeNumber(key, name, &value);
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
    if (openPreferences(&key, true)) {
        giShowIntro = readRegistryDword(key, g_prefShowIntro, installed ? 0 : 1);

        cbData = 4;
        if (!installed && !platform::readSetting(key, g_prefMusicVolume, &gConfig.musicOn, &cbData)) {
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
        platform::readSetting(key, g_prefMainGameFullScreen, &gConfig.wc.bFullScreen, &cbData);

        // The game reads at most 350 bytes into the 351-byte path buffer.
        cbData = sizeof(gcRegAppPath) - 1;
        platform::currentFolder(appPath, sizeof(appPath));
        strcat(appPath, "\\");
        if (!platform::readSetting(key, g_prefAppPath, gcRegAppPath, &cbData) ||
                compareIgnoringCase(gcRegAppPath, appPath) != 0) {
            strcpy(gcRegAppPath, appPath);
            platform::writeText(key, g_prefAppPath, gcRegAppPath, strlen(gcRegAppPath));
        }

        platform::closeSettings(key);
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
    if (openPreferences(&key)) {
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
        platform::writeNumber(key, g_prefMainGameFullScreen, &gConfig.wc.bFullScreen);
        platform::closeSettings(key);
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
    if (!ok)
        return 0;
    // Retail bug: the 32-bit product wraps once 4 GiB or more is free.
    space = numberOfFreeClusters * sectorsPerCluster * bytesPerSector;
    return space;
}
