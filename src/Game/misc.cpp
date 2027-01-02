#include "messages.h"
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "Platform/File.h"
#include "Platform/Utf8.h"

#include "misc.h"

#include "Game/GameSettings.h"
#include "kb.h"
#include "kbwin.h"
#include "prefs.h"
#include "screen.h"
#include "smackmgr.h"
#include "terrain.h"
#include "wingraph.h"
#include "Platform/Clock.h"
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

static utf8::Text generateSystemId()
{
    constexpr auto alphabet = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";
    i32 value = Random(1, 999999) + GameTime::Get();
    const auto third = alphabet[value % 36];
    value += Random(1, 999999) + GameTime::Get();
    const auto second = alphabet[value % 36];
    value += Random(1, 999999) + GameTime::Get();
    utf8::Text id;
    id.append('A' + value % 26);
    id.append(second);
    id.append(third);
    return id;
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

// Keep a hand-written value in the profile until the player edits it.
static utf8::Text savedPlayerName;

static void readPlayerName(const GameSettings& settings)
{
    const auto& setting = settings.playerName;
    auto name = setting.get();
    // Complete allowed a longer profile name than its multiplayer name box.
    constexpr size_t limit = HOMM3_FIX_BUGS ? kMaxPlayerNameLength : 30;
    if (name.characters() > limit) {
#if HOMM3_FIX_BUGS
        setting.warn("is too long. Shortening to " + utf8::Text::number(limit) + " characters.");
        name.truncate(limit);
#else
        setting.warn("is too long. The limit is " + utf8::Text::number(limit)
                     + " characters. Using '" + setting.initial + "'.");
        name = setting.initial;
#endif
    }
    gConfig.cNetName = std::move(name);
    savedPlayerName = gConfig.cNetName;
}

void ReadPrefs()
{
    gConfig = {};
    auto& settings = gameSettings();
    preferences(settings, [](const auto& option, i32& current) { current = option.get(); });

    readPlayerName(settings);
    gConfig.lastMusicVolume = gConfig.musicOn;
    gConfig.lastSoundVolume = gConfig.soundOn;

    // /i overrides the intro for this run alone.
    giShowIntro = settings.showIntro.get();

    auto id = settings.systemId.get();
    if (id.size() != 3 || id.bytes().front() < 'A' || id.bytes().front() > 'Z'
            || id.findFirstNotOf("ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789") != utf8::Text::npos) {
        if (!id.empty())
            settings.systemId.warn("must start with A-Z followed by two letters A-Z or digits. Generating a new ID.");
        id = generateSystemId();
    }
    gConfig.cUniqueSystemID = id;
    gConfig.cCurRemoteReceive = language::FormatText("RMT%sRC.BIN", id);
    gConfig.cRemoteReceiveDiff = language::FormatText("RMT%sRD.BIN", id);
    gConfig.cCurRemoteSend = language::FormatText("RMT%sSC.BIN", id);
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
    settings.systemId.set(gConfig.cUniqueSystemID);
    if (gConfig.cNetName != savedPlayerName) {
        savedPlayerName = gConfig.cNetName;
        settings.playerName.set(savedPlayerName);
    }
    settings.save();
}

i32 FileSize(utf8::View filename)
{
    FILE* stream = platform::openFile(filename.c_str(), "r+b");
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
