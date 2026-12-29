// The menu and saves identify a campaign by its leaf name. Its display title
// comes from the header and can differ, e.g. "World Tree" without "The".
#include "chronicle_data.h"
#include "campaignmap.h"
#include "campaignmusic.h"
#include "campaignmovie.h"
#include "era_maps.h"
#include "expansion.h"
#include <ios>
#include "gzinflatebuf.h"

namespace ChronicleChecks {

static int occurrences(const std::vector<std::string>& names, const char* file)
{
    int count = 0;
    for (unsigned i = 0; i < names.size(); ++i)
        if (!stricmp(names[i].c_str(), file))
            ++count;
    return count;
}

// The private fixture mounts campaigns_data.pac without H3ab_bmp.lod.
// Each map therefore needs the size from the selected PAC entry.
static void checkArchive()
{
    static const struct { const char* file; const char* title; } files[] = {
        { "AB.h3c", "Armageddon's Blade" },
        { "blood.h3c", "Dragon's Blood" },
        { "festival.h3c", "Festival of life" },
        { "fire.h3c", "Playing with Fire" },
        { "fool.h3c", "Foolhardy Waywardness" },
        { "Neutral.h3c", "Spoils of War" },
        { "slayer.h3c", "Dragon Slayer" }
    };
    for (unsigned i = 0; i < sizeof(files) / sizeof(*files); ++i) {
        t_campaign_header chapter(files[i].file);
        check(chapter.open() && chapter.m_data && chapter.get_name() == files[i].title &&
              chapter.get_valid_scenario_count() > 0, files[i].file);
    }

    // Spoils of War begins with a choice of two heroes or a random
    // hero, all for Blue. Its final region has two crossover choices.
    t_campaign_header neutral("Neutral.h3c");
    t_campaign_state& progress = gpGame->sCampaign;
    progress.selectCampaign(CAMPAIGN_CUSTOM, "Neutral.h3c");
    if (neutral.openForProgress(progress)) {
        check(neutral.get_starting_position(0, t_campaign_state::BRIEFING_CHOICE_NONE) == 1,
              "Spoils of War previews Blue before selecting a hero");
        check(!neutral.openForProgress(progress, true) &&
              neutral.get_error() == t_campaign_header::CAMPAIGN_FILE_STATE_MISMATCH,
              "restart cannot reuse the briefing's unselected hero");
        progress.set_bonus_choice(2);
        check(neutral.openForProgress(progress, true) &&
              neutral.get_error() == t_campaign_header::CAMPAIGN_FILE_OK,
              "restart accepts the random hero choice");
        progress.set_scenario(2);
        t_scenario* last = neutral.get_scenario(2);
        check(!strcmp(last->get_bonus_image_name(progress, 0), "hpl000kn.pcx") &&
              last->get_right_click_text(neutral, 0).empty(),
              "a briefing with no prior hero pool shows an empty choice");
        check(!neutral.openForProgress(progress, true) && neutral.openForProgress(progress),
              "the third hero choice is not a valid index in a pair of pools");
    } else {
        check(false, "open campaign progress for Spoils of War");
    }
}

// Read complete bonus records in isolation. An incomplete campaign
// would also fail much later, even without the checks on these fields.
static void checkChapterRecords(const char* path)
{
    static const struct {
        unsigned char record[9];
        bool valid;
        const char* text;
    } cases[] = {
        { {0, 1, eBonusSpell, 253, 255, kNumSpells - 1}, true, "strongest hero selector" },
        { {0, 1, eBonusSpellScroll, 254, 255, kNumSpells - 1}, true, "generated hero selector" },
        { {0, 1, eBonusSpell, 252, 255, 0}, false, "unknown hero selector" },
        { {0, 1, eBonusPrimarySkill, kNumHeroes, 0}, false, "hero past the last pool entry" },
        { {0, 1, eBonusSpellScroll, 0, 0, kNumSpells}, false, "unknown scroll spell" },
        { {0, 1, eBonusCreature, 0, 0, eCreatureDracolich, 0, 1}, true, "WoG creature bonus" },
        { {0, 1, eBonusCreature, 0, 0, kNumCreatureAndSiegeWeaponTypes}, false, "unknown creature" },
        { {0, 1, eBonusArtifact, 0, 0, kNumArtifactTypes - 1}, true, "WoG artifact bonus" },
        { {0, 1, eBonusArtifact, 0, 0, kNumArtifactTypes}, false, "unknown artifact" },
        { {0, 1, eBonusBuilding, TOWN_EVENT_BUILDING_SLOTS}, false, "unknown event building" },
        { {0, 1, eBonusBuilding, 10}, false, "Castle has no building in event slot ten" },
        { {0, 1, eBonusBuilding, 0}, true, "Castle bonus has an icon and a name" },
        { {0, 1, eBonusSecondarySkill, 0, 0, 0, 0}, false, "skill below Basic" },
        { {0, 1, eBonusSecondarySkill, 0, 0, 0, kNumMasteries + 1}, false, "skill above Expert" },
        { {0, 1, eBonusSecondarySkill, 0, 0, kNumSecSkills, 1}, false, "unknown secondary skill" },
        { {0, 1, eBonusResource, 253}, true, "wood and ore together" },
        { {0, 1, eBonusResource, NUM_RESOURCES}, false, "unknown resource" }
    };
    for (unsigned i = 0; i < sizeof(cases) / sizeof(*cases); ++i) {
        {
            TGzFile out(path, "wb6");
            out.write(cases[i].record, sizeof(cases[i].record));
        }
        TGzFile in(path, "rb");
        t_bonus_options bonuses;
        bool valid = true;
        try {
            bonuses.read(&in, true);
            bonuses.m_bonuses[0]->update(eTownCastle);
        } catch (const TGzInflateBuf::TDataError&) {
            valid = false;
        }
        check(valid == cases[i].valid, cases[i].text);
    }
    static const unsigned char cues[][6] = {
        {CAMPAIGN_MOVIE_COUNT - 1, CAMPAIGN_MUSIC_CUE_COUNT - 1},
        {CAMPAIGN_MOVIE_COUNT, 0}, {0, CAMPAIGN_MUSIC_CUE_COUNT}
    };
    for (int cue = 0; cue < 3; ++cue) {
        {
            TGzFile out(path, "wb6");
            out.write(cues[cue], sizeof(cues[cue]));
        }
        TGzFile in(path, "rb");
        t_campaign_movie movie;
        bool valid = true;
        try {
            movie.read(&in, true);
        } catch (const TGzInflateBuf::TDataError&) {
            valid = false;
        }
        check(valid == (cue == 0), "movie and music must both fit the playback tables");
    }
}

// The local copy belongs to this test. Simulate an interrupted install
// without writing to the resources or to any of the player's maps.
static void checkDamaged(t_campaign_header& chapter, const char* path)
{
    HANDLE file = CreateFileA(path, GENERIC_WRITE, FILE_SHARE_READ, NULL,
                              OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    bool trimmed = file != INVALID_HANDLE_VALUE &&
                   SetFilePointer(file, -1, NULL, FILE_END) != DWORD(-1) && SetEndOfFile(file);
    if (file != INVALID_HANDLE_VALUE)
        CloseHandle(file);
    check(trimmed && !chapter.open() && !chapter.get_region_count() &&
          chapter.get_error() == t_campaign_header::CAMPAIGN_FILE_DAMAGED,
          "a missing last byte invalidates the declared length of the last map");

    {
        TGzFile out(path, "wb6");
        int version = 3;
        out.write(&version, sizeof(version));
    }
    check(!chapter.open() && !chapter.open() &&
          chapter.get_error() == t_campaign_header::CAMPAIGN_FILE_VERSION_UNSUPPORTED,
          "a failed open cannot leave a campaign marked as open");

    {
        // A version 4 campaign with a single bonus of unknown type.
        // Its first playable region uses the older 17-byte artifact mask.
        TGzFile out(path, "wb6");
        unsigned char header[] = {
            4, 0, 0, 0, 1,                            // format and region map
            1, 0, 0, 0, 'A', 0, 0, 0, 0, 0,          // title, description and difficulty flag
            1, 0, 0, 0, 'B', 1, 0, 0, 0              // first map name and size
        };
        unsigned char region[1 + 2 + 4 + 3 + 19 + 17] = { 0 };
        unsigned char bonus[] = { 1, 0, 1, 255 };
        out.write(header, sizeof(header));
        out.write(region, sizeof(region));
        out.write(bonus, sizeof(bonus));
    }
    check(!chapter.open() && !chapter.get_region_count() &&
          chapter.get_error() == t_campaign_header::CAMPAIGN_FILE_DAMAGED,
          "reject an unknown starting bonus in a legacy campaign");
    gbRemoteOn = 1;
    check(!chapter.open() && !chapter.get_region_count() &&
          chapter.get_error() == t_campaign_header::CAMPAIGN_FILE_DAMAGED,
          "the unmodded reader also rejects an unknown bonus without retaining partial progress");
    gbRemoteOn = 0;

    {
        TGzFile out(path, "wb6");
        unsigned char bytes[] = { 6, 0, 0, 0, 255 };
        out.write(bytes, sizeof(bytes));
    }
    check(!chapter.open() && chapter.get_error() == t_campaign_header::CAMPAIGN_FILE_DAMAGED,
          "reject an unknown region map before consulting the region table");

    {
        TGzFile out(path, "wb6");
        unsigned char bytes[] = { 6, 0, 0, 0, 13, 255, 255, 255, 255 };
        out.write(bytes, sizeof(bytes));
    }
    FILE* tail = fopen(path, "ab");
    bool appended = tail && fputc(0, tail) != EOF;
    if (tail)
        fclose(tail);
    check(appended && !chapter.open() &&
          chapter.get_error() == t_campaign_header::CAMPAIGN_FILE_DAMAGED,
          "a broken title length stops at the compressed header even with bytes following it");
    checkChapterRecords(path);
}

// Reuse a known five-region chapter under each fallback name. The
// native test does not mount Complete's Shadow of Death archive.
static void checkCampaignNames(const char* local, const char* first)
{
    static const struct { const char* stock; const char* wog; } files[] = {
        { "crag.h3c", "Zc3.h3c" }, { "yog.h3c", "Zc4.h3c" }, { "gem.h3c", "Zc1.h3c" },
        { "gelu.h3c", "Zc2.h3c" }, { "sandro.h3c", "Zc5.h3c" }, { "final.h3c", "Zc6.h3c" },
        { "secret.h3c", "Zc7.h3c" }
    };
    for (int i = 0; i < CAMPAIGN_CUSTOM - CAMPAIGN_CRAG; ++i) {
        const std::string stock = std::string("Maps\\") + files[i].stock;
        if (!MoveFileA(local, stock.c_str())) {
            check(false, "stage a Shadow of Death fallback");
            return;
        }
        t_campaign_state state;
        state.selectCampaign(CAMPAIGN_CRAG + i, files[i].stock);
        check(state.CampaignFilename == files[i].wog && state.m_mapScores.size() == 5,
              files[i].wog);
        if (!i) {
            const char* replacement = "Maps\\Zc3.h3c";
            bool copied = CopyFileA(first, replacement, TRUE) != 0;
            state.selectCampaign(CAMPAIGN_CRAG, files[i].stock);
            check(copied && state.CampaignFilename == files[i].wog && state.m_mapScores.size() == 8,
                  "an available WoG campaign wins before the stock fallback");
            gbRemoteOn = 1;
            t_campaign_state normal;
            normal.selectCampaign(CAMPAIGN_CRAG, files[i].stock);
            check(normal.CampaignFilename == files[i].stock && normal.m_mapScores.size() == 5,
                  "outside local modded play Shadow of Death uses its own filename");
            gbRemoteOn = 0;
            if (copied) {
                SetFileAttributesA(replacement, FILE_ATTRIBUTE_NORMAL);
                DeleteFileA(replacement);
                t_campaign_header missing(files[i].wog);
                check(!missing.openForProgress(state) &&
                      missing.get_error() == t_campaign_header::CAMPAIGN_FILE_STATE_MISMATCH,
                      "losing a WoG replacement cannot transfer progress into its shorter fallback");
            }
        }
        if (!MoveFileA(stock.c_str(), local)) {
            check(false, "release the Shadow of Death fallback");
            return;
        }
    }
}

static void checkLocalCopy(const std::string& released)
{
    t_campaign_state progress;
    progress.selectCampaign(CAMPAIGN_CUSTOM, chapters[0].file);
    progress.set_scenario(7);
    char test[MAX_PATH], previous[MAX_PATH], other[MAX_PATH], first[MAX_PATH];
    DWORD firstSize = GetFullPathNameA((released + chapters[0].file).c_str(), sizeof(first), first, NULL);
    DWORD size = GetFullPathNameA((released + chapters[4].file).c_str(), sizeof(other), other, NULL);
    bool opened = firstSize && firstSize < sizeof(first) && size && size < sizeof(other) &&
                  GetCurrentDirectoryA(sizeof(previous), previous) && Headless::profileFolder(test) &&
                  SetCurrentDirectoryA(test);
    check(opened, "isolated campaign search");
    if (!opened)
        return;

    std::vector<std::string> names;
    const std::string local = std::string("Maps\\") + chapters[0].file;
    if (CreateDirectoryA("Maps", NULL) && CopyFileA(other, local.c_str(), TRUE)) {
        // CopyFile also copies the read-only attribute of immutable resources.
        SetFileAttributesA(local.c_str(), FILE_ATTRIBUTE_NORMAL);
        t_campaign_header::list_files(names);
        check(occurrences(names, chapters[0].file) == 1, "campaign listed once across both roots");
        t_campaign_header installed(chapters[0].file);
        check(installed.open() && installed.get_name() == "(HC Chapter 5) World Tree",
              "the player's Maps copy wins before the installed one");
        check(!installed.openForProgress(progress) &&
              installed.get_error() == t_campaign_header::CAMPAIGN_FILE_STATE_MISMATCH,
              "an eight-map save cannot restart or advance against the local five-map chapter");
        installed.close();
        checkCampaignNames(local.c_str(), first);

        // A filename marker is enough to check resolution. No tutorial
        // map is opened by this test.
        HANDLE marker = CreateFileA("Maps\\Zutorial.tut", GENERIC_WRITE, FILE_SHARE_READ, NULL,
                                    CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
        if (marker != INVALID_HANDLE_VALUE)
            CloseHandle(marker);
        check(marker != INVALID_HANDLE_VALUE && Era::tutorialFolder() == "Maps",
              "the original WoG tutorial takes priority when present");

        gbRemoteOn = 1;
        t_campaign_header::list_files(names);
        check(Era::tutorialFolder().empty(), "an unmodded session retains Tutorial.tut");
        gbRemoteOn = 0;
        if (marker != INVALID_HANDLE_VALUE)
            DeleteFileA("Maps\\Zutorial.tut");
        check(names.size() == 1 && names[0] == chapters[0].file, "no mod folders outside local play");
        t_campaign_header restored(chapters[0].file);
        checkDamaged(restored, local.c_str());
        DeleteFileA(local.c_str());
        check(restored.openForProgress(progress) &&
              restored.get_error() == t_campaign_header::CAMPAIGN_FILE_OK,
              "the installed chapter still fits the save after removing a broken local copy");
        progress.set_scenario(8);
        check(!restored.openForProgress(progress), "a scenario past the last map cannot restart");
        t_campaign_header missing("missing.h3c");
        check(!missing.openForProgress(progress) &&
              missing.get_error() == t_campaign_header::CAMPAIGN_FILE_OPEN_FAILED,
              "a removed campaign does not enter the briefing or victory transfer");
    } else {
        check(false, "stage a competing local campaign");
    }
    RemoveDirectoryA("Maps");
    SetCurrentDirectoryA(previous);
    check(RemoveDirectoryA(test) != 0, "release the private campaign search directory");
}

static void selectPlayer(int position)
{
    giThisGamePos = position;
    for (int seat = 0; seat < kNumPlayers; ++seat) {
        gpGame->player[seat].isHuman = gpGame->player[seat].isLocal = (seat == position);
        gpGame->playerDead[seat] = seat != position;
    }
    gpGame->SetupFirstPlayer();
}

// Before v28 the campaign is a fixed record inside the world stream.
// The first two bytes select the map and campaign. After three flags
// comes the 32-bit region count. The remaining fields can all be zero.
static bool readLegacySave(int campaign, int maps, bool truncated)
{
    static unsigned char bytes[32768];
    bytes[1] = static_cast<unsigned char>(campaign);
    bytes[5] = static_cast<unsigned char>(maps);
    {
        TGzFile file("legacy-chapter.gz", "wb6");
        file.write(bytes, truncated ? 9 : sizeof(bytes));
    }
    t_campaign_state state;
    TGzFile file("legacy-chapter.gz", "rb");
    return state.read(&file, SAVE_FORMAT_EXTENDED_AB - 1);
}

static bool readSave(t_campaign_state& state)
{
    {
        TGzFile file("progress.gz", "wb6");
        state.write(&file);
    }
    t_campaign_state restored;
    TGzFile file("progress.gz", "rb");
    return restored.read(&file, SAVE_FORMAT_WIDE_POOLS);
}

// Change just one reference in an actual first victory record at a time.
static void checkSavedPools(const t_campaign_state& original)
{
    t_campaign_state edited = original;
    check(readSave(edited), "read the intact first victory record");
    edited.iCurrentCampaign = CAMPAIGN_NONE;
    check(!readSave(edited), "a campaign victory needs a completion flag in the save");
    edited.iCurrentCampaign = CAMPAIGN_CUSTOM;
    edited.m_crossoverArrayIndex = 1;
    check(!readSave(edited), "a missing last pool cannot supply returning heroes");
    edited.m_crossoverArrayIndex = 0;
    edited.get_scenario().m_index = 1;
    check(!readSave(edited), "a campaign score cannot refer past the last pool");
    edited.get_scenario().m_index = 0;
    const THeroID id = THeroID(chapters[0].hero);
    hero* traveler = edited.find_hero(id);
    if (!traveler) {
        check(false, "find the first returning hero");
        return;
    }
    traveler->id = THeroID(kNumHeroes);
    check(!readSave(edited), "a returning hero must fit the reservation list");
    traveler->id = id;
    traveler->portrait = kNumHeroPortraits;
    check(!readSave(edited), "a returning portrait must fit the briefing table");
    DeleteFileA("progress.gz");
}

// The last map of The Sword of Frost starts with no bonus selection.
// A restart must read -1 back from the save and still find the last pool.
static void checkNoBonus(t_campaign_header& chapter, t_scenario& map, THeroID tarnum)
{
    t_campaign_state& state = gpGame->sCampaign;
    {
        TGzFile save("frost.gz", "wb6");
        state.write(&save);
        check(Era::saveState(&save), "save the final Sword of Frost briefing");
    }
    state.set_bonus_choice(t_campaign_state::BRIEFING_CHOICE_FIRST);
    Era::clearState();
    {
        TGzFile save("frost.gz", "rb");
        check(state.read(&save, SAVE_FORMAT_WIDE_POOLS) &&
              (!modFile("WoG", "campaigns_data.pac") || Era::beginScenario(true)) && Era::loadState(&save),
              "restore the final Chronicle's rules and hero state");
    }
    DeleteFileA("frost.gz");

    const int choice = state.get_bonus_choice();
    const bool ready = choice == t_campaign_state::BRIEFING_CHOICE_NONE &&
                       chapter.openForProgress(state, true) &&
                       map.m_options->get_hero_pool_id(map, choice) == 0 &&
                       state.get_pool_scenario(0) == 6 &&
                       state.find_hero(tarnum) != NULL;
    check(ready, "no bonus still carries Tarnum from map seven");
    if (ready) {
        map.setup_map();
        check(Era::read(Era::PrimaryCredit, tarnum) == 7 &&
              state.get_bonus_choice() == t_campaign_state::BRIEFING_CHOICE_NONE,
              "applying the empty bonus list preserves Tarnum's credit and choice");
    }
}

// The fixture has a 36 x 36 dirt surface. Place one named placeholder
// there so the game must find Tarnum, reuse the previous pool, put him
// in the player's list, and restore the credit saved with that hero.
static void placeTarnum(t_scenario& scenario, const Chapter& data, int index)
{
    t_campaign_state& state = gpGame->sCampaign;
    THeroID id = THeroID(data.hero);
    hero* traveler = gpGame->GetHero(id);
    traveler->initialize(id);
    playerData& player = gpGame->player[data.player];
    if (!index) {
        player.numHeroes = 1;
        player.heroes[0] = id;
        traveler->playerOwner = data.player;
        scenario.convert_placeholders();
        return;
    }
    if (!state.find_hero(id)) {
        check(false, "Tarnum must have survived in the previous pool");
        return;
    }
    player.numHeroes = 0;
    NewfullMap& world = gpGame->worldMap;
    CObjectType shape;
    shape.Type = HERO_PLACEHOLDER;
    shape.Extra = 0;
    shape.Width = shape.Height = 1;
    shape.IsUnderlay = false;
    shape.m_mapTypeId = short(world.ObjectTypes.size());
    shape.TriggerMask.set(CObjectType::_getBitPos(0, 0));
    CObject object(10, 10, 0, static_cast<unsigned short>(world.ObjectTypes.size()), 0);
    t_hero_placeholder placeholder = { &object, static_cast<signed char>(data.player), id, 0 };
    world.ObjectTypes.push_back(shape);
    world.m_heroPlaceholders.push_back(placeholder);
    const bool crowded = Era::plugins() && index == 1 && state.CampaignFilename == chapters[0].file;
    if (crowded) {
        player.numHeroes = kMaxHeroesPerPlayer;
        const THeroID recruit = player.recruits[0];
        Headless::expectedReport = "Player 6 cannot start with more than 8 active heroes";
        check(!scenario.convert_placeholders() && Headless::expectedReport.empty() &&
              state.assigned_carryover.empty() && player.numHeroes == kMaxHeroesPerPlayer &&
              player.recruits[0] == recruit,
              "a full roster cannot consume Tarnum or overwrite a tavern slot");
        Headless::expectedReport = "";
        --player.numHeroes;
    }
    const int slot = player.numHeroes;
    check(scenario.convert_placeholders() && state.get_scenario().m_index == 0 &&
          state.assigned_carryover.size() == 1 && state.assigned_carryover[0] == id &&
          player.numHeroes == slot + 1 && player.heroes[slot] == id &&
          traveler->playerOwner == data.player && world.cell(10, 10, 0)->type == HERO &&
          world.cell(10, 10, 0)->GetHeroId() == id &&
          Era::read(Era::PrimaryCredit, id) == index,
          "the named placeholder receives Tarnum and his credit from the previous victory");
    if (crowded) {
        // Continue the remaining maps with the usual one-hero party.
        player.heroes[slot] = eHeroNone;
        player.heroes[0] = id;
        player.numHeroes = 1;
    }
    traveler->restore_cell();
    world.m_heroPlaceholders.clear();
    world.ObjectTypes.pop_back();
}

// Use a different experience balance on every map. A stale copy from
// the first win would otherwise pass on subsequent maps.
static void checkHeroState(THeroID id, int index)
{
    if (index) {
        check(Era::read(Era::ScholarPool, id) == 25 * index &&
              Era::careerValue(id, eSecSkillOffense) == 1 &&
              Era::careerValue(id, eSecSkillMysticism) == 2 &&
              !Era::careerValue(id, Era::ChosenPath) &&
              !Era::careerValue(id, Era::SpellProgress + eSpellIceRay) &&
              !Era::careerValue(id, Era::SpellUpgrade + eSpellIceRay),
              "the Scholar balance and both extra skill ranks survive, class and spell training reset");
    }
    Era::store(Era::ScholarPool, id, 25 * (index + 1));
    Era::setCareerValue(id, eSecSkillOffense, 1);
    Era::setCareerValue(id, eSecSkillMysticism, 2);
    Era::setCareerValue(id, Era::ChosenPath, 2);
    Era::setCareerValue(id, Era::SpellProgress + eSpellIceRay, 4);
    Era::setCareerValue(id, Era::SpellUpgrade + eSpellIceRay, 1);

    if (Era::running() && Era::unitAvailable(eCreatureCommanderAttacker)) {
        Era::Commander officer = {0};
        const bool active = Era::commanderState(gpGame->GetHero(id), officer) && officer.status == 1;
        check(active && (!index || (officer.experience == 100 * index &&
              officer.equipment[0] == eArtifactAxeOfSmashing)),
              "Tarnum's Commander retains experience and equipment across maps and saves");
        if (active) {
            officer.experience = 100 * (index + 1);
            officer.equipment[0] = eArtifactAxeOfSmashing;
            Era::saveCommander(id, officer);
        }
    }
}

// The campaign and WoG records have separate readers. Check both at
// the first transition and at the final Sword of Frost restart.
static void checkProgress(t_campaign_header& chapter, const Chapter& data)
{
    t_campaign_state& state = gpGame->sCampaign;
    const THeroID tarnum = THeroID(data.hero);
    selectPlayer(data.player);
    playerData& player = gpGame->player[data.player];
    gpGame->sSetup.difficulty = 1;
    for (int i = 0; i < data.count; ++i) {
        bool available[8];
        chapter.compute_scenario_flags(available);
        state.set_scenario(i);
        char message[128];
        sprintf(message, "%s unlocks scenario %d", data.file, i + 1);
        check(available[i] && !state.get_scenario().m_completed && !state.campaign_won(), message);
        t_scenario* map = chapter.get_scenario(i);
        const int choice = map->get_bonus_count() ? 0 : -1;
        state.start_scenario(choice);
        check(chapter.openForProgress(state, true) && chapter.get_starting_position(i, choice) == data.player &&
              giCurPlayer == data.player && gpCurPlayer == &player &&
              Era::beginScenario(false),
              "the briefing and restart give Tarnum to this chapter's player");
        placeTarnum(*map, data, i);
        if (!map->get_bonus_count())
            checkNoBonus(chapter, *map, tarnum);
        checkHeroState(tarnum, i);
        Era::store(Era::PrimaryCredit, tarnum, i + 1);
        Era::store(Era::Mithril, data.player, 29);
        state.set_won(chapter);
        if (!i) {
            {
                TGzFile save("chapter.gz", "wb6");
                state.write(&save);
                check(Era::saveState(&save), "save victory and crossover balances");
            }
            Era::clearState();
            {
                TGzFile save("chapter.gz", "rb");
                check(state.read(&save, SAVE_FORMAT_WIDE_POOLS) && Era::loadState(&save) &&
                      state.get_file_name() == data.file &&
                      state.get_scenario_id() == 0, "restore the first campaign win");
            }
            DeleteFileA("chapter.gz");
            if (state.CampaignFilename == chapters[0].file)
                checkSavedPools(state);
        }
        sprintf(message, "%s scores scenario %d once", data.file, i + 1);
        state.set_won(chapter);
        check(state.get_last_hero_pool_id() == 0 && state.get_pool_scenario(0) == i &&
              state.get_scenario().m_completeOrder == i + 1 &&
              state.campaign_won() == (i + 1 == data.count), message);

        bool wanted[kNumHeroes];
        chapter.get_reserved_heroes(wanted);
        Era::endScenario();
        sprintf(message, "%s reservations and cleared balances after map %d", data.file, i + 1);
        const bool returning = i + 1 < data.count;
        check(Era::read(Era::Mithril, data.player) == 0 && wanted[tarnum] == returning &&
              (state.find_hero(tarnum) != NULL) == returning &&
              Era::read(Era::PrimaryCredit, tarnum) == 0, message);
    }
    player.numHeroes = 0;
    Era::clearState();
}

static void checkStartingHeroes()
{
    game& g = *gpGame;
    playerData& player = g.player[0];
    const int count = player.numHeroes;
    player.numHeroes = kMaxHeroesPerPlayer;
    check(Era::checkStartingHeroSlot(0) && Era::checkStartingHeroPool(0, 0),
          "the campaign placement checks are inactive without a loaded profile");
    if (!Era::beginScenario(false)) {
        check(false, "load the campaign placement rules");
        player.numHeroes = count;
        return;
    }
    HeroExtra& first = g.heroExtraPool[0];
    const HeroExtra previous = first;
    const signed char allocation = g.heroAllocInfo[0];
    first.id = eHeroGier;
    first.Owner = 0;
    first.location = type_point(2, 2, 0);
    g.heroAllocInfo[0] = hero::HERO_AVAILABILITY_FREE;
    const char* full = "Player 1 cannot start with more than 8 active heroes";
    Headless::expectedReport = full;
    check(!g.ProcessOnMapHeroes() && Headless::expectedReport.empty() &&
          player.numHeroes == kMaxHeroesPerPlayer, "a ninth hero on the map stops placement");
    first = previous;
    unsigned char& generate = g.sMapHeader.PlayerSlotAttributes[0].GenerateHero;
    const unsigned char old = generate;
    generate = 1;
    Headless::expectedReport = full;
    check(!g.CreateTownHeroes(NULL) && Headless::expectedReport.empty() &&
          player.numHeroes == kMaxHeroesPerPlayer, "a ninth town hero stops placement");
    generate = old;
    const int version = g.sMapHeader.iVersion;
    gbInCampaign = false;
    g.sMapHeader.iVersion = MAP_FORMAT_WAKE_OF_GODS;
    Headless::expectedReport = full;
    check(!Era::checkStartingHeroSlot(0) && Headless::expectedReport.empty(),
          "a WoG scenario outside a campaign uses the same fixed roster");
    g.sMapHeader.iVersion = version;
    gbInCampaign = true;
    player.numHeroes = 0;
    bool available[kNumHeroes];
    for (int i = 0; i < kNumHeroes; ++i) {
        available[i] = g.m_heroPoolMap[i][0];
        g.m_heroPoolMap[i][0] = false;
    }
    t_scenario scenario;
    t_hero_placeholder byRank = { NULL, 0, eHeroNone, 1 };
    Headless::expectedReport = "No starting hero is available for player 1";
    check(!scenario.placeStartingHero(&byRank) && Headless::expectedReport.empty() && !player.numHeroes,
          "an empty hero pool stops a generated campaign start before making a random choice");
    Headless::expectedReport = "";
    g.m_heroPoolMap[0][0] = true;
    check(g.GetStartingHeroId(eTownCastle, 0, 0) == eHeroGier, "a single eligible hero can still start");
    for (int j = 0; j < kNumHeroes; ++j)
        g.m_heroPoolMap[j][0] = available[j];
    g.heroAllocInfo[0] = allocation;
    player.numHeroes = count;
    Era::endScenario();
}

static void checkEnemyTeam(bool scripted)
{
    game& g = *gpGame;
    NewSMapHeader& map = g.sMapHeader;
    VictoryConditionStruct& win = map.m_victoryCondition;
    VictoryConditionStruct previous = win;
    LossConditionStruct loss = map.m_lossCondition;
    map.m_lossCondition.Type = eLCNone;
    const int first = map.teamInfo[0], second = map.teamInfo[1];
    bool human[kNumPlayers];
    int i;
    for (i = 0; i < kNumPlayers; ++i) {
        human[i] = g.player[i].isHuman;
        g.player[i].isHuman = i == 0;
    }
    hero* target = g.GetHero(THeroID(0));
    const int owner = target->playerOwner;
    const int x = target->mapX, y = target->mapY, z = target->mapZ;
    target->mapX = 12;
    target->mapY = 8;
    target->mapZ = 0;
    target->playerOwner = 1;
    map.teamInfo[0] = 1;
    map.teamInfo[1] = 0;
    const type_point at = target->get_location();
    win.HeroX = at.x;
    win.HeroY = at.y;
    win.HeroZ = at.z;
    win.Type = eVCDefeatHero;
    g.ValidateVictoryLossConditions(true);
    check(win.AllowNormalVictory && (scripted ? win.Type == eVCDefeatHero && win.HeroID == THeroID(0) :
                                      win.Type == eVCNone && win.HeroID == eHeroNone),
          scripted ? "A rival on team zero remains an ERA victory target" :
                     "With no ERA runtime Complete retains its owner-number test");
    win.Type = eVCDefeatHero;
    map.teamInfo[1] = 1;
    g.ValidateVictoryLossConditions(true);
    check(win.Type == eVCNone && win.HeroID == eHeroNone, "A teammate cannot be a defeat-hero objective");
    target->playerOwner = NO_PLAYER;
    win.Type = eVCDefeatHero;
    g.ValidateVictoryLossConditions(true);
    check(win.Type == eVCDefeatHero && win.HeroID == THeroID(0), "Neutral heroes have no allied team");
    target->playerOwner = owner;
    target->mapX = x;
    target->mapY = y;
    target->mapZ = z;
    for (i = 0; i < kNumPlayers; ++i)
        g.player[i].isHuman = human[i];
    map.teamInfo[0] = first;
    map.teamInfo[1] = second;
    win = previous;
    map.m_lossCondition = loss;
}

static void checkArtifacts()
{
    t_scenario scenario;
    scenario.m_retainArtifacts = false;
    scenario.m_crossoverArtifacts.set(eArtifactCentaursAxe);
    hero source, next;
    source.initialize(eHeroRion);
    next.initialize(eHeroCuthbert);
    source.setPlace(eArtifactSlotLeftHand, eArtifactCrimsonShieldOfRetribution);
    source.add_to_backpack(eArtifactAxeOfSmashing);
    source.add_to_backpack(eArtifactMysticOrbOfMana);
    source.add_to_backpack(eArtifactCentaursAxe);
    source.add_to_backpack(eArtifactDragonheart);
    scenario.copyCrossoverArtifacts(source, next);
    check(next.get_artifact(eArtifactSlotLeftHand).type == eArtifactNone &&
          next.get_number_in_backpack(true) == 1 && next.get_backpack(0).type == eArtifactCentaursAxe,
          "only a flagged ordinary item crosses without WoG");
    checkEnemyTeam(false);
    check(Era::beginScenario(false), "open the WoG campaign rules");
    checkEnemyTeam(true);
    type_artifact scroll(eArtifactSpellScroll);
    scroll.spell = eSpellFlight;
    source.add_to_backpack(scroll);
    scenario.m_crossoverArtifacts.set(eArtifactSpellScroll);
    next.initialize(eHeroCuthbert);
    scenario.copyCrossoverArtifacts(source, next);
    check(next.get_artifact(eArtifactSlotLeftHand).type == eArtifactNone &&
          next.get_number_in_backpack(true) == 2 && next.get_backpack(0).type == eArtifactCentaursAxe &&
          next.get_backpack(1).type == eArtifactSpellScroll && next.get_backpack(1).spell == eSpellFlight,
          "The same artifact selection filters equipment and backpack items and preserves a selected scroll");
    scenario.m_retainArtifacts = true;
    scenario.copyCrossoverArtifacts(source, next);
    check(next.get_artifact(eArtifactSlotLeftHand).type == eArtifactCrimsonShieldOfRetribution &&
          next.get_number_in_backpack(true) == 5 && next.get_backpack(0).type == eArtifactAxeOfSmashing &&
          next.get_backpack(3).type == eArtifactDragonheart && next.get_backpack(4).spell == eSpellFlight,
          "Retaining the full inventory carries WoG items in their original positions");
    Era::endScenario();
}

// HC1's second map reserves one hero at byte 447 of its decompressed
// header. Replay the header with just the hero ID changed.
static void checkPlaceholder(t_campaign_header& chapter)
{
    char bytes[1024];
    chapter.m_stream->pubseekoff(chapter.get_scenario(1)->m_offset, std::ios::beg, std::ios::in);
    TGzInflateBuf member(chapter.m_stream, true);
    if (member.sgetn(bytes, sizeof(bytes)) != sizeof(bytes) || bytes[447] != chapters[0].hero) {
        check(false, "read the named hero from WastelandB.h3m");
        return;
    }
    const char* path = "placeholder.gz";
    for (int pass = 0; pass < 2; ++pass) {
        bytes[447] = static_cast<char>(pass ? kNumHeroes : chapters[0].hero);
        {
            TGzFile file(path, "wb6");
            file.write(bytes, sizeof(bytes));
        }
        TGzFile file(path, "rb");
        NewSMapHeader map;
        int result = map.Read(&file, 1);
        if (!pass)
            check(result == 0 && map.m_placeholders.size() == 1 && map.m_placeholders[0] == chapters[0].hero,
                  "read Tarnum from the saved copy of the map header");
        else
            check(result < 0 && map.m_placeholders.empty(),
                  "reject an invalid returning hero before the campaign can reserve it");
    }
    DeleteFileA(path);
}

static void checkChapter(int index)
{
    const char* file = chapters[index].file;
    t_campaign_header chapter(file);
    const int count = chapters[index].count;
    const bool ready = chapter.open() && chapter.get_region_count() == count &&
                       chapter.get_valid_scenario_count() == count;
    check(ready, file);
    if (!ready)
        return;
    char prefix[32];
    sprintf(prefix, "(HC Chapter %d) ", index + 1);
    check(chapter.get_name().find(prefix) == 0, "custom campaign menu uses the Chapter title");
    for (int i = 0; i < count; ++i) {
        NewSMapHeader map;
        char message[100];
        sprintf(message, "briefing reads %s, scenario %d", file, i + 1);
        const bool secondHero = index == 3 && i == 2;
        const int bonuses = index == 7 && i == 7 ? 0 : 2;
        check(chapter.get_map_header(i, map) && map.iVersion == 28 && !map.Name.empty()
              && chapter.get_scenario(i)->get_bonus_count() == bonuses
              && map.m_placeholders.size() == (!i ? 0 : secondHero ? 2 : 1)
              && (!i || map.m_placeholders.back() == chapters[index].hero)
              && (!secondHero || map.m_placeholders[0] == 18)
              && map.PlayerSlotAttributes[chapters[index].player].CanBeHuman
              && (map.Size == 36 || map.Size == 72 || map.Size == 108), message);
    }
    if (!index)
        checkPlaceholder(chapter);
    if (index == 1 && Era::unitAvailable(eCreatureDracolich)) {
        // The Conquest chapters have different artifact masks and no entries for WoG creatures.
        gpGame->sCampaign.CampaignFilename = file;
        gpGame->sCampaign.set_scenario(1);
        check(Era::beginScenario(false), "open the second Chronicle for transfer");
        armyGroup army, next;
        army.Initialize();
        army.Add(eCreatureHellSteed, 2, 0);
        army.Add(eCreatureDracolich, 3, 1);
        chapter.get_scenario(1)->copyCrossoverArmy(army, next);
        check(next.get_creature_total() == 0, "HC2.2 cannot select Dracoliches via artifact bit 36");
        chapter.get_scenario(2)->copyCrossoverArmy(army, next);
        check(next.get_creature_total() == 0, "HC2.3 cannot select Hell Steeds via artifact bit 35");
        Era::endScenario();
    }
    gpGame->sCampaign.selectCampaign(CAMPAIGN_CUSTOM, file);
    check(gpGame->sCampaign.get_file_name() == file &&
          gpGame->sCampaign.m_mapScores.size() == count,
          "the campaign keeps its filename and a score for every scenario");
    if (gpGame->sCampaign.m_mapScores.size() == count)
        checkProgress(chapter, chapters[index]);
}

// A chapter can give a named hero to a different seat. The profile of
// each start selects which of the saved records is active on that map.
static void checkNewOwner(const char* config)
{
    game& g = *gpGame;
    const THeroID id = THeroID(0);
    hero& current = *g.GetHero(id);
    const hero old = current;
    const int next = 5;
    selectPlayer(0);
    g.playerDead[next] = false;
    g.sCampaign.CampaignFilename = "Crossing.h3c";
    g.sCampaign.set_scenario(0);
    check(Era::replaceFile(config, "es_custom_primary\nes_experience_exchange\n") &&
          Era::beginScenario(false), "open a campaign with two kinds of unspent credit");
    current.initialize(id);
    current.playerOwner = 0;
    current.heroArmy.Initialize();
    current.heroArmy.Add(eCreaturePikeman,3,0);
    check(current.equip_artifact(eArtifactBallista,eArtifactSlotWarMachine1),
          "equip one Ballista before either war machine rule is active");
    hero source = current;
    Era::store(Era::PrimaryCredit,id,125);
    Era::store(Era::ScholarPool,id,517);
    Era::carryHero(source);
    Era::endScenario();
    Era::transferHero(source,current,next);
    check(!Era::read(Era::PrimaryCredit,id) && !Era::read(Era::ScholarPool,id),
          "no runtime can activate a hero record between chapters");

    check(Era::replaceFile(config, "# empty profile\n") && Era::beginScenario(false) &&
          Era::running(), "open the next map with just the built-in rules");
    Era::transferHero(source,current,0);
    Era::carryHero(current);
    check(!Era::read(Era::PrimaryCredit,id) && !Era::read(Era::ScholarPool,id) &&
          Era::read(Era::CarriedCredit,id) == 125 && Era::read(Era::CarriedScholar,id) == 517,
          "dormant rules neither activate nor erase the old campaign balances at victory");
    {
        TGzFile save("dormant-chapter.gz", "wb6");
        check(Era::saveState(&save), "save the disabled chapter before assigning the next owner");
    }
    {
        TGzFile save("dormant-chapter.gz", "rb");
        check(Era::beginScenario(true) && !Era::read(Era::CarriedCredit,id) &&
              Era::loadState(&save) && Era::read(Era::CarriedCredit,id) == 125 &&
              Era::read(Era::CarriedScholar,id) == 517 && Era::read(Era::CarriedMachine,6*kNumHeroes+id) == 1 &&
              !Era::read(Era::PrimaryCredit,id) && !Era::read(Era::ScholarPool,id),
              "reload restores dormant balances and the equipment format without granting them to the hero");
    }
    DeleteFileA("dormant-chapter.gz");

    const char* upgraded = "es_custom_primary\nwog_war_machines_1\nwog_war_machines_3\n";
    check(Era::replaceFile(config, upgraded) && Era::beginScenario(false),
          "activate primary credits and machine upgrades for the next arrival");
    current.initialize(id);
    hero detached = current;
    Era::transferHero(source,detached,next);
    Era::transferHero(source,current,NO_PLAYER);
    Era::transferHero(source,*g.GetHero(eHeroRion),next);
    check(!Era::read(Era::PrimaryCredit,id) && !Era::read(Era::PrimaryCredit,eHeroRion),
          "a detached recipient, an unassigned seat and another hero cannot claim the credit");

    // Exercise the real slot handoff, before the recipient has an owner.
    t_scenario map;
    map.m_retainXp = map.m_retainPskills = map.m_retainSskills = false;
    map.m_retainSpellbook = map.m_retainArtifacts = false;
    map.m_crossoverCreatures.set(eCreaturePikeman);
    map.m_crossoverArtifacts.set(eArtifactBallista);
    const int type = g.worldMap.ObjectTypes.size();
    g.worldMap.ObjectTypes.push_back(Maps::triggerShape(HERO_PLACEHOLDER,0,1));
    CObject object(10,10,0,type,0);
    t_hero_placeholder place = { &object, next, id, 0 };
    const int before = g.sCampaign.assigned_carryover.size();
    const int allocation = g.heroAllocInfo[id];
    const bool permitted = g.m_heroPoolMap[id][next];
    playerData& p = g.player[next];
    const int count = p.numHeroes;
    const THeroID first = p.heroes[0];
    p.numHeroes = 0;
    check(map.initializeCrossoverHero(&place,&source) && p.numHeroes == 1 && p.heroes[0] == id &&
          current.playerOwner == next && !p.IsHuman() && Era::read(Era::PrimaryCredit,id) == 125 &&
          !Era::read(Era::ScholarPool,id),
          "the computer inherits hero zero and the enabled balance at the chosen destination");
    check(Era::machineAmount(&current,0) == 1 && !Era::read(Era::MachineLevel,0),
          "enabling machine rules does not reinterpret a worn Ballista as an upgrade");
    current.restore_cell();
    g.worldMap.ObjectTypes.pop_back();
    p.numHeroes = count;
    p.heroes[0] = first;
    g.heroAllocInfo[id] = allocation;
    g.m_heroPoolMap[id][next] = permitted;
    g.sCampaign.assigned_carryover.resize(before);

    Era::store(Era::PrimaryCredit,id,32);
    Era::store(Era::MachineLevel,0,3);
    Era::store(Era::MachineStockpile,0,2);
    Era::carryHero(current);
    source = current;
    check(Era::replaceFile(config, "es_experience_exchange\n") && Era::beginScenario(false),
          "select only experience exchange on the following map");
    current.initialize(id);
    Era::transferHero(source,current,0);
    check(Era::read(Era::ScholarPool,id) == 517 && !Era::read(Era::PrimaryCredit,id) &&
          Era::read(Era::CarriedCredit,id) == 32,
          "the returning human regains the old Scholar pool and leaves the AI's new balance dormant");
    current.playerOwner = 0;
    Era::carryHero(current);
    source = current;
    check(Era::replaceFile(config, upgraded) && Era::beginScenario(false),
          "resume machine upgrades after a chapter without the Ballista");
    current.initialize(id);
    current.playerOwner = 0;
    Era::transferMachines(source,current,7);
    check(Era::read(Era::MachineLevel,0) == 3 && !Era::read(Era::MachineStockpile,0),
          "the dormant upgrade belongs to the hero while spare machines stay with the old equipment");
    current = old;
    Era::endScenario();
    Era::clearState();
}

static bool dwellingVictory()
{
    VictoryConditionStruct win;
    win.Type = eVCFlagAllCreatureGenerators;
    win.AppliesToComputer = false;
    return win.CheckForFlaggedGeneratorWin() && win.GameWon && win.playerWinner == giCurPlayer;
}

static void checkCampaignGoal(const char* config)
{
    game& g = *gpGame;
    selectPlayer(0);
    g.sCampaign.iCurrentCampaign = CAMPAIGN_GOOD1;
    g.sCampaign.CampaignFilename = "Maps\\Good1.h3c";
    g.sCampaign.set_scenario(2);
    // The scenario selector may still remember a generated map directory.
    char directory[sizeof(g.sSetup.m_path)];
    memcpy(directory, g.sSetup.m_path, sizeof(directory));
    strcpy(g.sSetup.m_path, "random_maps");
    const int limit = g.sMapHeader.m_maxHeroLevel;
    g.sMapHeader.m_maxHeroLevel = 8;
    check(Era::replaceFile(config, "gem_fixes\n") && Era::beginScenario(false) &&
          Era::levelCap() == 8 && Era::omensReplaced(),
          "Griffin Cliff keeps its level cap and activates GEM on a stale random map path");

    std::vector<generator> sites;
    sites.swap(g.generatorPool);
    const char first = g.sMapHeader.teamInfo[0], second = g.sMapHeader.teamInfo[1];
    g.sMapHeader.teamInfo[0] = g.sMapHeader.teamInfo[1] = 0;
    g.playerDead[1] = false;
    check(!dwellingVictory(), "an empty map has no Griffin Towers to claim");
    generator tower;
    tower.genClass = CREATURE_GENERATOR_1;
    tower.genType = 24;
    tower.type[0] = eCreatureLightCrossbowman;
    g.generatorPool.push_back(tower);
    check(!dwellingVictory(), "the wrong dwelling subtype cannot satisfy Griffin Cliff");
    tower.genType = 25;
    tower.type[0] = eCreatureGriffin;
    g.generatorPool.push_back(tower);
    g.generatorPool[1].set_owner(1);
    check(!dwellingVictory(), "an allied Griffin Tower does not count towards personal ownership");
    g.generatorPool[1].set_owner(0);
    check(dwellingVictory(), "the player's Griffin Tower suffices despite an unrelated neutral dwelling");
    check(Era::beginScenario(true) && dwellingVictory() && Era::levelCap() == 8,
          "reload reapplies the Griffin Cliff objective and keeps the campaign level cap");

    g.sCampaign.set_scenario(1);
    check(Era::beginScenario(false) && !dwellingVictory(), "the preceding map requires all dwellings");
    g.generatorPool[0].set_owner(1);
    check(dwellingVictory(), "an ally can claim the last dwelling under ordinary team rules");
    g.sCampaign.set_scenario(2);
    g.generatorPool[1].set_owner(1);
    check(Era::replaceFile(config, "# no campaign rules\n") && Era::beginScenario(false) &&
          dwellingVictory() && !Era::omensReplaced(), "without GEM the same map keeps ordinary team rules");
    gbInCampaign = false;
    check(Era::replaceFile(config, "gem_fixes\n") && Era::beginScenario(false) &&
          dwellingVictory() && Era::levelCap() == 74,
          "a generated map ignores the old campaign identity and uses GEM's random map cap");
    gbInCampaign = true;
    g.sMapHeader.m_maxHeroLevel = limit;
    memcpy(g.sSetup.m_path, directory, sizeof(directory));
    sites.swap(g.generatorPool);
    g.sMapHeader.teamInfo[0] = first;
    g.sMapHeader.teamInfo[1] = second;
    g.playerDead[1] = true;
    Era::endScenario();
    Era::clearState();
}

static void checkPortraits(int index)
{
    const THeroTraits& traits = akHeroTraits[chapters[index].hero];
    const std::string originalSmall(traits.m_small_portrait_name);
    const std::string originalLarge(traits.m_large_portrait_name);
    const char letter = chapters[index].portrait;
    char smallName[16], largeName[16];
    sprintf(smallName, "Tarnum%cS.pcx", letter);
    sprintf(largeName, "Tarnum%cL.pcx", letter);

    gpGame->sCampaign.CampaignFilename = chapters[index].file;
    gpGame->sCampaign.set_scenario(0);
    check(Era::beginScenario(false) && !strcmp(traits.m_small_portrait_name, smallName)
          && !strcmp(traits.m_large_portrait_name, largeName), "first scenario uses Tarnum portraits");
    gpGame->sCampaign.set_scenario(chapters[index].count - 1);
    check(Era::beginScenario(true) && !strcmp(traits.m_small_portrait_name, smallName)
          && !strcmp(traits.m_large_portrait_name, largeName), "restoring the final scenario keeps Tarnum");
    Era::endScenario();
    check(originalSmall == traits.m_small_portrait_name && originalLarge == traits.m_large_portrait_name,
          "leaving a Chronicle restores both portraits");
}

static void run()
{
    Era::endScenario();
    std::vector<std::string> names;
    t_campaign_header::list_files(names);
    const char* root = ResourceManager::ExpansionDirectory();
    const std::string released = std::string(root ? root : ".") + "\\Mods\\WoG\\Maps\\";
    const bool campaigns = GetFileAttributesA(released.c_str()) != DWORD(-1);
    const bool portraits = modFile("WoG", "campaigns_data.pac");
    if (getenv("H3ERA_TEST_CHRONICLES")) {
        check(campaigns, "the release includes the Chronicles maps");
        check(portraits, "the release includes the campaigns and portraits archive");
    }
    check(readLegacySave(CAMPAIGN_GOOD1, 3, false), "read a pre-28 campaign record");
    check(!readLegacySave(CAMPAIGN_GOOD1, 3, true), "reject a truncated fixed campaign record");
    check(!readLegacySave(CAMPAIGN_AB, 3, false), "reject a campaign outside the legacy pool table");
    check(!readLegacySave(CAMPAIGN_GOOD1, 5, false), "reject a map count outside the legacy pool table");
    DeleteFileA("legacy-chapter.gz");
    if (campaigns)
        checkLocalCopy(released);
    else
        printf("Chronicles maps absent, skipping eight campaign files\n");
    if (portraits)
        checkArchive();
    else
        printf("campaigns_data.pac absent, skipping archived campaigns and Tarnum portraits\n");
    const std::string config(Era::profileConfig());
    std::string rules = "wog_commanders\nes_experience_exchange\nes_custom_primary\nadvanced_classes 0\n";
    if (portraits)
        rules += "chronicles\n";
    check(Era::replaceFile(config.c_str(), rules.c_str()), "enable the rules whose hero records cross maps");
    gbInCampaign = true;
    checkStartingHeroes();
    checkArtifacts();
    for (int i = 0; i < 8; ++i) {
        if (campaigns) {
            check(occurrences(names, chapters[i].file) == 1, "Chronicle in the custom campaign menu");
            checkChapter(i);
        }
        if (portraits)
            checkPortraits(i);
    }
    checkNewOwner(config.c_str());
    checkCampaignGoal(config.c_str());
    // testProfile gave this group a private profile directory. A bad
    // edit after the menu preflight must fail at the next scenario.
    Headless::expectedReport = "Invalid list of scripts in " + config;
    if (campaigns) {
        const Chapter& first = chapters[0];
        selectPlayer(first.player);
        gpGame->sCampaign.selectCampaign(CAMPAIGN_CUSTOM, first.file);
        t_campaign_header campaign(first.file);
        check(Era::replaceFile(config.c_str(), "chronicles 1 extra\n") &&
              campaign.openForProgress(gpGame->sCampaign) &&
              !campaign.start_scenario(0, 0) && !gbInNewGameSetup && !Era::running(),
              "a failed rule change at Begin returns from the real campaign start");
    } else {
        check(Era::replaceFile(config.c_str(), "chronicles 1 extra\n") &&
              !Era::beginScenario(false) && !Era::running(),
              "a malformed campaign profile fails before the next map");
    }
    check(Headless::expectedReport.empty(), "the error names the invalid campaign profile");
    Headless::expectedReport = "";
    check(Era::replaceFile(config.c_str(), "chronicles\n") &&
          Era::beginScenario(false) && Era::running(),
          "a repaired campaign profile starts on the next attempt");
    Era::endScenario();
    gbInCampaign = false;
}

} // namespace ChronicleChecks
