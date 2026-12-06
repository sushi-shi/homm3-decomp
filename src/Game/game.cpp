#include "prefs.h"
#include "text.h"
#include "bitset_iterator.h"
#include "packed_bits.h"
#include <algorithm>
#include <ctype.h>
#include <direct.h>
#include <io.h>
#include <fcntl.h>
#include <math.h>
#include <memory>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

#include "game.h"

#include "adventuremapwindow.h"
#include "advmgr.h"
#include "advmgr_objects.h"
#include "bitmap816.h"
#include "creature_bank.h"
#include "creaturetype.h"
#include "cursor.h"
#include "diff.h"
#include "exec.h"
#include "findpath.h"
#include "gamecontext.h"
#include "global.h"
#include "herospec.h"
#include "homm3_quotient.h"
#include "imm_mouse.h"
#include "initialize.h"
#include "inputmgr.h"
#include "kb.h"
#include "kbwin.h"
#include "misc.h"
#include "mousemgr.h"
#include "multiplayerwindow_globals.h"
#include "netgame.h"
#include "netplayer.h"
#include "puzzlewindow.h"
#include "quicktownwindow.h"
#include "recruit.h"
#include "remote.h"
#include "remotedlg.h"
#include "resourcedisplay.h"
#include "resourcemanager.h"
#include "savegame.h"
#include "smackmgr.h"
#include "soundmgr.h"
#include "spellbookwindow.h"
#include "terrain.h"
#include "timer.h"
#include "townmgr_globals.h"
#include "turn_update_msg.h"
#include "viewarmywindow.h"
#include "winfile.h"
#include "winmgr.h"

TCreatureType gCreatureGenerator4Types[2][4] = {
    { eCreatureAirElemental, eCreatureFireElemental, eCreatureEarthElemental, eCreatureWaterElemental },
    { eCreatureStoneGolem, eCreatureIronGolem, eCreatureGoldGolem, eCreatureDiamondGolem }
};
// The sprite-filename tables have the same ordered resource and town
// graphics. Complete appends the Conflux to the three town tables.
const char* gResourceSpriteFilenames[NUM_RESOURCES] = { "avtwood0.def", "avtmerc0.def", "avtore0.def", "avtsulf0.def", "avtcrys0.def", "avtgems0.def", "avtgold0.def" };
const char* gArtifactSpritePrefix = "ava%04d.def";
int gbGameOver = 0;

playerData* gpCurPlayer;
int giCurPlayer;

int ArtifactGoldResource[kNumPlayers];
THeroID playerHeroFaces[8];

// randtvrn.txt itself, kept alive because cRandomTavernText points into it.
// InitializeRandomTavernText is its only writer and nothing else in the
// image reads the slot.
const TTextResource* RandomTavernText;
// StartLocalPlayerTurn and remote turn handoff.
int g_playerTurn;
unsigned char giCurPlayerBit;
unsigned char giCurWatchPlayerBit;

type_point AI_attempt_puzzle_guess(long player);

// Hero-setup maps use the Dinkumware <utility>/<xtree> definitions. The
// per-TU /MT profile supplies the external _Lockit calls used by the tree
// scopes.

template <class T>
bool save_object_vector(TAbstractFile* outfile, std::vector<T>& srcVector);
template <class T>
bool load_object_vector(TAbstractFile* infile, std::vector<T>& destVector);

const int g_savedCreatureNone = 0xff;
const int g_savedMapCoordinateNone = 0xff;
// The on-disk hero-id domain playerData::load reads.
const int g_savedHeroNone = 0xff;
// The byte a map or save stores for no victory or loss condition
// (eVCNone, eLCNone).
const int g_savedConditionNone = 0xff;
const int g_savedHeroPre25First = 0x80;
const int g_savedHeroPre25Second = 0x81;
const int g_heroPre25SecondRemap = 0x9c;
const int g_mapVersionOldCampaignHeroIds = 14;
const int g_saveVersionLossHeroCoordinates = 16;
const int g_saveVersionCompleteHeroRoster = 25;
const int g_saveVersionMaxHeroLevel = 27;
const int g_saveVersionWideAlignments = 28;
const int g_saveVersionCustomHeroSetups = 30;
const int g_saveVersionCustomHeroAvailability = 31;
const int g_mapHeaderPaddingSize = 31;
const int g_campaignVictoryOverrideDays = 112;

static const char g_gamesDirectoryPrefix[] = ".\\GAMES\\";

// Calendar roll bounds and growth amounts used by PerWeek.
const int g_weeksPerMonth = 4;
const int g_specialWeekRollMax = 4;
const int g_creatureWeekGrowthBonus = 5;
const int g_monthEffectNormal = 0;
const int g_monthEffectCreature = 1;
const int g_monthEffectPlague = 2;
const int g_monthRollMax = 10;
const int g_monthNormalRollMax = 5;
const int g_monthCreatureRollMax = 9;
const int g_monthMonsterSpawnRollMax = 200;
const int g_monthMonsterDispositionMax = 10;
const int g_rumourMapThreshold = 33;
const int g_rumourSpecialThreshold = 66;
const int g_neutralTownOpenReinforcementChance = 40;
const int g_neutralTownFortifiedReinforcementChance = 80;

// The 256 canned-rumour text pointers are filled by the game-data loader.
const char* cRandomTavernText[256];

const int g_allRandomArtifactClasses = ArtifactClassTreasure
    | ArtifactClassMinor | ArtifactClassMajor | ArtifactClassRelic;

const int g_campaignPopulationEventDay = 36;

const int g_specialRumourFirstCategory = 6;
const int g_specialRumourLastCategory = 9;
const int g_specialRumourAttempts = 200;
const int g_specialRumourChance = 80;
const int g_specialRumourLocationChance = 50;

// The placement loop works over the 47 pieces below the last one.
const int g_obeliskCount = 48;
const int g_puzzlePlaceablePieces = 47;

const int g_blackBoxRandomAny = 1;
const int g_blackBoxRandomTreasure = 2;
const int g_blackBoxRandomMinor = 3;
const int g_blackBoxRandomMajor = 4;
const int g_blackBoxRandomRelic = 5;
const int g_pyramidSpellLevel = 5;
const int g_shrineLevelOne = 1;
const int g_shrineLevelTwo = 2;
const int g_shrineLevelThree = 3;
const unsigned char g_whirlpoolTriggerXOffset = 2;
const unsigned char g_whirlpoolTriggerYOffset = 1;

const int g_gameDifficultyEasy = 0;
const int g_gameDifficultyExpert = 3;
const int g_gameDifficultyImpossible = 4;

bool InitializeRandomTavernText()
{
    RandomTavernText = ResourceManager::GetText(
        "randtvrn.txt");
    if (RandomTavernText == NULL)
        return false;
    for (int x = 0; x < 256; x++)
        cRandomTavernText[x] = RandomTavernText->GetText(x);
    return true;
}

void HeroExtra::reset(int heroId)
{
    Owner = -1;
    id = heroId;
    m_objRef = 0;
    location = type_point(-1, -1, -1);
    PatrolRadius = -1;
    bCustomName = 0;
    m_customExperience = false;
    bCustomPortraitNumber = 0;
    bCustomSecondarySkills = 0;
    bCustomArmies = 0;
    GroupFormation = 0;
    bCustomArtifacts = 0;
    m_hasCustomBiography = false;
    m_biography = std::string();
    m_sex = -1;
    m_customSpells = false;
    m_customPrimarySkills = false;
}

generator::generator()
    : genClass(-1), genType(-1)
{
    playerOwner = -1;
    mapX = -1;
    mapY = -1;
    mapZ = -1;
    town_id = -1;
    for (int i = 0; i < 4; i++) {
        type[i] = eCreatureNone;
        population[i] = 0;
    }
}

