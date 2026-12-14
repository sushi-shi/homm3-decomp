#include "terrain.h"
#include "prefs.h"
#include "text.h"
#include "va.h"
#include "bitset_iterator.h"
#include "map_io.h"
#include <algorithm>
#include <ctype.h>
#if defined(HOMM3_TARGET_MAC)
#include <unistd.h>
#else
#include <direct.h>
#include <io.h>
#endif
#include <fcntl.h>
#include <math.h>
#include <memory>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

#include "gamecontext.h"
#include "mapcell.h"
#include "customcampaign.h"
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
#include "global.h"
#include "herospec.h"
#include "homm3_quotient.h"
#include "initialize.h"
#include "inputmgr.h"
#include "kb.h"
#include "kbwin.h"
#include "misc.h"
#include "mousemgr.h"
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
#include "timer.h"
#include "townmgr.h"
#include "townmgr_globals.h"
#include "turn_update_msg.h"
#include "viewarmywindow.h"
#include "winfile.h"
#include "winmgr.h"

// Initial contents recovered from the pinned Complete image.
DATA(0x00677938) TCreatureType gCreatureGenerator4Types[2][4] = {
    { eCreatureAirElemental, eCreatureFireElemental, eCreatureEarthElemental, eCreatureWaterElemental },
    { eCreatureStoneGolem, eCreatureIronGolem, eCreatureGoldGolem, eCreatureDiamondGolem }
};
// Retail table initializers, in the layouts used by their named consumers.
// The native sprite-filename tables have the same ordered resource and
// town graphics. Complete appends the Conflux to the three town tables.
DATA(0x00677958) const char* gResourceSpriteFilenames[NUM_RESOURCES] = { "avtwood0.def", "avtmerc0.def", "avtore0.def", "avtsulf0.def", "avtcrys0.def", "avtgems0.def", "avtgold0.def" };
DATA(0x00677974) const char* gArtifactSpritePrefix = "ava%04d.def";

// Dreamcast puts these globals with the sprite names. Complete places
// the four explicit zeros directly before gbGameOver at the end of the
// game.obj contribution (0x6972a8..0x6972bb). The two other cells use
// VC6's name order. SoD 3.1 retains all six unread cells. The three
// g_gameUnread names are provisional, with the last chosen for its
// position between the Snow and Rough masks.
class Buffer;
DATA(0x006972a8) char bMapInitialized = 0;
DATA(0x006972ac) Buffer* saveBuffer = NULL;
DATA(0x006972b0) static int g_gameUnreadZeroFirst = 0;
DATA(0x006972b4) static int g_gameUnreadZeroSecond = 0;
DATA(0x006972b8) int gbGameOver = 0;
DATA(0x00697290) Buffer* saveBuffer2;
DATA(0x00697284) static int g_gameUnreadValue;

// randtvrn.txt itself, kept alive because cRandomTavernText points into it.
// InitializeRandomTavernText is its only writer and nothing else in the
// image reads the slot.
DATA(0x00697294) const TTextResource* RandomTavernText;

// Hero-setup maps use the native Dinkumware <utility>/<xtree> definitions.
// Retail retains the pair cleanup at 0x4c4df0 and the tree minimum, insert
// and iterator decrement at 0x4d2050/0x4cff50/0x4d27b0. Their VA_COMPGEN
// claims below name those library instances; project-written replacements
// do not own them. The per-TU /MT profile supplies the external _Lockit
// calls used by the native tree scopes (0x60b598/0x60b634).

const int g_savedCreatureNone = 0xff;
const int g_savedMapCoordinateNone = 0xff;
// The on-disk hero-id domain playerData::load reads. 0xff is the "no
// hero" sentinel the roster stores as -1. Restoration of Erathia maps and
// saves older than version 25 spell two heroes 0x80/0x81, which the
// reader rewrites on the way in: 0x80 to eHeroCatherine (0x92), and 0x81
// to 0x9c, which is kNumHeroes - one past the roster, the first campaign
// portrait row - not a hero id. The retail bytes prove the remap, not the
// second hero's identity.
const int g_savedHeroNone = 0xff;
const int g_savedHeroPre25First = 0x80;
const int g_savedHeroPre25Second = 0x81;
const int g_heroPre25SecondRemap = 0x9c;
const int g_saveVersionLossHeroCoordinates = 16;
const int g_saveVersionCompleteHeroRoster = 25;
const int g_saveVersionMaxHeroLevel = 27;
const int g_saveVersionWideAlignments = 28;
const int g_saveVersionCustomHeroSetups = 30;
const int g_saveVersionCustomHeroAvailability = 31;
const int g_mapHeaderPaddingSize = 31;
const int g_campaignVictoryOverrideDays = 112;

// SaveGame and LoadGame share one .rdata copy (0x63e65c) ahead of this
// unit's other constant tables; the pooled "%s%s" format stays in .data.
DATA(0x0063e65c) static const char g_gamesDirectoryPrefix[] = ".\\GAMES\\";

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
// Its first store is 0x696d9c and SetCannedRumour is the table's only
// runtime reader.
DATA(0x00696d9c) const char* cRandomTavernText[256];

const int g_allRandomArtifactClasses = ArtifactClassTreasure
    | ArtifactClassMinor | ArtifactClassMajor | ArtifactClassRelic;

const int g_campaignPopulationEventDay = 36;

const int g_specialRumourFirstCategory = TG_STAT_ARTIFACTS;
const int g_specialRumourLastCategory = 9;
const int g_specialRumourAttempts = 200;
const int g_specialRumourChance = 80;
const int g_specialRumourLocationChance = 50;

// The map's full obelisk roster and the puzzle it uncovers are the same
// 48: game::obeliskPool is 0x30 entries, puzzlePiecesRemoved is a
// std::bitset<48>, and GetNumObelisks scans exactly 48. The placement
// loop works over the 47 pieces below the last one.
const int g_obeliskCount = 48;
const int g_puzzlePlaceablePieces = 47;

// Random-map placeholder domains recovered from RandomizeEvents' retail
// switch. They are source-local because no cross-TU enum identity survives.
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

// Dead in retail (never called; SoD 3.1 /Od 0x538e10, confirmed in Complete):
// its callers' trace lines are compiled out of the release build, so nothing
// calls it.
// The debugger trace: formats into a 4 KB buffer and hands it, then a line
// break, to OutputDebugString. No retail body: its callers' trace lines are
// compiled out of the release build (their format strings are absent), so
// nothing calls it and `/OPT:REF` drops it, while game.obj still names
// OutputDebugStringA, the KERNEL32 import retail's table drops between
// dxplay and mousemgr (docs/reference/link-layout.md, "KERNEL32, pass 1").
// The unoptimized Simplified Chinese SoD 3.1 game (versions/sod-chs-2000,
// a debug link that keeps every body) has it at 0x538e10 as game.cpp's
// first function, called by SaveGame, LoadGame, TransmitSaveGame and
// ReceiveSaveGame ("Loading game: [%s]", "Received block #%d size=%d"),
// the combat AI ("%s moving to hex %d"), GoBerserk and
// soundManager::Close ("Waiting %d msec for threads to close...").
// The name is ours.
void debugTrace(const char* format, ...)
{
    va_list args;
    char buffer[4096];
    va_start(args, format);
    vsprintf(buffer, format, args);
    va_end(args);
    OutputDebugString(buffer);
    OutputDebugString("\n");
}

VA(0x004b8410, 0x33)
DC_ADDRESS(0x0a2af8, 0x62)
MAC_ADDRESS(0x0c9fa8, 0xa0)
OD_ADDRESS(0x538e80, 0x67)
DC_LOC(208, 13)
bool InitializeRandomTavernText()
{
    RandomTavernText = ResourceManager::GetText(
        DATA_COMPGEN(0x00677d20, randomTavernTextName, "randtvrn.txt"));
    if (RandomTavernText == NULL)
        return false;
    for (int x = 0; x < 256; x++)
        cRandomTavernText[x] = RandomTavernText->GetText(x);
    return true;
}

VA(0x004b8450, 0xF7)
MAC_ADDRESS(0x0ca048, 0xd4)
OD_ADDRESS(0x538f00, 0x109)
void HeroExtra::reset(int heroId)
{
    Owner = -1;
    id = static_cast<THeroID>(heroId);
    m_objRef = 0;
    location = type_point(-1, -1, -1);
    PatrolRadius = -1;
    bCustomName = false;
    m_customExperience = false;
    bCustomPortraitNumber = false;
    bCustomSecondarySkills = false;
    bCustomArmies = false;
    GroupFormation = 0;
    bCustomArtifacts = false;
    m_hasCustomBiography = false;
    m_biography = std::string();
    m_sex = -1;
    m_customSpells = false;
    m_customPrimarySkills = false;
}

VA(0x004b8550, 0x48)
DC_ADDRESS(0x0a2da0, 0xa6)
MAC_ADDRESS(0x0ca11c, 0x88)
OD_ADDRESS(0x539050, 0x94)
DC_LOC(408, 11)
generator::generator()
    : genClass(-1), genType(-1), mapX(-1), mapY(-1), mapZ(-1), playerOwner(-1)
{
    // Dead in retail (redundant; SoD 3.1 /Od 0x539093, unconfirmed in Complete):
    // The Mac constructor also assigns the owner twice.
    playerOwner = -1;
    town_id = -1;
    for (short i = 0; i < 4; i++) {
        type[i] = eCreatureNone;
        population[i] = 0;
    }
}

VA(0x004b85a0, 0x13B)
DC_ADDRESS(0x0a2e48, 0x194)
MAC_ADDRESS(0x0ca1a4, 0x200)
DC_LOC(431, 40)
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

    if (infile->read(&town_id, sizeof(town_id)) != sizeof(town_id))
        return false;
    return true;
}

