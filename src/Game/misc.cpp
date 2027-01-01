#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "Platform/File.h"

#include "misc.h"

#include "Game/GameSettings.h"
#include "kb.h"
#include "kbwin.h"
#include "prefs.h"
#include "screen.h"
#include "smackmgr.h"
#include "terrain.h"
#include "charset.h"
#include "codepage.h"
#include "wingraph.h"
#include "Platform/Clock.h"
#include "Platform/CodePages.h"
#include "Platform/Keyboard.h"
#include "Platform/Program.h"
#include "Platform/Random.h"
#include "Platform/Folder.h"
#include "language.h"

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

// The original options dialogs work with integers, including for switches.
// Bind them to their typed settings once for load, save and the combat Defaults button.
template<class Visit>
static void combatOptions(GameSettings& prefs, Visit visit)
{
    visit(prefs.showGrid, gConfig.bCombatShowEntireGrid);
    visit(prefs.showMouseHex, gConfig.bCombatShowMouseHex);
    visit(prefs.shadeGrid, gConfig.iCombatGridLevel);
    visit(prefs.armyInfo, gConfig.iCombatViewArmy);
    visit(prefs.combatSpeed, gConfig.iCombatSpeed);
    visit(prefs.autoCreatures, gConfig.AutoCreatures);
    visit(prefs.autoSpells, gConfig.AutoSpells);
    visit(prefs.autoCatapult, gConfig.AutoCatapult);
    visit(prefs.autoBallista, gConfig.AutoBallista);
    visit(prefs.autoFirstAidTent, gConfig.AutoFirstAidTent);
}

template<class Visit>
static void preferences(GameSettings& prefs, Visit visit)
{
    visit(prefs.animateSpellbook, gConfig.AnimateSpellBook);
    visit(prefs.showRoute, gConfig.ShowRoute);
    visit(prefs.moveReminder, gConfig.MoveReminder);
    visit(prefs.quickCombat, gConfig.QuickCombat);
    visit(prefs.videoSubtitles, gConfig.VideoSubtitles);
    visit(prefs.townOutlines, gConfig.TownOutlines);
    visit(prefs.scrollSpeed, gConfig.WindowScrollSpeed);
    visit(prefs.enemySpeed, gConfig.walkSpeed[0]);
    visit(prefs.heroSpeed, gConfig.walkSpeed[1]);
    combatOptions(prefs, visit);
    visit(prefs.musicVolume, gConfig.musicOn);
    visit(prefs.soundVolume, gConfig.soundOn);
    visit(prefs.autosave, gConfig.AutoSave);
    visit(prefs.blackoutComputer, gConfig.BlackoutComputer);
    visit(prefs.fullscreen, gConfig.wc.bFullScreen);
    visit(prefs.preferBink, gConfig.PreferBink);
    visit(prefs.firstRun, gbFirstTimeThrough);
    visit(prefs.decompress, giTestDecomp);
    visit(prefs.readTime, giTestRead);
    visit(prefs.blit, giTestBlit);
}

void SetDefaultCombatOptions()
{
    auto& prefs = gameSettings();
    auto reset = [](const auto& option, i32& current) { current = option.initial; };
    combatOptions(prefs, reset);
    reset(prefs.animateSpellbook, gConfig.AnimateSpellBook);
}

// A name can come from an earlier language. Keep its original spelling
// in the file until the player changes it.
static std::string savedPlayerName;

enum class NameResult { Loaded, Unencodable, TooLong };
static constexpr size_t kSavedNameLimit = HOMM3_FIX_BUGS ? kMaxPlayerNameLength : kNetworkNameReadBytes - 1;

static NameResult readName(const std::string& name, i32 page, std::string& bytes)
{
    bytes.clear();
    const char* at = name.c_str();
    while (*at) {
        char encoded[platform::kCharacterBytes];
        const i32 count = platform::encodeCharacter(codepage::nextCharacter(at), page, encoded);
        if (!count)
            return NameResult::Unencodable;
        if (bytes.size() + count > kSavedNameLimit)
            return NameResult::TooLong;
        bytes.append(encoded, count);
    }
    return NameResult::Loaded;
}

// The selected language's keyboard and double-byte character set are
// available only after language::Startup.
void ReadPlayerName()
{
    const auto& setting = gameSettings().playerName;
    const auto name = setting.get();
    const i32 selected = language::CodePage();
    std::string bytes;
    auto result = readName(name, selected, bytes);
    for (const auto& page : platform::kCodePages) {
        if (result != NameResult::Unencodable)
            break;
        if (page.number != selected)
            result = readName(name, page.number, bytes);
    }
    if (result == NameResult::Unencodable) {
        setting.warn("cannot be displayed. Using '" + setting.initial + "'.");
        bytes = setting.initial;
    } else if (result == NameResult::TooLong) {
#if HOMM3_FIX_BUGS
        setting.warn("is too long. Shortening to at most " + std::to_string(kSavedNameLimit) + " bytes.");
#else
        setting.warn("is too long. The limit is " + std::to_string(kSavedNameLimit)
                     + " bytes. Using '" + setting.initial + "'.");
        bytes = setting.initial;
#endif
    }
    strcpy(gConfig.cNetName, bytes.c_str());
    savedPlayerName = bytes;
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
    auto& settings = gameSettings();
    preferences(settings, [](const auto& option, i32& current) { current = option.get(); });

    gConfig.lastMusicVolume = gConfig.musicOn;
    gConfig.lastSoundVolume = gConfig.soundOn;

    // /i overrides the intro for this run alone.
    giShowIntro = settings.showIntro.get();

    const std::string id = settings.systemId.get();
    if (id.size() == 3 && id[0] >= 'A' && id[0] <= 'Z'
            && id.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789") == std::string::npos)
        strcpy(gConfig.cUniqueSystemID, id.c_str());
    else {
        if (!id.empty())
            settings.systemId.warn("must start with A-Z followed by two letters A-Z or digits. Generating a new ID.");
        GenerateUniqueSystemID();
    }

    // Name the three network transfer files using the local system ID.
    sprintf(gConfig.cCurRemoteReceive, "RMT%sRC.BIN", gConfig.cUniqueSystemID);
    sprintf(gConfig.cRemoteReceiveDiff, "RMT%sRD.BIN", gConfig.cUniqueSystemID);
    sprintf(gConfig.cCurRemoteSend, "RMT%sSC.BIN", gConfig.cUniqueSystemID);
}

std::string DefaultSettings()
{
    return GameSettings{}.toToml();
}

void WritePrefs()
{
    auto& settings = gameSettings();
    preferences(settings, [](auto& option, i32 current) {
        option.set(static_cast<decltype(option.get())>(current));
    });
    settings.systemId.set(std::string(gConfig.cUniqueSystemID));
    if (gConfig.cNetName != savedPlayerName) {
        settings.playerName.set(playerNameUtf8());
        savedPlayerName = gConfig.cNetName;
    }
    settings.save();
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