bool generator::load(TAbstractFile* infile)
{
    if (infile->read(&playerOwner, sizeof(playerOwner)) !=
        sizeof(playerOwner))
        return false;
    if (infile->read(&genClass, sizeof(genClass)) != sizeof(genClass))
        return false;
    if (infile->read(&genType, sizeof(genType)) != sizeof(genType))
        return false;

    for (int i = 0; i < 4; i++) {
        type[i] = TCreatureType(readValue<unsigned char>(infile));
        if (type[i] == g_savedCreatureNone)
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

    bool success =
        infile->read(&town_id, sizeof(town_id)) == sizeof(town_id);
    return success;
}

bool generator::save(TAbstractFile* outfile)
{
    outfile->write(&playerOwner, sizeof(playerOwner));
    outfile->write(&genClass, sizeof(genClass));
    outfile->write(&genType, sizeof(genType));

    for (int i = 0; i < 4; i++) {
        writeValue<char>(outfile, type[i]);
    }

    outfile->write(population, sizeof(population));
    outfile->write(&mapX, sizeof(mapX));
    outfile->write(&mapY, sizeof(mapY));
    outfile->write(&mapZ, sizeof(mapZ));
    guards.save(outfile);
    bool saved =
        outfile->write(&town_id, sizeof(town_id)) == sizeof(town_id);
    return saved;
}

void generator::remove_bonus()
{
    if (playerOwner < 0)
        return;

    playerData& player = gpGame->player[playerOwner];
    int alignment = gpGame->getAlignment(type[0]);
    if (alignment == eTownNeutral)
        return;

    for (long i = 0; i < player.numTowns; i++) {
        town* currentTown = gpGame->GetTown(player.towns[i]);
        if (currentTown->townType == alignment)
            currentTown->change_generator_bonus(type[0], -1);
    }
}

void generator::update_bonus()
{
    if (playerOwner < 0)
        return;

    playerData& player = gpGame->player[playerOwner];
    int creature = type[0];
    int townType = gpGame->getAlignment(creature);
    if (townType == -1)
        return;

    for (long i = 0; i < player.numTowns; i++) {
        town* this_town = gpGame->GetTown(player.towns[i]);
        if (this_town->townType == townType)
            this_town->change_generator_bonus(type[0], 1);
    }
}

void generator::set_owner(long owner)
{
    if (owner == playerOwner)
        return;

    remove_bonus();
    playerOwner = owner;
    update_bonus();
}

void generator::Initialize(long new_owner)
{
    for (int slot = 0; slot < 4; slot++) {
        type[slot] = eCreatureNone;
        population[slot] = 0;
    }
    guards.Initialize();

    const TCreatureType* types;
    int count;
    if (genClass == CREATURE_GENERATOR_1) {
        int generatorType = genType;
        types = &gCreatureGenerator1Types[generatorType];
        count = 1;
    } else {
        int generatorType = genType;
        types = gCreatureGenerator4Types[generatorType];
        count = 4;
    }

    town_id = -1;
    playerOwner = -1;
    while (count--) {
        type[count] = types[count];
    }

    Grow(1);
    set_owner(new_owner);
}

void generator::Grow(int unusedArg)
{
    guards.Initialize();
    for (long i = 0; i < 4; i++) {
        if (type[i] != eCreatureNone) {
            population[i] = akCreatureTypeTraits[type[i]].growthRate;
            const TCreatureTypeTraits* traits =
                &akCreatureTypeTraits[type[i]];
            if (traits->level >= 4) {
                guards.Add(type[i], population[i] * 3, -1);
            }
        }
    }
}

static long get_day_bonus(EGameResource resource, long week_bonus, long day)
{
    long result = week_bonus / 7;
    long remainder = week_bonus % 7;
    if ((day - resource + 6) % 7 < remainder)
        ++result;
    return result;
}

// The two Rampart tests read the building mask longhand.
void game::calculate_production()
{
    static long mine_production[NUM_RESOURCES] = { 2, 1, 2, 1, 1, 1, 1000 };
    static double handicap[3] = { 0.0, 0.15, 0.3 };
    long player_id;
    long i;
    EGameResource resource;
    double player_handicap;
    for (player_id = 0; player_id < kNumPlayers; ++player_id) {
        if (!playerDead[player_id]) {
            long (&production)[NUM_RESOURCES] =
                player[player_id].ai.turnProductionResource;
            for (i = 0; i < static_cast<int>(sizeof(production) / sizeof(production[0])); ++i)
                production[i] = 0;
        }
    }

    long mine_id;
    for (mine_id = 0; mine_id < minePool.size(); ++mine_id) {
        mine& current_mine = minePool[mine_id];
        if (current_mine.playerOwner >= 0 && current_mine.type < GOLD) {
            player[current_mine.playerOwner]
                .ai.turnProductionResource[current_mine.type] +=
                    mine_production[current_mine.type];
        }
    }

    unsigned char crystalDragonIncome[kNumPlayers];
    memset(crystalDragonIncome, 0, sizeof(crystalDragonIncome));
    long town_id;
    for (town_id = 0; town_id < townPool.size(); ++town_id) {
        town& current_town = townPool[town_id];
        if (current_town.playerOwner < 0)
            continue;

        playerData& current_player = player[current_town.playerOwner];
        long* production = current_player.ai.turnProductionResource;
        if (current_town.HasBuilding(MARKETPLACE_SILO_ID, false)) {
            int* silo_income = current_town.get_silo_income();
            for (i = 0; i < NUM_RESOURCES; ++i)
                production[i] += silo_income[i];
        }

        if (current_town.get_army().get_creature_total(eCreatureCrystalDragon) > 0)
            crystalDragonIncome[current_town.playerOwner] = 1;

        if (current_town.townType == TOWN_RAMPART && day == 1) {
            if ((current_town.get_building_mask() & bitNumber[EXTRA_1_ID]) != 0)
                production[GOLD] += current_player.resources[GOLD] / 10;
            if ((current_town.get_building_mask() & bitNumber[SPECIAL_BUILDING_ID]) != 0
                && current_town.pond_amount > 0)
                production[current_town.pond_resource] += current_town.pond_amount;
        }
    }

    for (player_id = 0; player_id < kNumPlayers; ++player_id) {
        if (playerDead[player_id])
            continue;
        playerData& current_player = player[player_id];
        long (&production)[NUM_RESOURCES] = current_player.ai.turnProductionResource;
        int cornucopias = current_player.NumOfGivenArtifact(
            eArtifactCornucopia) * 5;
        production[SULFUR] += cornucopias + current_player.NumOfGivenArtifact(
            eArtifactEversmokingRingOfSulfur);
        production[MERCURY] += cornucopias + current_player.NumOfGivenArtifact(
            eArtifactEverpouringVialOfMercury);
        production[GEMS] += cornucopias + current_player.NumOfGivenArtifact(
            eArtifactRingOfInfiniteGems);
        production[WOOD] += current_player.NumOfGivenArtifact(
            eArtifactInexhaustableCartOfLumber);
        production[ORE] += current_player.NumOfGivenArtifact(
            eArtifactInexhaustableCartOfOre);
        production[CRYSTAL] += cornucopias + current_player.NumOfGivenArtifact(
            eArtifactEverflowingCrystalCloak);
        production[GOLD] += ComputeDailyGold(player_id, false);
    }

    for (i = 0; i < kNumHeroes; ++i) {
        const hero& currHero = heroPool[i];
        if (currHero.playerOwner == -1)
            continue;
        if (currHero.heroArmy.get_creature_total(eCreatureCrystalDragon) > 0)
            crystalDragonIncome[currHero.playerOwner] = 1;
        long (&production)[NUM_RESOURCES] =
            player[currHero.playerOwner].ai.turnProductionResource;
        if (akHeroSpecificAbilities[i].m_type == eHeroAbilityResource) {
            if (akHeroSpecificAbilities[i].m_subject >= WOOD
                && akHeroSpecificAbilities[i].m_subject <= GEMS)
                ++production[akHeroSpecificAbilities[i].m_subject];
        }
    }

    for (player_id = 0; player_id < kNumPlayers; ++player_id) {
        if (day == 1 && crystalDragonIncome[player_id])
            player[player_id].ai.turnProductionResource[CRYSTAL] += 3;
    }

    if (sSetup.difficulty > 2) {
        for (player_id = 0; player_id < kNumPlayers; ++player_id) {
            if (IsHuman(player_id) || playerDead[player_id])
                continue;
            playerData& current_player = player[player_id];
            long (&production)[NUM_RESOURCES] = current_player.ai.turnProductionResource;
            production[WOOD] += get_day_bonus(
                WOOD, production[WOOD] * 7 / 4, day);
            production[ORE] += get_day_bonus(
                ORE, production[ORE] * 7 / 4, day);
            for (resource = WOOD; resource < GOLD;
                 resource = EGameResource(resource + 1)) {
                long weeklyBonus = (sSetup.difficulty - 2) * production[resource];
                production[resource] += get_day_bonus(
                    resource, weeklyBonus, day);
            }
        }
    }

    for (player_id = 0; player_id < kNumPlayers; ++player_id) {
        if (!sSetup.handicap[player_id] || playerDead[player_id])
            continue;
        playerData& current_player = player[player_id];
        player_handicap = handicap[sSetup.handicap[player_id]];
        long (&production)[NUM_RESOURCES] = current_player.ai.turnProductionResource;
        for (resource = WOOD; resource < GOLD;
                 resource = EGameResource(resource + 1))
            production[resource] -= production[resource] * player_handicap;
    }
}

int game::LoadSignPool(TAbstractFile* infile)
{
    int count;
    int x;
    char char_buffer;

    count = infile->read(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;

    // Retail bug: the count travels through a signed char (SaveSignPool
    // writes it the same way), so more than 127 signs resize to a negative
    // count here. The mine, garrison, boat and town pools use an unsigned
    // byte.
    signPool.resize(char_buffer);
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

int game::SaveSignPool(TAbstractFile* outfile)
{
    int count;
    int x;
    char char_buffer;

    char_buffer = signPool.size();
    count = outfile->write(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char))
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

int game::LoadMinePool(TAbstractFile* infile, int saveVersion)
{
    unsigned char count;
    int x;
    char char_buffer;
    if (readValue(infile, count) < sizeof(unsigned char))
        return -1;
    minePool.resize(static_cast<unsigned char>(count));

    for (x = 0; x < minePool.size(); ++x) {
        if (readValue(infile, char_buffer)
            < sizeof(char_buffer))
            return -1;
        minePool[x].playerOwner = char_buffer;
        if (readValue(infile, char_buffer)
            < sizeof(char_buffer))
            return -1;
        minePool[x].type = char_buffer;
        if (readValue(infile, char_buffer)
            < sizeof(char_buffer))
            return -1;
        minePool[x].is_abandoned = char_buffer != 0;

        if (saveVersion >= 25) {
            minePool[x].m_guards.load(infile);
        } else {
            armyGroup* guards = &minePool[x].m_guards;
            guards->Initialize();
            int typeValue = readValue<signed char>(infile);
            int amountValue = readValue<signed char>(infile);
            if (typeValue != -1 && amountValue > 0)
                guards->Add(typeValue, amountValue, -1);
        }

        if (readValue(infile, count) < sizeof(unsigned char))
            return -1;
        minePool[x].mapX = static_cast<unsigned char>(count);
        if (readValue(infile, count) < sizeof(unsigned char))
            return -1;
        minePool[x].mapY = static_cast<unsigned char>(count);
        if (readValue(infile, count) < sizeof(unsigned char))
            return -1;
        minePool[x].mapZ = static_cast<unsigned char>(count);
    }
    return 0;
}

int game::SaveMinePool(TAbstractFile* outfile)
{
    int count;
    int x;
    unsigned char uchar_buffer;
    char char_buffer;

    uchar_buffer = minePool.size();
    count = writeScalar(outfile, uchar_buffer);
    if (count < sizeof(uchar_buffer))
        return -1;

    for (x = 0; x < minePool.size(); ++x) {
        char_buffer = minePool[x].playerOwner;
        count = writeScalar(outfile, char_buffer);
        if (count < sizeof(char_buffer))
            return -1;
        char_buffer = minePool[x].type;
        count = writeScalar(outfile, char_buffer);
        if (count < sizeof(char_buffer))
            return -1;
        char_buffer = minePool[x].is_abandoned;
        count = writeScalar(outfile, char_buffer);
        if (count < sizeof(char_buffer))
            return -1;

        minePool[x].m_guards.save(outfile);

        uchar_buffer = minePool[x].mapX;
        count = writeScalar(outfile, uchar_buffer);
        if (count < sizeof(uchar_buffer))
            return -1;
        uchar_buffer = minePool[x].mapY;
        count = writeScalar(outfile, uchar_buffer);
        if (count < sizeof(uchar_buffer))
            return -1;
        uchar_buffer = minePool[x].mapZ;
        count = writeScalar(outfile, uchar_buffer);
        if (count < sizeof(uchar_buffer))
            return -1;
    }
    return 0;
}

int game::LoadGarrisonPool(TAbstractFile* infile, int saveVersion)
{
    int count;
    int x;
    unsigned char uchar_buffer;
    char char_buffer;

    count = infile->read(&uchar_buffer, sizeof(uchar_buffer));
    if (count < sizeof(uchar_buffer))
        return -1;

    garrisonPool.resize(uchar_buffer);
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

        if (saveVersion < 28) {
            garrisonPool[x].m_removableTroops = !gbInCampaign;
        } else {
            garrisonPool[x].m_removableTroops =
                readValue<char>(infile) != 0;
        }
    }
    return 0;
}

int game::SaveGarrisonPool(TAbstractFile* outfile)
{
    int count;
    int x;
    unsigned char uchar_buffer;
    char char_buffer;

    uchar_buffer = garrisonPool.size();
    count = writeScalar(outfile, uchar_buffer);
    if (count < sizeof(uchar_buffer))
        return -1;

    for (x = 0; x < garrisonPool.size(); ++x) {
        char_buffer = garrisonPool[x].playerOwner;
        count = writeScalar(outfile, char_buffer);
        if (count < sizeof(char_buffer))
            return -1;

        garrisonPool[x].garrisonArmy.save(outfile);

        uchar_buffer = garrisonPool[x].mapX;
        count = writeScalar(outfile, uchar_buffer);
        if (count < sizeof(uchar_buffer))
            return -1;
        uchar_buffer = garrisonPool[x].mapY;
        count = writeScalar(outfile, uchar_buffer);
        if (count < sizeof(uchar_buffer))
            return -1;
        uchar_buffer = garrisonPool[x].mapZ;
        count = writeScalar(outfile, uchar_buffer);
        if (count < sizeof(uchar_buffer))
            return -1;

        writeValue<unsigned char>(outfile, garrisonPool[x].m_removableTroops);
    }
    return 0;
}

int game::LoadBoatPool(TAbstractFile* infile)
{
    unsigned short ushort_buffer;
    int count;
    int x;
    unsigned char uchar_buffer;
    char char_buffer;

    count = infile->read(&uchar_buffer, sizeof(uchar_buffer));
    if (count < sizeof(uchar_buffer))
        return -1;

    boatPool.resize(uchar_buffer);
    for (x = 0; x < boatPool.size(); ++x) {
        count = infile->read(&char_buffer, sizeof(char_buffer));
        if (count < sizeof(char_buffer))
            return -1;
        boatPool[x].allocated = char_buffer != 0;

        count = infile->read(&uchar_buffer, sizeof(uchar_buffer));
        if (count < sizeof(uchar_buffer))
            return -1;
        boatPool[x].id = uchar_buffer;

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

        count = infile->read(&char_buffer, sizeof(char_buffer));
        if (count < sizeof(char_buffer))
            return -1;
        boatPool[x].occupied = char_buffer != 0;
        if (!boatPool[x].load(infile))
            return -1;
    }
    return 0;
}

int game::SaveBoatPool(TAbstractFile* outfile)
{
    unsigned short ushort_buffer;
    int count;
    int x;
    unsigned char uchar_buffer;
    char char_buffer;

    uchar_buffer = boatPool.size();
    count = writeScalar(outfile, uchar_buffer);
    if (count < sizeof(unsigned char))
        return -1;

    for (x = 0; x < boatPool.size(); ++x) {
        char_buffer = boatPool[x].allocated;
        count = writeScalar(outfile, char_buffer);
        if (count < sizeof(char))
            return -1;
        uchar_buffer = boatPool[x].id;
        count = writeScalar(outfile, uchar_buffer);
        if (count < sizeof(unsigned char))
            return -1;
        char_buffer = boatPool[x].type;
        count = writeScalar(outfile, char_buffer);
        if (count < sizeof(char))
            return -1;
        char_buffer = boatPool[x].facing;
        count = writeScalar(outfile, char_buffer);
        if (count < sizeof(char))
            return -1;
        char_buffer = boatPool[x].playerOwner;
        count = writeScalar(outfile, char_buffer);
        if (count < sizeof(char))
            return -1;

        ushort_buffer = boatPool[x].occupying_hero;
        count = writeScalar(outfile, ushort_buffer);
        if (count < sizeof(unsigned short))
            return -1;

        char_buffer = boatPool[x].occupied;
        count = writeScalar(outfile, char_buffer);
        if (count < sizeof(char))
            return -1;
        if (!boatPool[x].save(outfile))
            return -1;
    }
    return 0;
}

// original LoadObeliskPool.
int game::LoadObeliskPool(TAbstractFile* infile)
{
    char char_buffer;
    int count = readValue(infile, char_buffer);
    if (count < sizeof(char_buffer))
        return -1;
    numObelisks = char_buffer;
    count = readValue(infile, obeliskPool);
    if (count < sizeof(obeliskPool))
        return -1;
    return 0;
}

// original SaveObeliskPool. The ordinary writer mirrors the reader.
int game::SaveObeliskPool(TAbstractFile* outfile)
{
    char char_buffer = numObelisks;
    int count = outfile->write(&char_buffer, sizeof(char_buffer));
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
    currHero = -1;
    currTown = 0;
    shipyards.clear();

    puzzle_guess.x = -1;
    puzzle_guess.y = -1;
    puzzle_guess.z = -1;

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
    memset(&ai, 0, sizeof(ai));
    int hc;
    for (hc = 0; hc < static_cast<int>(sizeof(heroes) / sizeof(heroes[0])); ++hc)
        heroes[hc] = eHeroNone;
    memset(towns, 0xff, sizeof(towns));
    isLocal = false;
    isHuman = false;
    quickCombat = 0;
    placement_help_enabled = 1;
    m_assembledCombinations.reset();
    ClearNetInfo();
}

bool playerData::HasCapitol()
{
    int i = 0;
    int townCount = numTowns;

    if (townCount <= 0)
        return false;
    do {
        if (gpGame->GetTown(towns[i])->HasBuilding(HALL_CAPITOL_ID, false))
            return true;
    } while (++i < townCount);
    return false;
}

bool playerData::add_garrison_hero(town* our_town)
{
    int i;
    hero* our_hero;
    int found;

    if (our_town->occupyingHero < 0)
        return false;
    if (our_town->garrisonHero >= 0)
        return false;

    our_hero = gpGame->GetHero(our_town->occupyingHero);
    if (!our_hero->heroArmy.Merge(&our_town->get_army()))
        return false;

    gpGame->record_hide_hero(our_hero, our_hero->playerOwner, 0);

    if (gbRemoteOn) {
        CMCHideHero hideHero(our_hero->id);
        SendMapChange(&hideHero);
    }

    found = FindHero(our_hero->id);
    our_hero->restore_cell();

    for (i = found; i < numHeroes - 1; ++i)
        heroes[i] = heroes[i + 1];
    heroes[numHeroes - 1] = eHeroNone;

    if (currHero == our_hero->id) {
        currHero = -1;
        if (giCurPlayer == our_hero->playerOwner) {
            gpAdvManager->cursorVisible = false;
            gpAdvManager->bCurHeroMobile = false;
        }
    }
    --numHeroes;

    our_town->garrisonHero = our_hero->id;
    our_town->occupyingHero = -1;
    return true;
}

void playerData::SetName(char* cNewName)
{
    strncpy(cName, cNewName, 20);
}

void playerData::AssignNetInfo(CNetPlayerInfo* pNetPlayerInfo)
{
    SetName(pNetPlayerInfo->sName);
    dpid = pNetPlayerInfo->dpid;
    isHuman = true;
}

void playerData::GetNetInfo(CNetPlayerInfo* pNetPlayerInfo)
{
    strcpy(pNetPlayerInfo->sName, cName);
    pNetPlayerInfo->dpid = dpid;
}

void playerData::ClearNetInfo()
{
    strcpy(cName, GameText->GetText(GENERAL_TEXT_DEFAULT_PLAYER_NAME));
    dpid = 0;
    isHuman = false;
    isLocal = false;
}

int __fastcall readHeroId(TAbstractFile* infile, int mapVersion)
{
    int heroId = readValue<unsigned char>(infile);
    if (heroId == g_savedHeroNone)
        return -1;
    if (mapVersion == g_mapVersionOldCampaignHeroIds) {
        if (heroId == g_savedHeroPre25First)
            return eHeroCatherine;
        if (heroId == g_savedHeroPre25Second)
            return g_heroPre25SecondRemap;
    }
    return heroId;
}

int __fastcall loadHeroId(TAbstractFile* infile, int saveVersion)
{
    int heroId = readValue<unsigned char>(infile);
    if (heroId == g_savedHeroNone)
        return -1;
    if (saveVersion < g_saveVersionCompleteHeroRoster) {
        if (heroId == g_savedHeroPre25First)
            return eHeroCatherine;
        if (heroId == g_savedHeroPre25Second)
            return g_heroPre25SecondRemap;
    }
    return heroId;
}

static int loadHeroIdShort(TAbstractFile* infile, int saveVersion)
{
    int heroId = readValue<short>(infile);
    if (saveVersion < g_saveVersionCompleteHeroRoster) {
        if (heroId == g_savedHeroPre25First)
            heroId = eHeroCatherine;
        else if (heroId == g_savedHeroPre25Second)
            heroId = g_heroPre25SecondRemap;
    }
    return heroId;
}

int playerData::load(TAbstractFile* infile, int saveVersion)
{
    char char_buffer;
    if (readValue(infile, char_buffer) < sizeof(char_buffer))
        return -1;
    color = char_buffer;
    if (readValue(infile, char_buffer) < sizeof(char_buffer))
        return -1;
    numHeroes = char_buffer;

    currHero = loadHeroId(infile, saveVersion);

    int i;
    for (i = 0; i < playerData::HERO_SLOT_COUNT; i++) {
        heroes[i] = static_cast<THeroID>(loadHeroId(infile, saveVersion));
    }

    for (i = 0; i < 2; i++) {
        recruits[i] = static_cast<THeroID>(loadHeroId(infile, saveVersion));
    }

    unsigned char uchar_buffer;
    if (readValue(infile, uchar_buffer) < sizeof(uchar_buffer))
        return -1;
    startingNumHeroes = uchar_buffer;

    int count;
    if (readValue(infile, count) < sizeof(count))
        return -1;
    personality = count;

    if (readValue(infile, char_buffer) < sizeof(char_buffer))
        return -1;
    extraPuzzlePieces = char_buffer;

    if (infile->read(&puzzle_guess, sizeof(puzzle_guess)) < sizeof(puzzle_guess))
        return -1;

    if (readValue(infile, char_buffer) < sizeof(char_buffer))
        return -1;
    iDeathCountDown = char_buffer;
    if (readValue(infile, char_buffer) < sizeof(char_buffer))
        return -1;
    numTowns = char_buffer;
    if (readValue(infile, char_buffer) < sizeof(char_buffer))
        return -1;
    currTown = char_buffer;

    for (i = 0; i < 0x48; i++) {
        if (readValue(infile, char_buffer) < sizeof(char_buffer))
            return -1;
        towns[i] = char_buffer;
    }

    for (i = 0; i < NUM_RESOURCES; i++) {
        if (readValue(infile, count) < sizeof(count))
            return -1;
        resources[i] = count;
    }

    unsigned long uint_buffer;
    if (readValue(infile, uint_buffer) < sizeof(uint_buffer))
        return -1;
    MysticalGardenFlags = uint_buffer;
    if (readValue(infile, uint_buffer) < sizeof(uint_buffer))
        return -1;
    MagicSpringFlags = uint_buffer;
    if (readValue(infile, uint_buffer) < sizeof(uint_buffer))
        return -1;
    DeadGuyFlags = uint_buffer;
    if (readValue(infile, uint_buffer) < sizeof(uint_buffer))
        return -1;
    LeanToFlags = uint_buffer;

    if (readValue(infile, uchar_buffer) < sizeof(uchar_buffer))
        return -1;
    placement_help_enabled = uchar_buffer != 0;

    if (saveVersion >= 37) {
        m_assembledCombinations = readPackedBits<12>(infile);
    }
    return 0;
}

// The write side of load, minus the version remap: a saver only ever emits
// the current format. The tavern pair is written longhand here where load
// loops over it, and the trailing combination-artifact word is
// unconditional. The combination mask goes out through writePackedBits
// (packed_bits.h). The bit counter is declared in its loop after the fill.
int playerData::save(TAbstractFile* outfile)
{
    unsigned long uint_buffer;
    int int_buffer;
    int count;
    int x;
    unsigned char uchar_buffer;
    char char_buffer;

    char_buffer = color;
    count = writeScalar(outfile, char_buffer);
    if (count < sizeof(char))
        return -1;
    char_buffer = numHeroes;
    count = writeScalar(outfile, char_buffer);
    if (count < sizeof(char))
        return -1;
    char_buffer = static_cast<char>(currHero);
    count = writeScalar(outfile, char_buffer);
    if (count < sizeof(char))
        return -1;

    for (x = 0; x < playerData::HERO_SLOT_COUNT; x++) {
        char_buffer = static_cast<char>(heroes[x]);
        count = writeScalar(outfile, char_buffer);
        if (count < sizeof(char))
            return -1;
    }

    char_buffer = static_cast<char>(recruits[0]);
    count = writeScalar(outfile, char_buffer);
    if (count < sizeof(char))
        return -1;
    char_buffer = static_cast<char>(recruits[1]);
    count = writeScalar(outfile, char_buffer);
    if (count < sizeof(char))
        return -1;

    uchar_buffer = startingNumHeroes;
    count = writeScalar(outfile, uchar_buffer);
    if (count < sizeof(unsigned char))
        return -1;

    int_buffer = personality;
    count = writeScalar(outfile, int_buffer);
    if (count < sizeof(int))
        return -1;

    char_buffer = extraPuzzlePieces;
    count = writeScalar(outfile, char_buffer);
    if (count < sizeof(char))
        return -1;

    count = outfile->write(&puzzle_guess, sizeof(puzzle_guess));
    if (count < sizeof(puzzle_guess))
        return -1;

    char_buffer = iDeathCountDown;
    count = writeScalar(outfile, char_buffer);
    if (count < sizeof(char))
        return -1;
    char_buffer = numTowns;
    count = writeScalar(outfile, char_buffer);
    if (count < sizeof(char))
        return -1;
    char_buffer = currTown;
    count = writeScalar(outfile, char_buffer);
    if (count < sizeof(char))
        return -1;

    for (x = 0; x < 0x48; x++) {
        char_buffer = towns[x];
        count = writeScalar(outfile, char_buffer);
        if (count < sizeof(char))
            return -1;
    }

    for (x = 0; x < NUM_RESOURCES; x++) {
        int_buffer = resources[x];
        count = writeScalar(outfile, int_buffer);
        if (count < sizeof(int))
            return -1;
    }

    uint_buffer = MysticalGardenFlags;
    count = writeScalar(outfile, uint_buffer);
    if (count < sizeof(unsigned long))
        return -1;
    uint_buffer = MagicSpringFlags;
    count = writeScalar(outfile, uint_buffer);
    if (count < sizeof(unsigned long))
        return -1;
    uint_buffer = DeadGuyFlags;
    count = writeScalar(outfile, uint_buffer);
    if (count < sizeof(unsigned long))
        return -1;
    uint_buffer = LeanToFlags;
    count = writeScalar(outfile, uint_buffer);
    if (count < sizeof(unsigned long))
        return -1;

    uchar_buffer = placement_help_enabled;
    count = writeScalar(outfile, uchar_buffer);
    if (count < sizeof(unsigned char))
        return -1;

    writePackedBits(outfile, m_assembledCombinations);
    return 0;
}

int game::LoadPlayerData(TAbstractFile* infile, int saveVersion)
{
    for (int x = 0; x < kNumPlayers; ++x) {
        int err = player[x].load(infile, saveVersion);
        if (err < 0)
            return err;
    }
    return 0;
}

int game::SavePlayerData(TAbstractFile* outfile)
{
    for (int x = 0; x < kNumPlayers; ++x) {
        int err = player[x].save(outfile);
        if (err < 0)
            return err;
    }
    return 0;
}

int game::LoadTownPool(TAbstractFile* infile, int saveVersion)
{
    unsigned char uchar_buffer;
    int count = readValue(infile, uchar_buffer);
    if (count < sizeof(uchar_buffer))
        return -1;
    townPool.resize(uchar_buffer);
    for (int x = 0; x < townPool.size(); ++x) {
        int err = townPool[x].load(infile, saveVersion);
        if (err < 0)
            return err;
    }
    return 0;
}

int game::SaveTownPool(TAbstractFile* outfile)
{
    unsigned char uchar_buffer = townPool.size();
    int count = outfile->write(&uchar_buffer, sizeof(uchar_buffer));
    if (count < sizeof(uchar_buffer))
        return -1;
    for (int x = 0; x < townPool.size(); ++x) {
        int err = townPool[x].save(outfile);
        if (err < 0)
            return err;
    }
    return 0;
}

int game::SaveHeroPool(TAbstractFile* outfile)
{
    // Complete's 156-entry loop uses an unsigned bound in its expansion
    // inside game::Save.
    for (unsigned int x = 0; x < kNumHeroes; ++x) {
        int err = heroPool[x].save(outfile);
        if (err < 0)
            return err;
    }
    return 0;
}

int game::LoadHeroPool(TAbstractFile* infile, int saveVersion)
{
    int heroCount = kNumHeroes;
    if (saveVersion < g_saveVersionCompleteHeroRoster)
        heroCount = kNumRoEHeroes;
    for (int x = 0; x < heroCount; ++x) {
        int err = heroPool[x].load(infile, saveVersion);
        if (err < 0)
            return err;
    }
    return 0;
}

int playerData::FindHero(int id) const
{
    if (id != -1) {
        for (int i = 0; i < numHeroes; i++) {
            if (id == heroes[i])
                return i;
        }
    }
    return -1;
}

int playerData::FindTown(int id) const
{
    if (id != -1) {
        for (int i = 0; i < numTowns; i++) {
            if (id == towns[i])
                return i;
        }
    }
    return -1;
}

int playerData::NextHero()
{
    int start = FindHero(currHero);

    for (int i = start + 1; i < numHeroes; i++) {
        hero* this_hero = gpGame->GetHero(heroes[i]);
        if (this_hero->IsMobile() && !this_hero->IsSleeping)
            return heroes[i];
    }
    for (int j = 0; j <= start; j++) {
        hero* this_hero = gpGame->GetHero(heroes[j]);
        if (this_hero->IsMobile() && !this_hero->IsSleeping)
            return heroes[j];
    }
    return -1;
}

int playerData::NextTown()
{
    // Retail quirk: game::GetCurrTownId reads gpCurPlayer's selected
    // town, not this player's.
    if (numTowns > 0) {
        if (gpGame->GetCurrTownId() == -1)
            return towns[0];
        for (int i = 0; i < numTowns; i++) {
            if (gpGame->GetCurrTownId() == towns[i])
                return towns[(i + 1) % numTowns];
        }
    }
    return -1;
}

bool playerData::HasMobileHero()
{
    return NextHero() != -1;
}

int GetNumObelisks(int whichPlayer)
{
    int numFound = 0;

    for (int i = 0; i < g_obeliskCount; i++) {
        if (gpGame->obeliskPool[i] & (1 << whichPlayer))
            numFound++;
    }
    return numFound;
}

int playerData::BuildingsOwned(int townType, int buildingId, int mageLevel)
{
    int count = 0;
    for (int i = 0; i < numTowns; ++i) {
        town* tempTown = gpGame->GetTown(towns[i]);
        if (buildingId < DWELLING_0_ID || tempTown->townType == townType) {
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

int playerData::NumOfGivenArtifact(int iWhichArtifact) const
{
    int iCount = 0;

    for (int iHero = 0; iHero < numHeroes; iHero++) {
        hero* currentHero = gpGame->GetHero(heroes[iHero]);
        for (int slot = 0; slot < kNumArtifactSlots + 1; slot++) {
            if (currentHero->get_artifact(TArtifactSlot(slot)).type == iWhichArtifact)
                iCount++;
        }
    }

    for (int town_id = 0; town_id < numTowns; town_id++) {
        town* our_town = gpGame->GetTown(towns[town_id]);
        if (our_town->garrisonHero >= 0) {
            hero* currentHero = gpGame->GetHero(our_town->garrisonHero);
            for (int slot = 0; slot < kNumArtifactSlots + 1; slot++) {
                if (currentHero->get_artifact(TArtifactSlot(slot)).type == iWhichArtifact)
                    iCount++;
            }
        }
    }

    return iCount;
}

bool playerData::hasGivenArtifact(int artifact)
{
    for (int heroIndex = 0; heroIndex < numHeroes; heroIndex++) {
        hero* currentHero = gpGame->GetHero(heroes[heroIndex]);
        if (currentHero->IsWieldingArtifact(artifact))
            return true;
    }

    for (int townIndex = 0; townIndex < numTowns; townIndex++) {
        town* currentTown = gpGame->GetTown(towns[townIndex]);
        if (currentTown->garrisonHero >= 0) {
            hero* currentHero = gpGame->GetHero(currentTown->garrisonHero);
            if (currentHero->IsWieldingArtifact(artifact))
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

char* playerData::GetName()
{
    if ((!IsHuman() && stricmp(cName, GameText->GetText(
            GENERAL_TEXT_DEFAULT_PLAYER_NAME)) == 0) ||
        (IsHuman() && !stricmp(cName, "Player"))) {
        strcpy(cName, gColors[color]);
    }
    cName[0] = toupper(cName[0]);
    return cName;
}

void playerData::guess_grail_location(long player_id)
{
    type_point guess = AI_attempt_puzzle_guess(player_id);
    puzzle_guess = guess;
}

int game::MineTypesOwned(int iWhichPlayer, int iMineType)
{
    int numOwned = 0;

    for (int i = 0; i < minePool.size(); i++) {
        if (minePool[i].playerOwner == iWhichPlayer && minePool[i].type == iMineType)
            numOwned++;
    }
    return numOwned;
}

void ComputeUALoc(int whichPlayer)
{
    gpGame->player[whichPlayer].guess_grail_location(whichPlayer);
}

// One puzzle piece per obelisk visited, plus a share of the 48 -
// numObelisks pieces that no obelisk pays for, awarded on the quadratic
// curve ((p + 1) * p) / 2 in p, the fraction of obelisks found. countOnly
// stops at the count; otherwise the shared bitset is re-rolled from a
// seed derived from whichPlayer alone, so a player always uncovers the
// same pieces in the same order.

int game::SetupPuzzlePieces(int whichPlayer, int countOnly)
{
    long piece;
    float fPercentObelisksFound;
    float fPercentExtraPieces;
    int i;
    long j;
    int iExtraPieces;
    int iPiecesRemoved;

    iPiecesRemoved = GetNumObelisks(whichPlayer);
    iExtraPieces = g_obeliskCount - numObelisks;
    fPercentObelisksFound =
        quotient(static_cast<float>(GetNumObelisks(whichPlayer)),
                 static_cast<float>(numObelisks));
    fPercentExtraPieces =
        (fPercentObelisksFound * fPercentObelisksFound + fPercentObelisksFound) / 2.0f;
    iPiecesRemoved = static_cast<int>(
        iPiecesRemoved + iExtraPieces * fPercentExtraPieces);
    if (GetNumObelisks(whichPlayer) == numObelisks)
        iPiecesRemoved = g_obeliskCount;

    iPiecesRemoved += player[whichPlayer].extraPuzzlePieces;
    if (iPiecesRemoved > g_obeliskCount)
        iPiecesRemoved = g_obeliskCount;
    if (!numObelisks)
        iPiecesRemoved = 0;
    if (countOnly)
        return iPiecesRemoved;

    if (iPiecesRemoved == g_obeliskCount) {
        puzzlePiecesRemoved.set();
        return iPiecesRemoved;
    }
    puzzlePiecesRemoved.reset();

    SRand(whichPlayer * 424909 + 423869);

    for (i = 0; i < iPiecesRemoved; i++) {
        piece = 0;
        while (piece < g_puzzlePlaceablePieces && puzzlePiecesRemoved[piece])
            piece += SRandom(1, 5);
        if (piece >= g_puzzlePlaceablePieces) {
            j = SRandom(1, g_puzzlePlaceablePieces - i);
            for (piece = 0; piece < g_puzzlePlaceablePieces; piece++) {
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

int game::get_new_boat_id()
{
    int i;
    for (i = 0; i < boatPool.size(); i++) {
        if (!boatPool[i].allocated)
            return i;
    }

    if (boatPool.size() < 64) {
        boat newBoat;
        boatPool.push_back(newBoat);
        return boatPool.size() - 1;
    }
    return -1;
}

int game::CreateBoat(int x, int y, int z, int owner, bool bIsRemoteMove, signed char type)
{
    int id = get_new_boat_id();
    if (id == -1)
        return -1;

    boat& thisBoat = boatPool[id];
    NewmapCell* const boatCell = worldMap.cell(x, y, z);
    if (!bIsRemoteMove) {
        type_point location(x, y, z);
        CMCBuildBoat change(location, giCurPlayer);
        SendMapChange(&change);
        record_show_boat(&thisBoat, location);
    }

    thisBoat.initialize();
    thisBoat.type = type;
    thisBoat.mapX = x;
    thisBoat.mapY = y;
    thisBoat.mapZ = z;
    thisBoat.id = static_cast<unsigned char>(id);
    thisBoat.allocated = 1;
    thisBoat.facing = 2;
    thisBoat.playerOwner = owner;
    thisBoat.occupying_hero = eHeroNone;
    thisBoat.occupied = 0;
    thisBoat.obscure_cell();
    return id;
}

int game::Scan(signed char* whichList, int start, int length)
{
    for (int i = start; i < start + length; ++i) {
        if (whichList[i] == -1)
            return i;
    }
    return -1;
}

int game::RandomScan(signed char* whichList, int start, int length,
                     signed char scanValue)
{
    TPickANumber picker(start, start + length - 1);
    int id;
    do {
        id = picker.Pick();
    } while (whichList[id] != scanValue && id >= start);
    return id >= start ? id : -1;
}

// The original GetStartingHeroId public returns THeroID and accepts
// TTownType; its local heroArray is an array of the same hero-ID domain.
THeroID game::GetStartingHeroId(TTownType alignment, int playerPos, int mapPosition)
{
    THeroID heroArray[kNumHeroes];
    THeroClass heroClass1 = eClassKnight;
    THeroClass heroClass2 = eClassCleric;

    switch (alignment) {
    case TOWN_CASTLE:
        heroClass1 = eClassKnight;
        heroClass2 = eClassCleric;
        break;
    case TOWN_RAMPART:
        heroClass1 = eClassDruid;
        heroClass2 = eClassRanger;
        break;
    case TOWN_TOWER:
        heroClass1 = eClassWizard;
        heroClass2 = eClassAlchemist;
        break;
    case TOWN_INFERNO:
        heroClass1 = eClassPagan;
        heroClass2 = eClassHeretic;
        break;
    case TOWN_NECROPOLIS:
        heroClass1 = eClassDeathKnight;
        heroClass2 = eClassNecromancer;
        break;
    case TOWN_DUNGEON:
        heroClass1 = eClassOverlord;
        heroClass2 = eClassWarlock;
        break;
    case TOWN_STRONGHOLD:
        heroClass1 = eClassBarbarian;
        heroClass2 = eClassBattleMage;
        break;
    case TOWN_FORTRESS:
        heroClass1 = eClassBeastmaster;
        heroClass2 = eClassWitch;
        break;
    case TOWN_CONFLUX:
        heroClass1 = eClassPlanesWalker;
        heroClass2 = eClassElementalist;
        break;
    }

    int top = 0;
    int heroIndex;
    for (heroIndex = 0; heroIndex < kNumHeroes; heroIndex++) {
        if (heroAllocInfo[heroIndex] == -1
            && m_heroPoolMap[heroIndex][playerPos]
            && (heroPool[heroIndex].hero_class == heroClass1
                || heroPool[heroIndex].hero_class == heroClass2)) {
            heroArray[top++] = THeroID(heroIndex);
        }
    }

    if (top == 0) {
        for (heroIndex = 0; heroIndex < kNumHeroes; heroIndex++) {
            if (heroAllocInfo[heroIndex] == -1
                && m_heroPoolMap[heroIndex][playerPos]) {
                heroArray[top++] = THeroID(heroIndex);
            }
        }
    }

    return heroArray[Random(1, top) - 1];
}

THeroID game::GetNewHeroId(int playerPos, THeroClass excluded,
                          bool prefer_alignment,
                          THeroClass preferredClass)
{
    THeroClass hero_class;
    long total_count;
    long choice = 0;
    long counts[kNumHeroClasses];
    THeroID hero_id;
    long weights[kNumHeroClasses];
    long aligned_count;

    total_count = 0;

    TTownType alignment = get_alignment(playerPos);

    ZeroMemory(counts, sizeof(counts));
    for (hero_class = eClassKnight; hero_class < kNumHeroClasses;
         hero_class = THeroClass(hero_class + 1)) {
        weights[hero_class] =
            akHeroClassTraits[hero_class].m_foundInTownType[alignment];
    }

    for (hero_id = THeroID(0); hero_id < kNumHeroes; hero_id = THeroID(hero_id + 1)) {
        if (heroAllocInfo[hero_id] == -1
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

    if (gpGame->m_gameVersion >= 2
        && g_installedGameContext == GAME_CONTEXT_SOD
        && alignment != TOWN_CONFLUX
        && counts[eClassPlanesWalker] + counts[eClassElementalist]
            < total_count) {
        if (preferredClass != eClassPlanesWalker)
            weights[eClassPlanesWalker] = 0;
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
        if (heroAllocInfo[hero_id] == -1
            && (playerPos == -1 || m_heroPoolMap[hero_id][playerPos])
            && heroPool[hero_id].hero_class == hero_class
            && --choice == 0) {
            return hero_id;
        }
    }
    return eHeroNone;
}

int game::GetTownId(int x, int y, int z)
{
    for (int i = 0; i < townPool.size(); i++) {
        if (townPool[i].mapX == x && townPool[i].mapY == y && townPool[i].mapZ == z)
            return i;
    }
    return -1;
}

int game::GetHeroId(type_point hero_location)
{
    for (int i = 0; i < kNumHeroes; ++i) {
        if (heroPool[i].get_location() == hero_location)
            return i;
    }
    return -1;
}

// The ordinary helper scans x/y/z in that order and returns -1 after
// exhausting the mine pool.
int game::GetMineId(int x, int y, int z)
{
    int i;
    for (i = 0; i < minePool.size(); ++i) {
        if (minePool[i].mapX == x && minePool[i].mapY == y
            && minePool[i].mapZ == z)
            return i;
    }
    return -1;
}

int game::GetGeneratorId(int x, int y, int z)
{
    for (int i = 0; i < generatorPool.size(); i++) {
        if (generatorPool[i].mapX == x && generatorPool[i].mapY == y &&
            generatorPool[i].mapZ == z)
            return i;
    }
    return -1;
}

int __fastcall game::loadString(TAbstractFile* infile, std::string& s)
{
    int count;
    short size;

    count = readLittleEndianValue(infile, size);
    if (count < sizeof(size))
        return -1;

    if (size > 0) {
        char* instr = new char[size + 1];
        memset(instr, 0, size + 1);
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

int game::GetGarrisonId(int x, int y, int z)
{
    for (int i = 0; i < garrisonPool.size(); ++i) {
        if (garrisonPool[i].mapX == x && garrisonPool[i].mapY == y
            && garrisonPool[i].mapZ == z)
            return i;
    }
    return -1;
}

void GenerateStandardFileName(char* cLongName, char* cRetName)
{
    char* cPeriod = strrchr(cLongName, '.');
    if (!cPeriod) {
        strcpy(cRetName, cLongName);
        return;
    }
    *cPeriod = 0;
    int iCharCtr = 0;
    int iLen = strlen(cLongName);
    for (int i = 0; i < iLen; ++i) {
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

int __fastcall game::saveString(TAbstractFile* outfile, std::string& s)
{
    static_cast<void>(outfile != NULL);
    short size = s.size();
    int count = outfile->write(&size, sizeof(size));
    if (count < sizeof(size))
        return -1;

    if (size > 0) {
        char* outstr = new char[size + 1];
        memset(outstr, 0, size + 1);
        strcpy(outstr, s.c_str());
        count = outfile->write(outstr, size);
        if (count < size)
            return -1;
        delete[] outstr;
    }

    return size;
}

int game::SaveRumours(TAbstractFile* outfile)
{
    int rumour_list_size;
    int count;
    TRumour* rit;
    std::string current_rumour(cCurRumour);
    char bool_buffer;

    count = saveString(outfile, current_rumour);
    if (count < 0)
        return -1;

    count = outfile->write(rumourAllocInfo, sizeof(rumourAllocInfo));
    if (count < sizeof(int))
        return -1;

    rumour_list_size = MapRumours.size();
    count = writeScalar(outfile, rumour_list_size);
    if (count < sizeof(rumour_list_size))
        return -1;

    for (rit = MapRumours.begin(); rit != MapRumours.end(); ++rit) {
        count = saveString(outfile, rit->RumourText);
        if (count < 0)
            return -1;
        bool_buffer = rit->Unavailable;
        count = writeScalar(outfile, bool_buffer);
        if (count < sizeof(bool_buffer))
            return -1;
    }
    return 1;
}

int game::LoadRumours(TAbstractFile* infile)
{
    unsigned char value;
    std::basic_string<char, std::char_traits<char>, std::allocator<char> >
        current_rumour;
    if (loadString(infile, current_rumour) < 0)
        return -1;

    strcpy(cCurRumour, current_rumour.c_str());
    if (infile->read(rumourAllocInfo, sizeof(rumourAllocInfo)) < sizeof(int))
        return -1;

    int count;
    if (readValue(infile, count) < sizeof(count))
        return -1;

    MapRumours.resize(count);
    for (TRumour* it = MapRumours.begin(); it != MapRumours.end(); ++it) {
        if (loadString(infile, it->RumourText) < 0)
            return -1;
        if (readValue(infile, value) < sizeof(value))
            return -1;
        it->Unavailable = value != 0;
    }
    return 1;
}

SavedGameHeader::SavedGameHeader()
{
    memset(id, 0, sizeof(id));
    strcpy(id, "H3SVG");
    version = 42;
}

void SavedGameHeader::Reset()
{
    if (gbInCampaign)
        strcpy(id, "H3SVC");
    else
        strcpy(id, "H3SVG");

    version = 42;
    m_gameVersion = gpGame->m_gameVersion;

    m_campaign = gpGame->sCampaign;

    m_mapHeader = gpGame->sMapHeader;

    m_currentPlayer = giCurPlayer;
    m_mapSetup = gpGame->sSetup;
    m_campaignGame = gbInCampaign;
    m_fileName = gpGame->cGameFilename;
    m_difficultyRating = gpGame->difficultyRating;
    m_numDeadPlayers = gpGame->numDeadPlayers;
    memcpy(m_deadPlayer, gpGame->playerDead, sizeof(m_deadPlayer));

    int* human = m_humanPlayer;
    for (int i = 0; i < kNumPlayers; ++i)
        *human++ = gpGame->player[i].IsHuman();
}

int SavedGameHeader::Save(TAbstractFile* outfile)
{
    char fileNameBuffer[0x15f];
    char compatibilityBuffer[32];

    outfile->write(id, sizeof(id));

    writeValue<int>(outfile, version);
    writeValue<int>(outfile, m_gameVersion);

    // Retail quirk: the 32 reserved bytes are written uninitialised, and so
    // is the file-name buffer's tail below.
    if (outfile->write(compatibilityBuffer, sizeof(compatibilityBuffer)) <
        sizeof(compatibilityBuffer))
        return -1;

    if (m_mapHeader.Save(outfile) < 0)
        return -1;
    if (m_mapSetup.save(outfile) < 0)
        return -1;

    writeValue<short>(outfile, m_campaignGame);
    if (m_campaignGame)
        m_campaign.save(outfile);

    strcpy(fileNameBuffer, m_fileName.c_str());
    outfile->write(fileNameBuffer, sizeof(fileNameBuffer));

    writeValue<short>(outfile, m_difficultyRating);
    writeValue<char>(outfile, m_numDeadPlayers);
    outfile->write(m_deadPlayer, sizeof(m_deadPlayer));
    outfile->write(m_humanPlayer, sizeof(m_humanPlayer));
    writeValue<int>(outfile, m_currentPlayer);

    return 0;
}

// Rebuilds the per-player shipyard indices after loading a map.
void game::setup_shipyards()
{
    type_point point;
    hero* current_hero = NULL;
    boat* current_boat = NULL;
    long i;
    for (i = 0; i < kNumPlayers; ++i) {
        player[i].shipyards.clear();
    }

    // Retail bug: y is bounded by MAP_WIDTH and x by MAP_HEIGHT
    // (harmless: maps are square).
    for (point.z = 0;
         point.z < gpGame->GetNumMapLevels();
         ++point.z) {
        for (point.y = 0; point.y < MAP_WIDTH; ++point.y) {
            for (point.x = 0; point.x < MAP_HEIGHT; ++point.x) {
                NewmapCell* cell = gpGame->get_cell(point);

                if (cell->type == HERO) {
                    current_hero = gpGame->GetHero(cell->extraInfo);
                    current_hero->restore_cell();
                }
                if (cell->type == BOAT) {
                    current_boat = gpGame->GetBoat(cell->extraInfo);
                    current_boat->restore_cell();
                }

                ShipyardInfo* shipyardInfo =
                    static_cast<ShipyardInfo*>(
                        static_cast<void*>(&cell->extraInfo));
                if (cell->type == SHIPYARD && cell->is_trigger &&
                    shipyardInfo->owner >= 0) {
                    player[shipyardInfo->owner].shipyards.push_back(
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

int game::SaveBlackMarkets(TAbstractFile* outfile)
{
    char black_market_list_size = BlackMarkets.size();
    int count = outfile->write(&black_market_list_size, sizeof(black_market_list_size));
    if (count < sizeof(black_market_list_size))
        return -1;
    count = outfile->write(&BlackMarkets[0], black_market_list_size * sizeof(TBlackMarket));
    if (count < black_market_list_size * sizeof(TBlackMarket))
        return -1;
    return 0;
}

int game::LoadBlackMarkets(TAbstractFile* infile)
{
    BlackMarkets.clear();
    char black_market_list_size;
    int count = readValue(infile, black_market_list_size);
    if (count < sizeof(black_market_list_size))
        return -1;
    BlackMarkets.resize(black_market_list_size);
    count = readValues(infile, &BlackMarkets[0], black_market_list_size);
    if (count < black_market_list_size * sizeof(TBlackMarket))
        return -1;
    return 0;
}

// The point, long and university instances share this source template.
template <class T>
bool load_vector(TAbstractFile* infile, std::vector<T>& destVector)
{
    short count;
    if (readValue(infile, count) < sizeof(count))
        return false;
    destVector.resize(count);
    if (readValues(infile, &destVector[0], count) < count * sizeof(T))
        return false;
    return true;
}

template <class T>
bool save_vector(TAbstractFile* outfile, std::vector<T>& srcVector)
{
    short count = srcVector.size();
    if (outfile->write(&count, sizeof(count)) < sizeof(count))
        return false;
    if (outfile->write(&srcVector[0], count * sizeof(T)) < count * sizeof(T))
        return false;
    return true;
}

template <class T>
bool load_object_vector(TAbstractFile* infile, std::vector<T>& destVector)
{
    short count;
    if (readValue(infile, count) < sizeof(count))
        return false;
    destVector.resize(count);
    for (long i = 0; i < count; ++i) {
        if (!destVector[i].load(infile))
            return false;
    }
    return true;
}

// The matching reference writer preserves each record's own save boundary.
// Both raw public symbols return bool (YA_N), like the record members (QAA_N).
template <class T>
bool save_object_vector(TAbstractFile* outfile, std::vector<T>& srcVector)
{
    short count = srcVector.size();
    if (outfile->write(&count, sizeof(count)) < sizeof(count))
        return false;
    for (long i = 0; i < count; ++i) {
        if (!srcVector[i].save(outfile))
            return false;
    }
    return true;
}

// The fixed bands are the 0x38-byte army, seven 4-byte resources, the
// creature id and reward count.
bool type_creature_bank::load(void* infile)
{
    TAbstractFile* inputFile = static_cast<TAbstractFile*>(infile);

    if (inputFile->read(&guards, sizeof(guards)) != sizeof(guards))
        return false;
    if (inputFile->read(resources, sizeof(resources)) != sizeof(resources))
        return false;
    if (inputFile->read(&reward_creature, sizeof(reward_creature)) !=
        sizeof(reward_creature))
        return false;
    if (inputFile->read(&reward_creatures, sizeof(reward_creatures)) !=
        sizeof(reward_creatures))
        return false;
    return load_vector(inputFile, artifacts);
}

bool type_creature_bank::save(void* outfile)
{
    TAbstractFile* outputFile = static_cast<TAbstractFile*>(outfile);
    outputFile->write(&guards, sizeof(guards));
    outputFile->write(resources, sizeof(resources));
    outputFile->write(&reward_creature, sizeof(reward_creature));
    outputFile->write(&reward_creatures, sizeof(reward_creatures));
    return save_vector(outputFile, artifacts);
}

// Complete reading belongs to SavedGameHeader::Load. This ordinary
// application phase owns the stores below.
void applySavedGameHeader(const SavedGameHeader& saved)
{
    // Every store in this block goes through gpGame, RELOADED from the
    // global for each one.
    gpGame->m_gameVersion = saved.m_gameVersion;
    gpGame->sMapHeader = saved.m_mapHeader;
    gpGame->sSetup = saved.m_mapSetup;
    gbInCampaign = saved.m_campaignGame;
    gpGame->sCampaign = saved.m_campaign;
    strcpy(gpGame->cGameFilename, saved.m_fileName.c_str());
    gpGame->difficultyRating = saved.m_difficultyRating;
    gpGame->numDeadPlayers = saved.m_numDeadPlayers;
    memcpy(gpGame->playerDead, saved.m_deadPlayer,
           sizeof(gpGame->playerDead));
    giCurPlayer = saved.m_currentPlayer;
    memcpy(g_wasHuman, saved.m_humanPlayer, sizeof(saved.m_humanPlayer));
}

// Complete loads a SavedGameHeader value and restores the acting-player and
// human-player state before the map pools. Its scalar reads and final
// map-extra read stage their results through count.
int game::Load(TAbstractFile* infile)
{
    SavedGameHeader saved;
    if (saved.Load(infile))
        return -1;
    applySavedGameHeader(saved);

    char char_buffer;
    unsigned char uchar_buffer;
    short short_buffer;
    unsigned short ushort_buffer;
    int zero;
    int count;
    int i;

    clear_event_records();
    SetMapSize(sMapHeader.Size, sMapHeader.Size);

    if (saved.version >= 41) {
        iWhichPlayerFoundGrail = readValue<char>(infile);
    } else {
        iWhichPlayerFoundGrail = -1;
    }

    if (saved.version >= 34) {
        infile->read(m_artifactDisabled, sizeof(m_artifactDisabled));
        infile->read(m_artifactUsed, sizeof(m_artifactUsed));
    } else if (saved.version >= 25) {
        infile->read(m_artifactDisabled, 0x81);
        infile->read(m_artifactUsed, 0x81);
    }

    if (saved.version >= 29)
        infile->read(m_ssDisabled, sizeof(m_ssDisabled));
    else
        for (i = 0; i < static_cast<int>(sizeof(m_ssDisabled) / sizeof(m_ssDisabled[0])); ++i)
            m_ssDisabled[i] = 0;

    if (LoadRumours(infile) < 0)
        return -1;

    if (LoadBlackMarkets(infile) < 0)
        return -1;

    if (worldMap.Load(infile, sMapHeader.Size, sMapHeader.HasTwoLayers,
                      saved.version) < 0)
        return -1;
    if (LoadSignPool(infile) < 0)
        return -1;
    if (LoadMinePool(infile, saved.version) < 0)
        return -1;

    if (!load_object_vector(infile, generatorPool))
        return -1;

    if (LoadGarrisonPool(infile, saved.version) < 0)
        return -1;
    if (LoadBoatPool(infile) < 0)
        return -1;

    if (LoadObeliskPool(infile) < 0)
        return -1;

    if (LoadPlayerData(infile, saved.version) < 0)
        return -1;

    if (LoadTownPool(infile, saved.version) < 0)
        return -1;

    if (LoadHeroPool(infile, saved.version) < 0)
        return -1;

    if (saved.version < 31) {
        unsigned char legacyHeroPoolMap[8];
        if (infile->read(legacyHeroPoolMap, sizeof(legacyHeroPoolMap))
            < sizeof(legacyHeroPoolMap))
            return -1;
    }

    // Two guarded reads, one per version arm; the 0x40 fill lives in the
    // short arm.
    if (saved.version >= 25) {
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
                  static_cast<signed char>(hero::HERO_AVAILABILITY_TAVERN_POOL));
    }

    if (saved.version >= 31) {
        for (i = 0; i < kNumHeroes; ++i) {
            std::bitset<kNumPlayers> poolMap;
            unsigned char poolBits[1];
            readValue(infile, poolBits);
            decodePackedBits(poolBits, poolMap);
            m_heroPoolMap[i] = poolMap;
        }
    }

    // These scalar fields mirror game::Save, with each read checked before
    // assigning the decoded value.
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
    // A separate guarded byte, read into the same slot again before the
    // version test; game::Save's mirror writes m_gameVersion as its own
    // eighth scalar.
    count = infile->read(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    if (saved.version < 40)
        m_gameVersion = char_buffer;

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

    // The four-byte slot game::Save writes as a literal zero.
    count = infile->read(&zero, sizeof(zero));
    if (count < sizeof(zero))
        return -1;

    // The map-extra plane, the mirror of game::Save's write: HasTwoLevels
    // read through the GLOBAL gpGame rather than this->worldMap.
    int MapExtraSize = (MAP_HEIGHT * MAP_WIDTH) * gpGame->GetNumMapLevels();
    count = infile->read(mapExtra, MapExtraSize * sizeof(unsigned short));
    if (count < MapExtraSize * sizeof(unsigned short))
        return -1;

    int poolCount = saved.version >= 32 ? MONOLITH_POOL_COUNT : LEGACY_MONOLITH_POOL_COUNT;
    for (i = 0; i < poolCount; ++i)
        load_vector(infile, two_way_liths[i]);
    for (i = 0; i < poolCount; ++i)
        load_vector(infile, lith_exits[i]);
    load_vector(infile, whirlpools);
    load_vector(infile, underground_gates);
    load_vector(infile, underground_gate_exits);
    load_vector(infile, university_pool);
    load_object_vector(infile, creature_banks);

    if (!load_recorded_events(infile, saved.version))
        return -1;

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

    return 0;
}

int SGameSetupOptions::save(TAbstractFile* outfile)
{
    // Retail bug: the second write sends m_color again, so the handicaps
    // are never saved; load mirrors it and leaves m_handicap as
    // constructed.
    outfile->write(color, sizeof(color));
    outfile->write(color, sizeof(handicap));
    outfile->write(alignment, sizeof(alignment));
    outfile->write(playerPos, sizeof(playerPos));

    writeValue<char>(outfile, difficulty);
    outfile->write(cFilename, sizeof(cFilename));
    outfile->write(m_path, sizeof(m_path));
    outfile->write(canFlipFromToComputer, sizeof(canFlipFromToComputer));

    writeValue<char>(outfile, curSelectedPlayer);
    writeValue<char>(outfile, bThisFileInitialized);
    writeValue<char>(outfile, initializationNumHumans);
    writeValue<char>(outfile, turnDuration);

    for (int i = 0; i < kNumPlayers; ++i) {
        writeValue<char>(outfile, startingHero[i]);
    }

    return outfile->write(startingBonus, sizeof(startingBonus)) <
                   sizeof(startingBonus)
               ? -1
               : 0;
}

int SGameSetupOptions::load(TAbstractFile* infile, int saveVersion)
{
    TAbstractFile* input = infile;
    // Retail bug, as in save: the colours are read twice and m_handicap
    // is not read.
    input->read(color, sizeof(color));
    input->read(color, sizeof(handicap));
    input->read(alignment, sizeof(alignment));
    input->read(playerPos, sizeof(playerPos));

    difficulty = readValue<char>(input);
    input->read(cFilename, sizeof(cFilename));
    input->read(m_path, sizeof(m_path));
    if (saveVersion < 28)
        strcpy(m_path, "maps");
    input->read(canFlipFromToComputer, sizeof(canFlipFromToComputer));

    curSelectedPlayer = readValue<char>(input);
    bThisFileInitialized = readValue<char>(input) != 0;
    initializationNumHumans = readValue<char>(input);
    turnDuration = readValue<char>(input);

    int* heroPos = startingHero;
    int heroesRemaining = 8;
    do {
        *heroPos = loadHeroId(input, saveVersion);
        ++heroPos;
        --heroesRemaining;
    } while (heroesRemaining);

    return input->read(startingBonus, sizeof(startingBonus)) <
                   sizeof(startingBonus)
               ? -1
               : 0;
}

// Helper-return guards use their own temporary.
int game::Save(TAbstractFile* outfile)
{
    char char_buffer;
    unsigned char extraByteValue;
    short short_buffer;
    unsigned short ushort_buffer;
    int zero;
    int count;
    SavedGameHeader saved;
    static_cast<void>(outfile != NULL);
    saved.Reset();
    if (saved.Save(outfile) < 0)
        return -1;

    writeValue<char>(outfile, iWhichPlayerFoundGrail);
    outfile->write(m_artifactDisabled, sizeof(m_artifactDisabled));
    outfile->write(m_artifactUsed, sizeof(m_artifactUsed));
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

    if (!save_object_vector(outfile, generatorPool))
        return -1;

    int i;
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

    count = outfile->write(heroAllocInfo, sizeof(heroAllocInfo));
    if (count < sizeof(heroAllocInfo)) {
        return -1;
    }

    for (int heroId = 0; heroId < kNumHeroes; ++heroId)
        writePackedBits(outfile, m_heroPoolMap[heroId]);

    // The twelve guarded scalar writes. The word buffers must stay narrow,
    // not `int` - an int local would sign- or zero-extend on the load
    // instead.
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

    extraByteValue = ultimateZ;
    count = outfile->write(&extraByteValue, sizeof(extraByteValue));
    if (count < sizeof(extraByteValue))
        return -1;
    extraByteValue = ultimateRadius;
    count = outfile->write(&extraByteValue, sizeof(extraByteValue));
    if (count < sizeof(extraByteValue))
        return -1;

    char_buffer = ultimateValid;
    count = outfile->write(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    char_buffer = static_cast<char>(m_gameVersion);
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

    // Six array writes. The compare is unsigned, so the bound has to be
    // an unsigned expression; sizeof(GuardFlags) is the one in scope
    // that equals 8. The original expression is not recoverable from the
    // bytes - only its value and its unsignedness are.
    count = outfile->write(cUniqueSystemID, sizeof(cUniqueSystemID));
    if (count < sizeof(GuardFlags))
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

    zero = 0;
    count = outfile->write(&zero, sizeof(zero));
    if (count < sizeof(zero))
        return -1;

    // The map-extra plane. HasTwoLevels is read through the GLOBAL gpGame,
    // not through this->worldMap, and the *2 is applied LAST. The count is
    // computed once into one local because a virtual call sits between its
    // two uses.
    static_cast<void>(gpGame == this);
    int MapExtraSize =
        gpGame->GetNumMapLevels() * MAP_HEIGHT * MAP_WIDTH;
    static_cast<void>(MapExtraSize > 0);
    static_cast<void>(mapExtra != NULL);
    count = outfile->write(mapExtra, MapExtraSize * sizeof(unsigned short));
    if (count < MapExtraSize * sizeof(unsigned short))
        return -1;

    // Only the two lith loops test the result: the last five writes are
    // unchecked.
    for (i = 0; i < MONOLITH_POOL_COUNT; ++i) {
        if (!save_vector(outfile, two_way_liths[i]))
            return -1;
    }
    for (i = 0; i < MONOLITH_POOL_COUNT; ++i) {
        if (!save_vector(outfile, lith_exits[i]))
            return -1;
    }
    save_vector(outfile, whirlpools);
    save_vector(outfile, underground_gates);
    save_vector(outfile, underground_gate_exits);
    save_vector(outfile, university_pool);
    save_object_vector(outfile, creature_banks);

    if (!save_recorded_events(outfile))
        return -1;

    return 0;
}

bool game::SaveGame(const char* filename, bool bDetermineSuffix,
                    bool bCampaignWinMode, bool compressIt, bool xferFile)
{
    char nameNoExtension[351] = {0};
    char saveName[351] = {0};
    char fullPath[351];
    CTimer saveGameTimer(1);

    saveGameTimer.start();
    if (!bCampaignWinMode)
        gpAdvManager->DemobilizeCurrHero(false, true);

    if (bDetermineSuffix) {
        strcpy(nameNoExtension, filename);
        strtok(nameNoExtension,
               ".");
        if (gbInCampaign)
            sprintf(saveName,
                    "%s.%s",
                    nameNoExtension,
                    "CGM");
        else if (is_tutorial)
            sprintf(saveName,
                    "%s.%s",
                    nameNoExtension,
                    "TGM");
        else
            sprintf(saveName,
                    "%s.GM%d",
                    nameNoExtension, giNumHumanPlayers);
    } else {
        strcpy(saveName, filename);
    }

    if (xferFile) {
        sprintf(fullPath,
                "%s%s",
                ".\\DATA\\",
                saveName);
    } else {
        sprintf(fullPath,
                "%s%s",
                g_gamesDirectoryPrefix,
                saveName);
        // General text 77 and 109 are the two reserved auto-save names;
        // a save under either of them does not become the remembered one.
        if (strnicmp(saveName, GameText->GetText(GENERAL_TEXT_AUTOSAVE_NAME), 8)
            && strnicmp(saveName, GameText->GetText(GENERAL_TEXT_PLAYER_EXIT_SAVE_NAME), 8))
            strcpy(gpGame->cGameFilename, filename);
    }

    const char* compression =
        "wb6+";
    if (!compressIt)
        compression = "wb0+";

    try {
        {
            TGzFile outfile(fullPath, compression);
            Save(&outfile);
        }
        saveGameTimer.stop();
        return true;
    } catch (const TGzFile::TOpenFailure&) {
        NormalDialog(
            format_string(
                GameText->GetText(GENERAL_TEXT_SAVE_GAME_FAILED_FORMAT),
                filename).c_str(),
            NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return false;
    }
}

void game::SetupOrigData()
{
    int i;

    bDefeatedAllPlayers = false;
    iWhichPlayerFoundGrail = -1;
    difficultyRating = 1;
    giMonthType = 0;
    giMonthTypeExtra = 0;
    giWeekType = weekTypeNormal;
    giWeekTypeExtra = 0;
    bIsCheater = 0;

    strncpy(cGameFilename, GameText->GetText(GENERAL_TEXT_NEW_GAME_SAVE_NAME), sizeof(cGameFilename));
    cGameFilename[sizeof(cGameFilename) - 1] = 0;
    for (i = 0; i < static_cast<int>(sizeof(playerDead) / sizeof(playerDead[0])); ++i)
        playerDead[i] = 0;
    memset(playerHeroFaces, -1, sizeof(playerHeroFaces));

    ultimateX = -1;
    ultimateY = -1;
    ultimateZ = -1;
    month = 1;
    week = 1;
    day = 1;
    ultimateRadius = 0x7f;
    ultimateValid = 0;

    for (i = 0; i < kNumPlayers; ++i)
        cUniqueSystemID[i][0] = 0;

    numObelisks = 0;
    advManager* manager = gpAdvManager;
    manager->bCurHeroMobile = false;
    for (i = 0; i < static_cast<int>(sizeof(heroAllocInfo) / sizeof(heroAllocInfo[0])); ++i)
        heroAllocInfo[i] = -1;

    std::bitset<kNumPlayers> allPlayers = ~std::bitset<kNumPlayers>();
    for (i = 0; i < kNumHeroes; ++i)
        m_heroPoolMap[i] = allPlayers;

    for (i = 0; i < kNumHeroes; ++i) {
        heroExtraPool[i].reset(i);
        heroPool[i].initialize(i);
    }

    for (i = 0; i < static_cast<int>(sizeof(obeliskPool) / sizeof(obeliskPool[0])); ++i)
        obeliskPool[i] = 0;
    for (i = 0; i < static_cast<int>(sizeof(spellAllocInfo) / sizeof(spellAllocInfo[0])); ++i)
        spellAllocInfo[i] = 0;
    for (i = 0; i < static_cast<int>(sizeof(m_spellDisabledInfo) / sizeof(m_spellDisabledInfo[0])); ++i)
        m_spellDisabledInfo[i] = 0;
    for (i = 0; i < static_cast<int>(sizeof(cartographerFlags) / sizeof(cartographerFlags[0])); ++i)
        cartographerFlags[i] = 0;
}

int game::LoadGame(const char* filename, int bIsOrigData, int bIsQuickLoad)
{
    SetupOrigData();
    if (bIsOrigData)
        return 0;

    char cBuf[450];
    gbGameOver = 0;
    if (strnicmp(filename,
                  "RMT",
                  3) == 0) {
        sprintf(cBuf,
                "%s%s",
                ".\\DATA\\",
                filename);
    } else {
        sprintf(cBuf,
                "%s%s",
                g_gamesDirectoryPrefix,
                filename);
    }

    try {
        TGzFile infile(
            cBuf, "rb");

        long i;
        for (i = 0; i < MONOLITH_POOL_COUNT; ++i) {
            two_way_liths[i].clear();
            lith_exits[i].clear();
        }
        whirlpools.clear();
        underground_gates.clear();
        underground_gate_exits.clear();
        m_monsterIdentifiers.clear();

        Load(&infile);
        return 1;
    } catch (const TGzFile::TOpenFailure&) {
        return 0;
    }
}

void game::GiveTroopsToNeutralTown(int iTownId)
{
    static int level_weight[6] = { 2, 3, 4, 5, 4, 3 };
    town* current_town = &townPool[iTownId];
    long week_number = get_current_turn() / 7;
    int maxRoll = min(week_number, 8) + 1;
    int iRoll = Random(0, maxRoll) + Random(0, maxRoll)
              + Random(0, maxRoll);

    long monster_level;
    for (monster_level = 0;
         monster_level < 6 && level_weight[monster_level] < iRoll;
         ++monster_level) {
        iRoll -= level_weight[monster_level];
    }

    int town_type = current_town->townType;
    armyGroup& town_army = current_town->get_army();
    TCreatureType creature;
    TCreatureType upgraded_creature;
    TCreatureType upgradedValue = gDwellingType[town_type][monster_level + TOWN_DWELLING_COUNT];
    creature = gDwellingType[town_type][monster_level];
    upgraded_creature = upgradedValue;
    if (town_army.get_creature_total(upgraded_creature))
        creature = upgraded_creature;

    long amount = akCreatureTypeTraits[creature].growthRate;
    if (!town_army.CanJoin(creature)) {
        long worst_army = -1;
        long worst_value = akCreatureTypeTraits[creature].AI_value * amount;
        for (long slot = 0; slot < armyGroup::ARMY_GROUP_SLOT_COUNT; ++slot) {
            long value = akCreatureTypeTraits[town_army.armies[slot]].AI_value
                       * town_army.numTroops[slot];
            if (value < worst_value) {
                worst_army = slot;
                worst_value = value;
            }
        }
        if (worst_army < 0)
            return;
        town_army.Dismiss(worst_army);
    }

    town_army.Add(creature, amount, -1);
    if (current_town->population[monster_level] < amount)
        current_town->population[monster_level] = 0;
    else
        current_town->population[monster_level] -= amount;

    int upgradedSlot = monster_level + TOWN_DWELLING_COUNT;
    if (current_town->population[upgradedSlot] < amount)
        current_town->population[upgradedSlot] = 0;
    else
        current_town->population[upgradedSlot] -= amount;

    if (creature != upgraded_creature && Random(1, 100) <= 5) {
        for (long slot = 0; slot < armyGroup::ARMY_GROUP_SLOT_COUNT; ++slot) {
            if (town_army.armies[slot] == creature)
                town_army.armies[slot] = upgraded_creature;
        }
    }
}

void game::GiveTroopsToNeutralTowns()
{
    for (int i = 0; i < townPool.size(); ++i) {
        if (townPool[i].playerOwner < 0) {
            if (townPool[i].IsCastle()) {
                if (Random(0, 100)
                    < g_neutralTownFortifiedReinforcementChance)
                    GiveTroopsToNeutralTown(i);
            } else {
                if (Random(0, 100)
                    < g_neutralTownOpenReinforcementChance)
                    GiveTroopsToNeutralTown(i);
            }
        }
    }
}

void game::ValidateVictoryLossConditions(bool check_map_locations)
{
    int i;
    if (sMapHeader.m_victoryCondition.Type == eVCAquireArtifact
        || sMapHeader.m_victoryCondition.Type == eVCBuildHolyGrailStruct
        || sMapHeader.m_victoryCondition.Type == eVCTransportArtifact) {
        int num_living_players = 0;
        for (i = 0; i < kNumPlayers; ++i) {
            if (!playerDead[i])
                ++num_living_players;
        }

        const int map = sCampaign.iCurMap;
        const int campaign = sCampaign.iCurrentCampaign;
        if (num_living_players == 1) {
            sMapHeader.m_victoryCondition.AllowNormalVictory = 0;
        } else if (gbInCampaign) {
            if ((campaign == CAMPAIGN_EVIL2 && map == GAME_SCENARIO_0)
                || (campaign == CAMPAIGN_GOOD3 && map == GAME_SCENARIO_0)
                || (campaign == CAMPAIGN_NEUTRAL1 && map == GAME_SCENARIO_1)
                || (campaign == CAMPAIGN_BLOOD && map == GAME_SCENARIO_2)
                || (campaign == CAMPAIGN_AB && map == GAME_SCENARIO_1)
                || (campaign == CAMPAIGN_AB && map == GAME_SCENARIO_3)
                || (campaign == CAMPAIGN_AB && map == GAME_SCENARIO_6)
                || (campaign == CAMPAIGN_GEM && map == GAME_SCENARIO_1)
                || (campaign == CAMPAIGN_GEM && map == GAME_SCENARIO_2)
                || (campaign == CAMPAIGN_GEM && map == GAME_SCENARIO_3)
                || (campaign == CAMPAIGN_FINAL && map == GAME_SCENARIO_1)
                || (campaign == CAMPAIGN_FINAL && map == GAME_SCENARIO_8)
                || (campaign == CAMPAIGN_FINAL && map == GAME_SCENARIO_9)
                || (campaign == CAMPAIGN_GELU && map == GAME_SCENARIO_1)
                || (campaign == CAMPAIGN_GELU && map == GAME_SCENARIO_2)
                || (campaign == CAMPAIGN_GELU && map == GAME_SCENARIO_3)
                || (campaign == CAMPAIGN_YOG && map == GAME_SCENARIO_2)
                || (campaign == CAMPAIGN_YOG && map == GAME_SCENARIO_3)
                || (campaign == CAMPAIGN_YOG && map == GAME_SCENARIO_4))
                sMapHeader.m_victoryCondition.AllowNormalVictory = 0;
            else
                sMapHeader.m_victoryCondition.AllowNormalVictory = 1;
        } else {
            sMapHeader.m_victoryCondition.AllowNormalVictory = 1;
        }
    }

    if (sMapHeader.m_victoryCondition.Type == eVCDefeatHero)
        sMapHeader.m_victoryCondition.AllowNormalVictory = 1;

    if (!check_map_locations)
        return;

    if (sMapHeader.m_victoryCondition.Type == eVCDefeatHero) {
        type_point vchero_loc(sMapHeader.m_victoryCondition.HeroX, sMapHeader.m_victoryCondition.HeroY,
                            sMapHeader.m_victoryCondition.HeroZ);
        sMapHeader.m_victoryCondition.HeroID = -1;
        for (i = 0; i < kNumHeroes; ++i) {
            type_point poolhero_loc(heroPool[i].mapX, heroPool[i].mapY,
                                   heroPool[i].mapZ);
            if (vchero_loc == poolhero_loc) {
                if (IsHumanTeam(heroPool[i].playerOwner)) {
                    sMapHeader.m_victoryCondition.Type = eVCNone;
                } else {
                    sMapHeader.m_victoryCondition.HeroID = i;
                }
                break;
            }
        }
        if (sMapHeader.m_victoryCondition.HeroID == -1)
            sMapHeader.m_victoryCondition.Type = eVCNone;
    }

    if (sMapHeader.m_victoryCondition.Type == eVCDefeatMonster) {
        const NewmapCell* thisCell = worldMap.cell(
            sMapHeader.m_victoryCondition.MonsterX, sMapHeader.m_victoryCondition.MonsterY, sMapHeader.m_victoryCondition.MonsterZ);
        if (thisCell->type != MONSTER || !thisCell->is_trigger) {
            sMapHeader.m_victoryCondition.Type = eVCNone;
            sMapHeader.m_victoryCondition.CreatureType = eCreatureNone;
            sMapHeader.m_victoryCondition.AllowNormalVictory = 1;
        } else {
            sMapHeader.m_victoryCondition.CreatureType = TCreatureType(thisCell->objectIndex);
        }
    }

    if (sMapHeader.m_victoryCondition.Type == eVCCaptureTown) {
        town* this_town = GetTown(GetTownId(
            sMapHeader.m_victoryCondition.TownX, sMapHeader.m_victoryCondition.TownY, sMapHeader.m_victoryCondition.TownZ));
        if (IsHumanTeam(GetTeam(this_town->playerOwner)))
            sMapHeader.m_victoryCondition.Type = eVCNone;
    }

    if (sMapHeader.m_lossCondition.Type == eLCLoseHero) {
        type_point lchero_loc(sMapHeader.m_lossCondition.HeroX, sMapHeader.m_lossCondition.HeroY, sMapHeader.m_lossCondition.HeroZ);
        sMapHeader.m_lossCondition.HeroID = -1;
        for (i = 0; i < kNumHeroes; ++i) {
            type_point poolhero_loc(heroPool[i].mapX, heroPool[i].mapY,
                                   heroPool[i].mapZ);
            if (lchero_loc == poolhero_loc) {
                int numHumanTeams = 0;
                for (int team = 0; team < kNumPlayers; ++team) {
                    if (IsHumanTeam(team))
                        ++numHumanTeams;
                }
                if (numHumanTeams > 1
                    || IsComputerTeam(GetTeam(heroPool[i].playerOwner))) {
                    sMapHeader.m_lossCondition.Type = eLCNone;
                } else {
                    sMapHeader.m_lossCondition.HeroID = i;
                }
                break;
            }
        }
        if (sMapHeader.m_lossCondition.HeroID == -1)
            sMapHeader.m_lossCondition.Type = eLCNone;
    }

    if (sMapHeader.m_lossCondition.Type == eLCLoseTown) {
        town* this_town = GetTown(GetTownId(
            sMapHeader.m_lossCondition.TownX, sMapHeader.m_lossCondition.TownY, sMapHeader.m_lossCondition.TownZ));
        int numHumanTeams = 0;
        for (int team = 0; team < kNumPlayers; ++team) {
            if (IsHumanTeam(team))
                ++numHumanTeams;
        }
        if (numHumanTeams > 1
            || IsComputerTeam(GetTeam(this_town->playerOwner))
            || this_town->playerOwner == -1)
            sMapHeader.m_lossCondition.Type = eLCNone;
    }
}

void game::NewMap(TAbstractFile* mapFile, THeroID* playerHeroFaces,
                  TCampaignBrief::ScenarioStruct* campaignContext, int gameVersion)
{
    // The seven-resource tutorial row.
    static int tutorial_resources[NUM_RESOURCES] =
        { 50, 50, 50, 50, 50, 50, 50000 };
    gbInNewGameSetup = 1;

    RandomizeHeroPool();

    numPlayers = kNumPlayers;
    numDeadPlayers = 0;
    if (gameVersion == -1 || gbInCampaign) {
        m_gameVersion = 2;
        if (gbInCampaign) {
            if (sCampaign.iCurrentCampaign < CAMPAIGN_AB)
                m_gameVersion = 0;
            else if (sCampaign.iCurrentCampaign < CAMPAIGN_CRAG)
                m_gameVersion = 1;
        }
    } else {
        m_gameVersion = gameVersion;
    }

    if (playerHeroFaces != NULL) {
        for (int facePlayer = 0; facePlayer < kNumPlayers; ++facePlayer) {
            if (player[facePlayer].IsHuman()
                && sMapHeader.PlayerSlotAttributes[facePlayer].GenerateHero) {
                THeroID HeroID = playerHeroFaces[facePlayer];
                if (HeroID != eHeroNone) {
                    heroAllocInfo[HeroID] = static_cast<signed char>(facePlayer);
                    if (gpGame->sSetup.startingHero[facePlayer] == -1)
                        gpGame->sSetup.startingHero[facePlayer] = HeroID;
                }
            }
        }
    }

    LoadMap(mapFile);

    for (int playerIndex = 0; playerIndex < kNumPlayers; ++playerIndex) {
        player[playerIndex].color = static_cast<signed char>(playerIndex);
        player[playerIndex].numTowns = 0;
        player[playerIndex].currTown = -1;
        player[playerIndex].numHeroes = 0;
        player[playerIndex].currHero = -1;
    }

    clear_event_records();
    InitRandomArtifacts();
    ProcessRandomObjects();
    RandomizeEvents();
    match_underground_gates();
    RandomizeHolyGrail();
    ProcessOnMapTowns();
    AI_examine_map();
    if (campaignContext != NULL)
        gpGame->sCampaign.DoPreLoadCustomization();
    ProcessOnMapHeroes();
    if (campaignContext != NULL)
        campaignContext->placeCrossoverHeroes();
    CreateTownHeroes(playerHeroFaces);

    for (unsigned int mapDataIndex = 0;
         mapDataIndex < worldMap.m_mapObjectData.size(); ++mapDataIndex) {
        worldMap.m_mapObjectData[mapDataIndex]->setDefaultText();
    }

    std::fill_n(playerDead, 8, false);
    for (int disabledPlayer = 0; disabledPlayer < kNumPlayers; ++disabledPlayer)
        playerDead[disabledPlayer] =
            player[disabledPlayer].numHeroes == 0
            && player[disabledPlayer].numTowns == 0;

    week = 1;
    set_recruits();

    ValidateVictoryLossConditions(true);

    if (gbInCampaign && sCampaign.iCurrentCampaign == CAMPAIGN_YOG) {
        hero* campaignHero = GetHero(eHeroSolmyr);
        if (campaignHero->get_artifact(eArtifactSlotSpellbook).type
            != eArtifactNone)
            campaignHero->remove_artifact(eArtifactSlotSpellbook);
        if (sCampaign.iCurMap == GAME_SCENARIO_2) {
            type_artifact alliance(eArtifactAngelicAlliance);
            campaignHero->GiveArtifact(alliance, 0, false);
        }
    }

    for (int setupPlayer = 0; setupPlayer < kNumPlayers; ++setupPlayer) {
        if (playerDead[setupPlayer])
            continue;

        if (player[setupPlayer].IsHuman()) {
            player[setupPlayer].personality = hero::AI_PERSONALITY_HUMAN;
            memcpy(player[setupPlayer].resources,
                   gInitResourcesHuman[sSetup.difficulty],
                   sizeof(player[setupPlayer].resources));
            if (is_tutorial)
                memcpy(player[setupPlayer].resources,
                       tutorial_resources,
                       sizeof(player[setupPlayer].resources));
        } else {
            player[setupPlayer].personality = Random(0, 2);
            memcpy(player[setupPlayer].resources,
                   gInitResourcesComputer[sSetup.difficulty],
                   sizeof(player[setupPlayer].resources));
        }

        if (!gbInCampaign) {
            int bonus = ArtifactGoldResource[setupPlayer];
            bool hasHero = true;
            if (GetHero(player[setupPlayer].heroes[0]) == NULL)
                hasHero = false;
            if (bonus == NEW_MAP_BONUS_RANDOM) {
                if (hasHero)
                    bonus = Random(0, 2);
                else
                    bonus = Random(1, 2);
            }
            gpGame->sSetup.startingBonus[setupPlayer] =
                static_cast<signed char>(bonus);

            switch (bonus) {
            case NEW_MAP_BONUS_ARTIFACT: {
                int HeroID = gpGame->sSetup.startingHero[setupPlayer];
                if (HeroID == -1)
                    HeroID = player[setupPlayer].heroes[0];
                if (HeroID == -1)
                    break;
                hero* bonusHero = GetHero(HeroID);
                if (bonusHero != NULL) {
                    type_artifact artifact(
                        GetRandomArtifactId(ArtifactClassTreasure));
                    bonusHero->GiveArtifact(artifact, 1, true);
                }
                break;
            }
            case NEW_MAP_BONUS_GOLD:
                player[setupPlayer].resources[GOLD] += Random(5, 10) * 100;
                break;
            case NEW_MAP_BONUS_RESOURCE: {
                int amount = Random(3, 6);
                switch (sSetup.alignment[setupPlayer]) {
                case TOWN_CASTLE: {
                    amount = Random(5, 10);
                    player[setupPlayer].resources[WOOD] += amount;
                    player[setupPlayer].resources[ORE] += amount;
                    break;
                }
                case TOWN_RAMPART:
                    player[setupPlayer].resources[CRYSTAL] += amount;
                    break;
                case TOWN_TOWER:
                    player[setupPlayer].resources[GEMS] += amount;
                    break;
                case TOWN_INFERNO:
                case TOWN_CONFLUX:
                    player[setupPlayer].resources[MERCURY] += amount;
                    break;
                case TOWN_NECROPOLIS: {
                    amount = Random(5, 10);
                    player[setupPlayer].resources[WOOD] += amount;
                    player[setupPlayer].resources[ORE] += amount;
                    break;
                }
                case TOWN_DUNGEON:
                    player[setupPlayer].resources[SULFUR] += amount;
                    break;
                case TOWN_STRONGHOLD: {
                    amount = Random(5, 10);
                    player[setupPlayer].resources[WOOD] += amount;
                    player[setupPlayer].resources[ORE] += amount;
                    break;
                }
                case TOWN_FORTRESS: {
                    amount = Random(5, 10);
                    player[setupPlayer].resources[WOOD] += amount;
                    player[setupPlayer].resources[ORE] += amount;
                    break;
                }
                }
                break;
            }
            }
        }

        if (sSetup.handicap[setupPlayer]) {
            for (int resource = 0; resource < NUM_RESOURCES; ++resource) {
                double handicap;
                if (sSetup.handicap[setupPlayer] == NEW_MAP_HANDICAP_MILD)
                    handicap = 0.85;
                else
                    handicap = 0.7;
                player[setupPlayer].resources[resource] =
                    static_cast<long>(
                        player[setupPlayer].resources[resource] * handicap);
            }
        }
    }

    if (campaignContext != NULL)
        campaignContext->giveCrossoverArtifacts();

    SetupAdjacentMons();
    SetupNewRumour();

    SetMarketArtifacts();

    gbInNewGameSetup = 0;
}

bool game::NewMap(const char* mapPath, const char* mapName,
                  THeroID* playerHeroFaces, int gameVersion)
{
    strcpy(gText, mapPath);
    strcat(gText,
           "\\");
    strcat(gText, mapName);

    try {
        TGzFile mapFile(
            gText, "rb");
        NewMap(&mapFile, playerHeroFaces, NULL, gameVersion);
        return true;
    } catch (const TGzFile::TOpenFailure&) {
        return false;
    }
}

// Complete makes this a game member.
void game::SetupFirstPlayer()
{
    int startingPos = 0;
    while (startingPos < kNumPlayers) {
        if (IsHuman(startingPos))
            break;
        ++startingPos;
    }

    giCurPlayer = startingPos;
    gpCurPlayer = &player[startingPos];
    giCurPlayerBit = static_cast<unsigned char>(1 << startingPos);

    int localPlayer = GetLocalPlayerGamePos();
    giCurWatchPlayer = localPlayer;
    giCurWatchPlayerBit = static_cast<unsigned char>(1 << localPlayer);
    g_playerTurn = startingPos;
}

static void RandomizeScholar(NewmapCell* cell)
{
    if (cell->GetScholarAward() != const_scholar_primary_skill) {
        cell->SetScholar(cell->GetScholarAward(),
            TPrimarySkill(Random(0, 3)),
            cell->GetScholarSecondarySkill(), cell->GetScholarSpell());
    }
}

static void RandomizeArtifact(NewmapCell* cell)
{
    if (!cell->IsCustomized()) {
        Random(0, 99);
        cell->artifact_info.price = const_free_artifact;
    }
}

static void randomizeRefugeeCamp(NewmapCell* cell)
{
    TCreatureType creature = gpGame->GetRandomMonster(0, 6);
    cell->objectIndex = creature;
    cell->extraInfo = akCreatureTypeTraits[creature].growthRate;
}

static void RandomizeSeaChest(NewmapCell* cell)
{
    int i = Random(0, 99);
    if (i < 20) {
        cell->sea_chest_info.reward = 0;
    }
    else if (i < 90) {
        cell->sea_chest_info.reward = 1;
    }
    else {
        cell->sea_chest_info.reward = 2;
        cell->sea_chest_info.artifact =
            gpGame->GetRandomArtifactId(ArtifactClassTreasure);
    }
}

static void RandomizeShrine(NewmapCell* cell, const int level)
{
    SpellID spell = cell->GetShrineSpell();
    if (spell == eSpellNone) {
        spell = gpGame->GetRandomSpell(level);
        cell->shrine_info.spell = spell;
    }
    cell->clear_visited_bits();
}

static void randomize_wagon(NewmapCell* cell)
{
    int i = Random(0, 99);
    cell->SetWagon(EGameResource(Random(0, 5)),
        static_cast<short>(Random(2, 5)));
    if (i < 10) {
        cell->EmptyWagon();
    }
    else if (i < 50) {
        TArtifact artifact = gpGame->GetRandomArtifactId(
            ArtifactClassTreasure | ArtifactClassMinor);
        cell->SetWagon(artifact);
    }
}

// Complete's TREE_OF_KNOWLEDGE arm preserves those same packed lanes.
static void RandomizeWiseTree(short id, NewmapCell* cell)
{
    cell->tree_info.id = id;
    cell->clear_visited_bits();
    cell->tree_info.price = WiseTreePrices(Random(0, 2));
}

static void RandomizeTreasure(NewmapCell* cell)
{
    int i = Random(0, 99);
    if (gpGame->is_tutorial)
        i = 60;
    cell->treasure_info.is_artifact = 0;
    if (i < 32) {
        cell->treasure_info.gold_amount = 2;
    }
    else if (i < 64) {
        cell->treasure_info.gold_amount = 3;
    }
    else if (i < 95) {
        cell->treasure_info.gold_amount = 4;
    }
    else {
        cell->treasure_info.artifact =
            gpGame->GetRandomArtifactId(ArtifactClassTreasure);
        cell->treasure_info.is_artifact = 1;
    }
}

static void randomize_tomb(NewmapCell* cell)
{
    int level;
    int i = Random(0, 99);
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
    std::vector<int> possibleSpells;
    int i;
    for (i = 0; i < kNumSpells; ++i) {
        if (akSpellTraits[i].m_school != const_invalid_school
            && akSpellTraits[i].m_level == g_pyramidSpellLevel
            && !gpGame->m_spellDisabledInfo[i])
            possibleSpells.push_back(i);
    }

    i = possibleSpells[Random(0, possibleSpells.size() - 1)];
    cell->set_pyramid(true, SpellID(i));
    cell->clear_visited_bits();
}

void game::randomize_university(NewmapCell* cell)
{
    type_university university;
    std::bitset<kNumSecSkills> availableSkills;
    long choice;
    long i;
    TSecondarySkill skill;
    for (i = 0; i < kNumSecSkills; ++i)
        availableSkills[i] = !gpGame->m_ssDisabled[i];

    int availableCount = availableSkills.count();
    for (i = 0; i < 4; ++i) {
        choice = Random(0, availableCount - 1);
        skill = eSecSkillPathfinding;
        for (;;) {
            if (!availableSkills[skill]) {
                skill = TSecondarySkill(skill + 1);
                continue;
            }
            if (choice == 0)
                break;
            --choice;
            skill = TSecondarySkill(skill + 1);
        }

        university.skills[i] = skill;
        availableSkills[skill] = false;
        --availableCount;
    }

    const unsigned long universityIndexBits = 0x01ffe000;
    cell->clear_visited_bits();
    unsigned long universityIndex = university_pool.size() & 0xfff;
    cell->extraInfo = (cell->extraInfo & ~universityIndexBits)
        | (universityIndex << 13);
    university_pool.push_back(university);
}

static void randomize_witch_hut(NewmapCell* cell)
{
    std::bitset<kNumSecSkills> possibleSkills(cell->extraInfo);
    cell->extraInfo = 0;
    if (possibleSkills.none())
        possibleSkills = ~std::bitset<kNumSecSkills>();

    int i;
    for (i = 0; i < kNumSecSkills; ++i)
        possibleSkills[i] = possibleSkills[i]
            && !gpGame->m_ssDisabled[i];

    TSecondarySkill skill;
    int count = possibleSkills.count();
    if (count > 0) {
        int choice = Random(1, count);
        for (skill = eSecSkillPathfinding; skill < kNumSecSkills;
             skill = TSecondarySkill(skill + 1)) {
            if (possibleSkills[skill] && --choice <= 0)
                break;
        }
        cell->set_witch_skill(skill);
    }
    else {
        cell->set_witch_skill(eSecSkillNone);
    }
}

void game::RandomizeHolyGrail()
{
    if (ultimateRadius == 0 && ultimateX != -1) {
        ultimateValid = 1;
        return;
    }

    if (ultimateX == -1) {
        if (numObelisks <= 0)
            return;
        ultimateX = MAP_WIDTH / 2;
        ultimateY = MAP_HEIGHT / 2;
        ultimateZ = Random(1, GetNumMapLevels()) - 1;
        ultimateRadius = 0x7f;
    }

    int numValidCells = 0;
    int ultimateXLow = ultimateX - ultimateRadius;
    int ultimateXHigh = ultimateX + ultimateRadius;
    int ultimateYLow = ultimateY - ultimateRadius;
    int ultimateYHigh = ultimateY + ultimateRadius;

    if (ultimateXLow < 10)
        ultimateXLow = 10;
    if (ultimateXHigh > MAP_WIDTH - 10)
        ultimateXHigh = MAP_WIDTH - 10;
    if (ultimateYLow < 9)
        ultimateYLow = 9;
    // Retail bug: the upper y bound uses MAP_WIDTH (maps are square).
    if (ultimateYHigh > MAP_WIDTH - 9)
        ultimateYHigh = MAP_WIDTH - 9;

    for (int z = 0; z < GetNumMapLevels(); ++z) {
        for (int x = ultimateXLow; x <= ultimateXHigh; ++x) {
            for (int y = ultimateYLow; y <= ultimateYHigh; ++y) {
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

    // Quirk: with no diggable cell in range this rolls random(0, -1), and on
    // a one-level map the level has been flipped to 1 by then.
    int i = Random(0, numValidCells - 1);
    numValidCells = 0;
    for (int x = ultimateXLow; x <= ultimateXHigh; ++x) {
        for (int y = ultimateYLow; y <= ultimateYHigh; ++y) {
            NewmapCell* tempCell = worldMap.cell(x, y, ultimateZ);
            if (tempCell->is_diggable()) {
                if (numValidCells == i) {
                    ultimateX = static_cast<short>(x);
                    ultimateY = static_cast<short>(y);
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
    std::copy(m_artifactDisabled,
              m_artifactDisabled + sizeof(m_artifactDisabled), m_artifactUsed);

    int z;
    int x;
    int y;
    for (z = 0; z < GetNumMapLevels(); ++z) {
        for (x = 0; x < MAP_WIDTH; ++x) {
            for (y = 0; y < MAP_HEIGHT; ++y) {
                NewmapCell* tempCell = worldMap.cell(x, y, z);
                if (tempCell->type == ARTIFACT && tempCell->is_trigger)
                    m_artifactUsed[tempCell->GetArtifactIndex()] = 1;
            }
        }
    }
}

// Pairs each underground gate with its nearest partner: equal z rejects a
// pair, squared x/y distances decide, and both partner indices are stored.
void game::match_underground_gates()
{
    long distance;
    type_point current_gate;
    long i;
    long j;
    type_point exit_point;
    long best_distance = 0;
    long closest;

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
            distance = static_cast<long>(sqrt(static_cast<double>(
                (current_gate.y - exit_point.y)
                    * (current_gate.y - exit_point.y)
                + (current_gate.x - exit_point.x)
                    * (current_gate.x - exit_point.x))));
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

// Assign every stateful adventure-map object its new-game payload. Five
// creature-bank cases deliberately own separate block locals.
//
//  - The const overload adds nothing.
//  - One cell-side setter for the bank arms' three stores: root cb 2777 but
//    charged at every site.
void game::RandomizeEvents()
{
    unsigned long numTrainingGround = 0;
    unsigned long numDefenseTower = 0;
    unsigned long numGardenOfRevelation = 0;
    unsigned long numMercCamp = 0;
    unsigned long numPowerSchool = 0;
    unsigned long numTreeOfKnowledge = 0;
    unsigned long numLibrary = 0;
    unsigned long numArena = 0;
    unsigned long numMagicSchool = 0;
    unsigned long numWarSchool = 0;
    unsigned long numMysticalGarden = 0;
    unsigned long numMagicSpring = 0;
    unsigned long numDeadGuy = 0;
    unsigned long numLeanTo = 0;
    unsigned long numWarriorTomb = 0;
    unsigned long numLithOneWay = 0;
    unsigned long numLithTwoWay = 0;
    unsigned long numWhirlpool = 0;
    int x;
    int i;
    int y;
    NewmapCell* tempCell;
    int z;
    int id;

    for (z = 0; z < GetNumMapLevels(); ++z) {
        for (y = 0; y < MAP_HEIGHT; ++y) {
            for (x = 0; x < MAP_WIDTH; ++x) {
                tempCell = worldMap.cell(x, y, z);
                if (!tempCell->is_trigger)
                    continue;

                switch (tempCell->type) {
                case ARENA:
                    tempCell->extraInfo = numArena++;
                    break;

                case ARTIFACT:
                    RandomizeArtifact(tempCell);
                    break;

                case BLACK_BOX:
                    if (static_cast<short>(tempCell->extraInfo) < 0) {
                        switch (-static_cast<short>(tempCell->extraInfo)) {
                        case g_blackBoxRandomAny:
                            tempCell->extraInfo = GetRandomArtifactId(
                                ArtifactClassTreasure | ArtifactClassMinor
                                | ArtifactClassMajor);
                            break;
                        case g_blackBoxRandomTreasure:
                            tempCell->extraInfo =
                                GetRandomArtifactId(ArtifactClassTreasure);
                            break;
                        case g_blackBoxRandomMinor:
                            tempCell->extraInfo =
                                GetRandomArtifactId(ArtifactClassMinor);
                            break;
                        case g_blackBoxRandomMajor:
                            tempCell->extraInfo =
                                GetRandomArtifactId(ArtifactClassMajor);
                            break;
                        case g_blackBoxRandomRelic:
                            tempCell->extraInfo =
                                GetRandomArtifactId(ArtifactClassRelic);
                            break;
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
                    tempCell->extraInfo = Random(4, 6) << 4;
                    tempCell->extraInfo |= Random(0, 5);
                    break;

                case CREATURE_BANK:
                    {
                        tempCell->creature_bank_info.visited_bits = 0;
                        tempCell->creature_bank_info.index =
                            creature_banks.size();
                        tempCell->creature_bank_info.empty = 0;
                        type_creature_bank bank;
                        initialize_creature_bank(bank,
                            type_creature_bank_type(tempCell->objectIndex));
                        creature_banks.push_back(bank);
                    }
                    break;

                case CREATURE_GENERATOR_1:
                    id = GetGeneratorId(x, y, z);
                    ClaimGenerator(id, generatorPool[id].get_owner());
                    break;

                case CREATURE_GENERATOR_2:
                    sprintf(gText,
                            "CREATURE_GENERATOR_2 found at X:%03d - Y: %03d - Z: %03d\nPlease replace it with the appropriate single generator.",
                            x, y, z);
                    MessageBoxA(hwndApp, gText,
                        "Invalid Generator", MB_OK);
                    break;

                case CREATURE_GENERATOR_3:
                    sprintf(gText,
                            "CREATURE_GENERATOR_3 found at X:%03d - Y: %03d - Z: %03d\nPlease replace it with the appropriate single generator.",
                            x, y, z);
                    MessageBoxA(hwndApp, gText,
                        "Invalid Generator", MB_OK);
                    break;

                case CREATURE_GENERATOR_4:
                    id = GetGeneratorId(x, y, z);
                    ClaimGenerator(id, generatorPool[id].get_owner());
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
                    tempCell->extraInfo = numDefenseTower++;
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
                        break;
                    }

                case FLOTSAM:
                    tempCell->extraInfo = Random(0, 3);
                    break;

                case FOUNTAIN_OF_FORTUNE:
                    {
                        int luck_bonus = Random(0, 3);
                        if (luck_bonus == 0)
                            tempCell->fountain_of_fortune_info.luck_bonus = -1;
                        else
                            tempCell->fountain_of_fortune_info.luck_bonus = luck_bonus;
                        tempCell->clear_visited_bits();
                    }
                    break;

                case GARDEN_OF_REVELATION:
                    tempCell->extraInfo = numGardenOfRevelation++;
                    break;

                case GARRISON:
                    {
                        garrison* g = GetGarrison(tempCell->extraInfo);
                        ClaimGarrison(tempCell->extraInfo, g->playerOwner);
                    }
                    break;

                case LEAN_TO:
                    {
                        EGameResource resType = EGameResource(Random(0, 5));
                        unsigned char resQty = static_cast<unsigned char>(Random(1, 5));
                        tempCell->SetLeanTo(numLeanTo, resQty, resType);
                        ++numLeanTo;
                    }
                    break;

                case LIBRARY:
                    tempCell->extraInfo = numLibrary++;
                    break;

                case LIGHTHOUSE:
                    worldMap.cell(x, y, z)->extraInfo = GetMineId(x, y, z);
                    break;

                case LITH_ONEWAY_EXIT:
                    tempCell->extraInfo = lith_exits[tempCell->objectIndex].size();
                    lith_exits[tempCell->objectIndex].push_back(type_point(x, y, z));
                    break;

                case UNDERGROUND_GATE:
                    {
                        tempCell->extraInfo = underground_gates.size();
                        underground_gates.push_back(type_point(x, y, z));
                        underground_gate_exits.push_back(-1);
                    }
                    break;

                case LITH_TWOWAY:
                    tempCell->extraInfo = two_way_liths[tempCell->objectIndex].size();
                    two_way_liths[tempCell->objectIndex].push_back(type_point(x, y, z));
                    break;

                case MAGIC_SCHOOL:
                    tempCell->extraInfo = numMagicSchool++;
                    break;

                case MAGIC_SPRING:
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
                    break;

                case MERC_CAMP:
                    tempCell->extraInfo = numMercCamp++;
                    break;

                case MINE:
                    id = GetMineId(x, y, z);
                    if (minePool[id].is_abandoned) {
                        minePool[id].m_guards.armies[0] = eCreatureTroglodyte;
                        minePool[id].m_guards.numTroops[0] = Random(100, 200);
                    }
                    ClaimMine(id, minePool[id].playerOwner,
                              const_initialization_action);
                    break;

                case MONSTER:
                    if ((tempCell->extraInfo & 0xfff) == 0) {
                        tempCell->monster_info.qty =
                            GetRandomNumTroops(tempCell->objectIndex);
                    }
                    break;

                case MYSTICAL_GARDEN:
                    tempCell->SetGarden(numMysticalGarden,
                                    Random(0, 1) ? GOLD : GEMS);
                    ++numMysticalGarden;
                    break;

                case OBELISK:
                    if (gpGame->numObelisks < g_obeliskCount) {
                        tempCell->extraInfo = gpGame->numObelisks;
                        gpGame->numObelisks++;
                    }
                    break;

                case POWER_SCHOOL:
                    tempCell->extraInfo = numPowerSchool++;
                    break;

                case PYRAMID:
                    randomize_pyramid(tempCell);
                    break;

                case REFUGEE_CAMP:
                    randomizeRefugeeCamp(tempCell);
                    break;

                case RESOURCE:
                    switch (tempCell->objectIndex) {
                    case WOOD:
                    case ORE:
                    case GOLD:
                        if (tempCell->custom_resource_info.qty == 0)
                            tempCell->custom_resource_info.qty = Random(5, 10);
                        break;
                    default:
                        if (tempCell->custom_resource_info.qty == 0)
                            tempCell->custom_resource_info.qty = Random(3, 6);
                        break;
                    }
                    break;

                case SCHOLAR:
                    RandomizeScholar(tempCell);
                    break;

                case SEA_CHEST:
                    RandomizeSeaChest(tempCell);
                    break;

                case SHIPWRECK_SURVIVOR:
                    i = Random(0, 99);
                    if (i < 55)
                        tempCell->extraInfo =
                            GetRandomArtifactId(ArtifactClassTreasure);
                    else if (i < 75)
                        tempCell->extraInfo =
                            GetRandomArtifactId(ArtifactClassMinor);
                    else if (i < 95)
                        tempCell->extraInfo =
                            GetRandomArtifactId(ArtifactClassMajor);
                    else
                        tempCell->extraInfo =
                            GetRandomArtifactId(ArtifactClassRelic);
                    break;

                case SHIPYARD:
                    {
                        if (tempCell->shipyard_info.owner != -1) {
                            int new_owner = tempCell->shipyard_info.owner;
                            tempCell->shipyard_info.owner = -1;
                            ClaimShipyard(type_point(x, y, z), new_owner);
                        }
                    }
                    break;

                case SHRINE1:
                    RandomizeShrine(tempCell, g_shrineLevelOne);
                    break;

                case SHRINE2:
                    RandomizeShrine(tempCell, g_shrineLevelTwo);
                    break;

                case SHRINE3:
                    RandomizeShrine(tempCell, g_shrineLevelThree);
                    break;

                case TRAINING_GROUNDS:
                    tempCell->extraInfo = numTrainingGround++;
                    break;

                case TREASURE_CHEST:
                    RandomizeTreasure(tempCell);
                    break;

                case TREE_OF_KNOWLEDGE:
                    RandomizeWiseTree(static_cast<short>(numTreeOfKnowledge++), tempCell);
                    break;

                case UNIVERSITY:
                    randomize_university(tempCell);
                    break;

                case WAGON:
                    randomize_wagon(tempCell);
                    break;

                case WAR_SCHOOL:
                    tempCell->extraInfo = numWarSchool++;
                    break;

                case WARRIOR_TOMB:
                    randomize_tomb(tempCell);
                    break;

                case WATER_WHEEL:
                    {
                        tempCell->set_wheel_gold(500);
                        tempCell->clear_visited_bits();
                    }
                    break;

                case WHIRLPOOL:
                    {
                        NewmapCell::TObjectCell* thisObj = &tempCell->ObjectCellList[0];
                        if (thisObj->CellX == g_whirlpoolTriggerXOffset
                            && thisObj->CellY == g_whirlpoolTriggerYOffset) {
                            tempCell->extraInfo = numWhirlpool++;
                        }
                        else {
                            tempCell->extraInfo = worldMap.cell(
                                x + thisObj->CellX - 2,
                                y + thisObj->CellY - 1, z)->extraInfo;
                        }
                        whirlpools.push_back(type_point(x, y, z));
                    }
                    break;

                case WINDMILL:
                    {
                        tempCell->set_windmill(EGameResource(Random(1, 5)), Random(3, 6));
                        tempCell->clear_visited_bits();
                    }
                    break;

                case WITCH_HUT:
                    randomize_witch_hut(tempCell);
                    break;
                }
            }
        }
    }
}

// The PC path keeps the three map generations distinct while normalizing their
// artifact/spell masks into the Complete-width live rows, then reads the rumour
// and hero customization records before handing the remainder to the map-cell
// owner.
bool game::LoadMap(TAbstractFile* mapFile)
{
    if (sMapHeader.Read(mapFile, sCampaign.iCurMap) < 0) {
        return false;
    }

    applyMapHeaderAvailability();
    SetMapSize(sMapHeader.Size, sMapHeader.Size);

    if (m_gameVersion < 1) {
        for (int heroId = 128; heroId < kNumHeroes; ++heroId) {
            heroAllocInfo[heroId] = hero::HERO_AVAILABILITY_TAVERN_POOL;
        }
    }

    int artifact;
    for (artifact = 0; artifact < kNumArtifacts; ++artifact) {
        m_artifactDisabled[artifact] = akArtifactTraits[artifact].m_disabled;
    }

    if (m_gameVersion < 2) {
        if (m_gameVersion < 1) {
            artifact = 127;
        } else {
            artifact = 129;
        }
        for (; artifact < kNumArtifacts; ++artifact) {
            m_artifactDisabled[artifact] = 1;
        }
    }

    if (sMapHeader.iVersion != MAP_FORMAT_RESTORATION_OF_ERATHIA) {
        std::bitset<kNumArtifacts> disabledArtifacts;
        if (sMapHeader.iVersion != MAP_FORMAT_ARMAGEDDONS_BLADE) {
            std::bitset<kNumArtifacts> serializedArtifacts = readPackedBits<kNumArtifacts>(mapFile);
            disabledArtifacts = serializedArtifacts;
        } else {
            for (artifact = 0; artifact < kNumArtifacts; ++artifact) {
                bool isComboArtifact = akArtifactTraits[artifact].m_comboType != -1;
                disabledArtifacts[artifact] = isComboArtifact;
            }

            std::bitset<kNumABArtifacts> serializedArtifacts = readPackedBits<kNumABArtifacts>(mapFile);
            std::copy(bitset_iterator<kNumABArtifacts>(serializedArtifacts, 0),
                      bitset_iterator<kNumABArtifacts>(serializedArtifacts, kNumABArtifacts),
                      bitset_iterator<kNumArtifacts>(disabledArtifacts, 0));
        }

        std::transform(m_artifactDisabled, m_artifactDisabled + kNumArtifacts,
                       bitset_iterator<kNumArtifacts>(disabledArtifacts, 0),
                       m_artifactDisabled, std::logical_or<unsigned char>());
    }

    if (sMapHeader.iVersion != MAP_FORMAT_RESTORATION_OF_ERATHIA
        && sMapHeader.iVersion != MAP_FORMAT_ARMAGEDDONS_BLADE) {
        std::bitset<kNumSpells> serializedSpells = readPackedBits<kNumSpells>(mapFile);

        for (int spell = 0; spell < kNumSpells; ++spell) {
            if (serializedSpells[spell]) {
                for (artifact = 0; artifact < kNumArtifacts; ++artifact) {
                    if (akArtifactTraits[artifact].m_givesSpells) {
                        m_artifactDisabled[artifact] =
                            m_artifactDisabled[artifact]
                            || markArtifactSpells(artifact)[spell];
                    }
                }
            }
            m_spellDisabledInfo[spell] =
                serializedSpells[spell]
                || (akSpellTraits[spell].m_flags & SPELL_FLAG_DISABLED_BY_DEFAULT) != 0;
        }

        std::bitset<kNumSecSkills> serializedSkills = readPackedBits<kNumSecSkills>(mapFile);
        for (int skill = 0; skill < kNumSecSkills; ++skill) {
            m_ssDisabled[skill] = serializedSkills[skill];
        }
    } else {
        for (int spell = 0; spell < kNumSpells; ++spell) {
            m_spellDisabledInfo[spell] =
                (akSpellTraits[spell].m_flags & SPELL_FLAG_DISABLED_BY_DEFAULT) != 0;
        }
        for (int skill = 0; skill < kNumSecSkills; ++skill) {
            m_ssDisabled[skill] = 0;
        }
    }

    std::copy(m_spellDisabledInfo,
              m_spellDisabledInfo + sizeof(m_spellDisabledInfo), spellAllocInfo);

    int rumour_list_size;
    if (readLittleEndianValue(mapFile, rumour_list_size)
        < sizeof(rumour_list_size)) {
        return false;
    }
    MapRumours.resize(rumour_list_size);
    TRumour* rit;
    for (rit = MapRumours.begin(); rit != MapRumours.end(); ++rit) {
        std::string throwAway;
        int hr = NewSMapHeader::readString(mapFile, throwAway);
        if (hr < 0)
            return false;
        hr = NewSMapHeader::readString(mapFile, rit->RumourText);
        if (hr < 0)
            return false;
        rit->Unavailable = 0;
    }

    if (sMapHeader.iVersion != MAP_FORMAT_RESTORATION_OF_ERATHIA
        && sMapHeader.iVersion != MAP_FORMAT_ARMAGEDDONS_BLADE) {
        for (std::map<int, type_map_hero_info>::iterator it =
                 sMapHeader.m_heroPlayerSetups.begin();
             it != sMapHeader.m_heroPlayerSetups.end(); ++it) {
            HeroExtra* setupRecord = &heroExtraPool[it->first];
            type_map_hero_info* headerRecord = &it->second;
            if (headerRecord->m_portrait != -1) {
                setupRecord->bCustomPortraitNumber = 1;
                setupRecord->PortraitNumber = headerRecord->m_portrait;
            }
            if (!headerRecord->m_name.empty()) {
                setupRecord->bCustomName = 1;
                strncpy(setupRecord->Name, headerRecord->m_name.c_str(),
                        sizeof(setupRecord->Name));
                setupRecord->Name[sizeof(setupRecord->Name) - 1] = 0;
            }
        }
        readMapHeroSetups(mapFile, sMapHeader.iVersion);
    }

    for (long i = 0; i < MONOLITH_POOL_COUNT; ++i) {
        two_way_liths[i].clear();
        lith_exits[i].clear();
    }
    whirlpools.clear();
    underground_gates.clear();
    underground_gate_exits.clear();
    m_monsterIdentifiers.clear();

    return worldMap.Read(mapFile, sMapHeader.Size, sMapHeader.HasTwoLayers,
                         sMapHeader.iVersion) >= 0;
}

// Complete appends one optional customization record for each of the 156
// fixed hero identities. Missing records leave SetupOrigData's defaults
// intact; present fields overlay only the editor-selected portions. The
// artifact records are assigned as complete two-dword values, and the custom
// name assigns the complete returned string.
void game::readMapHeroSetups(TAbstractFile* mapFile, int mapVersion)
{
    for (int heroId = 0; heroId < kNumHeroes; ++heroId) {
        HeroExtra* heroRecord = &heroExtraPool[heroId];

        if (!readValue<char>(mapFile))
            continue;

        if (readValue<char>(mapFile)) {
            heroRecord->m_customExperience = true;
            heroRecord->Experience = readLittleEndianValue<int>(mapFile);
        }

        if (readValue<char>(mapFile)) {
            heroRecord->bCustomSecondarySkills = 1;
            heroRecord->NumSecondarySkills = readLittleEndianValue<int>(mapFile);
            for (int skill = 0;
                 skill < heroRecord->NumSecondarySkills; ++skill) {
                heroRecord->secondarySkill[skill] = readValue<char>(mapFile);
                heroRecord->secondarySkillLevel[skill] =
                    readValue<char>(mapFile);
            }
        }

        if (readValue<char>(mapFile)) {
            heroRecord->bCustomArtifacts = 1;
            for (int equipped = 0; equipped < kNumArtifactSlots + 1; ++equipped) {
                heroRecord->artifacts[equipped] =
                    // Complete map input stores a signed 16-bit artifact ordinal.
                    type_artifact(static_cast<TArtifact>(readLittleEndianValue<short>(mapFile)));
            }

            heroRecord->numInBackpack =
                static_cast<unsigned char>(readLittleEndianValue<short>(mapFile));
            for (int carried = 0;
                 carried < heroRecord->numInBackpack; ++carried) {
                heroRecord->backpack[carried] =
                    // Complete map input stores a signed 16-bit artifact ordinal.
                    type_artifact(static_cast<TArtifact>(readLittleEndianValue<short>(mapFile)));
            }

            heroRecord->artifacts[eArtifactSlotWarMachine4] =
                type_artifact(eArtifactCatapult);
        }

        if (readValue<char>(mapFile)) {
            heroRecord->m_hasCustomBiography = true;
            heroRecord->m_biography = readLengthPrefixedString(mapFile);
        }

        int sex = readValue<signed char>(mapFile);
        if (sex != -1)
            heroRecord->m_sex = sex;

        if (readValue<char>(mapFile)) {
            heroRecord->m_customSpells = true;
            unsigned char spellMask[9];
            mapFile->read(spellMask, sizeof(spellMask));
            for (int spell = 0; spell < kNumSpells; ++spell) {
                heroRecord->m_spells[spell] =
                    (spellMask[spell / 8] & (1 << (spell % 8))) != 0;
            }
        }

        if (readValue<char>(mapFile)) {
            heroRecord->m_customPrimarySkills = true;
            for (int skill = 0; skill < kNumPrimarySkills; ++skill) {
                heroRecord->m_primarySkills[skill] = readValue<char>(mapFile);
            }
        }
    }
}

int NewSMapHeader::readVictoryCondition(char type, TAbstractFile* infile)
{
    m_victoryCondition.AllowNormalVictory = readValue<char>(infile) != 0;
    m_victoryCondition.AppliesToComputer = readValue<char>(infile) != 0;

    switch (type) {
    case eVCAquireArtifact: {
        if (iVersion == MAP_FORMAT_RESTORATION_OF_ERATHIA) {
            m_victoryCondition.ArtifactNum =
                static_cast<TArtifact>(readValue<unsigned char>(infile));
        } else {
            m_victoryCondition.ArtifactNum =
                static_cast<TArtifact>(readLittleEndianValue<short>(infile));
        }
        break;
    }

    case eVCAccumulateCreature: {
        if (iVersion == MAP_FORMAT_RESTORATION_OF_ERATHIA) {
            m_victoryCondition.CreatureType = TCreatureType(readValue<unsigned char>(infile));
        } else {
            m_victoryCondition.CreatureType = TCreatureType(readLittleEndianValue<short>(infile));
        }
        m_victoryCondition.NumCreatures = readLittleEndianValue<int>(infile);
        break;
    }

    case eVCAccumulateResource: {
        m_victoryCondition.ResourceType = readValue<char>(infile);
        m_victoryCondition.NumResources = readLittleEndianValue<int>(infile);
        break;
    }

    case eVCUpgradeTown: {
        m_victoryCondition.TownX = readValue<unsigned char>(infile);
        m_victoryCondition.TownY = readValue<unsigned char>(infile);
        m_victoryCondition.TownZ = readValue<unsigned char>(infile);
        m_victoryCondition.HallLevel = readValue<char>(infile);
        m_victoryCondition.CastleLevel = readValue<char>(infile);
        break;
    }

    case eVCBuildHolyGrailStruct: {
        m_victoryCondition.TownX = readValue<unsigned char>(infile);
        if (m_victoryCondition.TownX == g_savedMapCoordinateNone)
            m_victoryCondition.TownX = -1;
        m_victoryCondition.TownY = readValue<unsigned char>(infile);
        if (m_victoryCondition.TownY == g_savedMapCoordinateNone)
            m_victoryCondition.TownY = -1;
        m_victoryCondition.TownZ = readValue<unsigned char>(infile);
        if (m_victoryCondition.TownZ == g_savedMapCoordinateNone)
            m_victoryCondition.TownZ = -1;
        break;
    }

    case eVCDefeatHero: {
        m_victoryCondition.HeroX = readValue<unsigned char>(infile);
        m_victoryCondition.HeroY = readValue<unsigned char>(infile);
        m_victoryCondition.HeroZ = readValue<unsigned char>(infile);
        break;
    }

    case eVCCaptureTown: {
        m_victoryCondition.TownX = readValue<unsigned char>(infile);
        m_victoryCondition.TownY = readValue<unsigned char>(infile);
        m_victoryCondition.TownZ = readValue<unsigned char>(infile);
        break;
    }

    case eVCDefeatMonster: {
        m_victoryCondition.MonsterX = readValue<unsigned char>(infile);
        m_victoryCondition.MonsterY = readValue<unsigned char>(infile);
        m_victoryCondition.MonsterZ = readValue<unsigned char>(infile);
        break;
    }

    case eVCFlagAllCreatureGenerators:
    case eVCFlagAllMines:
    case eVCDefeatAllMonsters:
        break;

    case eVCSurviveTime: {
        m_victoryCondition.m_numDays = readLittleEndianValue<int>(infile);
        break;
    }

    case eVCTransportArtifact: {
        m_victoryCondition.ArtifactNum =
            static_cast<TArtifact>(readValue<unsigned char>(infile));
        m_victoryCondition.TownX = readValue<unsigned char>(infile);
        m_victoryCondition.TownY = readValue<unsigned char>(infile);
        m_victoryCondition.TownZ = readValue<unsigned char>(infile);
        break;
    }
    }

    gpGame->ValidateVictoryLossConditions(false);
    return 0;
}

int NewSMapHeader::saveVictoryCondition(char type, TAbstractFile* outfile)
{
    int int_buffer;
    int count;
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
    case eVCAquireArtifact: {
        char artifact = m_victoryCondition.ArtifactNum;
        outfile->write(&artifact, sizeof(artifact));
        return 0;
    }

    case eVCAccumulateCreature: {
        char creature = m_victoryCondition.CreatureType;
        outfile->write(&creature, sizeof(creature));
        int_buffer = m_victoryCondition.NumCreatures;
        count = outfile->write(&int_buffer, sizeof(int_buffer));
        if (count < sizeof(int_buffer))
            return -1;
        break;
    }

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

    case eVCUpgradeTown: {
        char townValue = m_victoryCondition.TownX;
        outfile->write(&townValue, sizeof(townValue));
        townValue = m_victoryCondition.TownY;
        outfile->write(&townValue, sizeof(townValue));
        townValue = m_victoryCondition.TownZ;
        outfile->write(&townValue, sizeof(townValue));
        char_buffer = m_victoryCondition.HallLevel;
        count = outfile->write(&char_buffer, sizeof(char_buffer));
        if (count < sizeof(char_buffer))
            return -1;
        char_buffer = m_victoryCondition.CastleLevel;
        count = outfile->write(&char_buffer, sizeof(char_buffer));
        if (count < sizeof(char_buffer))
            return -1;
        break;
    }

    case eVCBuildHolyGrailStruct: {
        char grailTown = m_victoryCondition.TownX;
        outfile->write(&grailTown, sizeof(grailTown));
        grailTown = m_victoryCondition.TownY;
        outfile->write(&grailTown, sizeof(grailTown));
        grailTown = m_victoryCondition.TownZ;
        outfile->write(&grailTown, sizeof(grailTown));
        return 0;
    }

    case eVCDefeatHero: {
        char heroId = m_victoryCondition.HeroID;
        outfile->write(&heroId, sizeof(heroId));
        return 0;
    }

    case eVCCaptureTown: {
        char capturedTown = m_victoryCondition.TownX;
        outfile->write(&capturedTown, sizeof(capturedTown));
        capturedTown = m_victoryCondition.TownY;
        outfile->write(&capturedTown, sizeof(capturedTown));
        capturedTown = m_victoryCondition.TownZ;
        outfile->write(&capturedTown, sizeof(capturedTown));
        return 0;
    }

    case eVCDefeatMonster: {
        char monster = m_victoryCondition.MonsterX;
        outfile->write(&monster, sizeof(monster));
        monster = m_victoryCondition.MonsterY;
        outfile->write(&monster, sizeof(monster));
        monster = m_victoryCondition.MonsterZ;
        outfile->write(&monster, sizeof(monster));
        return 0;
    }

    case eVCSurviveTime: {
        int days = m_victoryCondition.m_numDays;
        outfile->write(&days, sizeof(days));
        return 0;
    }

    case eVCTransportArtifact: {
        char transport = m_victoryCondition.ArtifactNum;
        outfile->write(&transport, sizeof(transport));
        transport = m_victoryCondition.TownX;
        outfile->write(&transport, sizeof(transport));
        transport = m_victoryCondition.TownY;
        outfile->write(&transport, sizeof(transport));
        transport = m_victoryCondition.TownZ;
        outfile->write(&transport, sizeof(transport));
        return 0;
    }
    }

    return 0;
}

int NewSMapHeader::loadVictoryCondition(char type, TAbstractFile* infile,
                                        int saveVersion)
{
    int int_buffer;
    int count;
    char char_buffer;

    m_victoryCondition.AllowNormalVictory = readValue<char>(infile) != 0;
    m_victoryCondition.AppliesToComputer = readValue<char>(infile) != 0;

    switch (type) {
    case eVCAquireArtifact: {
        unsigned char artifact = readValue<unsigned char>(infile);
        m_victoryCondition.ArtifactNum =
            static_cast<TArtifact>(artifact);
        return 0;
    }

    case eVCAccumulateCreature: {
        unsigned char creature = readValue<unsigned char>(infile);
        m_victoryCondition.CreatureType = TCreatureType(creature);
        count = readLittleEndianValue(infile, int_buffer);
        if (count < sizeof(int_buffer))
            return -1;
        m_victoryCondition.NumCreatures = int_buffer;
        return 0;
    }

    case eVCAccumulateResource: {
        count = readValue(infile, char_buffer);
        if (count < sizeof(char_buffer))
            return -1;
        m_victoryCondition.ResourceType = char_buffer;
        count = readLittleEndianValue(infile, int_buffer);
        if (count < sizeof(int_buffer))
            return -1;
        m_victoryCondition.NumResources = int_buffer;
        return 0;
    }

    case eVCUpgradeTown: {
        unsigned char townValue = readValue<unsigned char>(infile);
        m_victoryCondition.TownX = townValue;
        townValue = readValue<unsigned char>(infile);
        m_victoryCondition.TownY = townValue;
        townValue = readValue<unsigned char>(infile);
        m_victoryCondition.TownZ = townValue;
        m_victoryCondition.HallLevel = readValue<char>(infile);
        count = readValue(infile, char_buffer);
        if (count < sizeof(char_buffer))
            return -1;
        m_victoryCondition.CastleLevel = char_buffer;
        return 0;
    }

    case eVCBuildHolyGrailStruct: {
        unsigned char grailTown = readValue<unsigned char>(infile);
        m_victoryCondition.TownX = grailTown;
        if (m_victoryCondition.TownX == g_savedMapCoordinateNone)
            m_victoryCondition.TownX = -1;
        grailTown = readValue<unsigned char>(infile);
        m_victoryCondition.TownY = grailTown;
        if (m_victoryCondition.TownY == g_savedMapCoordinateNone)
            m_victoryCondition.TownY = -1;
        grailTown = readValue<unsigned char>(infile);
        m_victoryCondition.TownZ = grailTown;
        if (m_victoryCondition.TownZ == g_savedMapCoordinateNone)
            m_victoryCondition.TownZ = -1;
        return 0;
    }

    case eVCDefeatHero: {
        m_victoryCondition.HeroID = loadHeroId(infile, saveVersion);
        return 0;
    }

    case eVCCaptureTown: {
        unsigned char capturedTown = readValue<unsigned char>(infile);
        m_victoryCondition.TownX = capturedTown;
        capturedTown = readValue<unsigned char>(infile);
        m_victoryCondition.TownY = capturedTown;
        capturedTown = readValue<unsigned char>(infile);
        m_victoryCondition.TownZ = capturedTown;
        return 0;
    }

    case eVCDefeatMonster: {
        unsigned char monster = readValue<unsigned char>(infile);
        m_victoryCondition.MonsterX = monster;
        monster = readValue<unsigned char>(infile);
        m_victoryCondition.MonsterY = monster;
        monster = readValue<unsigned char>(infile);
        m_victoryCondition.MonsterZ = monster;
        return 0;
    }

    case eVCSurviveTime: {
        m_victoryCondition.m_numDays = readLittleEndianValue<int>(infile);
        return 0;
    }

    case eVCTransportArtifact: {
        unsigned char transport = readValue<unsigned char>(infile);
        m_victoryCondition.ArtifactNum =
            static_cast<TArtifact>(transport);
        transport = readValue<unsigned char>(infile);
        m_victoryCondition.TownX = transport;
        transport = readValue<unsigned char>(infile);
        m_victoryCondition.TownY = transport;
        transport = readValue<unsigned char>(infile);
        m_victoryCondition.TownZ = transport;
        return 0;
    }
    }

    return 0;
}

int NewSMapHeader::readLossCondition(char type, TAbstractFile* infile)
{
    short short_buffer;
    int count;
    switch (type) {
    case eLCLoseTown:
        infile->read(&count, sizeof(char));
        m_lossCondition.TownX = count & 0xff;
        infile->read(&count, sizeof(char));
        m_lossCondition.TownY = count & 0xff;
        infile->read(&count, sizeof(char));
        m_lossCondition.TownZ = count & 0xff;
        return 0;

    case eLCLoseHero:
        infile->read(&count, sizeof(char));
        m_lossCondition.HeroX = count & 0xff;
        infile->read(&count, sizeof(char));
        m_lossCondition.HeroY = count & 0xff;
        infile->read(&count, sizeof(char));
        m_lossCondition.HeroZ = count & 0xff;
        return 0;

    case eLCTimeExpires:
        if (infile->read(&short_buffer, sizeof(short_buffer))
            < sizeof(short_buffer))
            return -1;
        m_lossCondition.NumDays = short_buffer;
        return 0;
    }
    return 0;
}

// The caller ignores this helper's result. The hero id is the unchecked
// value write.
int NewSMapHeader::saveLossCondition(char type, TAbstractFile* outfile)
{
    short short_buffer;
    switch (type) {
    case eLCLoseTown:
        writeValue<char>(outfile, m_lossCondition.TownX);
        writeValue<char>(outfile, m_lossCondition.TownY);
        writeValue<char>(outfile, m_lossCondition.TownZ);
        break;

    case eLCLoseHero:
        writeValue<short>(outfile, m_lossCondition.HeroID);
        break;

    case eLCTimeExpires:
        short_buffer = m_lossCondition.NumDays;
        DECODE_LITTLE_ENDIAN_SHORT(short_buffer);
        if (outfile->write(&short_buffer, sizeof(short_buffer))
            < sizeof(short_buffer))
            return -1;
        break;
    }
    return 0;
}

int NewSMapHeader::loadLossCondition(char type, TAbstractFile* infile,
                                     int saveVersion)
{
    short short_buffer;
    switch (type) {
    case eLCLoseTown: {
        int value;
        infile->read(&value, sizeof(char));
        m_lossCondition.TownX = value & 0xff;
        infile->read(&value, sizeof(char));
        m_lossCondition.TownY = value & 0xff;
        infile->read(&value, sizeof(char));
        m_lossCondition.TownZ = value & 0xff;
        return 0;
    }

    case eLCLoseHero:
        if (saveVersion == g_saveVersionLossHeroCoordinates) {
            int value;
            infile->read(&value, sizeof(char));
            m_lossCondition.HeroX = value & 0xff;
            infile->read(&value, sizeof(char));
            m_lossCondition.HeroY = value & 0xff;
            infile->read(&value, sizeof(char));
            m_lossCondition.HeroZ = value & 0xff;
            return 0;
        } else {
            m_lossCondition.HeroID = loadHeroIdShort(infile, saveVersion);
            return 0;
        }

    case eLCTimeExpires:
        if (infile->read(&short_buffer, sizeof(short_buffer)) < sizeof(short_buffer))
            return -1;
        m_lossCondition.NumDays = short_buffer;
        return 0;
    }
    return 0;
}

// Complete's extracted player-slot reader.
void CMapHeaderData::TPlayerSlotAttributes::readMapPlayerSlot(
    TAbstractFile* infile, int mapVersion)
{
    CanBeHuman = readValue<signed char>(infile) != 0;
    CanBeComputer = readValue<signed char>(infile) != 0;
    AIStrategy = readValue<signed char>(infile);

    if (mapVersion == MAP_FORMAT_RESTORATION_OF_ERATHIA) {
        legal_alignments = readValue<unsigned char>(infile);
    } else {
        if (mapVersion != MAP_FORMAT_ARMAGEDDONS_BLADE)
            readValue<signed char>(infile);
        legal_alignments = readLittleEndianValue<unsigned short>(infile);
    }

    HasRandomAlignment = readValue<signed char>(infile) != 0;
    // Bit 8 is Conflux (1 << TOWN_CONFLUX), the Armageddon's Blade town.
    if (HasRandomAlignment)
        legal_alignments |= 0x100;
    if (!g_gameContextFeatures[g_installedGameContext][GAME_VERSION_AB])
        legal_alignments &= 0xfeff;

    m_hasMainTown = readValue<signed char>(infile) != 0;
    m_mainTownType = -1;
    if (!m_hasMainTown) {
        GenerateHero = 0;
    } else {
        if (mapVersion == MAP_FORMAT_RESTORATION_OF_ERATHIA) {
            GenerateHero = 1;
        } else {
            GenerateHero = readValue<signed char>(infile) != 0;
            m_mainTownType = readValue<signed char>(infile);
        }

        CastleLoc.x = readValue<unsigned char>(infile);
        CastleLoc.y = readValue<unsigned char>(infile);
        CastleLoc.z = readValue<unsigned char>(infile);
    }

    infile->read(&hasRandomHero, sizeof(hasRandomHero));
    nonRandomHeroId = static_cast<THeroID>(readHeroId(infile, mapVersion));
    m_defaultPlaceholders = 0;
    if (nonRandomHeroId != eHeroNone) {
        nonRandomHeroCustomPortrait =
            static_cast<THeroID>(readHeroId(infile, mapVersion));
        std::string name = readLengthPrefixedString(infile);
        strcpy(nonRandomHeroCustomName, name.c_str());
    } else {
        nonRandomHeroCustomPortrait = eHeroNone;
        nonRandomHeroCustomName[0] = 0;
    }

    m_heroes.clear();
    if (mapVersion == MAP_FORMAT_RESTORATION_OF_ERATHIA)
        return;

    m_defaultPlaceholders = readValue<unsigned char>(infile);

    int heroCount = readLittleEndianValue<int>(infile);
    type_map_hero_identity identity;
    m_heroes.resize(heroCount);
    for (int heroIndex = 0; heroIndex < heroCount; ++heroIndex) {
        // The version-14 return above makes readHeroId's legacy
        // remapping unreachable here.
        m_heroes[heroIndex].m_heroId = readHeroId(infile, mapVersion);
        m_heroes[heroIndex].m_name = readLengthPrefixedString(infile);
    }
}

// Scenario-map headers precede the world payload with the compact map-format
// record written by Save. Complete extracts the player-slot reader above and
// extends the original hero mask with 28 heroes plus optional per-player hero
// setup records.
int NewSMapHeader::Read(TAbstractFile* infile, int campaignMap)
{
    char padding[g_mapHeaderPaddingSize];
    int count;

    Name.erase();
    Description.erase();

    if (infile->read(&iVersion, sizeof(iVersion)) < sizeof(iVersion))
        return -1;

    if (iVersion != MAP_FORMAT_SHADOW_OF_DEATH
        && iVersion != MAP_FORMAT_RESTORATION_OF_ERATHIA
        && iVersion != MAP_FORMAT_ARMAGEDDONS_BLADE) {
        Name = GameText->GetText(GENERAL_TEXT_OLD_MAP_FORMAT_LABEL);
        return -1;
    }

    char bool_buffer;
    if (infile->read(&bool_buffer, sizeof(bool_buffer)) < sizeof(bool_buffer))
        return -1;
    IsPlayable = bool_buffer != 0;

    if (infile->read(&Size, sizeof(Size)) < sizeof(Size))
        return -1;

    if (infile->read(&bool_buffer, sizeof(bool_buffer)) < sizeof(bool_buffer))
        return -1;
    HasTwoLayers = bool_buffer != 0;

    count = readString(infile, Name);
    if (count < 0)
        return -1;
    count = readString(infile, Description);
    if (count < 0)
        return -1;

    unsigned char uchar_buffer;
    if (infile->read(&uchar_buffer, sizeof(uchar_buffer))
        < sizeof(uchar_buffer))
        return -1;
    iDifficulty = uchar_buffer;

    if (iVersion != MAP_FORMAT_RESTORATION_OF_ERATHIA) {
        m_maxHeroLevel = readValue<char>(infile);
    } else {
        m_maxHeroLevel = 0;
    }

    numPlayers = minNumHumanPlayers = maxNumHumanPlayers = 0;

    std::string strTemp;

    TPlayerSlotAttributes* player = PlayerSlotAttributes;
    for (int i = 0; i < kNumPlayers; ++i, ++player) {
        player->readMapPlayerSlot(infile, iVersion);
        if (player->CanBeHuman && !player->CanBeComputer)
            ++minNumHumanPlayers;
        if (player->CanBeHuman)
            ++maxNumHumanPlayers;
        if (player->CanBeComputer || player->CanBeHuman)
            ++numPlayers;
    }

    if (!minNumHumanPlayers)
        minNumHumanPlayers = 1;

    int x;
    if (infile->read(&x, sizeof(unsigned char)) < sizeof(unsigned char))
        return -1;
    m_victoryCondition.Type = x;
    m_victoryCondition.GameWon = false;
    m_victoryCondition.playerWinner = -1;
    if (static_cast<unsigned char>(x) != g_savedConditionNone)
        readVictoryCondition(x, infile);

    if (gbInCampaign) {
        switch (gpGame->sCampaign.iCurrentCampaign) {
        case CAMPAIGN_FESTIVAL:
            if (campaignMap == GAME_SCENARIO_2) {
                m_victoryCondition.Type = eVCDefeatAllMonsters;
                m_victoryCondition.AllowNormalVictory = 0;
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
                m_victoryCondition.AllowNormalVictory = 1;
            }
            break;
        }
    }

    if (infile->read(&x, sizeof(unsigned char)) < sizeof(unsigned char))
        return -1;
    m_lossCondition.Type = x;
    m_lossCondition.GameLost = false;
    m_lossCondition.playerLoser = -1;
    if (static_cast<unsigned char>(x) != g_savedConditionNone)
        readLossCondition(x, infile);

    if (infile->read(&x, sizeof(unsigned char)) < sizeof(unsigned char))
        return -1;
    numTeams = x;
    if (numTeams) {
        if (infile->read(teamInfo, sizeof(teamInfo)) < sizeof(teamInfo))
            return -1;
    } else {
        for (int i = 0; i < kNumPlayers; ++i)
            teamInfo[i] = i;
    }

    if (iVersion == MAP_FORMAT_RESTORATION_OF_ERATHIA) {
        m_availableHeroes.reset();
        std::bitset<kNumRoEHeroes> AvailableHeroesMask =
            readPackedBits<kNumRoEHeroes>(infile);

        std::copy(
            bitset_iterator<kNumRoEHeroes>(
                AvailableHeroesMask, 0),
            bitset_iterator<kNumRoEHeroes>(
                AvailableHeroesMask, kNumRoEHeroes),
            bitset_iterator<kNumHeroes>(m_availableHeroes, 0));

        if (!gbInCampaign) {
            for (int i = eHeroPasis;
                 i <= eHeroGrindan; ++i)
                m_availableHeroes[i] = true;
        }
    } else {
        std::bitset<kNumHeroes> AvailableHeroesMask =
            readPackedBits<kNumHeroes>(infile);
        m_availableHeroes = AvailableHeroesMask;
    }

    m_placeholders.clear();
    if (iVersion != MAP_FORMAT_RESTORATION_OF_ERATHIA) {
        unsigned int count = readLittleEndianValue<unsigned int>(infile);
        while (count--)
            m_placeholders.push_back(
                (THeroID)(readValue<unsigned char>(infile)));
    }

    m_heroPlayerSetups.clear();
    if (iVersion != MAP_FORMAT_RESTORATION_OF_ERATHIA
        && iVersion != MAP_FORMAT_ARMAGEDDONS_BLADE) {
        unsigned int count = readValue<unsigned char>(infile);
        while (count > 0) {
            int heroKey = readValue<unsigned char>(infile);

            // The portrait byte is tested against the 0xff sentinel in
            // place, with no pre-25 remap, so the decode is spelled here.
            int portrait = readValue<unsigned char>(infile);
            if (static_cast<unsigned char>(portrait) == g_savedHeroNone)
                portrait = -1;

            std::string heroName = readLengthPrefixedString(infile);
            std::bitset<kNumPlayers> availability = readPackedBits<kNumPlayers>(infile);

            m_heroPlayerSetups.insert(
                std::pair<const int, type_map_hero_info>(
                    heroKey,
                    type_map_hero_info(portrait, heroName, availability)));
            --count;
        }
    }

    if (infile->read(padding, sizeof(padding)) < sizeof(padding))
        return -1;
    return 0;
}

type_map_hero_info::type_map_hero_info(int portrait, std::string name,
                                      std::bitset<kNumPlayers> availability)
    : m_portrait(portrait), m_name(name), m_players(availability)
{
}

// The available-hero bitset controls the live availability bytes, explicit
// per-player hero masks override the all-player default, and artifact
// victory conditions reserve their target before random artifact placement
// starts.
void game::applyMapHeaderAvailability()
{
    for (int heroId = 0; heroId < kNumHeroes; ++heroId) {
        if (sMapHeader.m_availableHeroes.test(heroId))
            heroAllocInfo[heroId] = -1;
        else
            heroAllocInfo[heroId] = hero::HERO_AVAILABILITY_TAVERN_POOL;
    }

    for (std::map<int, type_map_hero_info>::iterator it =
             sMapHeader.m_heroPlayerSetups.begin();
         it != sMapHeader.m_heroPlayerSetups.end(); ++it) {
        std::bitset<kNumPlayers> allPlayers = ~std::bitset<kNumPlayers>();
        if (it->second.m_players != allPlayers)
            m_heroPoolMap[it->first] = it->second.m_players;
    }

    if (sMapHeader.m_victoryCondition.Type == eVCAquireArtifact
        || sMapHeader.m_victoryCondition.Type
               == eVCTransportArtifact) {
        m_artifactDisabled[sMapHeader.m_victoryCondition.ArtifactNum] = 1;
    }
}

int NewSMapHeader::Save(TAbstractFile* outfile)
{
    char enum_buffer;
    int count;
    int i;
    unsigned char uchar_buffer;
    char char_buffer;
    char bool_buffer;
    signed char sbyte_buffer;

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

    if (game::saveString(outfile, Name) < 0)
        return -1;
    if (game::saveString(outfile, Description) < 0)
        return -1;

    enum_buffer = iDifficulty;
    count = outfile->write(&enum_buffer, sizeof(enum_buffer));
    if (count < sizeof(enum_buffer))
        return -1;

    writeValue<char>(outfile, m_maxHeroLevel);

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

        writeValue<unsigned short>(outfile,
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
        if (outfile->write(&sbyte_buffer, sizeof(sbyte_buffer))
            < sizeof(sbyte_buffer))
            return -1;

        if (PlayerSlotAttributes[i].nonRandomHeroId != eHeroNone) {
            sbyte_buffer = PlayerSlotAttributes[i].nonRandomHeroCustomPortrait;
            if (outfile->write(&sbyte_buffer, sizeof(sbyte_buffer))
                < sizeof(sbyte_buffer))
                return -1;

            std::string s(PlayerSlotAttributes[i].nonRandomHeroCustomName);
            if (game::saveString(outfile, s) < 0)
                return -1;
        }
    }

    char_buffer = m_victoryCondition.Type;
    if (outfile->write(&char_buffer, sizeof(char_buffer))
        < sizeof(char_buffer))
        return -1;
    if (m_victoryCondition.Type != eVCNone)
        saveVictoryCondition(char_buffer, outfile);

    char_buffer = m_lossCondition.Type;
    if (outfile->write(&char_buffer, sizeof(char_buffer))
        < sizeof(char_buffer))
        return -1;

    if (m_lossCondition.Type != eLCNone)
        saveLossCondition(char_buffer, outfile);

    char_buffer = numTeams;
    if (outfile->write(&char_buffer, sizeof(char_buffer))
        < sizeof(char_buffer))
        return -1;
    if (numTeams) {
        if (outfile->write(teamInfo, sizeof(teamInfo)) < sizeof(teamInfo))
            return -1;
    }

    writeValue<unsigned char>(outfile, m_heroPlayerSetups.size());
    for (std::map<int, type_map_hero_info>::iterator it =
             m_heroPlayerSetups.begin();
         it != m_heroPlayerSetups.end(); ++it) {
        writeValue<char>(outfile, it->first);
        const type_map_hero_info& info = it->second;
        writeValue<char>(outfile, info.m_portrait);

        count = info.m_name.length();
        writeValue<int>(outfile, LITTLE_ENDIAN_LONG(count));
        outfile->write(info.m_name.c_str(), info.m_name.length());

        writePackedBits(outfile, info.m_players);
    }

    return 0;
}

int NewSMapHeader::Load(TAbstractFile* infile, int saveVersion)
{
    char enum_buffer;
    int count;
    int i;
    unsigned char uchar_buffer;
    char bool_buffer;
    int x;

    if (infile->read(&iVersion, sizeof(iVersion)) < sizeof(iVersion))
        return -1;

    if (infile->read(&bool_buffer, sizeof(bool_buffer)) < sizeof(bool_buffer))
        return -1;
    IsPlayable = bool_buffer != 0;

    if (infile->read(&Size, sizeof(Size)) < sizeof(Size))
        return -1;

    if (infile->read(&bool_buffer, sizeof(bool_buffer)) < sizeof(bool_buffer))
        return -1;
    HasTwoLayers = bool_buffer != 0;

    count = game::loadString(infile, Name);
    if (count < 0)
        return -1;
    count = game::loadString(infile, Description);
    if (count < 0)
        return -1;

    if (infile->read(&enum_buffer, sizeof(enum_buffer)) < sizeof(enum_buffer))
        return -1;
    iDifficulty = enum_buffer;

    if (saveVersion >= g_saveVersionMaxHeroLevel) {
        m_maxHeroLevel = readValue<char>(infile);
    } else {
        m_maxHeroLevel = 0;
    }

    numPlayers = minNumHumanPlayers = maxNumHumanPlayers = 0;

    for (i = 0; i < kNumPlayers; ++i) {
        if (infile->read(&bool_buffer, sizeof(bool_buffer)) < sizeof(bool_buffer))
            return -1;
        PlayerSlotAttributes[i].CanBeHuman = bool_buffer != 0;

        if (infile->read(&bool_buffer, sizeof(bool_buffer)) < sizeof(bool_buffer))
            return -1;
        PlayerSlotAttributes[i].CanBeComputer = bool_buffer != 0;

        if (infile->read(&enum_buffer, sizeof(enum_buffer)) < sizeof(enum_buffer))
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

        if (saveVersion < g_saveVersionWideAlignments) {
            PlayerSlotAttributes[i].legal_alignments =
                readValue<unsigned char>(infile);
        } else {
            PlayerSlotAttributes[i].legal_alignments =
                readLittleEndianValue<unsigned short>(infile);
        }

        if (infile->read(&bool_buffer, sizeof(bool_buffer)) < sizeof(bool_buffer))
            return -1;
        PlayerSlotAttributes[i].HasRandomAlignment = bool_buffer != 0;

        if (infile->read(&bool_buffer, sizeof(bool_buffer)) < sizeof(bool_buffer))
            return -1;
        PlayerSlotAttributes[i].GenerateHero = bool_buffer != 0;

        if (PlayerSlotAttributes[i].GenerateHero) {
            if (infile->read(&uchar_buffer, sizeof(uchar_buffer))
                < sizeof(uchar_buffer))
                return -1;
            PlayerSlotAttributes[i].CastleLoc.x = uchar_buffer;
            if (infile->read(&uchar_buffer, sizeof(uchar_buffer))
                < sizeof(uchar_buffer))
                return -1;
            PlayerSlotAttributes[i].CastleLoc.y = uchar_buffer;
            if (infile->read(&uchar_buffer, sizeof(uchar_buffer))
                < sizeof(uchar_buffer))
                return -1;
            PlayerSlotAttributes[i].CastleLoc.z = uchar_buffer;
        }

        PlayerSlotAttributes[i].nonRandomHeroId =
            static_cast<THeroID>(loadHeroId(infile, saveVersion));
        if (PlayerSlotAttributes[i].nonRandomHeroId != eHeroNone) {
            std::string strTemp;
            PlayerSlotAttributes[i].nonRandomHeroCustomPortrait =
                static_cast<THeroID>(loadHeroId(infile, saveVersion));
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

    if (infile->read(&x, sizeof(unsigned char)) < sizeof(unsigned char))
        return -1;
    m_victoryCondition.Type = x;
    m_victoryCondition.GameWon = false;
    m_victoryCondition.playerWinner = -1;
    if (static_cast<unsigned char>(x) != g_savedConditionNone)
        loadVictoryCondition(x, infile, saveVersion);

    if (infile->read(&x, sizeof(unsigned char)) < sizeof(unsigned char))
        return -1;
    m_lossCondition.Type = x;
    m_lossCondition.GameLost = false;
    m_lossCondition.playerLoser = -1;
    if (static_cast<unsigned char>(x) != g_savedConditionNone)
        loadLossCondition(x, infile, saveVersion);

    if (infile->read(&x, sizeof(unsigned char)) < sizeof(unsigned char))
        return -1;
    numTeams = x;
    if (numTeams) {
        if (infile->read(teamInfo, sizeof(teamInfo))
            < sizeof(teamInfo))
            return -1;
    } else {
        for (i = 0; i < kNumPlayers; ++i)
            teamInfo[i] = i;
    }

    m_heroPlayerSetups.clear();
    if (saveVersion < g_saveVersionCustomHeroSetups)
        return 0;

    unsigned int setupCount = readValue<unsigned char>(infile);
    while (setupCount > 0) {
        int heroKey = readValue<unsigned char>(infile);

        int portrait = readValue<unsigned char>(infile);
        if (static_cast<unsigned char>(portrait) == g_savedHeroNone)
            portrait = -1;

        std::string strTemp = readLengthPrefixedString(infile);
        std::bitset<kNumPlayers> availability =
            saveVersion >= g_saveVersionCustomHeroAvailability
                ? readPackedBits<kNumPlayers>(infile)
                : ~std::bitset<kNumPlayers>();

        m_heroPlayerSetups.insert(
            std::pair<const int, type_map_hero_info>(
                heroKey, type_map_hero_info(portrait, strTemp, availability)));
        --setupCount;
    }

    return 0;
}

int NewSMapHeader::Get(const char* path, const char* filename,
                       int campaignMap)
{
    std::string fullPath(path);
    fullPath += "\\";
    fullPath += filename;

    try {
        TGzFile infile(
            fullPath.c_str(),
            "rb");
        int hr = Read(&infile, campaignMap);
        if (hr < 0)
            return -1;
    } catch (const TGzFile::TOpenFailure&) {
        return -1;
    }
    return 0;
}

int __fastcall NewSMapHeader::readString(TAbstractFile* infile, std::string& s)
{
    int count;
    int size;

    count = infile->read(&size, sizeof(size));
    if (count < sizeof(size))
        return -1;

    if (size > 0 && size < 0xffff) {
        char* instr = new char[size + 1];
        memset(instr, 0, size + 1);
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

void game::ClaimTown(int townId, int newPlayerOwner, bool bIsRemoteMove, bool check_end_game)
{
    town* thisTown = &townPool[townId];
    long old_owner = thisTown->playerOwner;
    long i;
    if (old_owner == newPlayerOwner)
        return;

    if (!gbInNewGameSetup && !bIsRemoteMove)
        record_claim_town(townId, newPlayerOwner);

    thisTown->bIsGrouped = 0;

    if (!bIsRemoteMove) {
        for (i = 0; i < generatorPool.size(); i++) {
            if (generatorPool[i].get_owner() == old_owner
                || generatorPool[i].get_owner() == newPlayerOwner)
                generatorPool[i].remove_bonus();
        }
    }

    if (thisTown->playerOwner != -1) {
        if (IsComputerTeam(GetTeam(thisTown->playerOwner))
            && IsHumanTeam(GetTeam(newPlayerOwner)))
            thisTown->builtThisTurn = 0;
        gpGame->GetTown(townId)->Deallocate();
    }

    thisTown->playerOwner = newPlayerOwner;
    if (bIsRemoteMove)
        return;

    thisTown->get_army().Initialize();
    if (thisTown->playerOwner != -1) {
        player[newPlayerOwner].towns[player[newPlayerOwner].numTowns] =
            static_cast<char>(townId);
        player[newPlayerOwner].numTowns++;

        if (check_end_game
            && sMapHeader.m_victoryCondition.IsTownCaptureTarget(thisTown)
            && sMapHeader.m_victoryCondition.CheckForTownCaptureWin())
            ::CheckEndGame(0);

        SetVisibility(townPool[townId].mapX, townPool[townId].mapY,
                      townPool[townId].mapZ, newPlayerOwner, 5, false);

        if (thisTown->townType == TOWN_TOWER) {
            if (thisTown->HasBuilding(EXTRA_0_ID, false))
                gpGame->SetVisibility(thisTown->mapX, thisTown->mapY,
                                      thisTown->mapZ, newPlayerOwner,
                                      20, false);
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

void game::ClaimMine(int mineId, int newPlayerOwner, type_action_type action_type)
{
    mine& current_mine = minePool[mineId];
    type_point location(current_mine.mapX, current_mine.mapY,
                        current_mine.mapZ);

    if (action_type == const_normal_action)
        record_claim_mine(mineId, newPlayerOwner);

    current_mine.playerOwner = newPlayerOwner;
    if (newPlayerOwner != -1)
        SetVisibility(location.x, location.y, location.z,
                      newPlayerOwner, 3, false);

    if (action_type && sMapHeader.m_victoryCondition.CheckForFlaggedMineWin())
        CheckEndGame(0);
}

void game::ClaimGenerator(int generatorId, int newPlayerOwner)
{
    generator& current_generator = generatorPool[generatorId];
    SendMapChange(&CMCClaimGenerator(generatorId, newPlayerOwner));

    current_generator.set_owner(newPlayerOwner);
    if (newPlayerOwner != -1) {
        type_point location(current_generator.mapX, current_generator.mapY,
                            current_generator.mapZ);
        SetVisibility(location.x, location.y, location.z,
                      newPlayerOwner, 3, false);
    }

    if (sMapHeader.m_victoryCondition.CheckForFlaggedGeneratorWin()) {
        CheckEndGame(0);
    }
}

void game::ClaimGarrison(int garrisonId, int newPlayerOwner)
{
    garrison& current_garrison = garrisonPool[garrisonId];
    type_point location(current_garrison.mapX, current_garrison.mapY,
                        current_garrison.mapZ);
    SendMapChange(&CMCClaimGarrison(garrisonId, newPlayerOwner));

    current_garrison.playerOwner = newPlayerOwner;
    if (newPlayerOwner != -1)
        SetVisibility(location.x, location.y, location.z,
                      newPlayerOwner, 3, false);
}

void game::ClaimShipyard(type_point location, int newPlayerOwner)
{
    NewmapCell* cell = worldMap.cell(location.x, location.y, location.z);
    hero* this_hero = NULL;
    if (cell->type == HERO) {
        this_hero = gpGame->GetHero(cell->extraInfo);
        this_hero->restore_cell();
    }

    if (cell->shipyard_info.owner != newPlayerOwner) {
        if (cell->shipyard_info.owner >= 0) {
            playerData* current_player = &player[cell->shipyard_info.owner];
            long i = 0;
            while (i < current_player->shipyards.size()) {
                if (current_player->shipyards[i] == location)
                    break;
                ++i;
            }
            if (i < current_player->shipyards.size())
                current_player->shipyards.erase(
                    current_player->shipyards.begin() + i);
        }

        if (newPlayerOwner >= 0) {
            SetVisibility(location.x, location.y, location.z,
                          newPlayerOwner, 3, false);
            player[newPlayerOwner].shipyards.push_back(location);
        }

        cell->shipyard_info.owner = newPlayerOwner;
        SendMapChange(&CMCClaimShipYard(location, newPlayerOwner));
    }

    if (this_hero) {
        this_hero->obscure_cell();
    }
}

void game::ViewArmy(armyGroup& group, int iarmy, const hero* this_hero,
                    const town* this_town, int x, int y,
                    bool show_dismiss, bool isQuickView)
{
    TCreatureType armyType = group.armies[iarmy];
    const int numTroops = group.numTroops[iarmy];
    unsigned char hasAngelicAlliance = 0;
    TCreatureType UpgradeToType = eCreatureNone;

    if (this_town && getAlignment(armyType) == this_town->townType) {
        for (int i = DWELLING_0_ID; i <= DWELLING_6_ID; ++i) {
            if (gDwellingType[this_town->townType][i - DWELLING_0_ID]
                    == armyType
                && this_town->HasBuilding(town::UpgradedDwellingID(i), true)) {
                UpgradeToType = upgradedCreatureType(armyType);
                break;
            }
        }
    }

    if (this_hero) {
        const THeroSpecificAbility& ability =
            akHeroSpecificAbilities[this_hero->id];
        if (ability.m_type == eHeroAbilityCreatureUpgrade) {
            if (armyType == ability.m_creature
                || armyType == upgradedCreatureType(ability.m_creature)
                || armyType == ability.m_upgradeAlternateSubject
                || armyType == upgradedCreatureType(ability.m_upgradeAlternateSubject))
                UpgradeToType = ability.m_upgradeResult;
        }
    }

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

    TViewArmyWindow* view_army_window = new TViewArmyWindow(
        &group, iarmy, this_hero, this_town, x, y, UpgradeToType, show_dismiss,
        !isQuickView, hasAngelicAlliance);
    if (isQuickView) {
        view_army_window->QuickView();
    } else {
        view_army_window->DoModal();
        switch (gpWindowManager->dialogReturn) {
        case TViewArmyWindow::DISMISS_ID:
            group.Dismiss(iarmy);
            break;
        case TViewArmyWindow::UPGRADE_ID: {
            long upgrade_cost[NUM_RESOURCES];
            get_upgrade_cost(armyType, UpgradeToType, numTroops, upgrade_cost);
            for (int i = 0; i < NUM_RESOURCES; i++)
                gpCurPlayer->resources[i] -= upgrade_cost[i];
            group.armies[iarmy] = UpgradeToType;
            break;
        }
        }
    }
    delete view_army_window;
}

int game::GetRandomNumTroops(int whichMon)
{
    return Random(akCreatureTypeTraits[whichMon].wanderingLow,
                  akCreatureTypeTraits[whichMon].wanderingHigh);
}

void StartAITheme()
{
    char tempName[40];

    sprintf(tempName, "AITheme%d",
            Random(1, 3) - 1);
    gpSoundManager->StartMP3(tempName, 0, true);
}

void game::TurnOnAIMusic()
{
    StartAITheme();
    gpSoundManager->m_playSounds = 0;
}

void game::TurnOffAIMusic()
{
    gpSoundManager->m_playSounds = 1;
}

// The HoMM2 turn-transition skeleton plus Complete's victory-condition
// sweep, local-human turn timer, network-state transfer/retry and
// visiting/recruit hero refreshes. The owned hero is acquired directly,
// without getHero's -1 guard; the later recruit/garrison refreshes use
// getHero.
void game::NextPlayer()
{
    int iToWho;
    int iHumans;
    int i;
    bool last_was_human;
    int giCurPlayerSave;
    bool weekSave;

    sMapHeader.m_victoryCondition.CheckForArtifactWin();
    sMapHeader.m_victoryCondition.CheckForTotalCreatures();
    sMapHeader.m_victoryCondition.CheckForTotalResources();
    sMapHeader.m_victoryCondition.CheckForUpgradedTown();
    sMapHeader.m_victoryCondition.CheckForGrailBuildingWin();
    CheckEndGame(0);
    if (gbGameOver)
        return;

    giCurPlayerSave = giCurPlayer;

    for (i = 0; i < 2; ++i) {
        int recruitId = gpCurPlayer->recruits[i];
        if (recruitId != -1)
            heroPool[recruitId].flags &= ~hero::HERO_FLAG_FLED_TO_TAVERN;
    }

    if (gpCurPlayer->IsLocalHuman())
        g_turnDuration.Clear();
    iCurHourGlassPhase = 0;

    if (gpCurPlayer->IsLocalHuman() && gConfig.AutoSave) {
        iHumans = 0;
        for (i = 0; i < kNumPlayers; ++i) {
            if (!playerDead[i] && IsHuman(i))
                ++iHumans;
        }
        gpAdvManager->DrawRolloverText(
            const_cast<char*>((*GameText)[GENERAL_TEXT_AUTOSAVING]));
        SaveGame((*GameText)[GENERAL_TEXT_AUTOSAVE_NAME], true, false, true, false);
        gpAdvManager->DrawRolloverText(
            "");
    }

    if (gpGame->player[giCurPlayer].iDeathCountDown > 0)
        --gpGame->player[giCurPlayer].iDeathCountDown;
    gpAdvManager->DeactivateCurrTown(false);
    gpAdvManager->DeactivateCurrHero(false);

    last_was_human = player[giCurPlayer].IsHuman();
    weekSave = false;
    do {
        while (++giCurPlayer < kNumPlayers) {
            if (!playerDead[giCurPlayer]
                && static_cast<unsigned char>(
                       player[giCurPlayer].IsHuman())
                       == last_was_human)
                break;
        }
        if (giCurPlayer == kNumPlayers) {
            last_was_human = !last_was_human;
            if (last_was_human) {
                weekSave = true;
                PerDay();
                if (gbRemoteOn) {
                    sMapHeader.m_lossCondition.CheckForTimeLimitExpired();
                    ::CheckEndGame(0);
                    if (gbGameOver)
                        return;
                }
            }
            giCurPlayer = -1;
        }
    } while (giCurPlayer == -1);

    if (gbGoSolo && weekSave
        && (!gbRemoteOn || giNumHumanPlayers == 1)) {
        gpAdvManager->DrawRolloverText(
            const_cast<char*>((*GameText)[GENERAL_TEXT_AUTOSAVING]));
        SaveGame((*GameText)[GENERAL_TEXT_AUTOSAVE_NAME], true, false, true, false);
        gpAdvManager->DrawRolloverText(
            "");

        int save = gbRemoteOn;
        gbRemoteOn = 1;
        gbGoSolo = false;
        NormalDialogTimeOut(
            (*GameText)[GENERAL_TEXT_PRESS_ESC_TO_CANCEL_SOLO_MODE],
            NORMAL_DIALOG_YESNO, 2000, -1, -1, -1, 0, -1, 0, -1, -1, 0);
        gbRemoteOn = save;
        if (gpWindowManager->dialogReturn == DIALOG_RETURN_DECLINE) {
            gpGame->player[giSoloPos].isHuman = true;
            gpGame->player[giSoloPos].isLocal = true;
            gbGoSolo = false;
            giCurWatchPlayerBit = 1 << giSoloPos;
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
    for (i = 0; i < 2; ++i) {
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
        gpMouseManager->SetPointer(2, mouseManager::DEFAULT_SET);
        gpAdvManager->HideRoute(1, 0, 1);
        TurnOnAIMusic();
        SetNoDialogMenus(0);
        gpAdvManager->OverrideBottomView(advManager::BVTYPE_HOLD, -1);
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
            int save = gpGame->TransmitSaveGame(iToWho, 0, true, makeOrig);
            if (!save && gbPlayerDrop) {
                giCurPlayer = giCurPlayerSave;
                gbPlayerDrop = false;
                gpCurPlayer = &gpGame->player[giCurPlayer];
                giCurPlayerBit = 1 << giCurPlayer;
                NextPlayer();
                return;
            }
            gpAdvManager->UpdateRadar(true, true, false, false, false);
            g_playerTurn = giCurPlayer;
        }
        gpAdvManager->OverrideBottomView(advManager::BVTYPE_NONE, -1);
    } else {
        SetNoDialogMenus(1);
        gpInputManager->Flush();
        giCurWatchPlayerBit = giCurPlayerBit;
        giCurWatchPlayer = giCurPlayer;

        if (gbBlackoutPlayer && giNumHumanPlayers > 1) {
            char textBuffer[256];
            sprintf(textBuffer, (*GameText)[
                        GENERAL_TEXT_PLAYER_TURN_FORMAT],
                    gpCurPlayer->GetName());
            WaitForPlayer(textBuffer, giCurPlayer);
        }

        if (gpCurPlayer->IsLocalHuman()
            || (gbRemoteOn && gpCurPlayer->IsHuman())) {
            CancelComputerScreen();
        }
    }

    if (gpCurPlayer->IsLocalHuman())
        g_turnDuration.Start();
    DoNewTurn();
    if (gpCurPlayer->IsLocalHuman())
        gpAdvManager->ForceNewHover();
}

int game::ComputeDailyGold(int iWhichPlayer, bool include_silo)
{
    const playerData& p = player[iWhichPlayer];
    int iGold = 0;
    int i;

    for (i = 0; i < minePool.size(); ++i) {
        if (minePool[i].playerOwner == iWhichPlayer && minePool[i].type == GOLD)
            iGold += 1000;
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
        if (sSetup.difficulty == g_gameDifficultyEasy)
            iGold = static_cast<int>(iGold * 0.75);
        if (sSetup.difficulty == g_gameDifficultyExpert)
            iGold = static_cast<int>(iGold * 1.25);
        if (sSetup.difficulty == g_gameDifficultyImpossible)
            iGold = static_cast<int>(iGold * 1.5);
    }

    if (sSetup.handicap[iWhichPlayer] == NEW_MAP_HANDICAP_MILD)
        return static_cast<int>(iGold * 0.85);
    if (sSetup.handicap[iWhichPlayer] == NEW_MAP_HANDICAP_SEVERE)
        return static_cast<int>(iGold * 0.7);
    return iGold;
}

bool game::GrowCoverOfDarkness()
{
    bool changed = false;
    for (int i = 0; i < townPool.size(); ++i) {
        if (townPool[i].townType == TOWN_NECROPOLIS
            && townPool[i].HasBuilding(SPECIAL_BUILDING_ID, false)) {
            gpGame->ResetVisibility(townPool[i].mapX, townPool[i].mapY,
                                    townPool[i].mapZ, townPool[i].playerOwner,
                                    20);
            changed = true;
        }
    }
    return changed;
}

void game::ResetAllPlayerVisibility()
{
    int i;
    for (i = 0; i < kNumHeroes; ++i) {
        if (heroPool[i].playerOwner != -1) {
            SetVisibility(heroPool[i].mapX, heroPool[i].mapY, heroPool[i].mapZ,
                          heroPool[i].playerOwner, heroPool[i].GetVisibility(), false);
        }
    }

    for (i = 0; i < townPool.size(); ++i) {
        int range = 5;
        if (townPool[i].townType == TOWN_TOWER
            && townPool[i].HasBuilding(EXTRA_0_ID, false)) {
            range = 20;
        }

        if (townPool[i].playerOwner != -1) {
            SetVisibility(townPool[i].mapX, townPool[i].mapY, townPool[i].mapZ,
                          townPool[i].playerOwner, range, false);
            if (day == 1 && week == 1 && month == 1
                && townPool[i].townType == TOWN_TOWER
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
        if (minePool[i].playerOwner != -1) {
            SetVisibility(minePool[i].mapX, minePool[i].mapY, minePool[i].mapZ,
                          minePool[i].playerOwner, 3, false);
        }
    }

    for (i = 0; i < generatorPool.size(); ++i) {
        if (generatorPool[i].get_owner() != -1) {
            SetVisibility(generatorPool[i].mapX, generatorPool[i].mapY,
                          generatorPool[i].mapZ, generatorPool[i].get_owner(),
                          3, false);
        }
    }

    for (i = 0; i < garrisonPool.size(); ++i) {
        if (garrisonPool[i].playerOwner != -1) {
            SetVisibility(garrisonPool[i].mapX, garrisonPool[i].mapY,
                          garrisonPool[i].mapZ, garrisonPool[i].playerOwner,
                          3, false);
        }
    }

    for (int z = 0; z < gpGame->GetNumMapLevels(); ++z) {
        for (int y = 0; y < MAP_HEIGHT; ++y) {
            for (int x = 0; x < MAP_WIDTH; ++x) {
                NewmapCell* tempCell = gpGame->worldMap.cell(x, y, z);
                ShipyardInfo* shipyardInfo = static_cast<ShipyardInfo*>(
                    static_cast<void*>(&tempCell->extraInfo));
                if (tempCell->is_trigger && tempCell->type == SHIPYARD
                    && shipyardInfo->owner != -1) {
                    SetVisibility(x, y, z, shipyardInfo->owner, 3, false);
                }
            }
        }
    }
}

void game::PerDay()
{
    // The Mystic Pond's rare resources.
    static const int resources[4] = {
        MERCURY, SULFUR, CRYSTAL, GEMS
    };
    ++day;
    if (!gbGameOver) {
        if (day > DAY_OF_WEEK_SUNDAY) {
            day = 1;
            PerWeek();
        }
        if (static_cast<unsigned short>(week) > 4) {
            week = 1;
            PerMonth();
        }
    }

    int i;
    for (i = 0; i < townPool.size(); ++i) {
        if (gpGame->sSetup.difficulty >= 2
            || is_human_ally(townPool[i].playerOwner)
            || !TownAlreadyBuiltOn(i)) {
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
        currHero.identifyLevel = eMasteryInvalid;
        currHero.dWalkSpellsCast = 0;
    }

    if (GrowCoverOfDarkness())
        ResetAllPlayerVisibility();

    if (day == 1) {
        for (long town_id = 0; town_id < townPool.size(); ++town_id) {
            town& current_town = townPool[town_id];
            if (current_town.townType == TOWN_RAMPART
                && current_town.HasBuilding(SPECIAL_BUILDING_ID, true)) {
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
            long (&production)[NUM_RESOURCES] = player[i].ai.turnProductionResource;
            long (&resources)[NUM_RESOURCES] = player[i].resources;
            for (int j = 0; j < NUM_RESOURCES; ++j)
                resources[j] += production[j];
        }
    }

    if (sMapHeader.m_victoryCondition.CheckForTotalResources())
        CheckEndGame(0);

    for (i = 0; i < kNumHeroes; ++i) {
        hero& currHero = heroPool[i];
        int iMaxMana = currHero.GetMaxMana();
        if (currHero.IsWieldingArtifact(eArtifactWizardsWell)) {
            if (iMaxMana > currHero.mana)
                currHero.mana = iMaxMana;
        } else {
            int iTempMana = currHero.mana;
            iTempMana += currHero.GetMysticismBonus();
            if (iTempMana > iMaxMana)
                iTempMana = iMaxMana;
            if (iTempMana > currHero.mana)
                currHero.mana = iTempMana;
        }
    }

    for (i = 0; i < townPool.size(); ++i) {
        town* currTown = GetTown(i);
        if (currTown->HasBuilding(MAGE_GUILD_ID, true)) {
            if (currTown->occupyingHero != -1) {
                hero* currHero = GetHero(currTown->occupyingHero);
                int iMaxMana = currHero->GetMaxMana();
                if (iMaxMana > currHero->mana)
                    currHero->mana = static_cast<short>(iMaxMana);
            }
            if (currTown->garrisonHero != -1) {
                hero* currHero = GetHero(currTown->garrisonHero);
                int iMaxMana = currHero->GetMaxMana();
                if (iMaxMana > currHero->mana)
                    currHero->mana = static_cast<short>(iMaxMana);
            }
        }
    }

    bGrailAsked = false;
}

void game::clear_recruits(THeroID recruits[2])
{
    hero* old_hero;
    THeroID hero_id;
    long recruit;

    for (recruit = 0; recruit < 2; ++recruit) {
        hero_id = recruits[recruit];
        if (hero_id >= 0) {
            old_hero = GetHero(hero_id);
            if (old_hero->flags & hero::HERO_FLAG_FLED_TO_TAVERN)
                continue;
            heroAllocInfo[hero_id] = -1;
            recruits[recruit] = eHeroNone;
        }
    }
}

// Retail bug: with no free hero of the class the result is kNumHeroes, not
// eHeroNone, and set_weekly_recruits (the tutorial's only caller) tests for -1:
// it would store 156 as the recruit and write heroAllocInfo[156].
static THeroID get_new_hero(THeroClass hero_class)
{
    THeroID hero_id = THeroID(0);
    for (; hero_id < kNumHeroes; hero_id = THeroID(hero_id + 1)) {
        if (gpGame->GetHero(hero_id)->hero_class == hero_class
            && gpGame->heroAllocInfo[hero_id] == -1)
            return hero_id;
    }
    return hero_id;
}

// The local artifact is built with the TArtifact constructor.
void game::set_weekly_recruits(int playerPos)
{
    playerData* pPlayer = &player[playerPos];
    hero* new_hero;
    THeroClass excluded;
    type_artifact artifact(eArtifactNone);
    long i;
    THeroID hero_id;
    long recruit;

    for (recruit = 0; recruit < 2; ++recruit) {
        if (pPlayer->recruits[recruit] >= 0)
            continue;

        if (pPlayer->recruits[1 - recruit] < 0)
            excluded = kNumHeroClasses;
        else
        {
            excluded = GetHero(pPlayer->recruits[1 - recruit])->hero_class;
        }

        if (is_tutorial
            && static_cast<unsigned short>(week) <= 2) {
            if (week == 1) {
                hero_id = get_new_hero(eClassCleric);
            } else if (recruit == 0) {
                hero_id = get_new_hero(eClassPagan);
            } else {
                hero_id = get_new_hero(eClassHeretic);
            }
        } else {
            hero_id = GetNewHeroId(
                playerPos, excluded, recruit == 0, kNumHeroClasses);
        }

        pPlayer->recruits[recruit] = hero_id;
        if (hero_id == eHeroNone)
            continue;

        heroAllocInfo[hero_id] = hero::HERO_AVAILABILITY_TAVERN_POOL;
        new_hero = GetHero(hero_id);
        i = HERO_BACKPACK_CAPACITY;
        while (i--) {
            artifact = new_hero->get_backpack(i);
            if (artifact.type != eArtifactNone
                && new_hero->equip_artifact(artifact, -1))
                new_hero->remove_backpack_artifact(i);
        }

        new_hero->mana = static_cast<short>(new_hero->GetMaxMana());
        SetRandomHeroArmies(hero_id, 0, false);
    }
}

void game::replace_recruit(int playerPos, long recruitSlot)
{
    THeroClass otherClass = kNumHeroClasses;
    playerData* pPlayer = &player[playerPos];
    if (pPlayer->recruits[1 - recruitSlot] != eHeroNone)
    {
        otherClass = GetHero(pPlayer->recruits[1 - recruitSlot])->hero_class;
    }

    THeroID heroId = GetNewHeroId(playerPos, otherClass, false, kNumHeroClasses);
    pPlayer->recruits[recruitSlot] = heroId;
    if (heroId != eHeroNone) {
        heroAllocInfo[heroId] = hero::HERO_AVAILABILITY_TAVERN_POOL;
        heroPool[heroId].mana = static_cast<short>(heroPool[heroId].GetMaxMana());
        SetRandomHeroArmies(heroId, 0, true);
    }
}

void game::set_recruits()
{
    long i;
    for (i = 0; i < kNumPlayers; ++i)
        clear_recruits(player[i].recruits);
    for (i = 0; i < kNumPlayers; ++i) {
        if (playerDead[i])
            continue;
        set_weekly_recruits(i);
    }
}

void game::PerWeek()
{
    hero* obscuring_hero;
    int iAlign;
    TCreatureType alternate_bonus;
    long bonus_amount;
    int x;
    int y;
    int i;
    int z;
    TCreatureType bonus_creature;
    NewmapCell* map_cell;
    int iCount;
    int iIncrease;
    int luck_bonus;
    hero* currHero;

    bonus_creature = eCreatureNone;
    alternate_bonus = eCreatureNone;

    giWeekType = weekTypeNormal;
    giWeekTypeExtra = Random(0, sizeof(gWeekNames) / sizeof(gWeekNames[0]) - 1);
    bonus_amount = g_creatureWeekGrowthBonus;

    if (week != g_weeksPerMonth
        && Random(1, g_specialWeekRollMax) == 1) {
        giWeekType = weekTypeCreature;
        i = 0;

        for (iAlign = m_gameVersion ? eCreatureCatapult : eCreaturePixie;
             iAlign--;) {
            if (getAlignment(iAlign) != -1
                && akCreatureTypeTraits[iAlign].level >= 0)
                ++i;
        }

        i = rand() % i;
        for (iAlign = m_gameVersion ? eCreatureCatapult : eCreaturePixie;
             iAlign--;) {
            if (getAlignment(iAlign) != -1
                && akCreatureTypeTraits[iAlign].level >= 0) {
                if ((m_gameVersion
                     || iAlign == eCreatureAirElemental
                     || iAlign == eCreatureEarthElemental
                     || iAlign == eCreatureFireElemental
                     || iAlign == eCreatureWaterElemental
                     || akCreatureTypeTraits[iAlign].townType != TOWN_CONFLUX)
                    && i-- <= 0)
                    break;
            }
        }
        giWeekTypeExtra = iAlign;
        bonus_creature = TCreatureType(iAlign);
    }

    for (i = 0; i < townPool.size(); ++i) {
        if (townPool[i].townType == TOWN_INFERNO
            && townPool[i].HasBuilding(HOLY_GRAIL_ID, false)) {
            giWeekType = weekTypeInfernoGrail;
            bonus_creature = eCreatureImp;
            alternate_bonus = eCreatureFamiliar;
            bonus_amount = akCreatureTypeTraits[eCreatureImp].growthRate;
            giWeekTypeExtra = eCreatureImp;
            break;
        }
    }

    for (i = 0; i < townPool.size(); ++i)
        townPool[i].increase_population(
            bonus_creature, alternate_bonus, bonus_amount);

    for (i = 0; i < townPool.size(); ++i)
        townPool[i].ManaVortexFull = 1;

    ++week;

    set_recruits();

    for (i = 0; i < generatorPool.size(); ++i) {
        generator* currentGenerator = &generatorPool[i];
        currentGenerator->Grow(0);
    }

    for (z = 0; z < GetNumMapLevels(); ++z) {
        for (y = 0; y < MAP_HEIGHT; ++y) {
            for (x = 0; x < MAP_WIDTH; ++x) {
                map_cell = worldMap.cell(x, y, z);
                if (!map_cell->is_trigger)
                    continue;

                if (map_cell->type != HERO) {
                    obscuring_hero = NULL;
                } else {
                    obscuring_hero = GetHero(map_cell->extraInfo);
                    obscuring_hero->restore_cell();
                }

                switch (map_cell->type) {
                case MAGIC_SPRING:
                    map_cell->FillMagicSpring(true);
                    break;

                case MONSTER: {
                    if (!map_cell->monster_info.dont_grow) {
                        iCount = (map_cell->monster_info.qty << 4)
                                + map_cell->monster_info.m_growthRemainder;
                        iIncrease = iCount / 10;
                        iCount += iIncrease;
                        if (iCount > 64000)
                            iCount = 64000;
                        map_cell->monster_info.qty = iCount >> 4;
                        map_cell->monster_info.m_growthRemainder = iCount;
                    }
                    break;
                }

                case MYSTICAL_GARDEN: {
                    map_cell->FillGarden(Random(0, 1) ? GOLD : GEMS);
                    break;
                }

                case REFUGEE_CAMP: {
                    randomizeRefugeeCamp(map_cell);
                    break;
                }

                case WATER_WHEEL: {
                    map_cell->set_wheel_gold(1000);
                    break;
                }

                case WINDMILL: {
                    map_cell->set_windmill(EGameResource(Random(1, 5)), Random(3, 6));
                    break;
                }

                case FOUNTAIN_OF_FORTUNE: {
                    luck_bonus = Random(0, 3);
                    if (luck_bonus == 0)
                        map_cell->fountain_of_fortune_info.luck_bonus = -1;
                    else
                        map_cell->fountain_of_fortune_info.luck_bonus = luck_bonus;
                    break;
                }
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

void game::PerMonth()
{
    static const signed char giMonType[12] = {
        eCreatureSerpentFly, eCreatureGriffin, eCreatureCentaur,
        eCreatureGremlin, eCreatureHobgoblin, eCreatureGog,
        eCreatureTroglodyte, eCreatureHarpy, eCreatureLizardman,
        eCreaturePegasus, eCreatureWolfRider, eCreatureWight
    };
    const int NUM_CREATURE_MONTH_CREATURES = 14;
    int growth;
    int x;
    int y;
    int i;
    NewmapCell* tempCell;
    int z;
    int j;
    town* currTown;

    ++month;
    int monthRoll = Random(1, g_monthRollMax);
    if (giWeekType == weekTypeInfernoGrail) {
        giMonthType = g_monthEffectCreature;
        giMonthTypeExtra = eCreatureImp;
    } else if (monthRoll > g_monthNormalRollMax && !is_tutorial) {
        if (monthRoll <= g_monthCreatureRollMax) {
            giMonthType = g_monthEffectCreature;
            giMonthTypeExtra = giMonType[Random(0, sizeof(giMonType) / sizeof(giMonType[0]) - 1)];
        } else {
            giMonthType = g_monthEffectPlague;
        }
    } else {
        giMonthType = g_monthEffectNormal;
        giMonthTypeExtra = Random(0, sizeof(gMonthNames) / sizeof(gMonthNames[0]) - 1);
    }

    for (i = 0; i < townPool.size(); ++i) {
        // Quirk: `<=` runs j to 14, one past the fourteen dwelling slots;
        // get_growth_rate(14) asks for building id MAX_BUILDING_TYPE, which
        // is not a building, so that pass does nothing.
        for (j = 0; j <= NUM_CREATURE_MONTH_CREATURES; ++j) {
            currTown = GetTown(i);
            growth = currTown->get_growth_rate(j);
            if (growth > 0) {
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
                    currTown->population[j] >>= 1;
                }
            }
        }
    }

    if (giMonthType == g_monthEffectCreature) {
        for (z = 0; z < GetNumMapLevels(); ++z) {
            // Retail bug: y is bounded by the width and x by the height
            // (maps are square).
            for (y = 0; y < MAP_WIDTH; ++y) {
                for (x = 0; x < MAP_HEIGHT; ++x) {
                    tempCell = worldMap.cell(x, y, z);
                    if (!tempCell->is_trigger
                        && tempCell->Passable
                        && tempCell->GroundSet != eTerrainWater
                        && tempCell->GroundSet != eTerrainRock
                        && tempCell->type != EVENT
                        && Random(1, g_monthMonsterSpawnRollMax) == 1) {
                        InsertObject(x, y, z, RANDOM_MONSTER,
                                     giMonthTypeExtra, 0);
                        tempCell->monster_info.qty = 2 * GetRandomNumTroops(giMonthTypeExtra);
                        tempCell->monster_info.disposition =
                            Random(1, g_monthMonsterDispositionMax);
                    }
                }
            }
        }
        SetupAdjacentMons();
    }

    SetMarketArtifacts();
    gpAdvManager->CompleteDraw(false);
}

// Roll a creature id whose level falls in [minLevel, maxLevel], out of a
// bitset that starts all-ones and is punched down by the expansion and
// campaign filters.
//
// The width is 145, eCreatureCatapult: the traits table holds 150 rows but
// the last five are war machines, so the roll domain is every id below the
// first of them.
//
// m_gameVersion == 0 is the no-expansion map - everything from
// eCreaturePixie up is struck out. On an expansion map only the six
// Armageddon's Blade neutral specials go, plus, in a Shadow of Death
// campaign, the ten Conflux-exclusive creatures.
//
// The final scan has NO bound and no `count() == 0` guard. Transcribed
// faithfully.
TCreatureType game::GetRandomMonster(int minLevel, int maxLevel)
{
    int i;
    int curCount;
    int x;

    std::bitset<eCreatureCatapult> monsterOk;
    monsterOk.set();

    if (!m_gameVersion) {
        std::fill(bitset_iterator<eCreatureCatapult>(monsterOk) + eCreaturePixie,
                  bitset_iterator<eCreatureCatapult>(monsterOk, eCreatureCatapult),
                  false);
    } else {
        monsterOk[eCreatureAzureDragon] = false;
        monsterOk[eCreatureCrystalDragon] = false;
        monsterOk[eCreatureFaerieDragon] = false;
        monsterOk[eCreatureRustDragon] = false;
        monsterOk[eCreatureEnchanter] = false;
        monsterOk[eCreatureSharpshooter] = false;
        if (gbInCampaign
            && sCampaign.iCurrentCampaign >= CAMPAIGN_CRAG) {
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

    for (i = 0; i < eCreatureCatapult; ++i) {
        if (akCreatureTypeTraits[i].level < minLevel
            || akCreatureTypeTraits[i].level > maxLevel)
            monsterOk[i] = false;
    }

    curCount = Random(0, monsterOk.count() - 1);
    x = 0;
    for (;;) {
        if (monsterOk[x]) {
            if (curCount == 0)
                break;
            --curCount;
        }
        ++x;
    }
    return TCreatureType(x);
}

TArtifact game::GetRandomArtifactId(int ArtifactClass)
{
    int UnallocatedInClass;
    int TotalInClass;
    int curCount;
    int x;
    int i;

    TotalInClass = 0;
    UnallocatedInClass = 0;
    for (i = 0; i < kNumArtifacts; ++i) {
        if (!akArtifactTraits[i].m_disabled
            && (akArtifactTraits[i].m_class & ArtifactClass)) {
            ++TotalInClass;
            if (!m_artifactUsed[i])
                ++UnallocatedInClass;
        }
    }

    curCount = 0;
    if (UnallocatedInClass) {
        x = Random(0, UnallocatedInClass - 1);
        for (i = 0; i < kNumArtifacts; ++i) {
            if (!akArtifactTraits[i].m_disabled
                && (akArtifactTraits[i].m_class & ArtifactClass)
                && !m_artifactUsed[i]) {
                if (curCount == x)
                    break;
                ++curCount;
            }
        }
        m_artifactUsed[i] = 1;
        return TArtifact(i);
    } else {
        curCount = 0;
        for (i = 0; i < kNumArtifacts; ++i) {
            if (!akArtifactTraits[i].m_disabled
                && (akArtifactTraits[i].m_class & ArtifactClass)) {
                m_artifactUsed[i] = m_artifactDisabled[i];
                if (!m_artifactUsed[i])
                    ++curCount;
            }
        }
        if (curCount > 0)
            return GetRandomArtifactId(ArtifactClass);
        return GetRandomArtifactId(g_allRandomArtifactClasses);
    }
}

SpellID game::GetRandomSpell(const std::bitset<5> spellLevels)
{
    int UnallocatedInLevel = 0;
    int i;
    for (i = 0; i < kNumSpells; ++i) {
        if (spellLevels.test(akSpellTraits[i].m_level - 1)
            && akSpellTraits[i].m_school != const_invalid_school
            && !spellAllocInfo[i]) {
            ++UnallocatedInLevel;
        }
    }

    int curCount = 0;
    if (UnallocatedInLevel != 0) {
        int x = Random(0, UnallocatedInLevel - 1);
        for (i = 0; i < kNumSpells; ++i) {
            if (spellLevels.test(akSpellTraits[i].m_level - 1)
                && akSpellTraits[i].m_school != const_invalid_school
                && !spellAllocInfo[i]) {
                if (curCount == x)
                    break;
                ++curCount;
            }
        }
        spellAllocInfo[i] = 1;
        return SpellID(i);
    }

    curCount = 0;
    for (i = 0; i < kNumSpells; ++i) {
        if (spellLevels.test(akSpellTraits[i].m_level - 1)
            && akSpellTraits[i].m_school != const_invalid_school
            && !m_spellDisabledInfo[i]) {
            spellAllocInfo[i] = 0;
            ++curCount;
        }
    }
    if (curCount > 0)
        return GetRandomSpell(spellLevels);
    return eSpellNone;
}

SpellID game::GetRandomSpell(int level)
{
    std::bitset<5> spellLevels;
    spellLevels[level - 1] = true;
    return GetRandomSpell(spellLevels);
}

void game::RandomizeHeroPool()
{
    int heroIndex;
    for (heroIndex = 0; heroIndex < kNumHeroes; ++heroIndex) {
        heroPool[heroIndex].experience = Random(0, 50) + 40;
        SetRandomHeroArmies(heroIndex, 0, false);
        int mobility = heroPool[heroIndex].GetMobility();
        heroPool[heroIndex].currMobility = mobility;
        heroPool[heroIndex].maxMobility = mobility;
        heroPool[heroIndex].iLevelSeed =
            static_cast<unsigned char>(Random(1, 255));
        heroPool[heroIndex].lastWisdom = 0;
        heroPool[heroIndex].last_magic_school_level = 0;
    }
}

// The hero is subscripted directly, without getHero's -1 sentinel; the
// converting type_artifact constructor builds both war-machine artifacts.
// The original SetRandomHeroArmies public is QAAXHH_N: only minimal is
// Boolean.
void game::SetRandomHeroArmies(int iHero, int bCheat, bool minimal)
{
    armyGroup* current_army = &heroPool[iHero].heroArmy;
    const THeroTraits* traits = &akHeroTraits[iHero];

    if (gbInCampaign
        && iHero == eHeroSolmyr
        && sCampaign.iCurrentCampaign == CAMPAIGN_YOG
        && sCampaign.iCurMap) {
        traits = &akHeroTraits[eHeroYog];
    }

    long i;
    for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i) {
        current_army->armies[i] = eCreatureNone;
        current_army->numTroops[i] = 0;
    }

    current_army->armies[0] = traits->m_1stStack;
    current_army->numTroops[0] = Random(traits->m_1stStackLow,
                                        traits->m_1stStackHigh);
    if (minimal) {
        current_army->numTroops[0] = 1;
        return;
    }

    i = 1;
    if (Random(1, 100) <= 88 && traits->m_2ndStack != eCreatureNone) {
        if (traits->m_2ndStack == eCreatureBallista) {
            type_artifact artifact(eArtifactBallista);
            heroPool[iHero].GiveArtifact(artifact, 0, false);
        } else if (traits->m_2ndStack == eCreatureFirstAidTent) {
            type_artifact artifact(eArtifactFirstAidTent);
            heroPool[iHero].GiveArtifact(artifact, 0, false);
        } else {
            current_army->armies[i] = traits->m_2ndStack;
            current_army->numTroops[i] = Random(traits->m_2ndStackLow,
                                                traits->m_2ndStackHigh);
            ++i;
        }
    }

    if (Random(1, 100) <= 25 && traits->m_3rdStack != eCreatureNone) {
        current_army->armies[i] = traits->m_3rdStack;
        current_army->numTroops[i] = Random(traits->m_3rdStackLow,
                                            traits->m_3rdStackHigh);
    }
}

void game::InsertObject(int x, int y, int z, int objType, int objectIndex, int extraInfo)
{
    if (objType == RANDOM_MONSTER)
        objType = MONSTER;

    CObject Obj(static_cast<unsigned char>(x),
                   static_cast<unsigned char>(y),
                   static_cast<unsigned char>(z), 0, extraInfo);

    if (objType == TERRAIN_HOLE) {
        worldMap.setObjectType(
            &Obj, TERRAIN_HOLE, 0, worldMap.cell(x, y, z)->GroundSet);
    } else {
        worldMap.setObjectType(
            &Obj, objType, objectIndex, -1);
    }

    worldMap.Objects.push_back(Obj);
    worldMap.PlaceObject(worldMap.Objects.size() - 1, true);
}

const char* HoleSpriteFilenames[kNumTerrainTypes] = {
    "avlhold0.def", "avlhlds0.def", "avlholg0.def", "avlhlsn0.def",
    "avlhols0.def", "avlholr0.def", "avlholx0.def", "avlholl0.def", "", ""
};
const char* gTownSpriteNames[kNumTownTypes] = { "AVCcast0.def", "AVCramp0.def", "AVCtowr0.def", "AVCinft0.def", "AVCnecr0.def", "AVCdung0.def", "AVCstro0.def", "AVCftrt0.def", "AVChfor0.def" };
const char* gCastleSpriteNames[kNumTownTypes] = { "AVCcasx0.def", "AVCramx0.def", "AVCtowx0.def", "AVCinfx0.def", "AVCnecx0.def", "AVCdunx0.def", "AVCstrx0.def", "AVCftrx0.def", "AVChforx.def" };
const char* gCapitolSpriteNames[kNumTownTypes] = { "AVCcasz0.def", "AVCramz0.def", "AVCtowz0.def", "AVCinfz0.def", "AVCnecz0.def", "AVCdunz0.def", "AVCstrz0.def", "AVCforz0.def", "AVChforz.def" };

// The materializer ProcessRandomObjects hands each rolled cell. It CLONES
// the object's current CObjectType onto the back of objectTypes,
// overwrites the clone's .def name / type / extra for the concrete
// object, registers the new sprite, and re-points every map cell the
// object covers at the clone.
//
// The !is_trigger path reaches the tail with tempText UNINITIALIZED.
// Transcribed, not repaired.
//
// All three tail loops RE-READ their bounds - object_type's height and width
// are reloaded with movsx at each increment, and newCell->ObjectCellList.end()
// at the bottom of every iteration - and objectTypes.size() is recomputed at
// every match rather than hoisted. The sprite push_back goes through
// this->worldMap while CalculateCellExtra RELOADS gpGame.
void game::ConvertObject(NewmapCell* tempCell)
{
    char tempText[100];

    short objectToConvert = tempCell->object_type_index;
    CObject* object = &worldMap.Objects[objectToConvert];

    worldMap.ObjectTypes.push_back(worldMap.ObjectTypes[object->TypeID]);
    CObjectType* object_type = &worldMap.ObjectTypes.back();

    TAdventureObjectType type = NOTHING;
    if (tempCell->is_trigger) {
        type = tempCell->get_map_object();
        switch (type) {
        case RESOURCE:
            strcpy(tempText, gResourceSpriteFilenames[tempCell->objectIndex]);
            break;
        case ARTIFACT:
            sprintf(tempText, gArtifactSpritePrefix, tempCell->GetArtifactIndex());
            break;
        case MONSTER:
        case RANDOM_MONSTER:
            strcpy(tempText,
                   worldMap.findObjectType(MONSTER,
                                                  tempCell->objectIndex)
                       ->ImageName.c_str());
            tempCell->type = MONSTER;
            type = MONSTER;
            break;
        case RANDOM_TOWN:
        case TOWN: {
            town* thisTown = gpGame->GetTown(tempCell->get_map_extraInfo());
            if (thisTown->IsCapitol()) {
                strcpy(tempText, gCapitolSpriteNames[tempCell->objectIndex]);
            } else {
                if (thisTown->IsCastle())
                    strcpy(tempText, gCastleSpriteNames[tempCell->objectIndex]);
                else
                    strcpy(tempText, gTownSpriteNames[tempCell->objectIndex]);
            }
            break;
        }
        }
    }

    int oldType = object_type->Type;
    std::string& imageName = object_type->ImageName;
    imageName = tempText;
    object_type->Type = type;
    object_type->Extra = tempCell->objectIndex;
    CSprite* tempSprite =
        ResourceManager::GetSprite(object_type->ImageName.c_str());
    worldMap.Sprites.push_back(tempSprite);

    for (int Vert = 0; Vert < object_type->Height; Vert++) {
        if (object->y - Vert < 0 || object->y - Vert >= MAP_HEIGHT)
            continue;
        for (int Horiz = 0; Horiz < object_type->Width; Horiz++) {
            if (object->x - Horiz < 0 || object->x - Horiz >= MAP_WIDTH)
                continue;
            NewmapCell* newCell = worldMap.cell(object->x - Horiz,
                                                object->y - Vert, object->z);
            for (NewmapCell::TObjectCell* thisObj = newCell->ObjectCellList.begin();
                 thisObj != newCell->ObjectCellList.end(); thisObj++) {
                if (thisObj->ObjectIndex == objectToConvert) {
                    object->TypeID = static_cast<unsigned short>(
                        worldMap.ObjectTypes.size() - 1);
                    if (newCell->type == oldType && !newCell->is_trigger)
                        newCell->type = type;
                }
            }
            gpGame->worldMap.CalculateCellExtra(*newCell, false);
        }
    }
}

// The artifact arguments are artraits.txt class bits: 2 treasure,
// 4 minor, 8 major, 16 relic, and RANDOM_ARTIFACT's 14 is
// treasure|minor|major, i.e. every class except relics.
void game::ProcessRandomObjects()
{
    int y, z, x;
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
                        static_cast<short>(GetRandomMonster(0, 6));
                    ConvertObject(tempCell);
                    break;
                case RANDOM_MONSTER_1:
                    tempCell->type = MONSTER;
                    tempCell->objectIndex =
                        static_cast<short>(GetRandomMonster(0, 0));
                    ConvertObject(tempCell);
                    break;
                case RANDOM_MONSTER_2:
                    tempCell->type = MONSTER;
                    tempCell->objectIndex =
                        static_cast<short>(GetRandomMonster(1, 1));
                    ConvertObject(tempCell);
                    break;
                case RANDOM_MONSTER_3:
                    tempCell->type = MONSTER;
                    tempCell->objectIndex =
                        static_cast<short>(GetRandomMonster(2, 2));
                    ConvertObject(tempCell);
                    break;
                case RANDOM_MONSTER_4:
                    tempCell->type = MONSTER;
                    tempCell->objectIndex =
                        static_cast<short>(GetRandomMonster(3, 3));
                    ConvertObject(tempCell);
                    break;
                case RANDOM_MONSTER_5:
                    tempCell->type = MONSTER;
                    tempCell->objectIndex =
                        static_cast<short>(GetRandomMonster(4, 4));
                    ConvertObject(tempCell);
                    break;
                case RANDOM_MONSTER_6:
                    tempCell->type = MONSTER;
                    tempCell->objectIndex =
                        static_cast<short>(GetRandomMonster(5, 5));
                    ConvertObject(tempCell);
                    break;
                case RANDOM_MONSTER_7:
                    tempCell->type = MONSTER;
                    tempCell->objectIndex =
                        static_cast<short>(GetRandomMonster(6, 6));
                    ConvertObject(tempCell);
                    break;
                case RANDOM_RESOURCE:
                    tempCell->type = RESOURCE;
                    tempCell->objectIndex = static_cast<short>(Random(0, 6));
                    ConvertObject(tempCell);
                    break;
                case RANDOM_ARTIFACT:
                    tempCell->type = ARTIFACT;
                    tempCell->objectIndex =
                        static_cast<short>(GetRandomArtifactId(
                            ArtifactClassTreasure | ArtifactClassMinor
                            | ArtifactClassMajor));
                    ConvertObject(tempCell);
                    break;
                case RANDOM_ARTIFACT_1:
                    tempCell->type = ARTIFACT;
                    tempCell->objectIndex =
                        static_cast<short>(GetRandomArtifactId(ArtifactClassTreasure));
                    ConvertObject(tempCell);
                    break;
                case RANDOM_ARTIFACT_2:
                    tempCell->type = ARTIFACT;
                    tempCell->objectIndex =
                        static_cast<short>(GetRandomArtifactId(ArtifactClassMinor));
                    ConvertObject(tempCell);
                    break;
                case RANDOM_ARTIFACT_3:
                    tempCell->type = ARTIFACT;
                    tempCell->objectIndex =
                        static_cast<short>(GetRandomArtifactId(ArtifactClassMajor));
                    ConvertObject(tempCell);
                    break;
                case RANDOM_ARTIFACT_4:
                    tempCell->type = ARTIFACT;
                    tempCell->objectIndex =
                        static_cast<short>(GetRandomArtifactId(ArtifactClassRelic));
                    ConvertObject(tempCell);
                    break;
                }
            }
        }
    }
}

void game::CreateTownHeroes(THeroID* startingHeroIds)
{
    THeroID HeroID;
    int i;

    for (i = 0; i < kNumPlayers; i++) {
        if (!sMapHeader.PlayerSlotAttributes[i].GenerateHero)
            continue;

        town* thisTown = GetTown(
            GetTownId(sMapHeader.PlayerSlotAttributes[i].CastleLoc.x,
                      sMapHeader.PlayerSlotAttributes[i].CastleLoc.y,
                      sMapHeader.PlayerSlotAttributes[i].CastleLoc.z));

        // Quirk: the campaign arm and the plain arm are the same call.
        if (startingHeroIds != NULL && player[i].IsHuman()
            && startingHeroIds[i] != eHeroNone)
            HeroID = startingHeroIds[i];
        else if (gbInCampaign)
            HeroID = GetStartingHeroId(sSetup.alignment[i], i, 0);
        else
            HeroID = GetStartingHeroId(sSetup.alignment[i], i, 0);

        if (sSetup.startingHero[i] == -1)
            sSetup.startingHero[i] = HeroID;
        heroAllocInfo[HeroID] = static_cast<signed char>(i);
        thisTown->PlaceInMap(HeroID, i, true);
        thisTown->GiveSpells(NULL);

        if (gbInCampaign
            && gpGame->sCampaign.iCurrentCampaign == CAMPAIGN_BLOOD
            && gpGame->sCampaign.iCurMap == GAME_SCENARIO_3)
            heroPool[HeroID].GiveExperience(
                hero::GetExperience(gpGame->GetHero(eHeroMutare)->Level
                                    + SCampaign::MUTARE_START_LEVEL_BONUS),
                1, false);
    }
}

void game::MakeTerrainVisible(int whichPlayer, unsigned short visMask)
{
    unsigned char players = GetTeamMask(whichPlayer);
    unsigned short teamMask = players;
    for (int z = 0; z < GetNumMapLevels(); ++z) {
        for (int x = 0; x < MAP_WIDTH; ++x) {
            for (int y = 0; y < MAP_HEIGHT; ++y) {
                unsigned int mask = visMask;
                NewmapCell* cell = worldMap.cell(x, y, z);
                if (mask & (1 << cell->GroundSet))
                    *GetMapExtraPtr(x, y, z) |= teamMask;
            }
        }
    }
}

void game::GiveArmy(armyGroup* thisMonInfo, int iMonType, int iMonNum, int slot)
{
    if (slot >= 0) {
        thisMonInfo->armies[slot] = static_cast<TCreatureType>(iMonType);
        thisMonInfo->numTroops[slot] = iMonNum;
        return;
    }
    for (int i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; i++) {
        if (thisMonInfo->armies[i] == iMonType) {
            thisMonInfo->numTroops[i] += iMonNum;
            return;
        }
    }
    for (int j = 0; j < armyGroup::ARMY_GROUP_SLOT_COUNT; j++) {
        if (thisMonInfo->armies[j] < 0) {
            thisMonInfo->armies[j] = static_cast<TCreatureType>(iMonType);
            thisMonInfo->numTroops[j] = iMonNum;
            return;
        }
    }
}

int game::ExperienceValueOfStack(const armyGroup* whichGroup, const hero* whichHero)
{
    int expValue = 0;
    for (int i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i) {
        if (whichGroup->numTroops[i] > 0)
            expValue += akCreatureTypeTraits[whichGroup->armies[i]].hitPoints
                     * whichGroup->numTroops[i];
    }
    if (whichHero)
        expValue += 500;
    return expValue;
}

void game::SetupAdjacentMons()
{
    type_point excluded(0xff, 0xff, 0xff);
    type_point monster;
    int x;
    int y;
    int z;
    unsigned short mask = ~MAP_EXTRA_MONSTER;

    for (z = 0; z < GetNumMapLevels(); ++z) {
        for (x = 0; x < MAP_WIDTH; ++x) {
            for (y = 0; y < MAP_HEIGHT; ++y) {
                if (gpAdvManager->FindAdjacentMonster(
                        type_point(x, y, z), monster, excluded)) {
                    unsigned short* extraByte = GetMapExtraPtr(x, y, z);
                    *extraByte |= MAP_EXTRA_MONSTER;
                } else {
                    unsigned short* extraByte = GetMapExtraPtr(x, y, z);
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

void game::CancelComputerScreen()
{
    bShowIt = 1;
    gpAdvManager->UpdateRadar(true, true, false, false, false);
    setComputerScreenWidgetsEnabled(true);
}

void game::ShowComputerScreen()
{
    setComputerScreenWidgetsEnabled(false);

    if (gConfig.BlackoutComputer && !gpCurPlayer->IsHuman()) {
        bool iSavegbThisNetHumanPlayer = gpCurPlayer->IsLocalHuman();
        gpCurPlayer->isLocal = true;
        gbAllBlack = 1;
        gpAdvManager->CompleteDraw(true);
        gpAdvManager->advWindow->UpdateHeroLocators(-1, true, false);
        gpAdvManager->advWindow->UpdateTownLocators(-1, true, false);
        gpAdvManager->advWindow->UpdateQuestLogButton(true);
        gpAdvManager->UpdBottomView(true, true, true);
        gpAdvManager->advWindow->UpdateResourceDisplay(true, true);
        gpAdvManager->UpdateScreen(0, 1);
        gbAllBlack = 0;
        gpCurPlayer->isLocal = iSavegbThisNetHumanPlayer;
    } else {
        gpAdvManager->advWindow->UpdateHeroLocators(-1, true, false);
        gpAdvManager->advWindow->UpdateTownLocators(-1, true, false);
        gpAdvManager->advWindow->UpdateQuestLogButton(true);
        gpAdvManager->UpdBottomView(true, true, true);
        gpAdvManager->advWindow->UpdateResourceDisplay(true, true);
        gpAdvManager->advWindow->DrawWindow(
            true, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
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

    if (gpAdvManager->bHeroLogoShowing)
        return;

    gpAdvManager->bHeroLogoShowing = 1;
    heroLogo = ResourceManager::GetBitmap816(
        "aishield.pcx");
    const int x = gpAdvManager->advWindow->RadarWidget->x;
    const int y = gpAdvManager->advWindow->RadarWidget->y;
    const int w = gpAdvManager->advWindow->RadarWidget->width;
    const int h = gpAdvManager->advWindow->RadarWidget->height;
    heroLogo->Draw(0, 0, w, h, gpWindowManager->screenBitmap, x, y, false);
    gpWindowManager->UpdateScreen(x, y, w, h);
    ResourceManager::Dispose(heroLogo);
}

void game::WaitForPlayer(char* cText, int iPlayer)
{
    if (!gbBlackoutPlayer || giNumHumanPlayers <= 1 || gbRemoteOn)
        return;

    gpMouseManager->SetPointer(0, mouseManager::DEFAULT_SET);
    gbAllBlack = 1;
    if (gpCurPlayer->IsLocalHuman())
        gpAdvManager->OverrideBottomView(advManager::BVTYPE_NEW_TURN, 9999999);
    else
        gpAdvManager->OverrideBottomView(advManager::BVTYPE_NONE, 9999999);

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
    NormalDialog(cText, NORMAL_DIALOG_DEFAULT, -1, -1, RES_COLOR, iPlayer,
                 -1, 0, -1, 0, -1, 0);
    WaitEndSample(sample2, -1);

    gpAdvManager->advWindow->UpdateHeroLocators(0, true, false);
    gpAdvManager->advWindow->UpdateTownLocators(0, true, false);
    gpAdvManager->advWindow->UpdateQuestLogButton(true);
}

void game::SetupTowns()
{
}

// The nine-faction no-repeat town-name samplers are defined in game.cpp.
static TPickRandomTownName g_randomTownNames[kNumTownTypes];

const char* GetRandomTownName(int townType)
{
    int guess = g_randomTownNames[townType].Pick();
    while (guess == -1) {
        townType = Random(0, 8);
        guess = g_randomTownNames[townType].Pick();
    }
    return gTownNames[townType][guess];
}

void ResetRandomTownNames()
{
    for (int x = 0; x < kNumTownTypes; ++x)
        g_randomTownNames[x].Reset();
}

void game::CheckHeroConsistency()
{
}

// Complete's town-name lookup has a 16-pointer faction stride, matching
// InitializeTownNameText. townPool is subscripted directly and the string
// assigned.
void game::ProcessOnMapTowns()
{
    int numMapLayers;
    town* currTown;
    int x;
    int y;
    NewmapCell* tempCell;
    int z;
    TownExtra* townExtra;
    int townnum;
    int owner;

    ResetRandomTownNames();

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

void game::ProcessOnMapHeroes()
{
    HeroExtra* heroExtra;
    hero* currHero;
    long i;
    NewmapCell* townCell;
    type_point town_loc;

    for (i = 0; i < kNumHeroes; ++i) {
        heroExtra = &heroExtraPool[i];
        if (heroExtra->location.x >= 0) {
            town_loc = heroExtra->location;
            --town_loc.x;
            townCell = get_cell(town_loc);
            if (townCell->type == TOWN && townCell->is_trigger
                && heroAllocInfo[heroExtra->id]
                    != hero::HERO_AVAILABILITY_PRISON) {
                --heroExtra->location.x;
            }

            currHero = GetHero(heroExtra->id);
            currHero->initialize_hero(heroExtra);

            if (heroAllocInfo[heroExtra->id]
                != hero::HERO_AVAILABILITY_PRISON) {
                player[currHero->playerOwner].heroes[
                    player[currHero->playerOwner].numHeroes] = currHero->id;
                ++player[currHero->playerOwner].numHeroes;
                currHero->obscure_cell();
                SetVisibility(currHero->mapX, currHero->mapY, currHero->mapZ,
                              currHero->playerOwner, currHero->GetVisibility(), true);
            }
        } else {
            currHero = GetHero(heroExtra->id);
            currHero->initialize_hero(heroExtra);
        }
    }
}

int game::TransmitSaveGame(int iToWho, int thisPlayerDead,
                           bool inGame, bool makeOrig)
{
    CNetMsgHandlerPause netMsgHandlerPause;
    gpAdvManager->TrimLoopingSounds(4);

    CGameTransmitMainMsg* pGameTransmitMainMsg =
        CGameTransmitMainMsg::CreateMsg(GAME_TRANSMIT_PAYLOAD_SIZE);
    bool isDiff = false;
    unsigned long diffSize = 0;
    int bSChangeSounds = gpSoundManager->m_playSounds;
    gpSoundManager->m_playSounds = 1;
    gpSoundManager->SwitchAmbientMusic(-1);
    gpSoundManager->m_playSounds = bSChangeSounds;

    if (gpAdvManager->status == baseManager::STATUS_ACTIVE)
        gpAdvManager->BVMessage(GameText->GetText(GENERAL_TEXT_SENDING_GAME));

    SaveGame(gConfig.cCurRemoteSend, false, false, !inGame, true);

    char cFileName[351];
    sprintf(cFileName,
            "%s%s",
            ".\\DATA\\",
            gConfig.cCurRemoteSend);

    if (inGame) {
        File file;
        if (file.Open("data\\orig.dat", modeRead)) {
            unsigned long oldSize = file.GetLength();
            unsigned char* pOld = new unsigned char[oldSize];
            file.Read(pOld, oldSize);
            file.Close();

            file.Open(cFileName, modeRead);
            unsigned long newSize = file.GetLength();
            unsigned char* pNew = new unsigned char[newSize];
            file.Read(pNew, newSize);
            file.Close();

            CDiffMaker diffMaker(pOld, oldSize, pNew, newSize);
            CDiffFile* pDiff = diffMaker.MakeDiff(diffSize);
            delete[] pOld;
            delete[] pNew;

            const char* diffFilename = "data\\diff.dat";
            File::Delete(diffFilename);
            int returnValue;
            try {
                TGzFile compressedFile(diffFilename,
                              "wb6");
                returnValue = compressedFile.write(pDiff, diffSize);
            } catch (const TGzFile::TOpenFailure&) {
                FileError(diffFilename);
                ShutDown(NULL);
            }
            if (returnValue != static_cast<int>(diffSize)) {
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

    int iFileSize = ::FileSize(cFileName);
    int handle = open(cFileName, _O_BINARY);
    if (handle == -1) {
        FileError(cFileName);
        return 0;
    }

    unsigned char* data = new unsigned char[iFileSize];
    read(handle, data, iFileSize);
    close(handle);
    int iFullGameCRC = calc_crc_long(data, iFileSize);

    // The later destroy-player sends (10418/10437) each construct their
    // message in the transmit call's full expression, after ClearNetInfo.
    CNetMsg* pConfirmMsg = NULL;
    CGameTransmitInitMsg msg(iFileSize, iFullGameCRC, thisPlayerDead,
                             isDiff, makeOrig);
    int iReturn = TransmitRemoteData(&msg, iToWho, false, true);
    if (!iReturn)
        ShutDown(NULL);

    int totalBlocks = iFileSize / GAME_TRANSMIT_PAYLOAD_SIZE;
    int bytesLeft = iFileSize;
    unsigned char* current = data;
    bool done = false;
    unsigned long numMsgs = 0;
    int curBlock = 0;
    gbPlayerDrop = false;
    if (totalBlocks % iFileSize)
        ++totalBlocks;

    CGameTransferSmack smack;
    CGameTransferDlg dlg(1);
    CGameTransferSmack* pSmack;
    if (inGame) {
        smack.Setup(622, 403, true, true);
        smack.SaveScreen();
        pSmack = &smack;
    } else {
        dlg.Setup("",
                  medFont);
        dlg.Open(0, true);
        pSmack = &dlg.smack;
    }

    bool useGuaranteed = false;
    if (g_lobbyLaunched || iMPNetProtocol == MP_TCP)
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

            pGameTransmitMainMsg->m_blockNbr = curBlock;
            pGameTransmitMainMsg->Update(current,
                                         pGameTransmitMainMsg->m_blockSize);
            TransmitRemoteData(pGameTransmitMainMsg, iToWho,
                               false, useGuaranteed);

            current += pGameTransmitMainMsg->m_blockSize;
            bytesLeft -= pGameTransmitMainMsg->m_blockSize;
            ++curBlock;
        }

        logFile.Log("Finished sending data... Now handling requests..");
        done = true;
        CGameTransmitEndMsg endMsg(giMonthType, giMonthTypeExtra,
                                 giWeekType, giWeekTypeExtra, diffSize);
        TransmitRemoteData(&endMsg, iToWho, false, true);
    }
    done = false;

    unsigned char playerDone[kNumPlayers];
    memset(playerDone, 0, sizeof(playerDone));
    int dataTimeOutStart = GameTime::Get();
    int retryCount = 0;

    while (!done) {
        PollSound();
        CheckDoMain(0, 1);
        pConfirmMsg = GetRemoteData(true, NULL);
        CMessageKill kill(pConfirmMsg);

        if (!pConfirmMsg && GameTime::ElapsedSince(dataTimeOutStart)
                > GAME_TRANSMIT_TIMEOUT) {
            ++retryCount;
            logFile.Log("Timeout sending save game [%d]",
                        retryCount);
            if (retryCount > 1) {
                NormalDialog(
                    GameText->GetText(GENERAL_TEXT_DIRECTPLAY_SEND_RETRY_PROMPT),
                    NORMAL_DIALOG_YESNO, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
                if (gpWindowManager->dialogReturn
                        != DIALOG_RETURN_ACCEPT) {
                    if (inGame && iToWho != NET_MESSAGE_RECIPIENT_ALL) {
                        unsigned long killDPID = player[iToWho].dpid;
                        pDPlay->DestroyPlayer(player[iToWho].dpid);
                        HandlePlayerDrop(player[iToWho].dpid);
                        player[iToWho].ClearNetInfo();
                        gbPlayerDrop = true;
                        TransmitRemoteDataDPID(&CDestroyPlayerMsg(killDPID),
                                               NET_BROADCAST_DPID, false, true);
                        return 0;
                    } else {
                        for (int i = 0; i < kNumPlayers; ++i) {
                            if (player[i].IsHuman() && !playerDone[i]
                                    && i != gpGame->GetLocalPlayerGamePos()) {
                                unsigned long killDPID =
                                    player[i].dpid;
                                pDPlay->DestroyPlayer(player[i].dpid);
                                HandlePlayerDrop(player[i].dpid);
                                player[iToWho].ClearNetInfo();
                                TransmitRemoteDataDPID(&CDestroyPlayerMsg(killDPID),
                                                       NET_BROADCAST_DPID, false, true);
                            }
                        }
                        gbPlayerDrop = true;
                        delete[] data;
                        return 0;
                    }
                }
            }

            dataTimeOutStart = GameTime::Get();
            for (int i = 0; i < kNumPlayers; ++i) {
                if (player[i].IsHuman() && !playerDone[i]
                        && i != gpGame->GetLocalPlayerGamePos()) {
                    CGameTransmitEndMsg resendEnd(
                        giMonthType, giMonthTypeExtra,
                        giWeekType, giWeekTypeExtra, diffSize);
                    TransmitRemoteData(&resendEnd, i, false, true);
                }
            }
        } else if (pConfirmMsg) {
            ++numMsgs;
            dataTimeOutStart = GameTime::Get();
            switch (pConfirmMsg->m_subType) {
            case RS_GAME_TRANSMIT_REQ: {
                CGameTransmitReqMsg* pMsg =
                    static_cast<CGameTransmitReqMsg*>(pConfirmMsg);
                pGameTransmitMainMsg->m_blockNbr = pMsg->m_blockNbr;
                current = data + pMsg->m_blockNbr
                    * GAME_TRANSMIT_PAYLOAD_SIZE;
                unsigned char* end = data + iFileSize;
                bytesLeft = end - current;
                if (bytesLeft >= GAME_TRANSMIT_PAYLOAD_SIZE)
                    pGameTransmitMainMsg->m_blockSize = GAME_TRANSMIT_PAYLOAD_SIZE;
                else
                    pGameTransmitMainMsg->m_blockSize = bytesLeft;
                pGameTransmitMainMsg->Update(current, pGameTransmitMainMsg->m_blockSize);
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
                if (GetGamePosFromDPID(pConfirmMsg->m_dpidFrom) == iToWho) {
                    HandlePlayerDrop(pConfirmMsg->m_dpidFrom);
                    gbPlayerDrop = true;
                    delete[] data;
                    return 0;
                }
                HandlePlayerDrop(pConfirmMsg->m_dpidFrom);
                // fall through: a dropped broadcast peer owes no end
                // confirmation.

            case RS_GAME_XFER_CONFIRM_END:
                logFile.Log("Received game transmit end verification from [%d]",
                            pConfirmMsg->m_dpidFrom);
                pSmack->SetPercentage(1.0f);
                done = true;
                if (iToWho == NET_MESSAGE_RECIPIENT_ALL) {
                    playerDone[pConfirmMsg->m_from] = 1;
                    for (int i = 0; i < kNumPlayers; ++i) {
                        if (player[i].IsHuman() && !playerDone[i]
                                && i != gpGame->GetLocalPlayerGamePos()) {
                            done = false;
                            break;
                        }
                    }
                }
                break;

            case RS_CHAT_MSG: {
                CChatMsg* pMsg = static_cast<CChatMsg*>(pConfirmMsg);
                ReceiveChat(pMsg->m_sMsg, pMsg->m_from);
                if (inGame) {
                    gpAdvManager->CompleteDraw(false);
                    gpAdvManager->UpdateScreen(0, 0);
                }
                break;
            }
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

int game::ReceiveSaveGame(int iFileSize, int iFullGameCRC, int iFromWho,
                          bool inGame, bool isDiff)
{
    CNetMsgHandlerPause netMsgHandlerPause;
    gpAdvManager->TrimLoopingSounds(4);

    if (gpAdvManager->status == baseManager::STATUS_ACTIVE)
        gpAdvManager->BVMessage(GameText->GetText(GENERAL_TEXT_RECEIVING_GAME));

    int iLastDataReceiveTime = GameTime::Get();
    int changeSounds = gpSoundManager->m_currentTerrainMusic;
    char soundWasEnabled = gpSoundManager->m_playSounds;
    gpSoundManager->m_playSounds = 1;
    gpSoundManager->SwitchAmbientMusic(-1);
    gpSoundManager->m_playSounds = soundWasEnabled;

    unsigned char* data = new unsigned char[iFileSize];
    CNetMsg* pNetMsg = NULL;
    bool done = false;
    int totalBlocks = iFileSize / GAME_TRANSMIT_PAYLOAD_SIZE;
    if (iFileSize % GAME_TRANSMIT_PAYLOAD_SIZE)
        ++totalBlocks;

    logFile.Log("Receiving save game from [%d]",
                iFromWho);

    bool waitingForRetransmit = false;
    unsigned char* blockReceived = new unsigned char[totalBlocks];
    memset(blockReceived, 0, totalBlocks);

    CGameTransferSmack smack;
    CGameTransferDlg dlg(0);
    unsigned long diffSize = 0;
    CGameTransferSmack* pSmack;

    if (iFromWho >= kNumPlayers || iFromWho < 0)
        iFromWho = 0;

    unsigned long fromDPID = gpGame->player[iFromWho].dpid;

    if (inGame) {
        smack.Setup(622, 403, false, true);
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
            NormalDialog(
                GameText->GetText(GENERAL_TEXT_NETWORK_RECEIVE_RETRY_PROMPT),
                NORMAL_DIALOG_YESNO, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
            if (gpWindowManager->dialogReturn == DIALOG_RETURN_ACCEPT) {
                iLastDataReceiveTime = GameTime::Get();
                for (int i = 0; i < totalBlocks; ++i) {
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
                    NormalDialog(
                        GameText->GetText(GENERAL_TEXT_REMOTE_SESSION_DESTROYED),
                        NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1,
                        0);
                    ShutDown(NULL);
                } else {
                    unsigned long killDPID = player[iFromWho].dpid;
                    pDPlay->DestroyPlayer(player[iFromWho].dpid);
                    pDPlay->HandlePlayerDrop(player[iFromWho].dpid);
                    CDestroyPlayerMsg msg(killDPID);
                    TransmitRemoteDataDPID(&msg, NET_BROADCAST_DPID, false, true);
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
                unsigned char* blockData = data + pMsg->m_blockNbr
                                                 * GAME_TRANSMIT_PAYLOAD_SIZE;
                memcpy(blockData,
                       pMsg->GetData(), pMsg->m_blockSize);

                if (!waitingForRetransmit) {
                    pSmack->SetPercentage(
                        static_cast<float>(pMsg->m_blockNbr)
                        / static_cast<float>(totalBlocks));
                    if (!(pMsg->m_blockNbr % 30)) {
                        CGameXferAckMsg msg;
                        TransmitRemoteDataDPID(
                            &msg, pNetMsg->m_dpidFrom, false, false);
                    }
                }

                blockReceived[pMsg->m_blockNbr] = 1;
                if (waitingForRetransmit) {
                    logFile.Log("Received resend block [%d]",
                                pMsg->m_blockNbr);
                    done = true;
                    for (int i = 0; i < totalBlocks; ++i) {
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
                        CGameTransmitConfirmEndMsg msg;
                        TransmitRemoteDataDPID(
                            &msg, pNetMsg->m_dpidFrom, false, true);
                    } else {
                        logFile.Log("Still waiting for resend(s)");
                    }
                }
                break;
            }

            case RS_GAME_TRANSMIT_END: {
                CGameTransmitEndMsg* pMsg =
                    static_cast<CGameTransmitEndMsg*>(pNetMsg);
                logFile.Log("Received game transmit end.");
                pSmack->SetPercentage(1.0f);

                for (int i = 0; i < totalBlocks; ++i) {
                    if (!blockReceived[i]) {
                        logFile.Log("Requesting resend block [%d]",
                                    i);
                        CGameTransmitReqMsg msg(i);
                        TransmitRemoteDataDPID(
                            &msg, pNetMsg->m_dpidFrom, false, true);
                        waitingForRetransmit = true;
                    }
                }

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
                    NormalDialog(
                        GameText->GetText(GENERAL_TEXT_PLAYER_LEFT_DURING_TRANSMISSION),
                        NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1,
                        0);
                    return 0;
                }
                HandlePlayerDrop(pNetMsg->m_dpidFrom);
                break;

            case RS_SET_AS_HOST:
                chatMan.SystemMsg(GameText->GetText(GENERAL_TEXT_LOCAL_PLAYER_IS_HOST));
                break;

            case RS_CHAT_MSG: {
                CChatMsg* pMsg = static_cast<CChatMsg*>(pNetMsg);
                ReceiveChat(pMsg->m_sMsg, pMsg->m_from);
                if (inGame) {
                    gpAdvManager->CompleteDraw(false);
                    gpAdvManager->UpdateScreen(0, 0);
                }
                break;
            }
            }

            DestroyMsg(pNetMsg);
            pNetMsg = NULL;
        }
    }

    pSmack->Stop();
    if (!inGame)
        dlg.Close(true);

    if (isDiff) {
        File file;
        const char* diffFilename = "data\\diff.dat";
        File::Delete(diffFilename);
        // Windows File::Open has one error path.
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

        unsigned char* newSave = new unsigned char[diffSize];
        unsigned long bytesRead;
        try {
            TGzFile gzfile(
                diffFilename,
                "rb");
            bytesRead = gzfile.read(newSave, diffSize);
        } catch (const TGzFile::TOpenFailure&) {
            FileError(diffFilename);
            ShutDown(NULL);
        }

        if (bytesRead != diffSize) {
            FileError(diffFilename);
            ShutDown(NULL);
        }

        const char* origFilename = "data\\orig.dat";
        if (!file.Open(origFilename, modeRead)) {
            FileError(origFilename);
            ShutDown(NULL);
        }
        unsigned long size = file.GetLength();
        if (!size) {
            FileError(origFilename);
            ShutDown(NULL);
        }
        unsigned char* pOrig = new unsigned char[size];
        if (!file.Read(pOrig, size)) {
            file.Close();
            FileError(origFilename);
            ShutDown(NULL);
        }
        file.Close();

        CDiffFile* diffFile =
            static_cast<CDiffFile*>(static_cast<void*>(newSave));
        unsigned char* temp =
            static_cast<unsigned char*>(diffFile->Apply(pOrig, size));
        iFileSize = diffFile->m_numBytes;
        delete[] pOrig;
        delete[] newSave;
        data = temp;
    }

    char cFileName[351];
    sprintf(cFileName,
            "%s%s",
            ".\\DATA\\",
            gConfig.cCurRemoteReceive);
    int handle = open(cFileName,
                       _O_BINARY | _O_CREAT | _O_TRUNC | _O_WRONLY,
                       _S_IWRITE);
    if (handle == -1)
        FileError(cFileName);
    write(handle, data, iFileSize);
    close(handle);

    delete[] blockReceived;
    delete[] data;

    if (gpAdvManager->status == baseManager::STATUS_ACTIVE) {
        gpAdvManager->OverrideBottomView(
            advManager::BVTYPE_NONE, -1);
        gpAdvManager->UpdBottomView(true, true, true);
    }

    if (changeSounds != -1) {
        char restoreSoundWasEnabled = gpSoundManager->m_playSounds;
        gpSoundManager->m_playSounds = 1;
        gpSoundManager->SwitchAmbientMusic(changeSounds);
        gpSoundManager->m_playSounds = restoreSoundWasEnabled;
    }

    if (inGame && playerDead[giCurPlayer])
        NextPlayer();

    return 1;
}

void game::DoNewTurn()
{
    int new_hero;
    char cSample[13];
    char cTemp[50];

    if (!gpCurPlayer->IsHuman()) {
        CheckForTimeEvent();
        CheckForTownEvent();
        return;
    }
    if (!gpCurPlayer->IsLocalHuman())
        return;

    sMapHeader.m_lossCondition.CheckForTimeLimitExpired();
    sMapHeader.m_victoryCondition.CheckForTotalResources();
    sMapHeader.m_victoryCondition.checkForTimeSurvival();
    CheckEndGame(0);
    CheckForTimeEvent();
    CheckForTownEvent();

    if (gpCurPlayer->IsLocalHuman())
        gpSoundManager->m_playSounds = 1;
    gpAdvManager->advWindow->UpdateResourceDisplay(true, true);
    gpAdvManager->SetInitialMapOrigin();
    gpAdvManager->RedrawAdvScreen(false, false);
    gpAdvManager->OverrideBottomView(advManager::BVTYPE_NEW_TURN, -1);
    gpAdvManager->UpdBottomView(true, true, false);
    gpWindowManager->UpdateScreen();

    if (gpCurPlayer->iDeathCountDown >= 0) {
        if (gpCurPlayer->iDeathCountDown == 1) {
            sprintf(gText, cNewTurn[1],
                    gpCurPlayer->GetName());
        } else {
            sprintf(gText, cNewTurn[0],
                    gpCurPlayer->GetName(),
                    gpCurPlayer->iDeathCountDown);
        }

        if (gpCurPlayer->IsLocalHuman()) {
            NormalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1,
                         RES_COLOR, giCurPlayer, -1, 0, -1, 0, -1, 0);
        }
    }

    gpAdvManager->DeactivateCurrHero(false);
    new_hero = gpCurPlayer->NextHero();
    if (new_hero >= 0) {
        gpAdvManager->SetHeroContext(new_hero, 0, false, true);
    } else if (gpCurPlayer->numTowns > 0) {
        gpAdvManager->SetTownContext(gpCurPlayer->towns[0], false, true);
    }
    gpAdvManager->CheckDimNextHeroBut();

    if (day != 1
        || (month == 1 && week == 1)) {
        TurnOffAIMusic();
        return;
    }
    if (giWeekType == weekTypeInvalid)
        return;

    if (week == 1)
        strcpy(cSample, "newmonth.wav");
    else
        strcpy(cSample, "newweek.wav");

    if (week == 1 && giWeekType == weekTypeNormal) {
        if (giMonthType == g_monthEffectNormal) {
            sprintf(gText, cNewTurn[2], gMonthNames[giMonthTypeExtra]);
        } else if (giMonthType == g_monthEffectCreature) {
            strcpy(cTemp, GetArmyName(giMonthTypeExtra, 1));
            cTemp[0] = toupper(cTemp[0]);
            sprintf(gText, cNewTurn[3],
                    GetArmyName(giMonthTypeExtra, 1), cTemp);
        } else {
            strcpy(gText, cNewTurn[4]);
        }
    } else {
        switch (giWeekType) {
        case weekTypeNormal:
            sprintf(gText, cNewTurn[5], gWeekNames[giWeekTypeExtra]);
            break;

        case weekTypeCreature:
            strcpy(cTemp, GetArmyName(giWeekTypeExtra, 1));
            sprintf(gText, cNewTurn[6], cTemp, cTemp);
            break;

        case weekTypeInfernoGrail:
            sprintf(gText, cNewTurn[7],
                    akCreatureTypeTraits[eCreatureImp].m_name,
                    akCreatureTypeTraits[eCreatureImp].m_name,
                    akCreatureTypeTraits[eCreatureImp].growthRate,
                    akCreatureTypeTraits[eCreatureFamiliar].m_name,
                    akCreatureTypeTraits[eCreatureImp].growthRate);
            break;
        }
    }

    TurnOffAIMusic();
    launch_sample(cSample, 30000, 3);
    gpMouseManager->SetPointer(0, mouseManager::DEFAULT_SET);
    gpAdvManager->advWindow->set_background_animation(true);
    NormalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0,
                 -1, 0);
    gpAdvManager->advWindow->set_background_animation(false);
}

int game::GetBoatsBuilt()
{
    int count = 0;
    for (int i = 0; i < boatPool.size(); i++) {
        if (boatPool[i].allocated)
            count++;
    }
    return count;
}

// The town list is indexed without the mutable getTown's -1 sentinel arm
// (the const overload).
int game::GetNumThievesGuilds(int iWhichPlayer)
{
    int iThievesGuilds = 0;
    for (int i = 0; i < player[iWhichPlayer].numTowns; i++) {
        const game& gameState = *gpGame;
        const town* thisTown = gameState.GetTown(player[iWhichPlayer].towns[i]);
        if (thisTown->HasBuilding(TAVERN_ID, false) ||
            (thisTown->townType == TOWN_CASTLE &&
             thisTown->HasBuilding(EXTRA_1_ID, false))) {
            iThievesGuilds++;
        }
    }
    return iThievesGuilds;
}

void game::SetMapSize(int width, int height)
{
    MAP_WIDTH = width;
    MAP_HEIGHT = height;
    gpSearchArray->Close();
}

int game::HeroIDToHeroPos(playerData* pPlayer, int id)
{
    for (int i = 0; i < pPlayer->numHeroes; ++i) {
        if (pPlayer->heroes[i] == id)
            return i;
    }
    return -1;
}

int game::TownIDToTownPos(playerData* pPlayer, int id)
{
    for (int i = 0; i < pPlayer->numTowns; ++i) {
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
    for (int i = 0; i < kNumPlayers; ++i) {
        if (!playerDead[i]) {
            playerData* pPlayer = &player[i];
            for (int j = 0; j < pPlayer->numTowns; ++j) {
                town* currentTown = GetTown(pPlayer->towns[j]);
                if (currentTown->townType == TOWN_DUNGEON
                    && currentTown->HasBuilding(EXTRA_1_ID, false))
                    currentTown->SetSummoningGenerator();
            }
        }
    }
}

void game::SetupNewRumour()
{
    int rumourType = Random(1, 100);
    if (rumourType < g_rumourMapThreshold)
        SetCannedRumour();
    else if (rumourType < g_rumourSpecialThreshold)
        SetMapRumour();
    else
        SetSpecialRumour();
}

void game::SetCannedRumour()
{
    int numValidRumours = 0;
    int x;
    for (x = 0; x < 256; x++) {
        if (!rumourAllocInfo[x])
            numValidRumours++;
    }

    if (!numValidRumours) {
        int rumourSlot;
        for (rumourSlot = 0; rumourSlot < static_cast<int>(sizeof(rumourAllocInfo) / sizeof(rumourAllocInfo[0])); ++rumourSlot)
            rumourAllocInfo[rumourSlot] = 0;
        numValidRumours = 256;
    }

    int rumourIndex = Random(1, numValidRumours);
    int seen = 0;
    for (x = 0; x < 256; x++) {
        if (!rumourAllocInfo[x])
            seen++;
        if (seen == rumourIndex) {
            // Retail bug: the text is taken by the roll, not by the slot
            // x that was just marked (SetMapRumour indexes with x). Row 0 is
            // never told, a roll of 256 reads one past the table, and the
            // used marks do not follow the rumours shown.
            rumourAllocInfo[x] = 1;
            strcpy(cCurRumour, cRandomTavernText[rumourIndex]);
            return;
        }
    }
}

void game::SetMapRumour()
{
    int rumourIndex;
    int x;
    int numValidRumours = 0;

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
            strcpy(cCurRumour, MapRumours[x].RumourText.c_str());
            return;
        }
    }
}

void game::SetSpecialRumour()
{
    // The rolls are separate integer acquisitions
    // (11360/11362, 11401/11403), not floating-point threshold temporaries.
    int iRoll = Random(1, 100);
    if (iRoll < g_specialRumourChance && get_current_turn() > 1) {
        long value[8];
        int iRetries;
        signed char index[8];

        iRetries = 0;
        while (iRetries++ < g_specialRumourAttempts) {
            int iRoll2 = Random(g_specialRumourFirstCategory,
                                  g_specialRumourLastCategory);
            GetCategoryStats(iRoll2, value, index);
            SortStats(value, index);

            if (value[0] != value[1]) {
                if (iRoll2 == g_specialRumourFirstCategory) {
                    sprintf(cCurRumour,
                            GameText->GetText(
                                GENERAL_TEXT_RUMOR_STANDINGS_FIRST_FORMAT),
                            GetPlayerName(index[0]));
                } else if (iRoll2
                           == g_specialRumourFirstCategory + 1) {
                    sprintf(cCurRumour,
                            GameText->GetText(
                                GENERAL_TEXT_RUMOR_STANDINGS_FIRST_FORMAT + 1),
                            GetPlayerName(index[0]));
                } else if (iRoll2
                           == g_specialRumourFirstCategory + 2) {
                    sprintf(cCurRumour,
                            GameText->GetText(
                                GENERAL_TEXT_RUMOR_STANDINGS_FIRST_FORMAT + 2),
                            GetPlayerName(index[0]));
                } else {
                    sprintf(cCurRumour,
                            GameText->GetText(
                                GENERAL_TEXT_RUMOR_STANDINGS_FIRST_FORMAT + 3),
                            GetPlayerName(index[0]));
                }
                return;
            }
        }
    }

    if (!ultimateValid) {
        SetCannedRumour();
        return;
    }

    int iRoll2 = Random(1, 100);
    if (iRoll2 <= g_specialRumourLocationChance) {
        int iLoc;

        // Retail bug: every test reads ultimateX; the y
        // coordinate is never consulted (type_monster_quest's direction
        // chain in seerhut.cpp is the intended shape). Only three arms can
        // be taken: 7 (north-west) for the western third, 3 (south-east)
        // for the eastern third, 8 (centre) otherwise.
        if (static_cast<double>(ultimateX)
                    < static_cast<double>(sMapHeader.Size) * 0.33
            && static_cast<double>(ultimateX)
                   < static_cast<double>(sMapHeader.Size) * 0.33)
            iLoc = 7;
        else if (static_cast<double>(ultimateX)
                         < static_cast<double>(sMapHeader.Size) * 0.33
                     && static_cast<double>(ultimateX)
                            > static_cast<double>(sMapHeader.Size) * 0.66)
            iLoc = 5;
        else if (static_cast<double>(ultimateX)
                 < static_cast<double>(sMapHeader.Size) * 0.33)
            iLoc = 6;
        else if (static_cast<double>(ultimateX)
                         > static_cast<double>(sMapHeader.Size) * 0.66
                     && static_cast<double>(ultimateX)
                            < static_cast<double>(sMapHeader.Size) * 0.33)
            iLoc = 1;
        else if (static_cast<double>(ultimateX)
                         > static_cast<double>(sMapHeader.Size) * 0.66
                     && static_cast<double>(ultimateX)
                            > static_cast<double>(sMapHeader.Size) * 0.66)
            iLoc = 3;
        else if (static_cast<double>(ultimateX)
                 > static_cast<double>(sMapHeader.Size) * 0.66)
            iLoc = 2;
        else if (static_cast<double>(ultimateX)
                 < static_cast<double>(sMapHeader.Size) * 0.33)
            iLoc = 0;
        else if (static_cast<double>(ultimateX)
                 > static_cast<double>(sMapHeader.Size) * 0.66)
            iLoc = 4;
        else
            iLoc = 8;

        if (!ultimateZ) {
            sprintf(cCurRumour,
                    GameText->GetText(
                        GENERAL_TEXT_RUMOR_GRAIL_ABOVE_GROUND_FORMAT),
                    cDirections[iLoc]);
        } else {
            sprintf(cCurRumour,
                    GameText->GetText(
                        GENERAL_TEXT_RUMOR_GRAIL_BELOW_GROUND_FORMAT),
                    cDirections[iLoc]);
        }
    } else {
        type_point point(ultimateX, ultimateY,
                                    ultimateZ);
        const NewmapCell* cell = gpAdvManager->GetCell(point);
        sprintf(cCurRumour,
                GameText->GetText(GENERAL_TEXT_RUMOR_GRAIL_TERRAIN_FORMAT),
                cRumourTerrainDescriptions[cell->GroundSet]);
    }
}

void game::GiveTimeEventReward(const TTimedEvent* thisEvent)
{
    std::vector<type_dialog_resource> rewards;
    type_dialog_resource reward;
    int j;
    int iResToShow;
    int i;

    for (j = 0; j < NUM_RESOURCES; ++j) {
        iResToShow = thisEvent->ResQty[j];
        if (-iResToShow
            > gpGame->player[giCurPlayer].resources[j]) {
            iResToShow =
                -gpGame->player[giCurPlayer].resources[j];
        }

        gpGame->player[giCurPlayer].resources[j]
            += thisEvent->ResQty[j];
        if (gpGame->player[giCurPlayer].resources[j] < 0)
            gpGame->player[giCurPlayer].resources[j] = 0;

        if (j <= GOLD && iResToShow < 0)
            iResToShow -= 100000;
        if (iResToShow) {
            reward.resource = j;
            reward.qualifier = iResToShow;
            rewards.push_back(reward);
        }
    }

    if (gpCurPlayer->IsLocalHuman()) {
        gpAdvManager->advWindow->UpdateResourceDisplay(true, true);
        extended_dialog(thisEvent->Message.c_str(), rewards, -1, -1, 0);

        if (gbInCampaign) {
            short currentTurn = get_current_turn();
            if (currentTurn == g_campaignPopulationEventDay
                && sCampaign.iCurrentCampaign == CAMPAIGN_BLOOD
                && sCampaign.iCurMap == GAME_SCENARIO_0) {
                for (i = 0; i < gpCurPlayer->numTowns; ++i) {
                    town* currentTown = GetTown(gpCurPlayer->towns[i]);
                    for (j = 0; j < 4; ++j) {
                        currentTown->population[j]
                            = currentTown->population[j] / 2;
                        currentTown->population[j + TOWN_DWELLING_COUNT]
                            = currentTown->population[j + TOWN_DWELLING_COUNT] / 2;
                    }
                }
            }
        }
    }
}

void game::GiveTownEventReward(const TTownEvent& thisEvent)
{
    town* thisTown = GetTown(thisEvent.TownNum);
    if (giCurPlayer == thisTown->playerOwner) {
        GiveTimeEventReward(&thisEvent);
        thisTown->give_event_reward(thisEvent);
    }
}

void game::CheckForTimeEvent()
{
    int iDay = get_current_turn();

    for (int i = 0; i < worldMap.TimedEventList.size(); ++i) {
        TTimedEvent* thisEvent = &worldMap.TimedEventList[i];
        if (!(IsHuman(giCurPlayer)
                  ? thisEvent->m_applyToHuman
                  : thisEvent->ApplyToComputer)) {
            continue;
        }
        if (!(giCurPlayerBit & thisEvent->PlayerFlags))
            continue;

        if (thisEvent->FirstTime == iDay) {
            GiveTimeEventReward(thisEvent);
        } else if (thisEvent->Interval && iDay > thisEvent->FirstTime
                   && (iDay - thisEvent->FirstTime) % thisEvent->Interval
                       == 0) {
            GiveTimeEventReward(thisEvent);
        }
    }
}

void game::CheckForTownEvent()
{
    int iDay = get_current_turn();

    for (int i = 0; i < worldMap.TownEventList.size(); ++i) {
        const TTownEvent& thisEvent = worldMap.TownEventList[i];
        if (!(IsHuman(giCurPlayer)
                  ? thisEvent.m_applyToHuman
                  : thisEvent.ApplyToComputer)) {
            continue;
        }
        if (!(giCurPlayerBit & thisEvent.PlayerFlags))
            continue;

        if (thisEvent.FirstTime == iDay) {
            GiveTownEventReward(thisEvent);
        } else if (thisEvent.Interval && iDay > thisEvent.FirstTime
                   && (iDay - thisEvent.FirstTime) % thisEvent.Interval == 0) {
            GiveTownEventReward(thisEvent);
        }
    }
}

bool game::get_random_lith(const std::vector<type_point>& points,
                                    type_point& result, long cell_type,
                                    long excluded) const
{
    long lith_count = points.size();
    long open_count = 0;
    type_point exit_point;
    long i;
    const NewmapCell* exit_cell;

    for (i = 0; i < lith_count; ++i) {
        exit_point = points[i];
        exit_cell = worldMap.cell(
            exit_point.x, exit_point.y, exit_point.z);
        if (exit_cell->type == HERO && exit_cell->is_trigger
            && !OnSameTeam(
                heroPool[exit_cell->extraInfo].playerOwner, giCurPlayer)) {
            ++open_count;
        } else if (exit_cell->type == cell_type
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
        exit_cell = worldMap.cell(
            exit_point.x, exit_point.y, exit_point.z);
        if (exit_cell->type == HERO && exit_cell->is_trigger
            && !OnSameTeam(
                heroPool[exit_cell->extraInfo].playerOwner, giCurPlayer)) {
            if (--open_count == 0) {
                result = exit_point;
                return true;
            }
        } else if (exit_cell->type == cell_type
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

bool game::get_random_lith_exit(long color, type_point& result) const
{
    return get_random_lith(get_lith_exits(color), result, LITH_ONEWAY_EXIT, -1);
}

bool game::get_random_lith(long color, long excluded, type_point& result) const
{
    return get_random_lith(get_liths(color), result, LITH_TWOWAY, excluded);
}

bool game::get_random_whirlpool(long excluded, type_point& result) const
{
    return get_random_lith(get_whirlpools(), result, WHIRLPOOL, excluded);
}

type_point game::get_underground_gate_exit(const NewmapCell* cell) const
{
    long exit_gate = underground_gate_exits[cell->extraInfo];
    if (exit_gate < 0)
        return type_point(0xff, 0xff, 0xff);

    type_point exit_point = underground_gates[exit_gate];
    const NewmapCell* exit_cell = worldMap.cell(exit_point.x, exit_point.y, exit_point.z);
    if (exit_cell->type == HERO && exit_cell->is_trigger)
        return exit_point;
    if (exit_cell->type != UNDERGROUND_GATE)
        return type_point(0xff, 0xff, 0xff);
    return exit_point;
}

// Member construction follows the shared class declaration order.
// cartographerFlags is cleared before cartographerMask is assigned.
game::game()
{
    difficultyRating = 0;
    bNewCampaignStarted = 0;
    std::fill_n(cGameFilename, sizeof(cGameFilename), static_cast<char>(0));
    memset(&sSetup, 0, sizeof(sSetup));
    std::fill_n(playerDead, sizeof(playerDead), 0);
    day = 0;
    week = 0;
    month = 0;
    std::fill_n(heroAllocInfo, sizeof(heroAllocInfo), -1);

    std::bitset<kNumPlayers> allPlayers = ~std::bitset<kNumPlayers>();
    std::fill_n(m_heroPoolMap, static_cast<int>(kNumHeroes), allPlayers);
    std::fill_n(m_artifactUsed, sizeof(m_artifactUsed), static_cast<unsigned char>(0));
    std::fill_n(m_artifactDisabled, sizeof(m_artifactDisabled), static_cast<unsigned char>(0));
    std::fill_n(obeliskPool, sizeof(obeliskPool), static_cast<signed char>(0));
    ultimateX = -1;
    ultimateY = -1;
    ultimateZ = -1;
    ultimateRadius = 0x7f;
    ultimateValid = 0;
    m_gameVersion = 0;
    bIsCheater = 0;
    std::fill_n(cCurRumour, sizeof(cCurRumour), static_cast<char>(0));
    numObelisks = 0;
    std::fill_n(InfoFlags, sizeof(InfoFlags), 0);
    std::fill_n(GuardFlags, sizeof(GuardFlags), 0);
    std::fill_n(cartographerFlags, sizeof(cartographerFlags), 0);
    // One terrain mask per cartographer: the sea, the surface land (every
    // terrain below water but subterranean) and the underground.
    cartographerMask[0] = 1 << eTerrainWater;
    cartographerMask[1] = 0xbf;
    cartographerMask[2] = 1 << eTerrainSubterranean;
    initialize_game_data();
    std::fill_n(rumourAllocInfo, sizeof(rumourAllocInfo), static_cast<char>(0));
    is_tutorial = false;
    bGrailAsked = false;
}

game::~game()
{
    clear_event_records();
}

boat* game::GetHeroBoat(int id, bool occupied)
{
    for (boat* i = boatPool.begin(); i != boatPool.end(); i++) {
        if (i->allocated && i->occupying_hero == id && i->occupied == occupied)
            return i;
    }
    return NULL;
}

bool game::IsHuman(int gamePos) const
{
    if (gamePos >= kNumPlayers || gamePos < 0)
        gamePos = 0;
    return player[gamePos].IsHuman();
}

bool game::IsLocalHuman(int gamePos) const
{
    if (gamePos >= kNumPlayers || gamePos < 0)
        return false;
    return player[gamePos].IsLocalHuman();
}

playerData* game::GetLocalPlayer()
{
    return &player[GetLocalPlayerGamePos()];
}

int game::GetLocalPlayerGamePos() const
{
    if (iMPNetProtocol == MP_HOTSEAT) {
        int pos = giCurPlayer;
        if (pos >= 0 && pos < kNumPlayers && player[pos].IsHuman())
            return pos;
        return GetLastHuman();
    }
    return giThisGamePos;
}

type_point game::get_puzzle_origin() const
{
    type_point result(ultimateX - 9,
                      ultimateY - 8,
                      ultimateZ);

    SRand(ultimateY * 81901
          + ultimateX * 67843 + 79451);
    result.x += SRandom(-2, 2);
    result.y += SRandom(-2, 2);
    return result;
}

char* game::GetPlayerName(int gamePos)
{
    if (gamePos >= kNumPlayers || gamePos < 0)
        gamePos = 0;
    return player[gamePos].GetName();
}

int game::GetGamePosFromDPID(unsigned long dpid) const
{
    for (int i = 0; i < kNumPlayers; i++) {
        if (player[i].dpid == dpid)
            return i;
    }
    return -1;
}

bool game::IsLastHuman(int gamePos) const
{
    int i = gamePos + 1;

    if (i >= kNumPlayers)
        return true;
    do {
        if (IsHuman(i))
            return false;
    } while (++i < kNumPlayers);
    return true;
}

bool game::IsMultiplayer() const
{
    if (gbRemoteOn || iMPNetProtocol == MP_HOTSEAT)
        return true;
    return false;
}

void game::ResetGame(int difficulty, int campaignMap,
                     NewSMapHeader* defaultMapHeader)
{
    for (int playerIndex = 0; playerIndex < kNumPlayers; ++playerIndex)
        gpGame->player[playerIndex].Init();

    sSetup.bThisFileInitialized = 0;
    gbGameOver = 0;
    townCheat = false;
    SetupOrigData();
    InitNewGame(difficulty, campaignMap, defaultMapHeader, NULL);
    g_turnDuration.Clear();
    gbThisNetGotAdventureControl = 0;
    TSpellbookWindow::Reset();
    memset(GuardFlags, 0, sizeof(GuardFlags));
}

void game::recordMonsterIdentifier(int identifier, type_point point)
{
    MonsterIdentifier record;
    record.m_identifier = identifier;
    record.m_point = point;
    m_monsterIdentifiers.push_back(record);
}

// Quest-monster setup resolves the most recently recorded object with this
// identifier; absent objects use the packed all-minus-one point sentinel.
type_point game::getMonsterLocationByIdentifier(int identifier)
{
    for (unsigned int i = m_monsterIdentifiers.size(); i-- != 0;) {
        if (m_monsterIdentifiers[i].m_identifier == identifier)
            return m_monsterIdentifiers[i].m_point;
    }

    return type_point(-1, -1, -1);
}

// SCampaign::operator= reaches this capacity through vector<vector<hero>>.

// NewSMapHeader::Read materializes the eight-player availability setter and
// the default mask initializer.

template
bool load_object_vector(TAbstractFile* infile,
                      std::vector<type_creature_bank>& destVector);

// The template instances share the active definitions above.

template
bool save_vector(TAbstractFile* outfile, std::vector<type_point>& srcVector);

template
bool save_vector(TAbstractFile* outfile, std::vector<type_university>& srcVector);

template
bool save_object_vector(TAbstractFile* outfile,
                      std::vector<type_creature_bank>& srcVector);

int game::GetLastHuman() const
{
    for (int i = kNumPlayers - 1; i >= 0; --i) {
        if (player[i].IsHuman())
            return i;
    }
    return 0;
}

// vector<hero>::~vector.

// hero declares no destructor, so this is the implicit teardown its own
// vector<hero>::~vector and scalar-deleting dtor call.