VA(0x004b86e0, 0xB1)
DC_ADDRESS(0x0a2fdc, 0xe6)
MAC_ADDRESS(0x0ca3a4, 0x188)
DC_LOC(476, 22)
bool generator::save(TAbstractFile* outfile)
{
    char char_buffer;
    long i;

    outfile->write(&playerOwner, sizeof(playerOwner));
    outfile->write(&genClass, sizeof(genClass));
    outfile->write(&genType, sizeof(genType));

    for (i = 0; i < 4; i++) {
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

// E:\gamedcs\game.cpp:503
// update_bonus's negative twin; inlined in every retail caller.

// Dreamcast records the alignment local as TTownType and get_alignment's
// header declaration returns that same enum.
DC_ADDRESS(0x0a30c4, 0xb2)
MAC_ADDRESS(0x0ca52c, 0xf8)
DC_LOC(503, 22)
void generator::remove_bonus()
{
    if (playerOwner < 0)
        return;

    playerData& player = gpGame->player[playerOwner];
    long i;
    town* this_town = NULL;
    int alignment = gpGame->getAlignment(type[0]);
    if (alignment == eTownNeutral)
        return;

    for (i = 0; i < player.numTowns; i++) {
        this_town = gpGame->GetTown(player.towns[i]);
        if (this_town->townType != alignment)
            continue;
        this_town->change_generator_bonus(type[0], -1);
    }
}

VA(0x004b87a0, 0xB8)
DC_ADDRESS(0x0a3178, 0xd8)
MAC_ADDRESS(0x0ca624, 0xf8)
DC_LOC(530, 22)
void generator::update_bonus()
{
    if (playerOwner < 0)
        return;

    playerData& player = gpGame->player[playerOwner];
    long i;
    town* this_town = NULL;
    int alignment = gpGame->getAlignment(type[0]);
    if (alignment == eTownNeutral)
        return;

    for (i = 0; i < player.numTowns; i++) {
        this_town = gpGame->GetTown(player.towns[i]);
        if (this_town->townType != alignment)
            continue;
        this_town->change_generator_bonus(type[0], 1);
    }
}

DC_ADDRESS(0x0a3250, 0x38)
MAC_ADDRESS(0x0ca71c, 0x5c)
DC_LOC(557, 8)
void generator::set_owner(long owner)
{
    if (owner == playerOwner)
        return;

    remove_bonus();
    playerOwner = owner;
    update_bonus();
}

VA(0x004b8860, 0x1F7)
DC_ADDRESS(0x0a3288, 0x96)
MAC_ADDRESS(0x0ca778, 0xf4)
DC_LOC(570, 25)
void generator::Initialize(long new_owner)
{
    const TCreatureType* types;
    long count;

    for (int i = 0; i < 4; i++) {
        type[i] = eCreatureNone;
        population[i] = 0;
    }
    guards.Initialize();

    if (genClass == CREATURE_GENERATOR_1) {
        types = &gCreatureGenerator1Types[genType];
        count = 1;
    } else {
        types = gCreatureGenerator4Types[genType];
        count = 4;
    }

    town_id = -1;
    playerOwner = -1;
    while (count--) {
        type[count] = types[count];
    }

    Grow(true);
    set_owner(new_owner);
}

VA(0x004b8a60, 0x88)
DC_ADDRESS(0x0a3320, 0xfc)
MAC_ADDRESS(0x0ca86c, 0xa8)
DC_LOC(601, 21)
void generator::Grow(bool addGuards)
{
    long i;
    unsigned char flaggable;
    const TCreatureTypeTraits* traits = &akCreatureTypeTraits[type[0]];

    flaggable = true;
    guards.Initialize();
    for (i = 0; i < 4; i++) {
        if (type[i] != eCreatureNone) {
            population[i] = akCreatureTypeTraits[type[i]].growthRate;
            // DC game.cpp:614 records this traits assignment after the
            // population write.
            traits = &akCreatureTypeTraits[type[i]];
            if (traits->level >= 4 && (flaggable || addGuards))
                guards.Add(type[i], population[i] * 3, -1);
        }
    }
}

// DC game.cpp:627 fixes the resource parameter as EGameResource.
DC_ADDRESS(0x0a341c, 0x58)
MAC_ADDRESS(0x0ca914, 0x64)
DC_LOC(627, 11)
static long get_day_bonus(EGameResource resource, long week_bonus, long day)
{
    long result = week_bonus / 7;
    long remainder = week_bonus % 7;
    day = (day - resource + 6) % 7;
    if (day < remainder)
        ++result;
    return result;
}

// The two Rampart tests read the building mask
// longhand; reversing their commutative operands or naming the loaded mask
// is byte-flat here and for the retained HasBuilding helper (the named-mask
// probe reproduces across game, town and townmgr). The call-stream
// diagnostic's getArmy difference is the mutable/const overload label at
// the same folded Windows entry, not an absent helper. Mac
// 0:0xca978..0xcb1f0 has the same seven artifact-count calls followed by
// daily gold; its remaining zeroing, stack and register differences are
// open.
VA(0x004b8af0, 0x573)
DC_ADDRESS(0x0a3474, 0x7f2)
MAC_ADDRESS(0x0ca978, 0x878)  // mine/town/player production consumers
DC_LOC(643, 183)
void game::calculate_production()
{
    // Dreamcast's local statics, in its order.
    DATA(0x00677978) static long mine_production[NUM_RESOURCES] = { 2, 1, 2, 1, 1, 1, 1000 };
    DATA(0x00677998) static double handicap[3] = { 0.0, 0.15, 0.3 };
    long player_id;
    EGameResource resource;

    for (player_id = 0; player_id < kNumPlayers; ++player_id) {
        if (!playerDead[player_id]) {
            long (&production)[NUM_RESOURCES] =
                player[player_id].ai.turnProductionResource;
            for (resource = WOOD; resource < NUM_RESOURCES;
                 resource = EGameResource(resource + 1))
                production[resource] = 0;
        }
    }

    long mine_id;
    for (mine_id = 0; mine_id < minePool.size(); ++mine_id) {
        mine& current_mine = minePool[mine_id];
        if (current_mine.playerOwner < 0 || current_mine.type >= GOLD)
            continue;
        player[current_mine.playerOwner]
            .ai.turnProductionResource[current_mine.type] +=
                mine_production[current_mine.type];
    }

    int* silo_income;
    long town_id;
    long i;
    unsigned char crystalDragonIncome[kNumPlayers];
    memset(crystalDragonIncome, 0, sizeof(crystalDragonIncome));
    for (town_id = 0; town_id < townPool.size(); ++town_id) {
        town& current_town = townPool[town_id];
        if (current_town.playerOwner >= 0) {
            playerData& current_player = player[current_town.playerOwner];
            long (&production)[NUM_RESOURCES] =
                current_player.ai.turnProductionResource;
            if (current_town.HasBuilding(MARKETPLACE_SILO_ID, false)) {
                silo_income = current_town.get_silo_income();
                for (i = 0; i < NUM_RESOURCES; ++i)
                    production[i] += silo_income[i];
            }

            // Mac calculate_production calls the mutable getArmy at 0xcac1c.
            // Windows folds both overload bodies at 0x5c1460.
            if (current_town.get_army().get_creature_total(eCreatureCrystalDragon) > 0)
                crystalDragonIncome[current_town.playerOwner] = 1;

            if (current_town.townType == eTownRampart && day == 1) {
                if (current_town.HasBuilding(EXTRA_1_ID, true))
                    production[GOLD] += current_player.resources[GOLD] / 10;
                if (current_town.HasBuilding(SPECIAL_BUILDING_ID, true)
                    && current_town.pond_amount > 0)
                    production[current_town.pond_resource] += current_town.pond_amount;
            }
        }
    }

    for (player_id = 0; player_id < kNumPlayers; ++player_id) {
        if (playerDead[player_id])
            continue;
        playerData& current_player = player[player_id];
        long cornucopias = current_player.NumOfGivenArtifact(eArtifactCornucopia);
        long (&production)[NUM_RESOURCES] = current_player.ai.turnProductionResource;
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
        if (currHero.playerOwner == -1)
            continue;
        if (currHero.heroArmy.get_creature_total(eCreatureCrystalDragon) > 0)
            crystalDragonIncome[currHero.playerOwner] = 1;
        long (&production)[NUM_RESOURCES] =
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

    for (i = 0; i < kNumPlayers; ++i) {
        if (day == 1 && crystalDragonIncome[i])
            player[i].ai.turnProductionResource[CRYSTAL] += 3;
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
                production[resource] += get_day_bonus(
                    resource, production[resource] * (sSetup.difficulty - 2), day);
            }
        }
    }

    for (player_id = 0; player_id < kNumPlayers; ++player_id) {
        if (sSetup.handicap[player_id] && !playerDead[player_id]) {
            double player_handicap;
            playerData& current_player = player[player_id];
            player_handicap = handicap[sSetup.handicap[player_id]];
            long (&production)[NUM_RESOURCES] = current_player.ai.turnProductionResource;
            for (resource = WOOD; resource < GOLD;
                 resource = EGameResource(resource + 1))
                production[resource] -= production[resource] * player_handicap;
        }
    }
}

// DC game.cpp:838..864 records int count, int x and char char_buffer.
// Complete reads through TAbstractFile in place of the older gzread stream.
VA(0x004b9070, 0x1B3)
DC_ADDRESS(0x0a3c68, 0xe8)
MAC_ADDRESS(0x0cb1f0, 0x118)
OD_ADDRESS(0x53a250, 0x12d)
DC_LOC(838, 27)
int game::LoadSignPool(TAbstractFile* infile)
{
    int x;
    char char_buffer;
    int count;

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

VA(0x004b9270, 0xCF)
DC_ADDRESS(0x0a3d50, 0x10c)
MAC_ADDRESS(0x0cb308, 0xfc)
OD_ADDRESS(0x53a440, 0xda)
DC_LOC(868, 25)
int game::SaveSignPool(TAbstractFile* outfile)
{
    // DC game.cpp:874..888 records int count, int x, char char_buffer.
    int x;
    char char_buffer;
    int count;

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

VA(0x004b9340, 0x240)
DC_ADDRESS(0x0a3e5c, 0x2b0)
MAC_ADDRESS(0x0cb404, 0x2a4)  // anchor-global (ClaimMine vector) + read-slot
DC_LOC(896, 65)
int game::LoadMinePool(TAbstractFile* infile, int saveVersion)
{
    int x;
    char char_buffer;
    unsigned char uchar_buffer;
    int count;

    count = infile->read(&uchar_buffer, sizeof(uchar_buffer));
    if (count < sizeof(uchar_buffer))
        return -1;
    minePool.resize(uchar_buffer);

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

        if (saveVersion >= 25) {
            minePool[x].m_guards.load(infile);
        } else {
            armyGroup* guards = &minePool[x].m_guards;
            guards->Initialize();
            int typeValue = readValue<char>(infile);
            int amountValue = readValue<char>(infile);
            if (typeValue != -1 && amountValue > 0)
                guards->Add(typeValue, amountValue, -1);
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

// DC records count, x and two byte staging locals.
VA(0x004b9580, 0x165)
DC_ADDRESS(0x0a410c, 0x280)
MAC_ADDRESS(0x0cb6a8, 0x214)
OD_ADDRESS(0x53a8d0, 0x1ea)
DC_LOC(964, 56)
int game::SaveMinePool(TAbstractFile* outfile)
{
    int x;
    char char_buffer;
    unsigned char uchar_buffer;
    int count;

    uchar_buffer = minePool.size();
    count = outfile->write(&uchar_buffer, sizeof(uchar_buffer));
    if (count < sizeof(uchar_buffer))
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

// DC game.cpp:1024..1068 records int count, int x and separate
// unsigned/signed byte staging locals.
VA(0x004b96f0, 0x1CB)
DC_ADDRESS(0x0a438c, 0x1bc)
MAC_ADDRESS(0x0cb8bc, 0x1f8)
OD_ADDRESS(0x53ab40, 0x1e4)
DC_LOC(1024, 45)
int game::LoadGarrisonPool(TAbstractFile* infile, int saveVersion)
{
    int x;
    char char_buffer;
    unsigned char uchar_buffer;
    int count;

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

// Preserve DC's two byte staging locals.
VA(0x004b98c0, 0x139)
DC_ADDRESS(0x0a4548, 0x1a0)
MAC_ADDRESS(0x0cbab4, 0x1c8)
OD_ADDRESS(0x53add0, 0x19b)
DC_LOC(1072, 39)
int game::SaveGarrisonPool(TAbstractFile* outfile)
{
    int x;
    char char_buffer;
    unsigned char uchar_buffer;
    int count;

    uchar_buffer = garrisonPool.size();
    count = outfile->write(&uchar_buffer, sizeof(uchar_buffer));
    if (count < sizeof(uchar_buffer))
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

        writeValue<char>(outfile, garrisonPool[x].m_removableTroops);
    }
    return 0;
}

// DC game.cpp:1114..1174 records all five typed locals and the repeated
// vector indexing/read order below.
VA(0x004b9a00, 0x239)
DC_ADDRESS(0x0a46e8, 0x296)
MAC_ADDRESS(0x0cbc7c, 0x28c)
OD_ADDRESS(0x53afe0, 0x258)
DC_LOC(1114, 61)
int game::LoadBoatPool(TAbstractFile* infile)
{
    int x;
    char char_buffer;
    unsigned char uchar_buffer;
    unsigned short ushort_buffer;
    int count;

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
        boatPool[x].occupying_hero = static_cast<THeroID>(ushort_buffer) /* HOMM3_ENUM_CAST_REVISION_BOUNDARY */;

        if (infile->read(&char_buffer, sizeof(char_buffer)) < sizeof(char_buffer))
            return -1;
        boatPool[x].occupied = char_buffer != 0;
        if (!boatPool[x].load(infile))
            return -1;
    }
    return 0;
}

// DC records separate unsigned-byte, signed-byte and short staging locals.
VA(0x004b9c40, 0x1AD)
DC_ADDRESS(0x0a4980, 0x288)
MAC_ADDRESS(0x0cbf08, 0x260)
OD_ADDRESS(0x53b300, 0x231)
DC_LOC(1178, 54)
int game::SaveBoatPool(TAbstractFile* outfile)
{
    int x;
    char char_buffer;
    unsigned char uchar_buffer;
    unsigned short ushort_buffer;
    int count;

    uchar_buffer = boatPool.size();
    count = outfile->write(&uchar_buffer, sizeof(uchar_buffer));
    if (count < sizeof(unsigned char))
        return -1;

    for (x = 0; x < boatPool.size(); ++x) {
        char_buffer = boatPool[x].allocated;
        count = outfile->write(&char_buffer, sizeof(char_buffer));
        if (count < sizeof(char))
            return -1;
        uchar_buffer = boatPool[x].id;
        count = outfile->write(&uchar_buffer, sizeof(uchar_buffer));
        if (count < sizeof(unsigned char))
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
        if (count < sizeof(unsigned short))
            return -1;

        char_buffer = boatPool[x].occupied;
        if (outfile->write(&char_buffer, sizeof(char_buffer)) < sizeof(char))
            return -1;
        if (!boatPool[x].save(outfile))
            return -1;
    }
    return 0;
}

// original LoadObeliskPool.
// Inlined in game::Load.
DC_ADDRESS(0x0a4c08, 0x5e)
MAC_ADDRESS(0x0cc168, 0x9c)
DC_LOC(1235, 18)
int game::LoadObeliskPool(TAbstractFile* infile)
{
    char char_buffer;
    int count = infile->read(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    numObelisks = char_buffer;
    count = infile->read(obeliskPool, sizeof(obeliskPool));
    if (count < sizeof(obeliskPool))
        return -1;
    return 0;
}

// original SaveObeliskPool.
// The ordinary writer mirrors the reader; inlined in game::Save.
DC_ADDRESS(0x0a4c68, 0x5e)
MAC_ADDRESS(0x0cc204, 0x9c)
DC_LOC(1256, 17)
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

VA(0x004b9df0, 0x2D)
DC_ADDRESS(0x0a4cc8, 0x90)
MAC_ADDRESS(0x0cc2a0, 0x5c)
OD_ADDRESS(0x53b6c0, 0x6e)
DC_LOC(1278, 3)
playerData::playerData()
{
}

VA(0x004b9e20, 0x115)
DC_ADDRESS(0x0a4d58, 0x128)
MAC_ADDRESS(0x0cc360, 0x10c)
DC_LOC(1283, 38)
void playerData::Init()
{
    numHeroes = 0;
    currHero = -1;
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

    memset(&ai, 0, sizeof(ai));
    int hc;
    MEMSET(heroes, eHeroNone, sizeof(heroes), hc);
    memset(towns, -1, sizeof(towns));
    isLocal = false;
    isHuman = false;
    quickCombat = 0;
    placement_help_enabled = 1;
    m_offeredCombinations = std::bitset<kNumCombinationArtifacts>();
    ClearNetInfo();
}

VA(0x004b9f40, 0x71)
DC_ADDRESS(0x0a4e80, 0x66)
MAC_ADDRESS(0x0cc46c, 0x90)
OD_ADDRESS(0x53b920, 0x63)
DC_LOC(1323, 7)
bool playerData::HasCapitol()
{
    for (int i = 0; i < numTowns; ++i) {
        if (gpGame->GetTown(towns[i])->HasBuilding(HALL_CAPITOL_ID, false))
            return true;
    }
    return false;
}

VA(0x004b9fc0, 0x167)
DC_ADDRESS(0x0a4ee8, 0x1c2)
MAC_ADDRESS(0x0cc4fc, 0x1bc)
OD_ADDRESS(0x53b9a0, 0x172)
DC_LOC(1336, 44)
bool playerData::add_garrison_hero(town* our_town)
{
    hero* our_hero;
    int i;
    int found;

    if (our_town->occupyingHero < 0)
        return false;
    if (our_town->garrisonHero >= 0)
        return false;

    our_hero = gpGame->GetHero(our_town->occupyingHero);
    if (!our_hero->heroArmy.Merge(&our_town->get_army()))
        return false;

    gpGame->record_hide_hero(our_hero, our_hero->playerOwner, false);

    if (gbRemoteOn)
        SendMapChange(&CMCHideHero(our_hero->id));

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

// Inlined in AssignNetInfo.
DC_ADDRESS(0x0a50ac, 0x5c)
MAC_ADDRESS(0x0cc6b8, 0x28)
DC_LOC(1383, 3)
void playerData::SetName(char* cNewName)
{
    strncpy(cName, cNewName, 20);
}

VA(0x004ba130, 0x34)
DC_ADDRESS(0x0a5108, 0x2e)
MAC_ADDRESS(0x0cc6e0, 0x4c)
OD_ADDRESS(0x53bbf0, 0x3c)
DC_LOC(1388, 5)
void playerData::AssignNetInfo(CNetPlayerInfo* pNetPlayerInfo)
{
    SetName(pNetPlayerInfo->sName);
    dpid = pNetPlayerInfo->dpid;
    isHuman = true;
}

DC_ADDRESS(0x0a5138, 0x2e)
DC_LOC(1395, 4)
void playerData::GetNetInfo(CNetPlayerInfo* pNetPlayerInfo)
{
    strcpy(pNetPlayerInfo->sName, cName);
    pNetPlayerInfo->dpid = dpid;
}

VA(0x004ba170, 0x4E)
DC_ADDRESS(0x0a5168, 0x48)
MAC_ADDRESS(0x0cc72c, 0x5c)
OD_ADDRESS(0x53bc90, 0x56)
DC_LOC(1401, 6)
void playerData::ClearNetInfo()
{
    strcpy(cName, (*GameText)[GENERAL_TEXT_DEFAULT_PLAYER_NAME]);
    dpid = 0;
    isHuman = false;
    isLocal = false;
}

VA(0x004ba1c0, 0x50)
MAC_ADDRESS(0x0cc788, 0x78)
OD_ADDRESS(0x53bd00, 0x5b)
int __fastcall readHeroId(TAbstractFile* infile, int mapVersion)
{
    int heroId = readValue<unsigned char>(infile);
    if (heroId == g_savedHeroNone)
        return -1;
    if (mapVersion == MAP_FORMAT_RESTORATION_OF_ERATHIA) {
        if (heroId == g_savedHeroPre25First)
            return eHeroCatherine;
        if (heroId == g_savedHeroPre25Second)
            return g_heroPre25SecondRemap;
    }
    return heroId;
}

VA(0x004ba210, 0x50)
MAC_ADDRESS(0x0cc800, 0x78)
OD_ADDRESS(0x53bd80, 0x5b)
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

// The short reader follows the byte reader in both Mac and SoD 3.1.
// SoD 0x53be00 has its own incremental-link jump. Complete expands it
// into NewSMapHeader::loadLossCondition.
MAC_ADDRESS(0x0cc878, 0x74)
int __fastcall loadHeroIdShort(TAbstractFile* infile, int saveVersion)
{
    int heroId = readValue<short>(infile);
    if (saveVersion < g_saveVersionCompleteHeroRoster) {
        if (heroId == g_savedHeroPre25First)
            return eHeroCatherine;
        if (heroId == g_savedHeroPre25Second)
            return g_heroPre25SecondRemap;
    }
    return heroId;
}

VA(0x004ba260, 0x401)
DC_ADDRESS(0x0a51b0, 0x3f6)
MAC_ADDRESS(0x0cc8ec, 0x490)
OD_ADDRESS(0x53be60, 0x3ad)
DC_LOC(1409, 136)
int playerData::load(TAbstractFile* infile, int saveVersion)
{
    int i;
    char char_buffer;
    unsigned char uchar_buffer;
    int int_buffer;
    unsigned long uint_buffer;
    int count;

    count = infile->read(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    color = char_buffer;
    count = infile->read(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    numHeroes = char_buffer;

    currHero = loadHeroId(infile, saveVersion);

    for (i = 0; i < playerData::HERO_SLOT_COUNT; i++) {
        heroes[i] = static_cast<THeroID>(loadHeroId(infile, saveVersion));
    }

    for (i = 0; i < 2; i++) {
        recruits[i] = static_cast<THeroID>(loadHeroId(infile, saveVersion));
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

    for (i = 0; i < 0x48; i++) {
        count = infile->read(&char_buffer, sizeof(char_buffer));
        if (count < sizeof(char_buffer))
            return -1;
        towns[i] = char_buffer;
    }

    for (i = 0; i < NUM_RESOURCES; i++) {
        count = infile->read(&int_buffer, sizeof(int_buffer));
        if (count < sizeof(int_buffer))
            return -1;
        resources[i] = int_buffer;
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

    if (saveVersion >= 37) {
        m_offeredCombinations = readPackedBits<kNumCombinationArtifacts>(infile);
    }
    return 0;
}

// The write side of load, minus the version remap: a saver only ever
// emits the current format. The tavern pair is written longhand here
// where load loops over it, and the trailing combination-artifact word
// is unconditional.
// DC records four scalar staging buffers besides count/x; Mac separates
// unsigned-long/int slots +0x40/+0x44 and unsigned/signed bytes +0x48/+0x49.
// The combination mask goes out through writePackedBits (map_io.h),
// which Mac expands here: 0xcd1f0..0xcd208 loads the const zero value twice
// into its packed byte output (std::fill_n reproduces those loads; memset
// retains an absent CRT call), and 0xcd220..0xcd234 compounds the integer
// shift directly (an explicit byte cast adds a mask before the OR). The bit
// counter is declared in its loop after the fill: VC6 then retains the
// native bitset bounds check and reproduces the scalar-buffer homes. A
// direct member.test(bit) changes the packed-bit update from retail's eight
// instructions to eleven (98.21%).
// Evidence: the SoD 3.1 /Od body (0x53c300) declares x, the four buffers and
// count in this order, writes puzzle_guess without count and calls
// writePackedBits out of line.
VA(0x004ba670, 0x36A)
DC_ADDRESS(0x0a55a8, 0x3f0)
MAC_ADDRESS(0x0ccd7c, 0x4fc)  // anchor-global
OD_ADDRESS(0x53c300, 0x3df)
DC_LOC(1548, 117)
int playerData::save(TAbstractFile* outfile)
{
    int x;
    char char_buffer;
    unsigned char uchar_buffer;
    int int_buffer;
    unsigned long uint_buffer;
    int count;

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
    if (count < sizeof(unsigned char))
        return -1;

    int_buffer = personality;
    count = outfile->write(&int_buffer, sizeof(int_buffer));
    if (count < sizeof(int))
        return -1;

    char_buffer = extraPuzzlePieces;
    count = outfile->write(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char))
        return -1;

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

    for (x = 0; x < 0x48; x++) {
        char_buffer = towns[x];
        count = outfile->write(&char_buffer, sizeof(char_buffer));
        if (count < sizeof(char))
            return -1;
    }

    for (x = 0; x < NUM_RESOURCES; x++) {
        int_buffer = resources[x];
        count = outfile->write(&int_buffer, sizeof(int_buffer));
        if (count < sizeof(int))
            return -1;
    }

    uint_buffer = MysticalGardenFlags;
    count = outfile->write(&uint_buffer, sizeof(uint_buffer));
    if (count < sizeof(unsigned long))
        return -1;
    uint_buffer = MagicSpringFlags;
    count = outfile->write(&uint_buffer, sizeof(uint_buffer));
    if (count < sizeof(unsigned long))
        return -1;
    uint_buffer = DeadGuyFlags;
    count = outfile->write(&uint_buffer, sizeof(uint_buffer));
    if (count < sizeof(unsigned long))
        return -1;
    uint_buffer = LeanToFlags;
    count = outfile->write(&uint_buffer, sizeof(uint_buffer));
    if (count < sizeof(unsigned long))
        return -1;

    uchar_buffer = placement_help_enabled;
    count = outfile->write(&uchar_buffer, sizeof(uchar_buffer));
    if (count < sizeof(unsigned char))
        return -1;

    // Mac passes the bitset and index directly to test; no mutable proxy.
    writePackedBits(outfile, m_offeredCombinations);
    return 0;
}

// DC's ordinary helper has x and err locals and returns the element error;
// the caller maps a negative result to -1. Inlined in game::Load.
DC_ADDRESS(0x0a5998, 0x54)
MAC_ADDRESS(0x0cd278, 0x80)
DC_LOC(1668, 12)
int game::LoadPlayerData(TAbstractFile* infile, int saveVersion)
{
    for (int x = 0; x < kNumPlayers; ++x) {
        int err = player[x].load(infile, saveVersion);
        if (err < 0)
            return err;
    }
    return 0;
}

// Inlined in game::Save; eight player records.
DC_ADDRESS(0x0a59ec, 0x54)
MAC_ADDRESS(0x0cd2f8, 0x70)
DC_LOC(1683, 12)
int game::SavePlayerData(TAbstractFile* outfile)
{
    for (int x = 0; x < kNumPlayers; ++x) {
        int err = player[x].save(outfile);
        if (err < 0)
            return err;
    }
    return 0;
}

// E:\gamedcs\game.cpp:1698
// Dreamcast names the serialized count uchar_buffer. Complete passes the save
// version to town::load. DC returns the element error unchanged, while the
// game::Load caller maps any negative result to -1.
MAC_ADDRESS(0x0cd368, 0xb4)
int game::LoadTownPool(TAbstractFile* infile, int saveVersion)
{
    int x;
    unsigned char uchar_buffer;
    int count = infile->read(&uchar_buffer, sizeof(uchar_buffer));
    if (count < sizeof(uchar_buffer))
        return -1;
    townPool.resize(uchar_buffer);
    for (x = 0; x < townPool.size(); ++x) {
        int err = townPool[x].load(infile, saveVersion);
        if (err < 0)
            return err;
    }
    return 0;
}

// Dreamcast names the serialized count uchar_buffer. Inlined in game::Save.
DC_ADDRESS(0x0a5af8, 0xa4)
MAC_ADDRESS(0x0cd41c, 0xb8)
DC_LOC(1722, 20)
int game::SaveTownPool(TAbstractFile* outfile)
{
    int x;
    unsigned char uchar_buffer = townPool.size();
    int count = outfile->write(&uchar_buffer, sizeof(uchar_buffer));
    if (count < sizeof(uchar_buffer))
        return -1;
    for (x = 0; x < townPool.size(); ++x) {
        int err = townPool[x].save(outfile);
        if (err < 0)
            return err;
    }
    return 0;
}

// Inlined in game::Save. Complete writes all 156 hero records; the older
// pressing's pool was 128.
DC_ADDRESS(0x0a5b9c, 0x56)
MAC_ADDRESS(0x0cd4d4, 0x70)
DC_LOC(1745, 12)
int game::SaveHeroPool(TAbstractFile* outfile)
{
    // Complete's 156-entry loop uses an unsigned bound (`jb`) in its
    // expansion inside game::Save; the older Dreamcast roster had 128 heroes.
    // Dreamcast types x int; Complete's Save bytes need it unsigned.
    for (unsigned int x = 0; x < kNumHeroes; ++x) {
        int err = heroPool[x].save(outfile);
        if (err < 0)
            return err;
    }
    return 0;
}

// Inlined in game::Load, which reads 128 or 156 records by save version.
DC_ADDRESS(0x0a5bf4, 0x56)
MAC_ADDRESS(0x0cd544, 0x7c)
DC_LOC(1760, 12)
int game::LoadHeroPool(TAbstractFile* infile, int saveVersion)
{
    int x;
    int heroCount = kNumHeroes;
    if (saveVersion < g_saveVersionCompleteHeroRoster)
        heroCount = kNumRoEHeroes;
    for (x = 0; x < heroCount; ++x) {
        int err = heroPool[x].load(infile, saveVersion);
        if (err < 0)
            return err;
    }
    return 0;
}

VA(0x004ba9e0, 0x2D)
DC_ADDRESS(0x0a5c4c, 0x4a)
MAC_ADDRESS(0x0cd5c0, 0x44)
OD_ADDRESS(0x53cc10, 0x52)
DC_LOC(1774, 12)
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

VA(0x004baa10, 0x2E)
DC_ADDRESS(0x0a5c98, 0x76)
MAC_ADDRESS(0x0cd604, 0x48)
OD_ADDRESS(0x53cc80, 0x52)
DC_LOC(1788, 12)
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

VA(0x004baa40, 0xFA)
DC_ADDRESS(0x0a5d10, 0xfc)
MAC_ADDRESS(0x0cd64c, 0x128)
OD_ADDRESS(0x53ccf0, 0xf0)
DC_LOC(1802, 26)
int playerData::NextHero()
{
    int i;
    int start = FindHero(currHero);

    for (i = start + 1; i < numHeroes; i++) {
        hero* this_hero = gpGame->GetHero(heroes[i]);
        if (this_hero->IsMobile() && !this_hero->IsSleeping)
            return heroes[i];
    }
    for (i = 0; i <= start; i++) {
        hero* this_hero = gpGame->GetHero(heroes[i]);
        if (this_hero->IsMobile() && !this_hero->IsSleeping)
            return heroes[i];
    }
    return -1;
}

VA(0x004bab40, 0x43)
DC_ADDRESS(0x0a5e0c, 0xa4)
MAC_ADDRESS(0x0cd774, 0x94)
OD_ADDRESS(0x53ce20, 0x92)
DC_LOC(1830, 19)
int playerData::NextTown()
{
    // Retail quirk: game::GetCurrTownId reads gpCurPlayer's selected
    // town, not this player's.
    if (numTowns <= 0)
        return -1;
    if (gpGame->GetCurrTownId() == -1)
        return towns[0];
    for (int i = 0; i < numTowns; i++) {
        if (gpGame->GetCurrTownId() == towns[i])
            return towns[(i + 1) % numTowns];
    }
    return -1;
}

VA(0x004bab90, 0x10)
DC_ADDRESS(0x0a5eb0, 0x38)
MAC_ADDRESS(0x0cd808, 0x2c)
OD_ADDRESS(0x53cee0, 0x25)
DC_LOC(1852, 3)
bool playerData::HasMobileHero()
{
    return NextHero() != -1;
}

VA(0x004baba0, 0x29)
DC_ADDRESS(0x0a5ee8, 0x48)
MAC_ADDRESS(0x0cd834, 0x128)
OD_ADDRESS(0x53cf10, 0x5d)
DC_LOC(1859, 11)
int GetNumObelisks(int whichPlayer)
{
    int i;
    int numFound = 0;

    for (i = 0; i < g_obeliskCount; i++) {
        if (gpGame->obeliskPool[i] & (1 << whichPlayer))
            numFound++;
    }
    return numFound;
}

// Dead in retail (never called; SoD 3.1 /Od 0x53cf90, unconfirmed in
// Complete): nothing calls it, so the linker drops its body.
DC_ADDRESS(0x0a5f30, 0xbe)
OD_ADDRESS(0x53cf90, 0xc9)
DC_LOC(1873, 24)
int playerData::BuildingsOwned(int townType, int buildingId, int mageLevel)
{
    int count = 0;
    for (int i = 0; i < numTowns; ++i) {
        town* tempTown = &gpGame->townPool[towns[i]];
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

VA(0x004babd0, 0xDC)
DC_ADDRESS(0x0a5ff0, 0x122)
MAC_ADDRESS(0x0cd95c, 0x120)
OD_ADDRESS(0x53d090, 0x120)
DC_LOC(1900, 36)
int playerData::NumOfGivenArtifact(int iWhichArtifact) const
{
    int iCount = 0;
    int iHero;
    hero* currentHero;
    int slot;
    int town_id;
    town* our_town;

    for (iHero = 0; iHero < numHeroes; iHero++) {
        currentHero = gpGame->GetHero(heroes[iHero]);
        for (slot = 0; slot < kNumArtifactSlots + 1; slot++) {
            if (currentHero->get_artifact(TArtifactSlot(slot)).type == iWhichArtifact)
                iCount++;
        }
    }

    for (town_id = 0; town_id < numTowns; town_id++) {
        our_town = gpGame->GetTown(towns[town_id]);
        if (our_town->garrisonHero < 0)
            continue;
        currentHero = gpGame->GetHero(our_town->garrisonHero);
        for (slot = 0; slot < kNumArtifactSlots + 1; slot++) {
            if (currentHero->get_artifact(TArtifactSlot(slot)).type == iWhichArtifact)
                iCount++;
        }
    }

    return iCount;
}

VA(0x004bacb0, 0xCA)
MAC_ADDRESS(0x0cda7c, 0x128)  // hd-crossbuild + anchor-callee
OD_ADDRESS(0x53d200, 0xd1)
bool playerData::hasGivenArtifact(int artifact)
{
    for (int heroIndex = 0; heroIndex < numHeroes; heroIndex++) {
        if (gpGame->GetHero(heroes[heroIndex])->IsWieldingArtifact(artifact))
            return true;
    }

    for (int townIndex = 0; townIndex < numTowns; townIndex++) {
        town* currentTown = gpGame->GetTown(towns[townIndex]);
        if (currentTown->garrisonHero >= 0) {
            if (gpGame->GetHero(currentTown->garrisonHero)->IsWieldingArtifact(artifact))
                return true;
        }
    }

    return false;
}

VA(0x004bad80, 0x1A)
DC_ADDRESS(0x0a6114, 0x2e)
MAC_ADDRESS(0x0cdba4, 0x4c)
OD_ADDRESS(0x53d310, 0x39)
DC_LOC(1938, 6)
bool playerData::IsLocalHuman() const
{
    if (IsHuman() && isLocal)
        return true;
    return false;
}

VA(0x004bada0, 0xC)
DC_ADDRESS(0x0a6144, 0x3c)
MAC_ADDRESS(0x0cdbf0, 0x18)
OD_ADDRESS(0x53d360, 0x28)
DC_LOC(1946, 7)
bool playerData::IsHuman() const
{
    if (isHuman)
        return true;
    return false;
}

// DC game.cpp:1959 tests IsHuman() twice.
VA(0x004badb0, 0x9C)
DC_ADDRESS(0x0a6180, 0xb0)
MAC_ADDRESS(0x0cdc08, 0xd0)
OD_ADDRESS(0x53d3a0, 0xba)
DC_LOC(1955, 13)
char* playerData::GetName()
{
    if ((!IsHuman() && stricmp(cName, (*GameText)[
            GENERAL_TEXT_DEFAULT_PLAYER_NAME]) == 0) ||
        (IsHuman() && !stricmp(cName, DATA_COMPGEN(0x00677d30, defaultHumanName, "Player")))) {
        strcpy(cName, gColors[color]);
    }
    cName[0] = toupper(cName[0]);
    return cName;
}

VA(0x004bae50, 0x1B)
DC_ADDRESS(0x0a6230, 0x44)
MAC_ADDRESS(0x0cdcd8, 0x38)
OD_ADDRESS(0x53d490, 0x2d)
DC_LOC(1972, 3)
void playerData::guess_grail_location(long player_id)
{
    puzzle_guess = AI_attempt_puzzle_guess(player_id);
}

VA(0x004bae70, 0x55)
DC_ADDRESS(0x0a6274, 0xb4)
MAC_ADDRESS(0x0cdd10, 0x54)
OD_ADDRESS(0x53d4d0, 0x84)
DC_LOC(1978, 13)
int game::MineTypesOwned(int iWhichPlayer, int iMineType)
{
    int i;
    int numOwned = 0;

    for (i = 0; i < minePool.size(); i++) {
        if (minePool[i].playerOwner == iWhichPlayer && minePool[i].type == iMineType)
            numOwned++;
    }
    return numOwned;
}

VA(0x004baed0, 0x2C)
DC_ADDRESS(0x0a6328, 0x28)
MAC_ADDRESS(0x0cdd64, 0x3c)
OD_ADDRESS(0x53d580, 0x2f)
DC_LOC(1994, 3)
void ComputeUALoc(int whichPlayer)
{
    gpGame->player[whichPlayer].guess_grail_location(whichPlayer);
}

// E:\gamedcs\game.cpp:1999
// One puzzle piece per obelisk visited, plus a share of the
// 48 - numObelisks pieces that no obelisk pays for, awarded on the
// quadratic curve ((p + 1) * p) / 2 in p, the fraction of obelisks found.
// countOnly stops at the count; otherwise the shared bitset is re-rolled
// from a seed derived from whichPlayer alone, so a player always uncovers
// the same pieces in the same order.

// GetNumObelisks is expanded THREE times by /Ob2 - three 48-iteration
// scans of obeliskPool - because retail calls it three times in source,
// not because a CSE failed. The Dreamcast dump names every local here:
// iPiecesRemoved, iExtraPieces, piece, i, j and the two
// floats. `47 - i` is an induction expression, not a variable, which is
// why VC6 carries it as a second down-counter. The fild/fstp/fld
// round-trips on each int->float conversion are /Op rounding, not extra
// source variables.
// Mac's fmadds and Dreamcast's multiply/add show the original fraction as
// (fPercentObelisksFound * fPercentObelisksFound + fPercentObelisksFound) / 2.
// The division's residual was a stack-bin difference, not a spelling one:
// retail shares the divisor's rounding temporary with the dividend's bin,
// so the dividend must be loaded before the divisor is rounded. A plain
// named numerator, a helper, compound division, and the direct expression
// all stay at 98.9637%; a volatile dividend temporary or the offset
// quotient helper reproduces retail's fild/fstp; fld; fild/fstp; fdiv order
// exactly (100%). Mac and Dreamcast divide plainly (see homm3_quotient.h).
// SoD 3.1 /Od 0x53d5fc loads both conversions and divides (fild; fild;
// fdivp) with no call: the operands sit behind compiled-out checks
// (checked_quotient), which gives both builds' bytes. Its piece search is a
// for loop that breaks on a free piece.
VA(0x004baf00, 0x25A)
DC_ADDRESS(0x0a6350, 0x272)
MAC_ADDRESS(0x0cdda0, 0x220)  // linkorder
DC_LOC(1999, 78)
int game::SetupPuzzlePieces(int whichPlayer, int countOnly)
{
    int i;
    int iPiecesRemoved;
    int iExtraPieces;
    float fPercentObelisksFound;
    float fPercentExtraPieces;
    long piece;
    long j;

    iPiecesRemoved = GetNumObelisks(whichPlayer);
    iExtraPieces = g_obeliskCount - numObelisks;
    fPercentObelisksFound =
        checked_quotient(static_cast<float>(GetNumObelisks(whichPlayer)),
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

    // Dreamcast names SRandom at game.cpp:2051/2052; Mac calls it at
    // 0:0xcdf30/0:0xcdf50. Its VC6 body aliases retail Random at 0x50b230.
    for (i = 0; i < iPiecesRemoved; i++) {
        for (piece = 0; piece < g_puzzlePlaceablePieces;
             piece += SRandom(1, 5)) {
            if (!puzzlePiecesRemoved[piece])
                break;
        }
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

VA(0x004bb160, 0x7)
DC_ADDRESS(0x0a65c4, 0xe)
MAC_ADDRESS(0x0cdfc0, 0xc)
OD_ADDRESS(0x53d860, 0x1b)
DC_LOC(2081, 3)
NewfullMap* game::GetWorldMapData()
{
    return &worldMap;
}

VA(0x004bb170, 0xD6)
DC_ADDRESS(0x0a65d4, 0xba)
MAC_ADDRESS(0x0cdfcc, 0xa4)
OD_ADDRESS(0x53d890, 0x9d)
DC_LOC(2089, 15)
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

VA(0x004bb250, 0x1AA)
DC_ADDRESS(0x0a6690, 0x12c)
MAC_ADDRESS(0x0ce070, 0x158)
DC_LOC(2112, 40)
int game::CreateBoat(int x, int y, int z, int owner, bool bIsRemoteMove, signed char type)
{
    int id = get_new_boat_id();
    if (id == -1)
        return -1;

    boat& thisBoat = boatPool[id];
    // Dreamcast line 2125 looks up this unused cell; VC6 drops it.
    NewmapCell* const boatCell = worldMap.cell(x, y, z);
    if (!bIsRemoteMove) {
        type_point location(x, y, z);
        SendMapChange(&CMCBuildBoat(location, giCurPlayer));
        record_show_boat(&thisBoat, location);
    }

    thisBoat.initialize();
    thisBoat.id = static_cast<unsigned char>(id);
    thisBoat.allocated = 1;
    thisBoat.type = type;
    thisBoat.mapX = x;
    thisBoat.mapY = y;
    thisBoat.mapZ = z;
    thisBoat.facing = 2;
    thisBoat.playerOwner = owner;
    thisBoat.occupying_hero = eHeroNone;
    thisBoat.occupied = 0;
    thisBoat.obscure_cell();
    return id;
}

DC_ADDRESS(0x0a67bc, 0x94)
DC_LOC(2158, 9)
int game::Scan(signed char* whichList, int start, int length)
{
    for (int i = start; i < start + length; ++i) {
        if (whichList[i] == -1)
            return i;
    }
    return -1;
}

DC_ADDRESS(0x0a6850, 0x86)
DC_LOC(2173, 13)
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
// SoD 3.1 /Od 0x53dc60 declares the classes, top, heroArray and a loop
// index for each loop. Its instructions equal ours (60.76%: every scratch
// register from the first loop's increment on is two rotation steps ahead),
// which is what dead code between the switch and the loop leaves at /Od
// (docs/reference/od-structure.md, "Dead code moves the scratch
// registers"). Byte-flat: the index declared ahead of the loop.
VA(0x004bb400, 0x1DC)
DC_ADDRESS(0x0a68d8, 0x3fc)
MAC_ADDRESS(0x0ce1c8, 0x1d0)
DC_LOC(2190, 78)
THeroID game::GetStartingHeroId(TTownType alignment, int playerPos, int mapPosition)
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
        heroClass1 = eClassPlanesWalker;
        heroClass2 = eClassElementalist;
        break;
    }

    int top = 0;
    THeroID heroArray[kNumHeroes];
    for (int heroIndex = 0; heroIndex < kNumHeroes; heroIndex++) {
        if (heroAllocInfo[heroIndex] == -1
            && m_heroPoolMap[heroIndex][playerPos]
            && (heroPool[heroIndex].hero_class == heroClass1
                || heroPool[heroIndex].hero_class == heroClass2)) {
            heroArray[top++] = THeroID(heroIndex);
        }
    }

    if (top == 0) {
        for (int heroIndex = 0; heroIndex < kNumHeroes; heroIndex++) {
            if (heroAllocInfo[heroIndex] == -1
                && m_heroPoolMap[heroIndex][playerPos]) {
                heroArray[top++] = THeroID(heroIndex);
            }
        }
    }

    return heroArray[Random(1, top) - 1];
}

// Mac counterpart 0:0xce398 has five ordered zero-fill/bitset/random calls;
// the 18-class and 156-hero loops identify its full 1932-byte span. Its
// zero-fill is the two-argument bzero ABI. ZeroMemory preserves the ordinary
// Windows SDK zeroing operation and selects only this Mac zero-fill routine;
// nonzero memset fills are untouched. std::fill_n emits stores and
// aggregate initialization copies a static 72-byte array instead.
// DC's THeroClass induction local is the function-scope local that B11
// names for the hero's class before incrementing counts[hero_class]
// (game.cpp:2300-2301). Mac's bitset<8>::reference layout stages the pool
// pointer and index before test, so both pool tests use operator[].
// Mac 0xce654..0xce6b8 directly loads the product version, then tests the
// installed-game context, alignment and the two Conflux counts in this
// order. A named version snapshot and a separately nested version guard are
// VC6-flat. CodeWarrior O2 and O4 and swapping the array declarations do
// not improve the Mac comparison (27.90% at O3).
// Complete adds the player lookup and preferredClass to the Dreamcast
// interface.
VA(0x004bb5e0, 0x282)
DC_ADDRESS(0x0a6cd4, 0x2fe)
MAC_ADDRESS(0x0ce398, 0x78c)  // anchor-global
DC_LOC(2275, 96)
THeroID game::GetNewHeroId(int playerPos, THeroClass excluded,
                          bool prefer_alignment,
                          THeroClass preferredClass)
{
    long total_count = 0;
    // CodeView records THeroID; Complete retains the same signed domain.
    THeroID hero_id;
    THeroClass hero_class;
    long weights[kNumHeroClasses];
    long counts[kNumHeroClasses];
    TTownType alignment = get_alignment(playerPos);
    long aligned_count;
    long choice;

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

    if (gpGame->iGameType >= 2
        && g_installedGameContext == GAME_CONTEXT_SOD
        && alignment != eTownConflux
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

VA(0x004bb870, 0x89)
DC_ADDRESS(0x0a6fd4, 0xa6)
MAC_ADDRESS(0x0ceb24, 0x5c)
OD_ADDRESS(0x53e450, 0x98)
DC_LOC(2373, 14)
int game::GetTownId(int x, int y, int z)
{
    for (int i = 0; i < townPool.size(); i++) {
        if (townPool[i].mapX == x && townPool[i].mapY == y && townPool[i].mapZ == z)
            return i;
    }
    return -1;
}

DC_ADDRESS(0x0a707c, 0x90)
DC_LOC(2390, 12)
int game::GetHeroId(type_point hero_location)
{
    for (int i = 0; i < kNumHeroes; ++i) {
        if (heroPool[i].get_location() == hero_location)
            return i;
    }
    return -1;
}

// Original GetMineId, game.cpp:2405. The ordinary helper
// scans x/y/z in that order and returns -1 after exhausting the mine pool.
// Inlined in RandomizeEvents's LIGHTHOUSE and MINE arms.
DC_ADDRESS(0x0a710c, 0xa6)
MAC_ADDRESS(0x0ceb80, 0x5c)
DC_LOC(2405, 11)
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

VA(0x004bb900, 0x87)
DC_ADDRESS(0x0a71b4, 0xc2)
MAC_ADDRESS(0x0cebdc, 0x5c)
OD_ADDRESS(0x53e660, 0x98)
DC_LOC(2419, 12)
int game::GetGeneratorId(int x, int y, int z)
{
    for (int i = 0; i < generatorPool.size(); i++) {
        if (generatorPool[i].mapX == x && generatorPool[i].mapY == y &&
            generatorPool[i].mapZ == z)
            return i;
    }
    return -1;
}

DC_ADDRESS(0x0a7278, 0xa6)
DC_LOC(2433, 12)
int game::GetGarrisonId(int x, int y, int z)
{
    for (int i = 0; i < garrisonPool.size(); ++i) {
        if (garrisonPool[i].mapX == x && garrisonPool[i].mapY == y
            && garrisonPool[i].mapZ == z)
            return i;
    }
    return -1;
}

// Dead in retail (never called; SoD 3.1 /Od 0x53e7e0, unconfirmed in
// Complete): nothing calls it, so the linker drops its body.
// DC retains this ordinary utility without a recorded named caller. Keep its
// source operation without assigning it a retail address or inventing a use.
DC_ADDRESS(0x0a7320, 0xf2)
OD_ADDRESS(0x53e7e0, 0xf6)
DC_LOC(2448, 41)
void GenerateStandardFileName(char* cLongName, char* cRetName)
{
    int i;
    int iLen;
    int iCharCtr;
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
        // DC line2482 assigns 999 to i (literal pool0xa74b2), then the
        // ordinary for increment and iLen test finish the short-name scan.
        if (iCharCtr >= 8)
            i = 999;
    }
    *cPeriod = '.';
    strcpy(cRetName + iCharCtr, cPeriod);
}

VA(0x004bb990, 0x1CF)
DC_ADDRESS(0x0a7414, 0xf8)
MAC_ADDRESS(0x0cec38, 0x104)
OD_ADDRESS(0x53e920, 0xc3)
DC_LOC(2492, 36)
int __fastcall game::loadString(TAbstractFile* infile, std::string& s)
{
    int count;
    short size;

    count = infile->read(&size, sizeof(size));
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

VA(0x004bbb60, 0xBB)
DC_ADDRESS(0x0a750c, 0xc2)
MAC_ADDRESS(0x0ced3c, 0xf0)
OD_ADDRESS(0x53ea20, 0xc5)
DC_LOC(2531, 31)
int __fastcall game::saveString(TAbstractFile* outfile, std::string& s)
{
    // DC game.cpp:2532 is unrecorded before the first write. Removing
    // this stream precondition expands saveString at the retained retail
    // calls in SaveSignPool (0x4b9301) and SaveRumours (0x4bbca1, 0x4bbd88).
    HOMM3_RELEASE_VERIFY(outfile != NULL);
    int count;
    short size = s.size();
    // Platform difference: Mac byte-swaps the length; Windows writes it
    // directly.
#if defined(__POWERPC__)
    count = outfile->write(&size, sizeof(size));
#else
    count = outfile->write(&size, sizeof(size));
#endif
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

VA(0x004bbc20, 0x21E)
DC_ADDRESS(0x0a75d0, 0x1f8)
MAC_ADDRESS(0x0cee2c, 0x194)
OD_ADDRESS(0x53eb20, 0x1d4)
DC_LOC(2564, 40)
int game::SaveRumours(TAbstractFile* outfile)
{
    int count;
    char bool_buffer;
    std::string current_rumour(cCurRumour);
    int rumour_list_size;
    TRumour* rit;

    count = saveString(outfile, current_rumour);
    if (count < 0)
        return -1;

    count = outfile->write(rumourAllocInfo, sizeof(rumourAllocInfo));
    if (count < sizeof(int))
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

VA(0x004bbe40, 0x294)
DC_ADDRESS(0x0a77c8, 0x192)
MAC_ADDRESS(0x0cefc0, 0x1b8)
DC_LOC(2607, 44)
int game::LoadRumours(TAbstractFile* infile)
{
    int count;
    char char_buffer;
    int int_buffer;
    std::basic_string<char, std::char_traits<char>, std::allocator<char> >
        current_rumour;

    count = loadString(infile, current_rumour);
    if (count < 0)
        return -1;

    strcpy(cCurRumour, current_rumour.c_str());
    count = infile->read(rumourAllocInfo, sizeof(rumourAllocInfo));
    if (count < sizeof(int))
        return -1;

    count = infile->read(&int_buffer, sizeof(int_buffer));
    if (count < sizeof(int_buffer))
        return -1;

    MapRumours.resize(int_buffer);
    for (TRumour* it = MapRumours.begin(); it != MapRumours.end(); ++it) {
        count = loadString(infile, it->RumourText);
        if (count < 0)
            return -1;
        count = infile->read(&char_buffer, sizeof(char_buffer));
        if (count < sizeof(char_buffer))
            return -1;
        it->Unavailable = char_buffer != 0;
    }
    return 1;
}

// Inlined in game::Save; Mac retains it.
DC_ADDRESS(0x0a795c, 0xc6)
MAC_ADDRESS(0x0cf178, 0xb0)
DC_LOC(2654, 15)
int game::SaveBlackMarkets(TAbstractFile* outfile)
{
    int count;
    char black_market_list_size = BlackMarkets.size();
    count = outfile->write(&black_market_list_size, sizeof(black_market_list_size));
    if (count < sizeof(black_market_list_size))
        return -1;
    count = outfile->write(&BlackMarkets[0], black_market_list_size * sizeof(TBlackMarket));
    if (count < black_market_list_size * sizeof(TBlackMarket))
        return -1;
    return 0;
}

// Inlined in game::Load; Mac retains it.
// DC calls clear, resize and operator[].
DC_ADDRESS(0x0a7a24, 0x98)
MAC_ADDRESS(0x0cf228, 0xc8)
DC_LOC(2672, 19)
int game::LoadBlackMarkets(TAbstractFile* infile)
{
    int count;
    char black_market_list_size;

    BlackMarkets.clear();
    count = infile->read(&black_market_list_size, sizeof(black_market_list_size));
    if (count < sizeof(black_market_list_size))
        return -1;
    BlackMarkets.resize(black_market_list_size);
    count = infile->read(&BlackMarkets[0], black_market_list_size * sizeof(TBlackMarket));
    if (count < black_market_list_size * sizeof(TBlackMarket))
        return -1;
    return 0;
}

// E:\gamedcs\game.cpp:2698; original load_vector / dest_vector.
// The point, long and university instances share this source template.
// DC gives these template emissions one source boundary, a short count,
// resize(count), subscript(0), and two guarded reads. Complete uses
// TAbstractFile.
// Retail Load's gate-pair arm zeroes its fill before resize:
// that is the native long default, not the old point-vector pointer union.
// Both reads go straight through the stream, each tested against its byte
// count. The point and long calls expand in game::Load. Direct
// payload-result returns change the retained creature-bank reader, so keep
// the two DC guards. The generic university fill stays an aggregate; its
// elemental-school initializer belongs only to the Conflux consumers (see
// type_university).
//
// Evidence: the SoD 3.1 /Od bodies (0x562230, 0x5624f0, 0x562580,
// 0x562610) make both virtual read calls themselves.
template <class T>
DC_ADDRESS(0x0c184c, 0x80)
DC_ADDRESS(0x0c19e8, 0x80)
DC_ADDRESS(0x0c1a68, 0x80)
DC_ADDRESS(0x0c1ae8, 0x84)
DC_LOC(2698, 12)
bool load_vector(TAbstractFile* infile, std::vector<T>& destVector)
{
    short count;
    if (infile->read(&count, sizeof(count)) < sizeof(count))
        return false;
    destVector.resize(count);
    if (infile->read(&destVector[0], count * sizeof(T)) < count * sizeof(T))
        return false;
    return true;
}

// E:\gamedcs\game.cpp:2716; original save_vector / src_vector.
// DC's count local and Mac's staged value are signed short. The guarded
// return gives retail's SETAE; direct boolean returns use SBB/INC. The
// point/long writer, resize, size, _Ucopy and _Ufill instances emit identical
// raw code, so retail's folded calls need no type adapter.
template <class T>
DC_ADDRESS(0x0c18cc, 0x84)
DC_ADDRESS(0x0c1dd4, 0x84)
DC_ADDRESS(0x0c1e58, 0x84)
DC_ADDRESS(0x0c1edc, 0x88)
DC_LOC(2716, 11)
bool save_vector(TAbstractFile* outfile, std::vector<T>& srcVector)
{
    short count = srcVector.size();
    if (outfile->write(&count, sizeof(count)) < sizeof(count))
        return false;
    if (outfile->write(&srcVector[0], count * sizeof(T)) < count * sizeof(T))
        return false;
    return true;
}

// Both DC instantiations have the same source rows and reference interface.
// Complete uses TAbstractFile in place of the DC gz handle; generator calls
// expand, while the creature-bank instantiation is retained at 0x4d2870.
template <class T>
DC_ADDRESS(0x0c1950, 0x98)
DC_ADDRESS(0x0c1b6c, 0x98)
DC_LOC(2733, 15)
bool load_object_vector(TAbstractFile* infile, std::vector<T>& destVector)
{
    short count;
    if (infile->read(&count, sizeof(count)) < sizeof(count))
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
DC_ADDRESS(0x0c1d38, 0x9c)
DC_ADDRESS(0x0c1f64, 0x9c)
DC_LOC(2754, 14)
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

// Inlined into load_object_vector. The fixed bands are the 0x38-byte army,
// seven 4-byte resources, the creature id and reward count; DC2783 then
// delegates the short-count artifact tail to load_vector.
DC_ADDRESS(0x0a7abc, 0xa4)
MAC_ADDRESS(0x0cf2f0, 0xf0)
DC_LOC(2774, 11)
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

// DC2791..2794 write the four fixed bands without checking each result;
// DC2795 returns save_vector for the artifact tail. Inlined in
// save_object_vector<type_creature_bank>.
DC_ADDRESS(0x0a7b60, 0x64)
MAC_ADDRESS(0x0cf3e0, 0xb0)
DC_LOC(2790, 7)
bool type_creature_bank::save(TAbstractFile* outfile)
{
    outfile->write(&guards, sizeof(guards));
    outfile->write(resources, sizeof(resources));
    outfile->write(&reward_creature, sizeof(reward_creature));
    outfile->write(&reward_creatures, sizeof(reward_creatures));
    return save_vector(outfile, artifacts);
}

VA(0x004bc0e0, 0x251)
DC_ADDRESS(0x0bceb4, 0x4c)
MAC_ADDRESS(0x0cf490, 0x260)
OD_ADDRESS(0x53f330, 0xab)
DC_LOC(1301, 9)  // Game.h
SavedGameHeader::SavedGameHeader()
{
    memset(id, 0, sizeof(id));
    strcpy(id, "H3SVG");
    version = 42;
}

VA(0x004bc350, 0x271)
DC_ADDRESS(0x0bcf00, 0x6c)
MAC_ADDRESS(0x0cf6f0, 0x330)  // anchor-caller (game::Save) + layout
OD_ADDRESS(0x53f410, 0x177)
DC_LOC(1312, 11)  // Game.h
void SavedGameHeader::Reset()
{
    if (gbInCampaign)
        strcpy(id, "H3SVC");
    else
        strcpy(id, "H3SVG");

    version = 42;
    m_gameVersion = gpGame->iGameType;

    m_campaign = gpGame->sCampaign;

    m_mapHeader = gpGame->sMapHeader;

    m_currentPlayer = giCurPlayer;
    m_mapSetup = gpGame->sSetup;
    m_campaignGame = gbInCampaign;
    m_fileName = gpGame->cGameFilename;
    m_difficultyRating = gpGame->difficultyRating;
    m_numDeadPlayers = gpGame->numDeadPlayers;
    memcpy(m_deadPlayer, gpGame->playerDead, sizeof(m_deadPlayer));

    for (int i = 0; i < kNumPlayers; ++i)
        m_humanPlayer[i] = gpGame->player[i].IsHuman();
}

// Complete serializes the expanded snapshot through its abstract stream.
VA(0x004bc5d0, 0x17A)
DC_ADDRESS(0x0bcf6c, 0x78)
MAC_ADDRESS(0x0cfa20, 0x214)  // anchor-layout + game::Save caller
DC_LOC(1325, 17)  // Game.h
int SavedGameHeader::Save(TAbstractFile* outfile)
{
    int count;
    char compatibilityBuffer[32];
    char fileNameBuffer[0x15f];

    outfile->write(id, sizeof(id));

    writeValue<int>(outfile, version);
    writeValue<int>(outfile, m_gameVersion);

    // Retail quirk: the 32 reserved bytes are written uninitialised, and so
    // is the file-name buffer's tail below.
    count = outfile->write(compatibilityBuffer, sizeof(compatibilityBuffer));
    if (count < sizeof(compatibilityBuffer))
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

// Complete reads versioned nested records through the abstract stream;
// Dreamcast uses gzread directly and records the checked ID-read count.
// The cleanup at 0x62b8bb addresses the temporary owner at ebp-0x1ac.
// Assigning the raw pointer first gives the same main body but puts
// the temporary at ebp-0x1b4. A named owner instead gives ebp-0x1a8.
VA(0x004bc750, 0x3D5)
DC_ADDRESS(0x0bcfe4, 0x78)
MAC_ADDRESS(0x0cfc34, 0x3a4)
OD_ADDRESS(0x53f7e0, 0x52e)
DC_LOC(1344, 22)  // Game.h
int SavedGameHeader::Load(TAbstractFile* infile)
{
    std::string openedName;
    bool inputWasProvided = infile != NULL;
    std::auto_ptr<TAbstractFile> ownedInput;
    int count;

    if (!inputWasProvided) {
        openedName = gpGame->sSetup.cFilename;
        chdir("games");
        try {
            ownedInput = std::auto_ptr<TAbstractFile>(
                new TGzFile(openedName.c_str(), "rb"));
        }
        catch (const TGzFile::TOpenFailure&) {
            return -1;
        }
        infile = ownedInput.get();
        chdir("..");
        if (!infile)
            return -1;
    }

    count = infile->read(id, sizeof(id));
    if (count < sizeof(id))
        return -1;

    version = readValue<int>(infile);
    if (version > 42)
        return -1;

    if (version >= 40) {
        m_gameVersion = readValue<int>(infile);
    } else {
        if (version < 25 && (version < 16 || version > 18))
            return -1;
        if (version <= 18)
            m_gameVersion = 0;
        else if (version <= 30)
            m_gameVersion = 1;
        else
            m_gameVersion = 2;
    }

    if (m_gameVersion == 1 &&
        g_installedGameContext == GAME_CONTEXT_SOD)
        return -1;

    char compatibilityBuffer[32];
    infile->read(compatibilityBuffer, sizeof(compatibilityBuffer));
    if (m_mapHeader.Load(infile, version) < 0)
        return -1;
    if (m_mapSetup.load(infile, version) < 0)
        return -1;

    m_campaignGame = readValue<short>(infile) != 0;
    if (m_campaignGame)
        m_campaign.load(infile, version);

    char fileNameBuffer[0x15f];
    infile->read(fileNameBuffer, sizeof(fileNameBuffer));
    m_fileName = fileNameBuffer;

    m_difficultyRating = readValue<short>(infile);
    m_numDeadPlayers = readValue<char>(infile);
    infile->read(m_deadPlayer, sizeof(m_deadPlayer));
    infile->read(m_humanPlayer, sizeof(m_humanPlayer));
    m_currentPlayer = readValue<int>(infile);

    if (!inputWasProvided)
        strcpy(m_mapSetup.cFilename, openedName.c_str());
    return 0;
}

// Complete reading belongs to SavedGameHeader::Load. The caller tests
// its result before restoring any game state and retains the snapshot for
// later version tests. This ordinary application phase owns the stores
// below. Mac retains the source boundary; its name and free-function binding
// are inferred.
// SoD 3.1 /Od 0x53fe60 takes the snapshot in ECX and no stack argument,
// behind Load in the object: a member of the snapshot there. It copies the
// human flags before the current player. As a member (const or not, either
// store order) the expansion in game::Load commutes one address in the
// generator pool loop, `lea ecx,[edi+eax]` for retail's `[eax+edi]`
// (99.99%; `vc6 states --knob handles` is flat over all 64 shifts), so the
// free function stays.
MAC_ADDRESS(0x0cffd8, 0x2d0)
void applySavedGameHeader(const SavedGameHeader& saved)
{
    // Every store in this block goes through gpGame, RELOADED from the
    // global for each one, not through the implicit `this` retail
    // already has in a register: `mov ecx,[gpGame] / mov [ecx+0x1f698],
    // edx`, then `mov ecx,[gpGame]` again for mapHeader, again for
    // setup, again for campaign, again for the filename. Do not cache
    // what retail reloads.
    gpGame->iGameType = saved.m_gameVersion;
    gpGame->sMapHeader = saved.m_mapHeader;
    gpGame->sSetup = saved.m_mapSetup;
    gbInCampaign = saved.m_campaignGame;
    gpGame->sCampaign = saved.m_campaign;
    strcpy(gpGame->cGameFilename, saved.m_fileName.c_str());
    gpGame->difficultyRating = saved.m_difficultyRating;
    gpGame->numDeadPlayers = saved.m_numDeadPlayers;
    memcpy(gpGame->playerDead, saved.m_deadPlayer,
           sizeof(gpGame->playerDead));
    memcpy(g_wasHuman, saved.m_humanPlayer, sizeof(saved.m_humanPlayer));
    giCurPlayer = saved.m_currentPlayer;
}

// Rebuilds the per-player shipyard indices after loading a map. DC
// constructs location before the two obscurer pointers and names
// vector::push_back directly.
VA(0x004bcb30, 0x26C)
DC_ADDRESS(0x0a8144, 0x28a)
MAC_ADDRESS(0x0d02a8, 0x274)  // sole caller game::Load
DC_LOC(2975, 44)
void game::setup_shipyards()
{
    type_point point;
    NewmapCell* cell;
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
                cell = gpGame->get_cell(point);

                if (cell->type == HERO) {
                    current_hero = gpGame->GetHero(cell->extraInfo);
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

// Complete loads a
// SavedGameHeader value and restores the acting-player and human-player state
// before the map pools. DC's gzread interface became TAbstractFile::read.
// Its scalar reads and final map-extra read stage their results through
// count.
// The /Od SoD 3.1 body (0x540290) reads the version through
// SavedGameHeader::getVersion (0x5414a0) at all 16 tests, declares the six
// staging scalars (Dreamcast's int_buffer among them) ahead of the snapshot,
// gives the hero-mask loop its own index and declares i ahead of the pool
// count, and passes the reserved-hero fill value as the enumerator (a
// four-byte temporary, 0x540833). One difference is left: it applies the
// snapshot through a member (see applySavedGameHeader); its jump lies in
// bucket 3726, which no SavedGameHeader or game spelling tried fits.
VA(0x004bcda0, 0xEC2)
DC_ADDRESS(0x0a83d0, 0x778)
MAC_ADDRESS(0x0d051c, 0x1eac)  // anchor-callee set (4 claimed pool loaders) + 'H3SVG'
DC_LOC(3026, 227)
int game::Load(TAbstractFile* infile)
{
    char char_buffer;
    unsigned char uchar_buffer;
    short short_buffer;
    unsigned short ushort_buffer;
    int int_buffer;
    int count;
    SavedGameHeader saved;
    if (saved.Load(infile))
        return -1;
    applySavedGameHeader(saved);

    clear_event_records();
    // DC calls SetMapSize later (game.cpp:3193), just before the map-extra
    // plane.
    SetMapSize(sMapHeader.Size, sMapHeader.Size);

    if (saved.getVersion() >= 41) {
        iWhichPlayerFoundGrail = readValue<char>(infile);
    } else {
        iWhichPlayerFoundGrail = -1;
    }

    if (saved.getVersion() >= 34) {
        infile->read(reservedArtifactInfo, sizeof(reservedArtifactInfo));
        infile->read(artifactAllocInfo, sizeof(artifactAllocInfo));
    } else if (saved.getVersion() >= 25) {
        infile->read(reservedArtifactInfo, 0x81);
        infile->read(artifactAllocInfo, 0x81);
    }

    if (saved.getVersion() >= 29)
        infile->read(m_ssDisabled, sizeof(m_ssDisabled));
    else
        std::fill_n(m_ssDisabled, sizeof(m_ssDisabled), false);

    if (LoadRumours(infile) < 0)
        return -1;

    if (LoadBlackMarkets(infile) < 0)
        return -1;

    if (worldMap.Load(infile, sMapHeader.Size, sMapHeader.HasTwoLayers,
                      saved.getVersion()) < 0)
        return -1;
    if (LoadSignPool(infile) < 0)
        return -1;
    if (LoadMinePool(infile, saved.getVersion()) < 0)
        return -1;

    if (!load_object_vector(infile, generatorPool))
        return -1;

    if (LoadGarrisonPool(infile, saved.getVersion()) < 0)
        return -1;
    if (LoadBoatPool(infile) < 0)
        return -1;

    // DC line 3073 calls LoadObeliskPool.
    if (LoadObeliskPool(infile) < 0)
        return -1;

    if (LoadPlayerData(infile, saved.getVersion()) < 0)
        return -1;

    if (LoadTownPool(infile, saved.getVersion()) < 0)
        return -1;

    if (LoadHeroPool(infile, saved.getVersion()) < 0)
        return -1;

    if (saved.getVersion() < 31) {
        // Dreamcast's game::tavern_heroes (THeroID[2] at +0xe188), dropped.
        unsigned char legacyTavernHeroes[8];
        if (infile->read(legacyTavernHeroes, sizeof(legacyTavernHeroes))
            < sizeof(legacyTavernHeroes))
            return -1;
    }

    // Two guarded reads, one per version arm; the 0x40 fill lives in the
    // short arm.
    if (saved.getVersion() >= 25) {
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

    if (saved.getVersion() >= 31) {
        for (int i = 0; i < kNumHeroes; ++i)
            m_heroPoolMap[i] = readPackedBits<kNumPlayers>(infile);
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
    // version test; game::Save's mirror writes iGameType as its own
    // eighth scalar.
    count = infile->read(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    if (saved.getVersion() < 40)
        iGameType = char_buffer;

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

    // Retail asks for all 32 bytes but accepts an eight-byte return here.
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

    // The four-byte slot game::Save writes as a literal zero. Retail reads
    // it into a stack dword and never looks at it again - the guard is the
    // only thing it is for.
    count = infile->read(&int_buffer, sizeof(int_buffer));
    if (count < sizeof(int_buffer))
        return -1;

    // The map-extra plane, the mirror of game::Save's write: HasTwoLevels
    // read through the GLOBAL gpGame rather than this->worldMap.
    int MapExtraSize = (MAP_HEIGHT * MAP_WIDTH) * gpGame->GetNumMapLevels();
    count = infile->read(mapExtra, MapExtraSize * sizeof(unsigned short));
    if (count < MapExtraSize * sizeof(unsigned short))
        return -1;

    int i;
    int poolCount = saved.getVersion() >= 32 ? MONOLITH_POOL_COUNT : LEGACY_MONOLITH_POOL_COUNT;
    for (i = 0; i < poolCount; ++i)
        load_vector(infile, two_way_liths[i]);
    for (i = 0; i < poolCount; ++i)
        load_vector(infile, lith_exits[i]);
    load_vector(infile, whirlpools);
    load_vector(infile, underground_gates);
    load_vector(infile, underground_gate_exits);
    load_vector(infile, university_pool);
    load_object_vector(infile, creature_banks);

    if (!load_recorded_events(infile, saved.getVersion()))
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

// Retained compiler-generated SCampaign memberwise assignment.
VA_COMPGEN(0x004bdc70, 0x309, IMPLICIT_COPY_ASSIGN, SCampaign)

VA(0x004be140, 0x11E)
DC_ADDRESS(0x0a8b48, 0x2a)
MAC_ADDRESS(0x0d2508, 0x228)
DC_LOC(3257, 6)
int SGameSetupOptions::save(TAbstractFile* outfile)
{
    // Retail bug: the second write sends m_color again (retail pushes
    // `this` and 8 twice, 0x4be14c..0x4be15d), so the handicaps are never
    // saved; load mirrors it and leaves m_handicap as constructed.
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
        writeValue<unsigned char>(outfile, startingHero[i]);
    }

    if (outfile->write(startingBonus, sizeof(startingBonus))
        < sizeof(startingBonus))
        return -1;
    return 0;
}

VA(0x004be260, 0x188)
MAC_ADDRESS(0x0d2730, 0x224)
int SGameSetupOptions::load(TAbstractFile* infile, int saveVersion)
{
    // Retail bug, as in save: the colours are read twice and m_handicap
    // is not read.
    infile->read(color, sizeof(color));
    infile->read(color, sizeof(handicap));
    infile->read(alignment, sizeof(alignment));
    infile->read(playerPos, sizeof(playerPos));

    difficulty = readValue<char>(infile);
    infile->read(cFilename, sizeof(cFilename));
    infile->read(m_path, sizeof(m_path));
    if (saveVersion < 28)
        strcpy(m_path, "maps");
    infile->read(canFlipFromToComputer, sizeof(canFlipFromToComputer));

    curSelectedPlayer = readValue<char>(infile);
    bThisFileInitialized = readValue<char>(infile) != 0;
    initializationNumHumans = readValue<char>(infile);
    turnDuration = readValue<char>(infile);

    for (int i = 0; i < 8; ++i)
        startingHero[i] = loadHeroId(infile, saveVersion);

    if (infile->read(startingBonus, sizeof(startingBonus))
        < sizeof(startingBonus))
        return -1;
    return 0;
}

// DC game.cpp:3311 records a distinct int count at sp+0x20 for
// scalar-write results. Helper-return guards use their own temporary, so keep
// their canonical calls separate from this status local. Complete moves the
// older campaign/header prefix into SavedGameHeader.
// Retail's four narrow scalar staging locals plus zero live at function scope;
// narrowing their lifetimes changes the frame. The hero-pool membership byte
// is an indexed one-byte array, local to the hero loop.
// The scalar write groups own no locals; removing their artificial scopes and
// testing save_vector directly preserves the natural lifetime of saved.
// The hero-pool masks go through the canonical packed-bit writer: retail's
// loop (0x4be6f1..0x4be73b) is its body - packed[0] cleared in the dead
// argument slot, bitset<8>::test called, `packed[index >> 3] |= 1 << (index
// & 7)` over an unsigned index, an unchecked one-byte write. As a charged
// root candidate (cb 107) it leaves the two lith-pool loops' save_vector calls
// and the following destructor copies retail's budget (92.81 -> 98.43%; a
// pasted loop expanded both save_vector calls).
// Dreamcast 3637/3638 computes MapExtraSize in its own statement and scales
// it at the write and at the test; retail forms levels*width*height in EAX
// and `lea edi,[eax+eax]` (98.43 -> 98.97%).
// Retail expands the writer's fill_n, which needs the root at cb 1709..1721
// (1690 unbraced; the same window keeps every other decision). The grail
// byte is homed in the dead outfile slot [ebp+0xb] that the inlined byte
// temporaries share, which writeValue's by-value parameter gives (a
// function-scope staging char takes a frame slot). The loop's own index is
// three units inside that; reusing i falls below the window's floor for the
// first lith-loop destructor (91.22%). Twenty braced error returns overshoot
// (cb 1730, 89.67%).
// The eighteen scalar and array short-write guards follow Dreamcast's
// unbraced returns. They leave the enclosing Windows inline budget open.
// Four release checks close it (cb 1681 -> 1711, 91.77 -> 100%): the stream
// before the header write, `gpGame == this` before the level count (the
// count is read through the global while this game's plane is written),
// a positive plane size and a live plane before its write. Each is an
// invariant the function relies on; none emits code. Two checks give 1695
// and three 1702..1704 (92.77%); `gpGame != NULL` in place of `== this`
// reaches 1709, the window's edge. Evidence: only the `outfile` check sits
// in a Dreamcast gap (3312..3318, as saveString's); the other three share
// the single unrecorded line 3636 before MapExtraSize (3637), and their
// number comes from retail's window alone.
// FLAGGED FOR CLEANUP (accepted for 100%): four HOMM3_RELEASE_VERIFY checks
// (outfile, gpGame == this, MapExtraSize > 0, mapExtra). /Od cannot show
// them. The body is otherwise the /Od SoD 3.1 one (0x541900): the
// heroAllocInfo write tested in place (no count store) and i declared for
// the lith loops after MapExtraSize; with those the checks still decide
// Complete (91.77% without them).
VA(0x004be3f0, 0xAA5)
DC_ADDRESS(0x0a8cd0, 0xcfe)
MAC_ADDRESS(0x0d2954, 0x1ba8)  // SavedGameHeader + write/pool callee sequence
DC_LOC(3311, 349)
int game::Save(TAbstractFile* outfile)
{
    char char_buffer;
    unsigned char extraByteValue;
    short short_buffer;
    unsigned short ushort_buffer;
    int zero;
    int count;
    SavedGameHeader saved;
    HOMM3_RELEASE_VERIFY(outfile != NULL);
    saved.Reset();
    if (saved.Save(outfile) < 0)
        return -1;

    writeValue<char>(outfile, iWhichPlayerFoundGrail);
    outfile->write(reservedArtifactInfo, sizeof(reservedArtifactInfo));
    outfile->write(artifactAllocInfo, sizeof(artifactAllocInfo));
    outfile->write(m_ssDisabled, sizeof(m_ssDisabled));

    if (SaveRumours(outfile) < 0)
        return -1;

    if (SaveBlackMarkets(outfile) < 0)
        return -1;

    if (worldMap.Save(outfile, sMapHeader.Size, sMapHeader.HasTwoLayers) < 0)
        return -1;
    // DC game.cpp:3515 names SaveSignPool; retail retains the call.
    // Restoring that helper's int result/index and separate char buffer
    // makes the old condition pin byte-inert: 59.5944% with or without it.
    // Control with the previous helper and no pin gives 50.1717%; both
    // retained helper bodies are exact. Keep the source facts, not the pin.
    if (SaveSignPool(outfile) < 0)
        return -1;
    if (SaveMinePool(outfile) < 0)
        return -1;

    if (!save_object_vector(outfile, generatorPool))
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

    // Complete's packed hero-player masks have no DC loop counterpart.
    // Retail retains bitset<8>::test. Reading through const operator[]
    // preserves that boundary without a pin (59.5944% for the whole save);
    // direct test(), including on a const reference, expands it (57.4921%).
    for (int heroId = 0; heroId < kNumHeroes; ++heroId)
        writePackedBits(outfile, m_heroPoolMap[heroId]);

    // The twelve guarded scalar writes. Retail carries FOUR temps for
    // them, not one: a char reused across writes 1-2 and 7-9, an unsigned
    // char for 5-6, a short for 3-4 and an unsigned short for 10-12. Those
    // four plus the literal-zero dword below are exactly the five slots
    // that take `sub esp` from our 0x5ac to retail's 0x5c0.
    // The word buffers must stay narrow, not `int`: retail loads 16 bits
    // (`mov dx, word ptr`) and stores 32 (`mov dword ptr [ebp-N], edx`),
    // which is VC6's narrow-local/widened-store idiom - an int local
    // would sign- or zero-extend on the load instead.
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
    // iGameType is an int member and retail writes only its low byte.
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

    // Six array writes. The first is retail's own inconsistency: it ASKS
    // for sizeof(cUniqueSystemID) == 0x20 and accepts 8. The compare is
    // unsigned (`jae`), so the bound has to be an unsigned expression;
    // sizeof(GuardFlags) is the one in scope that equals 8.
    // The original expression is not recoverable from the bytes - only
    // its value and its unsignedness are.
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
    // not through this->worldMap, and the *2 is applied LAST - retail's
    // `lea edi,[eax+eax]` follows both imuls. The count is computed once
    // into one local because a virtual call sits between its two uses.
    // Evidence: the SoD 3.1 /Od body (0x541900) multiplies height by width
    // before calling GetNumMapLevels.
    HOMM3_RELEASE_VERIFY(gpGame == this);
    int MapExtraSize =
        MAP_HEIGHT * MAP_WIDTH * gpGame->GetNumMapLevels();
    HOMM3_RELEASE_VERIFY(MapExtraSize > 0);
    HOMM3_RELEASE_VERIFY(mapExtra != NULL);
    count = outfile->write(mapExtra, MapExtraSize * sizeof(unsigned short));
    if (count < MapExtraSize * sizeof(unsigned short))
        return -1;

    // Keep the canonical pool writers; retail retains all seven calls.
    // Only the two lith loops test the result: the last five writes are
    // unchecked.
    for (int i = 0; i < MONOLITH_POOL_COUNT; ++i) {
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

    // Retail calls ~SavedGameHeader out of line at both final exits. The
    // recovered caller mass now selects that cleanup naturally.
    if (!save_recorded_events(outfile))
        return -1;

    return 0;
}

// The body is the /Od SoD 3.1 one (0x5427f0): the timer declared before
// the path buffer, and the timer stopped, traced and success returned after
// the try block.
VA(0x004beea0, 0x2F6)
DC_ADDRESS(0x0a99d0, 0x4b8)
MAC_ADDRESS(0x0d44fc, 0x2e8)
DC_LOC(3667, 117)
bool game::SaveGame(const char* filename, bool bDetermineSuffix,
                    bool bCampaignWinMode, bool compressIt, bool xferFile)
{
    char nameNoExtension[351] = {0};
    char saveName[351] = {0};
    CTimer saveGameTimer(1);
    char fullPath[351];

    saveGameTimer.start();
    if (!bCampaignWinMode)
        gpAdvManager->DemobilizeCurrHero(false, true);

    if (bDetermineSuffix) {
        strcpy(nameNoExtension, filename);
        strtok(nameNoExtension,
               DATA_COMPGEN(0x006603ec, saveExtensionDot, "."));
        if (gbInCampaign)
            sprintf(saveName,
                    DATA_COMPGEN(0x00677d98, nameWithExtensionFormat, "%s.%s"),
                    nameNoExtension,
                    DATA_COMPGEN(0x00677da4, campaignSaveSuffix, "CGM"));
        else if (is_tutorial)
            sprintf(saveName,
                    DATA_COMPGEN(0x00677d98, nameWithExtensionFormat, "%s.%s"),
                    nameNoExtension,
                    DATA_COMPGEN(0x00677da0, tutorialSaveSuffix, "TGM"));
        else
            sprintf(saveName,
                    DATA_COMPGEN(0x00677d90, saveSlotNameFormat, "%s.GM%d"),
                    nameNoExtension, giNumHumanPlayers);
    } else {
        strcpy(saveName, filename);
    }

    if (xferFile) {
        sprintf(fullPath,
                DATA_COMPGEN(0x00660358, processSearchFoundFormat, "%s%s"),
                DATA_COMPGEN(0x00677d88, dataDirectoryPrefix, ".\\DATA\\"),
                saveName);
    } else {
        sprintf(fullPath,
                DATA_COMPGEN(0x00660358, processSearchFoundFormat, "%s%s"),
                g_gamesDirectoryPrefix,
                saveName);
        // General text 77 and 109 are the two reserved auto-save names;
        // a save under either of them does not become the remembered one.
        if (strnicmp(saveName, (*GameText)[GENERAL_TEXT_AUTOSAVE_NAME], 8)
            && strnicmp(saveName, (*GameText)[GENERAL_TEXT_PLAYER_EXIT_SAVE_NAME], 8))
            strcpy(gpGame->cGameFilename, filename);
    }

    DEBUG_TRACE(("Saving file [%s]", fullPath));
    const char* compression =
        DATA_COMPGEN(0x00677d80, gzDeflateWriteMode, "wb6+");
    if (!compressIt)
        compression = DATA_COMPGEN(0x00677d78, gzStoreWriteMode, "wb0+");

    try {
        TGzFile outfile(fullPath, compression);
        Save(&outfile);
    } catch (const TGzFile::TOpenFailure&) {
        NormalDialog(
            format_string(
                (*GameText)[GENERAL_TEXT_SAVE_GAME_FAILED_FORMAT],
                filename).c_str(),
            NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return false;
    }
    saveGameTimer.stop();
    DEBUG_TRACE(("Saved Game Elapsed Time: %dms", saveGameTimer.elapsed()));
    return true;
}

// SoD 3.1 /Od 0x542d90 clears playerDead, playerHeroFaces, heroAllocInfo,
// m_heroPoolMap, obeliskPool and the spell and cartographer tables with
// std::fill_n, stores the grail radius and validity before the date, and
// writes gpAdvManager's flag directly. The two element counts are unsigned
// (sizeof quotients: the fill_n bodies 0x562b90 and 0x562be0 test them
// with jbe), and the obelisk fill is its own char instance (0x562c30).
VA(0x004bf1a0, 0x183)
DC_ADDRESS(0x0a9e88, 0x246)
MAC_ADDRESS(0x0d47e4, 0x3fc)
DC_LOC(3790, 50)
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

    strncpy(cGameFilename, (*GameText)[GENERAL_TEXT_NEW_GAME_SAVE_NAME], sizeof(cGameFilename));
    cGameFilename[sizeof(cGameFilename) - 1] = 0;
    std::fill_n(playerDead, sizeof(playerDead), 0);
    std::fill_n(playerHeroFaces, sizeof(playerHeroFaces) / sizeof(playerHeroFaces[0]),
                eHeroNone);

    ultimateX = -1;
    ultimateY = -1;
    ultimateZ = -1;
    ultimateRadius = 0x7f;
    ultimateValid = 0;
    month = 1;
    week = 1;
    day = 1;

    for (i = 0; i < kNumPlayers; ++i)
        cUniqueSystemID[i][0] = 0;

    numObelisks = 0;
    gpAdvManager->bCurHeroMobile = false;
    std::fill_n(heroAllocInfo, sizeof(heroAllocInfo), -1);
    std::fill_n(m_heroPoolMap, sizeof(m_heroPoolMap) / sizeof(m_heroPoolMap[0]),
                ~std::bitset<kNumPlayers>());

    for (i = 0; i < kNumHeroes; ++i) {
        heroExtraPool[i].reset(i);
        heroPool[i].initialize(i);
    }

    std::fill_n(obeliskPool, sizeof(obeliskPool), 0);
    std::fill_n(spellAllocInfo, sizeof(spellAllocInfo), false);
    std::fill_n(m_spellDisabledInfo, sizeof(m_spellDisabledInfo), false);
    std::fill_n(cartographerFlags, sizeof(cartographerFlags), 0);
}

VA(0x004bf330, 0x23B)
DC_ADDRESS(0x0aa0d0, 0x31e)
MAC_ADDRESS(0x0d4be0, 0x14c)
OD_ADDRESS(0x5430b0, 0x1cd)
DC_LOC(3842, 109)
int game::LoadGame(const char* filename, int bIsOrigData, int bIsQuickLoad)
{
    SetupOrigData();
    if (bIsOrigData)
        return 0;

    char cBuf[450];
    gbGameOver = 0;
    if (strnicmp(filename,
                  DATA_COMPGEN(0x00677da8, remoteSavePrefix, "RMT"),
                  3) == 0) {
        sprintf(cBuf,
                DATA_COMPGEN(0x00660358, processSearchFoundFormat, "%s%s"),
                DATA_COMPGEN(0x00677d88, dataDirectoryPrefix, ".\\DATA\\"),
                filename);
    } else {
        sprintf(cBuf,
                DATA_COMPGEN(0x00660358, processSearchFoundFormat, "%s%s"),
                g_gamesDirectoryPrefix,
                filename);
    }

    DEBUG_TRACE(("Loading game: [%s]", cBuf));
    try {
        TGzFile infile(
            cBuf, DATA_COMPGEN(0x00677d6c, gzReadMode, "rb"));

        long i;
        for (i = 0; i < MONOLITH_POOL_COUNT; ++i) {
            two_way_liths[i].clear();
            lith_exits[i].clear();
        }
        whirlpools.clear();
        underground_gates.clear();
        underground_gate_exits.clear();
        m_monsterIdentifiers.clear();

        // Dead in retail (never read; SoD 3.1 /Od 0x543223, unconfirmed in Complete):
        // Dreamcast stores the result in iRetVal. Mac returns success
        // after destroying the input stream, regardless of this value.
        int iRetVal = Load(&infile);
    } catch (const TGzFile::TOpenFailure&) {
        return 0;
    }
    return 1;
}

// DC records town_army as armyGroup&. townPool is subscripted directly,
// without GetTown's sentinel guard.
// The body is the /Od SoD 3.1 one (0x5432f0), with Dreamcast's local types:
// the week count reused for the roll limit, the level picked in a while
// loop, one slot counter for both army scans, the weakest-slot scan
// continuing past stronger stacks, the upgraded dwelling indexed in place
// and an early return before the upgrade pass.
VA(0x004bf570, 0x203)
DC_ADDRESS(0x0aa3f0, 0x308)
MAC_ADDRESS(0x0d4d2c, 0x2d4)
DC_LOC(3953, 74)
void game::GiveTroopsToNeutralTown(int iTownId)
{
    DATA(0x006779b0) static int level_weight[6] = { 2, 3, 4, 5, 4, 3 };
    long monster_level;
    int iRoll;
    long week_number = get_current_turn() / 7;
    town* current_town = &townPool[iTownId];

    week_number = min(week_number, 8) + 1;
    iRoll = Random(0, week_number) + Random(0, week_number)
          + Random(0, week_number);

    monster_level = 0;
    while (monster_level < 6 && level_weight[monster_level] < iRoll) {
        iRoll -= level_weight[monster_level];
        ++monster_level;
    }

    TTownType town_type = TTownType(current_town->townType);
    long slot;
    long amount;
    armyGroup& town_army = current_town->get_army();
    TCreatureType creature = gDwellingType[town_type][monster_level];
    TCreatureType upgraded_creature =
        gDwellingType[town_type][monster_level + TOWN_DWELLING_COUNT];
    if (town_army.get_creature_total(upgraded_creature))
        creature = upgraded_creature;

    amount = akCreatureTypeTraits[creature].growthRate;
    if (!town_army.CanJoin(creature)) {
        long worst_army = -1;
        long worst_value = amount * akCreatureTypeTraits[creature].AI_value;
        for (slot = 0; slot < armyGroup::ARMY_GROUP_SLOT_COUNT; ++slot) {
            long value = town_army.numTroops[slot]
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

    town_army.Add(creature, amount, -1);
    if (current_town->population[monster_level] < amount)
        current_town->population[monster_level] = 0;
    else
        current_town->population[monster_level] -= amount;

    if (current_town->population[monster_level + TOWN_DWELLING_COUNT] < amount)
        current_town->population[monster_level + TOWN_DWELLING_COUNT] = 0;
    else
        current_town->population[monster_level + TOWN_DWELLING_COUNT] -= amount;

    if (creature == upgraded_creature || Random(1, 100) > 5)
        return;
    for (slot = 0; slot < armyGroup::ARMY_GROUP_SLOT_COUNT; ++slot) {
        if (town_army.armies[slot] == creature)
            town_army.armies[slot] = upgraded_creature;
    }
}

DC_ADDRESS(0x0aa6f8, 0xe8)
MAC_ADDRESS(0x0d5000, 0x13c)
DC_LOC(4029, 19)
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

// Mac 0xd5290..0xd53bc tests each campaign/scenario pair in order and
// joins them at one disabled-normal-victory store (0xd53c8). Preserve that
// disjunction rather than a nested per-campaign assignment chain. VC6
// factors the comparisons and raises 91.1630% to 93.9000%. Direct named
// coordinate arguments to the canonical point constructor reach 94.8833%.
// DC game.cpp:4225 evaluates the three town-loss failures in one statement;
// Mac 0xd5a18..0xd5a84 retains the same short-circuit expression. Keep its
// signed team loop and direct owner reads. An artificial one-iteration loop
// with saved owner/team values lost that structure (94.8833 vs 95.4407%).
// DC records one shared int i for the player and hero scans; moving that
// declaration changes no function score.
// DC 4116..4124 and 4189..4197 join each hero result at a common break;
// 4140..4148 handles the invalid monster before the successful assignment.
// Keep those native arms and read the condition fields directly, including
// the victory type after the player queries. Removing its cached value and
// the provisional aggregate aliases raises the full body to 95.5519%.
// The defeat-hero test intentionally passes the owner directly to IsHumanTeam:
// DC4116 and Mac d5534..d5594 compare that owner with teamInfo[player]. Retail
// +0x1eb..+0x246 does the same; inserting GetTeam changes the native behavior.
// DC constructs each pool hero's point with type_point(short,short,short)
// from its coordinates (no get_location call): 96.28 -> 98.16%.
// DC 4156..4160 tests the captured town as IsHumanTeam(GetTeam(owner))
// with no team local, and names the campaign local `campaign`; both
// compile byte-identically. Residual: the lose-hero arm swaps the
// lchero/poolhero stack slots (retail -8/-0x10, like the defeat-hero arm)
// and the defeat-hero arm swaps esi/edi for i and the owner. Flat probes:
// either comparison's operand order, heroId=-1 before either point, an
// owner local, the pool point outside its loop, lchero at function scope,
// and 1..60 declarations at the top of the TU (no handle-period class).
// Hoisting the human-team count out of the hero loop drops to 88.29%.
// Also flat: `int team;` declared before numHumanTeams in either arm.
// 2026-12-06: one function-scope condition point for both arms, or one
// function-scope pool point, is byte-flat; both together are lower.
VA(0x004bf780, 0x6E2)
DC_ADDRESS(0x0aa7e0, 0x5c4)
MAC_ADDRESS(0x0d513c, 0x960)  // order-map + whole-function identity
OD_ADDRESS(0x5437a0, 0x664)
DC_LOC(4050, 181)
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

        const int map = sCampaign.getCurrentMap();
        const int campaign = sCampaign.getCurrentCampaign();
        if (num_living_players == 1) {
            sMapHeader.m_victoryCondition.AllowNormalVictory = false;
        } else if (gbInCampaign
                   && ((campaign == CAMPAIGN_EVIL2 && map == GAME_SCENARIO_0)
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
                       || (campaign == CAMPAIGN_YOG && map == GAME_SCENARIO_4))) {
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
            sMapHeader.m_victoryCondition.AllowNormalVictory = true;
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

// Original NewMap takes a THeroID pointer for playerHeroFaces.
// DC hasHero is an unsigned byte.
VA(0x004bfe70, 0x6A8)
DC_ADDRESS(0x0aada4, 0xb2a)
MAC_ADDRESS(0x0d5a9c, 0x8b4)
DC_LOC(4236, 230)
void game::NewMap(TAbstractFile* mapFile, THeroID* playerHeroFaces,
                  TCampaignBrief::ScenarioStruct* campaignContext, int gameVersion)
{
    // Dreamcast's local static: the seven-resource tutorial row.
    DATA(0x006779c8) static int tutorial_resources[NUM_RESOURCES] =
        { 50, 50, 50, 50, 50, 50, 50000 };
    int i;

    gbInNewGameSetup = 1;

    RandomizeHeroPool();

    numPlayers = kNumPlayers;
    numDeadPlayers = 0;
    if (gameVersion == -1 || gbInCampaign) {
        iGameType = 2;
        if (gbInCampaign) {
            if (sCampaign.getCurrentCampaign() < CAMPAIGN_AB)
                iGameType = 0;
            else if (sCampaign.getCurrentCampaign() < CAMPAIGN_CRAG)
                iGameType = 1;
        }
    } else {
        iGameType = gameVersion;
    }

    if (playerHeroFaces != NULL) {
        for (i = 0; i < kNumPlayers; ++i) {
            if (player[i].IsHuman()
                && sMapHeader.PlayerSlotAttributes[i].GenerateHero
                && playerHeroFaces[i] != eHeroNone) {
                THeroID HeroID = playerHeroFaces[i];
                heroAllocInfo[HeroID] = static_cast<signed char>(i);
                if (gpGame->sSetup.startingHero[i] == -1)
                    gpGame->sSetup.startingHero[i] = HeroID;
            }
        }
    }

    LoadMap(mapFile);

    for (i = 0; i < kNumPlayers; ++i) {
        player[i].color = static_cast<signed char>(i);
        player[i].numTowns = 0;
        player[i].currTown = -1;
        player[i].numHeroes = 0;
        player[i].currHero = -1;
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

    for (i = 0; i < worldMap.m_mapObjectData.size(); ++i)
        worldMap.m_mapObjectData[i]->setDefaultText();

    std::fill_n(playerDead, sizeof(playerDead), false);
    for (i = 0; i < kNumPlayers; ++i)
        playerDead[i] = player[i].numHeroes == 0 && player[i].numTowns == 0;

    week = 1;
    set_recruits();

    ValidateVictoryLossConditions(true);

    if (gbInCampaign && sCampaign.getCurrentCampaign() == CAMPAIGN_YOG) {
        hero* campaignHero = GetHero(eHeroSolmyr);
        if (campaignHero->get_artifact(eArtifactSlotSpellbook).type
            != eArtifactNone)
            campaignHero->remove_artifact(eArtifactSlotSpellbook);
        if (sCampaign.getCurrentMap() == GAME_SCENARIO_2)
            campaignHero->GiveArtifact(eArtifactAngelicAlliance, 0, false);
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
                player[i].personality = Random(0, 2);
                memcpy(player[i].resources,
                       gInitResourcesComputer[sSetup.difficulty],
                       sizeof(player[i].resources));
            }

            if (!gbInCampaign) {
                int temp = ArtifactGoldResource[i];
                bool hasHero = true;
                if (GetHero(player[i].heroes[0]) == NULL)
                    hasHero = false;
                if (temp == NEW_MAP_BONUS_RANDOM) {
                    if (hasHero)
                        temp = Random(0, 2);
                    else
                        temp = Random(1, 2);
                }
                gpGame->sSetup.startingBonus[i] =
                    static_cast<signed char>(temp);

                switch (temp) {
                case NEW_MAP_BONUS_ARTIFACT: {
                    int HeroID = gpGame->sSetup.startingHero[i];
                    if (HeroID == -1)
                        HeroID = player[i].heroes[0];
                    if (HeroID == -1)
                        break;
                    hero* curr_hero = GetHero(HeroID);
                    if (curr_hero != NULL) {
                        curr_hero->GiveArtifact(
                            GetRandomArtifactId(ArtifactClassTreasure), 1, true);
                    }
                    break;
                }
                case NEW_MAP_BONUS_GOLD:
                    player[i].resources[GOLD] += Random(5, 10) * 100;
                    break;
                case NEW_MAP_BONUS_RESOURCE: {
                    int extraRes = Random(3, 6);
                    switch (sSetup.alignment[i]) {
                    case eTownCastle: {
                        extraRes = Random(5, 10);
                        player[i].resources[WOOD] += extraRes;
                        player[i].resources[ORE] += extraRes;
                        break;
                    }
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
                    case eTownNecropolis: {
                        extraRes = Random(5, 10);
                        player[i].resources[WOOD] += extraRes;
                        player[i].resources[ORE] += extraRes;
                        break;
                    }
                    case eTownDungeon:
                        player[i].resources[SULFUR] += extraRes;
                        break;
                    case eTownStronghold: {
                        extraRes = Random(5, 10);
                        player[i].resources[WOOD] += extraRes;
                        player[i].resources[ORE] += extraRes;
                        break;
                    }
                    case eTownFortress: {
                        extraRes = Random(5, 10);
                        player[i].resources[WOOD] += extraRes;
                        player[i].resources[ORE] += extraRes;
                        break;
                    }
                    }
                    break;
                }
                }
            }

            if (sSetup.handicap[i]) {
                for (int j = 0; j < NUM_RESOURCES; ++j) {
                    player[i].resources[j] = static_cast<long>(
                        player[i].resources[j]
                        * (sSetup.handicap[i] == NEW_MAP_HANDICAP_MILD ? 0.85 : 0.7));
                }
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

// Retail-only PC wrapper between the DC NewMap and SetupFirstPlayer rows.
// Its two callers pass a directory, filename, optional eight-hero override,
// and game-version selector; the body constructs the zlib stream and hands
// exactly those latter two values to the stream-based NewMap overload.
// Keep path construction outside the try: only opening and using TGzFile
// participates in the TOpenFailure catch and its VC6 EH state. SoD 3.1 /Od
// 0x544c30 returns true after the try block, once the stream is destroyed.
// The `const` of path and name is unproven. The /Od SoD 3.1 build carries
// no names (the `PBD` in its config/od_baseline.tsv row is our own decorated
// name, paired to 0x544c30), and neither /Od nor retail code shows const on
// a pointer that is only read. Dreamcast `game::NewMap(char *MapName,
// THeroID *)` and HD Android `_ZN4game6NewMapEPcP7THeroID` name its
// single-string predecessor, not this function.
VA(0x004c0520, 0x106)
MAC_ADDRESS(0x0d6350, 0xc0)  // anchor-callers + contiguous catch funclets, retail-only
bool game::NewMap(const char* mapPath, const char* mapName,
                  THeroID* playerHeroFaces, int gameVersion)
{
    strcpy(gText, mapPath);
    strcat(gText,
           DATA_COMPGEN(0x00677dac, newMapPathSeparator, "\\"));
    strcat(gText, mapName);

    try {
        TGzFile mapFile(
            gText, DATA_COMPGEN(0x00677d6c, newMapGzReadMode, "rb"));
        NewMap(&mapFile, playerHeroFaces, NULL, gameVersion);
    } catch (const TGzFile::TOpenFailure&) {
        return false;
    }
    return true;
}

// Original: SetupFirstPlayer.
// Complete makes this a game member.
VA(0x004c0630, 0xB1)
DC_ADDRESS(0x0ab8d0, 0x9a)
MAC_ADDRESS(0x0d6410, 0xbc)
OD_ADDRESS(0x544d30, 0xb0)
DC_LOC(4474, 29)
void game::SetupFirstPlayer()
{
    // DC locals: startingPos, localPlayer. The calls at dc 0xab8f8 and
    // 0xab942 name IsHuman and GetLocalPlayerGamePos.
    int startingPos = -1;
    for (startingPos = 0; startingPos < kNumPlayers; ++startingPos) {
        if (IsHuman(startingPos))
            break;
    }

    giCurPlayer = startingPos;
    gpCurPlayer = &player[giCurPlayer];
    giCurPlayerBit = static_cast<unsigned char>(1 << giCurPlayer);

    int localPlayer = GetLocalPlayerGamePos();
    giCurWatchPlayerBit = static_cast<unsigned char>(1 << localPlayer);
    giCurWatchPlayer = localPlayer;
    g_playerTurn = giCurPlayer;
}

DC_ADDRESS(0x0ab96c, 0x66)
MAC_ADDRESS(0x0d64cc, 0xb4)
DC_LOC(4509, 9)
static void RandomizeScholar(NewmapCell* cell)
{
    if (cell->GetScholarAward() != const_scholar_primary_skill) {
        // DC game.cpp:4515 keeps Random inside the SetScholar expression.
        cell->SetScholar(cell->GetScholarAward(),
            TPrimarySkill(Random(0, 3)),
            cell->GetScholarSecondarySkill(), cell->GetScholarSpell());
    }
}

// DC 4538 frees the artifact through artifact_info->price (and #-16); Mac
// 0xd65b4 stores zero into the same four-bit field.
DC_ADDRESS(0x0ab9d4, 0x2c8)
MAC_ADDRESS(0x0d6580, 0x50)
DC_LOC(4524, 84)
static void RandomizeArtifact(NewmapCell* cell)
{
    // SoD 3.1's body (/Od 0x546f30).
    // Dead in retail (never reached; SoD 3.1 /Od 0x546f30, confirmed in
    // Complete): every arm but the free one. The roll is overwritten with 0
    // right after it is drawn (paid and guarded artifacts were switched off in
    // RoE 1.4), so /O2 keeps only the Random call and the free price.
    short roll;
    MapArtifactInfo* info;
    int artifactCost;
    int count;
    int fightValue;
    int monster;
    if (cell->IsCustomized())
        return;
    info = &cell->artifact_info;
    roll = Random(0, 99);
    roll = 0;
    if (roll < 48) {
        info->price = const_free_artifact;
    } else if (roll < 54) {
        info->price = const_artifact_requires_wisdom;
    } else if (roll < 60) {
        info->price = const_artifact_requires_leadership;
    } else if (roll < 80) {
        switch (akArtifactTraits[cell->objectIndex].m_class) {
        case ArtifactClassTreasure:
            info->price = const_artifact_costs_2000;
            break;
        case ArtifactClassMinor:
            info->price = const_artifact_costs_2500;
            break;
        default:
            info->price = const_artifact_costs_3000;
        }
        info->resource_price = EGameResource(Random(0, 5));
    } else {
        artifactCost = akArtifactTraits[cell->objectIndex].m_cost;
        count = 0;
        monster = eCreatureCatapult;
        if (!gpGame->iGameType)
            monster = eCreaturePixie;
        while (--monster >= 0) {
            if (akCreatureTypeTraits[monster].AI_value > artifactCost)
                continue;
            if (akCreatureTypeTraits[monster].level < 0)
                continue;
            count++;
        }
        if (count == 0) {
            info->price = const_free_artifact;
            return;
        }
        count = Random(1, count);
        monster = eCreatureCatapult;
        if (!gpGame->iGameType)
            monster = eCreaturePixie;
        while (--monster >= 0) {
            if (akCreatureTypeTraits[monster].AI_value > artifactCost)
                continue;
            if (akCreatureTypeTraits[monster].level < 0)
                continue;
            count--;
            if (count == 0)
                break;
        }
        fightValue = akCreatureTypeTraits[monster].AI_value;
        info->guard = TCreatureType(monster);
        info->price = const_artifact_defended;
        info->guard_qty = (artifactCost + fightValue / 2) / fightValue;
    }
}

// Mac retains this helper; RandomizeEvents and PerWeek call it. It stores
// creature and growth.
MAC_ADDRESS(0x0d65d0, 0x5c)
static void randomizeRefugeeCamp(NewmapCell* cell)
{
    TCreatureType creature = gpGame->GetRandomMonster(0, 6);
    cell->objectIndex = creature;
    cell->extraInfo = akCreatureTypeTraits[creature].growthRate;
}

DC_ADDRESS(0x0abc9c, 0xb0)
MAC_ADDRESS(0x0d662c, 0x9c)
DC_LOC(4613, 20)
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

DC_ADDRESS(0x0abd4c, 0x5c)
MAC_ADDRESS(0x0d66c8, 0x64)
DC_LOC(4639, 10)
static void RandomizeShrine(NewmapCell* cell, const int level)
{
    // SoD 3.1 (/Od 0x5473a0, and RandomizeWiseTree at 0x5475c0) reads the
    // spell and clears the visit bits through the fields; Dreamcast calls
    // GetShrineSpell and clear_visited_bits here. SoD is the closer
    // ancestor of Complete.
    SpellID spell = SpellID(cell->shrine_info.spell);
    if (spell == eSpellNone) {
        spell = gpGame->GetRandomSpell(level);
        cell->shrine_info.spell = spell;
    }
    cell->shrine_info.visited_bits = 0;
}

// Inlined in RandomizeEvents.
DC_ADDRESS(0x0abda8, 0x86)
MAC_ADDRESS(0x0d672c, 0x118)
DC_LOC(4654, 22)
static void randomize_wagon(NewmapCell* cell)
{
    int i = Random(0, 99);
    // DC game.cpp:4662 has both Random calls in SetWagon's expression.
    // Keep them there; the conversion itself has no recovered helper.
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

// DC 4682..4684 writes the id, clears visit bits, then draws the price;
// SoD 3.1 (/Od 0x5475c0) clears them through the field, not
// clear_visited_bits.
// Complete's TREE_OF_KNOWLEDGE arm preserves those same packed lanes.
DC_ADDRESS(0x0abe30, 0x5e)
MAC_ADDRESS(0x0d6844, 0x60)
DC_LOC(4681, 5)
static void RandomizeWiseTree(short id, NewmapCell* cell)
{
    cell->tree_info.id = id;
    cell->tree_info.visited_bits = 0;
    cell->tree_info.price = WiseTreePrices(Random(0, 2));
}

DC_ADDRESS(0x0abe90, 0xe6)
MAC_ADDRESS(0x0d68a4, 0xe8)
DC_LOC(4691, 28)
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

// CodeView names separate i/level locals and the set_tomb boundary.
DC_ADDRESS(0x0abf78, 0x6e)
MAC_ADDRESS(0x0d698c, 0xa0)
DC_LOC(4724, 24)
static void randomize_tomb(NewmapCell* cell)
{
    int i = Random(0, 99);
    int level;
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

DC_ADDRESS(0x0abfe8, 0x60)
MAC_ADDRESS(0x0d6a2c, 0x118)
DC_LOC(4753, 12)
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

    // Mac 0xd6af8 and retail RandomizeEvents both store the drawn spell
    // back into i's address-taken home before passing it to set_pyramid.
    i = possibleSpells[Random(0, possibleSpells.size() - 1)];
    cell->set_pyramid(true, SpellID(i));
    cell->clear_visited_bits();
}

// Retail builds one availability bit per secondary skill from the
// scenario's disabled-skill row, draws four distinct set bits, and appends
// those four skills as one native university record.
// Dreamcast CodeView attests university/used/choice/i and the
// TSecondarySkill type of skill.
VA(0x004c06f0, 0x179)
DC_ADDRESS(0x0ac048, 0x11e)
MAC_ADDRESS(0x0d6b44, 0x13c)  // dc-order + member receiver
OD_ADDRESS(0x544e10, 0x174)
DC_LOC(4770, 29)
void game::randomize_university(NewmapCell* cell)
{
    // As the /Od SoD 3.1 body has it (0x544e10): the first loop's counter
    // walks the skills again, an empty for skipping the unavailable ones;
    // the visit bits and the pool index are stored through the bitfields.
    type_university university;
    std::bitset<kNumSecSkills> availableSkills;
    long i;
    for (i = 0; i < kNumSecSkills; ++i)
        availableSkills[i] = !gpGame->m_ssDisabled[i];

    int availableCount = availableSkills.count();
    for (long slot = 0; slot < 4; ++slot) {
        long choice = Random(0, availableCount - 1);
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

// Inlined in RandomizeEvents. DC proves the
// TSecondarySkill local but predates Complete's mask filtering.
// The body is SoD 3.1's (/Od 0x547970, byte-equal at /ZI), including the
// filter on the map's disabled skills: `int i` serves both loops and the
// count is overwritten by its own draw.
DC_ADDRESS(0x0ac168, 0x3a)
MAC_ADDRESS(0x0d6c80, 0x16c)
DC_LOC(4804, 9)
static void randomize_witch_hut(NewmapCell* cell)
{
    int i;
    std::bitset<kNumSecSkills> possibleSkills(cell->extraInfo);
    int count;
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

// The body is the /Od SoD 3.1 one (0x544ff0): x, y and the roll i declared
// at the top and shared by both scans, the obelisk test with the return as
// its else arm.
VA(0x004c0870, 0x22A)
DC_ADDRESS(0x0ac1a4, 0x2ee)
MAC_ADDRESS(0x0d6dec, 0x270)
DC_LOC(4816, 88)
void game::RandomizeHolyGrail()
{
    int x;
    int y;
    int i;

    if (ultimateRadius == 0 && ultimateX != -1) {
        ultimateValid = 1;
        return;
    }

    if (ultimateX == -1) {
        if (numObelisks > 0) {
            ultimateX = MAP_WIDTH / 2;
            ultimateY = MAP_HEIGHT / 2;
            ultimateZ = Random(1, GetNumMapLevels()) - 1;
            ultimateRadius = 0x7f;
        } else {
            return;
        }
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

    // Quirk: with no diggable cell in range this rolls random(0, -1), and on
    // a one-level map the level has been flipped to 1 by then.
    i = Random(0, numValidCells - 1);
    numValidCells = 0;
    for (x = ultimateXLow; x <= ultimateXHigh; ++x) {
        for (y = ultimateYLow; y <= ultimateYHigh; ++y) {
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

VA(0x004c0aa0, 0xBE)
DC_ADDRESS(0x0ac494, 0x1a6)
MAC_ADDRESS(0x0d705c, 0x104)
OD_ADDRESS(0x5453b0, 0xf2)
DC_LOC(4907, 38)
void game::InitRandomArtifacts()
{
    std::copy(reservedArtifactInfo,
              reservedArtifactInfo + sizeof(reservedArtifactInfo), artifactAllocInfo);

    int x;
    int y;
    int z;
    for (z = 0; z < GetNumMapLevels(); ++z) {
        for (x = 0; x < MAP_WIDTH; ++x) {
            for (y = 0; y < MAP_HEIGHT; ++y) {
                NewmapCell* tempCell = worldMap.cell(x, y, z);
                if (tempCell->type == ARTIFACT && tempCell->is_trigger)
                    artifactAllocInfo[tempCell->objectIndex] = true;
            }
        }
    }
}

// Pairs each underground gate with its nearest partner: equal z rejects a
// pair, squared x/y distances decide, and both partner indices are stored.
// E:\\gamedcs\\game.cpp:4950
// The body is the /Od SoD 3.1 one (0x5454e0): i, j, the two gates, closest,
// distance and best_distance declared in that order; x before y.
VA(0x004c0b60, 0x160)
DC_ADDRESS(0x0ac63c, 0x2d4)
MAC_ADDRESS(0x0d7160, 0x180)  // dc-order + NewMap caller
DC_LOC(4950, 48)
void game::match_underground_gates()
{
    long i;
    long j;
    type_point current_gate;
    type_point exit_point;
    long closest;
    long distance;
    long best_distance = 0;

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

// Assign every stateful adventure-map object its new-game payload.  The
// Dreamcast line table supplies the source identity and local roster; the PC
// switch domain, every call, every constant and every packed-field write are
// recovered from retail 0x4c0cc0.  Five creature-bank cases deliberately own
// separate block locals: retail carries five EH states and five independent
// vector<TArtifact> teardown paths for exactly those records.
//
// Historical probes below predate the recovered helper calls and removal of
// all inline-depth controls; their scores describe that older source model.
// 86.92752% wall, 2026-08-22. The semantic skeleton is closed at 213 blocks
// on both sides (88 candidate branches against retail's 87), and the frame is
// within one dword (`0x334` against `0x330`). The remaining deltas are bounded
// compiler-layout classes: retail places BLACK_BOX's ANY and RELIC arms in the
// hot run while this CL places only ANY there; each bank cleanup expands the
// record destructor by exactly one layer in retail; MAGIC_SPRING recomputes
// its left-cell expression where our equivalent local reuses it; and retail
// inlines bitset-reference conversion while leaving its nested test as a call.
// Moving RELIC in source order, `inline_depth(1)` on the bank cleanups,
// repeating the MAGIC_SPRING expression, and hoisting either Witch reference
// conversion were each measured separately and rejected by the ratchet.
// RE-MEASURED 2026-09-05, and the RELIC verdict now has a mechanism worth
// recording. Retail emits FIVE BLACK_BOX arms but SIX artifact-class call
// sites: ANY (0xe) and RELIC (0x10) sit adjacent in the hot run at
// retail+0x351/+0x361 while TREASURE/MINOR/MAJOR are cross-jumped onto
// SHIPWRECK_SURVIVOR's threshold chain, whose OWN relic arm survives
// separately at retail+0xf7d. Writing RELIC second in the source (ANY,
// RELIC, TREASURE, MINOR, MAJOR) reproduces the hot pair exactly and takes
// the block skeleton from 9 exact / 131 flow-kind to 54 exact / 68 - by
// far the largest structural move available here - but the cross-jumper
// then merges SHIPWRECK's relic arm BACKWARDS into the new hot copy
// instead of keeping both, so one site is still missing and fuzzy reads
// 86.7325 against 86.9275. The residual is which of two identical blocks
// the cross-jumper elects as canonical, not a source fact; re-take this
// pairing if a later change gives the two blocks different predecessors.
// That model's two remaining real call divergences were over-expansions:
// retail CALLS ExtraInfoUnion::SetWagon(EGameResource,
// short) at randomize_wagon's first store and ExtraInfoUnion::set_pyramid
// at randomize_pyramid's, and this CL expands both.
// 2026-09-06, polish lane 48. READ predict-inline's census HERE BEFORE
// trusting it: most of its reported divergence is COMDAT NAME FOLDING, not
// an inline decision. VC6 emits one body for every POD-pointer vector and
// one for every bitset whose _Nw agrees, so `~type_creature_bank` x5 +
// `~vector<long>` x1 IS retail's `~vector<widget*>` x6; `bitset<5>::
// operator[]` x3 + `bitset<28>::operator[]` x3 IS retail's `bitset<145>::
// operator[]` x6; `vector<type_point>::insert` x4 + `vector<long>::insert`
// x1 IS retail's `vector<widget*>::insert` x5; and the two one-argument
// inserts pair off likewise. All four net to zero.
// The REAL frontier deltas, after that reduction, are four: (1) four bitset
// constructor sites where retail expands the ctor and calls `_Tidy`
// (bitset<5> x3, bitset<28> x1) while the depth-0 pins here emit a ctor
// call instead - the same midpoint LoadMap's note describes, and the same
// candidate fix; (2) two `reference::operator bool` sites where retail
// expands the conversion and calls `test`; (3) SetWagon(EGameResource,
// short) and set_pyramid, both already recorded above; (4) the RELIC arm.
// GetRandomArtifactId's 17-vs-18 call census IS that RELIC arm and NOT a
// missing statement - verified by disassembly: retail's jump table at
// +0x14a dispatches BLACK_BOX's five arms, keeps ANY (`push 0xe`, +0x155)
// and RELIC (`push 0x10`, +0x165) as its own hot pair and cross-jumps
// TREASURE/MINOR/MAJOR away, then runs the seven-call BLACK_MARKET record
// (+0x175..+0x1cf) into vector<TBlackMarket>::insert - nine calls there
// against our eight, with the other nine sites in each object agreeing
// exactly. Do not go looking for an eighteenth source call site.
// DC records int new_owner; Mac 0xd7f08..0xd7f50 widens the saved byte
// before passing it to ClaimShipyard. Keep that procedure local and the
// point constructors as call-argument temporaries at the recorded push_back
// and claim sites; all canonical helper calls remain intact. Mac 0xd7dfc
// calls randomizeRefugeeCamp, so the refugee-camp arm uses that shared helper
// (80.00%; 84.79% with its body written in place).
// DC 5349 calls cell(x-1,y,z) separately for the type and trigger tests,
// then 5351 calls it again for extraInfo. Retail 0x4c17d0..0x4c1846
// repeats the address calculation; a cached left pointer erases those
// source calls. Restore the compound guard and its else setter/increment:
// 80.0034 -> 87.8205 in two reproduced source-family states, with no
// sibling MAX loss. Mac 0xd7c10..0xd7c78 combines the three calculations.
// DC 5121..5123 and Mac 0xd75b4..0xd75d4 keep bank visits, index and
// empty as three field operations. The RESOURCE arm likewise dispatches
// type before its two quantity guards (DC 5439..5455, Mac 0xd7e04..0xd7e78).
// Restoring those typed operations together reaches 89.2299%; the five
// distinct bank lifetimes and all canonical helper calls remain intact.
// DC 5008..5027 proves counter initialization order through the named
// stack homes (Mac d730c..d739c retains the live counters). The CodeView
// local listing does not establish declaration order. ExtraInfoUnion is
// NewmapCell's canonical base: use its inherited setters directly, as in
// DC ad278..ad280, including within scholar/shrine/tomb/witch helpers.
// DC 5127 passes the bank type field directly without a conversion scope.
// These combined recoveries reach 89.6121% from 89.2441% in reproduced
// source families, preserving every canonical body/call and sibling MAX.
// Inline replay (2026-10-25): this caller at cb 2701..2725 (ours 2868)
// reproduces every retail call difference once folded labels are read:
// randomize_wagon keeps SetWagon(resource, amount) (0x4c2360) and the witch
// hut keeps bitset<28>(unsigned long) (0x4cf870), operator[] x2 (labelled
// bitset<145>) and reference::operator= instead of _Tidy and two set calls.
// The same budget results from ~300 more units expanded before the wagon.
// Mac's 93-call stream and DC's direct initialize_creature_bank,
// GetRandomArtifactId and push_back calls rule out an extracted bank or
// black-market helper; the missing source fact is not yet identified.
// 2026-11-23: DC 5190 advances numDeadGuy once after both SetSkeleton arms
// (retail duplicates that increment into each arm); DC 5283/5284 read the
// garrison index from the cell without id; DC 5309 stores GetMineId through
// a fresh cell lookup; randomize_pyramid stores its draw back into i as Mac
// 0xd6af8 does; the witch-hut scan ends at --choice <= 0 (Mac addic./ble).
// Together 90.8205 -> 93.69%. Neutral DC shapes kept: obelisk 5410/5411
// as two statements and SHIPWRECK_SURVIVOR's draw in i (DC sp+0x68).
// Declaring x/y/z adjacently changes nothing. Residual: retail caches z in
// edx across the loop nest (pushing it directly in both generator messages)
// and x/y take swapped frame slots; the caller still has more inline budget
// than retail (predict-inline cb 2884, no single-cb window), so SetWagon and
// the witch-hut bitset ctor/operator[] still expand here. The wagon needs a
// nested budget under 87 (now (1142-112)/11 = 93) and the witch hut one in
// 42..82 (now 278): about 300 more spent before the wagon fixes both.
// DC 5121/5204/5217/5230/5243 clear the bank visit bits without the
// clear_visited_bits call DC makes at 5271/5559/5583, so the bank arms write
// creature_bank_info.m_visitedBits (byte-flat). Failed probes: the DC form
// without a lith pool pointer (93.50%), monster_info.m_qty for the 0xfff
// test (93.20%).
// 2026-12-04: DC 5212/5225/5238/5251 carry each special bank's destructor
// call and its branch to the loop tail on one row inside the block (scope
// depth 9), where CREATURE_BANK's destructor (5129) and break (5130, depth 8)
// are two rows: the four special arms end in `break;` before their closing
// brace (root cost +2 per arm, same bytes).
// Dreamcast also braces 41 case and arm bodies this source leaves bare and
// leaves UNDERGROUND_GATE and WATER_WHEEL bare (5044 ARENA at depth 9 against
// 5050 ARTIFACT at 8, and so on for every one-statement arm; the black-box
// and RESOURCE inner cases, the fountain arms and the survivor chain too).
// Written that way the root costs 2996 and retail's seven decisions need
// 2742..2761 (or one free trailing site with 2777..2803, two with 2823..2844,
// three with 2870..2880): the witch hut then expands bitset::count as well
// (92.62%, and count loses its body), so the braces are not adopted until
// the 235..254 tuples are found (build/match-gm5/re-dc-braces.patch).
// What the replay rules out as their source: type_creature_bank's
// constructor at +94..101 or its destructor at 94..101 fit this root, but
// load_object_vector<type_creature_bank> (exact) allows at most +25 before
// its nested resize loses the first size(); the statement rows equal
// Dreamcast's one for one (242 against 241); all 92 conversions together are
// worth 92.
// 2026-12-05 (lane LB): randomize_witch_hut is the root's last candidate
// (budget 598, nothing after it, cost 274: nested 324). Its own decisions
// alone would follow from a cost of 516..556 or three to six free sites after
// it; with the wagon's (nested under 71 so that both SetWagon overloads stay
// calls) only five or more trailing sites fit, which breaks other decisions.
// The bitset<28>(unsigned long) constructor is the pinned SP3 <bitset> body.
// 2026-11-28 budget census (`predict-inline --tu game --root RandomizeEvents`
// with --cb, --add, --cost, --solve; docs/vc6/inliner.md, "A shared inline's
// cost is a constraint from every TU"). Retail keeps five calls we expand:
// SetWagon(resource, amount) and, in the witch hut, the bitset<28> ctor,
// operator[] x2 and reference::operator=. They are seven traced decisions;
// the other ~250 agree. Retail's witch hut nested budget is 42..82 (ours 302)
// and the wagon's under 87 (ours 95), i.e. about 310..350 more budget is
// spent before the witch hut. Exact single levers: root cb 2734..2753 (ours
// 2907); NewfullMap::cell charged 55..57 at its six sites (ours 37); at the
// five bank sites ~type_creature_bank 62..69 (35), type_creature_bank()
// 123..130 (61) or vector<type_creature_bank>::push_back 62..69 (37, library).
// One to three free sites after the witch hut also fit with cb 2778..2794,
// 2824..2836 or 2870..2876. DC's call roster (6 cell, 5 type_point, 4 mine [],
// no accessor calls) agrees with this source and names none of them.
// With those decisions matched the instruction stream equals retail's (99.99%
// to 100.00%), so the loop-head z/x/y allocation difference is a consequence.
// Probes that do not supply it:
//  - A release-elided carrier in cell() (DC leaves line 890/896 unrecorded in
//    both overloads; cell(type_point) 906/907 has no gap). A dead arm
//    `static_cast<void>(1 ? 0 : (x < m_size && y))` in both overloads (cell
//    cost 56, no live operand read) gives 100.00% here (game 288/294), and a
//    live VERIFY such as x < m_size && y < m_size stops at 98.13% because any
//    x/y read costs the `x - 1` and `x + cellX - 2` displacement folds. Not
//    kept: the text is invented and cost 56 is charged at every cell() site,
//    so 25 rows that are exact now leave 100% (14 advmgr rows, 3 ai_player,
//    2 puzzlewindow, game's own ClaimShipyard 72.15%, mapcell StampObject,
//    overview's TOverviewWindow constructor, philai moveHero, events
//    DoCombat, town BuildBuilding) and only customcampaign
//    initializeCrossoverHero gains (CUR 96.16 -> 97.31). The const overload
//    adds nothing. Retail's cell() is therefore not 55..57.
//  - One cell-side setter for the bank arms' three stores: root cb 2777 but
//    charged at every site (86.38%; randomize_witch_hut and set_tomb stay calls).
//  - Free accessor sites: nothing in DC or the retail code supports any.
//  - Dreamcast's CodeView scopes declare thismarket (+095..+104), luckbonus
//    (+259..+268), restype/resqty (+288..+292), newowner (+498..+500) and
//    thisobj (+562..+572) inside their case blocks. Moving all five (or the
//    market alone, or the four scalars alone) measures 93.20% with the root at
//    cb 2911, further from the 2734..2753 window, so they stay at function
//    scope. Dreamcast records 115 scopes against our 78, so missing braces are
//    not the difference either.
// Earlier probes, measured at 87.01% and rejected: reordering the black-box
// arms so the relic comes second (-0.20); pinning the two-argument SetWagon
// (-1.51, a knock-on re-price); narrowing RandomizeShrine's bitset pin to
// the subscript alone so the ctor expands onto retail's `_Tidy` call
// (-0.50). At that state retail emitted a separate jump-table arm for
// g_blackBoxRandomRelic (0x4c19d1) where this build's cross-jumper folded
// it onto the WARRIOR_TOMB if-chain's identical `push 0x10` block.
// 2026-12-07 state oracle (real C2 at fixed root costs; this body 2925,
// 93.44): 99.98 at 2745..2760, 99.52..99.62 at 2735..2740 and 2765..2800,
// 98.29..98.64 at 2720..2730, 92.75 and lower under 2715. No root cost
// gives 100% with this source, so the replay's 2734..2753 is the call set
// only; about 170 tuples are still unidentified.
// 2026-12-10: with RandomizeArtifact, RandomizeShrine, RandomizeWiseTree,
// randomize_witch_hut and randomize_tomb in their SoD 3.1 /Od shapes
// (each byte-equal at /ZI) this body is 92.51% and SetWagon is called out
// of line as retail does. `vc6 states --knob inline` reached 100.00 at root
// cost 2989..3009 against 2927. The missing tuples are the block scopes the
// Dreamcast line table records (`dreamcast asm --blocks`: an arm's
// statements one level below its `break`, an if body two below its `if`):
// every assignment arm is braced, call-only arms are not (UNDERGROUND_GATE
// and WATER_WHEEL included), and the fountain, resource, survivor and
// black-box bodies are braced. /Od code is unchanged; cb 3007, exact.
VA(0x004c0cc0, 0x1668)
DC_ADDRESS(0x0ac910, 0x1278)
MAC_ADDRESS(0x0d72e0, 0xebc)  // NewMap caller + dc order
OD_ADDRESS(0x545780, 0x1152)
DC_LOC(5003, 593)
void game::RandomizeEvents()
{
    int id;
    int x;
    int y;
    int z;
    int i;
    NewmapCell* tempCell;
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
                        if (static_cast<short>(tempCell->extraInfo) < 0) {
                            switch (0 - static_cast<short>(tempCell->extraInfo)) {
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
                        tempCell->extraInfo |= Random(0, 5);
                    }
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
                    {
                        id = GetGeneratorId(x, y, z);
                        ClaimGenerator(id, generatorPool[id].get_owner());
                    }
                    break;

                case CREATURE_GENERATOR_2:
                    {
                        sprintf(gText,
                                DATA_COMPGEN(0x00677e38, invalidCreatureGenerator2Format,
                                    "CREATURE_GENERATOR_2 found at X:%03d - Y: %03d - Z: %03d\nPlease replace it with the appropriate single generator."),
                                x, y, z);
                        MessageBoxA(hwndApp, gText,
                            DATA_COMPGEN(0x00677e24, invalidCreatureGeneratorTitle,
                                "Invalid Generator"), MB_OK);
                    }
                    break;

                case CREATURE_GENERATOR_3:
                    {
                        sprintf(gText,
                                DATA_COMPGEN(0x00677db0, invalidCreatureGenerator3Format,
                                    "CREATURE_GENERATOR_3 found at X:%03d - Y: %03d - Z: %03d\nPlease replace it with the appropriate single generator."),
                                x, y, z);
                        MessageBoxA(hwndApp, gText,
                            DATA_COMPGEN(0x00677e24, invalidCreatureGeneratorTitle,
                                "Invalid Generator"), MB_OK);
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
                        // DC 5179..5187 sets either record; 5190 then
                        // advances the counter once after both arms.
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
                    {
                        tempCell->extraInfo = Random(0, 3);
                    }
                    break;

                case FOUNTAIN_OF_FORTUNE:
                    {
                        int luck_bonus = Random(0, 3);
                        if (luck_bonus == 0) {
                            tempCell->fountain_of_fortune_info.luck_bonus = -1;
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
                        // DC 5283/5284 read the garrison index from the
                        // cell for each call, without the id local.
                        garrison* g = GetGarrison(tempCell->extraInfo);
                        // DC game.cpp:5284 calls the ordinary helper. Its
                        // expansion retains CMCClaimGarrison's constructor
                        // without a pin; the standalone helper stays exact.
                        ClaimGarrison(tempCell->extraInfo, g->playerOwner);
                    }
                    break;

                case LEAN_TO:
                    {
                        EGameResource resType = EGameResource(Random(0, 5));
                        unsigned char resQty = static_cast<unsigned char>(Random(1, 5));
                        // DC 5294 sets the record; 5295 advances its counter.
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
                        // DC 5309 stores GetMineId through a fresh cell lookup
                        // without the id local; retail recomputes that address.
                        worldMap.cell(x, y, z)->extraInfo = GetMineId(x, y, z);
                    }
                    break;

                case LITH_ONEWAY_EXIT:
                    {
                        // DC 5317/5318 indexes the vector separately for both operations.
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
                    {
                        // DC 5332/5333 indexes the vector separately for both operations.
                        tempCell->extraInfo = two_way_liths[tempCell->objectIndex].size();
                        two_way_liths[tempCell->objectIndex].push_back(type_point(x, y, z));
                    }
                    break;

                case MAGIC_SCHOOL:
                    {
                        tempCell->extraInfo = numMagicSchool++;
                    }
                    break;

                case MAGIC_SPRING:
                    {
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
                                GetRandomNumTroops(tempCell->objectIndex);
                        }
                    }
                    break;

                case MYSTICAL_GARDEN:
                    {
                        // DC 5400 keeps Random and SetGarden in one statement;
                        // 5401 increments the pool counter after the setter.
                        tempCell->SetGarden(numMysticalGarden,
                                        Random(0, 1) ? GOLD : GEMS);
                        ++numMysticalGarden;
                    }
                    break;

                case OBELISK:
                    {
                        // DC 5410 stores the obelisk index; 5411 advances it.
                        if (gpGame->numObelisks < g_obeliskCount) {
                            tempCell->extraInfo = gpGame->numObelisks;
                            gpGame->numObelisks++;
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
                        // DC 5439 dispatches the resource type before the
                        // separate quantity tests at 5444 and 5453. Mac
                        // 0xd7e04..0xd7e78 retains those same two write arms.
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
                        // DC 5473 keeps the draw in i (sp+0x68), not id.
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
                        // DC 5497/5501/5502 tests the owner before saving it
                        // and resetting that field. Mac 0xd7f08..0xd7f20 agrees.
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
                    {
                        tempCell->extraInfo = numTrainingGround++;
                    }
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
                    {
                        tempCell->extraInfo = numWarSchool++;
                    }
                    break;

                case WARRIOR_TOMB:
                    randomize_tomb(tempCell);
                    break;

                case WATER_WHEEL:
                    // DC 5558..5559; retail combines both operations
                    // into (extraInfo & 0xffffe001) | 1.
                    tempCell->set_wheel_gold(500);
                    tempCell->clear_visited_bits();
                    break;

                case WHIRLPOOL:
                    {
                        NewmapCell::TObjectCell* thisObj = &tempCell->ObjectCellList[0];
                        // DC 5567/5573 and Mac 0xd8034..0xd8098 use the
                        // signed cell coordinates, including the (2, 1) trigger.
                        if (thisObj->CellX == g_whirlpoolTriggerXOffset
                            && thisObj->CellY == g_whirlpoolTriggerYOffset) {
                            tempCell->extraInfo = numWhirlpool++;
                        }
                        else {
                            tempCell->extraInfo = worldMap.cell(
                                x + thisObj->CellX - 2,
                                y + thisObj->CellY - 1, z)->extraInfo;
                        }
                        // DC game.cpp:5575 constructs the point and calls
                        // vector::push_back on the same source line.
                        // Alone this unpin measured 73.35% for either point
                        // lifetime. Restoring ClaimGarrison's canonical call
                        // also restores this retained insert, reaching 87.82%.
                        whirlpools.push_back(type_point(x, y, z));
                    }
                    break;

                case WINDMILL:
                    {
                        // DC 5582 puts both draws in this setter expression.
                        // Mac d80fc..d8128 narrows the amount directly to short.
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

// CodeView marks this destructor compiler-generated (dc 0xbd58c).
VA_COMPGEN(0x004c2420, 0x26, IMPLICIT_DTOR, type_creature_bank)

// Complete reads a scenario from the already-open map stream. The PC path
// keeps the three retail map generations distinct while normalizing their
// artifact/spell masks into the Complete-width live rows, then reads the
// rumour and hero customization records before handing the remainder to the
// map-cell owner.
//
// MAX 78.2855. On 2026-09-07 the inherited body measured 74.47679.
// Restoring all clear calls alone gives 63.79606, separate reads with the
// failure-return pin removed give 68.89874, and both give 64.73558. Keep
// the recovered boundaries through the dip. Removing the normal loop-end
// destructor pin too gives 63.86639 (73.26442 in the inherited body), but
// replaces its destructor call at +0x61b with retail's required _Tidy call
// at +0x61d. Both failure exits also retain _Tidy. Remove both destructor
// pins on that call-sequence evidence; do not keep them for the higher score.
// The passive source-boundary trace has caller cb 1752 / budget 3504.
// Bitset<144>::_Tidy costs 72 against 71/70 and stays called, while the
// 129/70-bit instances get 73/87 and expand. The 28-bit read's _Xran now
// stays called (cost 65, budget 50), correcting the older frontier diagnosis.
// Remaining frontier: bitset/container inner-helper expansion decisions
// still differ. The version-21 artifact arm and merge
// loop also have different placement/register allocation.
// DC's filename-based loader predates these packed artifact/spell/skill planes.
// Retail decodes the legacy mask into a temporary, copies five dwords, then
// traverses the copy through mutable bitset iterators. The value-returning
// readPackedBits shared with ScenarioStruct::read explains that copy and the
// spell/skill temporaries without redundant caller snapshots: 79.8650% versus
// the unpinned decoder/transform model's 71.1435% (bare pin removal: 57.7665%).
// Explicit result(0) gives 80.4993% but lowers the campaign reader; direct wide
// assignment gives 67.4290%. The legacy source dereference still stays called
// where retail expands it. No inline controls are needed for these readers.
// The spell-processing index is signed: Mac d8a4c uses cmpwi r27,70,
// and retail's outer spell-stride latch (+0x439, target B51) uses jl at
// 0x2530. The packed decoder instead uses cmplwi/jb and stays unsigned.
// Restoring the outer int index raises Windows 82.7736 -> 82.8580;
// sibling Windows CUR and all available Mac scores are unchanged.
// The older DC filename loader has no spell-plane counterpart; its rumour
// string lifetime and later pool clear calls already agree with this source.
// Lead (2026-10-09): the replay wants caller cb +52..+55. Bracing the eight
// guarded statements gives 93.59%, but DC 5642/5650/5654/5672 record single
// (unbraced) scopes, so those braces are not retained.
// 2026-11-25: Mac 0xd8338..0xd85a0 fills the tavern pool and the late
// artifact rows with indexed loops (the second continues from the selected
// 127/129 start), and 0xd8be8 clears m_ssDisabled with a store loop; VC6
// idiom-converts those loops to the same rep stosd retail shows (lea edi
// first). Mac 0xd8b08 compares the skill index with cmpwi and retail latches
// it with jl, so it is int. Retail tests the artifact byte directly in the
// transform's logical_or: table and functor are bool (SoD 3.1 shares the
// functor with hero's spell transform, 0x565b70). Together these
// restore retail's caller cost (test<28> expands, two _Destroy stay calls):
// 95.24 -> 99.99%. Residual: the combo-trait compare addresses
// [eax + esi + 0x14] where this CL emits [esi + eax + 0x14]; inlining the
// local, `-1 !=`, a traits reference, const and bitset::set did not help.
// 2026-11-28: also flat or lower: pointer-plus-index, index[array], a
// traits pointer local, an unsigned index, an own loop counter, the test
// folded into the store, set(i, v) (93.90%) and set(i) under an if (98.35%).
// 2026-12-10: the /Od SoD 3.1 body (0x547be0) reads the map index through
// getCurrentMap() and stores the combo test without a local (both flat
// here). Its direct `disabledArtifacts = readPackedBits(...)` and its
// begin/end iterator factories for the copies each give 97.85 (the trailing
// clear() expansions move); the state oracle finds no compiler state for
// the [eax+esi] residual, and a combo-loop counter of its own is flat.
// 2026-12-11: the oracle's addr knob sees no two-register address here (the
// strength-reduced traits address is not formed through its hooks), and
// its bins knob finds nothing. Flat: a block-scoped counter for the first
// traits copy; a traits reference local in the combo loop 99.97.
// 2026-12-11 (lane FA, `homm3 odbuild diff LoadMap`): what the /Od body
// still spells differently and retail cannot show: std::fill_n(m_ssDisabled,
// 28, false) for the skill clear (alone 95.84, the caller cost moves), a
// const_iterator over m_heroPlayerSetups (alone flat), both 88.60; the
// begin/end bitset iterator factories and the direct readPackedBits
// assignment noted above. The [eax + esi] residual is an operand-rank
// order (regalloc.md 6n), so it wants all of them at once at retail's
// inline cost; that combination is not found yet.
// All four together (two bitset_begin/bitset_end factory templates added
// for the test): 87.09, root cb 1430. `vc6 states --knob inline` finds no
// root cost with retail's calls (ours expands bitset<28>::test and
// bitset<144>::test once each and has one _Xran call fewer); the best real
// cost is 1446..1458 at 98.58, below the 99.99 of the body kept here. Its
// two-edit fits remove an operator[] site, which the /Od body does not
// support. Still /Od-only and untried in that state: the stream read as a
// virtual call into a local where this body calls readValue.
// 2026-12-11 (lane OL), closed: the [eax + esi] order is the 6n rank sort
// after strength reduction (HOMM3_VC6_RANK_TRACE): the combo loop's offset
// temporary (category 3, hash (key << 6) & 0xffff) outranks the traits
// pointer (0x0400) unless its key is 0x800..0x80f; ours was 0x7cf. The /Od
// body's forms move that key: SoD 3.1 /Od 0x547be0 form: the
// bitset_begin/bitset_end factories, a const_iterator over the hero setups,
// and one `hr` declared ahead of rumour_list_size, taking the virtual read
// and both readString results; with the /Od operator== behind
// bitset_iterator's operator!= (0x4feda0) they give key 0x801 and 100%.
// SoD 3.1 /Od 0x547be0 form, not adopted: `disabledArtifacts =
// readPackedBits<kNumArtifacts>(mapFile)` with no named copy, and
// std::fill_n(m_ssDisabled, ...) for the skill clear. With them (root cb
// 1440) 91.72; `vc6 states --knob inline` reproduces retail at root cb
// 1478..1484, so both stay open as an inline-cost miss (no cost source
// found yet), not as Complete changes.
VA(0x004c2450, 0x88E)
DC_ADDRESS(0x0adb88, 0x3b0)
MAC_ADDRESS(0x0d82cc, 0xbcc)  // sole NewMap caller + full stream/callee sequence
DC_LOC(5600, 84)
bool game::LoadMap(TAbstractFile* mapFile)
{
    if (sMapHeader.Read(mapFile, sCampaign.getCurrentMap()) < 0) {
        return false;
    }

    applyMapHeaderAvailability();
    SetMapSize(sMapHeader.Size, sMapHeader.Size);

    if (iGameType < 1) {
        for (int heroId = 128; heroId < kNumHeroes; ++heroId) {
            heroAllocInfo[heroId] = hero::HERO_AVAILABILITY_RESERVED;
        }
    }

    int artifact;
    for (artifact = 0; artifact < kNumArtifacts; ++artifact) {
        reservedArtifactInfo[artifact] = akArtifactTraits[artifact].m_disabled;
    }

    if (iGameType < 2) {
        if (iGameType < 1) {
            artifact = 127;
        } else {
            artifact = 129;
        }
        for (; artifact < kNumArtifacts; ++artifact) {
            reservedArtifactInfo[artifact] = true;
        }
    }

    if (sMapHeader.iVersion != MAP_FORMAT_RESTORATION_OF_ERATHIA) {
        std::bitset<kNumArtifacts> disabledArtifacts;
        if (sMapHeader.iVersion != MAP_FORMAT_ARMAGEDDONS_BLADE) {
            std::bitset<kNumArtifacts> serializedArtifacts = readPackedBits<kNumArtifacts>(mapFile);
            disabledArtifacts = serializedArtifacts;
        } else {
            for (artifact = 0; artifact < kNumArtifacts; ++artifact) {
                disabledArtifacts[artifact] =
                    akArtifactTraits[artifact].m_comboType != -1;
            }

            std::bitset<kNumABArtifacts> serializedArtifacts = readPackedBits<kNumABArtifacts>(mapFile);
            std::copy(bitset_begin(serializedArtifacts),
                      bitset_end(serializedArtifacts),
                      bitset_begin(disabledArtifacts));
        }

        std::transform(reservedArtifactInfo, reservedArtifactInfo + kNumArtifacts,
                       bitset_begin(disabledArtifacts),
                       reservedArtifactInfo, std::logical_or<bool>());
    }

    if (sMapHeader.iVersion != MAP_FORMAT_RESTORATION_OF_ERATHIA
        && sMapHeader.iVersion != MAP_FORMAT_ARMAGEDDONS_BLADE) {
        std::bitset<kNumSpells> serializedSpells = readPackedBits<kNumSpells>(mapFile);

        for (int spell = 0; spell < kNumSpells; ++spell) {
            if (serializedSpells[spell]) {
                for (artifact = 0; artifact < kNumArtifacts; ++artifact) {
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

    int hr;
    int rumour_list_size;
    hr = mapFile->read(&rumour_list_size, sizeof(rumour_list_size));
    if (hr < sizeof(rumour_list_size)) {
        return false;
    }
    MapRumours.resize(rumour_list_size);
    TRumour* rit;
    for (rit = MapRumours.begin(); rit != MapRumours.end(); ++rit) {
        std::string throwAway;
        hr = NewSMapHeader::readString(mapFile, throwAway);
        if (hr < 0)
            return false;
        hr = NewSMapHeader::readString(mapFile, rit->RumourText);
        if (hr < 0)
            return false;
        rit->Unavailable = 0;
    }

    if (sMapHeader.iVersion != MAP_FORMAT_RESTORATION_OF_ERATHIA
        && sMapHeader.iVersion != MAP_FORMAT_ARMAGEDDONS_BLADE) {
        for (std::map<int, CMapHeaderData::type_map_hero_info>::const_iterator it =
                 sMapHeader.m_heroPlayerSetups.begin();
             it != sMapHeader.m_heroPlayerSetups.end(); ++it) {
            HeroExtra* setupRecord = &heroExtraPool[it->first];
            const CMapHeaderData::type_map_hero_info* headerRecord = &it->second;
            if (headerRecord->m_portrait != -1) {
                setupRecord->bCustomPortraitNumber = true;
                setupRecord->PortraitNumber = headerRecord->m_portrait;
            }
            if (!headerRecord->m_name.empty()) {
                setupRecord->bCustomName = true;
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
// second argument is part of the proved retail arity (`ret 8`) but this body
// never reads it.
// The body is the /Od SoD 3.1 one (0x548640): the record located after the
// presence test, one index for both artifact loops, the artifacts assigned
// from the TArtifact (an implicit conversion, so the temporary itself is
// copied), char reads of the sex and unsigned ones of the primary skills,
// and readValue<int> and <short> for the experience and the artifact
// shorts (od 0x4ede20, 0x4ec780); the skill count is the unsigned int
// reader (0x4ef830). SoD has one reader body per type.
// With readLengthPrefixedString charged at the biography (map_io.h) the
// biography temporary's _Tidy expands only from root cost 621 (or with a
// reader cost of 172 or less); the SoD statements give 615 with the shared
// index declared ahead of its loops (618 as VC6's leaking for-init).
// FLAGGED FOR CLEANUP (accepted for 100%, 2026-12-11): every flag test
// compares explicitly (`== 0`, `!= 0`: 3 tuples each over the plain truth
// test, /Od-identical), which gives 636, inside retail's 621..842; the
// same spelling as ScenarioStruct::read's text tests (customcampaign.cpp).
// With the /Od readers the plain tests still give 92.49%.
VA(0x004c2ce0, 0x3A8)
MAC_ADDRESS(0x0d8ec0, 0x460)  // sole caller LoadMap + HeroExtra field-offset walk
OD_ADDRESS(0x548640, 0x383)
void game::readMapHeroSetups(TAbstractFile* mapFile, int mapVersion)
{
    for (int heroId = 0; heroId < kNumHeroes; ++heroId) {
        if (readValue<char>(mapFile) == 0)
            continue;

        HeroExtra* heroRecord = &heroExtraPool[heroId];

        if (readValue<char>(mapFile) != 0) {
            heroRecord->m_customExperience = true;
            heroRecord->Experience = readValue<int>(mapFile);
        }

        if (readValue<char>(mapFile) != 0) {
            heroRecord->bCustomSecondarySkills = true;
            heroRecord->NumSecondarySkills = readValue<unsigned int>(mapFile);
            for (int skill = 0;
                 skill < heroRecord->NumSecondarySkills; ++skill) {
                heroRecord->secondarySkill[skill] = readValue<char>(mapFile);
                heroRecord->secondarySkillLevel[skill] =
                    readValue<char>(mapFile);
            }
        }

        if (readValue<char>(mapFile) != 0) {
            heroRecord->bCustomArtifacts = true;
            int i;
            for (i = 0; i < kNumArtifactSlots + 1; ++i) {
                // Complete map input stores a signed 16-bit artifact ordinal; the in-memory record retains DC's TArtifact constructor.
                heroRecord->artifacts[i] =
                    static_cast<TArtifact>(readValue<short>(mapFile)) /* HOMM3_ENUM_CAST_REVISION_BOUNDARY */;
            }

            heroRecord->numInBackpack = readValue<short>(mapFile);
            for (i = 0; i < heroRecord->numInBackpack; ++i) {
                // Complete map input stores a signed 16-bit artifact ordinal; the in-memory record retains DC's TArtifact constructor.
                heroRecord->backpack[i] =
                    static_cast<TArtifact>(readValue<short>(mapFile)) /* HOMM3_ENUM_CAST_REVISION_BOUNDARY */;
            }

            heroRecord->artifacts[eArtifactSlotWarMachine4] = eArtifactCatapult;
        }

        if (readValue<char>(mapFile) != 0) {
            heroRecord->m_hasCustomBiography = true;
            heroRecord->m_biography = readLengthPrefixedString(mapFile);
        }

        int sex = readValue<char>(mapFile);
        if (sex != -1)
            heroRecord->m_sex = sex;

        if (readValue<char>(mapFile) != 0) {
            heroRecord->m_customSpells = true;
            unsigned char spellMask[9];
            mapFile->read(spellMask, sizeof(spellMask));
            for (int spell = 0; spell < kNumSpells; ++spell) {
                heroRecord->m_spells[spell] =
                    (spellMask[spell / 8] & (1 << (spell % 8))) != 0;
            }
        }

        if (readValue<char>(mapFile) != 0) {
            heroRecord->m_customPrimarySkills = true;
            for (int skill = 0; skill < kNumPrimarySkills; ++skill) {
                heroRecord->m_primarySkills[skill] = readValue<unsigned char>(mapFile);
            }
        }
    }
}

VA(0x004c3200, 0x398)
DC_ADDRESS(0x0adf38, 0x67a)
MAC_ADDRESS(0x0d9320, 0x588)
DC_LOC(5687, 232)
int NewSMapHeader::readVictoryCondition(char type, TAbstractFile* infile)
{
    m_victoryCondition.AllowNormalVictory = readValue<unsigned char>(infile) != 0;
    m_victoryCondition.AppliesToComputer = readValue<unsigned char>(infile) != 0;

    switch (type) {
    case eVCAquireArtifact: {
        if (iVersion == MAP_FORMAT_RESTORATION_OF_ERATHIA) {
            m_victoryCondition.ArtifactNum =
                static_cast<TArtifact>(readValue<unsigned char>(infile)); /* HOMM3_ENUM_CAST_REVISION_BOUNDARY */
        } else {
            m_victoryCondition.ArtifactNum =
                static_cast<TArtifact>(readValue<short>(infile)); /* HOMM3_ENUM_CAST_REVISION_BOUNDARY */
        }
        break;
    }

    case eVCAccumulateCreature: {
        if (iVersion == MAP_FORMAT_RESTORATION_OF_ERATHIA) {
            m_victoryCondition.CreatureType = TCreatureType(readValue<unsigned char>(infile));
        } else {
            m_victoryCondition.CreatureType = TCreatureType(readValue<short>(infile));
        }
        m_victoryCondition.NumCreatures = readValue<int>(infile);
        break;
    }

    case eVCAccumulateResource: {
        m_victoryCondition.ResourceType = readValue<char>(infile);
        m_victoryCondition.NumResources = readValue<int>(infile);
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
        m_victoryCondition.m_numDays = readValue<int>(infile);
        break;
    }

    case eVCTransportArtifact: {
        m_victoryCondition.ArtifactNum =
            static_cast<TArtifact>(readValue<unsigned char>(infile)); /* HOMM3_ENUM_CAST_REVISION_BOUNDARY */
        m_victoryCondition.TownX = readValue<unsigned char>(infile);
        m_victoryCondition.TownY = readValue<unsigned char>(infile);
        m_victoryCondition.TownZ = readValue<unsigned char>(infile);
        break;
    }
    }

    gpGame->ValidateVictoryLossConditions(false);
    return 0;
}

// DC records int_buffer/count/char_buffer at procedure scope. SoD 3.1 /Od
// 0x548f40 declares them count, int_buffer, char_buffer, writes each
// unchecked field through writeValue and breaks every arm to the final
// return.
VA(0x004c35a0, 0x2E8)
DC_ADDRESS(0x0ae5b4, 0x5ae)
MAC_ADDRESS(0x0d98a8, 0x4cc)
DC_LOC(5921, 186)
int NewSMapHeader::saveVictoryCondition(char type, TAbstractFile* outfile)
{
    int count;
    int int_buffer;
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
        writeValue<unsigned char>(outfile, m_victoryCondition.ArtifactNum);
        break;

    case eVCAccumulateCreature:
        writeValue<unsigned char>(outfile, m_victoryCondition.CreatureType);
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
        writeValue<unsigned char>(outfile, m_victoryCondition.TownX);
        writeValue<unsigned char>(outfile, m_victoryCondition.TownY);
        writeValue<unsigned char>(outfile, m_victoryCondition.TownZ);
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
        writeValue<unsigned char>(outfile, m_victoryCondition.TownX);
        writeValue<unsigned char>(outfile, m_victoryCondition.TownY);
        writeValue<unsigned char>(outfile, m_victoryCondition.TownZ);
        break;

    case eVCDefeatHero:
        writeValue<unsigned char>(outfile, m_victoryCondition.HeroID);
        break;

    case eVCCaptureTown:
        writeValue<unsigned char>(outfile, m_victoryCondition.TownX);
        writeValue<unsigned char>(outfile, m_victoryCondition.TownY);
        writeValue<unsigned char>(outfile, m_victoryCondition.TownZ);
        break;

    case eVCDefeatMonster:
        writeValue<unsigned char>(outfile, m_victoryCondition.MonsterX);
        writeValue<unsigned char>(outfile, m_victoryCondition.MonsterY);
        writeValue<unsigned char>(outfile, m_victoryCondition.MonsterZ);
        break;

    case eVCSurviveTime:
        writeValue<int>(outfile, m_victoryCondition.m_numDays);
        break;

    case eVCTransportArtifact:
        writeValue<unsigned char>(outfile, m_victoryCondition.ArtifactNum);
        writeValue<unsigned char>(outfile, m_victoryCondition.TownX);
        writeValue<unsigned char>(outfile, m_victoryCondition.TownY);
        writeValue<unsigned char>(outfile, m_victoryCondition.TownZ);
        break;
    }

    return 0;
}

// Saved victory payloads widen their byte-sized ids and coordinates into the
// live retail record. The two common flags are normalized to bool; only the
// creature/resource amounts, resource id and final upgraded-town byte retain
// short-read checks. Saves before the Complete roster remap two campaign ids.
// The body is the /Od SoD 3.1 one (0x549350): count, int_buffer and
// char_buffer declared in that order, unsigned byte reads assigned straight
// to the fields and every arm breaking to the final return.
VA(0x004c3890, 0x3E4)
DC_ADDRESS(0x0aeb64, 0x5b4)
MAC_ADDRESS(0x0d9d74, 0x500)  // sole Load caller + retail body;
DC_LOC(6110, 211)
int NewSMapHeader::loadVictoryCondition(char type, TAbstractFile* infile,
                                        int saveVersion)
{
    int count;
    int int_buffer;
    char char_buffer;

    m_victoryCondition.AllowNormalVictory = readValue<unsigned char>(infile) != 0;
    m_victoryCondition.AppliesToComputer = readValue<unsigned char>(infile) != 0;

    switch (type) {
    case eVCAquireArtifact:
        m_victoryCondition.ArtifactNum =
            static_cast<TArtifact>(readValue<unsigned char>(infile)); /* HOMM3_ENUM_CAST_REVISION_BOUNDARY */
        break;

    case eVCAccumulateCreature:
        m_victoryCondition.CreatureType = TCreatureType(readValue<unsigned char>(infile));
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
        m_victoryCondition.TownX = readValue<unsigned char>(infile);
        m_victoryCondition.TownY = readValue<unsigned char>(infile);
        m_victoryCondition.TownZ = readValue<unsigned char>(infile);
        m_victoryCondition.HallLevel = readValue<char>(infile);
        count = infile->read(&char_buffer, sizeof(char_buffer));
        if (count < sizeof(char_buffer))
            return -1;
        m_victoryCondition.CastleLevel = char_buffer;
        break;

    case eVCBuildHolyGrailStruct:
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

    case eVCDefeatHero:
        m_victoryCondition.HeroID = loadHeroId(infile, saveVersion);
        break;

    case eVCCaptureTown:
        m_victoryCondition.TownX = readValue<unsigned char>(infile);
        m_victoryCondition.TownY = readValue<unsigned char>(infile);
        m_victoryCondition.TownZ = readValue<unsigned char>(infile);
        break;

    case eVCDefeatMonster:
        m_victoryCondition.MonsterX = readValue<unsigned char>(infile);
        m_victoryCondition.MonsterY = readValue<unsigned char>(infile);
        m_victoryCondition.MonsterZ = readValue<unsigned char>(infile);
        break;

    case eVCSurviveTime:
        m_victoryCondition.m_numDays = readValue<int>(infile);
        break;

    case eVCTransportArtifact:
        m_victoryCondition.ArtifactNum =
            static_cast<TArtifact>(readValue<unsigned char>(infile)); /* HOMM3_ENUM_CAST_REVISION_BOUNDARY */
        m_victoryCondition.TownX = readValue<unsigned char>(infile);
        m_victoryCondition.TownY = readValue<unsigned char>(infile);
        m_victoryCondition.TownZ = readValue<unsigned char>(infile);
        break;
    }

    return 0;
}

VA(0x004c3c80, 0x10B)
DC_ADDRESS(0x0af118, 0x19c)
MAC_ADDRESS(0x0da274, 0x16c)
DC_LOC(6324, 64)
int NewSMapHeader::readLossCondition(char type, TAbstractFile* infile)
{
    int count;
    short short_buffer;

    switch (type) {
    case eLCLoseTown:
        m_lossCondition.TownX = readValue<unsigned char>(infile);
        m_lossCondition.TownY = readValue<unsigned char>(infile);
        m_lossCondition.TownZ = readValue<unsigned char>(infile);
        break;

    case eLCLoseHero:
        m_lossCondition.HeroX = readValue<unsigned char>(infile);
        m_lossCondition.HeroY = readValue<unsigned char>(infile);
        m_lossCondition.HeroZ = readValue<unsigned char>(infile);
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

// The caller ignores this helper's result.
// Dreamcast records short_buffer here, and Mac 0xda4c0..0xda4d8 stores the
// day limit in one slot, swaps it in place and tests the checked write. The
// hero id is the unchecked value write (Mac 0xda494 swaps it on the way into
// its own slot). Expanded in NewSMapHeader::Save, the two get retail's two
// separate frame slots.
DC_ADDRESS(0x0af2b4, 0x1d4)
MAC_ADDRESS(0x0da3e0, 0x138)
DC_LOC(6390, 56)
int NewSMapHeader::saveLossCondition(char type, TAbstractFile* outfile)
{
    int count;
    short short_buffer;

    switch (type) {
    case eLCLoseTown:
        writeValue<unsigned char>(outfile, m_lossCondition.TownX);
        writeValue<unsigned char>(outfile, m_lossCondition.TownY);
        writeValue<unsigned char>(outfile, m_lossCondition.TownZ);
        break;

    case eLCLoseHero:
        writeValue<short>(outfile, m_lossCondition.HeroID);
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

VA(0x004c3d90, 0x15E)
DC_ADDRESS(0x0af488, 0x1c4)
MAC_ADDRESS(0x0da518, 0x19c)  // DC loadLossCondition + sole Load caller + ret 0xc
DC_LOC(6448, 63)
int NewSMapHeader::loadLossCondition(char type, TAbstractFile* infile,
                                     int saveVersion)
{
    int count;
    short short_buffer;

    switch (type) {
    case eLCLoseTown:
        m_lossCondition.TownX = readValue<unsigned char>(infile);
        m_lossCondition.TownY = readValue<unsigned char>(infile);
        m_lossCondition.TownZ = readValue<unsigned char>(infile);
        break;

    case eLCLoseHero:
        if (saveVersion == g_saveVersionLossHeroCoordinates) {
            m_lossCondition.HeroX = readValue<unsigned char>(infile);
            m_lossCondition.HeroY = readValue<unsigned char>(infile);
            m_lossCondition.HeroZ = readValue<unsigned char>(infile);
        } else {
            m_lossCondition.HeroID = loadHeroIdShort(infile, saveVersion);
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

// Complete's extracted player-slot reader.  Dreamcast's NewSMapHeader::Read
// carries the corresponding logic inline, while the retail caller passes one
// 0x44-byte slot as `this`, the stream, and the map-format version.  The two
// PC-only main-town fields occupy the eight-byte extension absent from the DC
// record.  Player heroes are resized from a dword count after the separate
// one-byte default-placeholder count; their ids use only 0xff as a sentinel.
// Mac 0xdaa84 decodes the count once; 0xdaafc..0xdab08 increments an
// independent index against it. Preserve that counted loop and the scalar
// readers; counting the saved total down changes the Windows inline frontier.
// Mac 0xdaa94 constructs a string at r1+0xa8 before the resize call, passes
// it nowhere, and destroys it after the loop (0xdab14); r1+0xa4 below it is
// an untouched word, so the unused local is a whole type_map_hero_identity
// (Mac's 8-byte element). Windows agrees: retail's frame is sub esp,0x3c,
// four bytes above a bare string local, with the dead word at ebp-0x48 under
// the string at ebp-0x44. The feature index is GAME_VERSION_AB, as the Loki
// editor's g_gameContextFeatures[g_installedGameContext].test(GAME_VERSION_AB)
// spells it.
// The body is the /Od SoD 3.1 one (0x549b90, byte-equal at /ZI): unsigned
// char flag reads and char signed ones, the feature test through the const
// bitset operator[] (0x558e60, which calls test), the main town's location
// assigned in place, the hero-flag read's byte count kept in the count that
// later holds the hero total, and the hero list read in an if-block. With
// readLengthPrefixedString charged at its two sites (map_io.h) it is exact;
// the readMapPoint helper and the reference-proxy feature test that had
// stood in for that charge (2026-12-07) are gone.
VA(0x004c3ef0, 0x498)
MAC_ADDRESS(0x0da6b4, 0x478)  // sole NewSMapHeader::Read caller + slot stride/layout
OD_ADDRESS(0x549b90, 0x3fa)
void CMapHeaderData::TPlayerSlotAttributes::readMapPlayerSlot(
    TAbstractFile* infile, int mapVersion)
{
    CanBeHuman = readValue<unsigned char>(infile) != 0;
    CanBeComputer = readValue<unsigned char>(infile) != 0;
    AIStrategy = readValue<char>(infile);

    if (mapVersion == MAP_FORMAT_RESTORATION_OF_ERATHIA) {
        legal_alignments = readValue<unsigned char>(infile);
    } else {
        if (mapVersion != MAP_FORMAT_ARMAGEDDONS_BLADE)
            readValue<char>(infile);
        legal_alignments = readValue<unsigned short>(infile);
    }

    HasRandomAlignment = readValue<unsigned char>(infile) != 0;
    // Bit 8 is Conflux (1 << eTownConflux), the Armageddon's Blade town.
    if (HasRandomAlignment)
        legal_alignments |= 0x100;
    if (!static_cast<const std::bitset<4>&>(
            g_gameContextFeatures[g_installedGameContext])[GAME_VERSION_AB])
        legal_alignments &= 0xfeff;

    m_hasMainTown = readValue<unsigned char>(infile) != 0;
    m_mainTownType = -1;
    if (!m_hasMainTown) {
        GenerateHero = 0;
    } else {
        if (mapVersion == MAP_FORMAT_RESTORATION_OF_ERATHIA) {
            GenerateHero = 1;
        } else {
            GenerateHero = readValue<unsigned char>(infile) != 0;
            m_mainTownType = readValue<char>(infile);
        }
        CastleLoc.x = readValue<unsigned char>(infile);
        CastleLoc.y = readValue<unsigned char>(infile);
        CastleLoc.z = readValue<unsigned char>(infile);
    }

    int count = infile->read(&hasRandomHero, sizeof(hasRandomHero));
    nonRandomHeroId = static_cast<THeroID>(readHeroId(infile, mapVersion));
    m_numPlaceholders = 0;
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
    if (mapVersion != MAP_FORMAT_RESTORATION_OF_ERATHIA) {
        m_numPlaceholders = readValue<unsigned char>(infile);
        count = readValue<unsigned int>(infile);
        int heroIndex;
        type_map_hero_identity identity;
        m_heroes.resize(count);
        for (heroIndex = 0; heroIndex < count; ++heroIndex) {
            m_heroes[heroIndex].m_heroId = readHeroId(infile, mapVersion);
            m_heroes[heroIndex].m_name = readLengthPrefixedString(infile);
        }
    }
}

// Scenario-map headers precede the world payload with the compact map-format
// record written by Save. Complete extracts the player-slot reader above and
// extends the original hero mask with 28 heroes plus optional per-player hero
// setup records. Dreamcast CodeView proves the method/local identities.
// Complete adds the campaign-map ordinal, and its setup records compare the
// saved hero ID as a byte before mapping 0xff to -1.
// The body is the /Od SoD 3.1 one (0x54a0c0): every stream read's byte count
// stored in count before its test (the shape DC records for the string
// reads), the old-format label through assign, the slots indexed by player,
// char condition and team bytes, the RoE copy through the bitset_begin/
// bitset_end factories, the hero mask assigned straight from its reader, the
// placeholder count in count, and the padding declared last. It is exact
// with readLengthPrefixedString's charge at the setup names (map_io.h).
VA(0x004c4390, 0x92E)
DC_ADDRESS(0x0af64c, 0xb3a)
MAC_ADDRESS(0x0dab84, 0xa60)  // DC Read + LoadMap/Get callers + stream order
DC_LOC(6513, 276)
int NewSMapHeader::Read(TAbstractFile* infile, int campaignMap)
{
    int count;
    char bool_buffer;
    char x;
    unsigned char uchar_buffer;
    int i;

    Name.erase();
    Description.erase();

    count = infile->read(&iVersion, sizeof(iVersion));
    if (count < sizeof(iVersion))
        return -1;

    if (iVersion != MAP_FORMAT_SHADOW_OF_DEATH
        && iVersion != MAP_FORMAT_RESTORATION_OF_ERATHIA
        && iVersion != MAP_FORMAT_ARMAGEDDONS_BLADE) {
        Name.assign((*GameText)[GENERAL_TEXT_OLD_MAP_FORMAT_LABEL]);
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

    // DC game.cpp:6563/6569 stores each string-read result in count;
    // the next recorded source lines test that result separately.
    count = readString(infile, Name);
    if (count < 0)
        return -1;
    count = readString(infile, Description);
    if (count < 0)
        return -1;

    count = infile->read(&uchar_buffer, sizeof(uchar_buffer));
    if (count < sizeof(uchar_buffer))
        return -1;
    iDifficulty = uchar_buffer;

    if (iVersion != MAP_FORMAT_RESTORATION_OF_ERATHIA) {
        m_maxHeroLevel = readValue<unsigned char>(infile);
    } else {
        m_maxHeroLevel = 0;
    }

    numPlayers = minNumHumanPlayers = maxNumHumanPlayers = 0;

    // DC records this local; the Complete-only tail uses a separate
    // returned string per hero name.
    std::string strTemp;

    for (int player = 0; player < kNumPlayers; ++player) {
        PlayerSlotAttributes[player].readMapPlayerSlot(infile, iVersion);
        if (PlayerSlotAttributes[player].CanBeHuman
            && !PlayerSlotAttributes[player].CanBeComputer)
            ++minNumHumanPlayers;
        if (PlayerSlotAttributes[player].CanBeHuman)
            ++maxNumHumanPlayers;
        if (PlayerSlotAttributes[player].CanBeComputer
            || PlayerSlotAttributes[player].CanBeHuman)
            ++numPlayers;
    }

    if (!minNumHumanPlayers)
        minNumHumanPlayers = 1;

    count = infile->read(&x, sizeof(x));
    if (count < sizeof(x))
        return -1;
    m_victoryCondition.Type = x;
    m_victoryCondition.GameWon = false;
    m_victoryCondition.playerWinner = -1;
    if (x != -1)
        readVictoryCondition(x, infile);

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

    count = infile->read(&x, sizeof(x));
    if (count < sizeof(x))
        return -1;
    m_lossCondition.Type = x;
    m_lossCondition.GameLost = false;
    m_lossCondition.playerLoser = -1;
    if (x != -1)
        readLossCondition(x, infile);

    count = infile->read(&x, sizeof(x));
    if (count < sizeof(x))
        return -1;
    numTeams = x;
    if (numTeams) {
        count = infile->read(teamInfo, sizeof(teamInfo));
        if (count < sizeof(teamInfo))
            return -1;
    } else {
        for (i = 0; i < kNumPlayers; ++i)
            teamInfo[i] = i;
    }

    if (iVersion == MAP_FORMAT_RESTORATION_OF_ERATHIA) {
        m_availableHeroes.reset();
        std::bitset<kNumRoEHeroes> AvailableHeroesMask =
            readPackedBits<kNumRoEHeroes>(infile);
        std::copy(bitset_begin(AvailableHeroesMask),
                  bitset_end(AvailableHeroesMask),
                  bitset_begin(m_availableHeroes));

        if (!gbInCampaign) {
            for (int i = eHeroPasis; i <= eHeroGrindan; ++i)
                m_availableHeroes[i] = true;
        }
    } else {
        m_availableHeroes = readPackedBits<kNumHeroes>(infile);
    }

    m_placeholders.clear();
    if (iVersion != MAP_FORMAT_RESTORATION_OF_ERATHIA) {
        count = readValue<unsigned int>(infile);
        while (count--) {
            THeroID placeholder =
                H3_ENUM_DECODE(THeroID, readValue<unsigned char>(infile));
            m_placeholders.push_back(placeholder);
        }
    }

    m_heroPlayerSetups.clear();
    if (iVersion != MAP_FORMAT_RESTORATION_OF_ERATHIA
        && iVersion != MAP_FORMAT_ARMAGEDDONS_BLADE) {
        unsigned int numSetups = readValue<unsigned char>(infile);
        while (numSetups > 0) {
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
            --numSetups;
        }
    }

    char padding[g_mapHeaderPaddingSize];
    count = infile->read(padding, sizeof(padding));
    if (count < sizeof(padding))
        return -1;
    return 0;
}

// Post-header normalization. The available-hero bitset controls the
// live availability bytes, explicit per-player hero masks override the
// all-player default, and artifact victory conditions reserve their target
// before random artifact placement starts.
// The body is the /Od SoD 3.1 one (0x54abd0): a const_iterator walk with
// the record bound to a reference, the all-players mask built in the test
// and the victory type switched on.
VA(0x004c4e30, 0xD3)
MAC_ADDRESS(0x0db6b0, 0x154)  // sole new-map caller + map-header/member layout
void game::applyMapHeaderAvailability()
{
    for (int heroId = 0; heroId < kNumHeroes; ++heroId) {
        if (sMapHeader.m_availableHeroes[heroId])
            heroAllocInfo[heroId] = -1;
        else
            heroAllocInfo[heroId] = hero::HERO_AVAILABILITY_RESERVED;
    }

    for (std::map<int, CMapHeaderData::type_map_hero_info>::const_iterator it =
             sMapHeader.m_heroPlayerSetups.begin();
         it != sMapHeader.m_heroPlayerSetups.end(); ++it) {
        const CMapHeaderData::type_map_hero_info& info = it->second;
        if (info.m_players != ~std::bitset<kNumPlayers>())
            m_heroPoolMap[it->first] = info.m_players;
    }

    switch (sMapHeader.m_victoryCondition.Type) {
    case eVCAquireArtifact:
    case eVCTransportArtifact:
        reservedArtifactInfo[sMapHeader.m_victoryCondition.ArtifactNum] = true;
        break;
    }
}

// Dreamcast NewSMapHeader::Save (game.cpp:6792) records enum_buffer, count,
// i, uchar_buffer, char_buffer, bool_buffer, sbyte_buffer and the hero-name
// string s, and no slot pointer: every player field indexes the slot array by
// i. Its byte stores name the buffer of each shared field - difficulty and AI
// strategy through enum_buffer (6834/6852), the castle coordinates through
// uchar_buffer (6890..6900), the hero id and portrait through sbyte_buffer
// (6906/6914), the victory type, loss type and team count through char_buffer
// (6935..6957) - and retail's frame keeps exactly those groups in separate
// byte slots (-0xe, -0xd, -0xf, -0x18).
// The Complete-only setup records end with the canonical packed-bit writer:
// retail's loop is its `packed[index >> 3] |= 1 << (index & 7)` over an
// unsigned index, and the bitset range-throw sits one inline level deeper
// than a direct test(), so _Grow expands at depth 8 and its own children
// (_Refcnt, _Tidy, _Copy, max_size) are refused by the depth limit, as in
// retail. The setup key and portrait are value writes: retail homes them in
// the slot the other writeValue<char> temporaries use (-0x11), and the
// record is bound to one reference, which leaves the iterator increment its
// inline share. The name bytes are written with length() again; the length
// word is the owned swapped value (Mac) of DC's count.
// The indexed slot statements raise the root cost into retail's window
// (root cb 1198 -> 1245). 95.45 -> 100%.
// DC also stores each checked write's status in count before testing it.
// All nineteen statements raise the root cost past retail's window (cb
// 1338: basic_string::_Eos expands in the range-throw, 97.46%). With the
// victory and loss Type members plain char, as Dreamcast records them, the
// window admits one to thirteen of them and none leaves _Grow a call
// (89.28%). The first thirteen are written as DC has them; the last six
// tests stay fused until the rest of the root's cost is accounted for.
// FLAGGED FOR CLEANUP (accepted for 100%): only the first thirteen of Dreamcast's nineteen `count = write(...)` stores are written, a count chosen for the inline budget.
// The SoD 3.1 /Od body (0x54ad60) stores all nineteen as well, and walks the
// setup records with a const_iterator read through `it->` per field.
// DC game.cpp:6920 records construction of the local string from the saved
// hero name; Mac 0xdb804+0x40c retains that constructor call.
VA(0x004c4f10, 0x71D)
DC_ADDRESS(0x0b0188, 0x5cc)
MAC_ADDRESS(0x0db804, 0x6f0)  // game::Save caller + DC identity + stream-write order
DC_LOC(6792, 180)
int NewSMapHeader::Save(TAbstractFile* outfile)
{
    char enum_buffer;
    int count;
    int i;
    unsigned char uchar_buffer;
    char char_buffer;
    char bool_buffer;
    // DC NewSMapHeader::Save records sbyte_buffer as signed char.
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

// Mac native decodes the saved-header version/size at 0xdbf3c/0xdbfb8
// after successful reads, and the unchecked wide-alignment value at 0xdc230.
// Reuse the canonical endian readers; the Windows TU remains byte-flat.
// Saved headers share the scenario header's scalar layout but add four
// versioned migrations: max hero level, widened alignment masks, custom hero
// records, and per-player availability masks.  The two old campaign hero ids
// use the same pre-25 remap as the other saved-game readers.
// The body is the /Od SoD 3.1 one (0x54b500): count, bool_buffer, a char x,
// uchar_buffer and enum_buffer declared in that order, every checked read
// (and both loadString results) stored in count before its test as DC
// 6983/6984 .. 7147/7148 also record, the player fields indexed by the loop
// counter, the conditions tested against -1 in the char, a counter of its
// own for the team fill, the max hero level read unsigned and the setup
// records read inside the version test.
VA(0x004c5630, 0x7CD)
DC_ADDRESS(0x0b0754, 0x752)
MAC_ADDRESS(0x0dbef4, 0x8b8)  // DC Load + saved-header callers + helper edges
DC_LOC(6974, 209)
int NewSMapHeader::Load(TAbstractFile* infile, int saveVersion)
{
    int count;
    char bool_buffer;
    char x;
    unsigned char uchar_buffer;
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

    if (saveVersion >= g_saveVersionMaxHeroLevel) {
        m_maxHeroLevel = readValue<unsigned char>(infile);
    } else {
        m_maxHeroLevel = 0;
    }

    numPlayers = minNumHumanPlayers = maxNumHumanPlayers = 0;

    for (int i = 0; i < kNumPlayers; ++i) {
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

        if (saveVersion < g_saveVersionWideAlignments) {
            PlayerSlotAttributes[i].legal_alignments =
                readValue<unsigned char>(infile);
        } else {
            PlayerSlotAttributes[i].legal_alignments =
                readValue<unsigned short>(infile);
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

    count = infile->read(&x, sizeof(x));
    if (count < sizeof(x))
        return -1;
    m_victoryCondition.Type = x;
    m_victoryCondition.GameWon = false;
    m_victoryCondition.playerWinner = -1;
    if (x != -1)
        loadVictoryCondition(x, infile, saveVersion);

    count = infile->read(&x, sizeof(x));
    if (count < sizeof(x))
        return -1;
    m_lossCondition.Type = x;
    m_lossCondition.GameLost = false;
    m_lossCondition.playerLoser = -1;
    if (x != -1)
        loadLossCondition(x, infile, saveVersion);

    count = infile->read(&x, sizeof(x));
    if (count < sizeof(x))
        return -1;
    numTeams = x;
    if (numTeams) {
        count = infile->read(teamInfo, sizeof(teamInfo));
        if (count < sizeof(teamInfo))
            return -1;
    } else {
        for (int i = 0; i < kNumPlayers; ++i)
            teamInfo[i] = i;
    }

    m_heroPlayerSetups.clear();
    if (saveVersion >= g_saveVersionCustomHeroSetups) {
        unsigned int setupCount = readValue<unsigned char>(infile);
        while (setupCount > 0) {
            int heroKey = readValue<unsigned char>(infile);

            // Mac dc60c..dc61c and Windows test the portrait byte against the
            // sentinel in place, as in read(); the >=30 admission has no remap.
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
    }

    return 0;
}

VA(0x004c5e00, 0x210)
DC_ADDRESS(0x0b0ea8, 0x266)
MAC_ADDRESS(0x0dc7ac, 0xcc)  // DC Get + five PC callers + TGzFile/Read edges
DC_LOC(7185, 45)
int NewSMapHeader::Get(const char* path, const char* filename,
                       int campaignMap)
{
    std::string fullPath(path);
    fullPath += DATA_COMPGEN(0x00677dac, newMapGetPathSeparator, "\\");
    fullPath += filename;

    try {
        TGzFile infile(
            fullPath.c_str(),
            DATA_COMPGEN(0x00677d6c, newMapGetGzReadMode, "rb"));
        if (Read(&infile, campaignMap) < 0)
            return -1;
    } catch (const TGzFile::TOpenFailure&) {
        return -1;
    }
    return 0;
}

// DC NewSMapHeader::readString, static with a string reference.
// DC names size/count/instr.
VA(0x004c6010, 0x1CE)
DC_ADDRESS(0x0b1110, 0x11e)
MAC_ADDRESS(0x0dc878, 0x114)
OD_ADDRESS(0x54c120, 0xc5)
DC_LOC(7232, 49)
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

// DC game.cpp:7290 subscripts townPool and 7317 names IsComputerTeam followed
// by IsHumanTeam on GetTeam results, not the GetTown/is_human_ally wrappers.
VA(0x004c61e0, 0x4A8)
DC_ADDRESS(0x0b1230, 0x518)
MAC_ADDRESS(0x0dc98c, 0x3dc)
OD_ADDRESS(0x54c220, 0x3e9)
DC_LOC(7289, 84)
void game::ClaimTown(int townId, int newPlayerOwner, bool bIsRemoteMove, bool check_end_game)
{
    town* thisTown = &townPool[townId];
    long i;
    long old_owner;
    if (thisTown->playerOwner == newPlayerOwner)
        return;
    old_owner = thisTown->playerOwner;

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
                      townPool[townId].mapZ, newPlayerOwner, 5, bIsRemoteMove);

        if (thisTown->townType == eTownTower) {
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

VA(0x004c66e0, 0xCB)
DC_ADDRESS(0x0b1748, 0xde)
MAC_ADDRESS(0x0dcd68, 0x10c)
OD_ADDRESS(0x54c710, 0xd8)
DC_LOC(7379, 23)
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

VA(0x004c67b0, 0x1A4)
DC_ADDRESS(0x0b1828, 0x15e)
MAC_ADDRESS(0x0dce74, 0x11c)
OD_ADDRESS(0x54c820, 0xd9)
DC_LOC(7407, 28)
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

VA(0x004c6960, 0xC9)
DC_ADDRESS(0x0b1988, 0xc8)
MAC_ADDRESS(0x0dcf90, 0xfc)
OD_ADDRESS(0x54c980, 0xb4)
DC_LOC(7441, 15)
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

// DC game.cpp:7462 calls cell(int, int, int); line 7499 constructs and sends
// the message in one statement, with no named message local.
// DC 7473/7475/7481/7498 accesses the inherited shipyard-owner member directly.
VA(0x004c6a30, 0x21F)
DC_ADDRESS(0x0b1a50, 0x23c)
MAC_ADDRESS(0x0dd08c, 0x298)
OD_ADDRESS(0x54cac0, 0x1ed)
DC_LOC(7461, 43)
void game::ClaimShipyard(type_point location, int newPlayerOwner)
{
    // DC 7462 acquires cell before 7464 initializes the hero pointer.
    // get_cell(location) changes this body (the point is copied).
    NewmapCell* cell = worldMap.cell(location.x, location.y, location.z);
    hero* this_hero = NULL;
    if (cell->type == HERO) {
        this_hero = gpGame->GetHero(cell->extraInfo);
        this_hero->restore_cell();
    }

    if (cell->shipyard_info.owner != newPlayerOwner) {
        if (cell->shipyard_info.owner >= 0) {
            playerData* current_player = &player[cell->shipyard_info.owner];
            long i;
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

VA(0x004c6c50, 0x2EB)
DC_ADDRESS(0x0b1c8c, 0x28e)
MAC_ADDRESS(0x0dd324, 0x3e8)
DC_LOC(7507, 62)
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
                && this_town->HasBuilding(town::UpgradedDwellingID(type_building_id(i)), true)) {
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
    if (view_army_window)
        delete view_army_window;
}

// Original GetRandomNumTroops, game.cpp:7572; inlined in RandomizeEvents.
DC_ADDRESS(0x0b1f1c, 0x42)
MAC_ADDRESS(0x0dd70c, 0x38)
DC_LOC(7572, 3)
int game::GetRandomNumTroops(int whichMon)
{
    return Random(akCreatureTypeTraits[whichMon].wanderingLow,
                  akCreatureTypeTraits[whichMon].wanderingHigh);
}

VA(0x004c6f40, 0x3F)
DC_ADDRESS(0x0b1f60, 0x44)
MAC_ADDRESS(0x0dd744, 0x54)
OD_ADDRESS(0x54d1d0, 0x44)
DC_LOC(7577, 10)
void StartAITheme()
{
    char tempName[40];

    sprintf(tempName, DATA_COMPGEN(0x00677eac, aiThemeFormat, "AITheme%d"),
            Random(1, 3) - 1);
    gpSoundManager->StartMP3(tempName, 0, true);
}

VA(0x004c6f80, 0x4F)
DC_ADDRESS(0x0b1fa4, 0x1c)
MAC_ADDRESS(0x0dd798, 0x30)
OD_ADDRESS(0x54d230, 0x27)
DC_LOC(7589, 7)
void game::TurnOnAIMusic()
{
    StartAITheme();
    gpSoundManager->m_playSounds = 0;
}

VA(0x004c6fd0, 0x10)
DC_ADDRESS(0x0b1fc0, 0x10)
MAC_ADDRESS(0x0dd7c8, 0x14)
OD_ADDRESS(0x54d260, 0x22)
DC_LOC(7598, 3)
void game::TurnOffAIMusic()
{
    gpSoundManager->m_playSounds = 1;
}

// The HoMM2 turn-transition skeleton plus Complete's victory-condition
// sweep, local-human turn timer, network-state transfer/retry and
// visiting/recruit hero refreshes.
// The owned hero is acquired directly, without getHero's -1 guard (DC 7741);
// the later recruit/garrison refreshes use getHero.
// Dead in retail (never read; SoD 3.1 /Od 0x54d290, unconfirmed in Complete):
// the unread currentWeek copy of week. The declaration order, the direct
// recruit reads, the inline TransmitSaveGame test and the two store orders are
// /Od's form.
VA(0x004c6fe0, 0x947)
DC_ADDRESS(0x0b1fd0, 0xb04)
MAC_ADDRESS(0x0dd7dc, 0x89c)  // dc-name/order + retail caller/callee/body
OD_ADDRESS(0x54d290, 0x915)
DC_LOC(7603, 290)
void game::NextPlayer()
{
    int i;
    int iHumans;
    int giCurPlayerSave;
    int iToWho;
    bool last_was_human;
    int currentWeek;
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
        if (gpCurPlayer->recruits[i] != -1)
            heroPool[gpCurPlayer->recruits[i]].flags &= ~hero::HERO_FLAG_FLED_TO_TAVERN;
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
            DATA_COMPGEN(0x00691210, nextPlayerEmptyRollover, ""));
    }

    if (gpGame->player[giCurPlayer].iDeathCountDown > 0)
        --gpGame->player[giCurPlayer].iDeathCountDown;
    gpAdvManager->DeactivateCurrTown(false);
    gpAdvManager->DeactivateCurrHero(false);

    last_was_human = player[giCurPlayer].IsHuman();
    currentWeek = week;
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
            DATA_COMPGEN(0x00691210, nextPlayerSoloEmptyRollover, ""));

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
            if (!gpGame->TransmitSaveGame(iToWho, 0, true, makeOrig)
                && gbPlayerDrop) {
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

VA(0x004c7930, 0x266)
DC_ADDRESS(0x0b2ad4, 0x55c)
MAC_ADDRESS(0x0de078, 0x308)
OD_ADDRESS(0x54ddf0, 0x299)
DC_LOC(7898, 57)
int game::ComputeDailyGold(int iWhichPlayer, bool include_silo)
{
    int i;
    const playerData& p = player[iWhichPlayer];
    int iGold = 0;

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
        iGold = static_cast<int>(iGold * 0.85);
    else if (sSetup.handicap[iWhichPlayer] == NEW_MAP_HANDICAP_SEVERE)
        iGold = static_cast<int>(iGold * 0.7);
    return iGold;
}

// DC game.cpp:7964/7970 uses town-vector accesses directly.
VA(0x004c7ba0, 0xAC)
DC_ADDRESS(0x0b3030, 0x14c)
MAC_ADDRESS(0x0de380, 0xb8)  // MAC_ABSTRACTION_FROM(tokens1:dfc52e9173c5,100.0000): HasBuilding now delegates its active-mask read to canonical get_building_mask; CW changes expansion context of this false-arm call.
OD_ADDRESS(0x54e130, 0xfd)
DC_LOC(7958, 18)
bool game::GrowCoverOfDarkness()
{
    bool changed = false;
    for (int i = 0; i < townPool.size(); ++i) {
        if (townPool[i].townType == eTownNecropolis
            && townPool[i].HasBuilding(SPECIAL_BUILDING_ID, false)) {
            gpGame->ResetVisibility(townPool[i].mapX, townPool[i].mapY,
                                    townPool[i].mapZ, townPool[i].playerOwner,
                                    20);
            changed = true;
        }
    }
    return changed;
}

VA(0x004c7c50, 0x389)
DC_ADDRESS(0x0b317c, 0x6da)
MAC_ADDRESS(0x0de438, 0x3e0)
OD_ADDRESS(0x54e270, 0x5ec)
DC_LOC(7978, 109)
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
        if (townPool[i].townType == eTownTower
            && townPool[i].HasBuilding(EXTRA_0_ID, false)) {
            range = 20;
        }

        if (townPool[i].playerOwner != -1) {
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
                if (tempCell->is_trigger && tempCell->type == SHIPYARD
                    && tempCell->shipyard_info.owner != -1) {
                    SetVisibility(x, y, z,
                                  tempCell->shipyard_info.owner,
                                  3, false);
                }
            }
        }
    }
}

// Dreamcast game.cpp:8123 passes town.m_owner directly to is_human_ally;
// lines 8124 and 8126 place the zero store before the decrement.
// DC game.cpp:8094..8254 records hero/array references and a long town_id.
// The body is the /Od SoD 3.1 one (0x54e9e0): the build test reads the
// town's builtThisTurn directly, and one iMaxMana declared ahead of the
// mana loop serves it and both town-hero refills.
VA(0x004c7fe0, 0x462)
DC_ADDRESS(0x0b3858, 0x532)
MAC_ADDRESS(0x0de818, 0x6e4)
DC_LOC(8094, 161)
void game::PerDay()
{
    // Dreamcast's local static: the Mystic Pond's rare resources.
    DATA(0x0063e668) static const EGameResource resources[4] = {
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

    if (day == 1) {
        for (long town_id = 0; town_id < townPool.size(); ++town_id) {
            town& current_town = townPool[town_id];
            if (current_town.townType == eTownRampart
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

    int iMaxMana;
    for (i = 0; i < kNumHeroes; ++i) {
        hero& currHero = heroPool[i];
        iMaxMana = currHero.GetMaxMana();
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
                iMaxMana = currHero->GetMaxMana();
                if (iMaxMana > currHero->mana)
                    currHero->mana = static_cast<short>(iMaxMana);
            }
            if (currTown->garrisonHero != -1) {
                hero* currHero = GetHero(currTown->garrisonHero);
                iMaxMana = currHero->GetMaxMana();
                if (iMaxMana > currHero->mana)
                    currHero->mana = static_cast<short>(iMaxMana);
            }
        }
    }

    bGrailAsked = false;
}

// DC names the long loop index recruit, THeroID hero_id and the selected
// hero pointer old_hero.
DC_ADDRESS(0x0b3d8c, 0x74)
MAC_ADDRESS(0x0deefc, 0x9c)
DC_LOC(8266, 19)
void game::clear_recruits(THeroID recruits[2])
{
    long recruit;
    THeroID hero_id;
    hero* old_hero;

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

// The static function's THeroID
// result and hero_id loop local retain the native hero-ID domain.
// Retail bug: with no free hero of the class the result is kNumHeroes, not
// eHeroNone, and set_weekly_recruits (the tutorial's only caller) tests for -1:
// it would store 156 as the recruit and write heroAllocInfo[156].
DC_ADDRESS(0x0b3e00, 0x5e)
MAC_ADDRESS(0x0def98, 0x114)
DC_LOC(8290, 13)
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

// Complete passes a player index instead of the older recruits/align pair.
// The local artifact is built with the TArtifact constructor.
// The body is the /Od SoD 3.1 one (0x54f090): locals in that order, the
// empty-slot test around the body, the other recruit's id staged in hero_id,
// the general pick ahead of the tutorial chain and the hero taken from the
// pool directly.
VA(0x004c8450, 0x248)
DC_ADDRESS(0x0b3e60, 0x1ee)
MAC_ADDRESS(0x0df0ac, 0x238)  // MAC_ABSTRACTION_FROM(tokens1:1f05a99c1752,29.3706): DC function-scope hero, class, id and backpack locals restore the Windows lifetimes; CW allocates them differently (masked 88 -> 81 of 142).
DC_LOC(8308, 45)
void game::set_weekly_recruits(int playerPos)
{
    playerData* pPlayer = &player[playerPos];
    long recruit;
    THeroID hero_id;
    THeroClass excluded;
    hero* new_hero;
    long i;
    type_artifact artifact(eArtifactNone);

    for (recruit = 0; recruit < 2; ++recruit) {
        if (pPlayer->recruits[recruit] < 0) {
            if (pPlayer->recruits[1 - recruit] < 0) {
                excluded = kNumHeroClasses;
            } else {
                hero_id = pPlayer->recruits[1 - recruit];
                excluded = GetHero(hero_id)->hero_class;
            }

            if (!is_tutorial || week > 2) {
                hero_id = GetNewHeroId(
                    playerPos, excluded, recruit == 0, kNumHeroClasses);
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
                    && new_hero->equip_artifact(artifact, -1))
                    new_hero->remove_backpack_artifact(i);
            }

            new_hero->mana = static_cast<short>(new_hero->GetMaxMana());
            SetRandomHeroArmies(hero_id, 0, false);
        }
    }
}

VA(0x004c86a0, 0xD5)
MAC_ADDRESS(0x0df2e4, 0x164)
void game::replace_recruit(int playerPos, long recruitSlot)
{
    playerData* pPlayer = &player[playerPos];
    THeroID heroId;
    THeroClass otherClass;
    otherClass = kNumHeroClasses;
    if (pPlayer->recruits[1 - recruitSlot] != eHeroNone)
    {
        otherClass = GetHero(pPlayer->recruits[1 - recruitSlot])->hero_class;
    }

    heroId = GetNewHeroId(playerPos, otherClass, false, kNumHeroClasses);
    pPlayer->recruits[recruitSlot] = heroId;
    if (heroId == eHeroNone)
        return;
    heroAllocInfo[heroId] = hero::HERO_AVAILABILITY_RESERVED;
    heroPool[heroId].mana = static_cast<short>(heroPool[heroId].GetMaxMana());
    SetRandomHeroArmies(heroId, 0, true);
}

// Inlined in NewMap and PerWeek. The DC neutral recruit pair
// (receiver+0xe188) is gone from the desktop layout.
DC_ADDRESS(0x0b40f4, 0xea)
MAC_ADDRESS(0x0df448, 0x90)
DC_LOC(8373, 17)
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

// Complete's weekly pass keeps the Dreamcast phase order and call graph;
// its creature domain includes the Complete roster and its map-cell
// monster count uses the split 16-bit encoding.
// DC game.cpp:8514/8529/8534 passes map_cell directly to its inherited
// garden, wheel and windmill setters; DC 8543/8547 writes the signed
// fountain bitfield. DC 8563 takes the weekly-visit hero row directly, not
// through getHero.
// The body is the /Od SoD 3.1 one (0x54f530): the roll for a creature week
// kept in i, a count and a creature index of their own, both creature
// scans starting from an if/else and skipping through getAlignment (which
// retail expands twice in the second scan: the elemental tests at 0x4c8878
// and 0x4c889e are its RoE branch, in English SoD 3.0-3.2 as well), the
// grail week reading bonus_creature back, the monster growth added in
// place with the remainder masked, and obscuring_hero cleared before the
// map walk.
VA(0x004c8780, 0x7B7)
DC_ADDRESS(0x0b41e0, 0x5d8)
MAC_ADDRESS(0x0df4d8, 0x6bc)  // PerDay/PerMonth bracket + dc lines/callees; MAC_ABSTRACTION_FROM(tokens1:1041d282a786,21.8677): DC-evidenced recoveries since this checkpoint (57336c584 weekly-visit hero row, e01fd6b03 calendar domain, cell helpers in place of the ExtraInfoUnion casts, DC traits spellings); CW reallocates the loop.
DC_LOC(8398, 187)
void game::PerWeek()
{
    int i;
    // Dead in retail (never read; SoD 3.1 /Od 0x54f53f, unconfirmed in
    // Complete): Dreamcast's iAlign store (8400).
    int iAlign = 0;
    // Dead in retail (redundant; SoD 3.1 /Od 0x54f546, unconfirmed in
    // Complete): set again below (Dreamcast 8401 and 8408).
    long bonus_amount = g_creatureWeekGrowthBonus;
    TCreatureType bonus_creature = eCreatureNone;
    TCreatureType alternate_bonus = eCreatureNone;
    int count;
    int creature;
    int x;
    int y;
    int z;
    NewmapCell* map_cell;
    hero* obscuring_hero;
    int iCount;
    int luck_bonus;
    hero* currHero;

    giWeekType = weekTypeNormal;
    giWeekTypeExtra = Random(0, sizeof(gWeekNames) / sizeof(gWeekNames[0]) - 1);
    bonus_amount = g_creatureWeekGrowthBonus;

    if (week != g_weeksPerMonth) {
        i = Random(1, g_specialWeekRollMax);
        if (i == 1) {
            giWeekType = weekTypeCreature;
            count = 0;
            if (iGameType == 0)
                creature = eCreaturePixie;
            else
                creature = eCreatureCatapult;
            while (creature--) {
                if (getAlignment(creature) == -1)
                    continue;
                if (akCreatureTypeTraits[creature].level < 0)
                    continue;
                ++count;
            }

            count = rand() % count;
            if (iGameType == 0)
                creature = eCreaturePixie;
            else
                creature = eCreatureCatapult;
            while (creature--) {
                if (getAlignment(creature) == -1)
                    continue;
                if (akCreatureTypeTraits[creature].level < 0)
                    continue;
                if (iGameType == 0 && getAlignment(creature) == eTownConflux)
                    continue;
                if (count-- <= 0)
                    break;
            }
            giWeekTypeExtra = creature;
            bonus_creature = TCreatureType(giWeekTypeExtra);
        }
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
    for (z = 0; z < GetNumMapLevels(); ++z) {
        for (y = 0; y < MAP_HEIGHT; ++y) {
            for (x = 0; x < MAP_WIDTH; ++x) {
                map_cell = worldMap.cell(x, y, z);
                if (!map_cell->is_trigger)
                    continue;

                if (map_cell->type != HERO) {
                    obscuring_hero = NULL;
                } else {
                    // DC game.cpp:8476 names GetHero here.
                    obscuring_hero = GetHero(map_cell->extraInfo);
                    obscuring_hero->restore_cell();
                }

                switch (map_cell->type) {
                case MAGIC_SPRING:
                    map_cell->FillMagicSpring(true);
                    break;

                case MONSTER: {
                    if (map_cell->monster_info.dont_grow)
                        break;
                    iCount = (map_cell->monster_info.qty << 4)
                            + map_cell->monster_info.m_growthRemainder;
                    iCount += iCount / 10;
                    if (iCount > 64000)
                        iCount = 64000;
                    map_cell->monster_info.qty = iCount >> 4;
                    map_cell->monster_info.m_growthRemainder = iCount & 0xf;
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

// The body is the /Od SoD 3.1 one (0x54fd90), with Dreamcast's locals:
// NUM_CREATURE_MONTH_CREATURES counts the twelve creatures the roll picks
// from, i holds the month roll before it counts towns, the normal month
// comes first in the roll chain and the growth test calls get_growth_rate
// in place.
VA(0x004c8f40, 0x378)
DC_ADDRESS(0x0b47b8, 0x39e)
MAC_ADDRESS(0x0dfb94, 0x340)
DC_LOC(8593, 108)
void game::PerMonth()
{
    // Dreamcast's local static (const char[12]): the Complete-roster
    // creature ids an ordinary creature month rolls.
    DATA(0x0063e678) static const signed char giMonType[12] = {
        eCreatureSerpentFly, eCreatureGriffin, eCreatureCentaur,
        eCreatureGremlin, eCreatureHobgoblin, eCreatureGog,
        eCreatureTroglodyte, eCreatureHarpy, eCreatureLizardman,
        eCreaturePegasus, eCreatureWolfRider, eCreatureWight
    };
    const int NUM_CREATURE_MONTH_CREATURES = 12;
    int i;
    int j;
    int growth;
    town* currTown;
    int x;
    int y;
    int z;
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

    for (i = 0; i < townPool.size(); ++i) {
        // Quirk: `<=` runs j to 14, one past the fourteen dwelling slots;
        // get_growth_rate(14) asks for building id MAX_BUILDING_TYPE, which
        // is not a building, so that pass does nothing.
        for (j = 0; j <= 14; ++j) {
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
// iGameType == 0 is the no-expansion map - everything from
// eCreaturePixie up is struck out. On an expansion map only the six
// Armageddon's Blade neutral specials go, plus, in a Shadow of Death
// campaign, the ten Conflux-exclusive creatures.
//
// The final scan has NO bound and no `count() == 0` guard: on an empty
// bitset retail rolls Random(0, -1) and walks off the end. Transcribed
// faithfully.
// The body is the /Od SoD 3.1 one (0x550220) but for operator+: SoD's takes
// the iterator by reference, copies it and calls a member operator+=
// (0x563260, 0x565e70). That header form leaves one bitset::operator[] a
// call here in Complete (95.93%): `vc6 states --knob inline` wants root
// cost 623..642 where this body gives 609, or an operator+ of cost 40 or
// less where SoD's costs 53; writeMapHeader falls to 99.85 with it.
VA(0x004c92c0, 0x202)
DC_ADDRESS(0x0b4b58, 0x12a)
MAC_ADDRESS(0x0dfed4, 0x398)  // MAC_ABSTRACTION_FROM(tokens1:38ec85859b6c,28.1385): native iterator addition replaces the provisional fromOffset factory; by-value temporary copies shift CW stack and register allocation.
DC_LOC(8707, 30)
TCreatureType game::GetRandomMonster(int minLevel, int maxLevel)
{
    std::bitset<eCreatureCatapult> monsterOk;
    monsterOk.set();

    if (!iGameType) {
        std::fill(bitset_begin(monsterOk) + eCreaturePixie,
                  bitset_end(monsterOk), false);
    } else {
        monsterOk[eCreatureAzureDragon] = false;
        monsterOk[eCreatureCrystalDragon] = false;
        monsterOk[eCreatureFaerieDragon] = false;
        monsterOk[eCreatureRustDragon] = false;
        monsterOk[eCreatureEnchanter] = false;
        monsterOk[eCreatureSharpshooter] = false;
        if (gbInCampaign
            && sCampaign.getCurrentCampaign() >= CAMPAIGN_CRAG) {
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

    for (int i = 0; i < eCreatureCatapult; ++i) {
        int level = akCreatureTypeTraits[i].level;
        if (level < minLevel || level > maxLevel)
            monsterOk[i] = false;
    }

    int curCount = Random(0, monsterOk.count() - 1);
    for (i = 0; true; ++i) {
        if (monsterOk[i]) {
            if (curCount == 0)
                break;
            --curCount;
        }
    }
    return TCreatureType(i);
}

// The body is the /Od SoD 3.1 one (0x550600): i, x and the three counts
// declared in that order, and every scan skipping a disabled artifact with
// its own continue before the class test.
VA(0x004c94d0, 0xCD)
DC_ADDRESS(0x0b4c84, 0x180)
MAC_ADDRESS(0x0e0278, 0x398)
DC_LOC(8749, 69)
TArtifact game::GetRandomArtifactId(int ArtifactClass)
{
    int i;
    int x;
    int TotalInClass;
    int UnallocatedInClass;
    int curCount;

    TotalInClass = 0;
    UnallocatedInClass = 0;
    for (i = 0; i < kNumArtifacts; ++i) {
        if (akArtifactTraits[i].m_disabled)
            continue;
        if (akArtifactTraits[i].m_class & ArtifactClass) {
            ++TotalInClass;
            if (!artifactAllocInfo[i])
                ++UnallocatedInClass;
        }
    }

    curCount = 0;
    if (UnallocatedInClass) {
        x = Random(0, UnallocatedInClass - 1);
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
        curCount = 0;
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
        return GetRandomArtifactId(g_allRandomArtifactClasses);
    }
}

// Complete adds the level-mask overload. SoD 3.1 /Od 0x550860 takes the mask
// by non-const value, reads it through operator[] and declares its four
// locals at the top.
VA(0x004c95a0, 0x18E)
DC_ADDRESS(0x0b4e04, 0x19c)
MAC_ADDRESS(0x0e0610, 0x1e4)
OD_ADDRESS(0x550860, 0x220)
DC_LOC(8828, 66)
SpellID game::GetRandomSpell(std::bitset<5> spellLevels)
{
    int i;
    int x;
    int UnallocatedInLevel = 0;
    int curCount;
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

MAC_ADDRESS(0x0e07f4, 0x68)
SpellID game::GetRandomSpell(int level)
{
    std::bitset<5> spellLevels;
    spellLevels[level - 1] = true;
    return GetRandomSpell(spellLevels);
}

// Inlined in NewMap, including Complete's enlarged roster and separate
// last-Wisdom/last-magic-school tracking bytes; Mac retains the body.
// SoD 3.1 /Od 0x550b70 stores GetMobility() into currMobility and reloads
// it for maxMobility: one chained assignment. Written as two statements,
// NewMap's expansion of this body falls to 93.27 (the second store reloads
// currMobility); a mobility local is not in the /Od frame.
DC_ADDRESS(0x0b4fa0, 0xf4)
MAC_ADDRESS(0x0e085c, 0xb4)
DC_LOC(8896, 19)
void game::RandomizeHeroPool()
{
    int heroIndex;
    for (heroIndex = 0; heroIndex < kNumHeroes; ++heroIndex) {
        heroPool[heroIndex].experience = Random(0, 50) + 40;
        SetRandomHeroArmies(heroIndex, 0, false);
        heroPool[heroIndex].maxMobility = heroPool[heroIndex].currMobility =
            heroPool[heroIndex].GetMobility();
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
VA(0x004c9730, 0x159)
DC_ADDRESS(0x0b5094, 0x268)
MAC_ADDRESS(0x0e0910, 0x1c4)
DC_LOC(8924, 45)
void game::SetRandomHeroArmies(int iHero, int bCheat, bool minimal)
{
    armyGroup* current_army = &heroPool[iHero].heroArmy;
    long i;
    const THeroTraits* traits = &akHeroTraits[iHero];

    if (gbInCampaign
        && iHero == eHeroSolmyr
        && sCampaign.getCurrentCampaign() == CAMPAIGN_YOG
        && sCampaign.getCurrentMap()) {
        traits = &akHeroTraits[eHeroYog];
    }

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
            current_army->armies[1] = traits->m_2ndStack;
            current_army->numTroops[1] = Random(traits->m_2ndStackLow,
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

// SoD 3.1 /Od 0x550f50 form: the hole arm passes objType, which retail
// folds to TERRAIN_HOLE.
VA(0x004c9890, 0xFD)
DC_ADDRESS(0x0b52fc, 0x1fc)
MAC_ADDRESS(0x0e0ad4, 0x114)
OD_ADDRESS(0x550f50, 0xd0)
DC_LOC(9146, 47)
void game::InsertObject(int x, int y, int z, int objType, int objectIndex, int extraInfo)
{
    if (objType == RANDOM_MONSTER)
        objType = MONSTER;

    CObject Obj(static_cast<unsigned char>(x),
                   static_cast<unsigned char>(y),
                   static_cast<unsigned char>(z), 0, extraInfo);

    if (objType == TERRAIN_HOLE) {
        worldMap.setObjectType(
            &Obj, objType, 0, worldMap.cell(x, y, z)->GroundSet);
    } else {
        worldMap.setObjectType(
            &Obj, objType, objectIndex, -1);
    }

    worldMap.Objects.push_back(Obj);
    worldMap.PlaceObject(worldMap.Objects.size() - 1, true);
}

// Defined here, behind NewMap: retail .data holds these four right after
// the local statics of calculate_production, GiveTroopsToNeutralTown and
// NewMap (0x677978..0x6779e3), and VC6 emits a local static where its
// function is compiled.
// Terrain order is dirt through rock;
// water and rock have no digging sprite. The retained retail table is unused.
DATA(0x006779e4) const char* HoleSpriteFilenames[kNumTerrainTypes] = {
    "avlhold0.def", "avlhlds0.def", "avlholg0.def", "avlhlsn0.def",
    "avlhols0.def", "avlholr0.def", "avlholx0.def", "avlholl0.def", "", ""
};
DATA(0x00677a0c) const char* gTownSpriteNames[kNumTownTypes] = { "AVCcast0.def", "AVCramp0.def", "AVCtowr0.def", "AVCinft0.def", "AVCnecr0.def", "AVCdung0.def", "AVCstro0.def", "AVCftrt0.def", "AVChfor0.def" };
DATA(0x00677a30) const char* gCastleSpriteNames[kNumTownTypes] = { "AVCcasx0.def", "AVCramx0.def", "AVCtowx0.def", "AVCinfx0.def", "AVCnecx0.def", "AVCdunx0.def", "AVCstrx0.def", "AVCftrx0.def", "AVChforx.def" };
DATA(0x00677a54) const char* gCapitolSpriteNames[kNumTownTypes] = { "AVCcasz0.def", "AVCramz0.def", "AVCtowz0.def", "AVCinfz0.def", "AVCnecz0.def", "AVCdunz0.def", "AVCstrz0.def", "AVCforz0.def", "AVChforz.def" };

// The materializer ProcessRandomObjects hands each rolled cell. It CLONES
// the object's current CObjectType onto the back of objectTypes,
// overwrites the clone's .def name / type / extra for the concrete
// object, registers the new sprite, and re-points every map cell the
// object covers at the clone.
//
// The dispatch is a real jump table: five entries at 0x4c9d58 and a
// 94-byte `type - ARTIFACT` index table at 0x4c9d6c, both inside this
// function's own extent. RANDOM_MONSTER shares MONSTER's arm and
// RANDOM_TOWN shares TOWN's; every other value falls to the default.
// Arm order below is retail's physical order, i.e. the source order.
//
// The !is_trigger path reaches the tail with tempText UNINITIALIZED. That
// is retail: ProcessRandomObjects only ever calls this for trigger cells,
// so the arm is unreachable in practice. Transcribed, not repaired.
//
// All three tail loops RE-READ their bounds - object_type's height and
// width are reloaded with movsx at each increment, and
// newCell->ObjectCellList.end() at the bottom of every iteration - and
// objectTypes.size() is recomputed at every match rather than hoisted.
// The sprite push_back goes through this->worldMap while
// CalculateCellExtra RELOADS gpGame; do not unify them.
//
// DC's twelve locals include short objectToConvert (sp+0x12), not int;
// the entry load and later comparison preserve that signed interpretation.
// Keep its recorded local identities, named tempSprite, and the canonical
// IsCapitol/IsCastle calls. The body is the /Od SoD 3.1 one (od 0x5510e0):
// tempText declared after object_type, the monster's object type named in
// its arm, the image name assigned to the member directly. That direct
// assignment needed a reference local while bitNumber was declared without
// its bound ([eax+ecx] for the inlined _Eos terminator, 99.98%); with
// town.h's `bitNumber[64]` it is exact.
// DC lines 9245/9246 store the monster cell type before the local type.
// Restoring that order, explicit iterator sequencing and the town predicates'
// public-symbol-proven bool returns are all byte-flat; the latter also preserve
// every measured consumer. SH4 cannot settle an x86 SIB operand-order choice.
// A named ObjectTypes reference across push_back/back/size lowered the Mac
// match from 15.9672% to 15.1460%; the direct member uses were restored.
VA(0x004c9990, 0x43A)
DC_ADDRESS(0x0b54f8, 0x416)
MAC_ADDRESS(0x0e0be8, 0x448)  // anchor-global
OD_ADDRESS(0x5510e0, 0x46b)
DC_LOC(9195, 122)
void game::ConvertObject(NewmapCell* tempCell)
{
    short objectToConvert = tempCell->object_type_index;
    CObject* object = &worldMap.Objects[objectToConvert];

    worldMap.ObjectTypes.push_back(worldMap.ObjectTypes[object->TypeID]);
    CObjectType* object_type = &worldMap.ObjectTypes.back();

    char tempText[100];
    TAdventureObjectType type = NOTHING;
    if (tempCell->is_trigger) {
        type = tempCell->get_map_object();
        switch (type) {
        case RESOURCE:
            strcpy(tempText, gResourceSpriteFilenames[tempCell->objectIndex]);
            break;
        case ARTIFACT:
            sprintf(tempText, gArtifactSpritePrefix, tempCell->objectIndex);
            break;
        case MONSTER:
        case RANDOM_MONSTER: {
            CObjectType* monsterType =
                worldMap.findObjectType(MONSTER, tempCell->objectIndex);
            strcpy(tempText, monsterType->ImageName.c_str());
            tempCell->type = MONSTER;
            type = MONSTER;
            break;
        }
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
    object_type->ImageName = tempText;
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
VA(0x004c9dd0, 0x270)
DC_ADDRESS(0x0b5910, 0x3ca)
MAC_ADDRESS(0x0e1030, 0x3c0)
OD_ADDRESS(0x5516a0, 0x3f8)
DC_LOC(9320, 133)
void game::ProcessRandomObjects()
{
    int x, y, z;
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

// The town-search loop is game::GetTownId inlined. DC line 9464 passes
// GetTownId directly to GetTown and records thisTown.
VA(0x004ca040, 0x1F1)
DC_ADDRESS(0x0b5cdc, 0x2a2)
MAC_ADDRESS(0x0e13f0, 0x1dc)  // linkorder
OD_ADDRESS(0x551ba0, 0x208)
DC_LOC(9455, 56)
void game::CreateTownHeroes(THeroID* startingHeroIds)
{
    THeroID HeroID;
    int i;

    for (i = 0; i < kNumPlayers; i++) {
        if (sMapHeader.PlayerSlotAttributes[i].GenerateHero) {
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
                && gpGame->sCampaign.getCurrentCampaign() == CAMPAIGN_BLOOD
                && gpGame->sCampaign.getCurrentMap() == GAME_SCENARIO_3)
                heroPool[HeroID].GiveExperience(
                    hero::GetExperience(gpGame->GetHero(eHeroMutare)->Level
                                        + SCampaign::MUTARE_START_LEVEL_BONUS),
                    1, false);
        }
    }
}

VA(0x004ca240, 0xF6)
DC_ADDRESS(0x0b5f80, 0xd2)
MAC_ADDRESS(0x0e15cc, 0x1bc)
DC_LOC(9516, 20)
void game::MakeTerrainVisible(int whichPlayer, unsigned short visMask)
{
    int x, y, z;
    unsigned short teamMask = GetTeamMask(whichPlayer);

    for (z = 0; z < GetNumMapLevels(); ++z) {
        for (x = 0; x < MAP_WIDTH; ++x) {
            for (y = 0; y < MAP_HEIGHT; ++y) {
                if ((1 << worldMap.cell(x, y, z)->GroundSet) & visMask) {
                    unsigned short* extraByte = GetMapExtraPtr(x, y, z);
                    *extraByte |= teamMask;
                }
            }
        }
    }
}

// SoD 3.1 /Od 0x551f70 reuses the first loop's i for the empty-slot scan.
VA(0x004ca340, 0x6F)
DC_ADDRESS(0x0b6054, 0xbe)
OD_ADDRESS(0x551f70, 0xbb)
DC_LOC(9539, 35)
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
    for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; i++) {
        if (thisMonInfo->armies[i] < 0) {
            thisMonInfo->armies[i] = static_cast<TCreatureType>(iMonType);
            thisMonInfo->numTroops[i] = iMonNum;
            return;
        }
    }
}

VA(0x004ca3b0, 0x58)
DC_ADDRESS(0x0b6114, 0xbc)
MAC_ADDRESS(0x0e1788, 0x50)
OD_ADDRESS(0x552060, 0x81)
DC_LOC(9576, 16)
int game::ExperienceValueOfStack(const armyGroup* whichGroup, const hero* whichHero)
{
    int expValue = 0;
    for (int i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i) {
        if (whichGroup->numTroops[i] > 0)
            expValue += whichGroup->numTroops[i]
                     * akCreatureTypeTraits[whichGroup->armies[i]].hitPoints;
    }
    if (whichHero)
        expValue += 500;
    return expValue;
}

VA(0x004ca410, 0x116)
DC_ADDRESS(0x0b61d0, 0x128)
MAC_ADDRESS(0x0e17d8, 0x138)
OD_ADDRESS(0x552110, 0x131)
DC_LOC(9596, 28)
void game::SetupAdjacentMons()
{
    int x;
    int y;
    int z;
    type_point excluded(0xff, 0xff, 0xff);
    type_point monster;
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

// Mac retains this helper; both Mac callers pass 1 or 0 and Windows inlines
// it. The older Dreamcast build lacks these calls in CancelComputerScreen.
MAC_ADDRESS(0x0e1910, 0xc4)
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

VA(0x004ca530, 0x80)
DC_ADDRESS(0x0b62f8, 0x64)
MAC_ADDRESS(0x0e19d4, 0x50)
OD_ADDRESS(0x552290, 0x3c)
DC_LOC(9636, 21)
void game::CancelComputerScreen()
{
    bShowIt = 1;
    gpAdvManager->UpdateRadar(true, true, false, false, false);
    setComputerScreenWidgetsEnabled(true);
}

VA(0x004ca5b0, 0x1C9)
DC_ADDRESS(0x0b635c, 0x1dc)
MAC_ADDRESS(0x0e1a24, 0x1d8)
OD_ADDRESS(0x5523a0, 0x1ab)
DC_LOC(9660, 58)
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

VA(0x004ca780, 0xB4)
DC_ADDRESS(0x0b6538, 0x108)
MAC_ADDRESS(0x0e1bfc, 0x100)
OD_ADDRESS(0x5525c0, 0x11b)
DC_LOC(9720, 26)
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
            DATA_COMPGEN(0x00677eb8, heroesLogoBitmapName, "aishield.pcx"));
        const int x = gpAdvManager->advWindow->RadarWidget->x;
        const int y = gpAdvManager->advWindow->RadarWidget->y;
        const int w = gpAdvManager->advWindow->RadarWidget->width;
        const int h = gpAdvManager->advWindow->RadarWidget->height;
        heroLogo->Draw(0, 0, w, h, gpWindowManager->screenBitmap, x, y, false);
        gpWindowManager->UpdateScreen(x, y, w, h);
        ResourceManager::Dispose(heroLogo);
    }
}

VA(0x004ca840, 0x19C)
DC_ADDRESS(0x0b6640, 0x236)
MAC_ADDRESS(0x0e1cfc, 0x21c)
OD_ADDRESS(0x552730, 0x1c6)
DC_LOC(9748, 47)
void game::WaitForPlayer(char* cText, int iPlayer)
{
    if (gbBlackoutPlayer && giNumHumanPlayers > 1 && !gbRemoteOn) {
        gpMouseManager->SetPointer(0, mouseManager::DEFAULT_SET);
        gbAllBlack = 1;
        if (gpCurPlayer->IsLocalHuman())
            gpAdvManager->OverrideBottomView(advManager::BVTYPE_NEW_TURN, 9999999);
        else
            gpAdvManager->OverrideBottomView(advManager::BVTYPE_NONE, 9999999);

        gpSoundManager->m_playSounds = 1;
        gpSoundManager->StopMP3();
        SAMPLE2 sample2 = LoadPlaySample(
            DATA_COMPGEN(0x00677ec8, newWeekSample, "NewWeek.wav"));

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
}

// The DC release body is empty.
DC_ADDRESS(0x0b6878, 0x6)
DC_LOC(9798, 2)
void game::SetupTowns()
{
}

// The nine-faction no-repeat town-name samplers are defined in game.cpp.
// Retail's vector-constructor iterator at 0x4ca9e0 proves nine 24-byte
// TPickRandomTownName objects and its element wrapper proves [0, 15].
DATA(0x006971a0)
// Previous project spelling: gRandomTownNames. Name fits retail's .bss
// order; no native spelling.
static TPickRandomTownName g_randomTownNamePickers[kNumTownTypes];

// text.cpp's town-name table (InitializeTownNameText fills it). Declared
// here, not in an owner header: text.h cannot (retail's .bss enters the
// table after DwellingText, as text.cpp's own definition does), and
// town.h, which declares text.cpp's gTownSizeNames, moves
// TCampaignBrief::TCampaignBrief (campaignbrief) off its exact form by one
// declaration (docs/vc6/handle-period.md).
extern const char* gTownNames[kNumTownTypes][16];

// Inlined in ProcessOnMapTowns; Mac retains it.
DC_ADDRESS(0x0b6944, 0x72)
MAC_ADDRESS(0x0e1f18, 0x80)
DC_LOC(9803, 16)
const char* GetRandomTownName(int townType)
{
    int guess = g_randomTownNamePickers[townType].Pick();
    if (guess == -1) {
        do {
            townType = Random(0, 8);
            guess = g_randomTownNamePickers[townType].Pick();
        } while (guess == -1);
    }
    return gTownNames[townType][guess];
}

// Inlined at its source call; Mac retains it.
DC_ADDRESS(0x0b69b8, 0x3a)
MAC_ADDRESS(0x0e1f98, 0x8c)
DC_LOC(9821, 6)
void ResetRandomTownNames()
{
    for (int x = 0; x < kNumTownTypes; ++x)
        g_randomTownNamePickers[x].Reset();
}

// Complete's town-name lookup has a 16-pointer faction stride, matching
// InitializeTownNameText. townPool is subscripted directly and the string
// assigned.
VA(0x004caa70, 0x39C)
DC_ADDRESS(0x0b69f4, 0x290)
MAC_ADDRESS(0x0e2024, 0x1bc)  // DC name/order + retail map/vector/string shape
OD_ADDRESS(0x552bf0, 0x257)
DC_LOC(9833, 74)
void game::ProcessOnMapTowns()
{
    int x;
    int y;
    int z;
    TownExtra* townExtra;
    town* currTown;
    NewmapCell* tempCell;
    int numMapLayers;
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
                        // Dead in retail (never read; SoD 3.1 /Od 0x552bf0,
                        // unconfirmed in Complete): the owner copy.
                        owner = townExtra->playerOwner;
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

// The body is the /Od SoD 3.1 one (0x552ee0): the town lookup's point and
// cell declared in the located-hero block (the point copy-initialized), and
// the hero count staged in a local (-0x1c) before the store and increment.
VA(0x004cae10, 0x1B1)
DC_ADDRESS(0x0b7204, 0x350)
MAC_ADDRESS(0x0e21e0, 0x230)
DC_LOC(10060, 69)
void game::ProcessOnMapHeroes()
{
    HeroExtra* heroExtra;
    hero* currHero;
    long i;

    for (i = 0; i < kNumHeroes; ++i) {
        heroExtra = &heroExtraPool[i];
        if (heroExtra->location.x >= 0) {
            type_point town_loc = heroExtra->location;
            --town_loc.x;
            NewmapCell* townCell = get_cell(town_loc);
            if (townCell->type == TOWN && townCell->is_trigger
                && heroAllocInfo[heroExtra->id]
                    != hero::HERO_AVAILABILITY_PRISON) {
                --heroExtra->location.x;
            }

            currHero = GetHero(heroExtra->id);
            currHero->initialize_hero(heroExtra);

            if (heroAllocInfo[heroExtra->id]
                != hero::HERO_AVAILABILITY_PRISON) {
                int numHeroes = player[currHero->playerOwner].numHeroes;
                player[currHero->playerOwner].heroes[numHeroes] = currHero->id;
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

// The DC release body is empty; Mac keeps an empty body called by
// townManager::Open and philAI::DoAI.
DC_ADDRESS(0x0b7554, 0xc)
MAC_ADDRESS(0x0e2410, 0x4)
DC_LOC(10132, 2)
void game::CheckHeroConsistency()
{
}

// Retail's EH metadata, live cross-chunk control flow, four-argument ABI and
// SaveGame/diff/transmit/resend fingerprint prove this complete span.
// DC supplies the signature, named locals, scopes and statement order.
// Its line 10382 tests done before the confirmation loop; line 10391 combines
// the null-message and timeout predicates. Keep CMessageKill alive through
// abort returns, and keep the end-message temporary scoped before resends.
//
// Retail corrections: +0xa6 tests status 1 (active); +0x21c/+0x247 call
// FileError on compression failure, as DC lines 10215/10222 also do. Only
// the initial removal calls File::Delete. At +0x39f, idiv uses the quotient
// totalBlocks as dividend and iFileSize as divisor. DC line 10289 also passes
// those operands to __modls: preserve totalBlocks % iFileSize despite its
// unusual behavior; iFileSize % payloadSize is a different algorithm.
//
// MAX 85.0958 (2026-09-07), source hash 9fbd6fc3c561: the retail fixes,
// while loop and done initialized before the player bitmap, verified through
// normalized production objects. DC lines 10279..10286 initialize bytesLeft,
// current, done, numMsgs and curBlock earlier, before the transfer UI; retain
// that full order through the current dip. A lower score does not reject it.
// Scratch controls: top-tested loop 84.0000%; combined timeout byte-flat;
// remainder plus earlier done 84.4738%; complete DC initializer order 83.6804%.
// Production normalization scores differ from those raw-object probes.
//
// Complete uses bool useGuaranteed: DC's unsigned char introduces a test/setne
// conversion before the send loop that retail lacks (81.4869 control).
// Array new in CreateMsg and removing the artificial send-only scope are
// byte-flat. The three player scans use gpGame->GetLocalPlayerGamePos(), but
// access this->m_players; substituting global player-array reads was worse.
// The first destroy-player path reloads its dpid across opaque calls; the
// broadcast loop has a named killDPID, as DC also records. Preserve both.
//
// Mac 0xe2904..0xe2a48 retains the initial-send completion loop, with
// bytesLeft/current/curBlock reset inside it; 0xe2a08 sets done before the
// end-message send. Restoring that loop raises Windows 83.8044% -> 85.0897%.
// Placing done around the final log/end-message statements is Windows-flat.
// At that point the DC-order candidate's frame was 0x3b0 against retail's
// 0x3a4: retail keeps isDiff/newSize in BL/EBX through disjoint phases and
// bytesLeft in EBX through transmission; the candidate kept the packet
// pointer there and spilled these values. Moving the iFileSize declaration alone and swapping
// isDiff/diffSize declarations were byte-flat in earlier controls. Missing DC
// queueSize/attempts/pNetMsg have no independent retail semantics proven yet.
// DC 10473..10491, Mac e2e84..e2ef0 and retail's resend arm store the block
// number first, reuse current/bytesLeft, form unsigned char* end=data+iFileSize,
// then choose the message's blockSize before update(current, blockSize). The
// log reads the message fields and current-data. Restoring those lifetimes
// removes the invented offset/size locals and raises Windows 85.0816 ->
// 92.7077; the frame is now retail's 0x3a4. All 122 CFG blocks align (113
// exact, nine size-only). DC 10326/10327 and Mac e2908/e290c reset current
// before bytesLeft; this source-order correction is Windows-flat. The timeout
// start is DC-proven int; GameTime's unsigned result/argument conversions
// preserve its bit pattern, and that declaration correction is byte-flat.
// The remaining call-report difference is a shifted switch-table target;
// predict-inline's unmatched pair names that table, not a lost game helper.
// Available Mac scores and sibling Windows MAX are unchanged.
// DC 10409/10430 records killDPID before the opaque destroy/drop calls;
// those calls reread the player field, while the later message uses the saved
// ID. DC 10413/10418 and 10434/10437, Mac e2b84/e2bc0 and e2ca0/e2cd8,
// and retail +0x97f/+0xad0 clear network info before constructing the message.
// The broadcast clear intentionally uses m_players[toWho], not m_players[i]:
// retail's +0xad0 block loads [ebp+8] (toWho), Mac e2c2c..e2c44 forms that row before
// reusing r23 as the loop index, and DC 10434 reads the argument slot.
// Preserve this native indexing despite its unusual broadcast behavior.
// These lifetime/receiver corrections raise Windows 92.7077 -> 97.4264;
// all 122 CFG blocks, 101 call entries and 172 relocations now agree.
// Keep the matching isDiff Boolean state: a byte local adds normalization
// at the canonical constructor call (96.63% versus 97.40% in isolation).
// 2026-12-06 (lane OA): 100 at 8d34e105e. The whole body from that commit
// (pre-rename spellings) and an unsigned char done are both still 99.98 now,
// so the drop is unit state outside this body.
// 2026-12-07 (lane FW): 100 again once readMapPoint stands ahead of
// readMapPlayerSlot; nothing in this body changed. 2026-12-11: with the map
// readers in their SoD 3.1 form it is 99.98 again (one load scheduled after
// the next); `homm3 vc6 states` finds it exact at most handle shifts (mod
// 64), a unit-state dip of an unchanged body.
// 2026-12-11 (lane OU): the body now follows the /Od SoD 3.1 build
// (0x5531a0) where it differed: bSChangeSounds and a dead terrain-music copy
// declared ahead of isDiff (the copy as ReceiveSaveGame keeps it), pSmack
// initialized between smack and dlg, two dead counters (Dreamcast's attempts
// and queueSize) zeroed after Start, the end message a temporary whose
// result goes to iReturn, done set on the declined retry, the confirmation
// test a separate if, and no numMsgs increment. Retail bytes are unchanged
// (99.98, still the same handle-state residue: exact at +11..+22 and other
// shifts before the top of the unit).
// 2026-12-11 (lane OH): 100 once the bodies between SaveGame and here take
// their /Od forms (saveVictoryCondition's writeValue calls, GetRandomSpell,
// GiveArmy, ResetAllPlayerVisibility), which moves the "data\\orig.dat"
// literal's handle into the window; LoadMap stays exact.
// 2026-12-12 (lane OW): 99.98 with the SoD 3.1 initializers without
// `focusable` (two handles fewer ahead of it); exact again with SoD's third
// CNetPlayerInfo constructor argument and Dreamcast's widget::EQualifiers
// (+4), inside `vc6 states`' +1..+3 / +11..+14 window.
// With the shared quest base and Complete's widget IDs, the native
// global group beside gArtifactSpritePrefix keeps the two loads before
// PollSound in order, including with the ordinary shipyard_info access.
VA(0x004cafd0, 0xD14)
DC_ADDRESS(0x0b7560, 0x1064)
MAC_ADDRESS(0x0e2414, 0xd20)  // retail body + typed catch + continuation/tables
DC_LOC(10142, 442)
int game::TransmitSaveGame(int iToWho, int thisPlayerDead,
                           bool inGame, bool makeOrig)
{
    CNetMsgHandlerPause netMsgHandlerPause;
    gpAdvManager->TrimLoopingSounds(4);

    CGameTransmitMainMsg* pGameTransmitMainMsg =
        CGameTransmitMainMsg::CreateMsg(GAME_TRANSMIT_PAYLOAD_SIZE);
    int bSChangeSounds;
    int changeSounds;
    bool isDiff = false;
    unsigned long diffSize = 0;
    bSChangeSounds = gpSoundManager->m_playSounds;
    gpSoundManager->m_playSounds = 1;
    changeSounds = gpSoundManager->m_currentTerrainMusic;
    gpSoundManager->SwitchAmbientMusic(-1);
    gpSoundManager->m_playSounds = bSChangeSounds;

    if (gpAdvManager->status == baseManager::STATUS_ACTIVE)
        gpAdvManager->BVMessage((*GameText)[GENERAL_TEXT_SENDING_GAME]);

    SaveGame(gConfig.cCurRemoteSend, false, false, !inGame, true);

    char cFileName[351];
    sprintf(cFileName,
            DATA_COMPGEN(0x00660358, processSearchFoundFormat, "%s%s"),
            DATA_COMPGEN(0x00677d88, dataDirectoryPrefix, ".\\DATA\\"),
            gConfig.cCurRemoteSend);

    if (inGame) {
        File file;
        if (file.Open(DATA_COMPGEN(0x00677fb0, xferOriginalFilename,
                                  "data\\orig.dat"), modeRead)) {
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

            const char* diffFilename = DATA_COMPGEN(
                0x00677fa0, xferDiffFilename, "data\\diff.dat");
            File::Delete(diffFilename);
            int returnValue;
            try {
                TGzFile compressedFile(diffFilename,
                              DATA_COMPGEN(0x00677f9c,
                                           xferDiffWriteMode, "wb6"));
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
        SaveGame(DATA_COMPGEN(0x00660410, remoteOriginalSaveName,
                             "orig.dat"), false, false, false, true);
    DEBUG_TRACE(("Transmit Start: [%s]", cFileName));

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
    DEBUG_TRACE(("Transmitting file size [%d], crc=[%d]", iFileSize,
                 iFullGameCRC));

    // DC 10269 initializes pConfirmMsg before msg; 10274 saves iReturn.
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
    CGameTransferSmack* pSmack = NULL;
    CGameTransferDlg dlg(1);
    if (inGame) {
        smack.Setup(622, 403, true, true);
        smack.SaveScreen();
        pSmack = &smack;
    } else {
        dlg.Setup(DATA_COMPGEN(0x00691210,
                              adventureRolloverEmptyText, ""),
                  medFont);
        dlg.Open(0, true);
        pSmack = &dlg.smack;
    }

    bool useGuaranteed = false;
    if (g_lobbyLaunched || iMPNetProtocol == MP_TCP)
    {
        logFile.Log(DATA_COMPGEN(0x00677f88, xferGuaranteedLog,
                                "Using guaranteed!!"));
        useGuaranteed = true;
    }

    pSmack->Start();
    int attempts = 0;
    unsigned long queueSize = 0;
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
        logFile.Log(DATA_COMPGEN(
            0x00677f54, xferFinishedLog,
            "Finished sending data... Now handling requests.."));
        done = true;
        iReturn = TransmitRemoteData(
            &CGameTransmitEndMsg(giMonthType, giMonthTypeExtra,
                                 giWeekType, giWeekTypeExtra, diffSize),
            iToWho, false, true);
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
            logFile.Log(DATA_COMPGEN(
                            0x00677f34, xferTimeoutLog,
                            "Timeout sending save game [%d]"),
                        retryCount);
            if (retryCount > 1) {
                NormalDialog(
                    (*GameText)[GENERAL_TEXT_DIRECTPLAY_SEND_RETRY_PROMPT],
                    NORMAL_DIALOG_YESNO, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
                if (gpWindowManager->dialogReturn
                        != DIALOG_RETURN_ACCEPT) {
                    done = true;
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
        }
        if (pConfirmMsg) {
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
                DEBUG_TRACE(("Transmitting resend %d size %d (offset=%d)",
                             pGameTransmitMainMsg->m_blockNbr,
                             pGameTransmitMainMsg->m_blockSize, current - data));
                logFile.Log(DATA_COMPGEN(
                                0x00677f08, xferResendLog,
                                "Transmitting resend %d size %d (offset=%d)"),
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
                // A dropped broadcast peer owes no end confirmation;
                // share the confirmation tail exactly as the retail switch does.

            case RS_GAME_XFER_CONFIRM_END:
                logFile.Log(DATA_COMPGEN(
                                0x00677ed4, xferConfirmLog,
                                "Received game transmit end verification from [%d]"),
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

VA(0x004cbd40, 0xA83)
DC_ADDRESS(0x0b85c4, 0xe44)
MAC_ADDRESS(0x0e31b0, 0xc0c)  // retail body +  source shape
DC_LOC(10587, 437)
int game::ReceiveSaveGame(int iFileSize, int iFullGameCRC, int iFromWho,
                          bool inGame, bool isDiff)
{
    CNetMsgHandlerPause netMsgHandlerPause;
    gpAdvManager->TrimLoopingSounds(4);

    if (gpAdvManager->status == baseManager::STATUS_ACTIVE)
        gpAdvManager->BVMessage((*GameText)[GENERAL_TEXT_RECEIVING_GAME]);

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

    logFile.Log(DATA_COMPGEN(
                    0x006780ac, xferReceivingSaveLog,
                    "Receiving save game from [%d]"),
                iFromWho);
    DEBUG_TRACE(("Receiving save game of size [%d]", iFileSize));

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
        dlg.Setup(DATA_COMPGEN(0x00691210,
                              adventureRolloverEmptyText, ""),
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
                (*GameText)[GENERAL_TEXT_NETWORK_RECEIVE_RETRY_PROMPT],
                NORMAL_DIALOG_YESNO, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
            if (gpWindowManager->dialogReturn == DIALOG_RETURN_ACCEPT) {
                iLastDataReceiveTime = GameTime::Get();
                for (int i = 0; i < totalBlocks; ++i) {
                    if (!blockReceived[i]) {
                        logFile.Log(DATA_COMPGEN(
                                        0x0067808c,
                                        xferRequestResendBlockLog,
                                        "Requesting resend block [%d]"),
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
                        (*GameText)[GENERAL_TEXT_CONNECTION_LOST],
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
                DEBUG_TRACE(("Received block #%d size=%d", pMsg->m_blockNbr,
                             pMsg->m_blockSize));
                if (waitingForRetransmit) {
                    logFile.Log(DATA_COMPGEN(
                                    0x00678070,
                                    xferReceivedResendBlockLog,
                                    "Received resend block [%d]"),
                                pMsg->m_blockNbr);
                    done = true;
                    for (int i = 0; i < totalBlocks; ++i) {
                        if (!blockReceived[i]) {
                            logFile.Log(DATA_COMPGEN(
                                            0x0067801c,
                                            xferStillWaitingBlockLog,
                                            "Still waiting for block #%d"),
                                        i);
                            done = false;
                            break;
                        }
                    }

                    if (done) {
                        logFile.Log(DATA_COMPGEN(
                                        0x00678038,
                                        xferAllResendsDoneLog,
                                        "All resends are done.  Sending "
                                        "GameTransmitEndMsg to %d"),
                                    pNetMsg->m_from);
                        waitingForRetransmit = false;
                        CGameTransmitConfirmEndMsg msg;
                        TransmitRemoteDataDPID(
                            &msg, pNetMsg->m_dpidFrom, false, true);
                    } else {
                        logFile.Log(DATA_COMPGEN(
                            0x00678000, xferStillWaitingResendsLog,
                            "Still waiting for resend(s)"));
                    }
                }
                break;
            }

            case RS_GAME_TRANSMIT_END: {
                CGameTransmitEndMsg* pMsg =
                    static_cast<CGameTransmitEndMsg*>(pNetMsg);
                logFile.Log(DATA_COMPGEN(
                    0x00677fe4, xferReceivedEndLog,
                    "Received game transmit end."));
                pSmack->SetPercentage(1.0f);

                for (int i = 0; i < totalBlocks; ++i) {
                    if (!blockReceived[i]) {
                        logFile.Log(DATA_COMPGEN(
                                        0x0067808c,
                                        xferRequestResendBlockLog,
                                        "Requesting resend block [%d]"),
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
                    logFile.Log(DATA_COMPGEN(
                        0x00677fc0, xferSendingDoneLog,
                        "Sending confirmation we are done!"));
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
                        (*GameText)[GENERAL_TEXT_PLAYER_LEFT_DURING_TRANSMISSION],
                        NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1,
                        0);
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
    DEBUG_TRACE(("ReceiveSaveGame complete."));

    if (isDiff) {
        File file;
        const char* diffFilename = DATA_COMPGEN(
            0x00677fa0, xferDiffFilename, "data\\diff.dat");
        File::Delete(diffFilename);
        // Mac checks path creation and data-fork opening separately, with a
        // FileError call for each. Windows File::Open has one error path.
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
                DATA_COMPGEN(0x00677d6c, gzReadMode, "rb"));
            bytesRead = gzfile.read(newSave, diffSize);
        } catch (const TGzFile::TOpenFailure&) {
            FileError(diffFilename);
            ShutDown(NULL);
        }

        if (bytesRead != diffSize) {
            FileError(diffFilename);
            ShutDown(NULL);
        }

        const char* origFilename = DATA_COMPGEN(
            0x00677fb0, xferOriginalFilename, "data\\orig.dat");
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
            DATA_COMPGEN(0x00660358, processSearchFoundFormat, "%s%s"),
            DATA_COMPGEN(0x00677d88, dataDirectoryPrefix, ".\\DATA\\"),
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

// The body is the /Od SoD 3.1 one (0x555b90), with Dreamcast's locals
// (cTemp, cSample, new_hero and the grail week's increase): the new-week
// report nested under the date test with TurnOffAIMusic as its else arm,
// and the grail-week names through GetArmyName.
VA(0x004cc7d0, 0x5FE)
DC_ADDRESS(0x0b9408, 0x5c6)
MAC_ADDRESS(0x0e3dbc, 0x4f0)
DC_LOC(11028, 139)
void game::DoNewTurn()
{
    char cTemp[50];
    char cSample[13];
    int new_hero;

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

    if (day == 1 && (month != 1 || week != 1)) {
        if (giWeekType != weekTypeInvalid) {
            if (week == 1)
                strcpy(cSample, DATA_COMPGEN(0x006780d8, newMonthTurnSample,
                                            "newmonth.wav"));
            else
                strcpy(cSample, DATA_COMPGEN(0x006780cc, newWeekTurnSample,
                                            "newweek.wav"));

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

                case weekTypeInfernoGrail: {
                    long increase = akCreatureTypeTraits[eCreatureImp].growthRate;
                    sprintf(gText, cNewTurn[7],
                            GetArmyName(eCreatureImp, 1),
                            GetArmyName(eCreatureImp, 1),
                            increase,
                            GetArmyName(eCreatureFamiliar, 1),
                            increase);
                    break;
                }
                }
            }

            TurnOffAIMusic();
            // Mac uses channel 2 here; Windows retail passes 3.
            launch_sample(cSample, 30000, 3);
            gpMouseManager->SetPointer(0, mouseManager::DEFAULT_SET);
            gpAdvManager->advWindow->set_background_animation(true);
            NormalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0,
                         -1, 0);
            gpAdvManager->advWindow->set_background_animation(false);
        }
    } else {
        TurnOffAIMusic();
    }
}

VA(0x004ccdd0, 0x56)
DC_ADDRESS(0x0b99d0, 0x62)
MAC_ADDRESS(0x0e42ac, 0x40)
OD_ADDRESS(0x5561c0, 0x68)
DC_LOC(11170, 11)
int game::GetBoatsBuilt()
{
    int count = 0;
    for (int i = 0; i < boatPool.size(); i++) {
        if (boatPool[i].allocated)
            count++;
    }
    return count;
}

// The town list is indexed without the mutable GetTown's -1 sentinel arm
// (the const overload).
VA(0x004cce30, 0xB8)
DC_ADDRESS(0x0b9a34, 0xf0)
MAC_ADDRESS(0x0e42ec, 0xc4)
OD_ADDRESS(0x556250, 0xbb)
DC_LOC(11188, 15)
int game::GetNumThievesGuilds(int iWhichPlayer)
{
    town* thisTown;
    int iThievesGuilds = 0;
    for (int i = 0; i < player[iWhichPlayer].numTowns; i++) {
        thisTown = &gpGame->townPool[player[iWhichPlayer].towns[i]];
        if (thisTown->HasBuilding(TAVERN_ID, false) ||
            (thisTown->townType == eTownCastle &&
             thisTown->HasBuilding(EXTRA_1_ID, false))) {
            iThievesGuilds++;
        }
    }
    return iThievesGuilds;
}

VA(0x004ccef0, 0x23)
DC_ADDRESS(0x0b9b24, 0x30)
MAC_ADDRESS(0x0e43b0, 0x38)
OD_ADDRESS(0x556340, 0x31)
DC_LOC(11205, 13)
void game::SetMapSize(int width, int height)
{
    MAP_WIDTH = width;
    MAP_HEIGHT = height;
    gpSearchArray->Close();
}

DC_ADDRESS(0x0b9b54, 0x44)
DC_LOC(11221, 8)
int game::HeroIDToHeroPos(playerData* pPlayer, int id)
{
    for (int i = 0; i < pPlayer->numHeroes; ++i) {
        if (pPlayer->heroes[i] == id)
            return i;
    }
    return -1;
}

DC_ADDRESS(0x0b9b98, 0x6c)
DC_LOC(11231, 8)
int game::TownIDToTownPos(playerData* pPlayer, int id)
{
    for (int i = 0; i < pPlayer->numTowns; ++i) {
        if (pPlayer->towns[i] == id)
            return i;
    }
    return -1;
}

DC_ADDRESS(0x0b9c04, 0xa6)
MAC_ADDRESS(0x0e43e8, 0xa0)
DC_LOC(11241, 9)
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

DC_ADDRESS(0x0b9cac, 0xaa)
MAC_ADDRESS(0x0e4488, 0xe4)
DC_LOC(11252, 19)
void game::SetSummoningGenerators()
{
    int j;
    for (int i = 0; i < kNumPlayers; ++i) {
        if (!playerDead[i]) {
            playerData* pPlayer = &player[i];
            for (j = 0; j < pPlayer->numTowns; ++j) {
                town* currentTown = GetTown(pPlayer->towns[j]);
                if (currentTown->townType == eTownDungeon
                    && currentTown->HasBuilding(EXTRA_1_ID, false))
                    currentTown->SetSummoningGenerator();
            }
        }
    }
}

// The body is the /Od SoD 3.1 one (0x5565f0), SetMapRumour's shape: x,
// numValidRumours and rumourIndex declared in that order, the table reset
// through memset and the count reused for the second scan.
VA(0x004ccf20, 0x8E)
DC_ADDRESS(0x0b9d58, 0x122)
MAC_ADDRESS(0x0e456c, 0x1a4)
DC_LOC(11273, 36)
void game::SetCannedRumour()
{
    int x;
    int numValidRumours = 0;
    int rumourIndex;

    for (x = 0; x < 256; x++) {
        if (!rumourAllocInfo[x])
            numValidRumours++;
    }

    if (!numValidRumours) {
        memset(rumourAllocInfo, 0, sizeof(rumourAllocInfo));
        numValidRumours = 256;
    }

    rumourIndex = Random(1, numValidRumours);
    numValidRumours = 0;
    for (x = 0; x < 256; x++) {
        if (!rumourAllocInfo[x])
            numValidRumours++;
        if (numValidRumours == rumourIndex) {
            // Retail bug: the text is taken by the roll, not by the slot
            // x that was just marked (SetMapRumour indexes with x). Row 0 is
            // never told, a roll of 256 reads one past the table, and the
            // used marks do not follow the rumours shown.
            rumourAllocInfo[x] = true;
            strcpy(cCurRumour, cRandomTavernText[rumourIndex]);
            return;
        }
    }
}

VA(0x004ccfb0, 0x1BD)
DC_ADDRESS(0x0b9e7c, 0x1c2)
MAC_ADDRESS(0x0e4710, 0x12c)
OD_ADDRESS(0x556730, 0x189)
DC_LOC(11311, 44)
void game::SetMapRumour()
{
    int x;
    int numValidRumours = 0;
    int rumourIndex;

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

// DC 11388 returns after the category chain (DC uses the older text
// operator[]).
// When no category separates the leaders the standings arm runs out into
// the grail rumour through a jump back into the else arm: the SoD 3.1 /Od
// body (0x556920) ends the standings arm with a jump over the else arm
// (0x556aa2) to a jump back to its start (0x556dfe -> 0x556aa7), and the
// grail arm returns explicitly (0x556dfc). Dreamcast keeps a dead branch
// to the end at 11391 between the two arms. value, index and iRetries are
// declared in that order (-0x28, -0x30, -0x34).
VA(0x004cd170, 0x59B)
DC_ADDRESS(0x0ba040, 0xbc4)
MAC_ADDRESS(0x0e483c, 0x4fc)
DC_LOC(11358, 84)
void game::SetSpecialRumour()
{
    // The rolls are separate integer acquisitions
    // (11360/11362, 11401/11403), not floating-point threshold temporaries.
    int iRoll = Random(1, 100);
    if (iRoll < g_specialRumourChance && get_current_turn() > 1) {
        long value[8];
        signed char index[8];
        int iRetries;

        iRetries = 0;
        while (iRetries++ < g_specialRumourAttempts) {
            int iRoll2 = Random(g_specialRumourFirstCategory,
                                  g_specialRumourLastCategory);
            GetCategoryStats(iRoll2, value, index);
            SortStats(value, index);

            if (value[0] != value[1]) {
                if (iRoll2 == g_specialRumourFirstCategory) {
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
                        (*GameText)[
                            GENERAL_TEXT_RUMOR_GRAIL_ABOVE_GROUND_FORMAT],
                        cDirections[iLoc]);
            } else {
                sprintf(cCurRumour,
                        (*GameText)[
                            GENERAL_TEXT_RUMOR_GRAIL_BELOW_GROUND_FORMAT],
                        cDirections[iLoc]);
            }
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

DC_ADDRESS(0x0bac04, 0xa0)
MAC_ADDRESS(0x0e4d38, 0x64)
DC_LOC(11445, 11)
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

VA(0x004cd710, 0x200)
DC_ADDRESS(0x0baca4, 0x20c)
MAC_ADDRESS(0x0e4d9c, 0x2a8)
DC_LOC(11459, 38)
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
            if (get_current_turn() == g_campaignPopulationEventDay
                && sCampaign.getCurrentCampaign() == CAMPAIGN_BLOOD
                && sCampaign.getCurrentMap() == GAME_SCENARIO_0) {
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

// Inlined in both date arms of CheckForTownEvent: select the town, require
// its owner to be local, then grant the two rewards.
DC_ADDRESS(0x0baeb0, 0x44)
MAC_ADDRESS(0x0e5044, 0x84)
DC_LOC(11499, 10)
void game::GiveTownEventReward(const TTownEvent& thisEvent)
{
    town* thisTown = GetTown(thisEvent.TownNum);
    if (giCurPlayer == thisTown->playerOwner) {
        GiveTimeEventReward(&thisEvent);
        thisTown->give_event_reward(thisEvent);
    }
}

VA(0x004cd910, 0xF5)
DC_ADDRESS(0x0baef4, 0xf8)
MAC_ADDRESS(0x0e50c8, 0x10c)  // unique body/order + 0x34-byte TTimedEvent stride
OD_ADDRESS(0x5573a0, 0x115)
DC_LOC(11512, 25)
void game::CheckForTimeEvent()
{
    int i;
    int iDay = get_current_turn();

    for (i = 0; i < worldMap.TimedEventList.size(); ++i) {
        TTimedEvent* thisEvent = &worldMap.TimedEventList[i];
        if ((IsHuman(giCurPlayer)
                 ? thisEvent->m_applyToHuman
                 : thisEvent->ApplyToComputer)
            && (thisEvent->PlayerFlags & giCurPlayerBit)) {
            if (thisEvent->FirstTime == iDay) {
                GiveTimeEventReward(thisEvent);
            } else if (thisEvent->Interval && iDay > thisEvent->FirstTime
                       && (iDay - thisEvent->FirstTime) % thisEvent->Interval
                           == 0) {
                GiveTimeEventReward(thisEvent);
            }
        }
    }
}

VA(0x004cda10, 0x164)
DC_ADDRESS(0x0bafec, 0xf8)
MAC_ADDRESS(0x0e51d4, 0x10c)
OD_ADDRESS(0x557500, 0x115)
DC_LOC(11540, 25)
void game::CheckForTownEvent()
{
    int i;
    int iDay = get_current_turn();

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

// The body is the /Od SoD 3.1 one (0x557660): the index declared before
// the point, and the enemy-hero arm continuing the scan instead of an else.
VA(0x004cdb80, 0x231)
DC_ADDRESS(0x0bb0e4, 0x2fc)
MAC_ADDRESS(0x0e52e0, 0x2cc)
DC_LOC(11571, 59)
bool game::get_random_lith(const std::vector<type_point>& points,
                                    type_point& result, long cell_type,
                                    long excluded) const
{
    long lith_count = points.size();
    long open_count = 0;
    long i;
    type_point exit_point;
    const NewmapCell* exit_cell;

    for (i = 0; i < lith_count; ++i) {
        exit_point = points[i];
        exit_cell = worldMap.cell(
            exit_point.x, exit_point.y, exit_point.z);
        if (exit_cell->type == HERO && exit_cell->is_trigger
            && !OnSameTeam(
                heroPool[exit_cell->extraInfo].playerOwner, giCurPlayer)) {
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
        exit_cell = worldMap.cell(
            exit_point.x, exit_point.y, exit_point.z);
        if (exit_cell->type == HERO && exit_cell->is_trigger
            && !OnSameTeam(
                heroPool[exit_cell->extraInfo].playerOwner, giCurPlayer)) {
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

VA(0x004cddc0, 0x22)
DC_ADDRESS(0x0bb3e0, 0x3c)
MAC_ADDRESS(0x0e55ac, 0x38)
OD_ADDRESS(0x557a40, 0x36)
DC_LOC(11635, 4)
bool game::get_random_lith_exit(long color, type_point& result) const
{
    return get_random_lith(lith_exits[color], result, LITH_ONEWAY_EXIT, -1);
}

VA(0x004cddf0, 0x24)
DC_ADDRESS(0x0bb41c, 0x3e)
MAC_ADDRESS(0x0e55e4, 0x3c)
OD_ADDRESS(0x557a90, 0x38)
DC_LOC(11644, 4)
bool game::get_random_lith(long color, long excluded, type_point& result) const
{
    return get_random_lith(two_way_liths[color], result, LITH_TWOWAY, excluded);
}

VA(0x004cde20, 0x1D)
DC_ADDRESS(0x0bb45c, 0x32)
MAC_ADDRESS(0x0e5620, 0x30)
OD_ADDRESS(0x557ae0, 0x31)
DC_LOC(11653, 4)
bool game::get_random_whirlpool(long excluded, type_point& result) const
{
    return get_random_lith(whirlpools, result, WHIRLPOOL, excluded);
}

VA(0x004cde40, 0xE0)
DC_ADDRESS(0x0bb490, 0x19c)
MAC_ADDRESS(0x0e5650, 0x134)
OD_ADDRESS(0x557b20, 0x117)
DC_LOC(11662, 17)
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

// Member construction follows the shared class declaration order; SCampaign's
// ordinary constructor remains out of line. cartographerFlags is cleared
// before cartographerMask is assigned.
// The SoD 3.1 /Od body (0x557c80) clears every table through std::fill_n
// with the values above: the bool tables through the shared bool instance
// (0x4ae6f0), the obelisks through the char/int one (0x562c30) and the pool
// map with an unsigned count. It passes `~std::bitset<kNumPlayers>()`
// straight to fill_n with no allPlayers local (temporaries at -0x60/-0x64,
// 99.71% with the local). That form leaves bitset<8>::flip a call in
// Complete (96.70%): `vc6 states --knob inline` needs root cost 1144..1333
// where it gives 1139, a cost /Od cannot show; the local supplies it.
VA(0x004cdf20, 0x585)
DC_ADDRESS(0x0bb62c, 0x6fc)
MAC_ADDRESS(0x0e5784, 0x97c)  // anchor-global
DC_LOC(11684, 63)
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
    std::fill_n(m_heroPoolMap, sizeof(m_heroPoolMap) / sizeof(m_heroPoolMap[0]), allPlayers);
    std::fill_n(artifactAllocInfo, sizeof(artifactAllocInfo), false);
    std::fill_n(reservedArtifactInfo, sizeof(reservedArtifactInfo), false);
    std::fill_n(obeliskPool, sizeof(obeliskPool), 0);
    ultimateX = -1;
    ultimateY = -1;
    ultimateZ = -1;
    ultimateRadius = 0x7f;
    ultimateValid = 0;
    iGameType = 0;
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
    std::fill_n(rumourAllocInfo, sizeof(rumourAllocInfo), false);
    is_tutorial = false;
    bGrailAsked = false;
}

// E:\gamedcs\game.cpp:11746
// CodeView dc 0xbd5f4 marks the default constructor compiler-generated.
VA_COMPGEN(0x004ce4b0, 0x68, CLASS_CTOR, HeroExtra)
MAC_COMPGEN_ADDRESS(0x0e66d4, 0x74, CLASS_CTOR, HeroExtra)

VA_COMPGEN(0x004ce520, 0x4A, IMPLICIT_DTOR, HeroExtra)
MAC_COMPGEN_ADDRESS(0x0e667c, 0x58, IMPLICIT_DTOR, HeroExtra)

// CodeView marks this destructor compiler-generated (dc 0xbd630).
VA_COMPGEN(0x004ce570, 0x32, IMPLICIT_DTOR, playerData)
MAC_COMPGEN_ADDRESS(0x0e65b0, 0x68, IMPLICIT_DTOR, playerData)

VA(0x004ce5b0, 0x346)
DC_ADDRESS(0x0bbd28, 0x140)
MAC_ADDRESS(0x0e67ac, 0x3f4)
OD_ADDRESS(0x558450, 0x233)
DC_LOC(11749, 3)
game::~game()
{
    clear_event_records();
}

VA(0x004ce900, 0x3B)
DC_ADDRESS(0x0bbe68, 0x7c)
MAC_ADDRESS(0x0e6ba0, 0x54)
OD_ADDRESS(0x558710, 0x79)
DC_LOC(11754, 9)
boat* game::GetHeroBoat(int id, bool occupied)
{
    for (boat* i = boatPool.begin(); i != boatPool.end(); i++) {
        if (i->allocated && i->occupying_hero == id && i->occupied == occupied)
            return i;
    }
    return NULL;
}

VA(0x004ce940, 0x27)
DC_ADDRESS(0x0bbee4, 0xe8)
MAC_ADDRESS(0x0e6bf4, 0x48)
OD_ADDRESS(0x5587b0, 0x40)
DC_LOC(11766, 12)
bool game::IsHuman(int gamePos) const
{
    if (gamePos >= kNumPlayers || gamePos < 0)
        gamePos = 0;
    return player[gamePos].IsHuman();
}

VA(0x004ce970, 0x3C)
DC_ADDRESS(0x0bbfcc, 0x44)
MAC_ADDRESS(0x0e6c3c, 0x4c)
OD_ADDRESS(0x558800, 0x3d)
DC_LOC(11780, 9)
bool game::IsLocalHuman(int gamePos) const
{
    if (gamePos >= kNumPlayers || gamePos < 0)
        return false;
    return player[gamePos].IsLocalHuman();
}

VA(0x004ce9b0, 0x6A)
DC_ADDRESS(0x0bc010, 0x28)
MAC_ADDRESS(0x0e6c88, 0x3c)
OD_ADDRESS(0x558850, 0x2b)
DC_LOC(11791, 3)
playerData* game::GetLocalPlayer()
{
    return &player[GetLocalPlayerGamePos()];
}

VA(0x004cea20, 0x4E)
DC_ADDRESS(0x0bc038, 0x88)
MAC_ADDRESS(0x0e6cc4, 0x90)
OD_ADDRESS(0x558890, 0x67)
DC_LOC(11796, 12)
int game::GetLocalPlayerGamePos() const
{
    if (iMPNetProtocol == MP_HOTSEAT) {
        if (giCurPlayer < 0 || giCurPlayer >= kNumPlayers
            || !player[giCurPlayer].IsHuman())
            return GetLastHuman();
        return giCurPlayer;
    }
    return giThisGamePos;
}

VA(0x004cea70, 0xE7)
DC_ADDRESS(0x0bc0c0, 0x13a)
MAC_ADDRESS(0x0e6d54, 0xe0)
OD_ADDRESS(0x558910, 0x124)
DC_LOC(11812, 14)
type_point game::get_puzzle_origin() const
{
    type_point result;
    result.x = ultimateX - 9;
    result.y = ultimateY - 8;
    result.z = ultimateZ;

    SRand(ultimateX * 67843 + ultimateY * 81901 + 79451);
    // DC lines 11822/11823 call SRandom.
    result.x += SRandom(-2, 2);
    result.y += SRandom(-2, 2);
    return result;
}

VA(0x004ceb60, 0xBD)
DC_ADDRESS(0x0bc1fc, 0x40)
MAC_ADDRESS(0x0e6e34, 0x48)
OD_ADDRESS(0x558a80, 0x40)
DC_LOC(11828, 8)
char* game::GetPlayerName(int gamePos)
{
    if (gamePos >= kNumPlayers || gamePos < 0)
        gamePos = 0;
    return player[gamePos].GetName();
}

VA(0x004cec20, 0x25)
DC_ADDRESS(0x0bc23c, 0x7c)
MAC_ADDRESS(0x0e6e7c, 0xe4)
OD_ADDRESS(0x558ad0, 0x4f)
DC_LOC(11839, 9)
int game::GetGamePosFromDPID(unsigned long dpid) const
{
    for (int i = 0; i < kNumPlayers; i++) {
        if (player[i].dpid == dpid)
            return i;
    }
    return -1;
}

VA(0x004cec50, 0x3E)
DC_ADDRESS(0x0bc2b8, 0x46)
MAC_ADDRESS(0x0e6f60, 0x64)
OD_ADDRESS(0x558b40, 0x4c)
DC_LOC(11850, 9)
bool game::IsLastHuman(int gamePos) const
{
    for (int i = gamePos + 1; i < kNumPlayers; ++i) {
        if (IsHuman(i))
            return false;
    }
    return true;
}

VA(0x004cec90, 0x18)
DC_ADDRESS(0x0bc300, 0x20)
MAC_ADDRESS(0x0e6fc4, 0x30)
OD_ADDRESS(0x558ba0, 0x2b)
DC_LOC(11861, 6)
bool game::IsMultiplayer() const
{
    if (gbRemoteOn || iMPNetProtocol == MP_HOTSEAT)
        return true;
    return false;
}

DC_ADDRESS(0x0bc320, 0x64)
MAC_ADDRESS(0x0e6ff4, 0x60)
DC_LOC(11869, 11)
int game::GetLastHuman() const
{
    for (int i = kNumPlayers - 1; i >= 0; --i) {
        if (player[i].IsHuman())
            return i;
    }
    return 0;
}

VA(0x004cecb0, 0x81)
MAC_ADDRESS(0x0e7054, 0xc4)
OD_ADDRESS(0x558c50, 0xb2)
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

VA(0x004ced40, 0x1D0)
MAC_ADDRESS(0x0e7118, 0x3c)  // sole caller 0x5013b0 + game+0x4e7bc vector layout
OD_ADDRESS(0x558d30, 0x3b)
void game::recordMonsterIdentifier(int identifier, type_point point)
{
    MonsterIdentifier record;
    record.m_identifier = identifier;
    record.m_point = point;
    m_monsterIdentifiers.push_back(record);
}

// Quest-monster setup resolves the most recently recorded object with this
// identifier; absent objects use the packed all-minus-one point sentinel.
VA(0x004cef10, 0x68)
MAC_ADDRESS(0x0e7154, 0x78)  // sole semantic caller 0x56ef20 + reverse 8-byte walk
OD_ADDRESS(0x558db0, 0x88)
type_point game::getMonsterLocationByIdentifier(int identifier)
{
    for (unsigned int i = m_monsterIdentifiers.size(); i-- != 0;) {
        if (m_monsterIdentifiers[i].m_identifier == identifier)
            return m_monsterIdentifiers[i].m_point;
    }

    return type_point(-1, -1, -1);
}

VA_COMPGEN(0x004bdf80, 0x1B1, IMPLICIT_DTOR, SavedGameHeader)
MAC_COMPGEN_ADDRESS(0x0d23c8, 0x140, IMPLICIT_DTOR, SavedGameHeader)

// Sign's one-string destructor is emitted out of line and is the callee used
// by the vector helpers below.
VA_COMPGEN(0x004b9230, 0x3E, IMPLICIT_DTOR, Sign)
MAC_COMPGEN_ADDRESS(0x0e8408, 0x58, IMPLICIT_DTOR, Sign)

VA_COMPGEN(0x004c4df0, 0x3E, PAIR_CONST_INT_DTOR, type_map_hero_info)

VA_COMPGEN(0x004caa40, 0x26, IMPLICIT_DTOR, TPickRandomTownName)
MAC_COMPGEN_ADDRESS(0x0f0ef8, 0x74, IMPLICIT_DTOR, TPickRandomTownName)

VA_COMPGEN(0x004cbcf0, 0x4B, IMPLICIT_DTOR, CGameTransferDlg)
MAC_COMPGEN_ADDRESS(0x0e3134, 0x7c, IMPLICIT_DTOR, CGameTransferDlg)

VA_COMPGEN(0x004c3090, 0x162, CLASS_NONCOPY_CTOR, logic_error)

VA_COMPGEN(0x004cef80, 0x12, BITSET_SUBSCRIPT, Bitset145)

VA_COMPGEN(0x004cf010, 0x2E, BITSET_COUNT, Bitset145)

VA_COMPGEN(0x004cf9a0, 0x63, BITSET_SET, Bitset144)

VA_COMPGEN(0x004cf0b0, 0x3B, VECTOR_DTOR, TownExtra)
MAC_COMPGEN_ADDRESS(0x0e92b0, 0x64, VECTOR_DTOR, TownExtra)

VA_COMPGEN(0x004cf0f0, 0x2D6, VECTOR_RESIZE, TBlackMarket)

VA_COMPGEN(0x004cf3d0, 0x3B, VECTOR_DTOR, town)
MAC_COMPGEN_ADDRESS(0x0e93b4, 0x64, VECTOR_DTOR, town)

VA_COMPGEN(0x004cf410, 0x2A1, VECTOR_RESIZE, town)

VA_COMPGEN(0x004cf6c0, 0x23, VECTOR_SIZE, town)

VA_COMPGEN(0x004cf6f0, 0x38, VECTOR_DTOR, Sign)
MAC_COMPGEN_ADDRESS(0x0e9418, 0x64, VECTOR_DTOR, Sign)

VA_COMPGEN(0x004cf730, 0x13, VECTOR_SIZE, mine)

VA_COMPGEN(0x004cf750, 0x21, VECTOR_SIZE, boat)

VA_COMPGEN(0x004cf780, 0x38, VECTOR_DTOR, type_creature_bank)
MAC_COMPGEN_ADDRESS(0x0e9670, 0x64, VECTOR_DTOR, type_creature_bank)

VA_COMPGEN(0x004cf7c0, 0x38, VECTOR_DTOR, TRumour)
MAC_COMPGEN_ADDRESS(0x0e96d4, 0x64, VECTOR_DTOR, TRumour)

VA_COMPGEN(0x004cf800, 0x67, BITSET_REFERENCE_ASSIGN, Bitset5)

// Retail's only caller is RandomizeEvents' witch-hut arm (call at
// 0x4c2083). This build expands that constructor there (and calls _Tidy),
// so no body is emitted and the row stays unpaired until RandomizeEvents'
// inline budget is recovered (see the notes beside it).
VA_COMPGEN(0x004cf870, 0x53, BITSET_CTOR, Bitset28)

VA_COMPGEN(0x004cf8d0, 0x1C, BITSET_COUNT, Bitset28)

VA_COMPGEN(0x004cf8f0, 0x67, BITSET_REFERENCE_ASSIGN, Bitset28)

// SCampaign::operator= reaches this capacity through vector<vector<hero>>.
VA_COMPGEN(0x004cfa40, 0x13, VECTOR_CAPACITY, hero_vector)

VA_COMPGEN(0x004cfa60, 0x63, BITSET_SET, Bitset145)

VA_COMPGEN(0x004cfad0, 0x37, BITSET_TEST, Bitset145)

// readMapPlayerSlot's expanded resize reaches this three-argument insert.
VA_COMPGEN(0x004cfb10, 0x31C, VECTOR_INSERT, type_map_hero_identity)

VA_COMPGEN(0x004cfef0, 0x34, BITSET_TEST, Bitset8)

VA_COMPGEN(0x004d0070, 0x63, BITSET_SET, Bitset156)

VA_COMPGEN(0x004d00e0, 0x2FC, VECTOR_INSERT, TBlackMarket)

VA_COMPGEN(0x004d03e0, 0x44, VECTOR_ERASE, TBlackMarket)

VA_COMPGEN(0x004d0430, 0x31C, VECTOR_INSERT, town)

VA_COMPGEN(0x004d0750, 0x6D, VECTOR_ERASE, town)

VA_COMPGEN(0x004d07c0, 0x26, VECTOR_DESTROY, town)

VA_COMPGEN(0x004d07f0, 0x31C, VECTOR_INSERT, Sign)

VA_COMPGEN(0x004d0b10, 0x8F, VECTOR_ERASE, Sign)

VA_COMPGEN(0x004d0ba0, 0x26B, VECTOR_INSERT, mine)

VA_COMPGEN(0x004d0e10, 0x44, VECTOR_ERASE, mine)

VA_COMPGEN(0x004d0e60, 0x20A, VECTOR_INSERT, boat)

VA_COMPGEN(0x004d1070, 0x2E4, VECTOR_INSERT, boat)

VA_COMPGEN(0x004d1360, 0x44, VECTOR_ERASE, boat)

VA_COMPGEN(0x004d13b0, 0x23, VECTOR_DESTROY, type_creature_bank)

VA_COMPGEN(0x004d13e0, 0x300, VECTOR_INSERT, TRumour)

VA_COMPGEN(0x004d16e0, 0x7F, VECTOR_ERASE, TRumour)

VA_COMPGEN(0x004d1760, 0x23, VECTOR_DESTROY, TRumour)

VA_COMPGEN(0x004d17b0, 0x11, BITSET_FLIP, Bitset28)

VA_COMPGEN(0x004d17d0, 0x34, BITSET_TEST, Bitset28)

VA_COMPGEN(0x004d1810, 0x15, BITSET_ANY, Bitset28)

VA_COMPGEN(0x004d1920, 0x359, VECTOR_INSERT, CObjectType)

VA_COMPGEN(0x004d1c80, 0xCB, BITSET_XRAN, Bitset70)

VA_COMPGEN(0x004d2090, 0xCB, BITSET_XRAN, Bitset156)

VA_COMPGEN(0x004d2160, 0x31, VECTOR_UFILL, TBlackMarket)

VA_COMPGEN(0x0054d920, 0x3B, VECTOR_UCOPY, TBlackMarket)

VA_COMPGEN(0x004d21a0, 0x3E, VECTOR_UCOPY, town)

VA_COMPGEN(0x004d21e0, 0x2C, VECTOR_UFILL, town)

VA_COMPGEN(0x004d2210, 0x3B, VECTOR_UCOPY, boat)

VA_COMPGEN(0x004d2250, 0x31, VECTOR_UFILL, boat)

VA_COMPGEN(0x004d2290, 0x372, VECTOR_INSERT, type_creature_bank)

VA_COMPGEN(0x004d2610, 0xCB, BITSET_XRAN, Bitset5)

VA_COMPGEN(0x004d26e0, 0xCB, BITSET_XRAN, Bitset28)

VA_COMPGEN(0x004d3630, 0x250, STD_CONSTRUCT, town)

VA_COMPGEN(0x004d3880, 0x16F, STD_CONSTRUCT, Sign)

VA_COMPGEN(0x004d39f0, 0x14, STD_CONSTRUCT, boat)

VA_COMPGEN(0x004d3a10, 0x15B, STD_CONSTRUCT, TRumour)

VA_COMPGEN(0x004d3b70, 0x1BA, STD_CONSTRUCT, CObjectType)

VA_COMPGEN(0x004d3d30, 0xBF, STD_CONSTRUCT, type_creature_bank)

VA_COMPGEN(0x004d3df0, 0x2C2, IMPLICIT_COPY_ASSIGN, town)

VA_COMPGEN(0x004d40c0, 0x19B, IMPLICIT_COPY_ASSIGN, CObjectType)

VA_COMPGEN(0x004d4260, 0x1E3, IMPLICIT_COPY_ASSIGN, type_creature_bank)

VA_COMPGEN(0x004d4450, 0x3E, IMPLICIT_DTOR, TownExtra)
MAC_COMPGEN_ADDRESS(0x124a2c, 0x58, IMPLICIT_DTOR, TownExtra)

VA_COMPGEN(0x004d4490, 0x67, BITSET_REFERENCE_ASSIGN, Bitset8)

VA_COMPGEN(0x004d4500, 0x2CF, VECTOR_RESIZE, generator)

VA_COMPGEN(0x004d47d0, 0x23, VECTOR_SIZE, generator)

VA_COMPGEN(0x004d4800, 0x25E, VECTOR_RESIZE, type_university)

VA_COMPGEN(0x004d4a60, 0x40, VECTOR_UFILL, type_university)

VA_COMPGEN(0x004d4aa0, 0x1F1, VECTOR_RESIZE, type_point)

// NewSMapHeader::Read materializes the eight-player availability setter and
// the default mask initializer.
VA_COMPGEN(0x004d4cc0, 0x60, BITSET_SET, Bitset8)

VA_COMPGEN(0x004d4d20, 0xBF, VECTOR_ERASE, type_creature_bank)

VA_COMPGEN(0x004d4de0, 0x63, BITSET_SET, Bitset128)

VA_COMPGEN(0x004d4e50, 0x37, BITSET_TEST, Bitset128)

VA_COMPGEN(0x004d4e90, 0x1A, BITSET_TIDY, Bitset128)

VA_COMPGEN(0x004d4eb0, 0xCB, BITSET_XRAN, Bitset12)

VA_COMPGEN(0x004d4f80, 0x3B, VECTOR_UCOPY, generator)

VA_COMPGEN(0x004d4fc0, 0x31, VECTOR_UFILL, generator)

VA_COMPGEN(0x004d5000, 0xCB, BITSET_XRAN, Bitset128)

// Mac retains the three contiguous-element load_vector specializations.
// game::Load calls the point body four times, then the long and university
// bodies once each; Windows expands these calls in its caller.
#ifdef __MWERKS__
template
MAC_ADDRESS(0x0e7688, 0x9c)
bool load_vector(TAbstractFile* infile, std::vector<type_point>& destVector);

template
MAC_ADDRESS(0x0e7724, 0xa0)
bool load_vector(TAbstractFile* infile, std::vector<long>& destVector);

template
MAC_ADDRESS(0x0e77c4, 0x9c)
bool load_vector(TAbstractFile* infile,
                std::vector<type_university>& destVector);

// This body calls generator::load at 0xca1a4 for every element.
template
MAC_ADDRESS(0x0e7a34, 0xbc)
bool load_object_vector(TAbstractFile* infile,
                      std::vector<generator>& destVector);
#endif

// Retained instantiation of the canonical load_object_vector template above.
template
VA(0x004d2870, 0x24D)
MAC_ADDRESS(0x0e7af0, 0xbc)
OD_ADDRESS(0x5626a0, 0xd6)
bool load_object_vector(TAbstractFile* infile,
                      std::vector<type_creature_bank>& destVector);

// The retained template instances share the active definitions above.
#ifdef __MWERKS__
template
MAC_ADDRESS(0x0e7494, 0xbc)  // game::Save generatorPool; elements call generator::save
bool save_object_vector(TAbstractFile* outfile, std::vector<generator>& srcVector);
#endif

template
VA(0x004d2ac0, 0x60)
MAC_ADDRESS(0x0e7550, 0x9c)  // point instance; retail folds long here
bool save_vector(TAbstractFile* outfile, std::vector<type_point>& srcVector);

#ifdef __MWERKS__
template
MAC_ADDRESS(0x0e75ec, 0x9c)  // type_creature_bank artifact tail
bool load_vector(TAbstractFile* infile, std::vector<TArtifact>& destVector);

template
MAC_ADDRESS(0x0e7860, 0x9c)  // type_creature_bank artifact tail
bool save_vector(TAbstractFile* outfile, std::vector<TArtifact>& srcVector);

// Mac keeps the long-vector writer separate at game::Save 0xd439c;
// retail folds it into the point-vector body above.
template
MAC_ADDRESS(0x0e78fc, 0x9c)
bool save_vector(TAbstractFile* outfile, std::vector<long>& srcVector);
#endif

template
VA(0x004d2b20, 0x60)
MAC_ADDRESS(0x0e7998, 0x9c)  // university stride and sole Save call
OD_ADDRESS(0x562a20, 0x65)
bool save_vector(TAbstractFile* outfile, std::vector<type_university>& srcVector);

template
VA(0x004d2b80, 0x102)
MAC_ADDRESS(0x0e7bac, 0xbc)
bool save_object_vector(TAbstractFile* outfile,
                      std::vector<type_creature_bank>& srcVector);

VA_COMPGEN(0x004cff30, 0x17, BITSET_TIDY, Bitset8)

VA_COMPGEN(0x004d1790, 0x15, BITSET_TIDY, Bitset5)

VA_COMPGEN(0x004d1830, 0x17, BITSET_TIDY, Bitset28)

VA_COMPGEN(0x004cf040, 0x6A, BITSET_REFERENCE_ASSIGN, Bitset156)

VA_COMPGEN(0x004cfe30, 0x8F, VECTOR_ERASE, type_map_hero_identity)

VA_COMPGEN(0x004cfec0, 0x23, VECTOR_DESTROY, type_map_hero_identity)

VA_COMPGEN(0x004d2050, 0x32, TREE_MIN, type_map_hero_info)

VA_COMPGEN(0x004cff50, 0x115, TREE_INSERT, type_map_hero_info)

VA_COMPGEN(0x004d1d50, 0x2F9, TREE_NODE_INSERT, type_map_hero_info)

VA_COMPGEN(0x004d27b0, 0xB3, TREE_CONST_ITERATOR_DEC, type_map_hero_info)

// COMDAT pairing: std::copy<type_map_hero_identity>.
VA_COMPGEN(0x004d2e50, 0x18C, STD_COPY, type_map_hero_identity)

// COMDAT pairing: std::copy_backward<town>.
VA_COMPGEN(0x004d32e0, 0x344, STD_COPY_BACKWARD, town)

// COMDAT pairing: std::fill<town>.
VA_COMPGEN(0x004d2fe0, 0x2FC, STD_FILL, town)

VA_COMPGEN(0x0045c200, 0x53E, TREE_ERASE_ITERATOR, type_map_hero_info)

// COMDAT pairing: bitset<129>::_Xran.
VA_COMPGEN(0x0048edf0, 0xCB, BITSET_XRAN, Bitset129)

// COMDAT pairing: vector<vector<hero>>::operator=.
VA_COMPGEN(0x0045f5e0, 0x1CD, VECTOR_COPY_ASSIGN, hero_vector)

VA_COMPGEN(0x0048e9f0, 0x6A, BITSET_REFERENCE_ASSIGN, Bitset144)

VA_COMPGEN(0x0048ea60, 0x6A, BITSET_REFERENCE_ASSIGN, Bitset145)

// COMDAT pairing: vector<vector<hero>>::~vector.
VA_COMPGEN(0x0045f560, 0x7A, VECTOR_DTOR, hero_vector)

// COMDAT pairing: std::_Construct<vector<hero>>.
VA_COMPGEN(0x0045fce0, 0xD1, STD_CONSTRUCT, hero_vector)

// COMDAT pairing: std::_Construct<vector<type_artifact>>.
VA_COMPGEN(0x0045fdc0, 0x9C, STD_CONSTRUCT, type_artifact_vector)

// COMDAT pairing: vector<vector<type_artifact>>::~vector and its ::_Destroy.
VA_COMPGEN(0x0045f7b0, 0x59, VECTOR_DTOR, type_artifact_vector)

VA_COMPGEN(0x0048caa0, 0x38, VECTOR_DESTROY, type_artifact_vector)

// COMDAT pairing: vector<vector<type_artifact>>::operator=.
VA_COMPGEN(0x0045f810, 0x1CD, VECTOR_COPY_ASSIGN, type_artifact_vector)

// COMDAT pairing: vector<type_university>::_Ucopy.
VA_COMPGEN(0x00434c70, 0x49, VECTOR_UCOPY, type_university)

// vector<hero>::~vector.
VA_COMPGEN(0x0045fc50, 0x3B, VECTOR_DTOR, hero)

// hero declares no destructor, so this is the implicit teardown its own
// vector<hero>::~vector and scalar-deleting dtor call.
VA_COMPGEN(0x0045fc90, 0x4A, IMPLICIT_DTOR, hero)
MAC_COMPGEN_ADDRESS(0x09d060, 0x58, IMPLICIT_DTOR, hero)

VA_COMPGEN(0x0045fe60, 0x53, SCALAR_DELETING_DTOR, vector)

VA_COMPGEN(0x0045fec0, 0x3A, SCALAR_DELETING_DTOR, vector)

// hero's scalar deleting destructor.
VA_COMPGEN(0x0045ff00, 0x21, SCALAR_DELETING_DTOR, hero)

// COMDAT pairing: _Tree<int, pair<const int, type_map_hero_info>>::_Erase.
VA_COMPGEN(0x0045c8b0, 0xAD, TREE_ERASE, type_map_hero_info)

VA_COMPGEN(0x0048d480, 0x28, BITSET_TIDY, Bitset145)

VA_COMPGEN(0x0048c0b0, 0x28, BITSET_TIDY, Bitset144)
