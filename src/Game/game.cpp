#include "era.h"
#include "era_hooks.h"
#include "era_rules.h"
#include "era_bank_rewards.h"
#include "era_dwelling_types.h"
#include "era_town_looks.h"
#include "era_troop_view.h"
#include "era_enhancement.h"
#include "era_beasts.h"
#include "era_before_battle.h"
#include "era_dwellings.h"
#include "era_emissary.h"
#include "era_career.h"
#include "era_repairs.h"
#include "era_town_menu.h"
#include "era_mixed.h"
#include "era_options.h"
#include "era_skills.h"
#include "era_balance.h"
#include "era_mithril.h"
#include "era_profile.h"
#include "era_choice.h"
#include "era_gear.h"
#include "era_calendar.h"
#include "era_cells.h"
#include "era_input.h"
#include "era_sites.h"
#include "era_factions.h"
#include "era_maps.h"
#include "era_map_selection.h"
#include "terrain.h"
#include "prefs.h"
#include "text.h"
#include "bitset_iterator.h"
#include "map_io.h"
#include "language.h"
#include "owntext.h"
#include <algorithm>
#include <ctype.h>
#include <functional>
#include <limits.h>
#include <math.h>
#include <memory>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "gamecontext.h"
#include "includes.h"
#include "mapcell.h"
#include "hero.h"
#include "town.h"
#include "victorylossconditions.h"
#include "customcampaign.h"
#include "difficulty.h"
#include "game.h"
#include "gamefolders.h"
#include "hdoptions.h"
#include "hdscenario.h"

#include "adventuremapwindow.h"
#include "advmgr.h"
#include "advmgr_objects.h"
#include "bitmap816.h"
#include "creature_bank.h"
#include "creaturetype.h"
#include "cursor.h"
#include "diff.h"
#include "events.h"
#include "exec.h"
#include "findpath.h"
#include "global.h"
#include "herospec.h"
#include "initialize.h"
#include "inputmgr.h"
#include "kb.h"
#include "kbwin.h"
#include "mirroredmap.h"
#include "misc.h"
#include "mousemgr.h"
#include "netgame.h"
#include "puzzlewindow.h"
#include "quest.h"
#include "recruit.h"
#include "remote.h"
#include "netmsg.h"
#include "resourcedisplay.h"
#include "charset.h"
#include "resourcemanager.h"
#include "rmg_request.h"
#include "savegame.h"
#include "soundmgr.h"
#include "spellbookwindow.h"
#include "text_compare.h"
#include "timer.h"
#include "townmgr.h"
#include "townmgr_globals.h"
#include "viewarmywindow.h"
#include "winfile.h"
#include "winmgr.h"
#include "Platform/File.h"
#include "Platform/Notice.h"
#include "Platform/Folder.h"
#include "Platform/OpenFile.h"
#include "screengeometry.h"

const char* gResourceSpriteFilenames[NUM_RESOURCES] = { "avtwood0.def", "avtmerc0.def", "avtore0.def", "avtsulf0.def", "avtcrys0.def", "avtgems0.def", "avtgold0.def" };
const char* gArtifactSpritePrefix = "ava%04d.def";

// Only gbGameOver has known readers in the game.
class Buffer;
char bMapInitialized = 0;
Buffer* saveBuffer = NULL;
i32 gbGameOver = 0;
Buffer* saveBuffer2;

// The tavern's 256 rumour pointers refer into this resource.
const TTextResource* RandomTavernText;

const i32 g_campaignVictoryOverrideDays = 112;

static const char gcGamePath[] = ".\\GAMES\\";

bool DeterministicSaves()
{
    return gHDOptions.active && gHDOptions.hdPlus;
}

void ClearUnusedBits(type_point& point)
{
    if (!DeterministicSaves())
        return;
    point.m_unusedX = 0;
    point.m_unusedZ = 0;
}

static void ClearUnusedBits(std::vector<type_point>& points)
{
    for (std::vector<type_point>::iterator point = points.begin();
         point != points.end(); ++point)
        ClearUnusedBits(*point);
}

// Zero a name buffer after its end, and its last byte.
static void ClearAfterName(char* name, size_t size)
{
    name[size - 1] = '\0';
    const size_t length = strlen(name);
    memset(name + length, 0, size - length);
}

// A saved game in GAMES or in a folder of it.
static std::string SavedGamePath(const char* folder, const char* fileName)
{
    std::string path(gcGamePath);
    if (folder && folder[0]) {
        path += folder;
        path += "\\";
    }
    return path + fileName;
}

// What Save and Load return when a read or a write failed.
const i32 g_savedGameError = -1;

// The chances in percent of a hero's second and third stack.
const i32 g_secondStackChance = 88;
const i32 g_thirdStackChance = 25;

// Calendar roll bounds and growth amounts used by PerWeek.
const i32 g_specialWeekRollMax = 4;
const i32 g_creatureWeekGrowthBonus = 5;
const i32 g_monthEffectNormal = 0;
const i32 g_monthEffectCreature = 1;
const i32 g_monthEffectPlague = 2;
const i32 g_monthRollMax = 10;
const i32 g_monthNormalRollMax = 5;
const i32 g_monthCreatureRollMax = 9;
const i32 g_monthMonsterSpawnRollMax = 200;
const i32 g_monthMonsterDispositionMax = 10;
const i32 g_rumourMapThreshold = 33;
const i32 g_rumourSpecialThreshold = 66;
const i32 g_neutralTownOpenReinforcementChance = 40;
const i32 g_neutralTownFortifiedReinforcementChance = 80;

const char* cRandomTavernText[RANDOM_TAVERN_RUMOUR_COUNT];

const i32 g_allRandomArtifactClasses = ArtifactClassTreasure
    | ArtifactClassMinor | ArtifactClassMajor | ArtifactClassRelic;

const i32 g_campaignPopulationEventDay = 36;

const i32 g_specialRumourLastCategory = 9;
const i32 g_specialRumourAttempts = 200;
const i32 g_specialRumourChance = 80;
const i32 g_specialRumourLocationChance = 50;

// The wheel pays less on the first week. Windmills use the same
// range on the first visit and after the weekly refill.
const i32 g_firstWeekWheelGold = 500;
const i32 g_weeklyWheelGold = 1000;
const i32 g_windmillMinAmount = 3;
const i32 g_windmillMaxAmount = 6;

// Random object settings used while starting a map.
const i32 g_defaultGrailRadius = 0x7f;
const i32 g_blackBoxRandomAny = 1;
const i32 g_blackBoxRandomTreasure = 2;
const i32 g_blackBoxRandomMinor = 3;
const i32 g_blackBoxRandomMajor = 4;
const i32 g_blackBoxRandomRelic = 5;
const i32 g_shrineLevelOne = 1;
const i32 g_shrineLevelTwo = 2;
const i32 g_shrineLevelThree = 3;
const u8 g_whirlpoolTriggerXOffset = 2;
const u8 g_whirlpoolTriggerYOffset = 1;

// Never called.
// The release build drops the trace calls. The debugger receives the
// formatted message and its newline separately.
void DebugOut(char* format, ...)
{
    va_list args;
    char buffer[4096];
    va_start(args, format);
    vsprintf(buffer, format, args);
    va_end(args);
    platform::debugOutput(buffer);
    platform::debugOutput("\n");
}

bool InitializeRandomTavernText()
{
    RandomTavernText = ResourceManager::GetText(
        "randtvrn.txt");
    if (RandomTavernText == NULL)
        return false;
    for (i32 x = 0; x < RANDOM_TAVERN_RUMOUR_COUNT; x++)
        cRandomTavernText[x] = RandomTavernText->GetText(x);
    return true;
}

// Start with the hero's normal traits and no map placement.
void HeroExtra::initialize(THeroID heroId)
{
    Owner = NO_PLAYER;
    id = heroId;
    m_mapIdentifier = 0;
    location = NO_MAP_LOCATION;
    PatrolRadius = MAP_HERO_NO_PATROL;
    bCustomName = false;
    m_customExperience = false;
    bCustomPortraitNumber = false;
    bCustomSecondarySkills = false;
    bCustomArmies = false;
    GroupFormation = 0;
    // Retail bug: the artifacts of an earlier map stay in this record. A map
    // with fewer backpack items, or without the fifth misc slot, replaces
    // only the first entries. The hero then starts with the old items as
    // well.
    bCustomArtifacts = false;
    m_hasCustomBiography = false;
    m_biography = MapText();
    m_sex = MAP_HERO_DEFAULT_SEX;
    m_customSpells = false;
    m_customPrimarySkills = false;
}

generator::generator()
    : genClass(-1), genType(-1), mapX(-1), mapY(-1), mapZ(-1),
      playerOwner(NO_PLAYER)
{
    // Redundant.
    // The initializer list already leaves the dwelling unowned.
    playerOwner = NO_PLAYER;
    town_id = NO_TOWN_ID;
    for (i16 i = 0; i < GENERATOR_CREATURE_SLOTS; i++) {
        type[i] = eCreatureNone;
        population[i] = 0;
    }
}

bool generator::load(TAbstractFile* infile)
{
    i32 i;

    if (infile->read(&playerOwner, sizeof(playerOwner)) !=
        sizeof(playerOwner))
        return false;
    if (infile->read(&genClass, sizeof(genClass)) != sizeof(genClass))
        return false;
    i8 subtype;
    if (infile->read(&subtype, sizeof(subtype)) != sizeof(subtype))
        return false;
    genType = subtype;

    // ERA_DwellingsExtender 0x10006E50 and 0x100070F0 also save four
    // full creature IDs by position. The unsigned bytes already preserve
    // all released IDs through Dracolich and the empty slot sentinel.
    for (i = 0; i < GENERATOR_CREATURE_SLOTS; i++) {
        type[i] = TCreatureType(read_uchar(infile));
        if (type[i] == CREATURE_ID_NONE_BYTE)
            type[i] = eCreatureNone;
    }

    if (infile->read(population, sizeof(population)) != sizeof(population))
        return false;
    if (infile->read(&mapX, sizeof(mapX)) != sizeof(mapX))
        return false;
    if (infile->read(&mapY, sizeof(mapY)) != sizeof(mapY))
        return false;
    if (infile->read(&mapZ, sizeof(mapZ)) != sizeof(mapZ))
        return false;
    if (guards.load(infile) == -1)
        return false;

    if (infile->read(&town_id, sizeof(town_id)) != sizeof(town_id))
        return false;
    // ERA_DwellingsExtender::SubtypeAtPosition (0x10006470) uses the
    // trigger square's 16-bit index. Load restores that layer before this
    // pool. A dwelling without a square still has its original low byte.
    if (Era::plugins() && (genClass == CREATURE_GENERATOR_1 || genClass == CREATURE_GENERATOR_4)) {
        genType = static_cast<u8>(subtype);
        if (mapX < MAP_WIDTH && mapY < MAP_HEIGHT && mapZ < gpGame->worldMap.GetNumLevels()) {
            const NewmapCell* trigger = gpGame->worldMap.cell(mapX, mapY, mapZ);
            // An occupying hero or boat changes the type and extra
            // information but leaves the dwelling's index in place.
            if (trigger && trigger->objectIndex >= 0)
                genType = trigger->objectIndex;
        }
    }
    return true;
}

bool generator::save(TAbstractFile* outfile)
{
    char char_buffer;
    i32 i;

    outfile->write(&playerOwner, sizeof(playerOwner));
    outfile->write(&genClass, sizeof(genClass));
    char_buffer = static_cast<char>(genType);
    outfile->write(&char_buffer, sizeof(char_buffer));

    for (i = 0; i < GENERATOR_CREATURE_SLOTS; i++) {
        char_buffer = type[i];
        outfile->write(&char_buffer, sizeof(char_buffer));
    }

    outfile->write(population, sizeof(population));
    outfile->write(&mapX, sizeof(mapX));
    outfile->write(&mapY, sizeof(mapY));
    outfile->write(&mapZ, sizeof(mapZ));
    guards.save(outfile);
    if (outfile->write(&town_id, sizeof(town_id)) != sizeof(town_id))
        return false;
    return true;
}

// Losing a dwelling removes its matching growth bonus from every town
// of that faction owned by the player.
void generator::remove_bonus()
{
    if (playerOwner < 0)
        return;

    playerData& player = gpGame->player[playerOwner];
    i32 i;
    town* this_town = NULL;
    TTownType alignment = gpGame->get_creature_alignment(type[0]);
    if (alignment == eTownNeutral)
        return;

    for (i = 0; i < player.numTowns; i++) {
        this_town = gpGame->GetTown(player.towns[i]);
        if (this_town->townType != alignment)
            continue;
        this_town->change_generator_bonus(type[0], -1);
    }
}

void generator::update_bonus()
{
    if (playerOwner < 0)
        return;

    playerData& player = gpGame->player[playerOwner];
    i32 i;
    town* this_town = NULL;
    TTownType alignment = gpGame->get_creature_alignment(type[0]);
    if (alignment == eTownNeutral)
        return;

    for (i = 0; i < player.numTowns; i++) {
        this_town = gpGame->GetTown(player.towns[i]);
        if (this_town->townType != alignment)
            continue;
        this_town->change_generator_bonus(type[0], 1);
    }
}

void generator::set_owner(i32 owner)
{
    if (owner == playerOwner)
        return;

    remove_bonus();
    playerOwner = owner;
    update_bonus();
}

void generator::Initialize(i32 new_owner)
{
    const TCreatureType* types;
    i32 count;

    for (i32 i = 0; i < GENERATOR_CREATURE_SLOTS; i++) {
        type[i] = eCreatureNone;
        population[i] = 0;
    }
    guards.Initialize();

    town_id = NO_TOWN_ID;
    playerOwner = NO_PLAYER;
    types = Era::dwellingCreatures(genClass, genType);
    if (!types)
        return;
    count = genClass == CREATURE_GENERATOR_1 ? 1 : GENERATOR_CREATURE_SLOTS;
    while (count--) {
        type[count] = types[count];
    }

    Grow(true);
    set_owner(new_owner);
}

void generator::Grow(bool addGuards)
{
    i32 i;
    u8 flaggable;
    const TCreatureTypeTraits* traits = &akCreatureTypeTraits[type[0]];

    // Creature levels start at zero. From tier five up, weekly growth
    // restores three weeks' worth of guards even with addGuards off.
    flaggable = true;
    guards.Initialize();
    for (i = 0; i < GENERATOR_CREATURE_SLOTS; i++) {
        if (type[i] != eCreatureNone) {
            population[i] = akCreatureTypeTraits[type[i]].growthRate;
            traits = &akCreatureTypeTraits[type[i]];
            if (traits->level >= 4 && (flaggable || addGuards))
                guards.Add(type[i], population[i] * 3);
        }
    }
}

// Give every day an equal share. Spread any remainder over consecutive
// days, starting one day later for each resource.
//
// A weekly bonus of 9 gives 1 per day plus two extra units.
//              Mon Tue Wed Thu Fri Sat Sun
// Wood          2   2   1   1   1   1   1
// Mercury       1   2   2   1   1   1   1
// Ore           1   1   2   2   1   1   1
// Gems          1   1   1   1   1   2   2
static i32 get_day_bonus(EGameResource resource, i32 week_bonus, i32 day)
{
    i32 result = week_bonus / DAYS_PER_WEEK;
    i32 remainder = week_bonus % DAYS_PER_WEEK;
    day = (day - resource + (DAYS_PER_WEEK - 1)) % DAYS_PER_WEEK;
    if (day < remainder)
        ++result;
    return result;
}

// Build today's production before applying difficulty and handicap.
// ComputeDailyGold handles gold mines separately.
void game::calculate_production()
{
    // A copy of gMineCharacteristics, which the AI's mine value and the
    // mine capture dialog read instead.
    static i32 mine_production[NUM_RESOURCES] = { 2, 1, 2, 1, 1, 1, 1000 };
    static double handicap[NEW_MAP_HANDICAP_COUNT] = { 0.0, 0.15, 0.3 };
    i32 player_id;
    EGameResource resource;

    for (player_id = 0; player_id < kNumPlayers; ++player_id) {
        if (!playerDead[player_id]) {
            i32 (&production)[NUM_RESOURCES] =
                player[player_id].ai.turnProductionResource;
            memset(production, 0, sizeof production);
        }
    }

    i32 mine_id;
    for (mine_id = 0; mine_id < minePool.size(); ++mine_id) {
        mine& current_mine = minePool[mine_id];
        if (current_mine.playerOwner < 0 || current_mine.type >= GOLD)
            continue;
        player[current_mine.playerOwner]
            .ai.turnProductionResource[current_mine.type] +=
                Era::mineYield(mine_id,current_mine.type, mine_production[current_mine.type]);
    }

    i32* silo_income;
    i32 town_id;
    i32 i;
    u8 crystalDragonIncome[kNumPlayers];
    memset(crystalDragonIncome, 0, sizeof(crystalDragonIncome));
    for (town_id = 0; town_id < townPool.size(); ++town_id) {
        town& current_town = townPool[town_id];
        if (current_town.playerOwner >= 0) {
            playerData& current_player = player[current_town.playerOwner];
            i32* production = current_player.ai.turnProductionResource;
            if (current_town.HasBuilding(MARKETPLACE_SILO_ID, false)) {
                silo_income = current_town.get_silo_income();
                for (i = 0; i < NUM_RESOURCES; ++i)
                    production[i] += silo_income[i];
            }

            if (current_town.get_army().get_creature_total(eCreatureCrystalDragon) > 0)
                crystalDragonIncome[current_town.playerOwner] = 1;

            if (current_town.townType == eTownRampart && day == DAY_OF_WEEK_MONDAY) {
                if (current_town.HasBuilding(const_treasury, true))
                    production[GOLD] += current_player.resources[GOLD] / 10;
                if (current_town.HasBuilding(const_mystic_garden, true)
                    && current_town.pond_amount > 0)
                    production[current_town.pond_resource] += current_town.pond_amount;
            }
        }
    }

    for (player_id = 0; player_id < kNumPlayers; ++player_id) {
        if (playerDead[player_id])
            continue;
        playerData& current_player = player[player_id];
        i32 cornucopias = current_player.NumOfGivenArtifact(eArtifactCornucopia);
        i32 (&production)[NUM_RESOURCES] = current_player.ai.turnProductionResource;
        production[SULFUR] += current_player.NumOfGivenArtifact(
            eArtifactEversmokingRingOfSulfur) + cornucopias * 5;
        production[MERCURY] += current_player.NumOfGivenArtifact(
            eArtifactEverpouringVialOfMercury) + cornucopias * 5;
        production[GEMS] += current_player.NumOfGivenArtifact(
            eArtifactRingOfInfiniteGems) + cornucopias * 5;
        production[WOOD] += current_player.NumOfGivenArtifact(
            eArtifactInexhaustableCartOfLumber);
        production[ORE] += current_player.NumOfGivenArtifact(
            eArtifactInexhaustableCartOfOre);
        production[CRYSTAL] += current_player.NumOfGivenArtifact(
            eArtifactEverflowingCrystalCloak) + cornucopias * 5;
        production[GOLD] += ComputeDailyGold(player_id, false);
    }

    for (i = 0; i < kNumHeroes; ++i) {
        const hero& currHero = heroPool[i];
        if (currHero.playerOwner == NO_PLAYER)
            continue;
        if (currHero.heroArmy.get_creature_total(eCreatureCrystalDragon) > 0)
            crystalDragonIncome[currHero.playerOwner] = 1;
        i32 (&production)[NUM_RESOURCES] =
            player[currHero.playerOwner].ai.turnProductionResource;
        if (akHeroSpecificAbilities[i].m_type == eHeroAbilityResource) {
            switch (akHeroSpecificAbilities[i].m_subject) {
            case WOOD:
            case MERCURY:
            case ORE:
            case SULFUR:
            case CRYSTAL:
            case GEMS:
                production[akHeroSpecificAbilities[i].m_subject]++;
                break;
            }
        }
    }

    // Retail bug: crystal dragons left in a garrison or a mine pay nothing.
    // Those in towns and with heroes pay once per player each week.
    for (i = 0; i < kNumPlayers; ++i) {
        if (day == DAY_OF_WEEK_MONDAY && crystalDragonIncome[i])
            player[i].ai.turnProductionResource[CRYSTAL] += 3;
    }

    if (sSetup.difficulty > GAME_DIFFICULTY_HARD) {
        for (player_id = 0; player_id < kNumPlayers; ++player_id) {
            if (IsHuman(player_id) || playerDead[player_id])
                continue;
            playerData& current_player = player[player_id];
            i32 (&production)[NUM_RESOURCES] = current_player.ai.turnProductionResource;
            production[WOOD] += get_day_bonus(
                WOOD, production[WOOD] * DAYS_PER_WEEK / 4, day);
            production[ORE] += get_day_bonus(
                ORE, production[ORE] * DAYS_PER_WEEK / 4, day);
            for (resource = WOOD; resource < GOLD;
                 resource = EGameResource(resource + 1)) {
                production[resource] += get_day_bonus(
                    resource,
                    production[resource] * (sSetup.difficulty - GAME_DIFFICULTY_HARD),
                    day);
            }
        }
    }

    for (player_id = 0; player_id < kNumPlayers; ++player_id) {
        if (sSetup.handicap[player_id] && !playerDead[player_id]) {
            double player_handicap;
            playerData& current_player = player[player_id];
            player_handicap = handicap[sSetup.handicap[player_id]];
            i32 (&production)[NUM_RESOURCES] = current_player.ai.turnProductionResource;
            for (resource = WOOD; resource < GOLD;
                 resource = EGameResource(resource + 1))
                production[resource] -= production[resource] * player_handicap;
        }
    }
}

i32 game::LoadSignPool(TAbstractFile* infile, i32 saveVersion)
{
    i32 x;
    char char_buffer;
    i32 count;

    i32 size = Era::readCount(infile, saveVersion);
    if (size < 0)
        return -1;

    // Retail bug: Counts from 128 through 255 become negative here.
    // resize converts the signed byte to a very large unsigned size.
    signPool.resize(saveVersion >= SAVE_FORMAT_WIDE_POOLS || Era::plugins() ? size : static_cast<char>(size));
    for (x = 0; x < signPool.size(); ++x) {
        count = loadString(infile, signPool[x].signText);
        if (count < 0)
            return -1;

        count = infile->read(&char_buffer, sizeof(char_buffer));
        if (count < sizeof(char_buffer))
            return -1;
        signPool[x].hasText = char_buffer != 0;
    }
    return 0;
}

i32 game::SaveSignPool(TAbstractFile* outfile)
{
    i32 x;
    char char_buffer;
    i32 count;

    if (!Era::writeCount(outfile, signPool.size()))
        return -1;

    for (x = 0; x < signPool.size(); ++x) {
        count = saveString(outfile, signPool[x].signText);
        if (count < 0)
            return -1;

        char_buffer = signPool[x].hasText;
        count = outfile->write(&char_buffer, sizeof(char_buffer));
        if (count < sizeof(char))
            return -1;
    }
    return 0;
}

i32 game::LoadMinePool(TAbstractFile* infile, i32 saveVersion)
{
    i32 x;
    char char_buffer;
    u8 uchar_buffer;
    i32 count;

    i32 size = Era::readCount(infile, saveVersion);
    if (size < 0)
        return -1;
    minePool.resize(size);

    for (x = 0; x < minePool.size(); ++x) {
        count = infile->read(&char_buffer, sizeof(char_buffer));
        if (count < sizeof(char_buffer))
            return -1;
        minePool[x].playerOwner = char_buffer;
        count = infile->read(&char_buffer, sizeof(char_buffer));
        if (count < sizeof(char_buffer))
            return -1;
        minePool[x].type = char_buffer;
        count = infile->read(&char_buffer, sizeof(char_buffer));
        if (count < sizeof(char_buffer))
            return -1;
        minePool[x].is_abandoned = char_buffer != 0;

        // Older saves store one creature type and count instead of an army.
        if (saveVersion >= SAVE_FORMAT_FIRST_AB) {
            minePool[x].m_guards.load(infile);
        } else {
            armyGroup* guards = &minePool[x].m_guards;
            guards->Initialize();
            const TCreatureType typeValue = TCreatureType(read_char(infile));
            i32 amountValue = read_char(infile);
            if (typeValue != eCreatureNone && amountValue > 0)
                guards->Add(typeValue, amountValue);
        }

        count = infile->read(&uchar_buffer, sizeof(uchar_buffer));
        if (count < sizeof(uchar_buffer))
            return -1;
        minePool[x].mapX = uchar_buffer;
        count = infile->read(&uchar_buffer, sizeof(uchar_buffer));
        if (count < sizeof(uchar_buffer))
            return -1;
        minePool[x].mapY = uchar_buffer;
        count = infile->read(&uchar_buffer, sizeof(uchar_buffer));
        if (count < sizeof(uchar_buffer))
            return -1;
        minePool[x].mapZ = uchar_buffer;
    }
    return 0;
}

i32 game::SaveMinePool(TAbstractFile* outfile)
{
    i32 x;
    char char_buffer;
    u8 uchar_buffer;
    i32 count;

    if (!Era::writeCount(outfile, minePool.size()))
        return -1;

    for (x = 0; x < minePool.size(); ++x) {
        char_buffer = minePool[x].playerOwner;
        count = outfile->write(&char_buffer, sizeof(char_buffer));
        if (count < sizeof(char_buffer))
            return -1;
        char_buffer = minePool[x].type;
        count = outfile->write(&char_buffer, sizeof(char_buffer));
        if (count < sizeof(char_buffer))
            return -1;
        char_buffer = minePool[x].is_abandoned;
        count = outfile->write(&char_buffer, sizeof(char_buffer));
        if (count < sizeof(char_buffer))
            return -1;

        minePool[x].m_guards.save(outfile);

        uchar_buffer = minePool[x].mapX;
        count = outfile->write(&uchar_buffer, sizeof(uchar_buffer));
        if (count < sizeof(uchar_buffer))
            return -1;
        uchar_buffer = minePool[x].mapY;
        count = outfile->write(&uchar_buffer, sizeof(uchar_buffer));
        if (count < sizeof(uchar_buffer))
            return -1;
        uchar_buffer = minePool[x].mapZ;
        count = outfile->write(&uchar_buffer, sizeof(uchar_buffer));
        if (count < sizeof(uchar_buffer))
            return -1;
    }
    return 0;
}

// Before save version 28 only non-campaign garrisons released troops.
i32 game::LoadGarrisonPool(TAbstractFile* infile, i32 saveVersion)
{
    i32 x;
    char char_buffer;
    u8 uchar_buffer;
    i32 count;

    i32 size = Era::readCount(infile, saveVersion);
    if (size < 0)
        return -1;

    garrisonPool.resize(size);
    for (x = 0; x < garrisonPool.size(); ++x) {
        count = infile->read(&char_buffer, sizeof(char_buffer));
        if (count < sizeof(char_buffer))
            return -1;
        garrisonPool[x].playerOwner = char_buffer;

        garrisonPool[x].garrisonArmy.load(infile);

        count = infile->read(&uchar_buffer, sizeof(uchar_buffer));
        if (count < sizeof(uchar_buffer))
            return -1;
        garrisonPool[x].mapX = uchar_buffer;
        count = infile->read(&uchar_buffer, sizeof(uchar_buffer));
        if (count < sizeof(uchar_buffer))
            return -1;
        garrisonPool[x].mapY = uchar_buffer;
        count = infile->read(&uchar_buffer, sizeof(uchar_buffer));
        if (count < sizeof(uchar_buffer))
            return -1;
        garrisonPool[x].mapZ = uchar_buffer;

        if (saveVersion < SAVE_FORMAT_EXTENDED_AB) {
            garrisonPool[x].m_removableTroops = !gbInCampaign;
        } else {
            garrisonPool[x].m_removableTroops =
                read_char(infile) != 0;
        }
    }
    return 0;
}

i32 game::SaveGarrisonPool(TAbstractFile* outfile)
{
    i32 x;
    char char_buffer;
    u8 uchar_buffer;
    i32 count;

    if (!Era::writeCount(outfile, garrisonPool.size()))
        return -1;

    for (x = 0; x < garrisonPool.size(); ++x) {
        char_buffer = garrisonPool[x].playerOwner;
        count = outfile->write(&char_buffer, sizeof(char_buffer));
        if (count < sizeof(char_buffer))
            return -1;

        garrisonPool[x].garrisonArmy.save(outfile);

        uchar_buffer = garrisonPool[x].mapX;
        count = outfile->write(&uchar_buffer, sizeof(uchar_buffer));
        if (count < sizeof(uchar_buffer))
            return -1;
        uchar_buffer = garrisonPool[x].mapY;
        count = outfile->write(&uchar_buffer, sizeof(uchar_buffer));
        if (count < sizeof(uchar_buffer))
            return -1;
        uchar_buffer = garrisonPool[x].mapZ;
        count = outfile->write(&uchar_buffer, sizeof(uchar_buffer));
        if (count < sizeof(uchar_buffer))
            return -1;

        write_char(outfile, garrisonPool[x].m_removableTroops);
    }
    return 0;
}

i32 game::LoadBoatPool(TAbstractFile* infile, i32 saveVersion)
{
    i32 x;
    char char_buffer;
    u16 ushort_buffer;
    i32 count;

    i32 size = Era::readCount(infile, saveVersion);
    if (size < 0)
        return -1;

    boatPool.resize(size);
    for (x = 0; x < boatPool.size(); ++x) {
        count = infile->read(&char_buffer, sizeof(char_buffer));
        if (count < sizeof(char_buffer))
            return -1;
        boatPool[x].allocated = char_buffer != 0;

        // The number of a boat is as wide as the count.
        i32 id = Era::readCount(infile, saveVersion);
        if (id < 0 || (saveVersion >= SAVE_FORMAT_WIDE_POOLS && boatPool[x].allocated && id != x))
            return -1;
        boatPool[x].id = static_cast<u16>(id);

        count = infile->read(&char_buffer, sizeof(char_buffer));
        if (count < sizeof(char_buffer))
            return -1;
        boatPool[x].type = char_buffer;
        count = infile->read(&char_buffer, sizeof(char_buffer));
        if (count < sizeof(char_buffer))
            return -1;
        boatPool[x].facing = char_buffer;
        count = infile->read(&char_buffer, sizeof(char_buffer));
        if (count < sizeof(char_buffer))
            return -1;
        boatPool[x].playerOwner = char_buffer;

        count = infile->read(&ushort_buffer, sizeof(ushort_buffer));
        if (count < sizeof(ushort_buffer))
            return -1;
        boatPool[x].occupying_hero = static_cast<THeroID>(ushort_buffer);

        if (infile->read(&char_buffer, sizeof(char_buffer)) < sizeof(char_buffer))
            return -1;
        boatPool[x].occupied = char_buffer != 0;
        if (!boatPool[x].load(infile))
            return -1;
    }
    return 0;
}

i32 game::SaveBoatPool(TAbstractFile* outfile)
{
    i32 x;
    char char_buffer;
    u16 ushort_buffer;
    i32 count;

    if (!Era::writeCount(outfile, boatPool.size()))
        return -1;

    for (x = 0; x < boatPool.size(); ++x) {
        char_buffer = boatPool[x].allocated;
        count = outfile->write(&char_buffer, sizeof(char_buffer));
        if (count < sizeof(char))
            return -1;
        if (!Era::writeCount(outfile, boatPool[x].id))
            return -1;
        char_buffer = boatPool[x].type;
        count = outfile->write(&char_buffer, sizeof(char_buffer));
        if (count < sizeof(char))
            return -1;
        char_buffer = boatPool[x].facing;
        count = outfile->write(&char_buffer, sizeof(char_buffer));
        if (count < sizeof(char))
            return -1;
        char_buffer = boatPool[x].playerOwner;
        count = outfile->write(&char_buffer, sizeof(char_buffer));
        if (count < sizeof(char))
            return -1;

        ushort_buffer = boatPool[x].occupying_hero;
        count = outfile->write(&ushort_buffer, sizeof(ushort_buffer));
        if (count < sizeof(u16))
            return -1;

        char_buffer = boatPool[x].occupied;
        if (outfile->write(&char_buffer, sizeof(char_buffer)) < sizeof(char))
            return -1;
        if (!boatPool[x].save(outfile))
            return -1;
    }
    return 0;
}

// The count can be smaller than the visit table. The file always carries
// all 48 obelisk entries.
i32 game::LoadObeliskPool(TAbstractFile* infile)
{
    char char_buffer;
    i32 count = infile->read(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    numObelisks = char_buffer;
    count = infile->read(obeliskPool, sizeof(obeliskPool));
    if (count < sizeof(obeliskPool))
        return -1;
    return 0;
}

i32 game::SaveObeliskPool(TAbstractFile* outfile)
{
    char char_buffer = numObelisks;
    i32 count = outfile->write(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    count = outfile->write(obeliskPool, sizeof(obeliskPool));
    if (count < sizeof(obeliskPool))
        return -1;
    return 0;
}

playerData::playerData()
{
}

void playerData::Init()
{
    numHeroes = 0;
    currHero = eHeroNone;
    currTown = 0;
    shipyards.clear();

    startingNumHeroes = 0;
    MysticalGardenFlags = 0;
    MagicSpringFlags = 0;
    DeadGuyFlags = 0;
    LeanToFlags = 0;
    numTowns = 0;
    iDeathCountDown = -1;
    extraPuzzlePieces = 0;
    recruits[0] = eHeroNone;
    recruits[1] = eHeroNone;
    personality = 0;

    puzzle_guess.x = -1;
    puzzle_guess.y = -1;
    puzzle_guess.z = -1;

    // A saved game holds the resources of absent players too.
    memset(resources, 0, sizeof(resources));
    memset(&ai, 0, sizeof(ai));
    i32 hc;
    for (hc = 0; hc < HERO_SLOT_COUNT; ++hc)
        heroes[hc] = eHeroNone;
    memset(towns, NO_TOWN_ID, sizeof(towns));
    isLocal = false;
    isHuman = false;
    quickCombat = 0;
    placement_help_enabled = 1;
    m_offeredCombinations = std::bitset<kNumCombinationArtifacts>();
    ClearNetInfo();
}

bool playerData::HasCapitol()
{
    if (Era::manyCapitols())
        return false;
    for (i32 i = 0; i < numTowns; ++i) {
        if (gpGame->GetTown(towns[i])->HasBuilding(HALL_CAPITOL_ID, false))
            return true;
    }
    return false;
}

bool playerData::add_garrison_hero(town* our_town)
{
    hero* our_hero;
    i32 i;
    i32 found;

    if (our_town->occupyingHero < 0)
        return false;
    if (our_town->garrisonHero >= 0)
        return false;

    our_hero = gpGame->GetHero(our_town->occupyingHero);
    if (!our_hero->heroArmy.Merge(&our_town->get_army()))
        return false;

    gpGame->record_hide_hero(our_hero, our_hero->playerOwner, false);

    if (gbRemoteOn) {
        CMCHideHero change(our_hero->id);
        SendMapChange(&change);
    }

    found = FindHero(our_hero->id);
    our_hero->restore_cell();

    for (i = found; i < numHeroes - 1; ++i)
        heroes[i] = heroes[i + 1];
    heroes[numHeroes - 1] = eHeroNone;

    if (currHero == our_hero->id) {
        currHero = eHeroNone;
        if (giCurPlayer == our_hero->playerOwner) {
            gpAdvManager->cursorVisible = false;
            gpAdvManager->bCurHeroMobile = false;
        }
    }
    --numHeroes;

    our_town->garrisonHero = our_hero->id;
    our_town->occupyingHero = eHeroNone;
    return true;
}

// Retail bug: A name of twenty or more bytes need not be terminated.
// The final byte of cName is left untouched.
void playerData::SetName(char* cNewName)
{
    CharacterSet::copy(cName, cNewName, kMaxPlayerNameLength);
}

void playerData::AssignNetInfo(CNetPlayerInfo* pNetPlayerInfo)
{
    SetName(pNetPlayerInfo->sName);
    dpid = pNetPlayerInfo->dpid;
    isHuman = true;
}

// Never called.
// Copy the name and network ID back to the lobby record.
void playerData::GetNetInfo(CNetPlayerInfo* pNetPlayerInfo)
{
    strcpy(pNetPlayerInfo->sName, cName);
    pNetPlayerInfo->dpid = dpid;
}

void playerData::ClearNetInfo()
{
    strcpy(cName, (*GameText)[GENERAL_TEXT_DEFAULT_PLAYER_NAME]);
    dpid = 0;
    isHuman = false;
    isLocal = false;
}

THeroID read_hero_id(TAbstractFile* infile, i32 mapVersion)
{
    THeroID heroId = static_cast<THeroID>(read_uchar(infile));
    if (heroId == HERO_ID_NONE_BYTE)
        return eHeroNone;
    if (mapVersion == MAP_FORMAT_RESTORATION_OF_ERATHIA) {
        if (heroId == ROE_CATHERINE_ID)
            return eHeroCatherine;
        if (heroId == ROE_SECOND_SPECIAL_ID)
            return kNumHeroes;
    }
    return heroId;
}

THeroID load_hero_id(TAbstractFile* infile, i32 saveVersion)
{
    THeroID heroId = static_cast<THeroID>(read_uchar(infile));
    if (heroId == HERO_ID_NONE_BYTE)
        return eHeroNone;
    if (saveVersion < SAVE_FORMAT_FIRST_AB) {
        if (heroId == ROE_CATHERINE_ID)
            return eHeroCatherine;
        if (heroId == ROE_SECOND_SPECIAL_ID)
            return kNumHeroes;
    }
    return heroId;
}

// Saved loss conditions store a two-byte hero ID. The signed -1 already
// denotes eHeroNone here.
THeroID load_hero_short_id(TAbstractFile* infile, i32 saveVersion)
{
    THeroID heroId = static_cast<THeroID>(read_short(infile));
    if (saveVersion < SAVE_FORMAT_FIRST_AB) {
        if (heroId == ROE_CATHERINE_ID)
            return eHeroCatherine;
        if (heroId == ROE_SECOND_SPECIAL_ID)
            return kNumHeroes;
    }
    return heroId;
}

// Player record in the current save format (byte offsets in the file).
// IDs are bytes even where the player record in memory uses an enum.
//
//   0..12    color, count, current hero, 8 hero IDs, 2 tavern offers
//  13..22    initial count, personality, extra puzzle pieces, guess
//  23..25    loss countdown, town count, current town
//  26..97    72 town IDs
//  98..125   7 resource totals
// 126..141   4 sets of visit flags
// 142        placement help
// 143..144   12 combination-artifact offers (version 37 and later)
i32 playerData::load(TAbstractFile* infile, i32 saveVersion)
{
    i32 x;
    char char_buffer;
    u8 uchar_buffer;
    i32 int_buffer;
    u32 uint_buffer;
    i32 count;

    count = infile->read(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    color = char_buffer;
    count = infile->read(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    numHeroes = char_buffer;

    currHero = load_hero_id(infile, saveVersion);

    for (x = 0; x < playerData::HERO_SLOT_COUNT; x++) {
        heroes[x] = load_hero_id(infile, saveVersion);
    }

    for (x = 0; x < playerData::TAVERN_RECRUIT_COUNT; x++) {
        recruits[x] = load_hero_id(infile, saveVersion);
    }

    count = infile->read(&uchar_buffer, sizeof(uchar_buffer));
    if (count < sizeof(uchar_buffer))
        return -1;
    startingNumHeroes = uchar_buffer;

    count = infile->read(&int_buffer, sizeof(int_buffer));
    if (count < sizeof(int_buffer))
        return -1;
    personality = int_buffer;

    count = infile->read(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    extraPuzzlePieces = char_buffer;

    if (infile->read(&puzzle_guess, sizeof(puzzle_guess)) < sizeof(puzzle_guess))
        return -1;

    count = infile->read(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    iDeathCountDown = char_buffer;
    count = infile->read(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    numTowns = char_buffer;
    count = infile->read(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    currTown = char_buffer;

    for (x = 0; x < playerData::TOWN_SLOT_COUNT; x++) {
        count = infile->read(&char_buffer, sizeof(char_buffer));
        if (count < sizeof(char_buffer))
            return -1;
        towns[x] = char_buffer;
    }

    for (x = 0; x < NUM_RESOURCES; x++) {
        count = infile->read(&int_buffer, sizeof(int_buffer));
        if (count < sizeof(int_buffer))
            return -1;
        resources[x] = int_buffer;
    }

    count = infile->read(&uint_buffer, sizeof(uint_buffer));
    if (count < sizeof(uint_buffer))
        return -1;
    MysticalGardenFlags = uint_buffer;
    count = infile->read(&uint_buffer, sizeof(uint_buffer));
    if (count < sizeof(uint_buffer))
        return -1;
    MagicSpringFlags = uint_buffer;
    count = infile->read(&uint_buffer, sizeof(uint_buffer));
    if (count < sizeof(uint_buffer))
        return -1;
    DeadGuyFlags = uint_buffer;
    count = infile->read(&uint_buffer, sizeof(uint_buffer));
    if (count < sizeof(uint_buffer))
        return -1;
    LeanToFlags = uint_buffer;

    count = infile->read(&uchar_buffer, sizeof(uchar_buffer));
    if (count < sizeof(uchar_buffer))
        return -1;
    placement_help_enabled = uchar_buffer != 0;

    if (saveVersion >= SAVE_FORMAT_OFFERED_COMBINATIONS) {
        m_offeredCombinations = read_bitset<kNumCombinationArtifacts>(infile);
    }
    return 0;
}

// The writer always saves the current format. It writes the two tavern
// offers individually and includes the combination mask unconditionally.
i32 playerData::save(TAbstractFile* outfile)
{
    i32 x;
    char char_buffer;
    u8 uchar_buffer;
    i32 int_buffer;
    u32 uint_buffer;
    i32 count;

    char_buffer = color;
    count = outfile->write(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char))
        return -1;
    char_buffer = numHeroes;
    count = outfile->write(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char))
        return -1;
    char_buffer = static_cast<char>(currHero);
    count = outfile->write(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char))
        return -1;

    for (x = 0; x < playerData::HERO_SLOT_COUNT; x++) {
        char_buffer = static_cast<char>(heroes[x]);
        count = outfile->write(&char_buffer, sizeof(char_buffer));
        if (count < sizeof(char))
            return -1;
    }

    char_buffer = static_cast<char>(recruits[0]);
    count = outfile->write(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char))
        return -1;
    char_buffer = static_cast<char>(recruits[1]);
    count = outfile->write(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char))
        return -1;

    uchar_buffer = startingNumHeroes;
    count = outfile->write(&uchar_buffer, sizeof(uchar_buffer));
    if (count < sizeof(u8))
        return -1;

    int_buffer = personality;
    count = outfile->write(&int_buffer, sizeof(int_buffer));
    if (count < sizeof(i32))
        return -1;

    char_buffer = extraPuzzlePieces;
    count = outfile->write(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char))
        return -1;

    ClearUnusedBits(puzzle_guess);
    if (outfile->write(&puzzle_guess, sizeof(puzzle_guess)) < sizeof(puzzle_guess))
        return -1;

    char_buffer = iDeathCountDown;
    count = outfile->write(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char))
        return -1;
    char_buffer = numTowns;
    count = outfile->write(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char))
        return -1;
    char_buffer = currTown;
    count = outfile->write(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char))
        return -1;

    for (x = 0; x < playerData::TOWN_SLOT_COUNT; x++) {
        char_buffer = towns[x];
        count = outfile->write(&char_buffer, sizeof(char_buffer));
        if (count < sizeof(char))
            return -1;
    }

    for (x = 0; x < NUM_RESOURCES; x++) {
        int_buffer = resources[x];
        count = outfile->write(&int_buffer, sizeof(int_buffer));
        if (count < sizeof(i32))
            return -1;
    }

    uint_buffer = MysticalGardenFlags;
    count = outfile->write(&uint_buffer, sizeof(uint_buffer));
    if (count < sizeof(u32))
        return -1;
    uint_buffer = MagicSpringFlags;
    count = outfile->write(&uint_buffer, sizeof(uint_buffer));
    if (count < sizeof(u32))
        return -1;
    uint_buffer = DeadGuyFlags;
    count = outfile->write(&uint_buffer, sizeof(uint_buffer));
    if (count < sizeof(u32))
        return -1;
    uint_buffer = LeanToFlags;
    count = outfile->write(&uint_buffer, sizeof(uint_buffer));
    if (count < sizeof(u32))
        return -1;

    uchar_buffer = placement_help_enabled;
    count = outfile->write(&uchar_buffer, sizeof(uchar_buffer));
    if (count < sizeof(u8))
        return -1;

    write_bitset(outfile, m_offeredCombinations);
    return 0;
}

// Propagate the individual player's error. Load converts it to -1.
i32 game::LoadPlayerData(TAbstractFile* infile, i32 saveVersion)
{
    for (i32 x = 0; x < kNumPlayers; ++x) {
        i32 err = player[x].load(infile, saveVersion);
        if (err < 0)
            return err;
    }
    return 0;
}

i32 game::SavePlayerData(TAbstractFile* outfile)
{
    for (i32 x = 0; x < kNumPlayers; ++x) {
        i32 err = player[x].save(outfile);
        if (err < 0)
            return err;
    }
    return 0;
}

i32 game::LoadTownPool(TAbstractFile* infile, i32 saveVersion)
{
    i32 x;
    u8 uchar_buffer;
    i32 count = infile->read(&uchar_buffer, sizeof(uchar_buffer));
    if (count < sizeof(uchar_buffer))
        return -1;
    if (Era::plugins() || Era::editingWorld())
        townPool.reserve(48);
    townPool.resize(uchar_buffer);
    for (x = 0; x < townPool.size(); ++x) {
        i32 err = townPool[x].load(infile, saveVersion);
        if (err < 0)
            return err;
    }
    return 0;
}

i32 game::SaveTownPool(TAbstractFile* outfile)
{
    i32 x;
    u8 uchar_buffer = townPool.size();
    i32 count = outfile->write(&uchar_buffer, sizeof(uchar_buffer));
    if (count < sizeof(uchar_buffer))
        return -1;
    for (x = 0; x < townPool.size(); ++x) {
        i32 err = townPool[x].save(outfile);
        if (err < 0)
            return err;
    }
    return 0;
}

i32 game::SaveHeroPool(TAbstractFile* outfile)
{
    for (i32 x = 0; x < sizeof(heroPool) / sizeof(heroPool[0]); ++x) {
        i32 err = heroPool[x].save(outfile);
        if (err < 0)
            return err;
    }
    return 0;
}

i32 game::LoadHeroPool(TAbstractFile* infile, i32 saveVersion)
{
    i32 x;
    i32 heroCount = kNumHeroes;
    if (saveVersion < SAVE_FORMAT_FIRST_AB)
        heroCount = kNumRoEHeroes;
    for (x = 0; x < heroCount; ++x) {
        i32 err = heroPool[x].load(infile, saveVersion);
        if (err < 0)
            return err;
    }
    return 0;
}

i32 playerData::FindHero(THeroID id) const
{
    if (id != eHeroNone) {
        for (i32 i = 0; i < numHeroes; i++) {
            if (id == heroes[i])
                return i;
        }
    }
    return -1;
}

i32 playerData::FindTown(i32 id) const
{
    if (id != NO_TOWN_ID) {
        for (i32 i = 0; i < numTowns; i++) {
            if (id == towns[i])
                return i;
        }
    }
    return -1;
}

// Search after the current hero and wrap around. The current hero
// can be selected again if no other awake, mobile hero remains.
THeroID playerData::NextHero()
{
    i32 i;
    i32 start = FindHero(currHero);

    for (i = start + 1; i < numHeroes; i++) {
        const hero* const this_hero = gpGame->GetHero(heroes[i]);
        if (this_hero->IsMobile() && !this_hero->IsSleeping)
            return heroes[i];
    }
    for (i = 0; i <= start; i++) {
        const hero* const this_hero = gpGame->GetHero(heroes[i]);
        if (this_hero->IsMobile() && !this_hero->IsSleeping)
            return heroes[i];
    }
    return eHeroNone;
}

i32 playerData::NextTown()
{
    // Retail bug: This uses the acting player's selection even when
    // looking through a different player's towns.
    if (numTowns <= 0)
        return NO_TOWN_ID;
    if (gpGame->GetCurrTownId() == NO_TOWN_ID)
        return towns[0];
    for (i32 i = 0; i < numTowns; i++) {
        if (gpGame->GetCurrTownId() == towns[i])
            return towns[(i + 1) % numTowns];
    }
    return NO_TOWN_ID;
}

bool playerData::HasMobileHero()
{
    return NextHero() != eHeroNone;
}

// Each obelisk tracks eight players in one byte. Count this player's
// visits across the full 48-entry table.
i32 GetNumObelisks(i32 whichPlayer)
{
    i32 i;
    i32 numFound = 0;

    for (i = 0; i < MAX_OBELISKS_ON_MAP; i++) {
        if (gpGame->obeliskPool[i] & (1 << whichPlayer))
            numFound++;
    }
    return numFound;
}

// Never called.
// The guild must match the requested level exactly.
i32 playerData::BuildingsOwned(TTownType townType, i32 buildingId, i32 mageLevel)
{
    i32 count = 0;
    for (i32 i = 0; i < numTowns; ++i) {
        town* tempTown = &gpGame->townPool[towns[i]];
        if (buildingId < DWELLING_0_ID || tempTown->GetTownType() == townType) {
            if (buildingId == MAGE_GUILD_ID) {
                if (tempTown->HasBuilding(MAGE_GUILD_ID, false)
                    && tempTown->mageLevel == mageLevel)
                    ++count;
            } else {
                if (tempTown->HasBuilding(buildingId, false))
                    ++count;
            }
        }
    }
    return count;
}

// Garrison heroes are absent from the active list, so check both groups.
i32 playerData::NumOfGivenArtifact(TArtifact iWhichArtifact) const
{
    i32 iCount = 0;
    i32 iHero;
    const hero* our_hero;
    TArtifactSlot slot;
    i32 town_id;
    town* our_town;

    for (iHero = 0; iHero < numHeroes; iHero++) {
        our_hero = gpGame->GetHero(heroes[iHero]);
        iCount += Era::packIncome(our_hero, iWhichArtifact);
        for (slot = const_first_artifact_slot; slot < kNumArtifactSlots;
             slot = TArtifactSlot(slot + 1)) {
            if (our_hero->get_artifact(slot).type == iWhichArtifact)
                iCount++;
        }
    }

    for (town_id = 0; town_id < numTowns; town_id++) {
        our_town = gpGame->GetTown(towns[town_id]);
        if (our_town->garrisonHero < 0)
            continue;
        our_hero = gpGame->GetHero(our_town->garrisonHero);
        iCount += Era::packIncome(our_hero, iWhichArtifact);
        for (slot = const_first_artifact_slot; slot < kNumArtifactSlots;
             slot = TArtifactSlot(slot + 1)) {
            if (our_hero->get_artifact(slot).type == iWhichArtifact)
                iCount++;
        }
    }

    return iCount;
}

bool playerData::hasGivenArtifact(TArtifact artifact)
{
    for (i32 heroIndex = 0; heroIndex < numHeroes; heroIndex++) {
        if (gpGame->GetHero(heroes[heroIndex])->IsWieldingArtifact(artifact))
            return true;
    }

    for (i32 townIndex = 0; townIndex < numTowns; townIndex++) {
        town* currentTown = gpGame->GetTown(towns[townIndex]);
        if (currentTown->garrisonHero >= 0) {
            if (gpGame->GetHero(currentTown->garrisonHero)->IsWieldingArtifact(artifact))
                return true;
        }
    }

    return false;
}

bool playerData::IsLocalHuman() const
{
    if (IsHuman() && isLocal)
        return true;
    return false;
}

bool playerData::IsHuman() const
{
    if (isHuman)
        return true;
    return false;
}

// Replace the default human or computer name with the player's color.
// Capitalization changes the stored name too. The default name of another
// language, which the settings can hold, is shown as the color and kept.
const char* playerData::GetName()
{
    if ((!IsHuman() && compareIgnoringCase(cName, (*GameText)[
            GENERAL_TEXT_DEFAULT_PLAYER_NAME]) == 0) ||
        (IsHuman() && !compareIgnoringCase(cName, language::Tr("player.default_name")))) {
        strcpy(cName, gColors[color]);
    }
    cName[0] = toupper(cName[0]);
    return has_typed_name() ? cName : language::ColorName(color);
}

// The name that is typed on this computer is kept in its settings, so one who
// is called Rosa stays that under the pink flag.
bool playerData::has_color_name() const
{
    return language::IsColorName(cName, color)
        && !(IsHuman() && compareIgnoringCase(cName, gConfig.cNetName) == 0);
}

bool playerData::has_typed_name() const
{
    return !has_color_name() && !language::IsDefaultPlayerName(cName, IsHuman());
}

const char* playerData::get_shown_name() const
{
    return has_color_name() ? language::ColorName(color)
                            : language::PlayerName(cName, IsHuman());
}

void playerData::guess_grail_location(i32 player_id)
{
    puzzle_guess = AI_attempt_puzzle_guess(player_id);
}

i32 game::MineTypesOwned(i32 iWhichPlayer, i32 iMineType)
{
    i32 i;
    i32 numOwned = 0;

    for (i = 0; i < minePool.size(); i++) {
        if (minePool[i].playerOwner == iWhichPlayer && minePool[i].type == iMineType)
            numOwned++;
    }
    return numOwned;
}

void ComputeUALoc(i32 whichPlayer)
{
    gpGame->player[whichPlayer].guess_grail_location(whichPlayer);
}

// Each visit reveals one piece plus a share of the pieces left over
// after assigning one per obelisk. The fraction grows faster as more
// obelisks are found. Extra pieces from other sources count afterward.
//
// With 12 obelisks and no other bonuses, 36 pieces follow the curve.
//   Visits         0      3      6      9     12
//   Pieces shown   0      8     19     32     48
i32 game::SetupPuzzlePieces(i32 whichPlayer, i32 countOnly)
{
    i32 i;
    i32 iPiecesRemoved;
    i32 iExtraPieces;
    float fPercentObelisksFound;
    float fPercentExtraPieces;
    i32 piece;
    i32 j;

    iPiecesRemoved = GetNumObelisks(whichPlayer);
    iExtraPieces = TPuzzleWindow::PUZZLE_PIECE_COUNT - numObelisks;
    fPercentObelisksFound =
        (static_cast<float>(GetNumObelisks(whichPlayer))) /
        (static_cast<float>(numObelisks));
    fPercentExtraPieces =
        (fPercentObelisksFound * fPercentObelisksFound + fPercentObelisksFound) / 2.0f;
    iPiecesRemoved = static_cast<i32>(
        iPiecesRemoved + iExtraPieces * fPercentExtraPieces);
    if (GetNumObelisks(whichPlayer) == numObelisks)
        iPiecesRemoved = TPuzzleWindow::PUZZLE_PIECE_COUNT;

    iPiecesRemoved += player[whichPlayer].extraPuzzlePieces;
    if (iPiecesRemoved > TPuzzleWindow::PUZZLE_PIECE_COUNT)
        iPiecesRemoved = TPuzzleWindow::PUZZLE_PIECE_COUNT;
    if (!numObelisks)
        iPiecesRemoved = 0;
    if (countOnly)
        return iPiecesRemoved;

    if (iPiecesRemoved == TPuzzleWindow::PUZZLE_PIECE_COUNT) {
        puzzlePiecesRemoved.set();
        return iPiecesRemoved;
    }
    puzzlePiecesRemoved.reset();

    SRand(whichPlayer * 424909 + 423869);

    // Each player gets a repeatable reveal order. Keep the final piece
    // covered until the whole puzzle is complete.
    for (i = 0; i < iPiecesRemoved; i++) {
        for (piece = 0; piece < TPuzzleWindow::PUZZLE_PIECE_COUNT - 1;
             piece += SRandom(1, 5)) {
            if (!puzzlePiecesRemoved[piece])
                break;
        }
        if (piece >= TPuzzleWindow::PUZZLE_PIECE_COUNT - 1) {
            j = SRandom(1, TPuzzleWindow::PUZZLE_PIECE_COUNT - 1 - i);
            for (piece = 0; piece < TPuzzleWindow::PUZZLE_PIECE_COUNT - 1;
                 piece++) {
                if (!puzzlePiecesRemoved[piece]) {
                    if (--j == 0)
                        break;
                }
            }
        }
        puzzlePiecesRemoved.set(piece);
    }
    return iPiecesRemoved;
}

NewfullMap* game::GetWorldMapData()
{
    return &worldMap;
}

i32 game::get_new_boat_id()
{
    i32 i;
    for (i = 0; i < boatPool.size(); i++) {
        if (!boatPool[i].allocated)
            return i;
    }

    if (boatPool.size() < Era::boatLimit()) {
        boat newBoat;
        // Retail bug: a growing list can move every boat in memory, but the
        // turn replay keeps pointers to the boats. A later replay or save
        // then uses freed memory.
        boatPool.push_back(newBoat);
        return boatPool.size() - 1;
    }
    return -1;
}

i32 game::CreateBoat(i32 x, i32 y, i32 z, i32 owner, bool bIsRemoteMove, i8 type)
{
    i32 id = get_new_boat_id();
    if (id == -1)
        return -1;

    boat& thisBoat = boatPool[id];
    thisBoat.id = static_cast<u16>(id);
    if (!bIsRemoteMove) {
        type_point location(x, y, z);
        CMCBuildBoat change(location, giCurPlayer);
        SendMapChange(&change);
        record_show_boat(&thisBoat, location);
    }

    thisBoat.initialize();
    thisBoat.allocated = 1;
    thisBoat.type = type;
    thisBoat.mapX = x;
    thisBoat.mapY = y;
    thisBoat.mapZ = z;
    thisBoat.facing = MAP_DIRECTION_EAST;
    thisBoat.playerOwner = owner;
    thisBoat.occupying_hero = eHeroNone;
    thisBoat.occupied = 0;
    thisBoat.obscure_cell();
    return id;
}

// Never called.
// Find the first free slot in the requested range.
i32 game::Scan(i8* whichList, i32 start, i32 length)
{
    for (i32 i = start; i < start + length; ++i) {
        if (whichList[i] == -1)
            return i;
    }
    return -1;
}

// Never called.
// Search the range in random order without replacement.
i32 game::RandomScan(i8* whichList, i32 start, i32 length,
                     i8 scanValue)
{
    TPickANumber picker(start, start + length - 1);
    i32 id;
    // Retail bug: on exhaustion Pick returns start - 1. The loop
    // reads that element before checking the lower bound.
    do {
        id = picker.Pick();
    } while (whichList[id] != scanValue && id >= start);
    return id >= start ? id : -1;
}

// Prefer either of the town's hero classes.
THeroID game::GetStartingHeroId(TTownType alignment, i32 playerPos, i32 mapPosition)
{
    THeroClass heroClass1 = eClassKnight;
    THeroClass heroClass2 = eClassCleric;

    switch (alignment) {
    case eTownCastle:
        heroClass1 = eClassKnight;
        heroClass2 = eClassCleric;
        break;
    case eTownRampart:
        heroClass1 = eClassDruid;
        heroClass2 = eClassRanger;
        break;
    case eTownTower:
        heroClass1 = eClassWizard;
        heroClass2 = eClassAlchemist;
        break;
    case eTownInferno:
        heroClass1 = eClassPagan;
        heroClass2 = eClassHeretic;
        break;
    case eTownNecropolis:
        heroClass1 = eClassDeathKnight;
        heroClass2 = eClassNecromancer;
        break;
    case eTownDungeon:
        heroClass1 = eClassOverlord;
        heroClass2 = eClassWarlock;
        break;
    case eTownStronghold:
        heroClass1 = eClassBarbarian;
        heroClass2 = eClassBattleMage;
        break;
    case eTownFortress:
        heroClass1 = eClassBeastmaster;
        heroClass2 = eClassWitch;
        break;
    case eTownConflux:
        heroClass1 = eClassPlaneswalker;
        heroClass2 = eClassElementalist;
        break;
    case eTownNeutral:
    case kNumTownTypes:
        // Keep the initial Knight and Cleric choices.
        break;
    }

    // Redundant.
    // This test has no effect after the move to scenario setup.
    if (gbInCampaign && playerPos == giCurPlayer) {
        // Campaign crossover heroes are now placed by t_scenario.
    }

    i32 top = 0;
    THeroID heroArray[kNumHeroes];
    for (i32 heroIndex = 0; heroIndex < kNumHeroes; heroIndex++) {
        if (heroAllocInfo[heroIndex] == hero::HERO_AVAILABILITY_FREE
            && m_heroPoolMap[heroIndex][playerPos]
            && (heroPool[heroIndex].hero_class == heroClass1
                || heroPool[heroIndex].hero_class == heroClass2)) {
            heroArray[top++] = THeroID(heroIndex);
        }
    }

    if (top == 0) {
        for (i32 heroIndex = 0; heroIndex < kNumHeroes; heroIndex++) {
            if (heroAllocInfo[heroIndex] == hero::HERO_AVAILABILITY_FREE
                && m_heroPoolMap[heroIndex][playerPos]) {
                heroArray[top++] = THeroID(heroIndex);
            }
        }
    }

    // Retail bug: if no hero is left for this player, the list is empty and
    // this returns whatever was in memory. The game can crash at the start.
    if (!Era::checkStartingHeroPool(playerPos, top))
        return eHeroNone;
    return heroArray[Random(1, top) - 1];
}

// Choose a class by town preference, then pick an eligible member of
// that class. A preferred class wins if it still has positive weight.
THeroID game::GetNewHeroId(i32 playerPos, THeroClass excluded,
                          bool prefer_alignment,
                          THeroClass preferredClass)
{
    i32 total_count = 0;
    THeroID hero_id;
    THeroClass hero_class;
    i32 weights[kNumHeroClasses];
    i32 counts[kNumHeroClasses];
    TTownType alignment = get_alignment(playerPos);
    i32 aligned_count;
    i32 choice;

    memset(counts, 0, sizeof(counts));

    // Retail bug: A negative player gives alignment -1. The mask checks
    // below handle player -1, but this earlier lookup reads the First Aid
    // chance as the town weight.
    //
    // Byte offsets in each hero class
    //      +0x18              +0x33 | +0x34             +0x3c
    //      [ skill 0 ... First Aid ] | [ Castle ... Conflux ]
    //                        ^           ^
    //                   alignment -1   alignment 0
    for (hero_class = eClassKnight; hero_class < kNumHeroClasses;
         hero_class = THeroClass(hero_class + 1)) {
        weights[hero_class] =
            akHeroClassTraits[hero_class].m_foundInTownType[alignment];
    }

    for (hero_id = THeroID(0); hero_id < kNumHeroes; hero_id = THeroID(hero_id + 1)) {
        if (Era::checkOwner() && heroAllocInfo[hero_id]==hero::HERO_AVAILABILITY_FREE &&
            heroPool[hero_id].id==hero_id && u32(heroPool[hero_id].playerOwner)<kNumPlayers)
            heroAllocInfo[hero_id]=static_cast<i8>(heroPool[hero_id].playerOwner);
        if (heroAllocInfo[hero_id] == hero::HERO_AVAILABILITY_FREE
            && (playerPos == -1 || m_heroPoolMap[hero_id][playerPos])) {
            total_count++;
            hero_class = heroPool[hero_id].hero_class;
            counts[hero_class]++;
        }
    }

    if (total_count == 0)
        return eHeroNone;

    for (hero_class = eClassKnight; hero_class < kNumHeroClasses;
         hero_class = THeroClass(hero_class + 1)) {
        if (counts[hero_class] == 0)
            weights[hero_class] = 0;
    }

    if (gpGame->iGameType >= GAME_TYPE_SOD
        && g_installedGameContext == GAME_CONTEXT_SOD
        && alignment != eTownConflux
        && counts[eClassPlaneswalker] + counts[eClassElementalist]
            < total_count) {
        if (preferredClass != eClassPlaneswalker)
            weights[eClassPlaneswalker] = 0;
        if (preferredClass != eClassElementalist)
            weights[eClassElementalist] = 0;
    }

    if (excluded < kNumHeroClasses
        && counts[excluded] < total_count) {
        weights[excluded] = 0;
    }

    if (prefer_alignment) {
        aligned_count = 0;
        for (hero_class = eClassKnight; hero_class < kNumHeroClasses;
             hero_class = THeroClass(hero_class + 1)) {
            if (akHeroClassTraits[hero_class].m_townType == alignment)
                aligned_count += weights[hero_class];
        }
        if (aligned_count > 0) {
            for (hero_class = eClassKnight; hero_class < kNumHeroClasses;
                 hero_class = THeroClass(hero_class + 1)) {
                if (akHeroClassTraits[hero_class].m_townType != alignment)
                    weights[hero_class] = 0;
            }
        }
    }

    if (preferredClass != kNumHeroClasses && weights[preferredClass] != 0) {
        hero_class = preferredClass;
    } else {
        total_count = 0;
        for (hero_class = eClassKnight; hero_class < kNumHeroClasses;
             hero_class = THeroClass(hero_class + 1)) {
            total_count += weights[hero_class];
        }
        choice = Random(1, total_count);
        for (hero_class = eClassKnight; hero_class < kNumHeroClasses;
             hero_class = THeroClass(hero_class + 1)) {
            choice -= weights[hero_class];
            if (choice <= 0)
                break;
        }
    }

    choice = Random(1, counts[hero_class]);
    for (hero_id = THeroID(0); hero_id < kNumHeroes; hero_id = THeroID(hero_id + 1)) {
        if (heroAllocInfo[hero_id] == hero::HERO_AVAILABILITY_FREE
            && (playerPos == -1 || m_heroPoolMap[hero_id][playerPos])
            && heroPool[hero_id].hero_class == hero_class
            && --choice == 0) {
            return hero_id;
        }
    }
    return eHeroNone;
}

i32 game::GetTownId(i32 x, i32 y, i32 z)
{
    for (i32 i = 0; i < townPool.size(); i++) {
        if (townPool[i].mapX == x && townPool[i].mapY == y && townPool[i].mapZ == z)
            return i;
    }
    return NO_TOWN_ID;
}

// Find a hero by its position, without consulting the visible map cell.
THeroID game::GetHeroId(type_point hero_location)
{
    for (i32 i = 0; i < kNumHeroes; ++i) {
        if (heroPool[i].get_location() == hero_location)
            return THeroID(i);
    }
    return eHeroNone;
}

// Lighthouses use the same trigger-square lookup as mines.
i32 game::GetMineId(i32 x, i32 y, i32 z)
{
    i32 i;
    for (i = 0; i < minePool.size(); ++i) {
        if (minePool[i].mapX == x && minePool[i].mapY == y
            && minePool[i].mapZ == z)
            return i;
    }
    return -1;
}

i32 game::GetGeneratorId(i32 x, i32 y, i32 z)
{
    for (i32 i = 0; i < generatorPool.size(); i++) {
        if (generatorPool[i].mapX == x && generatorPool[i].mapY == y &&
            generatorPool[i].mapZ == z)
            return i;
    }
    return -1;
}

// Never called.
// Find a garrison by its trigger square.
i32 game::GetGarrisonId(i32 x, i32 y, i32 z)
{
    for (i32 i = 0; i < garrisonPool.size(); ++i) {
        if (garrisonPool[i].mapX == x && garrisonPool[i].mapY == y
            && garrisonPool[i].mapZ == z)
            return i;
    }
    return -1;
}

// Never called.
// Without a period, copy the name unchanged. Otherwise limit the base
// name to eight uppercase letters, digits or underscores and put the
// original extension back on it.
void GenerateStandardFileName(char* cLongName, char* cRetName)
{
    i32 i;
    i32 iLen;
    i32 iCharCtr;
    char* cPeriod = strrchr(cLongName, '.');
    if (!cPeriod) {
        strcpy(cRetName, cLongName);
        return;
    }
    *cPeriod = 0;
    iCharCtr = 0;
    iLen = strlen(cLongName);
    for (i = 0; i < iLen; ++i) {
        char cCur = cLongName[i];
        cCur = toupper(cCur);
        if ((cCur >= 'A' && cCur <= 'Z')
            || (cCur >= '0' && cCur <= '9') || cCur == '_') {
            cRetName[iCharCtr] = cCur;
            ++iCharCtr;
        }
        if (iCharCtr >= 8)
            i = 999;
    }
    *cPeriod = '.';
    strcpy(cRetName + iCharCtr, cPeriod);
}

// A WoG map can supply a timed event longer than 32767 bytes. Preserve
// all sixteen length bits in ERA while keeping Complete's signed limit.
static bool validSaveStringSize(u32 size)
{
    return size <= SHRT_MAX || (size <= USHRT_MAX && (Era::plugins() || Era::installed()));
}

i32 game::loadString(TAbstractFile* infile, std::string& s)
{
    u16 size;
    if (infile->read(&size, sizeof(size)) != sizeof(size) || !validSaveStringSize(size))
        return -1;

    if (size) {
        std::vector<char> text(size + 1, 0);
        if (infile->read(&text[0], size) != size)
            return -1;
        s = &text[0];
    } else {
        s.erase();
    }
    return size;
}

i32 game::saveString(TAbstractFile* outfile, std::string& s)
{
    if (!validSaveStringSize(s.size()))
        return -1;
    const u16 size = static_cast<u16>(s.size());
    if (outfile->write(&size, sizeof(size)) != sizeof(size) ||
        (size && outfile->write(s.c_str(), size) != size))
        return -1;
    return size;
}

i32 game::loadString(TAbstractFile* infile, MapText& text)
{
    std::string original;
    i32 size = loadString(infile, original);
    text = original;
    return size;
}

i32 game::saveString(TAbstractFile* outfile, const MapText& text)
{
    std::string original = text.original();
    return saveString(outfile, original);
}

i32 game::SaveRumours(TAbstractFile* outfile)
{
    i32 count;
    char bool_buffer;
    std::string current_rumour(cCurRumour);
    i32 rumour_list_size;
    std::vector<TRumour>::iterator rit;

    count = saveString(outfile, current_rumour);
    if (count < 0)
        return -1;

    // Retail bug: The writer accepts four bytes for the 256-byte table.
    count = outfile->write(rumourAllocInfo, sizeof(rumourAllocInfo));
    if (count < sizeof(i32))
        return -1;

    rumour_list_size = MapRumours.size();
    count = outfile->write(&rumour_list_size, sizeof(rumour_list_size));
    if (count < sizeof(rumour_list_size))
        return -1;

    for (rit = MapRumours.begin(); rit != MapRumours.end(); ++rit) {
        count = saveString(outfile, rit->RumourText);
        if (count < 0)
            return -1;
        bool_buffer = rit->Unavailable;
        count = outfile->write(&bool_buffer, sizeof(bool_buffer));
        if (count < sizeof(bool_buffer))
            return -1;
    }
    return 1;
}

i32 game::LoadRumours(TAbstractFile* infile)
{
    i32 count;
    char bool_buffer;
    i32 rumour_list_size;
    std::string current_rumour;

    count = loadString(infile, current_rumour);
    if (count < 0)
        return -1;

    strcpy(cCurRumour, current_rumour.c_str());
    // Retail bug: The reader repeats SaveRumours' four-byte check.
    count = infile->read(rumourAllocInfo, sizeof(rumourAllocInfo));
    if (count < sizeof(i32))
        return -1;

    count = infile->read(&rumour_list_size, sizeof(rumour_list_size));
    if (count < sizeof(rumour_list_size))
        return -1;

    MapRumours.resize(rumour_list_size);
    for (std::vector<TRumour>::iterator rit = MapRumours.begin(); rit != MapRumours.end(); ++rit) {
        count = loadString(infile, rit->RumourText);
        if (count < 0)
            return -1;
        count = infile->read(&bool_buffer, sizeof(bool_buffer));
        if (count < sizeof(bool_buffer))
            return -1;
        rit->Unavailable = bool_buffer != 0;
    }
    return 1;
}

// The file uses a signed byte for the black market count and a short
// for the other raw vectors below. An empty list needs only its count.
//
// The original also writes the elements of an empty list. zlib 1.1.3 takes
// the null buffer of that write as an order to restart the checksum of the
// file. Saved games of version 42 keep it (docs/formats/saves.md).
static bool writesEmptyLists()
{
#if HOMM3_FIX_BUGS
    return false;
#else
    return !Era::wideSave();
#endif
}

i32 game::SaveBlackMarkets(TAbstractFile* outfile)
{
    i32 count;
    char black_market_list_size = BlackMarkets.size();
    count = outfile->write(&black_market_list_size, sizeof(black_market_list_size));
    if (count < sizeof(black_market_list_size))
        return -1;
    if (BlackMarkets.empty() && !writesEmptyLists())
        return 0;
    count = outfile->write(BlackMarkets.data(), black_market_list_size * sizeof(TBlackMarket));
    if (count < black_market_list_size * sizeof(TBlackMarket))
        return -1;
    return 0;
}

i32 game::LoadBlackMarkets(TAbstractFile* infile)
{
    i32 count;
    char black_market_list_size;

    BlackMarkets.clear();
    count = infile->read(&black_market_list_size, sizeof(black_market_list_size));
    if (count < sizeof(black_market_list_size))
        return -1;
    BlackMarkets.resize(black_market_list_size);
    if (BlackMarkets.empty())
        return 0;
    count = infile->read(&BlackMarkets[0], black_market_list_size * sizeof(TBlackMarket));
    if (count < black_market_list_size * sizeof(TBlackMarket))
        return -1;
    return 0;
}

// Points, gate indices, artifacts and universities are stored as a short
// count followed by the raw elements. Generators and creature banks below
// have their own load and save routines.
template <class T>
bool load_vector(TAbstractFile* infile, std::vector<T>& dest_vector)
{
    u16 count;
    if (infile->read(&count, sizeof(count)) != sizeof(count))
        return false;
    dest_vector.resize(count);
    return !count || infile->read(&dest_vector[0], count * sizeof(T)) == count * sizeof(T);
}

template <class T>
bool save_vector(TAbstractFile* outfile, std::vector<T>& src_vector)
{
    if (src_vector.size() > USHRT_MAX)
        return false;
    const u16 count = static_cast<u16>(src_vector.size());
    if (outfile->write(&count, sizeof(count)) != sizeof(count))
        return false;
    if (!count && !writesEmptyLists())
        return true;
    return outfile->write(src_vector.data(), count * sizeof(T)) == count * sizeof(T);
}

// A path search looks up the exit tile directly. Validate the whole pool before
// the game can start, including the layer which type_point::is_valid omits.
static bool load_map_points(TAbstractFile* file, std::vector<type_point>& points, i32 layers)
{
    if (!load_vector(file, points))
        return false;
    for (i32 i = 0; i < points.size(); ++i)
        if (!points[i].is_valid() || u32(points[i].z) >= layers)
            return false;
    return true;
}

// Extended Object Limits.era (0x4BCE6F, 0x4BE374) uses all 16 bits for dwellings.
// The file still has two bytes. A signed loop would skip the bodies from 32768 on.
template <class T>
bool load_object_vector(TAbstractFile* infile, std::vector<T>& dest_vector)
{
    u16 count;
    if (infile->read(&count, sizeof(count)) < sizeof(count))
        return false;
    dest_vector.resize(count);
    for (i32 i = 0; i < count; ++i) {
        if (!dest_vector[i].load(infile))
            return false;
    }
    return true;
}

template <class T>
bool save_object_vector(TAbstractFile* outfile, std::vector<T>& src_vector)
{
    if (src_vector.size() > USHRT_MAX)
        return false;
    const u16 count = static_cast<u16>(src_vector.size());
    if (outfile->write(&count, sizeof(count)) < sizeof(count))
        return false;
    for (i32 i = 0; i < count; ++i) {
        if (!src_vector[i].save(outfile))
            return false;
    }
    return true;
}

// The bank's guards and rewards have fixed sizes. Only the artifact list
// carries its own count.
bool type_creature_bank::load(TAbstractFile* infile)
{
    if (infile->read(&guards, sizeof(guards)) != sizeof(guards))
        return false;
    if (infile->read(resources, sizeof(resources)) != sizeof(resources))
        return false;
    if (infile->read(&reward_creature, sizeof(reward_creature)) !=
        sizeof(reward_creature))
        return false;
    if (infile->read(&reward_creatures, sizeof(reward_creatures)) !=
        sizeof(reward_creatures))
        return false;
    return load_vector(infile, artifacts);
}

// Only the artifact list determines the returned status.
bool type_creature_bank::save(TAbstractFile* outfile)
{
    outfile->write(&guards, sizeof(guards));
    outfile->write(resources, sizeof(resources));
    outfile->write(&reward_creature, sizeof(reward_creature));
    outfile->write(&reward_creatures, sizeof(reward_creatures));
    return save_vector(outfile, artifacts);
}

t_save_game_header::t_save_game_header()
{
    memset(id, 0, sizeof(id));
    strcpy(id, "H3SVG");
    version = game::SavedGameVersion;
    if (DeterministicSaves()) {
        m_difficultyRating = 0;
        m_numDeadPlayers = 0;
    }
}

void t_save_game_header::reset()
{
    if (gbInCampaign)
        strcpy(id, "H3SVC");
    else
        strcpy(id, "H3SVG");

    version = Era::wideSave() ? SAVE_FORMAT_WIDE_POOLS : game::SavedGameVersion;
    m_gameType = gpGame->iGameType;

    m_campaign = gpGame->sCampaign;

    m_mapHeader = gpGame->sMapHeader;

    m_currentPlayer = giCurPlayer;
    m_mapSetup = gpGame->sSetup;
    m_campaignGame = gbInCampaign;
    m_fileName = gpGame->cGameFilename;
    m_difficultyRating = gpGame->difficultyRating;
    m_numDeadPlayers = gpGame->numDeadPlayers;
    memcpy(m_playerDead, gpGame->playerDead, sizeof(m_playerDead));

    for (i32 i = 0; i < kNumPlayers; ++i)
        m_wasHuman[i] = gpGame->player[i].IsHuman();
}

// Save header on disk, version 42 (or 43, see SAVE_FORMAT_WIDE_POOLS). The first
// 48 bytes have fixed offsets.
//
//   0       8       12        16                       48
//   +-------+-------+---------+------------------------+
//   | ID    | 42    | product | 32 reserved bytes      |
//   +-------+-------+---------+------------------------+
//   map header -> setup options -> campaign flag (2 bytes)
//                                     |
//                              [campaign state]
//                                     |
//   filename (351 bytes) <-------------+
//      |
//      +-> rating -> dead count -> dead flags -> human flags -> current player
i32 t_save_game_header::save(TAbstractFile* outfile)
{
    i32 count;
    char compatibilityBuffer[32];
    char fileNameBuffer[GAME_PATH_SIZE];

    outfile->write(id, sizeof(id));

    write_long(outfile, version);
    write_long(outfile, m_gameType);

    // The original writes what the memory held here and behind the file name
    // below.
    memset(compatibilityBuffer, 0, sizeof(compatibilityBuffer));
    count = outfile->write(compatibilityBuffer, sizeof(compatibilityBuffer));
    if (count < sizeof(compatibilityBuffer))
        return -1;

    if (m_mapHeader.Save(outfile) < 0)
        return -1;
    if (m_mapSetup.save(outfile) < 0)
        return -1;

    write_short(outfile, m_campaignGame);
    if (m_campaignGame)
        m_campaign.write(outfile);

    memset(fileNameBuffer, 0, sizeof(fileNameBuffer));
    strcpy(fileNameBuffer, m_fileName.c_str());
    outfile->write(fileNameBuffer, sizeof(fileNameBuffer));

    write_short(outfile, m_difficultyRating);
    write_char(outfile, m_numDeadPlayers);
    outfile->write(m_playerDead, sizeof(m_playerDead));
    outfile->write(m_wasHuman, sizeof(m_wasHuman));
    write_long(outfile, m_currentPlayer);

    return 0;
}

// The scenario browser can request the selected save by passing NULL.
// An existing stream remains owned by the caller.
i32 t_save_game_header::load(TAbstractFile* infile)
{
    std::string openedName;
    bool inputWasProvided = infile != NULL;
    std::auto_ptr<TGzFile> ownedInput;
    i32 count;

    if (!inputWasProvided) {
        // The browser puts the folder it lists in m_path: GAMES or a
        // folder in it.
        const std::string folder = gpGame->sSetup.m_path;
        openedName = gpGame->sSetup.cFilename;
        const std::string path = FolderPath(folder, openedName);
        char checked[GAME_PATH_SIZE];
        if (Era::installed() && !Era::savePath(checked, openedName.c_str()))
            return -1;
        try {
            ownedInput = std::auto_ptr<TGzFile>(
                new TGzFile(path.c_str(), "rb"));
        }
        catch (const TGzFile::TOpenFailure&) {
            return -1;
        }
        infile = ownedInput.get();
        if (!infile)
            return -1;
    }

    count = infile->read(id, sizeof(id));
    if (count < sizeof(id))
        return -1;

    version = read_long(infile);
    if (version > game::SavedGameVersion
        && (version != SAVE_FORMAT_WIDE_POOLS || Era::network()))
        return -1;
    // HD+ takes saves of this version only. The game also reads those of
    // its earlier editions, back to Restoration of Erathia.
    if (gHDOptions.active && gHDOptions.hdPlus
        && version != game::SavedGameVersion && version != SAVE_FORMAT_WIDE_POOLS)
        return g_savedGameError;

    if (version >= SAVE_FORMAT_PRODUCT_FIELD) {
        m_gameType = static_cast<type_game_type>(read_long(infile));
    } else {
        if (version < SAVE_FORMAT_FIRST_AB
            && (version < SAVE_FORMAT_FIRST_ROE || version > SAVE_FORMAT_LAST_ROE))
            return -1;
        if (version <= SAVE_FORMAT_LAST_ROE)
            m_gameType = GAME_TYPE_ROE;
        else if (version <= SAVE_FORMAT_LAST_AB)
            m_gameType = GAME_TYPE_AB;
        else
            m_gameType = GAME_TYPE_SOD;
    }

    if (m_gameType == GAME_TYPE_AB &&
        g_installedGameContext == GAME_CONTEXT_SOD)
        return -1;

    char compatibilityBuffer[32];
    infile->read(compatibilityBuffer, sizeof(compatibilityBuffer));
    if (m_mapHeader.Load(infile, version) < 0)
        return -1;
    if (m_mapSetup.load(infile, version) < 0)
        return -1;

    m_campaignGame = read_short(infile) != 0;
    if (m_campaignGame && !m_campaign.read(infile, version))
        return -1;

    char fileNameBuffer[GAME_PATH_SIZE];
    infile->read(fileNameBuffer, sizeof(fileNameBuffer));
    m_fileName = fileNameBuffer;

    m_difficultyRating = read_short(infile);
    m_numDeadPlayers = read_char(infile);
    infile->read(m_playerDead, sizeof(m_playerDead));
    infile->read(m_wasHuman, sizeof(m_wasHuman));
    m_currentPlayer = read_long(infile);

    m_mapFile = m_mapSetup.cFilename;
    if (!inputWasProvided) {
        // A wide map saved without scripts can still be selected in a
        // vanilla profile. The browser owns this stream and can inspect
        // the size after the header. Leave a caller's stream at the end
        // of the header for game::Load or the selection message.
        if (version >= SAVE_FORMAT_WIDE_POOLS && !Era::installed()) {
            u32 size;
            if (infile->read(&size, sizeof(size)) != sizeof(size) || size)
                return -1;
        }
        strcpy(m_mapSetup.cFilename, openedName.c_str());
    }
    return 0;
}

TMapOfText t_save_game_header::get_map() const
{
    return m_campaignGame ? language::MapOfCampaign(m_campaign)
                          : language::MapOfFile(m_mapSetup.m_path, m_mapFile.c_str());
}

// Apply the saved header before reading the rest of the world.
void t_save_game_header::setup()
{
    gpGame->iGameType = m_gameType;
    gpGame->sMapHeader = m_mapHeader;
    gpGame->sSetup = m_mapSetup;
    gbInCampaign = m_campaignGame;
    gpGame->sCampaign = m_campaign;
    strcpy(gpGame->cGameFilename, m_fileName.c_str());
    gpGame->difficultyRating = m_difficultyRating;
    gpGame->numDeadPlayers = m_numDeadPlayers;
    memcpy(gpGame->playerDead, m_playerDead,
           sizeof(gpGame->playerDead));
    memcpy(g_wasHuman, m_wasHuman, sizeof(m_wasHuman));
    giCurPlayer = m_currentPlayer;
}

// Rebuild each player's shipyard list after loading. A hero or boat can
// cover a shipyard trigger, so expose the hidden cell during the scan.
void game::setup_shipyards()
{
    type_point point;
    NewmapCell* cell;
    hero* current_hero = NULL;
    boat* current_boat = NULL;
    i32 i;
    for (i = 0; i < kNumPlayers; ++i) {
        player[i].shipyards.clear();
    }

    // Retail bug: The width bounds y and the height bounds x. Square maps
    // make the two limits interchangeable.
    for (point.z = 0;
         point.z < gpGame->GetNumMapLevels();
         ++point.z) {
        for (point.y = 0; point.y < MAP_WIDTH; ++point.y) {
            for (point.x = 0; point.x < MAP_HEIGHT; ++point.x) {
                cell = gpGame->get_cell(point);

                // In the HD edition a hero whose saved cell is off the map
                // (an old or damaged save) is lifted from the cell it
                // covers here. The game leaves the hero's own cell in
                // place and then saves it as the covered one.
                if (cell->type == HERO) {
                    current_hero = gpGame->GetHero(cell->GetHeroId());
                    if (gHDOptions.active && !current_hero->obscured_cell_on_map())
                        current_hero->relocate_obscured_cell(point);
                    current_hero->restore_cell();
                }
                if (cell->type == BOAT) {
                    current_boat = gpGame->GetBoat(cell->extraInfo);
                    current_boat->restore_cell();
                }

                if (cell->type == SHIPYARD && cell->is_trigger &&
                    cell->shipyard_info.owner >= 0) {
                    player[cell->shipyard_info.owner].shipyards.push_back(
                        point);
                }

                if (current_hero) {
                    current_hero->obscure_cell();
                    current_hero = NULL;
                }
                if (current_boat) {
                    current_boat->obscure_cell();
                    current_boat = NULL;
                }
            }
        }
    }
}

// HD+ keeps what the original has no place for in a block after the end of
// a save, where the original stops reading:
//
//   "HD3" 0 | edition | clock on | [turn clock] | clock on | 0 | n | n visits
//      4    |    4    |    1     |   48 or 44   |    4     | 1 | 4 |   n
//
// The turn clock belongs to network games. It is off in the blocks written
// here and passed over in HD's own; editions before 4000220 had one field
// less. Each byte of the visits stands for a University, each bit for a
// player whose team knows its skills.
static const char g_hdPlusBlockMark[] = "HD3";
// The edition whose blocks these are, as HD numbers them.
const i32 HD_PLUS_BLOCK_EDITION = 5008340;
const i32 HD_PLUS_BLOCK_OLDEST = 3380000;
const i32 HD_PLUS_BLOCK_CLOCK_START = 4000220;
const i32 HD_PLUS_CLOCK_OFF = 0;
// The byte between the clock and the visits, always 0.
const char HD_PLUS_BLOCK_UNUSED = 0;
// The clock's start time and three settings, before the players' times.
const i32 HD_PLUS_CLOCK_FIELDS = 4;

// Before that block the mod puts one of its tournament rules, which our
// game has none of: the number of tables and then the tables. Without a
// rule all are zero but the number of rows of the two longest tables and,
// in the last, the seed of the last random map made: the map being played,
// or one made earlier while the program ran. A loaded game brings its own
// seed. The mod does not find its own block without this one.
const i32 HD_RULE_TABLES = 11;
const i32 HD_RULE_ROWS_TABLE = 7;
const i32 HD_RULE_SEED_TABLE = 10;
// The rules in force, one bit each, of which our game has one, and the
// portals of a mirrored map that lead across (TMirrorPortals). The mod
// writes the entrances twice and leaves out the exits, without which a
// template that joins entrances to exits would play otherwise after loading.
// Our game keeps them in the first table, which the mod never uses.
const i32 HD_RULE_EXITS_TABLE = 0;
const i32 HD_RULE_SWITCHES_TABLE = 3;
const u8 HD_RULE_SWITCH_MIRROR = 2;
const i32 HD_RULE_ENTRANCES_TABLE = 4;
const i32 HD_RULE_ENTRANCES_AGAIN_TABLE = 5;
const i32 HD_RULE_TWO_WAY_TABLE = 6;
const u8 HD_RULE_ROWS = 48;
static const u32 g_hdRuleTableSizes[HD_RULE_TABLES] = {
    8, 8, 32, 4, 4, 4, 4, 2, HD_RULE_ROWS * 4, HD_RULE_ROWS * 80, 4
};

static void SaveHDRulesBlock(TAbstractFile* outfile)
{
    write_long(outfile, HD_RULE_TABLES);
    for (i32 i = 0; i < HD_RULE_TABLES; ++i) {
        std::vector<u8> rules(g_hdRuleTableSizes[i], 0);
        if (i == HD_RULE_ROWS_TABLE)
            rules[0] = HD_RULE_ROWS;
        else if (i == HD_RULE_SEED_TABLE)
            memcpy(&rules[0], &g_lastRandomMapSeed, sizeof(g_lastRandomMapSeed));
        else if (gMirroredMap.active && i == HD_RULE_SWITCHES_TABLE)
            rules[0] = HD_RULE_SWITCH_MIRROR;
        else if (gMirroredMap.active
                 && (i == HD_RULE_ENTRANCES_TABLE || i == HD_RULE_ENTRANCES_AGAIN_TABLE))
            memcpy(&rules[0], &gMirroredMap.portals.entrances, rules.size());
        else if (gMirroredMap.active && i == HD_RULE_TWO_WAY_TABLE)
            memcpy(&rules[0], &gMirroredMap.portals.twoWay, rules.size());
        else if (gMirroredMap.active && i == HD_RULE_EXITS_TABLE)
            memcpy(&rules[0], &gMirroredMap.portals.exits,
                   sizeof(gMirroredMap.portals.exits));
        outfile->write(&rules[0], rules.size());
    }
}

// Pass over the rules whose number of tables has been read, but for the
// seed and a mirrored map.
static bool SkipHDRulesBlock(TAbstractFile* infile, i32 tables)
{
    if (tables < 0 || tables > HD_RULE_TABLES)
        return false;
    for (i32 i = 0; i < tables; ++i) {
        std::vector<u8> rules(g_hdRuleTableSizes[i]);
        if (infile->read(&rules[0], rules.size()) != rules.size())
            return false;
        if (i == HD_RULE_SEED_TABLE)
            memcpy(&g_lastRandomMapSeed, &rules[0], sizeof(g_lastRandomMapSeed));
        else if (i == HD_RULE_SWITCHES_TABLE)
            gMirroredMap.active = (rules[0] & HD_RULE_SWITCH_MIRROR) != 0;
        else if (i == HD_RULE_ENTRANCES_AGAIN_TABLE)
            memcpy(&gMirroredMap.portals.entrances, &rules[0], rules.size());
        else if (i == HD_RULE_TWO_WAY_TABLE)
            memcpy(&gMirroredMap.portals.twoWay, &rules[0], rules.size());
        else if (i == HD_RULE_EXITS_TABLE)
            memcpy(&gMirroredMap.portals.exits, &rules[0],
                   sizeof(gMirroredMap.portals.exits));
    }
    return true;
}

static void SaveHDPlusBlock(TAbstractFile* outfile)
{
    if (!gHDOptions.hdPlus || !gpAdvManager)
        return;
    const std::vector<u8>& visits = gpAdvManager->UniversityVisits();
    SaveHDRulesBlock(outfile);
    outfile->write(g_hdPlusBlockMark, sizeof(g_hdPlusBlockMark));
    write_long(outfile, HD_PLUS_BLOCK_EDITION);
    write_char(outfile, HD_PLUS_CLOCK_OFF);
    write_long(outfile, HD_PLUS_CLOCK_OFF);
    write_char(outfile, HD_PLUS_BLOCK_UNUSED);
    write_long(outfile, static_cast<i32>(visits.size()));
    if (!visits.empty())
        outfile->write(&visits[0], visits.size());
}

// A save without the block, or with a damaged one, knows of no visits.
static void LoadHDPlusBlock(TAbstractFile* infile)
{
    gMirroredMap.Clear();
    if (!gHDOptions.hdPlus || !gpAdvManager)
        return;
    g_lastRandomMapSeed = RMG_NO_SEED;
    char mark[sizeof(g_hdPlusBlockMark)];
    i32 edition;
    char clockOn;
    if (infile->read(mark, sizeof(mark)) != sizeof(mark))
        return;
    // Our own older saves have no rules before the mark.
    if (memcmp(mark, g_hdPlusBlockMark, sizeof(mark)) != 0) {
        i32 tables;
        memcpy(&tables, mark, sizeof(tables));
        if (!SkipHDRulesBlock(infile, tables)
            || infile->read(mark, sizeof(mark)) != sizeof(mark))
            return;
    }
    if (memcmp(mark, g_hdPlusBlockMark, sizeof(mark)) != 0
        || infile->read(&edition, sizeof(edition)) != sizeof(edition)
        || edition < HD_PLUS_BLOCK_OLDEST
        || infile->read(&clockOn, sizeof(clockOn)) != sizeof(clockOn))
        return;
    if (clockOn) {
        // The start time, three settings and each player's time left.
        i32 clock[HD_PLUS_CLOCK_FIELDS + kNumPlayers];
        const u32 clockSize = edition >= HD_PLUS_BLOCK_CLOCK_START
            ? sizeof(clock) : sizeof(clock) - sizeof(clock[0]);
        if (infile->read(clock, clockSize) != clockSize)
            return;
    }
    i32 waits;
    char unused;
    i32 count;
    if (infile->read(&waits, sizeof(waits)) != sizeof(waits)
        || infile->read(&unused, sizeof(unused)) != sizeof(unused)
        || infile->read(&count, sizeof(count)) != sizeof(count))
        return;
    std::vector<u8> visits;
    for (i32 i = 0; i < count; ++i) {
        u8 players;
        if (infile->read(&players, sizeof(players)) != sizeof(players))
            return;
        visits.push_back(players);
    }
    gpAdvManager->SetUniversityVisits(visits);
}

// Restore the header first. Its save version determines the remaining
// table sizes and which fields must be supplied for older games.
i32 game::Load(TAbstractFile* infile)
{
    char char_buffer;
    u8 uchar_buffer;
    i16 short_buffer;
    u16 ushort_buffer;
    i32 int_buffer;
    i32 count;
    t_save_game_header saved;

    // LoadHDPlusBlock sets them again at the end.
    if (gpAdvManager)
        gpAdvManager->ForgetUniversityVisits();
    if (saved.load(infile))
        return -1;
    // The main loop looks up an already-scored campaign map before
    // opening the next briefing, even when no map file is needed yet.
    if (saved.m_campaignGame &&
        u32(saved.m_campaign.get_scenario_id()) >= saved.m_campaign.m_mapScores.size() && Era::installed()) {
        Era::report("Invalid campaign scenario in this saved game");
        return -1;
    }
    std::string choice;
    const bool hasChoice = saved.get_version() >= SAVE_FORMAT_WIDE_POOLS;
    if (hasChoice && !Era::loadChoice(infile, choice))
        return -1;
    saved.setup();
    // HD's hidden switch: with Alt held while the game loads, red's turn
    // becomes blue's and blue's red's. The seats stay as they were saved.
    const i32 red = 0;
    const i32 blue = 1;
    if (gHDOptions.active && !gbRemoteOn && KeyHeld(platform::keyAlt)
        && (giCurPlayer == red || giCurPlayer == blue))
        giCurPlayer = red + blue - giCurPlayer;

    if (choice.empty()) {
        // Complete saves have no selection field. A wide map played without
        // rules has an empty field. Neither carries a runtime to restore.
        Era::loadPlainScenario();
    } else if (!Era::beginScenario(true, choice))
        return -1;

    if (!NewfullMap::canPlaySize(sMapHeader.Size))
        return -1;
    clear_event_records();
    SetMapSize(sMapHeader.Size, sMapHeader.Size);

    if (saved.get_version() >= SAVE_FORMAT_GRAIL_FINDER) {
        iWhichPlayerFoundGrail = read_char(infile);
    } else {
        iWhichPlayerFoundGrail = NO_PLAYER;
    }

    if (saved.get_version() >= SAVE_FORMAT_FULL_ARTIFACT_TABLES) {
        infile->read(reservedArtifactInfo, sizeof(reservedArtifactInfo));
        infile->read(artifactAllocInfo, sizeof(artifactAllocInfo));
    } else if (saved.get_version() >= SAVE_FORMAT_FIRST_AB) {
        infile->read(reservedArtifactInfo, kNumABArtifacts);
        infile->read(artifactAllocInfo, kNumABArtifacts);
    }

    if (saved.get_version() >= SAVE_FORMAT_DISABLED_SKILLS)
        infile->read(m_ssDisabled, sizeof(m_ssDisabled));
    else
        std::fill_n(m_ssDisabled, sizeof(m_ssDisabled), false);

    if (LoadRumours(infile) < 0)
        return -1;

    if (LoadBlackMarkets(infile) < 0)
        return -1;

    if (worldMap.Load(infile, sMapHeader.Size, sMapHeader.HasTwoLayers,
                      saved.get_version()) < 0)
        return -1;
    if (LoadSignPool(infile, saved.get_version()) < 0)
        return -1;
    if (LoadMinePool(infile, saved.get_version()) < 0)
        return -1;

    if (!load_object_vector(infile, generatorPool))
        return -1;

    if (LoadGarrisonPool(infile, saved.get_version()) < 0)
        return -1;
    if (LoadBoatPool(infile, saved.get_version()) < 0)
        return -1;

    if (LoadObeliskPool(infile) < 0)
        return -1;

    if (LoadPlayerData(infile, saved.get_version()) < 0)
        return -1;

    if (LoadTownPool(infile, saved.get_version()) < 0)
        return -1;

    if (LoadHeroPool(infile, saved.get_version()) < 0)
        return -1;

    if (saved.get_version() < SAVE_FORMAT_FIRST_SOD) {
        // Discard the old global pair of tavern offers. Each player now
        // keeps a separate pair.
        u8 legacyTavernHeroes[8];
        if (infile->read(legacyTavernHeroes, sizeof(legacyTavernHeroes))
            < sizeof(legacyTavernHeroes))
            return -1;
    }

    if (saved.get_version() >= SAVE_FORMAT_FIRST_AB) {
        if (infile->read(heroAllocInfo, sizeof(heroAllocInfo))
            < sizeof(heroAllocInfo))
            return -1;
    } else {
        if (infile->read(heroAllocInfo,
                         kNumRoEHeroes * sizeof(heroAllocInfo[0]))
            < kNumRoEHeroes * sizeof(heroAllocInfo[0]))
            return -1;
        std::fill(heroAllocInfo + kNumRoEHeroes,
                  heroAllocInfo + kNumHeroes,
                  hero::HERO_AVAILABILITY_RESERVED);
    }

    if (saved.get_version() >= SAVE_FORMAT_FIRST_SOD) {
        for (i32 i = 0; i < kNumHeroes; ++i)
            m_heroPoolMap[i] = read_bitset<kNumPlayers>(infile);
    }

    count = infile->read(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    bNewCampaignStarted = char_buffer;
    count = infile->read(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    numPlayers = char_buffer;

    count = infile->read(&short_buffer, sizeof(short_buffer));
    if (count < sizeof(short_buffer))
        return -1;
    ultimateX = short_buffer;
    count = infile->read(&short_buffer, sizeof(short_buffer));
    if (count < sizeof(short_buffer))
        return -1;
    ultimateY = short_buffer;

    count = infile->read(&uchar_buffer, sizeof(uchar_buffer));
    if (count < sizeof(uchar_buffer))
        return -1;
    ultimateZ = uchar_buffer;
    count = infile->read(&uchar_buffer, sizeof(uchar_buffer));
    if (count < sizeof(uchar_buffer))
        return -1;
    ultimateRadius = uchar_buffer;

    count = infile->read(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    ultimateValid = char_buffer != 0;
    // Newer saves still carry this byte but take the product from the header.
    count = infile->read(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    if (saved.get_version() < SAVE_FORMAT_PRODUCT_FIELD)
        iGameType = static_cast<type_game_type>(char_buffer);

    count = infile->read(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    bIsCheater = char_buffer;

    count = infile->read(&ushort_buffer, sizeof(ushort_buffer));
    if (count < sizeof(ushort_buffer))
        return -1;
    day = ushort_buffer;
    count = infile->read(&ushort_buffer, sizeof(ushort_buffer));
    if (count < sizeof(ushort_buffer))
        return -1;
    week = ushort_buffer;
    count = infile->read(&ushort_buffer, sizeof(ushort_buffer));
    if (count < sizeof(ushort_buffer))
        return -1;
    month = ushort_buffer;

    // Retail bug: asks for all 32 bytes and accepts an eight-byte return, as
    // game::Save does.
    count = infile->read(cUniqueSystemID, sizeof(cUniqueSystemID));
    if (count < 8U)
        return -1;
    count = infile->read(marketArtifacts, sizeof(marketArtifacts));
    if (count < sizeof(marketArtifacts))
        return -1;
    count = infile->read(InfoFlags, sizeof(InfoFlags));
    if (count < sizeof(InfoFlags))
        return -1;
    count = infile->read(GuardFlags, sizeof(GuardFlags));
    if (count < sizeof(GuardFlags))
        return -1;
    count = infile->read(cartographerMask, sizeof(cartographerMask));
    if (count < sizeof(cartographerMask))
        return -1;
    count = infile->read(cartographerFlags, sizeof(cartographerFlags));
    if (count < sizeof(cartographerFlags))
        return -1;

    // Consume the unused four-byte field that Save writes as zero.
    count = infile->read(&int_buffer, sizeof(int_buffer));
    if (count < sizeof(int_buffer))
        return -1;

    // One extra 16-bit value per tile on each level.
    i32 MapExtraSize = (MAP_HEIGHT * MAP_WIDTH) * gpGame->GetNumMapLevels();
    count = infile->read(mapExtra, MapExtraSize * sizeof(u16));
    if (count < MapExtraSize * sizeof(u16))
        return -1;

    i32 i;
    i32 poolCount = saved.get_version() >= SAVE_FORMAT_ALL_MONOLITH_POOLS
        ? MONOLITH_POOL_COUNT : LEGACY_MONOLITH_POOL_COUNT;
    const i32 layers = worldMap.GetNumLevels();
    for (i = 0; i < poolCount; ++i)
        if (!load_map_points(infile, two_way_liths[i], layers))
            return -1;
    for (i = 0; i < poolCount; ++i)
        if (!load_map_points(infile, lith_exits[i], layers))
            return -1;
    for (i = poolCount; i < MONOLITH_POOL_COUNT; ++i) {
        two_way_liths[i].clear();
        lith_exits[i].clear();
    }
    if (saved.get_version() < SAVE_FORMAT_WIDE_POOLS)
        Era::findLiths(lith_exits);
    else if (!Era::loadLiths(infile))
        return -1;
    if (!load_map_points(infile, whirlpools, layers) ||
        !load_map_points(infile, underground_gates, layers) ||
        !load_vector(infile, underground_gate_exits) ||
        underground_gate_exits.size() != underground_gates.size())
        return -1;
    for (i = 0; i < underground_gate_exits.size(); ++i)
        if (underground_gate_exits[i] != -1 && u32(underground_gate_exits[i]) >= underground_gates.size())
            return -1;
    if (!load_vector(infile, university_pool) ||
        !load_object_vector(infile, creature_banks) ||
        !load_recorded_events(infile, saved.get_version()) ||
        !Era::loadState(infile, !choice.empty()))
        return -1;
    Era::applyRestrictions(true);

    gpAdvManager->bCurHeroMobile = false;
    gpCurPlayer = &gpGame->player[giCurPlayer];
    giCurPlayerBit = 1 << giCurPlayer;
    if (!gbRemoteOn)
        giCurWatchPlayer = giCurPlayer;
    setup_shipyards();
    giCurWatchPlayerBit = 1 << giCurWatchPlayer;
    bShowIt = gpGame->IsLocalHuman(giCurPlayer);
    SetupAdjacentMons();
    AI_examine_map();
    LoadHDPlusBlock(infile);
    Era::ready(true);

    return 0;
}

i32 SGameSetupOptions::save(TAbstractFile* outfile)
{
    if (DeterministicSaves()) {
        ClearAfterName(cFilename, sizeof(cFilename));
        ClearAfterName(m_path, sizeof(m_path));
    }
    // Retail bug: The second write repeats the colors in place of the
    // handicaps. After loading a game no player has a handicap any more.
    outfile->write(color, sizeof(color));
    outfile->write(color, sizeof(handicap));
    outfile->write(alignment, sizeof(alignment));
    outfile->write(playerPos, sizeof(playerPos));

    write_char(outfile, difficulty);
    outfile->write(cFilename, sizeof(cFilename));
    outfile->write(m_path, sizeof(m_path));
    outfile->write(canFlipFromToComputer, sizeof(canFlipFromToComputer));

    write_char(outfile, curSelectedPlayer);
    write_char(outfile, bThisFileInitialized);
    write_char(outfile, initializationNumHumans);
    write_char(outfile, turnDuration);

    for (i32 i = 0; i < kNumPlayers; ++i) {
        write_uchar(outfile, startingHero[i]);
    }

    if (outfile->write(startingBonus, sizeof(startingBonus))
        < sizeof(startingBonus))
        return -1;
    return 0;
}

i32 SGameSetupOptions::load(TAbstractFile* infile, i32 saveVersion)
{
    // Retail bug: The second row overwrites color again. See save above.
    infile->read(color, sizeof(color));
    infile->read(color, sizeof(handicap));
    infile->read(alignment, sizeof(alignment));
    infile->read(playerPos, sizeof(playerPos));

    difficulty = read_char(infile);
    infile->read(cFilename, sizeof(cFilename));
    infile->read(m_path, sizeof(m_path));
    if (saveVersion < SAVE_FORMAT_EXTENDED_AB)
        strcpy(m_path, "maps");
    infile->read(canFlipFromToComputer, sizeof(canFlipFromToComputer));

    curSelectedPlayer = read_char(infile);
    bThisFileInitialized = read_char(infile) != 0;
    initializationNumHumans = read_char(infile);
    turnDuration = read_char(infile);

    for (i32 i = 0; i < kNumPlayers; ++i)
        startingHero[i] = load_hero_id(infile, saveVersion);

    if (infile->read(startingBonus, sizeof(startingBonus))
        < sizeof(startingBonus))
        return -1;
    return 0;
}

// Write the current version. Load also understands shorter tables and
// earlier arrangements of these records.
//
//   header -> [v43 script choice] -> global flags and rumours -> markets -> world map
//          -> signs, mines, dwellings, garrisons, boats, obelisks
//          -> players, towns, heroes -> hero availability
//          -> calendar and flags -> extra tile data -> travel links
//          -> universities and creature banks -> replay events
i32 game::Save(TAbstractFile* outfile)
{
    char char_buffer;
    u8 uchar_buffer;
    i16 short_buffer;
    u16 ushort_buffer;
    i32 int_buffer;
    i32 count;
    t_save_game_header saved;
    saved.reset();
    if (saved.save(outfile) < 0)
        return -1;
    if (saved.get_version() >= SAVE_FORMAT_WIDE_POOLS && !Era::saveChoice(outfile))
        return -1;

    write_char(outfile, iWhichPlayerFoundGrail);
    outfile->write(reservedArtifactInfo, sizeof(reservedArtifactInfo));
    outfile->write(artifactAllocInfo, sizeof(artifactAllocInfo));
    outfile->write(m_ssDisabled, sizeof(m_ssDisabled));

    if (SaveRumours(outfile) < 0)
        return -1;

    if (SaveBlackMarkets(outfile) < 0)
        return -1;

    if (worldMap.Save(outfile, sMapHeader.Size, sMapHeader.HasTwoLayers) < 0)
        return -1;
    if (SaveSignPool(outfile) < 0)
        return -1;
    if (SaveMinePool(outfile) < 0)
        return -1;

    if (save_object_vector(outfile, generatorPool) == false)
        return -1;

    if (SaveGarrisonPool(outfile) < 0)
        return -1;
    if (SaveBoatPool(outfile) < 0)
        return -1;

    if (SaveObeliskPool(outfile) < 0)
        return -1;

    if (SavePlayerData(outfile) < 0)
        return -1;

    if (SaveTownPool(outfile) < 0)
        return -1;

    if (SaveHeroPool(outfile) < 0)
        return -1;

    if (outfile->write(heroAllocInfo, sizeof(heroAllocInfo))
        < sizeof(heroAllocInfo))
        return -1;

    // Each hero gets one packed byte of eligible players.
    for (i32 heroId = 0; heroId < kNumHeroes; ++heroId)
        write_bitset(outfile, m_heroPoolMap[heroId]);

    char_buffer = bNewCampaignStarted;
    count = outfile->write(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    char_buffer = numPlayers;
    count = outfile->write(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;

    short_buffer = ultimateX;
    count = outfile->write(&short_buffer, sizeof(short_buffer));
    if (count < sizeof(short_buffer))
        return -1;
    short_buffer = ultimateY;
    count = outfile->write(&short_buffer, sizeof(short_buffer));
    if (count < sizeof(short_buffer))
        return -1;

    uchar_buffer = ultimateZ;
    count = outfile->write(&uchar_buffer, sizeof(uchar_buffer));
    if (count < sizeof(uchar_buffer))
        return -1;
    uchar_buffer = ultimateRadius;
    count = outfile->write(&uchar_buffer, sizeof(uchar_buffer));
    if (count < sizeof(uchar_buffer))
        return -1;

    char_buffer = ultimateValid;
    count = outfile->write(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    // Keep the older one-byte product field alongside the header copy.
    char_buffer = static_cast<char>(iGameType);
    count = outfile->write(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    char_buffer = bIsCheater;
    count = outfile->write(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;

    ushort_buffer = day;
    count = outfile->write(&ushort_buffer, sizeof(ushort_buffer));
    if (count < sizeof(ushort_buffer))
        return -1;
    ushort_buffer = week;
    count = outfile->write(&ushort_buffer, sizeof(ushort_buffer));
    if (count < sizeof(ushort_buffer))
        return -1;
    ushort_buffer = month;
    count = outfile->write(&ushort_buffer, sizeof(ushort_buffer));
    if (count < sizeof(ushort_buffer))
        return -1;

    // Retail bug: Each player has a four-byte system ID. Both Save and
    // Load accept eight bytes for the whole 32-byte array.
    count = outfile->write(cUniqueSystemID, sizeof(cUniqueSystemID));
    if (count < 8U)
        return -1;
    count = outfile->write(marketArtifacts, sizeof(marketArtifacts));
    if (count < sizeof(marketArtifacts))
        return -1;
    count = outfile->write(InfoFlags, sizeof(InfoFlags));
    if (count < sizeof(InfoFlags))
        return -1;
    count = outfile->write(GuardFlags, sizeof(GuardFlags));
    if (count < sizeof(GuardFlags))
        return -1;
    count = outfile->write(cartographerMask, sizeof(cartographerMask));
    if (count < sizeof(cartographerMask))
        return -1;
    count = outfile->write(cartographerFlags, sizeof(cartographerFlags));
    if (count < sizeof(cartographerFlags))
        return -1;

    int_buffer = 0;
    count = outfile->write(&int_buffer, sizeof(int_buffer));
    if (count < sizeof(int_buffer))
        return -1;

    // Match the tile count in Load, including the underground level.
    i32 MapExtraSize =
        MAP_HEIGHT * MAP_WIDTH * gpGame->GetNumMapLevels();
    count = outfile->write(mapExtra, MapExtraSize * sizeof(u16));
    if (count < MapExtraSize * sizeof(u16))
        return -1;

    i32 i;
    for (i = 0; i < MONOLITH_POOL_COUNT; ++i) {
        ClearUnusedBits(two_way_liths[i]);
        ClearUnusedBits(lith_exits[i]);
    }
    ClearUnusedBits(whirlpools);
    ClearUnusedBits(underground_gates);
    for (i = 0; i < MONOLITH_POOL_COUNT; ++i) {
        if (save_vector(outfile, two_way_liths[i]) == false)
            return -1;
    }
    for (i = 0; i < MONOLITH_POOL_COUNT; ++i) {
        if (save_vector(outfile, lith_exits[i]) == false)
            return -1;
    }
    if (Era::wideSave() && !Era::saveLiths(outfile))
        return -1;
    if (!save_vector(outfile, whirlpools) ||
        !save_vector(outfile, underground_gates) ||
        !save_vector(outfile, underground_gate_exits) ||
        !save_vector(outfile, university_pool) ||
        !save_object_vector(outfile, creature_banks) ||
        !save_recorded_events(outfile) || !Era::saveState(outfile))
        return -1;

    SaveHDPlusBlock(outfile);
    return 0;
}

static void CopySavedGame(const std::string& from, const std::string& to)
{
    FILE* file = platform::openFile(from.c_str(), "rb");
    if (!file)
        return;
    std::string data;
    char part[4096];
    size_t count;
    while ((count = fread(part, 1, sizeof(part), file)) > 0)
        data.append(part, count);
    const bool whole = !ferror(file);
    fclose(file);
    if (whole)
        platform::writeWholeFile(to.c_str(), data);
}

// The HD edition's daily saves (Misc.TournamentSaver): when a local human
// ends the turn, the autosave is also kept under the date, so the game
// can be played again from any day. With folders the copies go into the
// folder of the map's saves, made when missing:
//
//     games\<map>\<month><week><day>.GM2           (in hot seat, with
//     games\<map>\[hotseat] <month><week><day>.GM2  this prefix)
//     GAMES\<map> <month><week><day>.GM2            without folders
//
// A copy of the same day is replaced; nothing is ever deleted. Failures
// are not reported.
void game::KeepAutosaveOfTheDay(const char* autosaveName)
{
    if (!gHDOptions.active || !gHDOptions.tournamentSaver)
        return;
    char extension[16];
    if (gbInCampaign)
        strcpy(extension, ".CGM");
    else if (is_tutorial)
        strcpy(extension, ".TGM");
    else
        sprintf(extension, ".GM%d", giNumHumanPlayers);
    char date[32];
    sprintf(date, "%d%d%d", month, week, day);

    const bool folders = HDScenarioExtensions() && gHDOptions.scenarioFolders;
    const std::string name = MapSaveName(
        FileSystemName(sMapHeader.Name.original().c_str()).c_str(), folders);
    std::string copy;
    if (folders) {
        CreateFolderPath(FolderPath("games", name));
        copy = SavedGamePath(name.c_str(),
            (std::string(iMPNetProtocol == MP_HOTSEAT ? "[hotseat] " : "") + date
             + extension).c_str());
    } else {
        copy = SavedGamePath(NULL, (name + " " + date + extension).c_str());
    }
    CopySavedGame(SavedGamePath(NULL, (std::string(autosaveName) + extension).c_str()),
                  copy);
}

// Use a human-player count for ordinary games and a dedicated extension
// for campaign and tutorial saves. Network transfers go to DATA.
bool game::SaveGame(const char* filename, bool bDetermineSuffix,
                    bool bCampaignWinMode, bool compressIt, bool xferFile,
                    const char* folder)
{
    char TrimmedFilename[GAME_PATH_SIZE] = {0};
    char cBuf2[GAME_PATH_SIZE] = {0};
    CTimer saveGameTimer(true);
    std::string cBuf;

    if (!filename || strlen(filename) + 8 >= sizeof(cBuf2))
        return false;
    saveGameTimer.start();
    if (!bCampaignWinMode)
        gpAdvManager->DemobilizeCurrHero();

    if (bDetermineSuffix) {
        strcpy(TrimmedFilename, filename);
        strtok(TrimmedFilename,
               ".");
        if (gbInCampaign)
            sprintf(cBuf2,
                    "%s.%s",
                    TrimmedFilename,
                    "CGM");
        else if (is_tutorial)
            sprintf(cBuf2,
                    "%s.%s",
                    TrimmedFilename,
                    "TGM");
        else
            sprintf(cBuf2,
                    "%s.GM%d",
                    TrimmedFilename, giNumHumanPlayers);
    } else {
        strcpy(cBuf2, filename);
    }

    char previousName[sizeof(gpGame->cGameFilename)];
    memcpy(previousName, gpGame->cGameFilename, sizeof(previousName));
    if (xferFile) {
        cBuf = std::string(".\\DATA\\") + cBuf2;
    } else {
        char checked[GAME_PATH_SIZE];
        if (Era::installed() && !Era::savePath(checked, cBuf2))
            return false;
        cBuf = SavedGamePath(folder, cBuf2);
        // Compare only the first eight characters of the reserved names.
        if (compareIgnoringCase(cBuf2, (*GameText)[GENERAL_TEXT_AUTOSAVE_NAME], 8)
            && compareIgnoringCase(cBuf2, (*GameText)[GENERAL_TEXT_PLAYER_EXIT_SAVE_NAME], 8))
            strcpy(gpGame->cGameFilename, filename);
    }

    DEBUG_TRACE(("Saving file [%s]", cBuf.c_str()));
    const char* compression =
        "wb6+";
    if (!compressIt)
        compression = "wb0+";

    bool complete = false;
    try {
        if (Era::installed()) {
            // The old save stays until the new one is whole.
            Era::PendingSave pending(cBuf.c_str());
            TGzFile outfile(pending.path(), compression);
            complete = Save(&outfile) == 0 && pending.commit(outfile);
        } else {
            TGzFile outfile(cBuf.c_str(), compression);
            // Retail bug: An open failure is reported, but a failed write
            // returned by Save still counts as a successful save. HD+ tells
            // the player and goes on the same way.
            if (Save(&outfile) == g_savedGameError && gHDOptions.hdPlus)
                NormalDialog(
                    format_string(language::Tr("hd.save.written_with_errors"),
                                  cBuf.c_str()).c_str(),
                    NORMAL_DIALOG_DEFAULT);
            complete = true;
        }
    } catch (const TGzFile::TOpenFailure&) {
        complete = false;
    }
    if (!complete) {
        memcpy(gpGame->cGameFilename, previousName, sizeof(previousName));
        NormalDialog(format_string((*GameText)[GENERAL_TEXT_SAVE_GAME_FAILED_FORMAT],
                                   filename).c_str(), NORMAL_DIALOG_DEFAULT);
        return false;
    }
    if (!xferFile && bDetermineSuffix)
        Era::savedBattleSlot(cBuf2);
    saveGameTimer.stop();
    DEBUG_TRACE(("Saved Game Elapsed Time: %dms", saveGameTimer.elapsed()));
    return true;
}

// Start with an unclaimed Grail and all player positions eligible for
// each hero. Map restrictions are applied later.
void game::SetupOrigData()
{
    Era::endScenario();
    i32 i;

    bDefeatedAllPlayers = false;
    iWhichPlayerFoundGrail = NO_PLAYER;
    difficultyRating = 1;
    giMonthType = g_monthEffectNormal;
    giMonthTypeExtra = 0;
    giWeekType = weekTypeNormal;
    giWeekTypeExtra = 0;
    bIsCheater = 0;
#if HOMM3_FIX_BUGS
    // Every load and every new scenario starts here (see LoadGame).
    townCheat = false;
#endif

    strncpy(cGameFilename, (*GameText)[GENERAL_TEXT_NEW_GAME_SAVE_NAME], sizeof(cGameFilename));
    cGameFilename[sizeof(cGameFilename) - 1] = 0;
    std::fill_n(playerDead, sizeof(playerDead), 0);
    std::fill_n(playerHeroFaces, sizeof(playerHeroFaces) / sizeof(playerHeroFaces[0]),
                eHeroNone);

    ultimateX = -1;
    ultimateY = -1;
    ultimateZ = -1;
    ultimateRadius = g_defaultGrailRadius;
    ultimateValid = 0;
    month = 1;
    week = 1;
    day = 1;

    memset(cUniqueSystemID, 0, sizeof(cUniqueSystemID));

    numObelisks = 0;
    gpAdvManager->bCurHeroMobile = false;
    std::fill_n(heroAllocInfo, sizeof(heroAllocInfo), hero::HERO_AVAILABILITY_FREE);
    std::fill_n(m_heroPoolMap, sizeof(m_heroPoolMap) / sizeof(m_heroPoolMap[0]),
                ~std::bitset<kNumPlayers>());

    for (i = 0; i < kNumHeroes; ++i) {
        const THeroID heroId = THeroID(i);
        heroExtraPool[i].initialize(heroId);
        heroPool[i].initialize(heroId);
    }

    std::fill_n(obeliskPool, sizeof(obeliskPool), 0);
    std::fill_n(spellAllocInfo, sizeof(spellAllocInfo), false);
    std::fill_n(m_spellDisabledInfo, sizeof(m_spellDisabledInfo), false);
    // What each player has learned about the kinds of objects (the hover
    // texts of shrines, witch huts and the like) and which keymaster
    // tents each has visited were cleared only when the program started
    // (the tents also on a restart), so a later map of the session
    // inherited them from an earlier one. HD+ starts every map without
    // them.
    if (gHDOptions.hdPlus) {
        std::fill_n(InfoFlags, sizeof(InfoFlags), 0);
        std::fill_n(GuardFlags, sizeof(GuardFlags), 0);
    }
    std::fill_n(cartographerFlags, sizeof(cartographerFlags), 0);
}

i32 game::LoadGame(const char* filename, i32 bIsOrigData, i32 bIsQuickLoad,
                   const char* folder)
{
    // Retail bug: loading a game does not turn the town building cheat off,
    // and neither does starting a new scenario. Only a restart, a campaign
    // map and the tutorial do. The next town screen then builds everything,
    // without marking its player as a cheater. With ERA Era::endScenario
    // ends it.
    SetupOrigData();
    if (bIsOrigData)
        return 0;

    char cBuf[GAME_PATH_SIZE];
    gbGameOver = 0;
    if (!filename || !*filename)
        return 0;
    // Retail bug: a user's save whose name starts with RMT is looked for
    // among the transfer files. With ERA only the two live transfer names are.
    const bool transferred = Era::installed()
        ? compareIgnoringCase(filename, gConfig.cCurRemoteSend) == 0
            || compareIgnoringCase(filename, gConfig.cCurRemoteReceive) == 0
        : compareIgnoringCase(filename, "RMT", 3) == 0;
    if (transferred) {
        sprintf(cBuf,
                "%s%s",
                ".\\DATA\\",
                filename);
    } else {
        char checked[GAME_PATH_SIZE];
        if (Era::installed() && !Era::savePath(checked, filename))
            return 0;
        // A folder is shorter than GAME_DIRECTORY_SIZE and the name than
        // GAME_FILENAME_SIZE, so the path fits.
        strcpy(cBuf, SavedGamePath(folder, filename).c_str());
    }

    DEBUG_TRACE(("Loading game: [%s]", cBuf));
    try {
        TGzFile infile(
            cBuf, "rb");

        i32 i;
        for (i = 0; i < MONOLITH_POOL_COUNT; ++i) {
            two_way_liths[i].clear();
            lith_exits[i].clear();
        }
        Era::clearLiths();
        whirlpools.clear();
        underground_gates.clear();
        underground_gate_exits.clear();
        m_monsterLinks.clear();

        // Retail bug: A failed Load still reports success if the file opened.
        // HD+ tells the player. With ERA the game does not begin.
        if (Load(&infile) == g_savedGameError) {
            if (Era::installed()) {
                Era::endScenario();
                return 0;
            }
            if (gHDOptions.hdPlus)
                NormalDialog(
                    format_string(language::Tr("hd.save.read_with_errors"), cBuf).c_str(),
                    NORMAL_DIALOG_DEFAULT);
        }
    } catch (const TGzFile::TOpenFailure&) {
        return 0;
    }
    return 1;
}

// Later weeks permit a higher creature tier. Three inclusive rolls are
// added and consumed against the weights below.
//
// Sum         0..2   3..5  6..9  10..14  15..18  19..21  22..27
// Tier           1      2     3       4       5       6       7
void game::GiveTroopsToNeutralTown(i32 iTownId)
{
    static i32 level_weight[kNumCreatureLevels - 1] = {
        2, 3, 4, 5, 4, 3
    };
    i32 monster_level;
    i32 iRoll;
    i32 week_number = get_current_turn() / DAYS_PER_WEEK;
    town* current_town = &townPool[iTownId];

    week_number = min(week_number, 8) + 1;
    iRoll = Random(0, week_number) + Random(0, week_number)
          + Random(0, week_number);

    monster_level = 0;
    while (monster_level < kNumCreatureLevels - 1
           && level_weight[monster_level] < iRoll) {
        iRoll -= level_weight[monster_level];
        ++monster_level;
    }

    const TTownType town_type = current_town->GetTownType();
    i32 slot;
    i32 amount;
    armyGroup& town_army = current_town->get_army();
    TCreatureType creature = gDwellingType[town_type][monster_level];
    TCreatureType upgraded_creature =
        gDwellingType[town_type][monster_level + kNumCreatureTypesPerTown];
    if (town_army.get_creature_total(upgraded_creature))
        creature = upgraded_creature;

    amount = akCreatureTypeTraits[creature].growthRate;
    if (!town_army.CanJoin(creature)) {
        i32 worst_army = -1;
        i32 worst_value = amount * akCreatureTypeTraits[creature].AI_value;
        for (slot = 0; slot < armyGroup::ARMY_GROUP_SLOT_COUNT; ++slot) {
            i32 value = town_army.numTroops[slot]
                       * akCreatureTypeTraits[town_army.armies[slot]].AI_value;
            if (value >= worst_value)
                continue;
            worst_army = slot;
            worst_value = value;
        }
        if (worst_army < 0)
            return;
        town_army.Dismiss(worst_army);
    }

    town_army.Add(creature, amount);
    if (current_town->population[monster_level] < amount)
        current_town->population[monster_level] = 0;
    else
        current_town->population[monster_level] -= amount;

    if (current_town->population[monster_level + kNumCreatureTypesPerTown] < amount)
        current_town->population[monster_level + kNumCreatureTypesPerTown] = 0;
    else
        current_town->population[monster_level + kNumCreatureTypesPerTown] -= amount;

    if (creature == upgraded_creature || Random(1, 100) > 5)
        return;
    for (slot = 0; slot < armyGroup::ARMY_GROUP_SLOT_COUNT; ++slot) {
        if (town_army.armies[slot] == creature)
            town_army.armies[slot] = upgraded_creature;
    }
}

// On a mirrored map a town below gets the troops of the one above when that
// gets some, and none of its own; the chance is rolled all the same.
void game::GiveTroopsToNeutralTowns()
{
    for (i32 i = 0; i < townPool.size(); ++i) {
        if (townPool[i].playerOwner < 0) {
            const i32 chance = townPool[i].IsCastle()
                ? g_neutralTownFortifiedReinforcementChance
                : g_neutralTownOpenReinforcementChance;
            if (Random(0, 100) >= chance)
                continue;
            if (gMirroredMap.active && townPool[i].mapZ == MAP_LEVEL_UNDERGROUND)
                continue;
            GiveTroopsToNeutralTown(i);
            if (gMirroredMap.active)
                gMirroredMap.MirrorNeutralTown(i);
        }
    }
}

// Some campaign scenarios must be won by their special objective even
// with all opponents gone. The location pass identifies the target hero,
// town or monster and clears objectives that no longer apply.
//
// Retail bug: Vanilla defeat-hero passes a player number to IsHumanTeam. The
// capture-town check converts the owner to a team first.
void game::ValidateVictoryLossConditions(bool check_map_locations)
{
    i32 i;
    if (sMapHeader.m_victoryCondition.Type == eVCAquireArtifact
        || sMapHeader.m_victoryCondition.Type == eVCBuildHolyGrailStruct
        || sMapHeader.m_victoryCondition.Type == eVCTransportArtifact) {
        i32 num_living_players = 0;
        for (i = 0; i < kNumPlayers; ++i) {
            if (!playerDead[i])
                ++num_living_players;
        }

        const i32 map = sCampaign.get_scenario_id();
        const i32 campaign = sCampaign.getCurrentCampaign();
        if (num_living_players == 1) {
            sMapHeader.m_victoryCondition.AllowNormalVictory = false;
        } else if (gbInCampaign
                   && ((campaign == CAMPAIGN_EVIL2 && map == GAME_SCENARIO_0)
                       || (campaign == CAMPAIGN_GOOD3 && map == GAME_SCENARIO_0)
                       || (campaign == CAMPAIGN_NEUTRAL1 && map == GAME_SCENARIO_1)
                       || (campaign == CAMPAIGN_BLOOD && map == GAME_SCENARIO_2)
                       || (campaign == CAMPAIGN_AB
                           && (map == GAME_SCENARIO_1
                               || map == GAME_SCENARIO_3
                               || map == GAME_SCENARIO_6))
                       || (campaign == CAMPAIGN_GEM
                           && (map == GAME_SCENARIO_1
                               || map == GAME_SCENARIO_2
                               || map == GAME_SCENARIO_3))
                       || (campaign == CAMPAIGN_FINAL
                           && (map == GAME_SCENARIO_1
                               || map == GAME_SCENARIO_8
                               || map == GAME_SCENARIO_9))
                       || (campaign == CAMPAIGN_GELU
                           && (map == GAME_SCENARIO_1
                               || map == GAME_SCENARIO_2
                               || map == GAME_SCENARIO_3))
                       || (campaign == CAMPAIGN_YOG
                           && (map == GAME_SCENARIO_2
                               || map == GAME_SCENARIO_3
                               || map == GAME_SCENARIO_4)))) {
            sMapHeader.m_victoryCondition.AllowNormalVictory = false;
        } else {
            sMapHeader.m_victoryCondition.AllowNormalVictory = true;
        }
    }

    if (sMapHeader.m_victoryCondition.Type == eVCDefeatHero)
        sMapHeader.m_victoryCondition.AllowNormalVictory = true;

    if (!check_map_locations)
        return;

    if (sMapHeader.m_victoryCondition.Type == eVCDefeatHero) {
        VictoryConditionStruct& victory = sMapHeader.m_victoryCondition;
        const THeroID heroId = GetHeroId(type_point(victory.HeroX, victory.HeroY, victory.HeroZ));
        // Use the enemy's team for scripted games, as for capturing a town.
        const i32 owner = heroId == eHeroNone ? NO_PLAYER : heroPool[heroId].playerOwner;
        const i32 team = Era::running() && u32(owner) < kNumPlayers ? GetTeam(owner) : owner;
        if (heroId == eHeroNone || IsHumanTeam(team)) {
            victory.HeroID = eHeroNone;
            victory.Type = eVCNone;
        } else {
            victory.HeroID = heroId;
        }
    }

    if (sMapHeader.m_victoryCondition.Type == eVCDefeatMonster) {
        const NewmapCell* thisCell = worldMap.cell(
            sMapHeader.m_victoryCondition.MonsterX, sMapHeader.m_victoryCondition.MonsterY, sMapHeader.m_victoryCondition.MonsterZ);
        if (thisCell->type != MONSTER || !thisCell->is_trigger) {
            sMapHeader.m_victoryCondition.Type = eVCNone;
            sMapHeader.m_victoryCondition.CreatureType = eCreatureNone;
            sMapHeader.m_victoryCondition.AllowNormalVictory = true;
        } else {
            sMapHeader.m_victoryCondition.CreatureType = thisCell->GetCreatureType();
        }
    }

    if (sMapHeader.m_victoryCondition.Type == eVCCaptureTown) {
        town* this_town = GetTown(GetTownId(
            sMapHeader.m_victoryCondition.TownX, sMapHeader.m_victoryCondition.TownY, sMapHeader.m_victoryCondition.TownZ));
        if (IsHumanTeam(GetTeam(this_town->playerOwner)))
            sMapHeader.m_victoryCondition.Type = eVCNone;
    }

    if (sMapHeader.m_lossCondition.Type == eLCLoseHero) {
        LossConditionStruct& loss = sMapHeader.m_lossCondition;
        loss.HeroID = GetHeroId(type_point(loss.HeroX, loss.HeroY, loss.HeroZ));
        if (loss.HeroID != eHeroNone) {
            i32 numHumanTeams = 0;
            for (i32 team = 0; team < kNumPlayers; ++team) {
                if (IsHumanTeam(team))
                    ++numHumanTeams;
            }
            if (numHumanTeams > 1
                || IsComputerTeam(GetTeam(heroPool[loss.HeroID].playerOwner)))
                loss.HeroID = eHeroNone;
        }
        if (loss.HeroID == eHeroNone)
            loss.Type = eLCNone;
    }

    if (sMapHeader.m_lossCondition.Type == eLCLoseTown) {
        town* this_town = GetTown(GetTownId(
            sMapHeader.m_lossCondition.TownX, sMapHeader.m_lossCondition.TownY, sMapHeader.m_lossCondition.TownZ));
        i32 numHumanTeams = 0;
        for (i32 team = 0; team < kNumPlayers; ++team) {
            if (IsHumanTeam(team))
                ++numHumanTeams;
        }
        if (numHumanTeams > 1
            || IsComputerTeam(GetTeam(this_town->playerOwner))
            || this_town->playerOwner == NO_PLAYER)
            sMapHeader.m_lossCondition.Type = eLCNone;
    }
}

// A computer player's personality: warrior, builder or explorer. A map
// can choose one for each player (1 warrior, 2 builder, 3 explorer, 0 or
// -1 random), which the original read but never used: it drew every
// personality at random. HD+ follows the map and draws only for a random
// choice, so such a map starts with fewer random draws.
static i32 computer_personality(i32 mapStrategy)
{
    const i32 mapWarrior = hero::AI_PERSONALITY_WARRIOR + 1;
    const i32 mapExplorer = hero::AI_PERSONALITY_EXPLORER + 1;
    if (gHDOptions.hdPlus && mapStrategy >= mapWarrior && mapStrategy <= mapExplorer)
        return mapStrategy - mapWarrior + hero::AI_PERSONALITY_WARRIOR;
    return Random(hero::AI_PERSONALITY_WARRIOR, hero::AI_PERSONALITY_EXPLORER);
}

// Reserve the players' chosen heroes before loading the map. Towns and
// heroes must be in place before quests can resolve their targets.
bool game::start_map(TAbstractFile& mapFile, THeroID* playerHeroFaces,
                     t_scenario* campaignContext, type_game_type gameType)
{
    static i32 tutorial_resources[NUM_RESOURCES] =
        { 50, 50, 50, 50, 50, 50, 50000 };
    i32 i;

    if (gpAdvManager)
        gpAdvManager->ForgetUniversityVisits();

    // On a random map just made the computer players get the heroes chosen for
    // them in the set-up window too: on a mirrored map, and with HD+, whose
    // window has the arrows for them. (The HD mod shows the choice but gives
    // them others.)
    if (gMirroredMap.justMade && !Era::startingWithComputers()
        && (gMirroredMap.active || (gHDOptions.hdPlus && !gbRemoteOn)))
        playerHeroFaces = gMirroredMap.chosenHeroes;
    gMirroredMap.justMade = false;

    gbInNewGameSetup = 1;
    // The chosen rules can change since startup, including between
    // campaign maps. Never continue a failed start under vanilla rules.
    if (!Era::beginScenario(false)) {
        gbInNewGameSetup = false;
        Era::endScenario();
        return false;
    }
    Era::tableHeroes();

    RandomizeHeroPool();

    numPlayers = kNumPlayers;
    numDeadPlayers = 0;
    if (gameType == GAME_TYPE_DEFAULT || gbInCampaign) {
        iGameType = GAME_TYPE_SOD;
        if (gbInCampaign) {
            if (sCampaign.getCurrentCampaign() < CAMPAIGN_AB)
                iGameType = GAME_TYPE_ROE;
            else if (sCampaign.getCurrentCampaign() < CAMPAIGN_CRAG)
                iGameType = GAME_TYPE_AB;
        }
    } else {
        iGameType = gameType;
    }

    if (playerHeroFaces != NULL) {
        for (i = 0; i < kNumPlayers; ++i) {
            if ((player[i].IsHuman() || Era::startingWithComputers())
                && sMapHeader.PlayerSlotAttributes[i].GenerateHero
                && playerHeroFaces[i] != eHeroNone) {
                THeroID HeroID = playerHeroFaces[i];
                // Retail bug: load_map below fills this table again from the
                // map header, so the hero you chose counts as free once more.
                // A random hero of the map, or a computer player in an
                // earlier slot (CreateTownHeroes), can then get the same
                // hero, and both players have that hero in their lists.
                heroAllocInfo[HeroID] = static_cast<i8>(i);
                if (gpGame->sSetup.startingHero[i] == eHeroNone)
                    gpGame->sSetup.startingHero[i] = HeroID;
            }
        }
    }

    // Retail bug: A map read failure does not stop new-game setup.
    // The local port must stop before scripts or AI see a partial world.
    if (!load_map(mapFile) && Era::installed()) {
        gbInNewGameSetup = false;
        Era::endScenario();
        return false;
    }
    Era::startMemory();
    Era::applyRestrictions(false);
    Era::readInstructions();

    for (i = 0; i < kNumPlayers; ++i) {
        player[i].color = static_cast<i8>(i);
        player[i].numTowns = 0;
        player[i].currTown = NO_TOWN_ID;
        player[i].numHeroes = 0;
        player[i].currHero = eHeroNone;
    }

    clear_event_records();
    InitRandomArtifacts();
    ProcessRandomObjects();
    RandomizeEvents();
    RandomizeHolyGrail();
    ProcessOnMapTowns();
    AI_examine_map();
    if (campaignContext != NULL)
        gpGame->sCampaign.DoPreLoadCustomization();
    if (!ProcessOnMapHeroes() ||
        (campaignContext && !campaignContext->convert_placeholders()) ||
        !CreateTownHeroes(playerHeroFaces)) {
        gbInNewGameSetup = false;
        Era::endScenario();
        return false;
    }

    for (i = 0; i < worldMap.m_quests.size(); ++i)
        worldMap.m_quests[i]->update();

    std::fill_n(playerDead, sizeof(playerDead), false);
    for (i = 0; i < kNumPlayers; ++i)
        playerDead[i] = player[i].numHeroes == 0 && player[i].numTowns == 0;

    week = 1;
    set_recruits();

    ValidateVictoryLossConditions(true);

    if (gbInCampaign && sCampaign.getCurrentCampaign() == CAMPAIGN_YOG) {
        // In this campaign Yog occupies Solmyr's hero slot.
        hero* campaignHero = GetHero(eHeroSolmyr);
        if (campaignHero->get_artifact(eArtifactSlotSpellbook).type
            != eArtifactNone)
            campaignHero->remove_artifact(eArtifactSlotSpellbook);
        if (sCampaign.get_scenario_id() == GAME_SCENARIO_2)
            campaignHero->GiveArtifact(eArtifactAngelicAlliance, false, false);
    }

    for (i = 0; i < kNumPlayers; ++i) {
        if (!playerDead[i]) {
            if (player[i].IsHuman()) {
                player[i].personality = hero::AI_PERSONALITY_HUMAN;
                memcpy(player[i].resources,
                       gInitResourcesHuman[sSetup.difficulty],
                       sizeof(player[i].resources));
                if (is_tutorial)
                    memcpy(player[i].resources,
                           tutorial_resources,
                           sizeof(player[i].resources));
            } else {
                player[i].personality = computer_personality(
                    sMapHeader.PlayerSlotAttributes[i].AIStrategy);
                memcpy(player[i].resources,
                       gInitResourcesComputer[sSetup.difficulty],
                       sizeof(player[i].resources));
            }

            if (!gbInCampaign) {
                i32 temp = ArtifactGoldResource[i];
                bool hasHero = true;
                if (GetHero(player[i].heroes[0]) == NULL)
                    hasHero = false;
                if (temp == NEW_MAP_BONUS_RANDOM) {
                    if (hasHero)
                        temp = Random(NEW_MAP_BONUS_ARTIFACT, NEW_MAP_BONUS_RESOURCE);
                    else
                        temp = Random(NEW_MAP_BONUS_GOLD, NEW_MAP_BONUS_RESOURCE);
                }
                // The bonus of a mirrored pair is the first one's.
                const bool twin = gMirroredMap.active && TMirroredMap::IsTwin(i);
                if (twin)
                    temp = gpGame->sSetup.startingBonus[i - MIRROR_TWIN];
                gpGame->sSetup.startingBonus[i] =
                    static_cast<i8>(temp);

                switch (temp) {
                case NEW_MAP_BONUS_ARTIFACT: {
                    THeroID HeroID = gpGame->sSetup.startingHero[i];
                    if (HeroID == eHeroNone)
                        HeroID = player[i].heroes[0];
                    if (HeroID == eHeroNone)
                        break;
                    hero* curr_hero = GetHero(HeroID);
                    if (curr_hero != NULL) {
                        static TArtifact pairArtifacts[kNumPlayers / MIRROR_COPIES];
                        if (!twin)
                            pairArtifacts[i / MIRROR_COPIES] =
                                GetRandomArtifactId(ArtifactClassTreasure);
                        curr_hero->GiveArtifact(pairArtifacts[i / MIRROR_COPIES]);
                    }
                    break;
                }
                case NEW_MAP_BONUS_GOLD:
                    player[i].resources[GOLD] += Random(5, 10) * 100;
                    break;
                case NEW_MAP_BONUS_RESOURCE: {
                    i32 extraRes = Random(3, 6);
                    switch (sSetup.alignment[i]) {
                    case eTownCastle:
                    case eTownNecropolis:
                    case eTownStronghold:
                    case eTownFortress:
                        extraRes = Random(5, 10);
                        player[i].resources[WOOD] += extraRes;
                        player[i].resources[ORE] += extraRes;
                        break;
                    case eTownRampart:
                        player[i].resources[CRYSTAL] += extraRes;
                        break;
                    case eTownTower:
                        player[i].resources[GEMS] += extraRes;
                        break;
                    case eTownInferno:
                    case eTownConflux:
                        player[i].resources[MERCURY] += extraRes;
                        break;
                    case eTownDungeon:
                        player[i].resources[SULFUR] += extraRes;
                        break;
                    case eTownNeutral:
                    case kNumTownTypes:
                        // The initial resource roll is still consumed.
                        break;
                    }
                    break;
                }
                }
            }

            if (sSetup.handicap[i]) {
                for (i32 j = 0; j < NUM_RESOURCES; ++j) {
                    player[i].resources[j] = static_cast<i32>(
                        player[i].resources[j]
                        * (sSetup.handicap[i] == NEW_MAP_HANDICAP_MILD ? 0.85 : 0.7));
                }
            }
        }
    }

    if (campaignContext != NULL)
        campaignContext->setup_map();

    SetupAdjacentMons();
    SetupNewRumour();

    SetMarketArtifacts();

    // OnAfterErmInstructions (9 wog, line 167) precedes PI (new game
    // difficulty, line 4099). The players and their holdings are known,
    // but NewMap has not returned and the adventure map is not drawn yet.
    Era::setupReady();

    // Setting up the map (random objects, events, the starting heroes)
    // records events of its own, which are not moves of any player. The
    // HD edition drops them before play starts; in the game the first
    // replay and save carry them.
    if (gHDOptions.active)
        clear_event_records();

    gbInNewGameSetup = 0;
    if (gbRemoteOn)
        Era::firstDay();

    if (gMirroredMap.active)
        gMirroredMap.MirrorPlayers();
    return true;
}

// The map file stays open throughout start_map.
bool game::NewMap(const char* mapPath, const char* mapName,
                  THeroID* playerHeroFaces, type_game_type gameType)
{
    // A restart uses the same short path and filename as the first start.
    const std::string tutorial = compareIgnoringCase(mapName, "Zutorial.tut") == 0
            && compareIgnoringCase(mapPath, "maps") == 0
        ? Era::tutorialFolder() : std::string();
    strcpy(gText, tutorial.empty() ? mapPath : tutorial.c_str());
    strcat(gText,
           "\\");
    strcat(gText, mapName);

    try {
        TGzFile mapFile(
            gText, "rb");
        if (!start_map(mapFile, playerHeroFaces, NULL, gameType))
            return false;
    } catch (const TGzFile::TOpenFailure&) {
        return false;
    }
    gMirroredMap.MirrorObjects();
    return true;
}

// In a network game the first human to play and the local viewer can
// differ. Separate masks identify each player.
void game::SetupFirstPlayer()
{
    i32 startingPos = -1;
    for (startingPos = 0; startingPos < kNumPlayers; ++startingPos) {
        if (IsHuman(startingPos))
            break;
    }

    giCurPlayer = startingPos;
    gpCurPlayer = &player[giCurPlayer];
    giCurPlayerBit = static_cast<u8>(1 << giCurPlayer);

    i32 localPlayer = GetLocalPlayerGamePos();
    giCurWatchPlayerBit = static_cast<u8>(1 << localPlayer);
    giCurWatchPlayer = localPlayer;
    g_playerTurn = giCurPlayer;
}

// A hero unable to learn the offered spell or secondary skill gets
// this primary skill instead. Leave a map-authored primary award intact.
static void RandomizeScholar(NewmapCell* cell)
{
    if (cell->GetScholarAward() != const_scholar_primary_skill) {
        cell->SetScholar(cell->GetScholarAward(),
            TPrimarySkill(Random(ePriSkillAttack, ePriSkillKnowledge)),
            cell->GetScholarSecondarySkill(), cell->GetScholarSpell());
    }
}

// Unreachable.
// For an uncustomized artifact the game consumes a draw, then forces a
// free price. The skill, purchase and guard branches cannot run.
static void RandomizeArtifact(NewmapCell* cell)
{
    i16 i;
    MapArtifactInfo* artifact_info;
    i32 value;
    i32 possible_guards;
    i32 guard_value;
    TCreatureType creature;
    if (cell->IsCustomized())
        return;
    artifact_info = &cell->artifact_info;
    i = Random(0, 99);
    i = 0;
    if (i < 48) {
        artifact_info->price = const_free_artifact;
    } else if (i < 54) {
        artifact_info->price = const_artifact_requires_wisdom;
    } else if (i < 60) {
        artifact_info->price = const_artifact_requires_leadership;
    } else if (i < 80) {
        switch (akArtifactTraits[cell->objectIndex].m_class) {
        case ArtifactClassTreasure:
            artifact_info->price = const_artifact_costs_2000;
            break;
        case ArtifactClassMinor:
            artifact_info->price = const_artifact_costs_2500;
            break;
        default:
            artifact_info->price = const_artifact_costs_3000;
        }
        artifact_info->resource_price = EGameResource(Random(WOOD, GEMS));
    } else {
        value = akArtifactTraits[cell->objectIndex].m_cost;
        possible_guards = 0;
        creature = kNumCreatureTypes;
        if (gpGame->iGameType == GAME_TYPE_ROE)
            creature = kNumRoECreatureTypes;
        while ((creature = TCreatureType(creature - 1)) >= 0) {
            if (akCreatureTypeTraits[creature].AI_value > value)
                continue;
            if (akCreatureTypeTraits[creature].level < 0)
                continue;
            possible_guards++;
        }
        if (possible_guards == 0) {
            artifact_info->price = const_free_artifact;
            return;
        }
        possible_guards = Random(1, possible_guards);
        creature = kNumCreatureTypes;
        if (gpGame->iGameType == GAME_TYPE_ROE)
            creature = kNumRoECreatureTypes;
        while ((creature = TCreatureType(creature - 1)) >= 0) {
            if (akCreatureTypeTraits[creature].AI_value > value)
                continue;
            if (akCreatureTypeTraits[creature].level < 0)
                continue;
            possible_guards--;
            if (possible_guards == 0)
                break;
        }
        guard_value = akCreatureTypeTraits[creature].AI_value;
        artifact_info->guard = creature;
        artifact_info->price = const_artifact_defended;
        artifact_info->guard_qty = (value + guard_value / 2) / guard_value;
    }
}

// Refugee camps get a new creature and one week's growth at map setup
// and again each week.
static void randomizeRefugeeCamp(NewmapCell* cell)
{
    TCreatureType creature = TCreatureType(gpGame->GetRandomMonster(0, kNumCreatureLevels - 1));
    cell->objectIndex = creature;
    cell->extraInfo = akCreatureTypeTraits[creature].growthRate;
}

static void RandomizeSeaChest(NewmapCell* cell)
{
    i32 i = Random(0, 99);
    if (i < 20) {
        cell->sea_chest_info.reward = const_sea_chest_nothing;
    }
    else if (i < 90) {
        cell->sea_chest_info.reward = const_sea_chest_gold;
    }
    else {
        cell->sea_chest_info.reward = const_sea_chest_artifact;
        cell->sea_chest_info.artifact =
            gpGame->GetRandomArtifactId(ArtifactClassTreasure);
    }
}

static void RandomizeShrine(NewmapCell* cell, const i32 level)
{
    SpellID spell = cell->shrine_info.spell;
    if (spell == eSpellNone) {
        spell = gpGame->GetRandomSpell(level);
        cell->shrine_info.spell = spell;
    }
    cell->shrine_info.visited_bits = 0;
}

// Roll the resource reward even when the wagon will be empty or
// contain an artifact. This also consumes the two resource draws.
static void randomize_wagon(NewmapCell* cell)
{
    i32 i = Random(0, 99);
    // The amount is drawn first: Visual C++ 6.0 computes the last argument first.
    i16 amount = static_cast<i16>(Random(2, 5));
    cell->SetWagon(EGameResource(Random(WOOD, GEMS)), amount);
    if (i < 10) {
        cell->EmptyWagon();
    }
    else if (i < 50) {
        TArtifact artifact = gpGame->GetRandomArtifactId(
            ArtifactClassTreasure | ArtifactClassMinor);
        cell->SetWagon(artifact);
    }
}

static void RandomizeWiseTree(i16 id, NewmapCell* cell)
{
    cell->tree_info.id = id;
    cell->tree_info.visited_bits = 0;
    cell->tree_info.price = WiseTreePrices(
        Random(const_tree_wants_nothing, const_tree_price_count - 1));
}

// Chests store gold in units of 500. The tutorial roll of 60 always
// lands in the 1,500-gold band.
void RandomizeTreasure(ExtraInfoUnion* cell, bool placed)
{
    i32 i = Random(0, 99);
    if (gpGame->is_tutorial)
        i = 60;
    if (i >= 95) {
        // A placed chest also works on maps which forbid every artifact.
        const i32 id = placed ? Era::randomArtifact(ArtifactClassTreasure)
                              : gpGame->GetRandomArtifactId(ArtifactClassTreasure);
        if (!placed || id >= 0) {
            cell->treasure_info.artifact = TArtifact(id);
            cell->treasure_info.is_artifact = true;
            return;
        }
        i = Random(0, 94);
    }
    cell->treasure_info.is_artifact = false;
    cell->treasure_info.gold_amount = i < 32 ? 2 : i < 64 ? 3 : 4;
}

static void randomize_tomb(NewmapCell* cell)
{
    i32 i = Random(0, 99);
    i32 level;
    if (i < 30) {
        level = ArtifactClassTreasure;
    }
    else if (i < 80) {
        level = ArtifactClassMinor;
    }
    else if (i < 95) {
        level = ArtifactClassMajor;
    }
    else {
        level = ArtifactClassRelic;
    }
    cell->set_tomb(gpGame->GetRandomArtifactId(level));
}

static void randomize_pyramid(NewmapCell* cell)
{
    std::vector<SpellID> possibleSpells;
    SpellID spell;
    for (spell = eSpellSummonBoat; spell < kNumSpells; spell = SpellID(spell + 1)) {
        if (akSpellTraits[spell].m_school != const_invalid_school
            && akSpellTraits[spell].m_level == PYRAMID_SPELL_LEVEL
            && !gpGame->m_spellDisabledInfo[spell])
            possibleSpells.push_back(spell);
    }

    // Retail bug: If the map disables every eligible spell, this draws
    // from an empty vector and then indexes it.
    spell = possibleSpells[Random(0, possibleSpells.size() - 1)];
    cell->set_pyramid(true, spell);
    cell->clear_visited_bits();
}

// Draw four skills without replacement. Each draw is an index among
// the remaining enabled skills, so the inner loop skips clear bits.
void game::randomize_university(NewmapCell* cell)
{
    type_university university;
    std::bitset<kNumSecSkills> availableSkills;
    i32 i;
    for (i = 0; i < kNumSecSkills; ++i)
        availableSkills[i] = !gpGame->m_ssDisabled[i];
    Era::limitStudies(cell, availableSkills);

    i32 availableCount = availableSkills.count();
    for (i32 slot = 0; slot < UNIVERSITY_SKILL_COUNT; ++slot) {
        // Retail bug: a map may leave fewer than four secondary skills
        // allowed. The search then finds none and runs past the last skill.
        i32 choice = Random(0, availableCount - 1);
        for (i = 0; ; ) {
            for (; !availableSkills[i]; ++i)
                ;
            if (choice == 0)
                break;
            --choice;
            ++i;
        }

        university.skills[slot] = TSecondarySkill(i);
        availableSkills[i] = false;
        --availableCount;
    }

    cell->university_info.visited_bits = 0;
    cell->university_info.index = university_pool.size();
    university_pool.push_back(university);
}

// An empty mask allows all skills before the scenario bans are applied.
// If no choices survive, the hut offers no skill.
static void randomize_witch_hut(NewmapCell* cell)
{
    i32 i;
    std::bitset<kNumSecSkills> possibleSkills(cell->extraInfo);
    i32 count;
    cell->extraInfo = 0;
    if (possibleSkills.none())
        possibleSkills = ~std::bitset<kNumSecSkills>();

    for (i = 0; i < kNumSecSkills; ++i)
        possibleSkills[i] = possibleSkills[i]
            && !gpGame->m_ssDisabled[i];

    count = possibleSkills.count();
    if (count > 0) {
        count = Random(1, count);
        for (i = 0; i < kNumSecSkills; ++i) {
            if (possibleSkills[i]) {
                if (--count <= 0)
                    break;
            }
        }
        cell->set_witch_skill(TSecondarySkill(i));
    }
    else {
        cell->set_witch_skill(eSecSkillNone);
    }
}

// The radius gives a square around the proposed Grail position. Clip
// each side to the allowed map area, then count the diggable cells on
// the chosen level. Try the other level only if that count is zero.
//
// On a W by W map, tile coordinates are zero-based. Both ends count.
//
//          x = 10                        W-10
//   y = 9    +----------------------------+
//            |                +-----+     |
//            |                |  @  |     |    @ = proposed location
//            |                +-----+     |    inner square before
//            |                            |    clipping = 2r + 1 tiles
//   W-9      +----------------------------+
void game::RandomizeHolyGrail()
{
    i32 x;
    i32 y;
    i32 i;

    if (ultimateRadius == 0 && ultimateX != -1) {
        ultimateValid = 1;
        return;
    }

    if (ultimateX == -1) {
        if (numObelisks > 0) {
            ultimateX = MAP_WIDTH / 2;
            ultimateY = MAP_HEIGHT / 2;
            ultimateZ = Random(1, GetNumMapLevels()) - 1;
            ultimateRadius = g_defaultGrailRadius;
        } else {
            return;
        }
    }

    i32 numValidCells = 0;
    i32 ultimateXLow = ultimateX - ultimateRadius;
    i32 ultimateXHigh = ultimateX + ultimateRadius;
    i32 ultimateYLow = ultimateY - ultimateRadius;
    i32 ultimateYHigh = ultimateY + ultimateRadius;

    if (ultimateXLow < 10)
        ultimateXLow = 10;
    if (ultimateXHigh > MAP_WIDTH - 10)
        ultimateXHigh = MAP_WIDTH - 10;
    if (ultimateYLow < 9)
        ultimateYLow = 9;
    // Retail bug: the upper y bound uses MAP_WIDTH (maps are square).
    if (ultimateYHigh > MAP_WIDTH - 9)
        ultimateYHigh = MAP_WIDTH - 9;

    for (i32 z = 0; z < GetNumMapLevels(); ++z) {
        for (x = ultimateXLow; x <= ultimateXHigh; ++x) {
            for (y = ultimateYLow; y <= ultimateYHigh; ++y) {
                NewmapCell* tempCell =
                    worldMap.cell(x, y, ultimateZ);
                if (tempCell->is_diggable())
                    ++numValidCells;
            }
        }
        if (numValidCells > 0)
            break;
        ultimateZ = 1 - ultimateZ;
    }

    // Retail bug: with no diggable cell in range this rolls random(0, -1),
    // and on a one-level map the level has been flipped to 1 by then.
    i = Random(0, numValidCells - 1);
    numValidCells = 0;
    for (x = ultimateXLow; x <= ultimateXHigh; ++x) {
        for (y = ultimateYLow; y <= ultimateYHigh; ++y) {
            NewmapCell* tempCell = worldMap.cell(x, y, ultimateZ);
            if (tempCell->is_diggable()) {
                if (numValidCells == i) {
                    ultimateX = static_cast<i16>(x);
                    ultimateY = static_cast<i16>(y);
                    ultimateValid = 1;
                    return;
                }
                ++numValidCells;
            }
        }
    }
}

void game::InitRandomArtifacts()
{
    std::copy(reservedArtifactInfo,
              reservedArtifactInfo + sizeof(reservedArtifactInfo), artifactAllocInfo);

    i32 x;
    i32 y;
    i32 z;
    for (z = 0; z < GetNumMapLevels(); ++z) {
        for (x = 0; x < MAP_WIDTH; ++x) {
            for (y = 0; y < MAP_HEIGHT; ++y) {
                NewmapCell* tempCell = worldMap.cell(x, y, z);
                if (tempCell->type == ARTIFACT && tempCell->is_trigger &&
                    u32(tempCell->objectIndex) < kNumArtifacts)
                    artifactAllocInfo[tempCell->objectIndex] = true;
            }
        }
    }
}

// Each unpaired gate takes the nearest available partner on the other
// level. Discard the fractional distance before comparing. If two gates
// tie, the one scanned first wins.
//
// Offset in tiles from A, projecting both levels onto the same map
//
//   A . . B    AB = 3
//   . . . C    AC = sqrt(10), also counted as 3
//
// The reverse index is set at the same time, so neither partner can
// be picked again.
void game::match_underground_gates()
{
    i32 i;
    i32 j;
    type_point current_gate;
    type_point exit_point;
    i32 closest;
    i32 distance;
    i32 best_distance = 0;

    for (i = 0; i + 1 < underground_gates.size(); ++i) {
        if (underground_gate_exits[i] >= 0)
            continue;

        current_gate = underground_gates[i];
        closest = -1;
        for (j = i + 1; j < underground_gates.size(); ++j) {
            if (underground_gate_exits[j] >= 0)
                continue;

            exit_point = underground_gates[j];
            if (exit_point.z == current_gate.z)
                continue;
            distance = static_cast<i32>(sqrt(static_cast<double>(
                (current_gate.x - exit_point.x)
                    * (current_gate.x - exit_point.x)
                + (current_gate.y - exit_point.y)
                    * (current_gate.y - exit_point.y))));
            if (closest >= 0 && distance >= best_distance)
                continue;
            closest = j;
            best_distance = distance;
        }

        if (closest >= 0) {
            underground_gate_exits[i] = closest;
            underground_gate_exits[closest] = i;
        }
    }
}

// Visit each trigger tile in row order, one level at a time. Some
// objects store their reward in the tile. Others store an index into
// a pool populated during this same pass.
void game::RandomizeEvents()
{
    i32 id;
    i32 x;
    i32 y;
    i32 z;
    i32 i;
    NewmapCell* tempCell;
    u32 numTrainingGround = 0;
    u32 numDefenseTower = 0;
    u32 numGardenOfRevelation = 0;
    u32 numMercCamp = 0;
    u32 numPowerSchool = 0;
    u32 numTreeOfKnowledge = 0;
    u32 numLibrary = 0;
    u32 numArena = 0;
    u32 numMagicSchool = 0;
    u32 numWarSchool = 0;
    u32 numMysticalGarden = 0;
    u32 furtherObelisks = 0;
    u32 numMagicSpring = 0;
    u32 numDeadGuy = 0;
    u32 numLeanTo = 0;
    u32 numWhirlpool = 0;

    for (z = 0; z < GetNumMapLevels(); ++z) {
        for (y = 0; y < MAP_HEIGHT; ++y) {
            for (x = 0; x < MAP_WIDTH; ++x) {
                tempCell = worldMap.cell(x, y, z);
                if (!tempCell->is_trigger)
                    continue;

                switch (tempCell->type) {
                case ARENA:
                    {
                        tempCell->extraInfo = numArena++;
                    }
                    break;

                case ARTIFACT:
                    RandomizeArtifact(tempCell);
                    break;

                case BLACK_BOX:
                    {
                        if (static_cast<i16>(tempCell->extraInfo) < 0) {
                            switch (0 - static_cast<i16>(tempCell->extraInfo)) {
                            case g_blackBoxRandomAny:
                                {
                                    tempCell->extraInfo = GetRandomArtifactId(
                                        ArtifactClassTreasure | ArtifactClassMinor
                                        | ArtifactClassMajor);
                                }
                                break;
                            case g_blackBoxRandomTreasure:
                                {
                                    tempCell->extraInfo =
                                        GetRandomArtifactId(ArtifactClassTreasure);
                                }
                                break;
                            case g_blackBoxRandomMinor:
                                {
                                    tempCell->extraInfo =
                                        GetRandomArtifactId(ArtifactClassMinor);
                                }
                                break;
                            case g_blackBoxRandomMajor:
                                {
                                    tempCell->extraInfo =
                                        GetRandomArtifactId(ArtifactClassMajor);
                                }
                                break;
                            case g_blackBoxRandomRelic:
                                {
                                    tempCell->extraInfo =
                                        GetRandomArtifactId(ArtifactClassRelic);
                                }
                                break;
                            }
                        }
                    }
                    break;

                case BLACK_MARKET:
                    {
                        TBlackMarket thisMarket;
                        thisMarket.artifacts[0] =
                            GetRandomArtifactId(ArtifactClassTreasure);
                        thisMarket.artifacts[1] =
                            GetRandomArtifactId(ArtifactClassTreasure);
                        thisMarket.artifacts[2] =
                            GetRandomArtifactId(ArtifactClassTreasure);
                        thisMarket.artifacts[3] =
                            GetRandomArtifactId(ArtifactClassMinor);
                        thisMarket.artifacts[4] =
                            GetRandomArtifactId(ArtifactClassMinor);
                        thisMarket.artifacts[5] =
                            GetRandomArtifactId(ArtifactClassMinor);
                        thisMarket.artifacts[6] =
                            GetRandomArtifactId(ArtifactClassMajor);
                        BlackMarkets.push_back(thisMarket);
                        tempCell->extraInfo = BlackMarkets.size() - 1;
                    }
                    break;

                case CAMPFIRE:
                    {
                        tempCell->extraInfo = Random(4, 6) << 4;
                        tempCell->extraInfo |= Random(WOOD, GEMS);
                    }
                    break;

                case CREATURE_BANK:
                    {
                        tempCell->creature_bank_info.visited_bits = 0;
                        tempCell->creature_bank_info.index =
                            creature_banks.size();
                        tempCell->creature_bank_info.empty = 0;
                        type_creature_bank bank;
                        initialize_creature_bank(bank, tempCell->objectIndex);
                        creature_banks.push_back(bank);
                        Era::updateBankPicture(*tempCell);
                    }
                    break;

                case CREATURE_GENERATOR_1:
                    {
                        id = GetGeneratorId(x, y, z);
                        ClaimGenerator(id, generatorPool[id].get_owner());
                    }
                    break;

                case CREATURE_GENERATOR_2:
                    {
                        sprintf(gText,
                                language::Tr("map.error.generator_2"),
                                x, y, z);
                        platform::showNotice(NULL, gText,
                            language::Tr("map.error.generator.title"), platform::noticePlain);
                    }
                    break;

                case CREATURE_GENERATOR_3:
                    {
                        sprintf(gText,
                                language::Tr("map.error.generator_3"),
                                x, y, z);
                        platform::showNotice(NULL, gText,
                            language::Tr("map.error.generator.title"), platform::noticePlain);
                    }
                    break;

                case CREATURE_GENERATOR_4:
                    {
                        id = GetGeneratorId(x, y, z);
                        ClaimGenerator(id, generatorPool[id].get_owner());
                    }
                    break;

                case DEAD_GUY:
                    {
                        if (Random(0, 99) < 20) {
                            tempCell->SetSkeleton(
                                numDeadGuy, true,
                                GetRandomArtifactId(ArtifactClassTreasure
                                                    | ArtifactClassMinor));
                        }
                        else {
                            tempCell->SetSkeleton(numDeadGuy, false,
                                                  eArtifactNone);
                        }
                        ++numDeadGuy;
                    }
                    break;

                case DEFENSE_TOWER:
                    {
                        tempCell->extraInfo = numDefenseTower++;
                    }
                    break;

                case DERELICT_SHIP:
                    {
                        tempCell->creature_bank_info.visited_bits = 0;
                        tempCell->creature_bank_info.index =
                            creature_banks.size();
                        tempCell->creature_bank_info.empty = 0;
                        type_creature_bank bank;
                        initialize_creature_bank(bank,
                                                 const_derelict_bank);
                        creature_banks.push_back(bank);
                        Era::updateBankPicture(*tempCell);
                        break;
                    }

                case SEPULCHER:
                    {
                        tempCell->creature_bank_info.visited_bits = 0;
                        tempCell->creature_bank_info.index =
                            creature_banks.size();
                        tempCell->creature_bank_info.empty = 0;
                        type_creature_bank bank;
                        initialize_creature_bank(bank,
                                                 const_sepulcher_bank);
                        creature_banks.push_back(bank);
                        Era::updateBankPicture(*tempCell);
                        break;
                    }

                case SHIPWRECK:
                    {
                        tempCell->creature_bank_info.visited_bits = 0;
                        tempCell->creature_bank_info.index =
                            creature_banks.size();
                        tempCell->creature_bank_info.empty = 0;
                        type_creature_bank bank;
                        initialize_creature_bank(bank,
                                                 const_shipwreck_bank);
                        creature_banks.push_back(bank);
                        Era::updateBankPicture(*tempCell);
                        break;
                    }

                case DRAGON_CITY:
                    {
                        tempCell->creature_bank_info.visited_bits = 0;
                        tempCell->creature_bank_info.index =
                            creature_banks.size();
                        tempCell->creature_bank_info.empty = 0;
                        type_creature_bank bank;
                        initialize_creature_bank(bank,
                                                 const_dragon_bank);
                        creature_banks.push_back(bank);
                        Era::updateBankPicture(*tempCell);
                        break;
                    }

                case FLOTSAM:
                    {
                        tempCell->extraInfo = Random(FLOTSAM_NOTHING, FLOTSAM_LARGE);
                    }
                    break;

                case FOUNTAIN_OF_FORTUNE:
                    {
                        i32 luck_bonus = Random(
                            FOUNTAIN_LUCK_NONE, FOUNTAIN_LUCK_PLUS_3);
                        if (luck_bonus == FOUNTAIN_LUCK_NONE) {
                            tempCell->fountain_of_fortune_info.luck_bonus = FOUNTAIN_LUCK_CURSED;
                        }
                        else {
                            tempCell->fountain_of_fortune_info.luck_bonus = luck_bonus;
                        }
                        tempCell->clear_visited_bits();
                    }
                    break;

                case GARDEN_OF_REVELATION:
                    {
                        tempCell->extraInfo = numGardenOfRevelation++;
                    }
                    break;

                case GARRISON:
                    {
                        garrison* g = GetGarrison(tempCell->extraInfo);
                        ClaimGarrison(tempCell->extraInfo, g->playerOwner);
                    }
                    break;

                case LEAN_TO:
                    {
                        EGameResource resType = EGameResource(Random(WOOD, GEMS));
                        u8 resQty = static_cast<u8>(Random(1, 5));
                        tempCell->SetLeanTo(numLeanTo, resQty, resType);
                        ++numLeanTo;
                    }
                    break;

                case LIBRARY:
                    {
                        tempCell->extraInfo = numLibrary++;
                    }
                    break;

                case LIGHTHOUSE:
                    {
                        // Lighthouses share the mine pool.
                        worldMap.cell(x, y, z)->extraInfo = GetMineId(x, y, z);
                    }
                    break;

                case LITH_ONEWAY_ENTRANCE:
                    // On a mirrored map the entrances of a color can lead
                    // to each other, so they are listed among its exits.
                    if (gMirroredMap.active && tempCell->objectIndex >= 0
                        && tempCell->objectIndex < MONOLITH_POOL_COUNT) {
                        tempCell->extraInfo = lith_exits[tempCell->objectIndex].size();
                        lith_exits[tempCell->objectIndex].push_back(type_point(x, y, z));
                    }
                    break;

                case LITH_ONEWAY_EXIT:
                    {
                        if (u32(tempCell->objectIndex) >= MONOLITH_POOL_COUNT) {
                            Era::report("Unknown one-way monolith exit color");
                            break;
                        }
                        tempCell->extraInfo = lith_exits[tempCell->objectIndex].size();
                        lith_exits[tempCell->objectIndex].push_back(type_point(x, y, z));
                    }
                    break;

                case UNDERGROUND_GATE:
                    tempCell->extraInfo = underground_gates.size();
                    underground_gates.push_back(type_point(x, y, z));
                    underground_gate_exits.push_back(-1);
                    break;

                case LITH_TWOWAY:
                    tempCell->extraInfo = addLith(tempCell->objectIndex, type_point(x, y, z));
                    break;

                case MAGIC_SCHOOL:
                    {
                        tempCell->extraInfo = numMagicSchool++;
                    }
                    break;

                case MAGIC_SPRING:
                    {
                        // Adjacent triggers share the same spring. The left
                        // tile was processed first in this row.
                        if (x > 0
                                && worldMap.cell(x - 1, y, z)->type == MAGIC_SPRING
                                && worldMap.cell(x - 1, y, z)->is_trigger) {
                            tempCell->extraInfo =
                                worldMap.cell(x - 1, y, z)->extraInfo;
                        }
                        else {
                            tempCell->SetMagicSpring(numMagicSpring, true);
                            ++numMagicSpring;
                        }
                    }
                    break;

                case MERC_CAMP:
                    {
                        tempCell->extraInfo = numMercCamp++;
                    }
                    break;

                case MINE:
                    {
                        id = GetMineId(x, y, z);
                        if (minePool[id].is_abandoned) {
                            minePool[id].m_guards.armies[0] = eCreatureTroglodyte;
                            minePool[id].m_guards.numTroops[0] = Random(100, 200);
                        }
                        ClaimMine(id, minePool[id].playerOwner,
                                  const_initialization_action);
                    }
                    break;

                case MONSTER:
                    {
                        if ((tempCell->extraInfo & 0xfff) == 0) {
                            tempCell->monster_info.qty =
                                GetRandomNumTroops(tempCell->GetCreatureType());
                        }
                    }
                    break;

                case MYSTICAL_GARDEN:
                    {
                        tempCell->SetGarden(numMysticalGarden,
                                        Random(0, 1) ? GOLD : GEMS);
                        ++numMysticalGarden;
                    }
                    break;

                case OBELISK:
                    {
                        if (gpGame->numObelisks < MAX_OBELISKS_ON_MAP) {
                            tempCell->extraInfo = gpGame->numObelisks;
                            gpGame->numObelisks++;
                        } else if (Era::plugins()) {
                            // "Extended Object Limits.era" 0x10002EF0: number 49 shares the entry
                            // of the first one.
                            tempCell->extraInfo = furtherObelisks++ % MAX_OBELISKS_ON_MAP;
                        }
                    }
                    break;

                case POWER_SCHOOL:
                    {
                        tempCell->extraInfo = numPowerSchool++;
                    }
                    break;

                case PYRAMID:
                    randomize_pyramid(tempCell);
                    break;

                case REFUGEE_CAMP:
                    {
                        randomizeRefugeeCamp(tempCell);
                    }
                    break;

                case RESOURCE:
                    {
                        switch (tempCell->objectIndex) {
                        case WOOD:
                        case ORE:
                        case GOLD:
                            {
                                if (tempCell->custom_resource_info.qty == 0) {
                                    tempCell->custom_resource_info.qty = Random(5, 10);
                                }
                            }
                            break;
                        default:
                            {
                                if (tempCell->custom_resource_info.qty == 0) {
                                    tempCell->custom_resource_info.qty = Random(3, 6);
                                }
                            }
                            break;
                        }
                    }
                    break;

                case SCHOLAR:
                    RandomizeScholar(tempCell);
                    break;

                case SEA_CHEST:
                    RandomizeSeaChest(tempCell);
                    break;

                case SHIPWRECK_SURVIVOR:
                    {
                        i = Random(0, 99);
                        if (i < 55) {
                            tempCell->extraInfo =
                                GetRandomArtifactId(ArtifactClassTreasure);
                        }
                        else if (i < 75) {
                            tempCell->extraInfo =
                                GetRandomArtifactId(ArtifactClassMinor);
                        }
                        else if (i < 95) {
                            tempCell->extraInfo =
                                GetRandomArtifactId(ArtifactClassMajor);
                        }
                        else {
                            tempCell->extraInfo =
                                GetRandomArtifactId(ArtifactClassRelic);
                        }
                    }
                    break;

                case SHIPYARD:
                    {
                        // Force the ownership change so ClaimShipyard also
                        // adds the yard to the player's list.
                        if (tempCell->shipyard_info.owner != NO_PLAYER) {
                            i32 new_owner = tempCell->shipyard_info.owner;
                            tempCell->shipyard_info.owner = NO_PLAYER;
                            ClaimShipyard(type_point(x, y, z), new_owner);
                        }
                    }
                    break;

                case SHRINE1:
                    RandomizeShrine(tempCell, Era::shrineLevel(tempCell, g_shrineLevelOne));
                    break;

                case SHRINE2:
                    RandomizeShrine(tempCell, g_shrineLevelTwo);
                    Era::chooseShrineSpell(tempCell);
                    break;

                case SHRINE3:
                    RandomizeShrine(tempCell, g_shrineLevelThree);
                    break;

                case TRAINING_GROUNDS:
                    {
                        tempCell->extraInfo = numTrainingGround++;
                    }
                    break;

                case TREASURE_CHEST:
                    RandomizeTreasure(tempCell);
                    break;

                case TREE_OF_KNOWLEDGE:
                    RandomizeWiseTree(static_cast<i16>(numTreeOfKnowledge++), tempCell);
                    break;

                case UNIVERSITY:
                    randomize_university(tempCell);
                    break;

                case WAGON:
                    randomize_wagon(tempCell);
                    break;

                case WAR_SCHOOL:
                    {
                        tempCell->extraInfo = numWarSchool++;
                    }
                    break;

                case WARRIOR_TOMB:
                    randomize_tomb(tempCell);
                    break;

                case WATER_WHEEL:
                    tempCell->set_wheel_gold(g_firstWeekWheelGold);
                    tempCell->clear_visited_bits();
                    break;

                case WHIRLPOOL:
                    {
                        // Retail bug: this takes the lowest object here. If
                        // magic terrain lies under the whirlpool, the offsets
                        // are the terrain's, the tiles get wrong IDs and the
                        // whirlpool may not work.
                        NewmapCell::TObjectCell* thisObj = &tempCell->ObjectCellList[0];
                        // CellX and CellY count left and up from the object's
                        // bottom-right anchor. All trigger tiles share an ID
                        // from the tile at offset (2,1) and each keeps its
                        // own position in whirlpools.
                        //
                        //   (2,1)  (1,1)  (0,1)   <- shared ID at (2,1)
                        //   (2,0)  (1,0)  (0,0)   <- object anchor at (0,0)
                        //
                        // A whirlpool can hang over the map edge. The HD
                        // edition moves the cell it reads back onto the map:
                        // the anchor first, then the shared tile. The game
                        // reads the cell its sum gives, which can lie on the
                        // far side of the next row. Where the sum falls
                        // outside the map cells, which the original read
                        // past, every build moves the cell.
                        if (thisObj->CellX == g_whirlpoolTriggerXOffset
                            && thisObj->CellY == g_whirlpoolTriggerYOffset) {
                            tempCell->extraInfo = numWhirlpool++;
                        }
                        else {
                            i32 cellX = thisObj->CellX;
                            i32 cellY = thisObj->CellY;
                            if (gHDOptions.active
                                || !worldMap.names_cell(
                                       x + cellX - g_whirlpoolTriggerXOffset,
                                       y + cellY - g_whirlpoolTriggerYOffset, z)) {
                                if (x + cellX >= MAP_WIDTH)
                                    cellX = MAP_WIDTH - 1 - x;
                                if (y + cellY >= MAP_HEIGHT)
                                    cellY = MAP_HEIGHT - 1 - y;
                                if (x + cellX - g_whirlpoolTriggerXOffset < 0)
                                    cellX = g_whirlpoolTriggerXOffset - x;
                                if (y + cellY - g_whirlpoolTriggerYOffset < 0)
                                    cellY = g_whirlpoolTriggerYOffset - y;
                            }
                            tempCell->extraInfo = worldMap.cell(
                                x + cellX - g_whirlpoolTriggerXOffset,
                                y + cellY - g_whirlpoolTriggerYOffset, z)->extraInfo;
                        }
                        whirlpools.push_back(type_point(x, y, z));
                    }
                    break;

                case WINDMILL:
                    {
                        // The amount is drawn first (see randomize_wagon).
                        i32 amount = Random(g_windmillMinAmount, g_windmillMaxAmount);
                        tempCell->set_windmill(EGameResource(Random(MERCURY, GEMS)), amount);
                        tempCell->clear_visited_bits();
                    }
                    break;

                case WITCH_HUT:
                    randomize_witch_hut(tempCell);
                    break;
                default:
                    // Other map objects keep their initial event data.
                    break;
                }
            }
        }
    }
    // Complete both sides of the route before making the map available.
    match_underground_gates();
}

// The game type limits which heroes and artifacts can appear. The file
// format determines which disabled-item masks follow the map header.
// A set bit excludes an item. Each mask starts on a new byte.
//
//   format   artifacts      spells        secondary skills
//     14         -             -                 -
//     21    129 bits (17 B)    -                 -
//     28    144 bits (18 B)   70 bits (9 B)     28 bits (4 B)
//
// An excluded spell also rules out artifacts that teach it.
bool game::load_map(TAbstractFile& mapFile)
{
    if (sMapHeader.Read(&mapFile, sCampaign.get_scenario_id()) < 0 ||
        !NewfullMap::canPlaySize(sMapHeader.Size)) {
        return false;
    }

    applyMapHeaderAvailability();
    SetMapSize(sMapHeader.Size, sMapHeader.Size);

    if (iGameType < GAME_TYPE_AB) {
        for (THeroID heroId = kNumRoEHeroes; heroId < kNumHeroes;
             heroId = THeroID(heroId + 1)) {
            heroAllocInfo[heroId] = hero::HERO_AVAILABILITY_RESERVED;
        }
    }

    // Retail bug: Rebuilding the table here discards the reservation
    // made for an artifact victory condition. The artifact is excluded
    // only if a later rule or its traits also exclude it.
    TArtifact artifact;
    for (artifact = eArtifactSpellbook; artifact < kNumArtifacts;
         artifact = TArtifact(artifact + 1)) {
        reservedArtifactInfo[artifact] = akArtifactTraits[artifact].m_disabled;
    }

    if (iGameType < GAME_TYPE_SOD) {
        if (iGameType < GAME_TYPE_AB) {
            artifact = TArtifact(kNumRoEArtifacts);
        } else {
            artifact = TArtifact(kNumABArtifacts);
        }
        for (; artifact < kNumArtifacts; artifact = TArtifact(artifact + 1)) {
            reservedArtifactInfo[artifact] = true;
        }
    }

    if (sMapHeader.iVersion != MAP_FORMAT_RESTORATION_OF_ERATHIA) {
        std::bitset<kNumArtifacts> disabledArtifacts;
        if (sMapHeader.iVersion != MAP_FORMAT_ARMAGEDDONS_BLADE) {
            disabledArtifacts = read_bitset<kNumArtifacts>(&mapFile);
        } else {
            for (artifact = eArtifactSpellbook; artifact < kNumArtifacts;
                 artifact = TArtifact(artifact + 1)) {
                disabledArtifacts[artifact] =
                    akArtifactTraits[artifact].m_comboType
                        != NO_ARTIFACT_COMBINATION;
            }

            std::bitset<kNumABArtifacts> serializedArtifacts = read_bitset<kNumABArtifacts>(&mapFile);
            std::copy(begin(serializedArtifacts),
                      end(serializedArtifacts),
                      begin(disabledArtifacts));
        }

        std::transform(reservedArtifactInfo, reservedArtifactInfo + kNumArtifacts,
                       begin(disabledArtifacts),
                       reservedArtifactInfo, std::logical_or<bool>());
    }

    if (sMapHeader.iVersion != MAP_FORMAT_RESTORATION_OF_ERATHIA
        && sMapHeader.iVersion != MAP_FORMAT_ARMAGEDDONS_BLADE) {
        std::bitset<kNumSpells> serializedSpells = read_bitset<kNumSpells>(&mapFile);

        for (i32 spell = 0; spell < kNumSpells; ++spell) {
            if (serializedSpells[spell]) {
                for (artifact = eArtifactSpellbook; artifact < kNumArtifacts;
                     artifact = TArtifact(artifact + 1)) {
                    if (akArtifactTraits[artifact].m_givesSpells) {
                        reservedArtifactInfo[artifact] =
                            reservedArtifactInfo[artifact]
                            || markArtifactSpells(artifact)[spell];
                    }
                }
            }
            m_spellDisabledInfo[spell] =
                serializedSpells[spell]
                || (akSpellTraits[spell].m_flags & SPELL_FLAG_DISABLED_BY_DEFAULT) != 0;
        }

        std::bitset<kNumSecSkills> serializedSkills = read_bitset<kNumSecSkills>(&mapFile);
        for (i32 skill = 0; skill < kNumSecSkills; ++skill) {
            m_ssDisabled[skill] = serializedSkills[skill];
        }
    } else {
        for (i32 spell = 0; spell < kNumSpells; ++spell) {
            m_spellDisabledInfo[spell] =
                (akSpellTraits[spell].m_flags & SPELL_FLAG_DISABLED_BY_DEFAULT) != 0;
        }
        std::fill_n(m_ssDisabled, sizeof(m_ssDisabled), false);
    }

    std::copy(m_spellDisabledInfo,
              m_spellDisabledInfo + sizeof(m_spellDisabledInfo), spellAllocInfo);

    i32 hr;
    i32 rumour_list_size;
    hr = mapFile.read(&rumour_list_size, sizeof(rumour_list_size));
    if (hr < sizeof(rumour_list_size)) {
        return false;
    }
    MapRumours.resize(rumour_list_size);
    std::vector<TRumour>::iterator rit;
    for (rit = MapRumours.begin(); rit != MapRumours.end(); ++rit) {
        std::string throwAway;
        hr = NewSMapHeader::readString(&mapFile, throwAway);
        if (hr < 0)
            return false;
        hr = NewSMapHeader::readString(&mapFile, rit->RumourText);
        if (hr < 0)
            return false;
        rit->Unavailable = 0;
    }

    if (sMapHeader.iVersion != MAP_FORMAT_RESTORATION_OF_ERATHIA
        && sMapHeader.iVersion != MAP_FORMAT_ARMAGEDDONS_BLADE) {
        for (std::map<THeroID, CMapHeaderData::t_hero_customization>::const_iterator it =
                 sMapHeader.m_heroPlayerSetups.begin();
             it != sMapHeader.m_heroPlayerSetups.end(); ++it) {
            HeroExtra* setupRecord = &heroExtraPool[it->first];
            const CMapHeaderData::t_hero_customization* headerRecord = &it->second;
            if (headerRecord->m_portrait != eHeroNone) {
                setupRecord->bCustomPortraitNumber = true;
                setupRecord->PortraitNumber = headerRecord->m_portrait;
            }
            if (!headerRecord->m_name.empty()) {
                setupRecord->bCustomName = true;
                CharacterSet::copy(setupRecord->Name, headerRecord->m_name.c_str(),
                                   sizeof(setupRecord->Name) - 1);
                setupRecord->Name[sizeof(setupRecord->Name) - 1] = 0;
            }
        }
        if (!readMapHeroSetups(&mapFile, sMapHeader.iVersion))
            return false;
    }

    for (i32 i = 0; i < MONOLITH_POOL_COUNT; ++i) {
        two_way_liths[i].clear();
        lith_exits[i].clear();
    }
    Era::clearLiths();
    whirlpools.clear();
    underground_gates.clear();
    underground_gate_exits.clear();
    m_monsterLinks.clear();

    return worldMap.Read(&mapFile, sMapHeader.Size, sMapHeader.HasTwoLayers,
                         sMapHeader.iVersion) >= 0;
}

// The hero settings in a scenario and a hero placed on the map share
// these two records. Counts in the file are wider than the destination.
bool HeroExtra::readMapSkills(TAbstractFile* file)
{
    i32 count;
    if (file->read(&count, sizeof(count)) != sizeof(count) || u32(count) > kNumSecSkillsPerHero)
        return false;
    u8 skills[kNumSecSkillsPerHero][2];
    const u32 size = count * sizeof(skills[0]);
    if (file->read(skills, size) != size)
        return false;
    i32 i;
    for (i = 0; i < count; ++i)
        if (skills[i][0] >= kNumSecSkills)
            return false;
    for (i = 0; i < count; ++i) {
        secondarySkill[i] = skills[i][0];
        secondarySkillLevel[i] = skills[i][1];
    }
    NumSecondarySkills = count;
    bCustomSecondarySkills = true;
    return true;
}

static bool readMapItems(TAbstractFile* file, i32 version, type_artifact* items, i32 count)
{
    for (i32 i = 0; i < count; ++i) {
        i16 id;
        if (version == MAP_FORMAT_RESTORATION_OF_ERATHIA) {
            i8 original;
            if (file->read(&original, 1) != 1)
                return false;
            id = original;
        } else if (file->read(&id, sizeof(id)) != sizeof(id))
            return false;
        if (id < eArtifactNone || id >= kNumArtifactTypes)
            return false;
        items[i] = type_artifact(TArtifact(id));
    }
    return true;
}

bool HeroExtra::readMapArtifacts(TAbstractFile* file, i32 version)
{
    // Shadow of Death and WoG use the fifth miscellaneous slot. A placed
    // hero's custom equipment can replace a longer set from the header.
    const i32 slots = version >= MAP_FORMAT_SHADOW_OF_DEATH ? kNumArtifactSlots : kNumRoEArtifactSlots;
    type_artifact worn[kNumArtifactSlots], carried[HERO_BACKPACK_CAPACITY];
    i16 count;
    if (!readMapItems(file, version, worn, slots) || file->read(&count, sizeof(count)) != sizeof(count) ||
        u32(count) > HERO_BACKPACK_CAPACITY || !readMapItems(file, version, carried, count))
        return false;
    worn[eArtifactSlotWarMachine4] = eArtifactCatapult;
    const bool clearUnused = Era::plugins();
    std::copy(worn, worn + (clearUnused ? kNumArtifactSlots : slots), artifacts);
    std::copy(carried, carried + (clearUnused ? HERO_BACKPACK_CAPACITY : count), backpack);
    numInBackpack = static_cast<u8>(count);
    bCustomArtifacts = true;
    return true;
}

// Each hero has a presence byte. An absent hero keeps the defaults set
// in SetupOrigData. Present records have a flag for each optional field.
// Sex is always read, with -1 meaning unchanged.
bool game::readMapHeroSetups(TAbstractFile* mapFile, i32 mapVersion)
{
    for (THeroID heroId = eHeroGier; heroId < kNumHeroes;
         heroId = THeroID(heroId + 1)) {
        char present;
        if (mapFile->read(&present, 1) != 1)
            return false;
        if (!present)
            continue;

        HeroExtra* heroRecord = &heroExtraPool[heroId];

        char flag;
        if (mapFile->read(&flag, 1) != 1)
            return false;
        if (flag) {
            if (mapFile->read(&heroRecord->Experience, sizeof(i32)) != sizeof(i32))
                return false;
            heroRecord->m_customExperience = true;
        }

        if (mapFile->read(&flag, 1) != 1 || (flag && !heroRecord->readMapSkills(mapFile)))
            return false;
        if (mapFile->read(&flag, 1) != 1 || (flag && !heroRecord->readMapArtifacts(mapFile, mapVersion)))
            return false;

        if (mapFile->read(&flag, 1) != 1)
            return false;
        if (flag) {
            if (NewSMapHeader::readString(mapFile, heroRecord->m_biography) < 0)
                return false;
            heroRecord->m_hasCustomBiography = true;
        }

        char sex;
        if (mapFile->read(&sex, 1) != 1)
            return false;
        if (sex != MAP_HERO_DEFAULT_SEX)
            heroRecord->m_sex = sex;

        if (mapFile->read(&flag, 1) != 1)
            return false;
        if (flag) {
            heroRecord->m_customSpells = true;
            u8 spellMask[(kNumSpells + 7) / 8];
            if (mapFile->read(spellMask, sizeof(spellMask)) != sizeof(spellMask))
                return false;
            for (i32 spell = 0; spell < kNumSpells; ++spell) {
                heroRecord->m_spells[spell] =
                    (spellMask[spell / 8] & (1 << (spell % 8))) != 0;
            }
        }

        if (mapFile->read(&flag, 1) != 1)
            return false;
        if (flag) {
            if (mapFile->read(heroRecord->m_primarySkills, kNumPrimarySkills) != kNumPrimarySkills)
                return false;
            heroRecord->m_customPrimarySkills = true;
        }
    }
    return true;
}

// Scenario targets and saved targets have different layouts. The map
// stores a hero's position so the game can resolve the placed hero.
//
//   Objective                 RoE map   AB or SoD map   current save
//   Acquire artifact          byte      short           byte
//   Transport artifact ID     byte      byte            byte
//   Accumulate creature ID    byte      short           byte
//   Defeat hero               x,y,z     x,y,z           ID byte
//   Lose hero                 x,y,z     x,y,z           ID short
//
// Each coordinate is one byte. Version 16 saves keep the lost hero's
// position instead of its ID.
i32 NewSMapHeader::readVictoryCondition(char type, TAbstractFile* infile)
{
    m_victoryCondition.AllowNormalVictory = read_uchar(infile) != 0;
    m_victoryCondition.AppliesToComputer = read_uchar(infile) != 0;

    switch (type) {
    case eVCAquireArtifact: {
        if (iVersion == MAP_FORMAT_RESTORATION_OF_ERATHIA) {
            m_victoryCondition.ArtifactNum =
                static_cast<TArtifact>(read_uchar(infile));
        } else {
            m_victoryCondition.ArtifactNum =
                static_cast<TArtifact>(read_short(infile));
        }
        break;
    }

    case eVCAccumulateCreature: {
        if (iVersion == MAP_FORMAT_RESTORATION_OF_ERATHIA) {
            m_victoryCondition.CreatureType = TCreatureType(read_uchar(infile));
        } else {
            m_victoryCondition.CreatureType = TCreatureType(read_short(infile));
        }
        m_victoryCondition.NumCreatures = read_long(infile);
        break;
    }

    case eVCAccumulateResource: {
        m_victoryCondition.ResourceType = read_char(infile);
        m_victoryCondition.NumResources = read_long(infile);
        break;
    }

    case eVCUpgradeTown: {
        m_victoryCondition.TownX = read_uchar(infile);
        m_victoryCondition.TownY = read_uchar(infile);
        m_victoryCondition.TownZ = read_uchar(infile);
        m_victoryCondition.HallLevel = read_char(infile);
        m_victoryCondition.CastleLevel = read_char(infile);
        break;
    }

    case eVCBuildHolyGrailStruct: {
        m_victoryCondition.TownX = read_uchar(infile);
        if (m_victoryCondition.TownX == NO_MAP_COORDINATE)
            m_victoryCondition.TownX = -1;
        m_victoryCondition.TownY = read_uchar(infile);
        if (m_victoryCondition.TownY == NO_MAP_COORDINATE)
            m_victoryCondition.TownY = -1;
        m_victoryCondition.TownZ = read_uchar(infile);
        if (m_victoryCondition.TownZ == NO_MAP_COORDINATE)
            m_victoryCondition.TownZ = -1;
        break;
    }

    case eVCDefeatHero: {
        m_victoryCondition.HeroX = read_uchar(infile);
        m_victoryCondition.HeroY = read_uchar(infile);
        m_victoryCondition.HeroZ = read_uchar(infile);
        break;
    }

    case eVCCaptureTown: {
        m_victoryCondition.TownX = read_uchar(infile);
        m_victoryCondition.TownY = read_uchar(infile);
        m_victoryCondition.TownZ = read_uchar(infile);
        break;
    }

    case eVCDefeatMonster: {
        m_victoryCondition.MonsterX = read_uchar(infile);
        m_victoryCondition.MonsterY = read_uchar(infile);
        m_victoryCondition.MonsterZ = read_uchar(infile);
        break;
    }

    case eVCFlagAllCreatureGenerators:
    case eVCFlagAllMines:
    case eVCDefeatAllMonsters:
        break;

    case eVCSurviveTime: {
        m_victoryCondition.m_numDays = read_long(infile);
        break;
    }

    case eVCTransportArtifact: {
        m_victoryCondition.ArtifactNum =
            static_cast<TArtifact>(read_uchar(infile));
        m_victoryCondition.TownX = read_uchar(infile);
        m_victoryCondition.TownY = read_uchar(infile);
        m_victoryCondition.TownZ = read_uchar(infile);
        break;
    }
    }

    gpGame->ValidateVictoryLossConditions(false);
    return 0;
}

// Only the common flags, creature and resource amounts, resource type
// and upgrade levels use checked writes. Save ignores the return value.
i32 NewSMapHeader::saveVictoryCondition(char type, TAbstractFile* outfile)
{
    i32 count;
    i32 int_buffer;
    char char_buffer;

    char_buffer = m_victoryCondition.AllowNormalVictory;
    count = outfile->write(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;

    char_buffer = m_victoryCondition.AppliesToComputer;
    count = outfile->write(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;

    switch (type) {
    case eVCAquireArtifact:
        write_uchar(outfile, m_victoryCondition.ArtifactNum);
        break;

    case eVCAccumulateCreature:
        write_uchar(outfile, m_victoryCondition.CreatureType);
        int_buffer = m_victoryCondition.NumCreatures;
        count = outfile->write(&int_buffer, sizeof(int_buffer));
        if (count < sizeof(int_buffer))
            return -1;
        break;

    case eVCAccumulateResource:
        char_buffer = m_victoryCondition.ResourceType;
        count = outfile->write(&char_buffer, sizeof(char_buffer));
        if (count < sizeof(char_buffer))
            return -1;
        int_buffer = m_victoryCondition.NumResources;
        count = outfile->write(&int_buffer, sizeof(int_buffer));
        if (count < sizeof(int_buffer))
            return -1;
        break;

    case eVCUpgradeTown:
        write_uchar(outfile, m_victoryCondition.TownX);
        write_uchar(outfile, m_victoryCondition.TownY);
        write_uchar(outfile, m_victoryCondition.TownZ);
        char_buffer = m_victoryCondition.HallLevel;
        count = outfile->write(&char_buffer, sizeof(char_buffer));
        if (count < sizeof(char_buffer))
            return -1;
        char_buffer = m_victoryCondition.CastleLevel;
        count = outfile->write(&char_buffer, sizeof(char_buffer));
        if (count < sizeof(char_buffer))
            return -1;
        break;

    case eVCBuildHolyGrailStruct:
        write_uchar(outfile, m_victoryCondition.TownX);
        write_uchar(outfile, m_victoryCondition.TownY);
        write_uchar(outfile, m_victoryCondition.TownZ);
        break;

    case eVCDefeatHero:
        write_uchar(outfile, m_victoryCondition.HeroID);
        break;

    case eVCCaptureTown:
        write_uchar(outfile, m_victoryCondition.TownX);
        write_uchar(outfile, m_victoryCondition.TownY);
        write_uchar(outfile, m_victoryCondition.TownZ);
        break;

    case eVCDefeatMonster:
        // Retail bug: the kind of monster is not saved. Load a game whose
        // goal is to defeat a monster, and the goal's text names no monster
        // or a wrong one.
        write_uchar(outfile, m_victoryCondition.MonsterX);
        write_uchar(outfile, m_victoryCondition.MonsterY);
        write_uchar(outfile, m_victoryCondition.MonsterZ);
        break;

    case eVCSurviveTime:
        write_long(outfile, m_victoryCondition.m_numDays);
        break;

    case eVCTransportArtifact:
        write_uchar(outfile, m_victoryCondition.ArtifactNum);
        write_uchar(outfile, m_victoryCondition.TownX);
        write_uchar(outfile, m_victoryCondition.TownY);
        write_uchar(outfile, m_victoryCondition.TownZ);
        break;
    }

    return 0;
}

// Saves store IDs in bytes here. Only the creature and resource
// amounts, resource type and castle level use checked reads.
i32 NewSMapHeader::loadVictoryCondition(char type, TAbstractFile* infile,
                                        i32 saveVersion)
{
    i32 count;
    i32 int_buffer;
    char char_buffer;

    m_victoryCondition.AllowNormalVictory = read_uchar(infile) != 0;
    m_victoryCondition.AppliesToComputer = read_uchar(infile) != 0;

    switch (type) {
    case eVCAquireArtifact:
        m_victoryCondition.ArtifactNum =
            static_cast<TArtifact>(read_uchar(infile));
        break;

    case eVCAccumulateCreature:
        m_victoryCondition.CreatureType = TCreatureType(read_uchar(infile));
        count = infile->read(&int_buffer, sizeof(int_buffer));
        if (count < sizeof(int_buffer))
            return -1;
        m_victoryCondition.NumCreatures = int_buffer;
        break;

    case eVCAccumulateResource:
        count = infile->read(&char_buffer, sizeof(char_buffer));
        if (count < sizeof(char_buffer))
            return -1;
        m_victoryCondition.ResourceType = char_buffer;
        count = infile->read(&int_buffer, sizeof(int_buffer));
        if (count < sizeof(int_buffer))
            return -1;
        m_victoryCondition.NumResources = int_buffer;
        break;

    case eVCUpgradeTown:
        m_victoryCondition.TownX = read_uchar(infile);
        m_victoryCondition.TownY = read_uchar(infile);
        m_victoryCondition.TownZ = read_uchar(infile);
        m_victoryCondition.HallLevel = read_char(infile);
        count = infile->read(&char_buffer, sizeof(char_buffer));
        if (count < sizeof(char_buffer))
            return -1;
        m_victoryCondition.CastleLevel = char_buffer;
        break;

    case eVCBuildHolyGrailStruct:
        m_victoryCondition.TownX = read_uchar(infile);
        if (m_victoryCondition.TownX == NO_MAP_COORDINATE)
            m_victoryCondition.TownX = -1;
        m_victoryCondition.TownY = read_uchar(infile);
        if (m_victoryCondition.TownY == NO_MAP_COORDINATE)
            m_victoryCondition.TownY = -1;
        m_victoryCondition.TownZ = read_uchar(infile);
        if (m_victoryCondition.TownZ == NO_MAP_COORDINATE)
            m_victoryCondition.TownZ = -1;
        break;

    case eVCDefeatHero:
        m_victoryCondition.HeroID = load_hero_id(infile, saveVersion);
        break;

    case eVCCaptureTown:
        m_victoryCondition.TownX = read_uchar(infile);
        m_victoryCondition.TownY = read_uchar(infile);
        m_victoryCondition.TownZ = read_uchar(infile);
        break;

    case eVCDefeatMonster:
        m_victoryCondition.MonsterX = read_uchar(infile);
        m_victoryCondition.MonsterY = read_uchar(infile);
        m_victoryCondition.MonsterZ = read_uchar(infile);
        break;

    case eVCSurviveTime:
        m_victoryCondition.m_numDays = read_long(infile);
        break;

    case eVCTransportArtifact:
        m_victoryCondition.ArtifactNum =
            static_cast<TArtifact>(read_uchar(infile));
        m_victoryCondition.TownX = read_uchar(infile);
        m_victoryCondition.TownY = read_uchar(infile);
        m_victoryCondition.TownZ = read_uchar(infile);
        break;
    }

    return 0;
}

i32 NewSMapHeader::readLossCondition(char type, TAbstractFile* infile)
{
    i32 count;
    i16 short_buffer;

    switch (type) {
    case eLCLoseTown:
        m_lossCondition.TownX = read_uchar(infile);
        m_lossCondition.TownY = read_uchar(infile);
        m_lossCondition.TownZ = read_uchar(infile);
        break;

    case eLCLoseHero:
        m_lossCondition.HeroX = read_uchar(infile);
        m_lossCondition.HeroY = read_uchar(infile);
        m_lossCondition.HeroZ = read_uchar(infile);
        break;

    case eLCTimeExpires:
        count = infile->read(&short_buffer, sizeof(short_buffer));
        if (count < sizeof(short_buffer))
            return -1;
        m_lossCondition.NumDays = short_buffer;
        break;
    }
    return 0;
}

// Save ignores this result. The day limit write checks the byte count.
// The hero ID write goes through the unchecked path.
i32 NewSMapHeader::saveLossCondition(char type, TAbstractFile* outfile)
{
    i32 count;
    i16 short_buffer;

    switch (type) {
    case eLCLoseTown:
        write_uchar(outfile, m_lossCondition.TownX);
        write_uchar(outfile, m_lossCondition.TownY);
        write_uchar(outfile, m_lossCondition.TownZ);
        break;

    case eLCLoseHero:
        write_short(outfile, m_lossCondition.HeroID);
        break;

    case eLCTimeExpires:
        short_buffer = m_lossCondition.NumDays;
        DECODE_LITTLE_ENDIAN_SHORT(short_buffer);
        count = outfile->write(&short_buffer, sizeof(short_buffer));
        if (count < sizeof(short_buffer))
            return -1;
        break;
    }
    return 0;
}

i32 NewSMapHeader::loadLossCondition(char type, TAbstractFile* infile,
                                     i32 saveVersion)
{
    i32 count;
    i16 short_buffer;

    switch (type) {
    case eLCLoseTown:
        m_lossCondition.TownX = read_uchar(infile);
        m_lossCondition.TownY = read_uchar(infile);
        m_lossCondition.TownZ = read_uchar(infile);
        break;

    case eLCLoseHero:
        if (saveVersion == SAVE_FORMAT_FIRST_ROE) {
            m_lossCondition.HeroX = read_uchar(infile);
            m_lossCondition.HeroY = read_uchar(infile);
            m_lossCondition.HeroZ = read_uchar(infile);
        } else {
            m_lossCondition.HeroID = load_hero_short_id(infile, saveVersion);
        }
        break;

    case eLCTimeExpires:
        count = infile->read(&short_buffer, sizeof(short_buffer));
        if (count < sizeof(short_buffer))
            return -1;
        m_lossCondition.NumDays = short_buffer;
        break;
    }
    return 0;
}

// In the map file the placeholder count is one byte, followed by a
// separate four-byte count for the named heroes. RoE has neither list
// and uses an eight-bit town mask.
void CMapHeaderData::TPlayerSlotAttributes::read(
    TAbstractFile* infile, i32 mapVersion)
{
    CanBeHuman = read_uchar(infile) != 0;
    CanBeComputer = read_uchar(infile) != 0;
    AIStrategy = read_char(infile);

    if (mapVersion == MAP_FORMAT_RESTORATION_OF_ERATHIA) {
        legal_alignments = read_uchar(infile);
    } else {
        if (mapVersion != MAP_FORMAT_ARMAGEDDONS_BLADE)
            read_char(infile);
        legal_alignments = read_ushort(infile);
    }

    HasRandomAlignment = read_uchar(infile) != 0;
    // A random town can be Conflux only when the installation includes AB.
    if (HasRandomAlignment)
        legal_alignments |= 1 << eTownConflux;
    if (!g_gameContextFeatures[g_installedGameContext][GAME_CONTEXT_AB])
        legal_alignments &= ~(1 << eTownConflux);

    m_hasMainTown = read_uchar(infile) != 0;
    m_mainTownType = eTownNeutral;
    if (!m_hasMainTown) {
        GenerateHero = 0;
    } else {
        if (mapVersion == MAP_FORMAT_RESTORATION_OF_ERATHIA) {
            GenerateHero = 1;
        } else {
            GenerateHero = read_uchar(infile) != 0;
            m_mainTownType = TTownType(read_char(infile));
        }
        CastleLoc.x = read_uchar(infile);
        CastleLoc.y = read_uchar(infile);
        CastleLoc.z = read_uchar(infile);
    }

    i32 count = infile->read(&hasRandomHero, sizeof(hasRandomHero));
    nonRandomHeroId = read_hero_id(infile, mapVersion);
    m_numPlaceholders = 0;
    if (nonRandomHeroId != eHeroNone) {
        nonRandomHeroCustomPortrait = read_hero_id(infile, mapVersion);
        std::string name = read_string32(infile);
        strcpy(nonRandomHeroCustomName, name.c_str());
    } else {
        nonRandomHeroCustomPortrait = eHeroNone;
        nonRandomHeroCustomName[0] = 0;
    }

    m_heroes.clear();
    if (mapVersion != MAP_FORMAT_RESTORATION_OF_ERATHIA) {
        m_numPlaceholders = read_uchar(infile);
        count = read_ulong(infile);
        i32 heroIndex;
        // Unused. The loop
        // writes the vector entries directly after resizing.
        t_hero_identity identity;
        m_heroes.resize(count);
        for (heroIndex = 0; heroIndex < count; ++heroIndex) {
            m_heroes[heroIndex].m_heroId = read_hero_id(infile, mapVersion);
            m_heroes[heroIndex].m_name = read_string32(infile);
        }
    }
}

// Read the scenario header. Load below reads the saved-game form. The
// two formats assign teams the same way.
i32 NewSMapHeader::Read(TAbstractFile* infile, i32 campaignMap)
{
    i32 count;
    char bool_buffer;
    char char_buffer;
    char enum_buffer;
    i32 x;

    Name = "";
    Description = "";

    count = infile->read(&iVersion, sizeof(iVersion));
    if (count < sizeof(iVersion))
        return -1;

    iVersion = Era::mapVersion(infile, iVersion);
    if (iVersion != game::MapVersion
        && iVersion != MAP_FORMAT_RESTORATION_OF_ERATHIA
        && iVersion != MAP_FORMAT_ARMAGEDDONS_BLADE
        && !Era::wogMap(iVersion)) {
        Name = (*GameText)[GENERAL_TEXT_OLD_MAP_FORMAT_LABEL];
        return -1;
    }

    count = infile->read(&bool_buffer, sizeof(bool_buffer));
    if (count < sizeof(bool_buffer))
        return -1;
    IsPlayable = bool_buffer != 0;

    count = infile->read(&Size, sizeof(Size));
    if (count < sizeof(Size))
        return -1;

    count = infile->read(&bool_buffer, sizeof(bool_buffer));
    if (count < sizeof(bool_buffer))
        return -1;
    HasTwoLayers = bool_buffer != 0;

    count = readString(infile, Name);
    if (count < 0)
        return -1;
    count = readString(infile, Description);
    if (count < 0)
        return -1;

    count = infile->read(&enum_buffer, sizeof(enum_buffer));
    if (count < sizeof(enum_buffer))
        return -1;
    iDifficulty = enum_buffer;

    if (iVersion != MAP_FORMAT_RESTORATION_OF_ERATHIA) {
        m_maxHeroLevel = read_uchar(infile);
    } else {
        m_maxHeroLevel = MAP_NO_HERO_LEVEL_LIMIT;
    }

    numPlayers = minNumHumanPlayers = maxNumHumanPlayers = 0;

    // Unused.
    // The player-slot readers each have their own storage.
    std::string strTemp;

    for (i32 i = 0; i < kNumPlayers; ++i) {
        PlayerSlotAttributes[i].read(infile, iVersion);
        if (PlayerSlotAttributes[i].CanBeHuman
            && !PlayerSlotAttributes[i].CanBeComputer)
            ++minNumHumanPlayers;
        if (PlayerSlotAttributes[i].CanBeHuman)
            ++maxNumHumanPlayers;
        if (PlayerSlotAttributes[i].CanBeComputer
            || PlayerSlotAttributes[i].CanBeHuman)
            ++numPlayers;
    }

    if (!minNumHumanPlayers)
        minNumHumanPlayers = 1;

    count = infile->read(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    m_victoryCondition.Type = char_buffer;
    m_victoryCondition.GameWon = false;
    m_victoryCondition.playerWinner = NO_PLAYER;
    if (char_buffer != eVCNone)
        readVictoryCondition(char_buffer, infile);

    if (gbInCampaign) {
        switch (gpGame->sCampaign.getCurrentCampaign()) {
        case CAMPAIGN_FESTIVAL:
            if (campaignMap == GAME_SCENARIO_2) {
                m_victoryCondition.Type = eVCDefeatAllMonsters;
                m_victoryCondition.AllowNormalVictory = false;
            }
            break;

        case CAMPAIGN_FOOL:
            if (campaignMap == GAME_SCENARIO_2) {
                m_victoryCondition.Type = eVCSurviveTime;
                m_victoryCondition.m_numDays = g_campaignVictoryOverrideDays;
            }
            break;

        case CAMPAIGN_FIRE:
            if (campaignMap == GAME_SCENARIO_0) {
                m_victoryCondition.Type = eVCDefeatAllMonsters;
                m_victoryCondition.AllowNormalVictory = true;
            }
            break;
        }
    }

    count = infile->read(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    m_lossCondition.Type = char_buffer;
    m_lossCondition.GameLost = false;
    m_lossCondition.playerLoser = NO_PLAYER;
    if (char_buffer != eLCNone)
        readLossCondition(char_buffer, infile);

    count = infile->read(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    numTeams = char_buffer;
    if (numTeams) {
        count = infile->read(teamInfo, sizeof(teamInfo));
        if (count < sizeof(teamInfo))
            return -1;
    } else {
        for (x = 0; x < kNumPlayers; ++x)
            teamInfo[x] = x;
    }

    if (iVersion == MAP_FORMAT_RESTORATION_OF_ERATHIA) {
        m_availableHeroes.reset();
        std::bitset<kNumRoEHeroes> AvailableHeroesMask =
            read_bitset<kNumRoEHeroes>(infile);
        std::copy(begin(AvailableHeroesMask),
                  end(AvailableHeroesMask),
                  begin(m_availableHeroes));

        if (!gbInCampaign) {
            for (i32 heroId = eHeroPasis; heroId <= eHeroGrindan; ++heroId)
                m_availableHeroes[heroId] = true;
        }
    } else {
        m_availableHeroes = read_bitset<kNumHeroes>(infile);
    }

    m_placeholders.clear();
    if (iVersion != MAP_FORMAT_RESTORATION_OF_ERATHIA) {
        if (infile->read(&count, sizeof(count)) != sizeof(count) || count < 0)
            return -1;
        while (count--) {
            u8 placeholder;
            // Victory uses every named placeholder as an index in
            // the returning-hero roster. Unnamed quotas live in the
            // player slots and do not use a sentinel in this list.
            if (infile->read(&placeholder, 1) != 1 || (placeholder >= kNumHeroes && Era::installed()))
                return -1;
            m_placeholders.push_back(static_cast<THeroID>(placeholder));
        }
    }

    m_heroPlayerSetups.clear();
    if (iVersion != MAP_FORMAT_RESTORATION_OF_ERATHIA
        && iVersion != MAP_FORMAT_ARMAGEDDONS_BLADE) {
        u32 numSetups = read_uchar(infile);
        while (numSetups > 0) {
            THeroID heroKey = static_cast<THeroID>(read_uchar(infile));
            if (u32(heroKey) >= kNumHeroes)
                return -1;

            // Custom portraits use 255 for the default. Older hero ID
            // conversions do not apply here.
            THeroID portrait = static_cast<THeroID>(read_uchar(infile));
            if (static_cast<u8>(portrait) == HERO_ID_NONE_BYTE)
                portrait = eHeroNone;

            std::string heroName = read_string32(infile);
            std::bitset<kNumPlayers> availability = read_bitset<kNumPlayers>(infile);

            m_heroPlayerSetups.insert(
                std::pair<const THeroID, t_hero_customization>(
                    heroKey,
                    t_hero_customization(portrait, heroName, availability)));
            --numSetups;
        }
    }

    char padding[kNumMapReserved];
    count = infile->read(padding, sizeof(padding));
    if (count < sizeof(padding))
        return -1;
    return 0;
}

// Set each hero's availability, then apply any per-player restrictions.
// The lobby and the map loader both call this. The loader subsequently
// rebuilds the artifact exclusions.
void game::applyMapHeaderAvailability()
{
    for (i32 heroId = 0; heroId < kNumHeroes; ++heroId) {
        if (sMapHeader.m_availableHeroes[heroId])
            heroAllocInfo[heroId] = hero::HERO_AVAILABILITY_FREE;
        else
            heroAllocInfo[heroId] = hero::HERO_AVAILABILITY_RESERVED;
    }

    for (std::map<THeroID, CMapHeaderData::t_hero_customization>::const_iterator it =
             sMapHeader.m_heroPlayerSetups.begin();
         it != sMapHeader.m_heroPlayerSetups.end(); ++it) {
        const CMapHeaderData::t_hero_customization& info = it->second;
        if (info.m_players != ~std::bitset<kNumPlayers>())
            m_heroPoolMap[it->first] = info.m_players;
    }

    switch (sMapHeader.m_victoryCondition.Type) {
    case eVCAquireArtifact:
    case eVCTransportArtifact:
        reserveArtifact(sMapHeader.m_victoryCondition.ArtifactNum);
        break;
    }
}

// The save keeps generated hero positions and resolved victory and loss
// targets. Names in the player slots use short lengths. Names in the
// custom hero records use four-byte lengths.
i32 NewSMapHeader::Save(TAbstractFile* outfile)
{
    i32 count;
    char bool_buffer;
    char char_buffer;
    u8 uchar_buffer;
    char enum_buffer;
    i8 sbyte_buffer;
    i32 i;

    count = outfile->write(&iVersion, sizeof(iVersion));
    if (count < sizeof(iVersion))
        return -1;

    bool_buffer = IsPlayable;
    count = outfile->write(&bool_buffer, sizeof(bool_buffer));
    if (count < sizeof(bool_buffer))
        return -1;

    count = outfile->write(&Size, sizeof(Size));
    if (count < sizeof(Size))
        return -1;

    bool_buffer = HasTwoLayers;
    count = outfile->write(&bool_buffer, sizeof(bool_buffer));
    if (count < sizeof(bool_buffer))
        return -1;

    count = game::saveString(outfile, Name);
    if (count < 0)
        return -1;
    count = game::saveString(outfile, Description);
    if (count < 0)
        return -1;

    enum_buffer = iDifficulty;
    count = outfile->write(&enum_buffer, sizeof(enum_buffer));
    if (count < sizeof(enum_buffer))
        return -1;

    write_uchar(outfile, m_maxHeroLevel);

    for (i = 0; i < kNumPlayers; ++i) {
        bool_buffer = PlayerSlotAttributes[i].CanBeHuman;
        count = outfile->write(&bool_buffer, sizeof(bool_buffer));
        if (count < sizeof(bool_buffer))
            return -1;

        bool_buffer = PlayerSlotAttributes[i].CanBeComputer;
        count = outfile->write(&bool_buffer, sizeof(bool_buffer));
        if (count < sizeof(bool_buffer))
            return -1;

        enum_buffer = PlayerSlotAttributes[i].AIStrategy;
        count = outfile->write(&enum_buffer, sizeof(enum_buffer));
        if (count < sizeof(enum_buffer))
            return -1;

        write_ushort(outfile,
            LITTLE_ENDIAN_SHORT(PlayerSlotAttributes[i].legal_alignments));

        bool_buffer = PlayerSlotAttributes[i].HasRandomAlignment;
        count = outfile->write(&bool_buffer, sizeof(bool_buffer));
        if (count < sizeof(bool_buffer))
            return -1;

        bool_buffer = PlayerSlotAttributes[i].GenerateHero;
        count = outfile->write(&bool_buffer, sizeof(bool_buffer));
        if (count < sizeof(bool_buffer))
            return -1;

        if (PlayerSlotAttributes[i].GenerateHero) {
            uchar_buffer = PlayerSlotAttributes[i].CastleLoc.x;
            count = outfile->write(&uchar_buffer, sizeof(uchar_buffer));
            if (count < sizeof(uchar_buffer))
                return -1;
            uchar_buffer = PlayerSlotAttributes[i].CastleLoc.y;
            count = outfile->write(&uchar_buffer, sizeof(uchar_buffer));
            if (count < sizeof(uchar_buffer))
                return -1;
            uchar_buffer = PlayerSlotAttributes[i].CastleLoc.z;
            count = outfile->write(&uchar_buffer, sizeof(uchar_buffer));
            if (count < sizeof(uchar_buffer))
                return -1;
        }

        sbyte_buffer = PlayerSlotAttributes[i].nonRandomHeroId;
        count = outfile->write(&sbyte_buffer, sizeof(sbyte_buffer));
        if (count < sizeof(sbyte_buffer))
            return -1;

        if (PlayerSlotAttributes[i].nonRandomHeroId != eHeroNone) {
            sbyte_buffer = PlayerSlotAttributes[i].nonRandomHeroCustomPortrait;
            count = outfile->write(&sbyte_buffer, sizeof(sbyte_buffer));
            if (count < sizeof(sbyte_buffer))
                return -1;

            std::string s(PlayerSlotAttributes[i].nonRandomHeroCustomName);
            count = game::saveString(outfile, s);
            if (count < 0)
                return -1;
        }
    }

    char_buffer = m_victoryCondition.Type;
    count = outfile->write(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    if (m_victoryCondition.Type != eVCNone)
        saveVictoryCondition(char_buffer, outfile);

    char_buffer = m_lossCondition.Type;
    count = outfile->write(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    if (m_lossCondition.Type != eLCNone)
        saveLossCondition(char_buffer, outfile);

    char_buffer = numTeams;
    count = outfile->write(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    if (numTeams) {
        count = outfile->write(teamInfo, sizeof(teamInfo));
        if (count < sizeof(teamInfo))
            return -1;
    }

    write_uchar(outfile, m_heroPlayerSetups.size());
    for (std::map<THeroID, t_hero_customization>::const_iterator it =
             m_heroPlayerSetups.begin();
         it != m_heroPlayerSetups.end(); ++it) {
        write_uchar(outfile, it->first);
        write_uchar(outfile, it->second.m_portrait);
        write_string32(outfile, it->second.m_name);
        write_bitset(outfile, it->second.m_players);
    }

    return 0;
}

// Saved headers gained fields in stages. The version here is the save
// format, independent of the original map version in the header.
//
//   First version    Header change
//       27           Maximum hero level
//       28           Two-byte town mask instead of one byte
//       30           Custom hero portraits and names
//       31           One player mask byte per custom hero
i32 NewSMapHeader::Load(TAbstractFile* infile, i32 saveVersion)
{
    i32 count;
    char bool_buffer;
    char char_buffer;
    u8 uchar_buffer;
    char enum_buffer;

    count = infile->read(&iVersion, sizeof(iVersion));
    if (count < sizeof(iVersion))
        return -1;

    count = infile->read(&bool_buffer, sizeof(bool_buffer));
    if (count < sizeof(bool_buffer))
        return -1;
    IsPlayable = bool_buffer != 0;

    count = infile->read(&Size, sizeof(Size));
    if (count < sizeof(Size))
        return -1;

    count = infile->read(&bool_buffer, sizeof(bool_buffer));
    if (count < sizeof(bool_buffer))
        return -1;
    HasTwoLayers = bool_buffer != 0;

    count = game::loadString(infile, Name);
    if (count < 0)
        return -1;
    count = game::loadString(infile, Description);
    if (count < 0)
        return -1;

    count = infile->read(&enum_buffer, sizeof(enum_buffer));
    if (count < sizeof(enum_buffer))
        return -1;
    iDifficulty = enum_buffer;

    if (saveVersion >= SAVE_FORMAT_MAX_HERO_LEVEL) {
        m_maxHeroLevel = read_uchar(infile);
    } else {
        m_maxHeroLevel = MAP_NO_HERO_LEVEL_LIMIT;
    }

    numPlayers = minNumHumanPlayers = maxNumHumanPlayers = 0;

    for (i32 i = 0; i < kNumPlayers; ++i) {
        count = infile->read(&bool_buffer, sizeof(bool_buffer));
        if (count < sizeof(bool_buffer))
            return -1;
        PlayerSlotAttributes[i].CanBeHuman = bool_buffer != 0;

        count = infile->read(&bool_buffer, sizeof(bool_buffer));
        if (count < sizeof(bool_buffer))
            return -1;
        PlayerSlotAttributes[i].CanBeComputer = bool_buffer != 0;

        count = infile->read(&enum_buffer, sizeof(enum_buffer));
        if (count < sizeof(enum_buffer))
            return -1;
        PlayerSlotAttributes[i].AIStrategy = enum_buffer;

        if (PlayerSlotAttributes[i].CanBeHuman
            && !PlayerSlotAttributes[i].CanBeComputer)
            ++minNumHumanPlayers;
        if (PlayerSlotAttributes[i].CanBeHuman)
            ++maxNumHumanPlayers;
        if (PlayerSlotAttributes[i].CanBeComputer
            || PlayerSlotAttributes[i].CanBeHuman)
            ++numPlayers;

        if (saveVersion < SAVE_FORMAT_EXTENDED_AB) {
            PlayerSlotAttributes[i].legal_alignments =
                read_uchar(infile);
        } else {
            PlayerSlotAttributes[i].legal_alignments =
                read_ushort(infile);
        }

        count = infile->read(&bool_buffer, sizeof(bool_buffer));
        if (count < sizeof(bool_buffer))
            return -1;
        PlayerSlotAttributes[i].HasRandomAlignment = bool_buffer != 0;

        count = infile->read(&bool_buffer, sizeof(bool_buffer));
        if (count < sizeof(bool_buffer))
            return -1;
        PlayerSlotAttributes[i].GenerateHero = bool_buffer != 0;

        if (PlayerSlotAttributes[i].GenerateHero) {
            count = infile->read(&uchar_buffer, sizeof(uchar_buffer));
            if (count < sizeof(uchar_buffer))
                return -1;
            PlayerSlotAttributes[i].CastleLoc.x = uchar_buffer;
            count = infile->read(&uchar_buffer, sizeof(uchar_buffer));
            if (count < sizeof(uchar_buffer))
                return -1;
            PlayerSlotAttributes[i].CastleLoc.y = uchar_buffer;
            count = infile->read(&uchar_buffer, sizeof(uchar_buffer));
            if (count < sizeof(uchar_buffer))
                return -1;
            PlayerSlotAttributes[i].CastleLoc.z = uchar_buffer;
        }

        PlayerSlotAttributes[i].nonRandomHeroId = load_hero_id(infile, saveVersion);
        if (PlayerSlotAttributes[i].nonRandomHeroId != eHeroNone) {
            std::string strTemp;
            PlayerSlotAttributes[i].nonRandomHeroCustomPortrait = load_hero_id(infile, saveVersion);
            game::loadString(infile, strTemp);
            strcpy(PlayerSlotAttributes[i].nonRandomHeroCustomName,
                   strTemp.c_str());
        } else {
            PlayerSlotAttributes[i].nonRandomHeroCustomPortrait =
                eHeroNone;
            PlayerSlotAttributes[i].nonRandomHeroCustomName[0] = 0;
        }
    }

    if (!minNumHumanPlayers)
        minNumHumanPlayers = 1;

    count = infile->read(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    m_victoryCondition.Type = char_buffer;
    m_victoryCondition.GameWon = false;
    m_victoryCondition.playerWinner = NO_PLAYER;
    if (char_buffer != eVCNone)
        loadVictoryCondition(char_buffer, infile, saveVersion);

    count = infile->read(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    m_lossCondition.Type = char_buffer;
    m_lossCondition.GameLost = false;
    m_lossCondition.playerLoser = NO_PLAYER;
    if (char_buffer != eLCNone)
        loadLossCondition(char_buffer, infile, saveVersion);

    count = infile->read(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    numTeams = char_buffer;
    if (numTeams) {
        count = infile->read(teamInfo, sizeof(teamInfo));
        if (count < sizeof(teamInfo))
            return -1;
    } else {
        for (i32 x = 0; x < kNumPlayers; ++x)
            teamInfo[x] = x;
    }

    m_heroPlayerSetups.clear();
    if (saveVersion >= SAVE_FORMAT_LAST_AB) {
        u32 setupCount = read_uchar(infile);
        while (setupCount > 0) {
            THeroID heroKey = static_cast<THeroID>(read_uchar(infile));

            // The custom portrait uses the same sentinel as in Read.
            THeroID portrait = static_cast<THeroID>(read_uchar(infile));
            if (static_cast<u8>(portrait) == HERO_ID_NONE_BYTE)
                portrait = eHeroNone;

            std::string strTemp = read_string32(infile);
            std::bitset<kNumPlayers> availability =
                saveVersion >= SAVE_FORMAT_FIRST_SOD
                    ? read_bitset<kNumPlayers>(infile)
                    : ~std::bitset<kNumPlayers>();

            m_heroPlayerSetups.insert(
                std::pair<const THeroID, t_hero_customization>(
                    heroKey, t_hero_customization(portrait, strTemp, availability)));
            --setupCount;
        }
    }

    return 0;
}

i32 NewSMapHeader::Get(const char* directory, const char* filename,
                       i32 campaignMap)
{
    std::string path(directory);
    path += "\\";
    path += filename;

    try {
        TGzFile infile(
            path.c_str(),
            "rb");
        if (Read(&infile, campaignMap) < 0)
            return -1;
    } catch (const TGzFile::TOpenFailure&) {
        return -1;
    }
    return 0;
}

// Scenario strings use four-byte lengths. The game treats lengths of
// 65535 or more as empty and leaves the payload in the stream.
i32 NewSMapHeader::readString(TAbstractFile* infile, std::string& s)
{
    i32 count;
    i32 size;

    count = infile->read(&size, sizeof(size));
    if (count < sizeof(size))
        return -1;

    if (size > 0 && size < 0xffff) {
        char* instr = new char[size + 1];
        memset(instr, 0, size + 1);
        // Retail bug: A short read leaks the temporary array.
        count = infile->read(instr, size);
        if (count < size)
            return -1;
        s = instr;
        delete[] instr;
    } else {
        s.erase();
    }

    return size;
}

i32 NewSMapHeader::readString(TAbstractFile* infile, MapText& text)
{
    std::string original;
    i32 size = readString(infile, original);
    text = original;
    return size;
}

// A local capture removes dwelling bonuses for both owners, transfers
// the town, then recomputes the bonuses. A remote update stops after
// changing the owner.
void game::ClaimTown(i32 townId, i32 newPlayerOwner, bool bIsRemoteMove, bool check_end_game)
{
    town* thisTown = &townPool[townId];
    i32 i;
    i32 old_owner;
    if (thisTown->playerOwner == newPlayerOwner)
        return;
    old_owner = thisTown->playerOwner;

    if (!gbInNewGameSetup && !bIsRemoteMove) {
        Era::treasury(*thisTown, newPlayerOwner, true);
        // A visible treasury dialog can run nested handlers before the
        // change of ownership. Reacquire the town if its pool moved.
        if (u32(townId) >= townPool.size() || townPool[townId].playerOwner != old_owner)
            return;
        thisTown = &townPool[townId];
        record_claim_town(townId, newPlayerOwner);
    }

    thisTown->bIsGrouped = 0;

    if (!bIsRemoteMove) {
        for (i = 0; i < generatorPool.size(); i++) {
            if (generatorPool[i].get_owner() == old_owner
                || generatorPool[i].get_owner() == newPlayerOwner)
                generatorPool[i].remove_bonus();
        }
    }

    if (thisTown->playerOwner != NO_PLAYER) {
        if (IsComputerTeam(GetTeam(thisTown->playerOwner))
            && IsHumanTeam(GetTeam(newPlayerOwner)))
            thisTown->builtThisTurn = 0;
        gpGame->GetTown(townId)->Deallocate();
    }

    thisTown->playerOwner = newPlayerOwner;
    if (bIsRemoteMove)
        return;

    thisTown->get_army().Initialize();
    if (thisTown->playerOwner != NO_PLAYER) {
        player[newPlayerOwner].towns[player[newPlayerOwner].numTowns] =
            static_cast<char>(townId);
        player[newPlayerOwner].numTowns++;

        if (check_end_game
            && sMapHeader.m_victoryCondition.IsTownCaptureTarget(thisTown)
            && sMapHeader.m_victoryCondition.CheckForTownCaptureWin())
            ::CheckEndGame(END_GAME_FORCE_NONE);

        SetVisibility(townPool[townId].mapX, townPool[townId].mapY,
                      townPool[townId].mapZ, newPlayerOwner,
                      TOWN_VISIBILITY_RADIUS, bIsRemoteMove);

        if (thisTown->townType == eTownTower) {
            if (thisTown->HasBuilding(const_watchtower, false))
                gpGame->SetVisibility(thisTown->mapX, thisTown->mapY,
                                      thisTown->mapZ, newPlayerOwner,
                                      WATCHTOWER_VISIBILITY_RADIUS, false);
            if (thisTown->HasBuilding(HOLY_GRAIL_ID, false)) {
                gpGame->SetVisibility(MAP_WIDTH / 2, MAP_HEIGHT / 2, 0,
                                      newPlayerOwner, MAP_WIDTH, false);
                if (gpGame->GetNumMapLevels() > 1)
                    gpGame->SetVisibility(MAP_WIDTH / 2, MAP_HEIGHT / 2, 1,
                                          newPlayerOwner, MAP_WIDTH, false);
            }
        }
    }

    for (i = 0; i < generatorPool.size(); i++) {
        if (generatorPool[i].get_owner() == old_owner
            || generatorPool[i].get_owner() == newPlayerOwner)
            generatorPool[i].update_bonus();
    }
}

void game::ClaimMine(i32 mineId, i32 newPlayerOwner, type_action_type action_type)
{
    mine& current_mine = minePool[mineId];
    if (newPlayerOwner >= 0 && Era::closedMine(mineId))
        return;
    type_point location(current_mine.mapX, current_mine.mapY,
                        current_mine.mapZ);

    if (action_type == const_normal_action)
        record_claim_mine(mineId, newPlayerOwner);

    current_mine.playerOwner = newPlayerOwner;
    if (current_mine.is_abandoned && Era::reassignedMines())
        Era::refreshMinePicture(mineId);
    if (newPlayerOwner != NO_PLAYER)
        SetVisibility(location.x, location.y, location.z,
                      newPlayerOwner, FLAGGED_OBJECT_VISIBILITY_RADIUS, false);

    if (action_type != const_initialization_action
        && sMapHeader.m_victoryCondition.CheckForFlaggedMineWin())
        CheckEndGame(END_GAME_FORCE_NONE);
}

void game::ClaimGenerator(i32 generatorId, i32 newPlayerOwner)
{
    generator& current_generator = generatorPool[generatorId];
    // Retail bug: the new owner is sent but not recorded. In a replay the
    // dwelling has its new flag from the start.
    CMCClaimGenerator change(generatorId, newPlayerOwner);
    SendMapChange(&change);

    current_generator.set_owner(newPlayerOwner);
    if (newPlayerOwner != NO_PLAYER) {
        type_point location(current_generator.mapX, current_generator.mapY,
                            current_generator.mapZ);
        SetVisibility(location.x, location.y, location.z,
                      newPlayerOwner, FLAGGED_OBJECT_VISIBILITY_RADIUS, false);
    }

    if (sMapHeader.m_victoryCondition.CheckForFlaggedGeneratorWin()) {
        CheckEndGame(END_GAME_FORCE_NONE);
    }
}

void game::ClaimGarrison(i32 garrisonId, i32 newPlayerOwner)
{
    garrison& current_garrison = garrisonPool[garrisonId];
    type_point location(current_garrison.mapX, current_garrison.mapY,
                        current_garrison.mapZ);
    // Retail bug: the new owner is sent but not recorded. In a replay the
    // garrison has its new flag from the start.
    CMCClaimGarrison change(garrisonId, newPlayerOwner);
    SendMapChange(&change);

    current_garrison.playerOwner = newPlayerOwner;
    if (newPlayerOwner != NO_PLAYER)
        SetVisibility(location.x, location.y, location.z,
                      newPlayerOwner, FLAGGED_OBJECT_VISIBILITY_RADIUS, false);
}

// Temporarily uncover a shipyard hidden by a visiting hero. Both players'
// shipyard lists refer to its trigger position.
void game::ClaimShipyard(type_point location, i32 newPlayerOwner)
{
    NewmapCell* cell = worldMap.cell(location.x, location.y, location.z);
    hero* this_hero = NULL;
    if (cell->type == HERO) {
        this_hero = gpGame->GetHero(cell->GetHeroId());
        this_hero->restore_cell();
    }

    if (cell->shipyard_info.owner != newPlayerOwner) {
        if (cell->shipyard_info.owner >= 0) {
            playerData* current_player = &player[cell->shipyard_info.owner];
            i32 i;
            for (i = 0; i < current_player->shipyards.size(); ++i) {
                if (current_player->shipyards[i] == location)
                    break;
            }
            if (i < current_player->shipyards.size())
                current_player->shipyards.erase(
                    current_player->shipyards.begin() + i);
        }

        if (newPlayerOwner >= 0) {
            SetVisibility(location.x, location.y, location.z,
                          newPlayerOwner, FLAGGED_OBJECT_VISIBILITY_RADIUS, false);
            player[newPlayerOwner].shipyards.push_back(location);
        }

        cell->shipyard_info.owner = newPlayerOwner;
        // Retail bug: the new owner is sent but not recorded. In a replay
        // the shipyard has its new owner from the start.
        CMCClaimShipYard change(location, newPlayerOwner);
        SendMapChange(&change);
    }

    if (this_hero) {
        this_hero->obscure_cell();
    }
}

i32 Era::upgradeTarget(const town* this_town, const hero* this_hero, i32 unit)
{
    TCreatureType armyType = TCreatureType(unit);
    TCreatureType UpgradeToType = eCreatureNone;

    // WoG (0x4C698F) also improves creatures of other towns that took a dwelling.
    if (this_town && (Era::plugins() || gpGame->get_creature_alignment(armyType) == this_town->townType)) {
        for (i32 i = DWELLING_0_ID; i <= DWELLING_6_ID; ++i) {
            if (gDwellingType[this_town->townType][i - DWELLING_0_ID]
                    == armyType
                && this_town->HasBuilding(town::UpgradedDwellingID(type_building_id(i)), true)) {
                UpgradeToType = gpGame->get_upgraded_creature_type(armyType);
                break;
            }
        }
    }

    if (this_hero) {
        const THeroSpecificAbility& ability =
            akHeroSpecificAbilities[this_hero->id];
        if (ability.m_type == eHeroAbilityCreatureUpgrade) {
            if (armyType == ability.m_creature
                || armyType == gpGame->get_upgraded_creature_type(ability.m_creature)
                || armyType == ability.m_upgradeAlternateSubject
                || armyType == gpGame->get_upgraded_creature_type(ability.m_upgradeAlternateSubject))
                UpgradeToType = TCreatureType(Era::heroUpgrade(armyType, ability.m_upgradeResult));
        }
    }

    // A town may offer paid retraining independently of hero specialties.
    return TCreatureType(Era::townUpgrade(this_town, armyType, UpgradeToType));
}

// A town's army can belong to its visiting or garrison hero. The HD
// edition then treats it as that hero's army, with the hero's upgrade
// speciality and Angelic Alliance, and offers Dismiss for a hero's army
// only when the hero is the local player's and keeps another stack. The
// game trusts the callers: Kingdom Overview offers to dismiss a visiting
// hero's last stack, and a view of another player's hero can offer
// Dismiss.
void game::ViewArmy(armyGroup& group, i32 iarmy, const hero* this_hero,
                    const town* this_town, i32 x, i32 y,
                    bool show_dismiss, bool isQuickView)
{
    if (gHDOptions.active && !this_hero && this_town) {
        if (this_town->occupyingHero != eHeroNone
            && &group == &GetHero(this_town->occupyingHero)->heroArmy)
            this_hero = GetHero(this_town->occupyingHero);
        if (this_town->garrisonHero != eHeroNone
            && &group == &GetHero(this_town->garrisonHero)->heroArmy)
            this_hero = GetHero(this_town->garrisonHero);
    }
    if (gHDOptions.active && this_hero) {
        if (this_hero->playerOwner == GetLocalPlayerGamePos())
            show_dismiss = group.GetNumArmies() > 1;
        else
            show_dismiss = false;
    }

    TCreatureType armyType = group.armies[iarmy];
    const i32 numTroops = group.numTroops[iarmy];
    bool hasAngelicAlliance = false;
    TCreatureType UpgradeToType = TCreatureType(Era::upgradeTarget(this_town, this_hero, armyType));
    if (this_town) {
        if (this_town->playerOwner >= 0)
            hasAngelicAlliance = player[this_town->playerOwner]
                                     .hasGivenArtifact(eArtifactAngelicAlliance);
    } else if (this_hero) {
        if (this_hero->playerOwner >= 0)
            hasAngelicAlliance = player[this_hero->playerOwner]
                                     .hasGivenArtifact(eArtifactAngelicAlliance);
        else
            hasAngelicAlliance =
                this_hero->IsWieldingArtifact(
                    eArtifactAngelicAlliance);
    }

    Era::UpgradeLine upgradeLine(this_town, armyType, UpgradeToType, numTroops);
    TViewArmyWindow* view_army_window = new TViewArmyWindow(
        group, iarmy, this_hero, this_town, x, y, UpgradeToType, show_dismiss,
        !isQuickView, hasAngelicAlliance);
    if (isQuickView) {
        view_army_window->QuickView();
    } else {
        const Era::StackSelection shown(&group, iarmy);
        const i32 shownPlayer = giCurPlayer;
        view_army_window->DoModal();
        i32 action = gpWindowManager->dialogReturn;
        if (Era::plugins() && (shownPlayer != giCurPlayer || !shown.current(&group, iarmy)))
            action = DIALOG_RETURN_OK;
        switch (action) {
        case TViewArmyWindow::DISMISS_ID:
            Era::dismissTroops(group, iarmy);
            break;
        case TViewArmyWindow::UPGRADE_ID: {
            i32 upgrade_cost[NUM_RESOURCES];
            get_upgrade_cost(armyType, UpgradeToType, numTroops, upgrade_cost);
            if (Era::plugins()) {
                i32 resource;
                for (resource = 0; resource < NUM_RESOURCES; ++resource)
                    if (upgrade_cost[resource] < 0 || upgrade_cost[resource] > gpCurPlayer->resources[resource])
                        break;
                if (resource != NUM_RESOURCES)
                    break;
            }
            if (!Era::Troops::train(group, iarmy, UpgradeToType))
                break;
            for (i32 i = 0; i < NUM_RESOURCES; i++)
                gpCurPlayer->resources[i] -= upgrade_cost[i];
            group.armies[iarmy] = UpgradeToType;
            break;
        }
        }
    }
    if (view_army_window)
        delete view_army_window;
}

i32 game::GetRandomNumTroops(TCreatureType whichMon)
{
    return Random(akCreatureTypeTraits[whichMon].wanderingLow,
                  akCreatureTypeTraits[whichMon].wanderingHigh);
}

void StartAITheme()
{
    char tempName[40];

    sprintf(tempName, "AITheme%d",
            Random(1, 3) - 1);
    gpSoundManager->StartMP3(tempName);
}

void game::TurnOnAIMusic()
{
    // Retail bug: only a new music track stops the sounds of map objects.
    // With the music turned off they play on through the opponents' turns.
    StartAITheme();
    gpSoundManager->m_playSounds = 0;
}

void game::TurnOffAIMusic()
{
    gpSoundManager->m_playSounds = 1;
}

static void leaveComputerScreen(bool updateRadar);

void game::saveForTurn(bool endTurnClick)
{
    if (!gpCurPlayer->IsLocalHuman() || !gConfig.AutoSave)
        return;
    if (gpAdvManager->advWindow)
        gpAdvManager->DrawRolloverText((*GameText)[GENERAL_TEXT_AUTOSAVING]);
    const std::string name = endTurnClick ? Era::autosaving(giCurPlayer) : std::string();
    const char* const autosave = name.empty() ? (*GameText)[GENERAL_TEXT_AUTOSAVE_NAME] : name.c_str();
    const bool saved = SaveGame(autosave, true, false, true, false);
    // With the mods a failed save leaves the file of an earlier turn.
    if (saved || !Era::installed())
        KeepAutosaveOfTheDay(autosave);
    if (gpAdvManager->advWindow)
        gpAdvManager->DrawRolloverText("");
}

// Each day runs two passes through the player slots. Skip eliminated
// players in both. The example uses human players 1 and 4 and computer
// players 0 and 5, with all other slots empty.
//
//   day N      human 1 -> human 4 -> computer 0 -> computer 5
//                                                        |
//                                                     PerDay
//                                                        |
//   day N+1    human 1 <---------------------------------+
void game::NextPlayer(bool endTurnClick)
{
    i32 i;
    i32 giCurPlayerSave;
    i32 iToWho;
    bool last_was_human;
    bool weekSave;

    sMapHeader.m_victoryCondition.CheckForArtifactWin();
    sMapHeader.m_victoryCondition.CheckForTotalCreatures();
    sMapHeader.m_victoryCondition.CheckForTotalResources();
    sMapHeader.m_victoryCondition.CheckForUpgradedTown();
    sMapHeader.m_victoryCondition.CheckForGrailBuildingWin();
    CheckEndGame(END_GAME_FORCE_NONE);
    if (gbGameOver)
        return;

    Era::endTurn();
    giCurPlayerSave = giCurPlayer;

    for (i = 0; i < playerData::TAVERN_RECRUIT_COUNT; ++i) {
        if (gpCurPlayer->recruits[i] != eHeroNone)
            heroPool[gpCurPlayer->recruits[i]].flags &= ~hero::HERO_FLAG_FLED_TO_TAVERN;
    }

    if (gpCurPlayer->IsLocalHuman())
        g_turnDuration.Clear();
    iCurHourGlassPhase = 0;

    saveForTurn(endTurnClick);

    if (Era::townlessDays() && gpGame->player[giCurPlayer].iDeathCountDown > 0)
        --gpGame->player[giCurPlayer].iDeathCountDown;
    gpAdvManager->DeactivateCurrTown();
    gpAdvManager->DeactivateCurrHero();

    last_was_human = player[giCurPlayer].IsHuman();
    // The solo-mode prompt follows the day change, even within a week.
    weekSave = false;
    do {
        while (++giCurPlayer < kNumPlayers) {
            // Retail bug: the humans move first and then the computers, but
            // no one records who has already moved today. If a color
            // changes from a human to the computer, it can get a second turn
            // on that day. This happens when a game is loaded or a player
            // leaves a network game.
            if (!playerDead[giCurPlayer]
                && player[giCurPlayer].IsHuman() == last_was_human)
                break;
        }
        if (giCurPlayer == kNumPlayers) {
            last_was_human = !last_was_human;
            if (last_was_human) {
                weekSave = true;
                PerDay();
                if (!gbGameOver)
                    Era::newDay();
                if (gbRemoteOn) {
                    sMapHeader.m_lossCondition.CheckForTimeLimitExpired();
                    ::CheckEndGame(END_GAME_FORCE_NONE);
                    // A network game that ends with the day change leaves
                    // player 8 current, past the end of the player table.
                    // As the HD edition does, the local player becomes
                    // current, in every build: what follows reads the
                    // current player's record.
                    if (gbGameOver) {
                        giCurPlayer = giThisGamePos;
                        gpCurPlayer = &player[giThisGamePos];
                        g_playerTurn = giThisGamePos;
                        giCurPlayerBit = 1 << giThisGamePos;
                        return;
                    }
                }
            }
            giCurPlayer = -1;
        }
    } while (giCurPlayer == -1);

    if (gbGoSolo && weekSave
        && (!gbRemoteOn || giNumHumanPlayers == 1)) {
        gpAdvManager->DrawRolloverText((*GameText)[GENERAL_TEXT_AUTOSAVING]);
        SaveGame((*GameText)[GENERAL_TEXT_AUTOSAVE_NAME], true, false, true, false);
        gpAdvManager->DrawRolloverText("");

        i32 save = gbRemoteOn;
        gbRemoteOn = 1;
        gbGoSolo = false;
        // The last step of a computer's hero is drawn, but not shown yet.
        // Retail bug: the original opens the dialog without it.
        gpWindowManager->UpdateScreen();
        NormalDialogTimeOut((*GameText)[GENERAL_TEXT_PRESS_ESC_TO_CANCEL_SOLO_MODE],
                            NORMAL_DIALOG_YESNO, 2000);
        gbRemoteOn = save;
        if (gpWindowManager->dialogReturn == DIALOG_RETURN_DECLINE) {
            gpGame->player[giSoloPos].isHuman = true;
            gpGame->player[giSoloPos].isLocal = true;
            giCurWatchPlayerBit = 1 << giSoloPos;
            gbGoSolo = false;
        } else {
            gbGoSolo = true;
        }
    }

    gpCurPlayer = &gpGame->player[giCurPlayer];
    giCurPlayerBit = 1 << giCurPlayer;

    if (gbRemoteOn && !gpCurPlayer->IsHuman()) {
        CTurnUpdateMsg msg(giCurPlayer);
        TransmitRemoteData(&msg, NET_MESSAGE_RECIPIENT_ALL, false, true);
    }
    clear_event_records(static_cast<char>(giCurPlayer));

    for (i = 0; i < player[giCurPlayer].numHeroes; ++i) {
        hero* temp = &heroPool[player[giCurPlayer].heroes[i]];
        temp->maxMobility = temp->currMobility = temp->GetMobility();
    }
    for (i = 0; i < playerData::TAVERN_RECRUIT_COUNT; ++i) {
        if (player[giCurPlayer].recruits[i] == eHeroNone)
            continue;
        hero* temp = GetHero(player[giCurPlayer].recruits[i]);
        temp->maxMobility = temp->currMobility = temp->GetMobility();
    }
    for (i = 0; i < player[giCurPlayer].numTowns; ++i) {
        town* current_town = GetTown(player[giCurPlayer].towns[i]);
        if (current_town->garrisonHero >= 0) {
            hero* current_hero = GetHero(current_town->garrisonHero);
            current_hero->maxMobility = current_hero->currMobility = current_hero->GetMobility();
            current_hero->IsSleeping = 0;
        }
    }

    if (!gpCurPlayer->IsLocalHuman()) {
        gpMouseManager->SetPointer(mouseManager::DEFAULT_WAIT_POINTER,
                                   mouseManager::DEFAULT_SET);
        gpAdvManager->HideRoute(1, 0, 1);
        TurnOnAIMusic();
        SetNoDialogMenus(0);
        gpAdvManager->OverrideBottomView(
            advManager::BVTYPE_HOLD, advManager::BOTTOM_VIEW_DEFAULT_TIME);
        ShowComputerScreen();
        bShowIt = 0;

        if (gbRemoteOn && IsHuman(giCurPlayer)) {
            bool makeOrig = false;
            gbThisNetGotAdventureControl = 0;
            iToWho = giCurPlayer;
            if (gbPlayerDrop) {
                iToWho = NET_MESSAGE_RECIPIENT_ALL;
                gbPlayerDrop = false;
            }
            if (gpGame->IsLastHuman(gpGame->GetLocalPlayerGamePos())) {
                iToWho = NET_MESSAGE_RECIPIENT_ALL;
                gbPlayerDrop = false;
                makeOrig = true;
            }
            if (!gpGame->TransmitSaveGame(iToWho, 0, true, makeOrig)
                && gbPlayerDrop) {
                // Rewind the player slot before retrying the handoff.
                gbPlayerDrop = false;
                giCurPlayer = giCurPlayerSave;
                gpCurPlayer = &gpGame->player[giCurPlayer];
                giCurPlayerBit = 1 << giCurPlayer;
                NextPlayer();
                return;
            }
            gpAdvManager->UpdateRadar(true, true, false, false, false);
            g_playerTurn = giCurPlayer;
        }
        gpAdvManager->OverrideBottomView(
            advManager::BVTYPE_NONE, advManager::BOTTOM_VIEW_DEFAULT_TIME);
    } else {
        SetNoDialogMenus(1);
        gpInputManager->Flush();
        giCurWatchPlayerBit = giCurPlayerBit;
        giCurWatchPlayer = giCurPlayer;

        if (gbBlackoutPlayer && giNumHumanPlayers > 1) {
            char sText[256];
            sprintf(sText, (*GameText)[
                        GENERAL_TEXT_PLAYER_TURN_FORMAT],
                    gpCurPlayer->GetName());
            WaitForPlayer(sText, giCurPlayer);
        }

        if (gpCurPlayer->IsLocalHuman()
            || (gbRemoteOn && gpCurPlayer->IsHuman())) {
            // WoG (0x4C752C) skips the radar update here so the next human
            // sees no map of the previous player. The network handoff at
            // 0x4C73AC and StartLocalPlayerTurn still redraw it.
            leaveComputerScreen(!Era::plugins());
        }
    }

    if (gpCurPlayer->IsLocalHuman())
        g_turnDuration.Start();
    DoNewTurn();
    if (gpCurPlayer->IsLocalHuman())
        gpAdvManager->ForceNewHover();
}

i32 game::ComputeDailyGold(i32 iWhichPlayer, bool include_silo)
{
    i32 i;
    const playerData& p = player[iWhichPlayer];
    i32 iGold = 0;

    for (i = 0; i < minePool.size(); ++i) {
        if (minePool[i].playerOwner == iWhichPlayer && minePool[i].type == GOLD)
            iGold += Era::mineYield(i,GOLD,1000);
    }

    for (i = 0; i < townPool.size(); ++i) {
        if (townPool[i].playerOwner == iWhichPlayer) {
            iGold += townPool[i].get_gold_income(include_silo);
            if (townPool[i].garrisonHero >= 0)
                iGold += GetHero(townPool[i].garrisonHero)->GetEstatesBonus();
        }
    }

    iGold += p.NumOfGivenArtifact(
                 eArtifactEndlessSackOfGold) * 1000;
    iGold += p.NumOfGivenArtifact(
                 eArtifactEndlessBagOfGold) * 750;
    iGold += p.NumOfGivenArtifact(
                 eArtifactEndlessPurseOfGold) * 500;

    for (i = 0; i < p.numHeroes; ++i)
        iGold += GetHero(p.heroes[i])->GetEstatesBonus();

    if (!IsHuman(iWhichPlayer)) {
        if (sSetup.difficulty == GAME_DIFFICULTY_EASY)
            iGold = static_cast<i32>(iGold * 0.75);
        if (sSetup.difficulty == GAME_DIFFICULTY_EXPERT)
            iGold = static_cast<i32>(iGold * 1.25);
        if (sSetup.difficulty == GAME_DIFFICULTY_IMPOSSIBLE)
            iGold = static_cast<i32>(iGold * 1.5);
    }

    if (sSetup.handicap[iWhichPlayer] == NEW_MAP_HANDICAP_MILD)
        iGold = static_cast<i32>(iGold * 0.85);
    else if (sSetup.handicap[iWhichPlayer] == NEW_MAP_HANDICAP_SEVERE)
        iGold = static_cast<i32>(iGold * 0.7);
    return iGold;
}

bool game::GrowCoverOfDarkness()
{
    if (!Era::setting(Era::World::SettingCoverOfDarkness))
        return false;
    bool changed = false;
    for (i32 i = 0; i < townPool.size(); ++i) {
        if (townPool[i].townType == eTownNecropolis
            && townPool[i].HasBuilding(const_shroud_generator, false)) {
            gpGame->ResetVisibility(townPool[i].mapX, townPool[i].mapY,
                                    townPool[i].mapZ, townPool[i].playerOwner,
                                    COVER_OF_DARKNESS_RADIUS);
            changed = true;
        }
    }
    return changed;
}

void game::ResetAllPlayerVisibility()
{
    i32 i;
    for (i = 0; i < kNumHeroes; ++i) {
        if (heroPool[i].playerOwner != NO_PLAYER) {
            SetVisibility(heroPool[i].mapX, heroPool[i].mapY, heroPool[i].mapZ,
                          heroPool[i].playerOwner, heroPool[i].GetVisibility(), false);
        }
    }

    for (i = 0; i < townPool.size(); ++i) {
        i32 range = TOWN_VISIBILITY_RADIUS;
        if (townPool[i].townType == eTownTower
            && townPool[i].HasBuilding(const_watchtower, false)) {
            range = WATCHTOWER_VISIBILITY_RADIUS;
        }

        if (townPool[i].playerOwner != NO_PLAYER) {
            SetVisibility(townPool[i].mapX, townPool[i].mapY, townPool[i].mapZ,
                          townPool[i].playerOwner, range, false);
            if (day == 1 && week == 1 && month == 1
                && townPool[i].townType == eTownTower
                && townPool[i].HasBuilding(HOLY_GRAIL_ID, false)) {
                SetVisibility(MAP_WIDTH / 2, MAP_HEIGHT / 2, 0,
                              townPool[i].playerOwner, MAP_WIDTH, false);
                if (GetNumMapLevels() > 1) {
                    SetVisibility(MAP_WIDTH / 2, MAP_HEIGHT / 2, 1,
                                  townPool[i].playerOwner, MAP_WIDTH, false);
                }
            }
        }
    }

    for (i = 0; i < minePool.size(); ++i) {
        if (minePool[i].playerOwner != NO_PLAYER) {
            SetVisibility(minePool[i].mapX, minePool[i].mapY, minePool[i].mapZ,
                          minePool[i].playerOwner,
                          FLAGGED_OBJECT_VISIBILITY_RADIUS, false);
        }
    }

    for (i = 0; i < generatorPool.size(); ++i) {
        if (generatorPool[i].get_owner() != NO_PLAYER) {
            SetVisibility(generatorPool[i].mapX, generatorPool[i].mapY,
                          generatorPool[i].mapZ, generatorPool[i].get_owner(),
                          FLAGGED_OBJECT_VISIBILITY_RADIUS, false);
        }
    }

    for (i = 0; i < garrisonPool.size(); ++i) {
        if (garrisonPool[i].playerOwner != NO_PLAYER) {
            SetVisibility(garrisonPool[i].mapX, garrisonPool[i].mapY,
                          garrisonPool[i].mapZ, garrisonPool[i].playerOwner,
                          FLAGGED_OBJECT_VISIBILITY_RADIUS, false);
        }
    }

    for (i32 z = 0; z < gpGame->GetNumMapLevels(); ++z) {
        for (i32 y = 0; y < MAP_HEIGHT; ++y) {
            for (i32 x = 0; x < MAP_WIDTH; ++x) {
                NewmapCell* tempCell = gpGame->worldMap.cell(x, y, z);
                if (tempCell->is_trigger && tempCell->type == SHIPYARD
                    && tempCell->shipyard_info.owner != NO_PLAYER) {
                    SetVisibility(x, y, z,
                                  tempCell->shipyard_info.owner,
                                  FLAGGED_OBJECT_VISIBILITY_RADIUS, false);
                }
            }
        }
    }
}

// Finish the calendar change before calculating income. On the first
// day of a month, weekly growth is applied before the monthly effect.
//
//   Sunday of week 4 -> PerWeek -> week 5 -> week 1 -> PerMonth
//                              day = 1 throughout
void game::PerDay()
{
    // A Mystic Pond yields one of four rare resources each week.
    static const EGameResource resources[4] = {
        MERCURY, SULFUR, CRYSTAL, GEMS
    };
    ++day;
    if (!gbGameOver) {
        if (day > DAY_OF_WEEK_SUNDAY) {
            day = DAY_OF_WEEK_MONDAY;
            PerWeek();
        }
        if (week > WEEKS_PER_MONTH) {
            week = 1;
            PerMonth();
        }
        if (day == DAY_OF_WEEK_MONDAY)
            Era::weekStarted();
    }

    i32 i;
    for (i = 0; i < townPool.size(); ++i) {
        if (gpGame->sSetup.difficulty >= GAME_DIFFICULTY_HARD
            || is_human_ally(townPool[i].playerOwner)
            || !townPool[i].builtThisTurn) {
            townPool[i].builtThisTurn = 0;
        } else {
            --townPool[i].builtThisTurn;
        }
    }

    for (i = 0; i < kNumHeroes; ++i) {
        hero& currHero = heroPool[i];
        currHero.flags &= ~(hero::HERO_FLAG_FLED_TO_TAVERN
                              | hero::HERO_FLAG_VISITED_MAGIC_WELL);
        currHero.disguiseLevel = eMasteryInvalid;
        currHero.flightLevel = eMasteryInvalid;
        currHero.waterWalkLevel = eMasteryInvalid;
        currHero.set_identify_level(eMasteryInvalid);
        currHero.dWalkSpellsCast = 0;
    }

    if (GrowCoverOfDarkness())
        ResetAllPlayerVisibility();

    if (day == DAY_OF_WEEK_MONDAY) {
        for (i32 town_id = 0; town_id < townPool.size(); ++town_id) {
            town& current_town = townPool[town_id];
            if (current_town.townType == eTownRampart
                && current_town.HasBuilding(const_mystic_garden, true)) {
                current_town.pond_resource = resources[Random(0, 3)];
                current_town.pond_amount = Random(1, 4);
            } else {
                current_town.pond_resource = const_no_resource;
                current_town.pond_amount = 0;
            }
        }
    }

    calculate_production();
    for (i = 0; i < kNumPlayers; ++i) {
        if (!playerDead[i]) {
            i32 (&production)[NUM_RESOURCES] = player[i].ai.turnProductionResource;
            i32 (&resources)[NUM_RESOURCES] = player[i].resources;
            for (i32 j = 0; j < NUM_RESOURCES; ++j)
                resources[j] += production[j];
        }
    }

    if (sMapHeader.m_victoryCondition.CheckForTotalResources())
        CheckEndGame(END_GAME_FORCE_NONE);

    // Refill up to the normal maximum without losing excess spell points.
    i32 iMaxMana;
    for (i = 0; i < kNumHeroes; ++i) {
        hero& currHero = heroPool[i];
        iMaxMana = currHero.GetMaxMana();
        i32 iTempMana = currHero.mana;
        iTempMana += currHero.IsWieldingArtifact(eArtifactWizardsWell) ? Era::nightMana(currHero, iMaxMana)
                                                                       : currHero.GetMysticismBonus();
        if (iTempMana > iMaxMana)
            iTempMana = iMaxMana;
        if (iTempMana > currHero.mana)
            currHero.mana = iTempMana;
    }

    for (i = 0; i < townPool.size(); ++i) {
        town* currTown = GetTown(i);
        if (currTown->HasBuilding(MAGE_GUILD_ID, true)) {
            if (currTown->occupyingHero != eHeroNone) {
                hero* currHero = GetHero(currTown->occupyingHero);
                iMaxMana = currHero->GetMaxMana();
                if (iMaxMana > currHero->mana)
                    currHero->mana = static_cast<i16>(iMaxMana);
            }
            if (currTown->garrisonHero != eHeroNone) {
                hero* currHero = GetHero(currTown->garrisonHero);
                iMaxMana = currHero->GetMaxMana();
                if (iMaxMana > currHero->mana)
                    currHero->mana = static_cast<i16>(iMaxMana);
            }
        }
    }

    bGrailAsked = false;
}

// Release unclaimed tavern heroes, except those who fled to the tavern.
void game::clear_recruits(THeroID recruits[playerData::TAVERN_RECRUIT_COUNT])
{
    i32 recruit;
    THeroID hero_id;
    hero* old_hero;

    for (recruit = 0; recruit < playerData::TAVERN_RECRUIT_COUNT; ++recruit) {
        hero_id = recruits[recruit];
        if (hero_id >= 0) {
            old_hero = GetHero(hero_id);
            if (old_hero->flags & hero::HERO_FLAG_FLED_TO_TAVERN)
                continue;
            heroAllocInfo[hero_id] = hero::HERO_AVAILABILITY_FREE;
            recruits[recruit] = eHeroNone;
        }
    }
}

// Retail bug: On exhaustion the tutorial search returns kNumHeroes.
// set_weekly_recruits tests for eHeroNone, so it accepts an index one
// past the ends of heroAllocInfo and heroPool.
static THeroID get_new_hero(THeroClass hero_class)
{
    THeroID hero_id = THeroID(0);
    for (; hero_id < kNumHeroes; hero_id = THeroID(hero_id + 1)) {
        if (gpGame->GetHero(hero_id)->hero_class == hero_class
            && gpGame->heroAllocInfo[hero_id] == hero::HERO_AVAILABILITY_FREE)
            return hero_id;
    }
    return hero_id;
}

// A weekly offer fills an empty slot and equips usable backpack items.
// The other slot's hero class is excluded from an ordinary draw.
void game::set_weekly_recruits(i32 playerPos)
{
    playerData* pPlayer = &player[playerPos];
    i32 recruit;
    THeroID hero_id;
    THeroClass excluded;
    hero* new_hero;
    i32 i;
    type_artifact artifact(eArtifactNone);

    gMirroredMap.BeginRecruits(playerPos);
    for (recruit = 0; recruit < playerData::TAVERN_RECRUIT_COUNT; ++recruit) {
        if (pPlayer->recruits[recruit] < 0) {
            if (pPlayer->recruits[1 - recruit] < 0) {
                excluded = kNumHeroClasses;
            } else {
                hero_id = pPlayer->recruits[1 - recruit];
                excluded = GetHero(hero_id)->hero_class;
            }

            if (!is_tutorial || week > 2) {
                hero_id = gMirroredMap.active
                    ? gMirroredMap.Recruit(playerPos, excluded,
                                           recruit == playerData::FIRST_RECRUIT, kNumHeroClasses)
                    : eHeroNone;
                if (hero_id == eHeroNone)
                    hero_id = GetNewHeroId(
                        playerPos, excluded, recruit == playerData::FIRST_RECRUIT,
                        kNumHeroClasses);
            } else if (week == 1) {
                hero_id = get_new_hero(eClassCleric);
            } else if (recruit == 0) {
                hero_id = get_new_hero(eClassPagan);
            } else {
                hero_id = get_new_hero(eClassHeretic);
            }

            pPlayer->recruits[recruit] = hero_id;
            if (hero_id == eHeroNone)
                continue;

            heroAllocInfo[hero_id] = hero::HERO_AVAILABILITY_RESERVED;
            new_hero = &heroPool[hero_id];
            i = HERO_BACKPACK_CAPACITY;
            while (i--) {
                artifact = new_hero->get_backpack(i);
                if (artifact.type != eArtifactNone
                    && new_hero->equip_artifact(artifact, eArtifactSlotAny))
                    new_hero->remove_backpack_artifact(i);
            }

            new_hero->mana = static_cast<i16>(new_hero->GetMaxMana());
            SetRandomHeroArmies(hero_id, false, false);
        }
    }
    gMirroredMap.EndRecruits(playerPos);
}

void game::replace_recruit(i32 playerPos, i32 recruitSlot)
{
    playerData* pPlayer = &player[playerPos];
    THeroID heroId;
    THeroClass otherClass;
    otherClass = kNumHeroClasses;
    if (pPlayer->recruits[1 - recruitSlot] != eHeroNone)
    {
        otherClass = GetHero(pPlayer->recruits[1 - recruitSlot])->hero_class;
    }

    // A hero invited in the tavern (HD edition) comes without a draw.
    heroId = gTavernInvitation.InvitedBy(playerPos);
    if (heroId == eHeroNone)
        heroId = GetNewHeroId(playerPos, otherClass, false, kNumHeroClasses);
    pPlayer->recruits[recruitSlot] = heroId;
    if (heroId == eHeroNone)
        return;
    heroAllocInfo[heroId] = hero::HERO_AVAILABILITY_RESERVED;
    heroPool[heroId].mana = static_cast<i16>(heroPool[heroId].GetMaxMana());
    SetRandomHeroArmies(heroId, false, true);
    Era::heroOffered(heroPool[heroId], playerPos);
}

// Release the old offers for every player before drawing replacements
// for the surviving players. The old shared neutral pair is gone.
void game::set_recruits()
{
    i32 i;
    for (i = 0; i < kNumPlayers; ++i)
        clear_recruits(player[i].recruits);
    for (i = 0; i < kNumPlayers; ++i) {
        if (playerDead[i])
            continue;
        set_weekly_recruits(i);
    }
}

// Choose a weekly bonus before advancing week. The normal creature
// lottery is skipped at month's end. An Inferno Grail can still override
// the result, including on the week that starts a month.
void game::PerWeek()
{
    i32 i;
    TCreatureType bonus_creature = eCreatureNone;
    TCreatureType alternate_bonus = eCreatureNone;
    i32 count;
    i32 creature;
    i32 x;
    i32 y;
    i32 z;
    NewmapCell* map_cell;
    hero* obscuring_hero;
    i32 iCount;
    i32 luck_bonus;
    hero* currHero;

    giWeekType = weekTypeNormal;
    giWeekTypeExtra = Random(0, sizeof(gWeekNames) / sizeof(gWeekNames[0]) - 1);
    i32 bonus_amount = g_creatureWeekGrowthBonus;

    if (week != WEEKS_PER_MONTH) {
        i = Random(1, g_specialWeekRollMax);
        if (i == 1) {
            giWeekType = weekTypeCreature;
            count = 0;
            if (iGameType == GAME_TYPE_ROE)
                creature = kNumRoECreatureTypes;
            else
                creature = kNumCreatureTypes;
            while (creature--) {
                if (get_creature_alignment(TCreatureType(creature)) == eTownNeutral)
                    continue;
                if (akCreatureTypeTraits[creature].level < 0)
                    continue;
                ++count;
            }

            count = GameRand() % count;
            if (iGameType == GAME_TYPE_ROE)
                creature = kNumRoECreatureTypes;
            else
                creature = kNumCreatureTypes;
            while (creature--) {
                if (get_creature_alignment(TCreatureType(creature)) == eTownNeutral)
                    continue;
                if (akCreatureTypeTraits[creature].level < 0)
                    continue;
                if (iGameType == GAME_TYPE_ROE && get_creature_alignment(TCreatureType(creature)) == eTownConflux)
                    continue;
                if (count-- <= 0)
                    break;
            }
            giWeekTypeExtra = creature;
            bonus_creature = TCreatureType(giWeekTypeExtra);
        }
    }
    // The rules may choose another creature than the lottery.
    const i32 chosen = Era::drawWeek(bonus_creature);
    if (chosen != bonus_creature) {
        giWeekType = chosen >= 0 ? weekTypeCreature : weekTypeNormal;
        giWeekTypeExtra = chosen >= 0 ? chosen : 0;
        bonus_creature = TCreatureType(chosen);
    }

    for (i = 0; i < townPool.size(); ++i) {
        if (townPool[i].townType == eTownInferno
            && townPool[i].HasBuilding(HOLY_GRAIL_ID, false)) {
            giWeekType = weekTypeInfernoGrail;
            bonus_creature = eCreatureImp;
            alternate_bonus = eCreatureFamiliar;
            bonus_amount = akCreatureTypeTraits[bonus_creature].growthRate;
            giWeekTypeExtra = bonus_creature;
            break;
        }
    }

    for (i = 0; i < townPool.size(); ++i)
        townPool[i].increase_population(
            bonus_creature, alternate_bonus, bonus_amount);

    for (i = 0; i < townPool.size(); ++i)
        townPool[i].ManaVortexFull = true;

    ++week;

    set_recruits();

    for (i = 0; i < generatorPool.size(); ++i)
        generatorPool[i].Grow(false);

    obscuring_hero = NULL;
    const NewmapCell* first_cell;
    hero* first_hero;
    for (z = 0; z < GetNumMapLevels(); ++z) {
        for (y = 0; y < MAP_HEIGHT; ++y) {
            for (x = 0; x < MAP_WIDTH; ++x) {
                map_cell = worldMap.cell(x, y, z);
                if (!map_cell->is_trigger)
                    continue;

                if (map_cell->type != HERO) {
                    obscuring_hero = NULL;
                } else {
                    obscuring_hero = GetHero(map_cell->GetHeroId());
                    obscuring_hero->restore_cell();
                }

                // On a mirrored map the four that change by chance change
                // as the one above did, which a hero may stand on.
                if (gMirroredMap.active && z == MAP_LEVEL_UNDERGROUND
                    && (map_cell->type == FOUNTAIN_OF_FORTUNE
                        || map_cell->type == MYSTICAL_GARDEN
                        || map_cell->type == REFUGEE_CAMP
                        || map_cell->type == WINDMILL)) {
                    first_cell = worldMap.cell(x, y, MAP_LEVEL_SURFACE);
                    first_hero = first_cell->is_trigger && first_cell->type == HERO
                        ? GetHero(first_cell->GetHeroId()) : NULL;
                    if (first_hero)
                        first_hero->restore_cell();
                    switch (map_cell->type) {
                    case FOUNTAIN_OF_FORTUNE:
                        map_cell->fountain_of_fortune_info.luck_bonus =
                            first_cell->fountain_of_fortune_info.luck_bonus;
                        break;
                    case MYSTICAL_GARDEN:
                        map_cell->FillGarden(first_cell->GetGardenResource());
                        break;
                    case REFUGEE_CAMP:
                        map_cell->extraInfo = first_cell->extraInfo;
                        map_cell->objectIndex = first_cell->objectIndex;
                        break;
                    default:
                        // The windmill, full again.
                        map_cell->set_windmill(first_cell->wind_mill_info.resource,
                                               first_cell->wind_mill_info.amount);
                        break;
                    }
                    if (first_hero)
                        first_hero->obscure_cell();
                    if (obscuring_hero)
                        obscuring_hero->obscure_cell();
                    continue;
                }

                switch (map_cell->type) {
                case MAGIC_SPRING:
                    map_cell->FillMagicSpring(true);
                    break;

                case MONSTER: {
                    if (map_cell->monster_info.dont_grow)
                        break;
                    // Grow in sixteenths of a creature, capped at 4,000.
                    // The fraction carries over to the next week.
                    //
                    //   extraInfo bits     30..27       11..0
                    //                      fraction     whole creatures
                    const i32 fractionBits = 4;
                    const i32 fractionMask = (1 << fractionBits) - 1;
                    const i32 growthCap = MAX_MAP_MONSTER_QUANTITY << fractionBits;
                    iCount = (map_cell->monster_info.qty << fractionBits)
                            + map_cell->monster_info.m_growthRemainder;
                    iCount += iCount / 10;
                    const i32 weeklyCount = iCount >> fractionBits;
                    if (iCount > growthCap)
                        iCount = growthCap;
                    map_cell->monster_info.qty = iCount >> fractionBits;
                    map_cell->monster_info.m_growthRemainder = iCount & fractionMask;
                    Era::reinforceBand(*map_cell, type_point(x, y, z), weeklyCount);
                    break;
                }

                case MYSTICAL_GARDEN: {
                    map_cell->FillGarden(Random(0, 1) ? GOLD : GEMS);
                    Era::dropBars(*map_cell);
                    break;
                }

                case REFUGEE_CAMP: {
                    randomizeRefugeeCamp(map_cell);
                    break;
                }

                case WATER_WHEEL: {
                    map_cell->set_wheel_gold(g_weeklyWheelGold);
                    break;
                }

                case WINDMILL: {
                    // The amount is drawn first (see randomize_wagon).
                    i32 amount = Random(g_windmillMinAmount, g_windmillMaxAmount);
                    map_cell->set_windmill(EGameResource(Random(MERCURY, GEMS)), amount);
                    Era::dropBars(*map_cell);
                    break;
                }

                case FOUNTAIN_OF_FORTUNE: {
                    luck_bonus = Random(FOUNTAIN_LUCK_NONE, FOUNTAIN_LUCK_PLUS_3);
                    if (luck_bonus == FOUNTAIN_LUCK_NONE)
                        map_cell->fountain_of_fortune_info.luck_bonus = FOUNTAIN_LUCK_CURSED;
                    else
                        map_cell->fountain_of_fortune_info.luck_bonus = luck_bonus;
                    break;
                }
                default:
                    // Other objects have no weekly update.
                    break;
                }

                if (obscuring_hero)
                    obscuring_hero->obscure_cell();
            }
        }
    }

    for (i = 0; i < kNumHeroes; ++i) {
        currHero = &heroPool[i];
        if (currHero->flags & hero::HERO_FLAG_VISITED_STABLES)
            currHero->flags -= hero::HERO_FLAG_VISITED_STABLES;
    }

    SetupNewRumour();
    GiveTroopsToNeutralTowns();

    SetSummoningGenerators();
}

// A creature month doubles the matching town population, unless an
// Inferno Grail dictated the month. Plague removes one week's growth
// before halving the remaining population.
void game::PerMonth()
{
    // Ordinary creature months draw from these twelve entries.
    static const i8 giMonType[] = {
        eCreatureSerpentFly, eCreatureGriffin, eCreatureCentaur,
        eCreatureApprenticeGremlin, eCreatureHobgoblin, eCreatureGog,
        eCreatureTroglodyte, eCreatureHarpy, eCreaturePrimitiveLizardman,
        eCreaturePegasus, eCreatureGoblinWolfRider, eCreatureWight
    };
    const i32 NUM_CREATURE_MONTH_CREATURES = sizeof(giMonType) / sizeof(giMonType[0]);
    i32 i;
    i32 j;
    i32 growth;
    town* currTown;
    i32 x;
    i32 y;
    i32 z;
    NewmapCell* tempCell;

    ++month;
    i = Random(1, g_monthRollMax);
    if (giWeekType == weekTypeInfernoGrail) {
        giMonthType = g_monthEffectCreature;
        giMonthTypeExtra = eCreatureImp;
    } else if (i <= g_monthNormalRollMax || is_tutorial) {
        giMonthType = g_monthEffectNormal;
        giMonthTypeExtra = Random(0, sizeof(gMonthNames) / sizeof(gMonthNames[0]) - 1);
    } else if (i <= g_monthCreatureRollMax) {
        giMonthType = g_monthEffectCreature;
        giMonthTypeExtra = giMonType[Random(0, NUM_CREATURE_MONTH_CREATURES - 1)];
    } else {
        giMonthType = g_monthEffectPlague;
    }
    if (Era::plainMonth()) {
        giMonthType = g_monthEffectNormal;
        giMonthTypeExtra = 0;
    }

    for (i = 0; i < townPool.size(); ++i) {
        // Retail bug: The inclusive bound checks one extra slot. Its
        // building ID is MAX_BUILDING_TYPE. A normal town has no such
        // building, so get_growth_rate returns zero.
        for (j = 0; j <= TOWN_DWELLING_SLOTS; ++j) {
            currTown = GetTown(i);
            if (currTown->get_growth_rate(j) > 0) {
                if (giMonthType == g_monthEffectCreature
                    && giWeekType != weekTypeInfernoGrail
                    && gDwellingType[currTown->townType][j]
                       == giMonthTypeExtra) {
                    currTown->population[j] *= 2;
                }

                if (giMonthType == g_monthEffectPlague) {
                    growth = currTown->get_growth_rate(j);
                    currTown->population[j] -= growth;
                    if (currTown->population[j] < 0)
                        currTown->population[j] = 0;
                    currTown->population[j] = currTown->population[j] >> 1;
                }
            }
        }
    }

    if (giMonthType == g_monthEffectCreature) {
        const TCreatureType creature = TCreatureType(giMonthTypeExtra);
        // On a mirrored map a stack above gets a twin below, and none comes
        // where something below stands in the way of it.
        const i32 levels = gMirroredMap.active ? i32(MAP_LEVELS_SURFACE_ONLY) : GetNumMapLevels();
        for (z = 0; z < levels; ++z) {
            // Retail bug: The width bounds y and the height bounds x.
            // Maps are square.
            for (y = 0; y < MAP_WIDTH; ++y) {
                for (x = 0; x < MAP_HEIGHT; ++x) {
                    tempCell = worldMap.cell(x, y, z);
                    if (gMirroredMap.active
                        && worldMap.cell(x, y, MAP_LEVEL_UNDERGROUND)->is_trigger)
                        continue;
                    if (tempCell->is_trigger || !tempCell->Passable)
                        continue;
                    if (tempCell->GroundSet == eTerrainWater
                        || tempCell->GroundSet == eTerrainRock
                        || tempCell->type == EVENT)
                        continue;
                    if (Random(1, g_monthMonsterSpawnRollMax) != 1)
                        continue;

                    // Retail bug: the new monsters are not recorded. A
                    // replay shows them from the start, before their month
                    // begins.
                    InsertObject(x, y, z, RANDOM_MONSTER, creature, 0);
                    tempCell->monster_info.qty = 2 * GetRandomNumTroops(creature);
                    tempCell->monster_info.disposition =
                        Random(1, g_monthMonsterDispositionMax);
                    if (gMirroredMap.active) {
                        InsertObject(x, y, MAP_LEVEL_UNDERGROUND, MONSTER, creature, 0);
                        worldMap.cell(x, y, MAP_LEVEL_UNDERGROUND)->extraInfo =
                            tempCell->extraInfo;
                    }
                }
            }
        }
        SetupAdjacentMons();
    }

    SetMarketArtifacts();
    gpAdvManager->CompleteDraw(false);
}

// Pick a creature in the inclusive level range. Exclude siege weapons
// and the arrow tower before filtering by product and campaign.
//
// Retail bug: An empty result gives Random(0, -1) and the final scan
// runs past the end of the bitset.
TCreatureType game::GetRandomMonster(i32 minLevel, i32 maxLevel)
{
    std::bitset<kNumCreatureTypes> monsterOk;
    monsterOk.set();

    if (iGameType == GAME_TYPE_ROE) {
        std::fill(begin(monsterOk) + kNumRoECreatureTypes,
                  end(monsterOk), false);
    } else {
        monsterOk[eCreatureAzureDragon] = false;
        monsterOk[eCreatureCrystalDragon] = false;
        monsterOk[eCreatureFaerieDragon] = false;
        monsterOk[eCreatureRustDragon] = false;
        monsterOk[eCreatureEnchanter] = false;
        monsterOk[eCreatureSharpshooter] = false;
        if (gbInCampaign) {
            if (sCampaign.getCurrentCampaign() >= CAMPAIGN_CRAG) {
                monsterOk[eCreaturePixie] = false;
                monsterOk[eCreatureSprite] = false;
                monsterOk[eCreaturePsychicElemental] = false;
                monsterOk[eCreatureMagicElemental] = false;
                monsterOk[eCreatureIceElemental] = false;
                monsterOk[eCreatureMagmaElemental] = false;
                monsterOk[eCreatureStormElemental] = false;
                monsterOk[eCreatureEnergyElemental] = false;
                monsterOk[eCreatureFirebird] = false;
                monsterOk[eCreaturePhoenix] = false;
            }
        }
    }

    for (i32 i = 0; i < kNumCreatureTypes; ++i) {
        i32 level = akCreatureTypeTraits[i].level;
        if (level < minLevel || level > maxLevel)
            monsterOk[i] = false;
    }

    i32 curCount = Random(0, monsterOk.count() - 1);
    for (i32 index = 0; ; ++index) {
        if (monsterOk[index]) {
            if (curCount == 0)
                return TCreatureType(index);
            --curCount;
        }
    }
}

// Draw without replacement within the requested classes. On exhaustion
// restore their original exclusions, then try all classes if necessary.
//
// Retail bug: If every class stays excluded, the retry has no exit.
TArtifact game::GetRandomArtifactId(i32 ArtifactClass)
{
    i32 i;
    i32 UnallocatedInClass = 0;
    for (i = 0; i < kNumArtifacts; ++i) {
        if (akArtifactTraits[i].m_disabled)
            continue;
        if ((akArtifactTraits[i].m_class & ArtifactClass) && !artifactAllocInfo[i])
            ++UnallocatedInClass;
    }

    i32 curCount = 0;
    if (UnallocatedInClass) {
        const i32 x = Random(0, UnallocatedInClass - 1);
        for (i = 0; i < kNumArtifacts; ++i) {
            if (akArtifactTraits[i].m_disabled)
                continue;
            if ((akArtifactTraits[i].m_class & ArtifactClass)
                && !artifactAllocInfo[i]) {
                if (curCount == x)
                    break;
                ++curCount;
            }
        }
        artifactAllocInfo[i] = true;
        return TArtifact(i);
    } else {
        for (i = 0; i < kNumArtifacts; ++i) {
            if (akArtifactTraits[i].m_disabled)
                continue;
            if (akArtifactTraits[i].m_class & ArtifactClass) {
                artifactAllocInfo[i] = reservedArtifactInfo[i];
                if (!artifactAllocInfo[i])
                    ++curCount;
            }
        }
        if (curCount > 0)
            return GetRandomArtifactId(ArtifactClass);
#if HOMM3_FIX_BUGS
        if ((ArtifactClass & g_allRandomArtifactClasses) == g_allRandomArtifactClasses) {
            // The map forbids them all. Draw from the forbidden ones.
            for (i = 0; i < kNumArtifacts; ++i) {
                if (!akArtifactTraits[i].m_disabled
                    && (akArtifactTraits[i].m_class & ArtifactClass))
                    artifactAllocInfo[i] = false;
            }
        }
#endif
        return GetRandomArtifactId(g_allRandomArtifactClasses);
    }
}

// Exhausted levels become available again, except for banned spells.
// Return eSpellNone if none of the requested levels yield a candidate.
SpellID game::GetRandomSpell(std::bitset<MAX_SPELL_LEVEL> spellLevels)
{
    i32 i;
    i32 x;
    i32 UnallocatedInLevel = 0;
    i32 curCount;
    for (i = 0; i < kNumSpells; ++i) {
        if (spellLevels[akSpellTraits[i].m_level - 1]
            && akSpellTraits[i].m_school != const_invalid_school
            && !spellAllocInfo[i]) {
            ++UnallocatedInLevel;
        }
    }

    curCount = 0;
    if (UnallocatedInLevel != 0) {
        x = Random(0, UnallocatedInLevel - 1);
        for (i = 0; i < kNumSpells; ++i) {
            if (spellLevels[akSpellTraits[i].m_level - 1]
                && akSpellTraits[i].m_school != const_invalid_school
                && !spellAllocInfo[i]) {
                if (curCount == x)
                    break;
                ++curCount;
            }
        }
        spellAllocInfo[i] = true;
        return SpellID(i);
    }

    curCount = 0;
    for (i = 0; i < kNumSpells; ++i) {
        if (spellLevels[akSpellTraits[i].m_level - 1]
            && akSpellTraits[i].m_school != const_invalid_school
            && !m_spellDisabledInfo[i]) {
            spellAllocInfo[i] = false;
            ++curCount;
        }
    }
    if (curCount > 0)
        return GetRandomSpell(spellLevels);
    return eSpellNone;
}

// Spell levels start at one. Their mask starts at bit zero.
SpellID game::GetRandomSpell(const i32 spell_level)
{
    std::bitset<MAX_SPELL_LEVEL> spellLevels;
    spellLevels[spell_level - 1] = true;
    return GetRandomSpell(spellLevels);
}

void game::RandomizeHeroPool()
{
    i32 i;
    for (i = 0; i < kNumHeroes; ++i) {
        heroPool[i].experience = Random(0, 50) + MIN_STARTING_HERO_EXPERIENCE;
        SetRandomHeroArmies(THeroID(i), false, false);
        heroPool[i].maxMobility = heroPool[i].currMobility =
            heroPool[i].GetMobility();
        heroPool[i].iLevelSeed =
            static_cast<u8>(Random(1, 255));
        heroPool[i].lastWisdom = 0;
        heroPool[i].last_magic_school_level = 0;
    }
}

// In Yog's campaign the later scenarios give Solmyr's slot Yog's troops.
// A war machine in the second stack is an artifact and leaves the slot
// open for the third stack.
void game::SetRandomHeroArmies(THeroID iHero, bool bCheat, bool minimal)
{
    armyGroup* current_army = &heroPool[iHero].heroArmy;
    i32 i;
    const THeroTraits* traits = &akHeroTraits[iHero];

    if (gbInCampaign
        && iHero == eHeroSolmyr
        && sCampaign.getCurrentCampaign() == CAMPAIGN_YOG
        && sCampaign.get_scenario_id()) {
        traits = &akHeroTraits[eHeroYog];
    }

    for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i) {
        current_army->armies[i] = eCreatureNone;
        current_army->numTroops[i] = 0;
    }

    THeroTraits current = *traits;
    Era::recruitTable(iHero,current);
    traits = &current;
    current_army->armies[0] = traits->m_1stStack;
    current_army->numTroops[0] = Random(traits->m_1stStackLow,
                                        traits->m_1stStackHigh);
    if (minimal) {
        current_army->numTroops[0] = 1;
        return;
    }

    i = 1;
    // In ERA a hero always starts with every stack.
    if ((Era::plugins() || gMirroredMap.ArmyRoll(TMirroredMap::SECOND_STACK) <= g_secondStackChance)
        && traits->m_2ndStack != eCreatureNone) {
        if (traits->m_2ndStack == eCreatureBallista) {
            type_artifact artifact(eArtifactBallista);
            heroPool[iHero].GiveArtifact(artifact, false, false);
        } else if (traits->m_2ndStack == eCreatureFirstAidTent) {
            type_artifact artifact(eArtifactFirstAidTent);
            heroPool[iHero].GiveArtifact(artifact, false, false);
        } else {
            current_army->armies[1] = traits->m_2ndStack;
            current_army->numTroops[1] = Random(traits->m_2ndStackLow,
                                                traits->m_2ndStackHigh);
            ++i;
        }
    }

    if ((Era::plugins() || gMirroredMap.ArmyRoll(TMirroredMap::THIRD_STACK) <= g_thirdStackChance)
        && traits->m_3rdStack != eCreatureNone) {
        current_army->armies[i] = traits->m_3rdStack;
        current_army->numTroops[i] = Random(traits->m_3rdStackLow,
                                            traits->m_3rdStackHigh);
    }
}

// Holes use the terrain beneath them. Other objects use their subtype.
void game::InsertObject(i32 x, i32 y, i32 z, TAdventureObjectType objType, i32 objectIndex, i32 extraInfo)
{
    // The trigger may be inside the map while the lower right corner
    // of its drawing lies beyond it. The corner still has to fit a byte.
    if (u32(x) > UCHAR_MAX || u32(y) > UCHAR_MAX || u32(z) >= worldMap.GetNumLevels())
        return;
    if (objType == RANDOM_MONSTER)
        objType = MONSTER;

    CObject Obj(static_cast<u8>(x),
                   static_cast<u8>(y),
                   static_cast<u8>(z), 0, extraInfo);

    i32 terrain = eTerrainNone;
    if (objType == TERRAIN_HOLE) {
        if (x >= MAP_WIDTH || y >= MAP_HEIGHT)
            return;
        objectIndex = 0;
        terrain = worldMap.cell(x, y, z)->GroundSet;
    }
    if (!worldMap.setObjectType(&Obj, objType, objectIndex, terrain))
        return;

    worldMap.Objects.push_back(Obj);
    if (worldMap.PlaceObject(worldMap.Objects.size() - 1, true) < 0)
        worldMap.Objects.pop_back();
    else if (objType == MONSTER && Era::plugins()) {
        // Old saves may still have marks belonging to a former occupant.
        const type_point point = Obj.get_trigger();
        if (point.is_valid())
            Era::forgetTroops(point);
    }
}

// Never read. Hole sprites
// follow terrain order from dirt through rock. Water and rock lack a digging sprite.
const char* HoleSpriteFilenames[kNumTerrainTypes] = {
    "avlhold0.def", "avlhlds0.def", "avlholg0.def", "avlhlsn0.def",
    "avlhols0.def", "avlholr0.def", "avlholx0.def", "avlholl0.def", "", ""
};
const char* gTownSpriteNames[kNumTownTypes] = { "AVCcast0.def", "AVCramp0.def", "AVCtowr0.def", "AVCinft0.def", "AVCnecr0.def", "AVCdung0.def", "AVCstro0.def", "AVCftrt0.def", "AVChfor0.def" };
const char* gCastleSpriteNames[kNumTownTypes] = { "AVCcasx0.def", "AVCramx0.def", "AVCtowx0.def", "AVCinfx0.def", "AVCnecx0.def", "AVCdunx0.def", "AVCstrx0.def", "AVCftrx0.def", "AVChforx.def" };
const char* gCapitolSpriteNames[kNumTownTypes] = { "AVCcasz0.def", "AVCramz0.def", "AVCtowz0.def", "AVCinfz0.def", "AVCnecz0.def", "AVCdunz0.def", "AVCstrz0.def", "AVCforz0.def", "AVChforz.def" };

// Give the chosen object a private copy of its shared type. Change the
// copy's image and subtype, then update the original footprint.
//
// Retail bug: A non-trigger cell or an unsupported type leaves tempText
// uninitialized. The callers pass recognized trigger cells.
void game::ConvertObject(NewmapCell* tempCell)
{
    const i32 objectToConvert = tempCell->object_type_index;
    if (u32(objectToConvert) >= worldMap.Objects.size() ||
        worldMap.ObjectTypes.size() >= TMapObjectIndex::absent)
        return;
    CObject* object = &worldMap.Objects[objectToConvert];
    if (object->TypeID >= worldMap.ObjectTypes.size())
        return;

    worldMap.ObjectTypes.push_back(worldMap.ObjectTypes[object->TypeID]);
    CObjectType* object_type = &worldMap.ObjectTypes.back();

    char tempText[100];
    TAdventureObjectType type = NOTHING;
    if (tempCell->is_trigger) {
        type = tempCell->get_map_object();
        if (const char* picture = Era::bankPicture(*tempCell)) {
            strcpy(tempText, picture);
        } else switch (type) {
        case RESOURCE:
            strcpy(tempText, gResourceSpriteFilenames[tempCell->objectIndex]);
            break;
        case ARTIFACT:
            // WoG (0x4C970F): "ava0128.def" is Pandora's Box, the later artifacts follow it.
            sprintf(tempText, gArtifactSpritePrefix,
                    tempCell->objectIndex + (Era::plugins() && tempCell->objectIndex > eArtifactVialOfDragonBlood));
            break;
        case MONSTER:
        case RANDOM_MONSTER: {
            CObjectType* monsterType =
                worldMap.get_type(MONSTER, tempCell->objectIndex);
            strcpy(tempText, monsterType->ImageName.c_str());
            tempCell->type = MONSTER;
            type = MONSTER;
            break;
        }
        case RANDOM_TOWN:
        case TOWN: {
            town* thisTown = gpGame->GetTown(tempCell->get_map_extraInfo());
            if (const char* ruin = Era::damagedTown(*thisTown)) {
                strcpy(tempText, ruin);
            } else if (thisTown->IsCapitol()) {
                strcpy(tempText, gCapitolSpriteNames[tempCell->objectIndex]);
            } else {
                if (thisTown->IsCastle())
                    strcpy(tempText, Era::mapTown(*thisTown, gCastleSpriteNames[tempCell->objectIndex]));
                else
                    strcpy(tempText, gTownSpriteNames[tempCell->objectIndex]);
            }
            break;
        }
        default:
            // Other object types need no conversion.
            break;
        }
    }

    i32 oldType = object_type->Type;
    object_type->ImageName = tempText;
    object_type->Type = type;
    object_type->Extra = tempCell->objectIndex;
    CSprite* tempSprite =
        ResourceManager::GetSprite(object_type->ImageName.c_str());
    worldMap.Sprites.push_back(tempSprite);

    for (i32 Vert = 0; Vert < object_type->Height; Vert++) {
        if (object->y - Vert < 0 || object->y - Vert >= MAP_HEIGHT)
            continue;
        for (i32 Horiz = 0; Horiz < object_type->Width; Horiz++) {
            if (object->x - Horiz < 0 || object->x - Horiz >= MAP_WIDTH)
                continue;
            NewmapCell* newCell = worldMap.cell(object->x - Horiz,
                                                object->y - Vert, object->z);
            for (std::vector<NewmapCell::TObjectCell>::iterator thisObj = newCell->ObjectCellList.begin();
                 thisObj != newCell->ObjectCellList.end(); thisObj++) {
                if (thisObj->ObjectIndex == objectToConvert) {
                    object->TypeID = static_cast<u16>(
                        worldMap.ObjectTypes.size() - 1);
                    if (newCell->type == oldType && !newCell->is_trigger)
                        newCell->type = type;
                }
            }
            gpGame->worldMap.CalculateCellExtra(*newCell, false);
        }
    }
}

// An unrestricted artifact placeholder can yield treasure, minor or
// major artifacts. Only the explicit fourth class requests a relic.
void game::ProcessRandomObjects()
{
    i32 x, y, z;
    NewmapCell* tempCell;

    for (z = 0; z < GetNumMapLevels(); ++z) {
        for (y = 0; y < MAP_HEIGHT; ++y) {
            for (x = 0; x < MAP_WIDTH; ++x) {
                tempCell = worldMap.cell(x, y, z);
                if (!tempCell->is_trigger)
                    continue;

                switch (tempCell->type) {
                case RANDOM_MONSTER:
                    tempCell->type = MONSTER;
                    tempCell->objectIndex =
                        static_cast<i16>(GetRandomMonster(0, kNumCreatureLevels - 1));
                    ConvertObject(tempCell);
                    break;
                case RANDOM_MONSTER_1:
                    tempCell->type = MONSTER;
                    tempCell->objectIndex =
                        static_cast<i16>(GetRandomMonster(0, 0));
                    ConvertObject(tempCell);
                    break;
                case RANDOM_MONSTER_2:
                    tempCell->type = MONSTER;
                    tempCell->objectIndex =
                        static_cast<i16>(GetRandomMonster(1, 1));
                    ConvertObject(tempCell);
                    break;
                case RANDOM_MONSTER_3:
                    tempCell->type = MONSTER;
                    tempCell->objectIndex =
                        static_cast<i16>(GetRandomMonster(2, 2));
                    ConvertObject(tempCell);
                    break;
                case RANDOM_MONSTER_4:
                    tempCell->type = MONSTER;
                    tempCell->objectIndex =
                        static_cast<i16>(GetRandomMonster(3, 3));
                    ConvertObject(tempCell);
                    break;
                case RANDOM_MONSTER_5:
                    tempCell->type = MONSTER;
                    tempCell->objectIndex =
                        static_cast<i16>(GetRandomMonster(4, 4));
                    ConvertObject(tempCell);
                    break;
                case RANDOM_MONSTER_6:
                    tempCell->type = MONSTER;
                    tempCell->objectIndex =
                        static_cast<i16>(GetRandomMonster(5, 5));
                    ConvertObject(tempCell);
                    break;
                case RANDOM_MONSTER_7:
                    tempCell->type = MONSTER;
                    tempCell->objectIndex =
                        static_cast<i16>(GetRandomMonster(6, 6));
                    ConvertObject(tempCell);
                    break;
                case RANDOM_RESOURCE:
                    tempCell->type = RESOURCE;
                    tempCell->objectIndex = static_cast<i16>(Random(WOOD, GOLD));
                    ConvertObject(tempCell);
                    break;
                case RANDOM_ARTIFACT:
                    tempCell->type = ARTIFACT;
                    tempCell->objectIndex =
                        static_cast<i16>(GetRandomArtifactId(
                            ArtifactClassTreasure | ArtifactClassMinor
                            | ArtifactClassMajor));
                    ConvertObject(tempCell);
                    break;
                case RANDOM_ARTIFACT_1:
                    tempCell->type = ARTIFACT;
                    tempCell->objectIndex =
                        static_cast<i16>(GetRandomArtifactId(ArtifactClassTreasure));
                    ConvertObject(tempCell);
                    break;
                case RANDOM_ARTIFACT_2:
                    tempCell->type = ARTIFACT;
                    tempCell->objectIndex =
                        static_cast<i16>(GetRandomArtifactId(ArtifactClassMinor));
                    ConvertObject(tempCell);
                    break;
                case RANDOM_ARTIFACT_3:
                    tempCell->type = ARTIFACT;
                    tempCell->objectIndex =
                        static_cast<i16>(GetRandomArtifactId(ArtifactClassMajor));
                    ConvertObject(tempCell);
                    break;
                case RANDOM_ARTIFACT_4:
                    tempCell->type = ARTIFACT;
                    tempCell->objectIndex =
                        static_cast<i16>(GetRandomArtifactId(ArtifactClassRelic));
                    ConvertObject(tempCell);
                    break;
                default:
                    // Leave fixed objects in place.
                    break;
                }
            }
        }
    }
}

// Generate the selected hero in the player's main town and apply
// Mutare's five-level bonus where the campaign requires it.
bool game::CreateTownHeroes(THeroID* startingHeroIds)
{
    THeroID HeroID;
    i32 i;

    for (i = 0; i < kNumPlayers; i++) {
        if (sMapHeader.PlayerSlotAttributes[i].GenerateHero) {
            if (!Era::checkStartingHeroSlot(i))
                return false;
            town* thisTown = GetTown(
                GetTownId(sMapHeader.PlayerSlotAttributes[i].CastleLoc.x,
                          sMapHeader.PlayerSlotAttributes[i].CastleLoc.y,
                          sMapHeader.PlayerSlotAttributes[i].CastleLoc.z));

            // HD+ gives a computer player the hero chosen for it as well:
            // on a restart that is the hero of the first game. A hero
            // the map has given to somebody else since is not free.
            bool chosen = startingHeroIds != NULL && startingHeroIds[i] != eHeroNone;
            if (chosen && !player[i].IsHuman() && !Era::startingWithComputers())
                chosen = gHDOptions.hdPlus
                    && heroAllocInfo[startingHeroIds[i]] == hero::HERO_AVAILABILITY_FREE;

            HeroID = eHeroNone;
            if (chosen)
                HeroID = startingHeroIds[i];
            else if (gMirroredMap.active)
                HeroID = gMirroredMap.StartingHero(i, sSetup.alignment[i]);
            // The former campaign-specific choice now makes the same call
            // as a normal game.
            if (HeroID == eHeroNone)
                HeroID = GetStartingHeroId(sSetup.alignment[i], i, 0);

            if (HeroID == eHeroNone)
                return false;
            // Retail bug: after a restart the computer players draw new
            // heroes, but this still holds the ones of the first game. A
            // starting artifact then goes to the old hero, who may not be
            // on the map at all.
            if (sSetup.startingHero[i] == eHeroNone)
                sSetup.startingHero[i] = HeroID;
            heroAllocInfo[HeroID] = static_cast<i8>(i);
            thisTown->PlaceInMap(HeroID, i, true);
            thisTown->GiveSpells(NULL);

            if (gbInCampaign
                && gpGame->sCampaign.getCurrentCampaign() == CAMPAIGN_BLOOD
                && gpGame->sCampaign.get_scenario_id() == GAME_SCENARIO_3)
                heroPool[HeroID].GiveExperience(
                    hero::GetExperience(gpGame->GetHero(eHeroMutare)->Level
                                        + t_campaign_state::MUTARE_START_LEVEL_BONUS),
                    CHECK_LEVEL_NOW, false);
        }
    }
    return true;
}

void game::MakeTerrainVisible(i32 whichPlayer, u16 visMask)
{
    i32 x, y, z;
    u16 teamMask = GetTeamMask(whichPlayer);

    for (z = 0; z < GetNumMapLevels(); ++z) {
        for (x = 0; x < MAP_WIDTH; ++x) {
            for (y = 0; y < MAP_HEIGHT; ++y) {
                if ((1 << worldMap.cell(x, y, z)->GroundSet) & visMask) {
                    u16* extraByte = GetMapExtraPtr(x, y, z);
                    *extraByte |= teamMask;
                }
            }
        }
    }
}

// A specified slot is replaced. Otherwise merge into a matching stack
// before looking for an empty slot.
void game::GiveArmy(armyGroup* thisMonInfo, TCreatureType iMonType, i32 iMonNum, i32 slot)
{
    if (slot >= 0) {
        thisMonInfo->armies[slot] = iMonType;
        thisMonInfo->numTroops[slot] = iMonNum;
        return;
    }
    i32 iPos;
    for (iPos = 0; iPos < armyGroup::ARMY_GROUP_SLOT_COUNT; iPos++) {
        if (thisMonInfo->armies[iPos] == iMonType) {
            thisMonInfo->numTroops[iPos] += iMonNum;
            return;
        }
    }
    for (iPos = 0; iPos < armyGroup::ARMY_GROUP_SLOT_COUNT; iPos++) {
        if (thisMonInfo->armies[iPos] < 0) {
            thisMonInfo->armies[iPos] = iMonType;
            thisMonInfo->numTroops[iPos] = iMonNum;
            return;
        }
    }
}

i32 game::ExperienceValueOfStack(const armyGroup* whichGroup, const hero* whichHero)
{
    i32 expValue = 0;
    for (i32 i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i) {
        if (whichGroup->numTroops[i] > 0)
            expValue += whichGroup->numTroops[i]
                     * akCreatureTypeTraits[whichGroup->armies[i]].hitPoints;
    }
    if (whichHero)
        expValue += 500;
    return expValue;
}

void game::SetupAdjacentMons()
{
    i32 x;
    i32 y;
    i32 z;
    type_point excluded = NO_PATH_POINT;
    type_point monster;
    u16 mask = ~MAP_EXTRA_MONSTER;

    for (z = 0; z < GetNumMapLevels(); ++z) {
        for (x = 0; x < MAP_WIDTH; ++x) {
            for (y = 0; y < MAP_HEIGHT; ++y) {
                if (gpAdvManager->FindAdjacentMonster(
                        type_point(x, y, z), monster, excluded)) {
                    u16* extraByte = GetMapExtraPtr(x, y, z);
                    *extraByte |= MAP_EXTRA_MONSTER;
                } else {
                    u16* extraByte = GetMapExtraPtr(x, y, z);
                    *extraByte &= mask;
                }
            }
        }
    }
}

static void setComputerScreenWidgetsEnabled(bool enabled)
{
    gpAdvManager->advWindow->GetWidget(
        TAdventureMapWindow::CAST_SPELL_ID)->enable(enabled);
    gpAdvManager->advWindow->GetWidget(
        TAdventureMapWindow::MOVE_ID)->enable(enabled);
    gpAdvManager->advWindow->GetWidget(
        TAdventureMapWindow::SLEEP_ID)->enable(enabled);
    gpAdvManager->advWindow->GetWidget(
        TAdventureMapWindow::END_TURN_ID)->enable(enabled);
}

static void leaveComputerScreen(bool updateRadar)
{
    bShowIt = 1;
    if (updateRadar)
        gpAdvManager->UpdateRadar(true, true, false, false, false);
    setComputerScreenWidgetsEnabled(true);
}

void game::CancelComputerScreen()
{
    leaveComputerScreen(true);
}

void game::ShowComputerScreen()
{
    setComputerScreenWidgetsEnabled(false);

    if (gConfig.BlackoutComputer && !gpCurPlayer->IsHuman()) {
        // The blackout redraw temporarily treats the computer as local.
        // IsLocalHuman returns false for computer players.
        bool iSavegbThisNetHumanPlayer = gpCurPlayer->IsLocalHuman();
        gpCurPlayer->isLocal = true;
        gbAllBlack = 1;
        gpAdvManager->CompleteDraw(true);
        gpAdvManager->advWindow->UpdateHeroLocators(KEEP_LOCATOR_TOP, true, false);
        gpAdvManager->advWindow->UpdateTownLocators(KEEP_LOCATOR_TOP, true, false);
        gpAdvManager->advWindow->UpdateQuestLogButton(true);
        gpAdvManager->UpdBottomView(true, true, true);
        gpAdvManager->advWindow->UpdateResourceDisplay(true, true);
        gpAdvManager->UpdateScreen(0, 1);
        gbAllBlack = 0;
        gpCurPlayer->isLocal = iSavegbThisNetHumanPlayer;
    } else {
        gpAdvManager->advWindow->UpdateHeroLocators(KEEP_LOCATOR_TOP, true, false);
        gpAdvManager->advWindow->UpdateTownLocators(KEEP_LOCATOR_TOP, true, false);
        gpAdvManager->advWindow->UpdateQuestLogButton(true);
        gpAdvManager->UpdBottomView(true, true, true);
        gpAdvManager->advWindow->UpdateResourceDisplay(true, true);
        gpAdvManager->advWindow->DrawWindow(true);
        gpWindowManager->UpdateScreen();
    }

    if (!gpCurPlayer->IsHuman())
        ShowHeroesLogo();
}

void game::ShowHeroesLogo()
{
    CNetMsgHandler* pNetMsgHandler;
    Bitmap816* heroLogo;

    if (gbRemoteOn && pDPlay) {
        pNetMsgHandler = pDPlay->GetNetMsgHandler();
        if (pNetMsgHandler && pNetMsgHandler->IsInPopup())
            return;
    }

    if (!gpAdvManager->bHeroLogoShowing) {
        gpAdvManager->bHeroLogoShowing = 1;
        heroLogo = ResourceManager::GetBitmap816(
            "aishield.pcx");
        const i32 x = gpAdvManager->advWindow->RadarWidget->x;
        const i32 y = gpAdvManager->advWindow->RadarWidget->y;
        const i32 w = gpAdvManager->advWindow->RadarWidget->width;
        const i32 h = gpAdvManager->advWindow->RadarWidget->height;
        heroLogo->Draw(0, 0, w, h, gpWindowManager->screenBitmap, x, y, false);
        gpWindowManager->UpdateScreen(x, y, w, h);
        ResourceManager::Dispose(heroLogo);
    }
}

void game::WaitForPlayer(char* cText, i32 iPlayer)
{
    if (gbBlackoutPlayer && giNumHumanPlayers > 1 && !gbRemoteOn) {
        gpMouseManager->SetPointer(mouseManager::DEFAULT_ARROW_POINTER,
                                   mouseManager::DEFAULT_SET);
        gbAllBlack = 1;
        if (gpCurPlayer->IsLocalHuman())
            gpAdvManager->OverrideBottomView(
                advManager::BVTYPE_NEW_TURN, advManager::BOTTOM_VIEW_LONG_TIME);
        else
            gpAdvManager->OverrideBottomView(
                advManager::BVTYPE_NONE, advManager::BOTTOM_VIEW_LONG_TIME);

        gpSoundManager->m_playSounds = 1;
        gpSoundManager->StopMP3();
        SAMPLE2 sample2 = LoadPlaySample(
            "NewWeek.wav");

        gpAdvManager->CompleteDraw(true);
        gpAdvManager->advWindow->UpdateHeroLocators(0, true, false);
        gpAdvManager->advWindow->UpdateTownLocators(0, true, false);
        gpAdvManager->advWindow->UpdateQuestLogButton(true);
        gpAdvManager->advWindow->UpdateButtons(true, false);
        gpAdvManager->advWindow->ResourceDisplay->Clear();
        ShowHeroesLogo();
        gpWindowManager->UpdateScreen();

        gbAllBlack = 0;
        NormalDialog(cText, NORMAL_DIALOG_DEFAULT, DIALOG_CENTER, DIALOG_CENTER,
                     RES_COLOR, iPlayer);
        WaitEndSample(sample2);

        gpAdvManager->advWindow->UpdateHeroLocators(0, true, false);
        gpAdvManager->advWindow->UpdateTownLocators(0, true, false);
        gpAdvManager->advWindow->UpdateQuestLogButton(true);
    }
}

// Never called.
void game::SetupTowns()
{
}

// Each faction draws from sixteen names without replacement.
static TPickRandomTownName g_randomTownNamePickers[kNumTownTypes];

// After exhausting one faction's names, try all factions at random.
// This assumes at least one of the 144 names is still available.
const char* GetRandomTownName(TTownType townType)
{
    i32 guess = g_randomTownNamePickers[townType].Pick();
    if (guess == -1) {
        do {
            townType = TTownType(Random(eTownCastle, kNumTownTypes - 1));
            guess = g_randomTownNamePickers[townType].Pick();
        } while (guess == -1);
    }
    return gTownNames[townType][guess];
}

void ResetRandomTownNames()
{
    for (i32 x = 0; x < kNumTownTypes; ++x)
        g_randomTownNamePickers[x].Reset();
}

// A random town is converted twice. The first pass resolves its faction.
// The second chooses a sprite after the town has its buildings.
void game::ProcessOnMapTowns()
{
    i32 x;
    i32 y;
    i32 z;
    TownExtra* townExtra;
    town* currTown;
    NewmapCell* tempCell;
    i32 numMapLayers;
    i32 townnum;

    ResetRandomTownNames();

    if (Era::plugins() || Era::editingWorld())
        townPool.reserve(48);
    townPool.resize(townExtraPool.size());

    numMapLayers = 1;
    if (gpGame->sMapHeader.HasTwoLayers)
        numMapLayers = 2;

    for (z = 0; z < numMapLayers; ++z) {
        for (y = 0; y < MAP_HEIGHT; ++y) {
            for (x = 0; x < MAP_WIDTH; ++x) {
                tempCell = worldMap.cell(x, y, z);
                if ((tempCell->type == TOWN
                     || tempCell->type == RANDOM_TOWN)
                    && tempCell->is_trigger) {
                    townnum = tempCell->extraInfo;
                    townExtra = &townExtraPool[townnum];
                    currTown = &townPool[townnum];

                    currTown->mapX = x;
                    currTown->mapY = y;
                    currTown->mapZ = z;
                    currTown->id = townnum;

                    if (tempCell->type == RANDOM_TOWN) {
                        tempCell->type = TOWN;
                        tempCell->objectIndex = townExtra->townType;
                        ConvertObject(tempCell);
                    }

                    if (townExtra->bCustomName)
                        currTown->cName = townExtra->cName;
                    else
                        currTown->cName =
                            GetRandomTownName(townExtra->townType);

                    currTown->initialize(townExtra);
                    ConvertObject(tempCell);
                }
            }
        }
    }
}

// A visiting hero appears on the town's trigger one tile to the left
// of the hero's map position. Prisoners stay at their recorded position.
//
//   x - 1          x
//   [town]       [hero]   positions in the map file
//   [hero]       [    ]   hero covering the town trigger in play
bool game::ProcessOnMapHeroes()
{
    HeroExtra* heroExtra;
    hero* currHero;
    i32 i;

    for (i = 0; i < kNumHeroes; ++i) {
        heroExtra = &heroExtraPool[i];
        if (heroExtra->location.x >= 0) {
            if (heroAllocInfo[heroExtra->id] != hero::HERO_AVAILABILITY_PRISON &&
                !Era::checkStartingHeroSlot(heroExtra->Owner))
                return false;
            type_point town_loc = heroExtra->location;
            --town_loc.x;
            NewmapCell* townCell = get_cell(town_loc);
            if (townCell->type == TOWN && townCell->is_trigger
                && heroAllocInfo[heroExtra->id]
                    != hero::HERO_AVAILABILITY_PRISON) {
                --heroExtra->location.x;
            }

            currHero = GetHero(heroExtra->id);
            currHero->initialize(heroExtra);

            if (heroAllocInfo[heroExtra->id]
                != hero::HERO_AVAILABILITY_PRISON) {
                i32 numHeroes = player[currHero->playerOwner].numHeroes;
                player[currHero->playerOwner].heroes[numHeroes] = currHero->id;
                ++player[currHero->playerOwner].numHeroes;
                currHero->obscure_cell();
                // Retail bug: this view is not recorded. If the second
                // player of a hot seat game watches the replay on the first
                // day, the tiles that a neighbour's town sees as well go
                // dark again.
                SetVisibility(currHero->mapX, currHero->mapY, currHero->mapZ,
                              currHero->playerOwner, currHero->GetVisibility(), true);
            }
        } else {
            currHero = GetHero(heroExtra->id);
            currHero->initialize(heroExtra);
        }
    }
    return true;
}

void game::CheckHeroConsistency()
{
}

// Send a saved game to one player or to all peers. During play the
// sender can transmit a compressed difference from data\orig.dat.
//
//   Sender                       Receiver
//     |---- INIT --------------->| file size and transfer flags
//     |---- MAIN 0,1,2,... ----->| up to 996 payload bytes per block
//     |<--- ACK -----------------| on blocks 0, 30, 60, ...
//     |---- END ---------------->| calendar and uncompressed diff size
//     |<--- REQ n ---------------| one request per missing block
//     |---- MAIN n ------------->| resend the requested block
//     |<--- CONFIRM_END ---------| all blocks received
//
// Each recipient confirms separately. The first timeout resends END.
// Later timeouts let the sender retry or drop unconfirmed players.
i32 game::TransmitSaveGame(i32 iToWho, i32 thisPlayerDead,
                           bool inGame, bool makeOrig)
{
    CNetMsgHandlerPause netMsgHandlerPause;
    gpAdvManager->TrimLoopingSounds(advManager::DEFAULT_SOUND_CACHE_LIMIT);

    CGameTransmitMainMsg* pGameTransmitMainMsg =
        CGameTransmitMainMsg::CreateMsg(GAME_TRANSMIT_PAYLOAD_SIZE);
    i32 bSChangeSounds;
    bool isDiff = false;
    u32 diffSize = 0;
    bSChangeSounds = gpSoundManager->m_playSounds;
    gpSoundManager->m_playSounds = 1;
    gpSoundManager->SwitchAmbientMusic(AMBIENT_MUSIC_NONE);
    gpSoundManager->m_playSounds = bSChangeSounds;

    if (gpAdvManager->status == baseManager::STATUS_ACTIVE)
        gpAdvManager->BVMessage((*GameText)[GENERAL_TEXT_SENDING_GAME]);

    SaveGame(gConfig.cCurRemoteSend, false, false, !inGame, true);

    char cFileName[GAME_PATH_SIZE];
    sprintf(cFileName,
            "%s%s",
            ".\\DATA\\",
            gConfig.cCurRemoteSend);

    if (inGame) {
        File file;
        if (file.Open("data\\orig.dat", modeRead)) {
            u32 oldSize = file.GetLength();
            u8* pOld = new u8[oldSize];
            file.Read(pOld, oldSize);
            file.Close();

            file.Open(cFileName, modeRead);
            u32 newSize = file.GetLength();
            u8* pNew = new u8[newSize];
            file.Read(pNew, newSize);
            file.Close();

            CDiffMaker diffMaker(pOld, oldSize, pNew, newSize);
            CDiffFile* pDiff = diffMaker.MakeDiff(diffSize);
            delete[] pOld;
            delete[] pNew;

            const char* diffFilename = "data\\diff.dat";
            File::Delete(diffFilename);
            u32 bytesWritten;
            try {
                TGzFile compressedFile(diffFilename,
                              "wb6");
                bytesWritten = compressedFile.write(pDiff, diffSize);
            } catch (const TGzFile::TOpenFailure&) {
                FileError(diffFilename);
                ShutDown(NULL);
            }
            if (bytesWritten != diffSize) {
                FileError(diffFilename);
                ShutDown(NULL);
            }
            delete pDiff;
            strcpy(cFileName, diffFilename);
            isDiff = true;
        }
    }

    if (makeOrig)
        SaveGame("orig.dat", false, false, false, true);
    DEBUG_TRACE(("Transmit Start: [%s]", cFileName));

    i32 iFileSize = ::FileSize(cFileName);
    i32 handle = platform::openDescriptor(cFileName);
    if (handle == -1) {
        FileError(cFileName);
        return 0;
    }

    u8* data = new u8[iFileSize];
    platform::readDescriptor(handle, data, iFileSize);
    platform::closeDescriptor(handle);
    i32 iFullGameCRC = calc_crc_long(data, iFileSize);
    DEBUG_TRACE(("Transmitting file size [%d], crc=[%d]", iFileSize,
                 iFullGameCRC));

    CGameTransmitInitMsg msg(iFileSize, iFullGameCRC, thisPlayerDead,
                             isDiff, makeOrig);
    i32 iReturn = TransmitRemoteData(&msg, iToWho, false, true);
    if (!iReturn)
        ShutDown(NULL);

    i32 totalBlocks = iFileSize / GAME_TRANSMIT_PAYLOAD_SIZE;
    i32 bytesLeft = iFileSize;
    u8* current = data;
    bool done = false;
    i32 curBlock = 0;
    gbPlayerDrop = false;
    // Retail bug: This checks the quotient against the file size. The
    // progress display counts one extra block for exact multiples of 996,
    // and no blocks at all for a smaller file.
    if (totalBlocks % iFileSize)
        ++totalBlocks;

    CGameTransferSmack smack;
    CGameTransferSmack* pSmack = NULL;
    CGameTransferDlg dlg(true);
    if (inGame) {
        smack.Setup(gScreen.stretchX + CGameTransferSmack::MAP_X,
                    CGameTransferSmack::MAP_Y + gScreen.panelExtraHeight,
                    true, true);
        smack.SaveScreen();
        pSmack = &smack;
    } else {
        dlg.Setup("",
                  medFont);
        dlg.Open(0, true);
        pSmack = &dlg.smack;
    }

    bool useGuaranteed = false;
    if (iMPNetProtocol == MP_TCP)
    {
        logFile.Log("Using guaranteed!!");
        useGuaranteed = true;
    }

    pSmack->Start();
    while (!done) {
        current = data;
        bytesLeft = iFileSize;
        curBlock = 0;
        while (bytesLeft > 0) {
            PollSound();
            CheckDoMain(0, 1);

            if (bytesLeft >= GAME_TRANSMIT_PAYLOAD_SIZE)
                pGameTransmitMainMsg->m_blockSize = GAME_TRANSMIT_PAYLOAD_SIZE;
            else
                pGameTransmitMainMsg->m_blockSize = bytesLeft;
            pSmack->SetPercentage(static_cast<float>(curBlock)
                                  / static_cast<float>(totalBlocks));
            DEBUG_TRACE(("Transmitting block %d size %d (offset=%d)", curBlock,
                         pGameTransmitMainMsg->m_blockSize, current - data));

            pGameTransmitMainMsg->m_blockNbr = curBlock;
            pGameTransmitMainMsg->Update(current,
                                         pGameTransmitMainMsg->m_blockSize);
            TransmitRemoteData(pGameTransmitMainMsg, iToWho,
                               false, useGuaranteed);

            current += pGameTransmitMainMsg->m_blockSize;
            bytesLeft -= pGameTransmitMainMsg->m_blockSize;
            ++curBlock;
        }

        DEBUG_TRACE(("Game Transmit done."));
        logFile.Log("Finished sending data... Now handling requests..");
        done = true;
        CGameTransmitEndMsg endMsg(giMonthType, giMonthTypeExtra,
                                   giWeekType, giWeekTypeExtra, diffSize);
        iReturn = TransmitRemoteData(&endMsg, iToWho, false, true);
    }
    done = false;

    u8 playerDone[kNumPlayers];
    memset(playerDone, 0, sizeof(playerDone));
    i32 dataTimeOutStart = GameTime::Get();
    i32 retryCount = 0;

    while (!done) {
        PollSound();
        CheckDoMain(0, 1);
        CNetMsg* pNetMsg = GetRemoteData(true, NULL);
        CMessageKill kill(pNetMsg);

        if (!pNetMsg && GameTime::ElapsedSince(dataTimeOutStart)
                > GAME_TRANSMIT_TIMEOUT) {
            ++retryCount;
            logFile.Log("Timeout sending save game [%d]",
                        retryCount);
            if (retryCount > 1) {
                NormalDialog((*GameText)[GENERAL_TEXT_NETWORK_SEND_RETRY_PROMPT],
                             NORMAL_DIALOG_YESNO);
                if (gpWindowManager->dialogReturn
                        != DIALOG_RETURN_ACCEPT) {
                    done = true;
                    if (inGame && iToWho != NET_MESSAGE_RECIPIENT_ALL) {
                        u32 killDPID = player[iToWho].dpid;
                        platform::removePlayer(player[iToWho].dpid);
                        HandlePlayerDrop(player[iToWho].dpid);
                        player[iToWho].ClearNetInfo();
                        gbPlayerDrop = true;
                        CDestroyPlayerMsg destroyMsg(killDPID);
                        TransmitRemoteDataDPID(&destroyMsg,
                                               NET_BROADCAST_DPID, false, true);
                        // Retail bug: the copy of the saved game is never
                        // freed here.
                        return 0;
                    }
                    for (i32 i = 0; i < kNumPlayers; ++i) {
                        if (!player[i].IsHuman() || playerDone[i]
                                || i == gpGame->GetLocalPlayerGamePos())
                            continue;
                        u32 killDPID = player[i].dpid;
                        platform::removePlayer(player[i].dpid);
                        HandlePlayerDrop(player[i].dpid);
                        // Retail bug: This uses the destination instead of
                        // i, even when broadcasting to all players.
                        player[iToWho].ClearNetInfo();
                        CDestroyPlayerMsg destroyMsg(killDPID);
                        TransmitRemoteDataDPID(&destroyMsg,
                                               NET_BROADCAST_DPID, false, true);
                    }
                    gbPlayerDrop = true;
                    delete[] data;
                    return 0;
                }
            }

            dataTimeOutStart = GameTime::Get();
            for (i32 i = 0; i < kNumPlayers; ++i) {
                if (player[i].IsHuman() && !playerDone[i]
                        && i != gpGame->GetLocalPlayerGamePos()) {
                    CGameTransmitEndMsg msg(
                        giMonthType, giMonthTypeExtra,
                        giWeekType, giWeekTypeExtra, diffSize);
                    TransmitRemoteData(&msg, i, false, true);
                }
            }
        }
        if (pNetMsg) {
            dataTimeOutStart = GameTime::Get();
            switch (pNetMsg->m_subType) {
            case RS_GAME_TRANSMIT_REQ: {
                CGameTransmitReqMsg* pMsg =
                    static_cast<CGameTransmitReqMsg*>(pNetMsg);
                pGameTransmitMainMsg->m_blockNbr = pMsg->m_blockNbr;
                current = data + pMsg->m_blockNbr
                    * GAME_TRANSMIT_PAYLOAD_SIZE;
                u8* end = data + iFileSize;
                bytesLeft = end - current;
                if (bytesLeft >= GAME_TRANSMIT_PAYLOAD_SIZE)
                    pGameTransmitMainMsg->m_blockSize = GAME_TRANSMIT_PAYLOAD_SIZE;
                else
                    pGameTransmitMainMsg->m_blockSize = bytesLeft;
                pGameTransmitMainMsg->Update(current, pGameTransmitMainMsg->m_blockSize);
                DEBUG_TRACE(("Transmitting resend %d size %d (offset=%d)",
                             pGameTransmitMainMsg->m_blockNbr,
                             pGameTransmitMainMsg->m_blockSize, current - data));
                logFile.Log("Transmitting resend %d size %d (offset=%d)",
                            pGameTransmitMainMsg->m_blockNbr,
                            pGameTransmitMainMsg->m_blockSize, current - data);
                TransmitRemoteData(pGameTransmitMainMsg, iToWho,
                                   false, true);
                break;
            }

            case RS_GAME_TRANSMIT_ACK:
                dataTimeOutStart = GameTime::Get();
                break;

            case RS_PLAYER_DROPPED:
                if (GetGamePosFromDPID(pNetMsg->m_dpidFrom) == iToWho) {
                    HandlePlayerDrop(pNetMsg->m_dpidFrom);
                    gbPlayerDrop = true;
                    delete[] data;
                    return 0;
                }
                HandlePlayerDrop(pNetMsg->m_dpidFrom);
                // fall through: a dropped peer owes no confirmation.

            case RS_GAME_XFER_CONFIRM_END:
                logFile.Log("Received game transmit end verification from [%d]",
                            pNetMsg->m_dpidFrom);
                pSmack->SetPercentage(1.0f);
                done = true;
                if (iToWho == NET_MESSAGE_RECIPIENT_ALL) {
                    playerDone[pNetMsg->m_from] = 1;
                    for (i32 i = 0; i < kNumPlayers; ++i) {
                        if (player[i].IsHuman() && !playerDone[i]
                                && i != gpGame->GetLocalPlayerGamePos()) {
                            done = false;
                            break;
                        }
                    }
                }
                break;

            case RS_CHAT_MSG: {
                CChatMsg* pMsg = static_cast<CChatMsg*>(pNetMsg);
                ReceiveChat(pMsg->m_sMsg, pMsg->m_from);
                if (inGame) {
                    gpAdvManager->CompleteDraw(false);
                    gpAdvManager->UpdateScreen();
                }
                break;
            }
            default:
                // Ignore messages outside the save transfer protocol.
                break;
            }
        }
    }

    pSmack->Stop();
    if (inGame)
        pSmack->RestoreScreen();
    else
        dlg.Close(true);
    delete[] data;
    return 1;
}

// Store each block at its numbered offset. Once END arrives, request
// any gaps and confirm when the final gap closes. A compressed difference
// must be inflated and applied to the previous save before writing.
//
//   wire data -> diff.dat -> inflate -> CDiffFile --+
//                                                    +-> received save
//                              old orig.dat --------+
i32 game::ReceiveSaveGame(i32 iFileSize, i32 iFullGameCRC, i32 iFromWho,
                          bool inGame, bool isDiff)
{
    CNetMsgHandlerPause netMsgHandlerPause;
    gpAdvManager->TrimLoopingSounds(advManager::DEFAULT_SOUND_CACHE_LIMIT);

    if (gpAdvManager->status == baseManager::STATUS_ACTIVE)
        gpAdvManager->BVMessage((*GameText)[GENERAL_TEXT_RECEIVING_GAME]);

    i32 iLastDataReceiveTime = GameTime::Get();
    i8 bSChangeSounds = gpSoundManager->m_playSounds;
    i32 savedTerrainMusic = gpSoundManager->m_currentTerrainMusic;
    gpSoundManager->m_playSounds = 1;
    gpSoundManager->SwitchAmbientMusic(AMBIENT_MUSIC_NONE);
    gpSoundManager->m_playSounds = bSChangeSounds;

    u8* data = new u8[iFileSize];
    CNetMsg* pNetMsg = NULL;
    bool done = false;
    i32 totalBlocks = iFileSize / GAME_TRANSMIT_PAYLOAD_SIZE;
    if (iFileSize % GAME_TRANSMIT_PAYLOAD_SIZE)
        ++totalBlocks;

    logFile.Log("Receiving save game from [%d]",
                iFromWho);
    DEBUG_TRACE(("Receiving save game of size [%d]", iFileSize));

    bool waitingForRetransmit = false;
    u8* blockReceived = new u8[totalBlocks];
    memset(blockReceived, 0, totalBlocks);

    CGameTransferSmack smack;
    CGameTransferSmack* pSmack = NULL;
    CGameTransferDlg dlg(false);
    u32 diffSize = 0;

    if (iFromWho >= kNumPlayers || iFromWho < 0)
        iFromWho = 0;

    u32 fromDPID = gpGame->player[iFromWho].dpid;

    if (inGame) {
        smack.Setup(gScreen.stretchX + CGameTransferSmack::MAP_X,
                    CGameTransferSmack::MAP_Y + gScreen.panelExtraHeight,
                    false, true);
        smack.SaveScreen();
        pSmack = &smack;
    } else {
        dlg.Setup("",
                  medFont);
        dlg.Open(0, true);
        pSmack = &dlg.smack;
    }
    pSmack->Start();

    while (!done) {
        PollSound();
        CheckDoMain(0, 1);

        if (GameTime::ElapsedSince(iLastDataReceiveTime)
                > GAME_TRANSMIT_TIMEOUT) {
            NormalDialog((*GameText)[GENERAL_TEXT_NETWORK_RECEIVE_RETRY_PROMPT],
                         NORMAL_DIALOG_YESNO);
            if (gpWindowManager->dialogReturn == DIALOG_RETURN_ACCEPT) {
                iLastDataReceiveTime = GameTime::Get();
                for (i32 i = 0; i < totalBlocks; ++i) {
                    if (!blockReceived[i]) {
                        logFile.Log("Requesting resend block [%d]",
                                    i);
                        CGameTransmitReqMsg msg(i);
                        TransmitRemoteDataDPID(&msg, fromDPID, false, true);
                        waitingForRetransmit = true;
                    }
                }
            } else {
                if (inGame) {
                    RemoteCleanup();
                    NormalDialog((*GameText)[GENERAL_TEXT_CONNECTION_LOST],
                                 NORMAL_DIALOG_DEFAULT);
                    ShutDown(NULL);
                } else {
                    u32 killDPID = player[iFromWho].dpid;
                    platform::removePlayer(player[iFromWho].dpid);
                    pDPlay->HandlePlayerDrop(player[iFromWho].dpid);
                    CDestroyPlayerMsg destroyMsg(killDPID);
                    TransmitRemoteDataDPID(&destroyMsg,
                                           NET_BROADCAST_DPID, false, true);
                }
                delete[] data;
                delete[] blockReceived;
                return 0;
            }
        }

        if (pNetMsg) {
            DestroyMsg(pNetMsg);
            pNetMsg = NULL;
        }
        pNetMsg = GetRemoteData(true, NULL);

        if (pNetMsg) {
            iLastDataReceiveTime = GameTime::Get();
            switch (pNetMsg->m_subType) {
            case RS_GAME_TRANSMIT_MAIN: {
                CGameTransmitMainMsg* pMsg =
                    static_cast<CGameTransmitMainMsg*>(pNetMsg);
                u8* temp = data
                    + pMsg->m_blockNbr * GAME_TRANSMIT_PAYLOAD_SIZE;
                memcpy(temp, pMsg->GetData(), pMsg->m_blockSize);

                if (!waitingForRetransmit) {
                    pSmack->SetPercentage(
                        static_cast<float>(pMsg->m_blockNbr)
                        / static_cast<float>(totalBlocks));
                    if (!(pMsg->m_blockNbr % 30)) {
                        CGameXferAckMsg ack;
                        TransmitRemoteDataDPID(&ack, pNetMsg->m_dpidFrom, false, false);
                    }
                }

                blockReceived[pMsg->m_blockNbr] = 1;
                DEBUG_TRACE(("Received block #%d size=%d", pMsg->m_blockNbr,
                             pMsg->m_blockSize));
                if (waitingForRetransmit) {
                    logFile.Log("Received resend block [%d]",
                                pMsg->m_blockNbr);
                    done = true;
                    for (i32 i = 0; i < totalBlocks; ++i) {
                        if (!blockReceived[i]) {
                            logFile.Log("Still waiting for block #%d",
                                        i);
                            done = false;
                            break;
                        }
                    }

                    if (done) {
                        logFile.Log("All resends are done.  Sending " "GameTransmitEndMsg to %d",
                                    pNetMsg->m_from);
                        waitingForRetransmit = false;
                        CGameTransmitConfirmEndMsg confirm;
                        TransmitRemoteDataDPID(&confirm, pNetMsg->m_dpidFrom, false, true);
                    } else {
                        logFile.Log("Still waiting for resend(s)");
                    }
                }
                break;
            }

            case RS_GAME_TRANSMIT_END: {
                logFile.Log("Received game transmit end.");
                pSmack->SetPercentage(1.0f);

                for (i32 i = 0; i < totalBlocks; ++i) {
                    if (!blockReceived[i]) {
                        logFile.Log("Requesting resend block [%d]",
                                    i);
                        CGameTransmitReqMsg msg(i);
                        TransmitRemoteDataDPID(
                            &msg, pNetMsg->m_dpidFrom, false, true);
                        waitingForRetransmit = true;
                    }
                }

                CGameTransmitEndMsg* pMsg =
                    static_cast<CGameTransmitEndMsg*>(pNetMsg);
                giMonthType = pMsg->m_iMonthType;
                giMonthTypeExtra = pMsg->m_iMonthTypeExtra;
                giWeekType = type_week_type(pMsg->m_iWeekType);
                giWeekTypeExtra = pMsg->m_iWeekTypeExtra;
                diffSize = pMsg->m_diffSize;

                if (!waitingForRetransmit) {
                    logFile.Log("Sending confirmation we are done!");
                    done = true;
                    CGameTransmitConfirmEndMsg msg;
                    TransmitRemoteDataDPID(
                        &msg, pNetMsg->m_dpidFrom, false, true);
                }
                break;
            }

            case RS_PLAYER_DROPPED:
                if (GetGamePosFromDPID(pNetMsg->m_dpidFrom) == iFromWho) {
                    RemoteCleanup();
                    NormalDialog((*GameText)[GENERAL_TEXT_PLAYER_LEFT_DURING_TRANSMISSION],
                                 NORMAL_DIALOG_DEFAULT);
                    return 0;
                }
                HandlePlayerDrop(pNetMsg->m_dpidFrom);
                break;

            case RS_SET_AS_HOST:
                chatMan.SystemMsg((*GameText)[GENERAL_TEXT_LOCAL_PLAYER_IS_HOST]);
                break;

            case RS_CHAT_MSG: {
                CChatMsg* pMsg = static_cast<CChatMsg*>(pNetMsg);
                ReceiveChat(pMsg->m_sMsg, pMsg->m_from);
                if (inGame) {
                    gpAdvManager->CompleteDraw(false);
                    gpAdvManager->UpdateScreen();
                }
                break;
            }
            default:
                // Ignore messages outside the save transfer protocol.
                break;
            }
        }

        if (pNetMsg) {
            DestroyMsg(pNetMsg);
            pNetMsg = NULL;
        }
    }

    pSmack->Stop();
    if (inGame) {
    } else {
        dlg.Close(true);
    }
    DEBUG_TRACE(("ReceiveSaveGame complete."));

    if (isDiff) {
        File file;
        const char* diffFilename = "data\\diff.dat";
        File::Delete(diffFilename);
        if (!file.Open(diffFilename, modeWrite)) {
            FileError(diffFilename);
            ShutDown(NULL);
        }
        if (!file.Write(data, iFileSize)) {
            file.Close();
            FileError(diffFilename);
            ShutDown(NULL);
        }
        file.Close();
        delete[] data;

        u32 bytesRead;
        data = new u8[diffSize];
        try {
            TGzFile gzfile(
                diffFilename,
                "rb");
            bytesRead = gzfile.read(data, diffSize);
        } catch (const TGzFile::TOpenFailure&) {
            FileError(diffFilename);
            ShutDown(NULL);
        }

        if (bytesRead != diffSize) {
            FileError(diffFilename);
            ShutDown(NULL);
        }

        u32 size;
        u8* pOrig;
        u8* newSave;
        CDiffFile* diffFile =
            static_cast<CDiffFile*>(static_cast<void*>(data));
        const char* origFilename = "data\\orig.dat";
        if (!file.Open(origFilename, modeRead)) {
            FileError(origFilename);
            ShutDown(NULL);
        }
        size = file.GetLength();
        if (!size) {
            FileError(origFilename);
            ShutDown(NULL);
        }
        pOrig = new u8[size];
        if (!file.Read(pOrig, size)) {
            file.Close();
            FileError(origFilename);
            ShutDown(NULL);
        }
        file.Close();

        newSave = static_cast<u8*>(diffFile->Apply(pOrig, size));
        iFileSize = diffFile->m_numBytes;
        delete[] pOrig;
        delete[] data;
        data = newSave;
    }

    char cFileName[GAME_PATH_SIZE];
    sprintf(cFileName,
            "%s%s",
            ".\\DATA\\",
            gConfig.cCurRemoteReceive);
    i32 handle = platform::createDescriptor(cFileName);
    if (handle == -1)
        FileError(cFileName);
    platform::writeDescriptor(handle, data, iFileSize);
    platform::closeDescriptor(handle);

    delete[] blockReceived;
    delete[] data;

    if (gpAdvManager->status == baseManager::STATUS_ACTIVE) {
        gpAdvManager->OverrideBottomView(
            advManager::BVTYPE_NONE, advManager::BOTTOM_VIEW_DEFAULT_TIME);
        gpAdvManager->UpdBottomView(true, true, true);
    }

    if (savedTerrainMusic != AMBIENT_MUSIC_NONE) {
        bSChangeSounds = gpSoundManager->m_playSounds;
        gpSoundManager->m_playSounds = 1;
        gpSoundManager->SwitchAmbientMusic(savedTerrainMusic);
        gpSoundManager->m_playSounds = bSChangeSounds;
    }

    if (inGame && playerDead[giCurPlayer])
        NextPlayer();

    return 1;
}

// Computer players receive scheduled events. A remote human runs
// this part of the turn on their own machine. Only the local human
// gets the date announcement, camera setup and countdown warnings.
void game::DoNewTurn()
{
    char cTemp[50];
    char cSample[13];
    THeroID new_hero;

    if (!gpCurPlayer->IsHuman()) {
        Era::startTurn(giCurPlayer);
        CheckForTimeEvent();
        CheckForTownEvent();
        return;
    }
    if (!gpCurPlayer->IsLocalHuman())
        return;

    // Retail bug: these messages appear before the bar at the bottom is
    // updated. It still shows the date and the resources of the last turn.
    sMapHeader.m_lossCondition.CheckForTimeLimitExpired();
    sMapHeader.m_victoryCondition.CheckForTotalResources();
    sMapHeader.m_victoryCondition.check_time_limit();
    CheckEndGame(END_GAME_FORCE_NONE);
    // OnEveryDay can ask a question before the first map refresh. The
    // previous hero and date stay on screen until a script redraws them
    // (for example HE:W in 76 WoG or SN:D in 59 WoG), or until the events end.
    Era::startTurn(giCurPlayer);
    CheckForTimeEvent();
    CheckForTownEvent();

    if (gpCurPlayer->IsLocalHuman())
        gpSoundManager->m_playSounds = 1;
    gpAdvManager->advWindow->UpdateResourceDisplay(true, true);
    gpAdvManager->SetInitialMapOrigin();
    gpAdvManager->RedrawAdvScreen(false);
    gpAdvManager->OverrideBottomView(
        advManager::BVTYPE_NEW_TURN, advManager::BOTTOM_VIEW_DEFAULT_TIME);
    gpAdvManager->UpdBottomView(true, true, false);
    gpWindowManager->UpdateScreen();

    if (Era::townlessDays() && gpCurPlayer->iDeathCountDown >= 0) {
        if (gpCurPlayer->iDeathCountDown == 1) {
            sprintf(gText, cNewTurn[1],
                    gpCurPlayer->GetName());
        } else {
            sprintf(gText, cNewTurn[0],
                    gpCurPlayer->GetName(),
                    gpCurPlayer->iDeathCountDown);
        }

        if (gpCurPlayer->IsLocalHuman()) {
            NormalDialog(gText, NORMAL_DIALOG_DEFAULT, DIALOG_CENTER, DIALOG_CENTER,
                         RES_COLOR, giCurPlayer);
        }
    }

    gpAdvManager->DeactivateCurrHero();
    new_hero = gpCurPlayer->NextHero();
    if (new_hero >= 0) {
        gpAdvManager->SetHeroContext(new_hero);
    } else if (gpCurPlayer->numTowns > 0) {
        gpAdvManager->SetTownContext(gpCurPlayer->towns[0]);
    }
    gpAdvManager->CheckDimNextHeroBut();

    if (day == DAY_OF_WEEK_MONDAY && (month != 1 || week != 1)) {
        if (giWeekType != weekTypeInvalid) {
            if (week == 1)
                strcpy(cSample, "newmonth.wav");
            else
                strcpy(cSample, "newweek.wav");

            if (week == 1 && giWeekType == weekTypeNormal) {
                if (giMonthType == g_monthEffectNormal) {
                    sprintf(gText, cNewTurn[2], gMonthNames[giMonthTypeExtra]);
                } else if (giMonthType == g_monthEffectCreature) {
                    const TCreatureType creature = TCreatureType(giMonthTypeExtra);
                    strcpy(cTemp, GetArmyName(creature, CREATURE_NAME_SINGULAR));
                    cTemp[0] = toupper(cTemp[0]);
                    sprintf(gText, cNewTurn[3],
                            GetArmyName(creature, CREATURE_NAME_SINGULAR),
                            cTemp);
                } else {
                    strcpy(gText, cNewTurn[4]);
                }
            } else {
                switch (giWeekType) {
                case weekTypeNormal:
                    sprintf(gText, cNewTurn[5], gWeekNames[giWeekTypeExtra]);
                    break;

                case weekTypeCreature:
                    strcpy(cTemp, GetArmyName(TCreatureType(giWeekTypeExtra),
                                              CREATURE_NAME_SINGULAR));
                    sprintf(gText, cNewTurn[6], cTemp, cTemp);
                    break;

                case weekTypeInfernoGrail: {
                    i32 increase = akCreatureTypeTraits[eCreatureImp].growthRate;
                    sprintf(gText, cNewTurn[7],
                            GetArmyName(eCreatureImp, CREATURE_NAME_SINGULAR),
                            GetArmyName(eCreatureImp, CREATURE_NAME_SINGULAR),
                            increase,
                            GetArmyName(eCreatureFamiliar, CREATURE_NAME_SINGULAR),
                            increase);
                    break;
                }
                case weekTypeInvalid:
                    // Leave the calendar message unchanged.
                    break;
                }
            }

            TurnOffAIMusic();
            launch_sample(cSample, CALENDAR_SAMPLE_TIMEOUT_MS);
            gpMouseManager->SetPointer(
                mouseManager::DEFAULT_ARROW_POINTER, mouseManager::DEFAULT_SET);
            gpAdvManager->advWindow->set_background_animation(true);
            Era::announceWeek(gText);
            gpAdvManager->advWindow->set_background_animation(false);
        }
    } else {
        TurnOffAIMusic();
    }
}

i32 game::GetBoatsBuilt()
{
    i32 count = 0;
    for (i32 i = 0; i < boatPool.size(); i++) {
        if (boatPool[i].allocated)
            count++;
    }
    return count;
}

// Count at most one guild per town. A Castle with its second extra
// building also qualifies without a tavern.
i32 game::GetNumThievesGuilds(i32 iWhichPlayer)
{
    town* thisTown;
    i32 iThievesGuilds = 0;
    for (i32 i = 0; i < player[iWhichPlayer].numTowns; i++) {
        thisTown = &gpGame->townPool[player[iWhichPlayer].towns[i]];
        if (thisTown->HasBuilding(TAVERN_ID, false) ||
            (thisTown->townType == eTownCastle &&
             thisTown->HasBuilding(const_brotherhood_of_the_sword, false))) {
            iThievesGuilds++;
        }
    }
    return iThievesGuilds;
}

void game::SetMapSize(i32 width, i32 height)
{
    MAP_WIDTH = width;
    MAP_HEIGHT = height;
    gpSearchArray->Close();
}

// Never called.
i32 game::HeroIDToHeroPos(playerData* pPlayer, THeroID id)
{
    for (i32 i = 0; i < pPlayer->numHeroes; ++i) {
        if (pPlayer->heroes[i] == id)
            return i;
    }
    return -1;
}

// Never called. The slot of a town in a player's list, or -1.
i32 game::TownIDToTownPos(playerData* pPlayer, i32 id)
{
    for (i32 i = 0; i < pPlayer->numTowns; ++i) {
        if (pPlayer->towns[i] == id)
            return i;
    }
    return -1;
}

void game::SetMarketArtifacts()
{
    marketArtifacts[0] = GetRandomArtifactId(ArtifactClassTreasure);
    marketArtifacts[1] = GetRandomArtifactId(ArtifactClassTreasure);
    marketArtifacts[2] = GetRandomArtifactId(ArtifactClassTreasure);
    marketArtifacts[3] = GetRandomArtifactId(ArtifactClassMinor);
    marketArtifacts[4] = GetRandomArtifactId(ArtifactClassMinor);
    marketArtifacts[5] = GetRandomArtifactId(ArtifactClassMinor);
    marketArtifacts[6] = GetRandomArtifactId(ArtifactClassMajor);
}

void game::SetSummoningGenerators()
{
    i32 i;
    i32 player_id;
    playerData* pPlayer;
    town* pTown;

    for (player_id = 0; player_id < kNumPlayers; ++player_id) {
        if (!playerDead[player_id]) {
            pPlayer = &player[player_id];
            for (i = 0; i < pPlayer->numTowns; ++i) {
                pTown = GetTown(pPlayer->towns[i]);
                if (pTown->townType == eTownDungeon
                    && pTown->HasBuilding(const_portal_of_summoning, false))
                    pTown->SetSummoningGenerator();
            }
        }
    }
}

// Pick an unused tavern text and reset the pool after all 256 draws.
void game::SetCannedRumour()
{
    i32 x;
    i32 numValidRumours = 0;
    i32 rumourIndex;

    for (x = 0; x < RANDOM_TAVERN_RUMOUR_COUNT; x++) {
        if (!rumourAllocInfo[x])
            numValidRumours++;
    }

    if (!numValidRumours) {
        memset(rumourAllocInfo, 0, sizeof(rumourAllocInfo));
        numValidRumours = RANDOM_TAVERN_RUMOUR_COUNT;
    }

    rumourIndex = Random(1, numValidRumours);
    numValidRumours = 0;
    for (x = 0; x < RANDOM_TAVERN_RUMOUR_COUNT; x++) {
        if (!rumourAllocInfo[x])
            numValidRumours++;
        if (numValidRumours == rumourIndex) {
            // Retail bug: Mark the selected slot x, but display the row
            // indexed by the one-based roll. Row zero is never displayed.
            //
            // Row              0     1     2     3
            // Already used     yes   yes   no    no
            // First free row               x
            // Text for roll 1        ^
            //
            // A roll of 256 has no row, and a text table shorter than
            // 256 rows leaves rows without text: both give an empty
            // rumour. The original read past the table.
            //
            // The HD edition shows the row it marks: its guard against the
            // bad rolls takes the text by the slot, not by the roll.
            rumourAllocInfo[x] = true;
#if HOMM3_FIX_BUGS
            const i32 row = x;
#else
            // So does ERA.
            const bool showsMarkedRow = (gHDOptions.active && kHDFixTavernRumors) || Era::running();
            const i32 row = showsMarkedRow ? x : rumourIndex;
#endif
            const char* text = NULL;
            if (row < RANDOM_TAVERN_RUMOUR_COUNT)
                text = cRandomTavernText[row];
            strcpy(cCurRumour, text ? text : "");
            return;
        }
    }
}

void game::SetMapRumour()
{
    i32 x;
    i32 numValidRumours = 0;
    i32 rumourIndex;

    if (MapRumours.size() == 0) {
        SetCannedRumour();
        return;
    }

    for (x = 0; x < MapRumours.size(); ++x) {
        if (!MapRumours[x].Unavailable)
            ++numValidRumours;
    }

    if (!numValidRumours) {
        for (x = 0; x < MapRumours.size(); ++x)
            MapRumours[x].Unavailable = 0;
        numValidRumours = MapRumours.size();
    }

    rumourIndex = Random(1, numValidRumours);
    numValidRumours = 0;
    for (x = 0; x < MapRumours.size(); ++x) {
        if (!MapRumours[x].Unavailable)
            ++numValidRumours;
        if (numValidRumours == rumourIndex) {
            MapRumours[x].Unavailable = 1;
            strcpy(cCurRumour, MapRumours[x].RumourText.original().c_str());
            return;
        }
    }
}

// Try to find a single leader for the tavern gossip. On the first day,
// or after too many ties, fall back to a Grail clue if one is available.
void game::SetSpecialRumour()
{
    i32 iRoll = Random(1, 100);
    if (iRoll < g_specialRumourChance && get_current_turn() > 1) {
        i32 value[kNumPlayers];
        i8 index[kNumPlayers];
        i32 iRetries;

        iRetries = 0;
        while (iRetries++ < g_specialRumourAttempts) {
            // Retail bug: The roll includes 9. GetCategoryStats
            // handles only 0..8. A 9 leaves live players' scores unset
            // or reuses the values from the previous sort.
            i32 iRoll2 = Random(TG_STAT_ARTIFACTS, g_specialRumourLastCategory);
            GetCategoryStats(iRoll2, value, index);
            SortStats(value, index);

            if (value[0] != value[1]) {
                if (iRoll2 == TG_STAT_ARTIFACTS) {
                    sprintf(cCurRumour,
                            (*GameText)[
                                GENERAL_TEXT_RUMOR_STANDINGS_FIRST_FORMAT],
                            GetPlayerName(index[0]));
                } else if (iRoll2 == TG_STAT_ARMY_STRENGTH) {
                    sprintf(cCurRumour,
                            (*GameText)[
                                GENERAL_TEXT_RUMOR_STANDINGS_FIRST_FORMAT + 1],
                            GetPlayerName(index[0]));
                } else if (iRoll2 == TG_STAT_INCOME) {
                    sprintf(cCurRumour,
                            (*GameText)[
                                GENERAL_TEXT_RUMOR_STANDINGS_FIRST_FORMAT + 2],
                            GetPlayerName(index[0]));
                } else {
                    sprintf(cCurRumour,
                            (*GameText)[
                                GENERAL_TEXT_RUMOR_STANDINGS_FIRST_FORMAT + 3],
                            GetPlayerName(index[0]));
                }
                return;
            }
        }
    } else {
    grailRumour:
        if (!ultimateValid) {
            SetCannedRumour();
            return;
        }

        i32 iRoll2 = Random(1, 100);
        if (iRoll2 <= g_specialRumourLocationChance) {
            const i32 size = sMapHeader.Size;
            const EMapThird column = mapThird(ultimateX, size * 0.33, size * 0.66);
#if HOMM3_FIX_BUGS
            const EMapThird row = mapThird(ultimateY, size * 0.33, size * 0.66);
#else
            // Retail bug: both axes use ultimateX, so the rumour can
            // only describe the northwest, center or southeast.
            const EMapThird row = column;
#endif
            const i32 format = ultimateZ
                ? GENERAL_TEXT_RUMOR_GRAIL_BELOW_GROUND_FORMAT
                : GENERAL_TEXT_RUMOR_GRAIL_ABOVE_GROUND_FORMAT;
            sprintf(cCurRumour, (*GameText)[format], mapDirectionText(column, row));
        } else {
            type_point point(ultimateX, ultimateY,
                                        ultimateZ);
            const NewmapCell* cell = gpAdvManager->GetCell(point);
            sprintf(cCurRumour,
                    (*GameText)[GENERAL_TEXT_RUMOR_GRAIL_TERRAIN_FORMAT],
                    cRumourTerrainDescriptions[cell->GroundSet]);
        }
        return;
    }
    goto grailRumour;
}

void game::SetupNewRumour()
{
    i32 rumourType = Random(1, 100);
    if (rumourType < g_rumourMapThreshold)
        SetCannedRumour();
    else if (rumourType < g_rumourSpecialThreshold)
        SetMapRumour();
    else
        SetSpecialRumour();
}

// message is the event's own, in the player's language.
void game::GiveTimeEventReward(const TTimedEvent& thisEvent, const char* message)
{
    std::vector<type_dialog_resource> rewards;
    type_dialog_resource reward;
    i32 j;
    i32 iResToShow;
    i32 i;

    for (j = 0; j < NUM_RESOURCES; ++j) {
        iResToShow = thisEvent.ResQty[j];
        if (-iResToShow
            > gpGame->player[giCurPlayer].resources[j]) {
            iResToShow =
                -gpGame->player[giCurPlayer].resources[j];
        }

        gpGame->player[giCurPlayer].resources[j]
            += thisEvent.ResQty[j];
        if (gpGame->player[giCurPlayer].resources[j] < 0)
            gpGame->player[giCurPlayer].resources[j] = 0;

        if (j <= GOLD && iResToShow < 0)
            iResToShow -= type_dialog_resource::RESOURCE_LOSS_OFFSET;
        if (iResToShow) {
            reward.resource = EGameResource(j);
            reward.qualifier = iResToShow;
            rewards.push_back(reward);
        }
    }

    if (gpCurPlayer->IsLocalHuman()) {
        gpAdvManager->advWindow->UpdateResourceDisplay(true, true);
        // Retail bug: an event without a text or resources still shows an
        // empty window, for example one that only adds creatures to a town.
        extended_dialog(message, rewards);

        if (gbInCampaign) {
            // Each local reward on day 36 of the first Dragon's Blood
            // map halves the first four tiers and their upgrades.
            if (get_current_turn() == g_campaignPopulationEventDay
                && sCampaign.getCurrentCampaign() == CAMPAIGN_BLOOD
                && sCampaign.get_scenario_id() == GAME_SCENARIO_0) {
                for (i = 0; i < gpCurPlayer->numTowns; ++i) {
                    town* currentTown = GetTown(gpCurPlayer->towns[i]);
                    for (j = 0; j < 4; ++j) {
                        currentTown->population[j]
                            = currentTown->population[j] / 2;
                        currentTown->population[j + kNumCreatureTypesPerTown]
                            = currentTown->population[j + kNumCreatureTypesPerTown] / 2;
                    }
                }
            }
        }
    }
}

// Only the town's owner receives this event on their turn. Apply
// the resource changes before the town-specific rewards.
void game::GiveTownEventReward(const TTownEvent& thisEvent)
{
    town* thisTown = GetTown(thisEvent.TownNum);
    if (giCurPlayer == thisTown->playerOwner) {
        GiveTimeEventReward(thisEvent, thisEvent.Message.shown(
            MAP_TEXT_TOWN_EVENT, type_point(thisTown->mapX, thisTown->mapY, thisTown->mapZ)));
        thisTown->give_event_reward(thisEvent);
    }
}

void game::CheckForTimeEvent()
{
    i32 i;
    i32 iDay = get_current_turn();

    for (i = 0; i < worldMap.TimedEventList.size(); ++i) {
        const TTimedEvent& thisEvent = worldMap.TimedEventList[i];
        if ((IsHuman(giCurPlayer)
                 ? thisEvent.m_applyToHuman
                 : thisEvent.ApplyToComputer)
            && (thisEvent.PlayerFlags & giCurPlayerBit)) {
            if (thisEvent.FirstTime == iDay) {
                GiveTimeEventReward(thisEvent, thisEvent.Message.shown(MAP_TEXT_EVENT));
            } else if (thisEvent.Interval && iDay > thisEvent.FirstTime
                       && (iDay - thisEvent.FirstTime) % thisEvent.Interval
                           == 0) {
                GiveTimeEventReward(thisEvent, thisEvent.Message.shown(MAP_TEXT_EVENT));
            }
        }
    }
}

void game::CheckForTownEvent()
{
    i32 i;
    i32 iDay = get_current_turn();

    for (i = 0; i < worldMap.TownEventList.size(); ++i) {
        const TTownEvent& thisEvent = worldMap.TownEventList[i];
        if ((IsHuman(giCurPlayer)
                 ? thisEvent.m_applyToHuman
                 : thisEvent.ApplyToComputer)
            && (thisEvent.PlayerFlags & giCurPlayerBit)) {
            if (thisEvent.FirstTime == iDay) {
                GiveTownEventReward(thisEvent);
            } else if (thisEvent.Interval && iDay > thisEvent.FirstTime
                       && (iDay - thisEvent.FirstTime) % thisEvent.Interval == 0) {
                GiveTownEventReward(thisEvent);
            }
        }
    }
}

// Draw among usable exit tiles. An enemy occupying an exit can be
// attacked there. Friendly heroes block the exit. A whirlpool can
// contribute several tiles with the same excluded object ID. On a mirrored
// map most portals keep to the level the hero is on.
bool game::get_random_lith(const std::vector<type_point>& points,
                                    type_point& result, i32 cell_type,
                                    i32 excluded, i32 colour, i32 level) const
{
    i32 lith_count = points.size();
    i32 open_count = 0;
    i32 i;
    type_point exit_point;
    const NewmapCell* exit_cell;

    for (i = 0; i < lith_count; ++i) {
        exit_point = points[i];
        if (!gMirroredMap.Reaches(cell_type, colour, level, exit_point.z))
            continue;
        exit_cell = worldMap.cell(
            exit_point.x, exit_point.y, exit_point.z);
        if (exit_cell->type == HERO && exit_cell->is_trigger
            && !OnSameTeam(
                heroPool[exit_cell->GetHeroId()].playerOwner, giCurPlayer)) {
            ++open_count;
            continue;
        }
        if (exit_cell->type == cell_type
            && exit_cell->extraInfo != excluded
            && exit_cell->is_trigger) {
            ++open_count;
        }
    }

    if (open_count == 0)
        return false;

    open_count = Random(1, open_count);
    for (i = 0; i < lith_count; ++i) {
        exit_point = points[i];
        if (!gMirroredMap.Reaches(cell_type, colour, level, exit_point.z))
            continue;
        exit_cell = worldMap.cell(
            exit_point.x, exit_point.y, exit_point.z);
        if (exit_cell->type == HERO && exit_cell->is_trigger
            && !OnSameTeam(
                heroPool[exit_cell->GetHeroId()].playerOwner, giCurPlayer)) {
            if (--open_count == 0) {
                result = exit_point;
                return true;
            }
            continue;
        }
        if (exit_cell->type == cell_type
            && exit_cell->extraInfo != excluded
            && exit_cell->is_trigger) {
            if (--open_count == 0) {
                result = exit_point;
                return true;
            }
        }
    }
    return false;
}

// An entrance is none of the exits, so none is left out of its draw.
static const i32 g_noExcludedExit = -1;

// On a mirrored map the entrances of a colour can lead to each other
// (HD+ lists them among the exits).
bool game::get_random_lith_exit(const NewmapCell* entrance, i32 level,
                                type_point& result) const
{
    const i32 color = entrance->objectIndex;
    if (gMirroredMap.active && gMirroredMap.portals.JoinsEntrances(color))
        return get_random_lith(get_lith_exits(color), result, LITH_ONEWAY_ENTRANCE,
                               entrance->extraInfo, color, level);
    return get_random_lith(get_lith_exits(color), result, LITH_ONEWAY_EXIT, g_noExcludedExit,
                           color, level);
}

bool game::get_random_lith(const NewmapCell* lith, i32 level, type_point& result) const
{
    return get_random_lith(get_liths(lith->objectIndex), result, LITH_TWOWAY,
                           lith->extraInfo, lith->objectIndex, level);
}

bool game::get_random_whirlpool(i32 excluded, i32 level, type_point& result) const
{
    return get_random_lith(whirlpools, result, WHIRLPOOL, excluded, WHIRLPOOL_COLOUR, level);
}

type_point game::get_underground_gate_exit(const NewmapCell* cell) const
{
    if (cell->extraInfo >= underground_gate_exits.size())
        return NO_PATH_POINT;
    const i32 exit_gate = underground_gate_exits[cell->extraInfo];
    if (u32(exit_gate) >= underground_gates.size())
        return NO_PATH_POINT;

    type_point exit_point = underground_gates[exit_gate];
    const NewmapCell* exit_cell = worldMap.cell(exit_point.x, exit_point.y, exit_point.z);
    if (exit_cell->type == HERO && exit_cell->is_trigger)
        return exit_point;
    if (exit_cell->type != UNDERGROUND_GATE)
        return NO_PATH_POINT;
    return exit_point;
}

game::game()
{
    // Loading the first save can inspect the hero pool's experience
    // before LoadHeroPool has read it.
    for (i32 id = 0; id < kNumHeroes; ++id)
        heroPool[id].experience = 0;
    difficultyRating = 0;
    bNewCampaignStarted = 0;
    std::fill_n(&cGameFilename[0], sizeof(cGameFilename), static_cast<char>(0));
    memset(&sSetup, 0, sizeof(sSetup));
    std::fill_n(&playerDead[0], sizeof(playerDead), 0);
    day = 0;
    week = 0;
    month = 0;
    std::fill_n(&heroAllocInfo[0], sizeof(heroAllocInfo), hero::HERO_AVAILABILITY_FREE);

    std::fill_n(&m_heroPoolMap[0], sizeof(m_heroPoolMap) / sizeof(m_heroPoolMap[0]),
                ~std::bitset<kNumPlayers>());
    std::fill_n(&artifactAllocInfo[0], sizeof(artifactAllocInfo), false);
    std::fill_n(&reservedArtifactInfo[0], sizeof(reservedArtifactInfo), false);
    std::fill_n(&obeliskPool[0], sizeof(obeliskPool), 0);
    ultimateX = -1;
    ultimateY = -1;
    ultimateZ = -1;
    ultimateRadius = g_defaultGrailRadius;
    ultimateValid = 0;
    iGameType = GAME_TYPE_ROE;
    bIsCheater = 0;
    std::fill_n(&cCurRumour[0], sizeof(cCurRumour), static_cast<char>(0));
    numObelisks = 0;
    std::fill_n(&InfoFlags[0], sizeof(InfoFlags), 0);
    std::fill_n(&GuardFlags[0], sizeof(GuardFlags), 0);
    std::fill_n(&cartographerFlags[0], sizeof(cartographerFlags), 0);
    // Each cartographer reveals a different set of terrain types.
    //
    //   Terrain bit     9    8    7    6    5..0
    //                   rock sea  lava cave dirt through rough
    //   Sea              .    X    .    .    .
    //   Surface          .    .    X    .    X
    //   Underground      .    .    .    X    .
    cartographerMask[CARTOGRAPHER_WATER] = 1 << eTerrainWater;
    cartographerMask[CARTOGRAPHER_LAND] =
        (1 << eTerrainDirt) | (1 << eTerrainSand) | (1 << eTerrainGrass)
        | (1 << eTerrainSnow) | (1 << eTerrainSwamp) | (1 << eTerrainRough)
        | (1 << eTerrainLava);
    cartographerMask[CARTOGRAPHER_UNDERGROUND] = 1 << eTerrainSubterranean;
    initialize_game_data();
    std::fill_n(&rumourAllocInfo[0], sizeof(rumourAllocInfo), false);
    is_tutorial = false;
    bGrailAsked = false;
    m_replayingTurn = false;
}

game::~game()
{
    clear_event_records();
}

boat* game::GetHeroBoat(THeroID id, bool occupied)
{
    for (std::vector<boat>::iterator i = boatPool.begin(); i != boatPool.end(); i++) {
        if (i->allocated && i->occupying_hero == id
            && i->occupied == static_cast<u8>(occupied))
            return &*i;
    }
    return NULL;
}

bool game::IsHuman(i32 gamePos) const
{
    if (gamePos >= kNumPlayers || gamePos < 0)
        gamePos = 0;
    return player[gamePos].IsHuman();
}

bool game::IsLocalHuman(i32 gamePos) const
{
    if (gamePos >= kNumPlayers || gamePos < 0)
        return false;
    return player[gamePos].IsLocalHuman();
}

playerData* game::GetLocalPlayer()
{
    return &player[GetLocalPlayerGamePos()];
}

i32 game::GetLocalPlayerGamePos() const
{
    if (iMPNetProtocol == MP_HOTSEAT) {
        if (giCurPlayer < 0 || giCurPlayer >= kNumPlayers
            || !player[giCurPlayer].IsHuman())
            return GetLastHuman();
        return giCurPlayer;
    }
    return giThisGamePos;
}

// Seed from the Grail's position so the puzzle always uses the same
// offset. The Grail lies 7..11 tiles right and 6..10 tiles below the
// origin, on the same level.
type_point game::get_puzzle_origin() const
{
    type_point result;
    result.x = ultimateX - ADV_TILE_COLUMNS / 2;
    result.y = ultimateY - ADV_TILE_ROWS / 2;
    result.z = ultimateZ;

    SRand(ultimateX * 67843 + ultimateY * 81901 + 79451);
    result.x += SRandom(-TPuzzleWindow::GRAIL_OFFSET_LIMIT,
                        TPuzzleWindow::GRAIL_OFFSET_LIMIT);
    result.y += SRandom(-TPuzzleWindow::GRAIL_OFFSET_LIMIT,
                        TPuzzleWindow::GRAIL_OFFSET_LIMIT);
    return result;
}

const char* game::GetPlayerName(i32 gamePos)
{
    if (gamePos >= kNumPlayers || gamePos < 0)
        gamePos = 0;
    return player[gamePos].GetName();
}

i32 game::GetGamePosFromDPID(u32 dpid) const
{
    for (i32 i = 0; i < kNumPlayers; i++) {
        if (player[i].dpid == dpid)
            return i;
    }
    return -1;
}

bool game::IsLastHuman(i32 gamePos) const
{
    for (i32 i = gamePos + 1; i < kNumPlayers; ++i) {
        if (IsHuman(i))
            return false;
    }
    return true;
}

bool game::IsMultiplayer() const
{
    if (gbRemoteOn || iMPNetProtocol == MP_HOTSEAT)
        return true;
    return false;
}

i32 game::GetLastHuman() const
{
    for (i32 i = kNumPlayers - 1; i >= 0; --i) {
        if (player[i].IsHuman())
            return i;
    }
    return 0;
}

void game::ResetGame(i32 difficulty, i32 campaignMap,
                     NewSMapHeader* defaultMapHeader)
{
    for (i32 i = 0; i < kNumPlayers; ++i)
        gpGame->player[i].Init();

    sSetup.bThisFileInitialized = 0;
    gbGameOver = 0;
    townCheat = false;
    SetupOrigData();
    initialize_new_game(difficulty, campaignMap, defaultMapHeader, NULL);
    g_turnDuration.Clear();
    gbThisNetGotAdventureControl = 0;
    TSpellbookWindow::Reset();
    memset(GuardFlags, 0, sizeof(GuardFlags));
}

void game::add_monster(i32 identifier, type_point point)
{
    type_monster_link link;
    link.m_identifier = identifier;
    link.m_point = point;
    m_monsterLinks.push_back(link);
}

// The latest monster with this identifier wins. An absent monster
// returns the all-minus-one point.
type_point game::find_monster(i32 identifier)
{
    for (u32 i = m_monsterLinks.size(); i-- != 0;) {
        if (m_monsterLinks[i].m_identifier == identifier)
            return m_monsterLinks[i].m_point;
    }

    return NO_MAP_LOCATION;
}

template
bool load_object_vector(TAbstractFile* infile,
                      std::vector<type_creature_bank>& dest_vector);

template
bool save_vector(TAbstractFile* outfile, std::vector<type_point>& src_vector);

template
bool save_vector(TAbstractFile* outfile, std::vector<type_university>& src_vector);

template
bool save_object_vector(TAbstractFile* outfile,
                      std::vector<type_creature_bank>& src_vector);
