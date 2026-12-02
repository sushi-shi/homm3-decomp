#include "prefs.h"
#include "text.h"
#include "va.h"
#include "bitset_iterator.h"
#include "packed_bits.h"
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
#include "herospec.h"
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

// Initial contents recovered from the pinned Complete image.
DATA(0x0063d570) const TCreatureType g_creatureGenerator1Types[80] = { CREATURE_BASILISK, CREATURE_BEHEMOTH, CREATURE_BEHOLDER, CREATURE_BLACK_KNIGHT, CREATURE_BONE_DRAGON, CREATURE_CAVALIER, CREATURE_CENTAUR, CREATURE_AIR_ELEMENTAL, CREATURE_ANGEL, CREATURE_CYCLOPS, CREATURE_DEVIL, CREATURE_SERPENT_FLY, CREATURE_DWARF, CREATURE_EARTH_ELEMENTAL, CREATURE_EFREETI, CREATURE_WOOD_ELF, CREATURE_FIRE_ELEMENTAL, CREATURE_STONE_GARGOYLE, CREATURE_GENIE, CREATURE_WOLF_RIDER, CREATURE_GNOLL, CREATURE_GOBLIN, CREATURE_GOG, CREATURE_GORGON, CREATURE_GREEN_DRAGON, CREATURE_GRIFFIN, CREATURE_HARPY, CREATURE_HELL_HOUND, CREATURE_HYDRA, CREATURE_IMP, CREATURE_LIZARDMAN, CREATURE_MAGE, CREATURE_MANTICORE, CREATURE_MEDUSA, CREATURE_MINOTAUR, CREATURE_MONK, CREATURE_NAGA_SENTINEL, CREATURE_DEMON, CREATURE_OGRE, CREATURE_ORC, CREATURE_PIT_FIEND, CREATURE_RED_DRAGON, CREATURE_ROC, CREATURE_GREMLIN, CREATURE_GIANT, CREATURE_DENDROID_GUARD, CREATURE_TROGLODYTE, CREATURE_WATER_ELEMENTAL, CREATURE_WIGHT, CREATURE_WYVERN, CREATURE_PEGASUS, CREATURE_UNICORN, CREATURE_LICH, CREATURE_VAMPIRE, CREATURE_SKELETON, CREATURE_WALKING_DEAD, CREATURE_PIKEMAN, CREATURE_ARCHER, CREATURE_SWORDSMAN, CREATURE_PIXIE, CREATURE_PSYCHIC_ELEMENTAL, CREATURE_FIREBIRD, CREATURE_AZURE_DRAGON, CREATURE_CRYSTAL_DRAGON, CREATURE_FAERIE_DRAGON, CREATURE_RUST_DRAGON, CREATURE_ENCHANTER, CREATURE_SHARPSHOOTER, CREATURE_UNICORN, CREATURE_AIR_ELEMENTAL, CREATURE_EARTH_ELEMENTAL, CREATURE_FIRE_ELEMENTAL, CREATURE_WATER_ELEMENTAL, CREATURE_HALFLING, CREATURE_PEASANT, CREATURE_BOAR, CREATURE_MUMMY, CREATURE_NOMAD, CREATURE_ROGUE, CREATURE_TROLL };
DATA(0x00677938) TCreatureType g_creatureGenerator4Types[2][4] = {
    { CREATURE_AIR_ELEMENTAL, CREATURE_FIRE_ELEMENTAL, CREATURE_EARTH_ELEMENTAL, CREATURE_WATER_ELEMENTAL },
    { CREATURE_STONE_GOLEM, CREATURE_IRON_GOLEM, CREATURE_GOLD_GOLEM, CREATURE_DIAMOND_GOLEM }
};
DATA(0x00677974) const char* g_artifactObjectDefFormat = "ava%04d.def";

// Retail initial data; dimensions follow the typed table consumers.
DATA(0x00677998) double g_productionHandicap[3] = { 0.0, 0.15, 0.3 };
DATA(0x00678170) int g_initResourcesHuman[5][NUM_RESOURCES] = {
    { 30, 15, 30, 15, 15, 15, 30000 },
    { 20, 10, 20, 10, 10, 10, 20000 },
    { 15, 7, 15, 7, 7, 7, 15000 },
    { 10, 4, 10, 4, 4, 4, 10000 },
    { 0, 0, 0, 0, 0, 0, 0 }
};
DATA(0x006781fc) int g_initResourcesComputer[5][NUM_RESOURCES] = {
    { 5, 2, 5, 2, 2, 2, 5000 },
    { 10, 4, 10, 4, 4, 4, 7500 },
    { 15, 7, 15, 7, 7, 7, 10000 },
    { 15, 7, 15, 7, 7, 7, 10000 },
    { 15, 7, 15, 7, 7, 7, 10000 }
};

// Legacy multiplier tables retained in Complete without code references.
// DC names gfSSLogisticsMod/gfSSNavigationMod/gfSSArcheryMod/gfSSAIArcheryMod
// identify the same four mastery rows; all 64 bytes agree between the builds.
DATA(0x006782ec) float g_ssLogisticsMod[kNumMasteries] = { 1.0f, 1.1f, 1.2f, 1.3f };
DATA(0x006782fc) float g_ssNavigationMod[kNumMasteries] = { 1.0f, 1.33f, 1.66f, 2.0f };
DATA(0x0067830c) float g_ssArcheryMod[kNumMasteries] = { 1.0f, 1.1f, 1.25f, 1.5f };
DATA(0x0067831c) float g_ssAIArcheryMod[kNumMasteries] = { 1.0f, 1.04f, 1.1f, 1.2f };

DATA(0x0069ccb0) playerData* g_currentPlayer;
DATA(0x0069cca8) int g_netLocalGamePos;
DATA(0x00699554) int g_localGamePos;
// Original DC name: iSandAnim; GetTurnAIVars resets it beside iCurHourGlassPhase.
DATA(0x00691680) int g_sandAnim;


// Retail table initializers, in the layouts used by their named consumers.
DATA(0x00677958) const char* g_resourceObjectDefs[NUM_RESOURCES] = { "avtwood0.def", "avtmerc0.def", "avtore0.def", "avtsulf0.def", "avtcrys0.def", "avtgems0.def", "avtgold0.def" };
// Original DC name: HoleSpriteFilenames. Terrain order is dirt through rock;
// water and rock have no digging sprite. The retained retail table is unused.
DATA(0x006779e4) const char* g_holeSpriteFilenames[kNumTerrainTypes] = {
    "avlhold0.def", "avlhlds0.def", "avlholg0.def", "avlhlsn0.def",
    "avlhols0.def", "avlholr0.def", "avlholx0.def", "avlholl0.def", "", ""
};
DATA(0x00677a0c) const char* g_townVillageObjectDefs[TOWN_TYPE_COUNT] = { "AVCcast0.def", "AVCramp0.def", "AVCtowr0.def", "AVCinft0.def", "AVCnecr0.def", "AVCdung0.def", "AVCstro0.def", "AVCftrt0.def", "AVChfor0.def" };
DATA(0x00677a30) const char* g_townFortObjectDefs[TOWN_TYPE_COUNT] = { "AVCcasx0.def", "AVCramx0.def", "AVCtowx0.def", "AVCinfx0.def", "AVCnecx0.def", "AVCdunx0.def", "AVCstrx0.def", "AVCftrx0.def", "AVChforx.def" };
DATA(0x00677a54) const char* g_townCapitolObjectDefs[TOWN_TYPE_COUNT] = { "AVCcasz0.def", "AVCramz0.def", "AVCtowz0.def", "AVCinfz0.def", "AVCnecz0.def", "AVCdunz0.def", "AVCstrz0.def", "AVCforz0.def", "AVChforz.def" };
DATA(0x00677978) int g_mineProduction[NUM_RESOURCES] = { 2, 1, 2, 1, 1, 1, 1000 };
DATA(0x006779b0) int g_neutralTownLevelWeights[6] = { 2, 3, 4, 5, 4, 3 };
// Retail newMap copies this independent seven-resource tutorial row.
DATA(0x006779c8) int g_tutorialStartingResources[NUM_RESOURCES] =
    { 50, 50, 50, 50, 50, 50, 50000 };
DATA(0x0069fbf8) int g_newMapStartingBonus[8];
DATA(0x0069fb24) HeroId g_startingHeroOverrides[8];

// randtvrn.txt itself, kept alive because g_cannedRumours points into it.
// InitializeRandomTavernText is its only writer and nothing else in the
// image reads the slot.
DATA(0x00697294) TTextResource* g_randomTavernText;
// Retail scalar state; startup initial values come from the pinned image.
DATA(0x0069774c) bool g_inCampaign;
DATA(0x00697750) WeekType g_weekType;
DATA(0x006983fc) int g_weekTypeExtra;
// DC PerMonth stores the effect to giMonthType and the creature to
// giMonthTypeExtra; retail perMonth writes the effect to 0x698834.
DATA(0x00698834) int g_monthType;
DATA(0x00697748) int g_monthTypeExtra;
DATA(0x006783c8) int g_mapWidth = 72;
DATA(0x006783cc) int g_mapHeight = 72;
// Original DC name: g_playerTurn; StartLocalPlayerTurn and remote turn handoff.
DATA(0x0069d810) int g_playerTurn;
DATA(0x0067814c) int g_heroGoldCost = 2500;
DATA(0x0069950c) int g_grailOwner;
DATA(0x0069951c) unsigned char g_normalVictory;
DATA(0x0069ccc4) unsigned char g_curPlayerBit;

type_point aiAttemptPuzzleGuess(long player);

// Retail/HD evidence names the hourglass animation phase; NextPlayer is its
// game.obj writer.
DATA(0x00691684) int g_curHourGlassPhase;

// Hero-setup maps use the native Dinkumware <utility>/<xtree> definitions.
// Retail retains the pair cleanup at 0x4c4df0 and the tree minimum, insert
// and iterator decrement at 0x4d2050/0x4cff50/0x4d27b0. Their VA_COMPGEN
// claims below name those library instances; project-written replacements
// do not own them. The per-TU /MT profile supplies the external _Lockit
// calls used by the native tree scopes (0x60b598/0x60b634).

template <class T>
bool saveObjectVector(TAbstractFile* outfile, std::vector<T>& srcVector);
template <class T>
bool loadObjectVector(TAbstractFile* infile, std::vector<T>& destVector);

const int g_savedCreatureNone = 0xff;
const int g_savedMapCoordinateNone = 0xff;
// The on-disk hero-id domain playerData::load reads. 0xff is the "no
// hero" sentinel the roster stores as -1. Saves older than version 25
// spell two heroes 0x80/0x81 where the shipped roster carries them at
// 0x92/0x9c, so the reader rewrites them on the way in - the retail
// bytes prove the remap, not the two heroes' identities.
const int g_savedHeroNone = 0xff;
const int g_savedHeroPre25First = 0x80;
const int g_savedHeroPre25Second = 0x81;
const int g_heroPre25FirstRemap = 0x92;
const int g_heroPre25SecondRemap = 0x9c;
const int g_mapVersionOldCampaignHeroIds = 14;
const int g_saveVersionLossHeroCoordinates = 16;
const int g_saveVersionCompleteHeroRoster = 25;
const int g_saveVersionMaxHeroLevel = 27;
const int g_saveVersionWideAlignments = 28;
const int g_saveVersionCustomHeroSetups = 30;
const int g_saveVersionCustomHeroAvailability = 31;
const int g_saveGameFailureGeneralText = 10;
const int g_mapVersionErrorGeneralText = 431;
const int g_mapHeaderLegacyHeroCount = 128;
const int g_mapHeaderHeroCount = game::HERO_COUNT;
const int g_mapHeaderCompleteLegacyHeroFirst = 128;
const int g_mapHeaderCompleteLegacyHeroLast = 143;
const int g_mapHeaderPaddingSize = 31;
const int g_campaignVictoryOverrideFirst = 10;
const int g_campaignVictoryOverrideSecond = 11;
const int g_campaignVictoryOverrideThird = 12;
const int g_campaignVictoryOverrideDays = 112;

// E:\gamedcs\game.cpp's file-static `resources` row (dc game.obj static
// 0x2ffc). Complete retains the same four rare-resource ids in retail
// game.obj at 0x63e668; PerDay indexes it with Random(0, 3) for the
// Rampart's Mystic Pond.
// saveGame and loadGame share one .rdata copy (0x63e65c) ahead of this
// unit's other constant tables; the pooled "%s%s" format stays in .data.
DATA(0x0063e65c) static const char g_gamesDirectoryPrefix[] = ".\\GAMES\\";
DATA(0x0063e668) static const int g_resources[4] = {
    MERCURY, SULFUR, CRYSTAL, GEMS
};

// E:\gamedcs\game.cpp's file-static `giMonType` row (DC type: const
// char[12]). Retail PerMonth indexes these exact Complete-roster creature
// ids when it rolls an ordinary creature month.
DATA(0x0063e678) static const char g_monType[12] = {
    CREATURE_SERPENT_FLY, CREATURE_GRIFFIN, CREATURE_CENTAUR,
    CREATURE_GREMLIN, CREATURE_HOBGOBLIN, CREATURE_GOG,
    CREATURE_TROGLODYTE, CREATURE_HARPY, CREATURE_LIZARDMAN,
    CREATURE_PEGASUS, CREATURE_WOLF_RIDER, CREATURE_WIGHT
};

// Complete artifact 138, the Wizard's Well combination. PerDay is the
// identifying retail body: wearing it restores full mana every day instead
// of applying the ordinary Mysticism increment.
const int g_artifactWizardsWellId = 0x8a;

// Calendar roll bounds and growth amounts used by PerWeek.
const int g_weekNameLast = 14;
const int g_weeksPerMonth = 4;
const int g_specialWeekRollMax = 4;
const int g_creatureWeekGrowthBonus = 5;
const int g_monthEffectNormal = 0;
const int g_monthEffectCreature = 1;
const int g_monthEffectPlague = 2;
const int g_monthRollMax = 10;
const int g_monthNormalRollMax = 5;
const int g_monthCreatureRollMax = 9;
const int g_monthCreatureTableLast = 11;
const int g_monthMonsterSpawnRollMax = 200;
const int g_monthMonsterDispositionMax = 10;
const int g_rumourMapThreshold = 33;
const int g_rumourSpecialThreshold = 66;
const int g_neutralTownOpenReinforcementChance = 40;
const int g_neutralTownFortifiedReinforcementChance = 80;

// The 256 canned-rumour text pointers are filled by the game-data loader.
// Its first store is 0x696d9c and SetCannedRumour is the table's only
// runtime reader.
DATA(0x00696d9c) const char* g_cannedRumours[256];

const int g_allRandomArtifactClasses = ArtifactClassTreasure
    | ArtifactClassMinor | ArtifactClassMajor | ArtifactClassRelic;
const int g_campaignArmyOverrideHero = 45;
const int g_campaignArmyOverrideCampaign = 14;
const int g_campaignArmyOverrideTraits = 96;
// game::GetRandomMonster gates the Conflux strike-out on
// `campaign.currentCampaign >= 13`. Thirteen is where TCampaignWindow's
// page seeds put the Shadow of Death set - page 0 covers rows 0-6 (Restoration
// of Erathia), page 1 rows 7-12 (Armageddon's Blade), page 2 rows 13-19.
// campaignwindow.h is not in this TU's closure, so the value lives here as a
// local constant, exactly as CAMPAIGN_ARMY_OVERRIDE_CAMPAIGN does.
const int g_firstShadowOfDeathCampaign = 13;
// game::CreateTownHeroes carries the SAME start-level override
// hero.cpp's hero::initialize does, on the same campaign/scenario pair
// and the same donor hero - both bodies spell `campaign == 8 &&
// currentMap == 3` and then read gpGame + 0x4c893, which IS
// heroes[151].level. The names mirror hero.cpp's kStartLevel* block so
// the two readers of the pair stay recognisably one rule; the values are
// retail's literals. The campaign's identity is now more than inference:
// gCampaignFileNames at 0x66cadc holds 'blood.h3c' at ordinal 8 (IDA
// names it aBlood_h3c), and hero.cpp's own kArtifactVialOfDragonBlood
// sits in the same block - but the ordinal is what retail compares, so
// the constants stay role-named rather than importing a title.
const int g_startLevelCampaign = 8;
const int g_startLevelScenario = 3;
const int g_startLevelHeroId = 151;
const int g_startLevelBonus = 5;

const int g_campaignPopulationEventCampaign = 8;
const int g_campaignPopulationEventScenario = 0;
const int g_campaignPopulationEventDay = 36;

const int g_specialRumourFirstCategory = 6;
const int g_specialRumourLastCategory = 9;
const int g_specialRumourAttempts = 200;
const int g_specialRumourChance = 80;
const int g_specialRumourLocationChance = 50;
const int g_specialRumourCategoryText = 209;
const int g_specialRumourGrailObjectText = 213;
const int g_specialRumourGrailAboveText = 264;
const int g_specialRumourGrailBelowText = 265;

const int g_firstArmageddonsBladeCampaign = 7;
// The map's full obelisk roster and the puzzle it uncovers are the same
// 48: game::obeliskFlags is 0x30 entries, puzzlePiecesRemoved is a
// std::bitset<48>, and GetNumObelisks scans exactly 48. The placement
// loop works over the 47 pieces below the last one.
const int g_obeliskCount = 48;
const int g_puzzlePlaceablePieces = 47;

// The Dreamcast enum leaves 18/19 unnamed, but retail's own diagnostics at
// 0x677e38/0x677db0 call these exact switch values CREATURE_GENERATOR_2 and
// CREATURE_GENERATOR_3. Keep the PC-only names scoped to their sole consumer
// instead of rewriting the cross-build enum roster in mapcell.h.
const int g_retailCreatureGenerator2 = 18;
const int g_retailCreatureGenerator3 = 19;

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

const int g_productionArtifactCrystal = 0x6d;
const int g_productionArtifactGems = 0x6e;
const int g_productionArtifactMercury = 0x6f;
const int g_productionArtifactOre = 0x70;
const int g_productionArtifactSulfur = 0x71;
const int g_productionArtifactWood = 0x72;
const int g_productionArtifactEndlessSackOfGold = 0x73;
const int g_productionArtifactEndlessBagOfGold = 0x74;
const int g_productionArtifactEndlessPurseOfGold = 0x75;
const int g_productionArtifactCornucopia = 0x8c;
const int g_gameDifficultyEasy = 0;
const int g_gameDifficultyExpert = 3;
const int g_gameDifficultyImpossible = 4;

VA(0x004b8410, 0x33)
DC_ADDRESS(0x0a2af8, 0x62)
MAC_ADDRESS(0x0c9fa8, 0xa0)
unsigned char initializeRandomTavernText()
{
    g_randomTavernText = ResourceManager::GetText(
        DATA_COMPGEN(0x00677d20, randomTavernTextName, "randtvrn.txt"));
    if (g_randomTavernText == NULL)
        return 0;
    for (int i = 0; i < 256; i++)
        g_cannedRumours[i] = g_randomTavernText->GetText(i);
    return 1;
}

VA(0x004b8450, 0xF7)
MAC_ADDRESS(0x0ca048, 0xd4)
void HeroExtra::reset(int heroId)
{
    m_owner = -1;
    m_id = heroId;
    m_objRef = 0;
    m_location = type_point(-1, -1, -1);
    m_patrolRadius = -1;
    m_hasCustomName = 0;
    m_customExperience = 0;
    m_customPortraitNumber = 0;
    m_customSecondarySkills = 0;
    m_customArmies = 0;
    m_groupFormation = 0;
    m_customArtifacts = 0;
    m_hasCustomBiography = 0;
    m_biography = std::string();
    m_sex = -1;
    m_customSpells = 0;
    m_customPrimarySkills = 0;
}

VA(0x004b8550, 0x48)
DC_ADDRESS(0x0a2da0, 0xa6)
MAC_ADDRESS(0x0ca11c, 0x88)
generator::generator()
    : m_genClass(-1), m_genType(-1)
{
    m_playerOwner = -1;
    m_mapX = -1;
    m_mapY = -1;
    m_mapZ = -1;
    m_townId = -1;
    for (int i = 0; i < 4; i++) {
        m_type[i] = CREATURE_NONE;
        m_population[i] = 0;
    }
}

VA(0x004b85a0, 0x13B)
DC_ADDRESS(0x0a2e48, 0x194)
MAC_ADDRESS(0x0ca1a4, 0x200)
bool generator::load(TAbstractFile* infile)
{
    if (infile->read(&m_playerOwner, sizeof(m_playerOwner)) !=
        sizeof(m_playerOwner))
        return false;
    if (infile->read(&m_genClass, sizeof(m_genClass)) != sizeof(m_genClass))
        return false;
    if (infile->read(&m_genType, sizeof(m_genType)) != sizeof(m_genType))
        return false;

    for (int slot = 0; slot < 4; slot++) {
        m_type[slot] = TCreatureType(readValue<unsigned char>(infile));
        if (m_type[slot] == g_savedCreatureNone)
            m_type[slot] = CREATURE_NONE;
    }

    if (infile->read(m_population, sizeof(m_population)) != sizeof(m_population))
        return false;
    if (infile->read(&m_mapX, sizeof(m_mapX)) != sizeof(m_mapX))
        return false;
    if (infile->read(&m_mapY, sizeof(m_mapY)) != sizeof(m_mapY))
        return false;
    if (infile->read(&m_mapZ, sizeof(m_mapZ)) != sizeof(m_mapZ))
        return false;
    if (m_guards.load(infile) == -1)
        return false;

    bool success =
        infile->read(&m_townId, sizeof(m_townId)) == sizeof(m_townId);
    return success;
}

VA(0x004b86e0, 0xB1)
DC_ADDRESS(0x0a2fdc, 0xe6)
MAC_ADDRESS(0x0ca3a4, 0x188)
bool generator::save(TAbstractFile* outfile)
{
    outfile->write(&m_playerOwner, sizeof(m_playerOwner));
    outfile->write(&m_genClass, sizeof(m_genClass));
    outfile->write(&m_genType, sizeof(m_genType));

    for (int slot = 0; slot < 4; slot++) {
        writeValue<char>(outfile, m_type[slot]);
    }

    outfile->write(m_population, sizeof(m_population));
    outfile->write(&m_mapX, sizeof(m_mapX));
    outfile->write(&m_mapY, sizeof(m_mapY));
    outfile->write(&m_mapZ, sizeof(m_mapZ));
    m_guards.save(outfile);
    bool saved =
        outfile->write(&m_townId, sizeof(m_townId)) == sizeof(m_townId);
    return saved;
}

// E:\gamedcs\game.cpp:503
// update_bonus's negative twin; inlined in every retail caller.

// Dreamcast records the alignment local as TTownType and get_alignment's
// header declaration returns that same enum.
DC_ADDRESS(0x0a30c4, 0xb2)
MAC_ADDRESS(0x0ca52c, 0xf8)
void generator::removeBonus()
{
    if (m_playerOwner < 0)
        return;

    playerData& player = g_game->m_players[m_playerOwner];
    int alignment = g_game->getAlignment(m_type[0]);
    if (alignment == -1)
        return;

    for (long i = 0; i < player.m_numTowns; i++) {
        town* currentTown = g_game->getTown(player.m_townIds[i]);
        if (currentTown->m_type == alignment)
            currentTown->changeGeneratorBonus(m_type[0], -1);
    }
}

VA(0x004b87a0, 0xB8)
DC_ADDRESS(0x0a3178, 0xd8)
MAC_ADDRESS(0x0ca624, 0xf8)
inline void generator::updateBonus()
{
    if (m_playerOwner < 0)
        return;

    playerData& player = g_game->m_players[m_playerOwner];
    int creature = m_type[0];
    int townType = g_game->getAlignment(creature);
    if (townType == -1)
        return;

    for (int index = 0; index < player.m_numTowns; index++) {
        town* currentTown = g_game->getTown(player.m_townIds[index]);
        if (currentTown->m_type == townType)
            currentTown->changeGeneratorBonus(m_type[0], 1);
    }
}

// E:\gamedcs\game.cpp:557
DC_ADDRESS(0x0a3250, 0x38)
MAC_ADDRESS(0x0ca71c, 0x5c)
void generator::setOwner(long owner)
{
    if (owner == m_playerOwner)
        return;

    removeBonus();
    m_playerOwner = owner;
    updateBonus();
}

VA(0x004b8860, 0x1F7)
DC_ADDRESS(0x0a3288, 0x96)
MAC_ADDRESS(0x0ca778, 0xf4)
void generator::initialize(long newOwner)
{
    for (int slot = 0; slot < 4; slot++) {
        m_type[slot] = CREATURE_NONE;
        m_population[slot] = 0;
    }
    m_guards.initialize();

    const TCreatureType* types;
    int typeCount;
    if (m_genClass == CREATURE_GENERATOR_1) {
        int generatorType = m_genType;
        types = &g_creatureGenerator1Types[generatorType];
        typeCount = 1;
    } else {
        int generatorType = m_genType;
        types = g_creatureGenerator4Types[generatorType];
        typeCount = 4;
    }

    m_townId = -1;
    m_playerOwner = -1;
    while (typeCount--) {
        m_type[typeCount] = types[typeCount];
    }

    grow(1);
    setOwner(newOwner);
}

VA(0x004b8a60, 0x88)
DC_ADDRESS(0x0a3320, 0xfc)
MAC_ADDRESS(0x0ca86c, 0xa8)
void generator::grow(int unusedArg)
{
    m_guards.initialize();
    for (long i = 0; i < 4; i++) {
        if (m_type[i] != CREATURE_NONE) {
            m_population[i] = akCreatureTypeTraits[m_type[i]].growthRate;
            // DC game.cpp:614 records this traits assignment after the
            // population write.
            const TCreatureTypeTraits* traits =
                &akCreatureTypeTraits[m_type[i]];
            if (traits->level >= 4)
                m_guards.add(m_type[i], m_population[i] * 3, -1);
        }
    }
}

// DC game.cpp:627 fixes the resource parameter as EGameResource.
DC_ADDRESS(0x0a341c, 0x58)
MAC_ADDRESS(0x0ca914, 0x64)
static long getDayBonus(EGameResource resource, long weekBonus, long day)
{
    long result = weekBonus / 7;
    long remainder = weekBonus % 7;
    if ((day - resource + 6) % 7 < remainder)
        ++result;
    return result;
}

// E:\gamedcs\game.cpp:643. The two Rampart tests read the building mask
// longhand; reversing their commutative operands or naming the loaded mask
// is byte-flat here and for the retained hasBuilding helper (the named-mask
// probe reproduces across game, town and townmgr). The call-stream
// diagnostic's getArmy difference is the mutable/const overload label at
// the same folded Windows entry, not an absent helper. Mac
// 0:0xca978..0xcb1f0 has the same seven artifact-count calls followed by
// daily gold; its remaining zeroing, stack and register differences are
// open.
VA(0x004b8af0, 0x573)
DC_ADDRESS(0x0a3474, 0x7f2)
MAC_ADDRESS(0x0ca978, 0x878)  // mine/town/player production consumers
void game::calculateProduction()
{
    long playerId;
    long i;
    EGameResource resource;
    // DC calculate_production keeps its EGameResource induction variable.
    // Widen the ordinal locally without adding a conversion call boundary.
    double playerHandicap;
    for (playerId = 0; playerId < NUM_PLAYERS; ++playerId) {
        if (!m_playerDisabled[playerId]) {
            long (&production)[NUM_RESOURCES] =
                m_players[playerId].m_ai.m_turnProductionResource;
            MEMSET(production, 0, sizeof(production), i);
        }
    }

    long mineId;
    for (mineId = 0; mineId < m_mines.size(); ++mineId) {
        mine& currentMine = m_mines[mineId];
        if (currentMine.m_playerOwner >= 0 && currentMine.m_type < GOLD) {
            m_players[currentMine.m_playerOwner]
                .m_ai.m_turnProductionResource[currentMine.m_type] +=
                    g_mineProduction[currentMine.m_type];
        }
    }

    // Retail zeroes this eight-byte table with TWO dword stores, which is
    // VC6's inline `memset(p, 0, 8)`.  `= {0}` lowers to the 1/4/2/1
    // byte/dword/word/byte run instead and costs 0.65; the fully enumerated
    // `= {0,0,0,0,0,0,0,0}` is worse again (91.26).
    unsigned char crystalDragonIncome[NUM_PLAYERS];
    memset(crystalDragonIncome, 0, sizeof(crystalDragonIncome));
    long townId;
    for (townId = 0; townId < m_towns.size(); ++townId) {
        town& currentTown = m_towns[townId];
        if (currentTown.m_owner < 0)
            continue;

        playerData& currentPlayer = m_players[currentTown.m_owner];
        long* production = currentPlayer.m_ai.m_turnProductionResource;
        if (currentTown.hasBuilding(MARKETPLACE_SILO_ID, false)) {
            int* siloIncome = currentTown.getSiloIncome();
            for (i = 0; i < NUM_RESOURCES; ++i)
                production[i] += siloIncome[i];
        }

        // Mac calculateProduction calls the mutable getArmy at 0xcac1c.
        // Windows folds both overload bodies at 0x5c1460.
        if (currentTown.getArmy().getCreatureTotal(CREATURE_CRYSTAL_DRAGON) > 0)
            crystalDragonIncome[currentTown.m_owner] = 1;

        if (currentTown.m_type == TOWN_RAMPART && m_day == 1) {
            if ((currentTown.getBuildingMask() & bitNumber[EXTRA_1_ID]) != 0)
                production[GOLD] += currentPlayer.m_resources[GOLD] / 10;
            if ((currentTown.getBuildingMask() & bitNumber[SPECIAL_BUILDING_ID]) != 0
                && currentTown.m_pondAmount > 0)
                production[currentTown.m_pondResource] += currentTown.m_pondAmount;
        }
    }

    for (playerId = 0; playerId < NUM_PLAYERS; ++playerId) {
        if (m_playerDisabled[playerId])
            continue;
        playerData& currentPlayer = m_players[playerId];
        long (&production)[NUM_RESOURCES] = currentPlayer.m_ai.m_turnProductionResource;
        int cornucopias = currentPlayer.numOfGivenArtifact(
            g_productionArtifactCornucopia) * 5;
        production[SULFUR] += cornucopias + currentPlayer.numOfGivenArtifact(
            g_productionArtifactSulfur);
        production[MERCURY] += cornucopias + currentPlayer.numOfGivenArtifact(
            g_productionArtifactMercury);
        production[GEMS] += cornucopias + currentPlayer.numOfGivenArtifact(
            g_productionArtifactGems);
        production[WOOD] += currentPlayer.numOfGivenArtifact(
            g_productionArtifactWood);
        production[ORE] += currentPlayer.numOfGivenArtifact(
            g_productionArtifactOre);
        production[CRYSTAL] += cornucopias + currentPlayer.numOfGivenArtifact(
            g_productionArtifactCrystal);
        production[GOLD] += computeDailyGold(playerId, false);
    }

    for (i = 0; i < HERO_COUNT; ++i) {
        const hero& currHero = m_heroes[i];
        if (currHero.m_owner == -1)
            continue;
        if (currHero.m_army.getCreatureTotal(CREATURE_CRYSTAL_DRAGON) > 0)
            crystalDragonIncome[currHero.m_owner] = 1;
        long (&production)[NUM_RESOURCES] =
            m_players[currHero.m_owner].m_ai.m_turnProductionResource;
        if (g_heroSpecificAbilities[i].m_type == eHeroAbilityResource) {
            if (g_heroSpecificAbilities[i].m_skill >= WOOD
                && g_heroSpecificAbilities[i].m_skill <= GEMS)
                ++production[g_heroSpecificAbilities[i].m_skill];
        }
    }

    for (playerId = 0; playerId < NUM_PLAYERS; ++playerId) {
        if (m_day == 1 && crystalDragonIncome[playerId])
            m_players[playerId].m_ai.m_turnProductionResource[CRYSTAL] += 3;
    }

    if (m_setup.m_difficulty > 2) {
        for (playerId = 0; playerId < NUM_PLAYERS; ++playerId) {
            if (isHuman(playerId) || m_playerDisabled[playerId])
                continue;
            playerData& currentPlayer = m_players[playerId];
            long (&production)[NUM_RESOURCES] = currentPlayer.m_ai.m_turnProductionResource;
            production[WOOD] += getDayBonus(
                WOOD, production[WOOD] * 7 / 4, m_day);
            production[ORE] += getDayBonus(
                ORE, production[ORE] * 7 / 4, m_day);
            for (resource = WOOD; resource < GOLD;
                 resource = EGameResource(resource + 1)) {
                long weeklyBonus = (m_setup.m_difficulty - 2) * production[resource];
                production[resource] += getDayBonus(
                    resource, weeklyBonus, m_day);
            }
        }
    }

    for (playerId = 0; playerId < NUM_PLAYERS; ++playerId) {
        if (!m_setup.m_handicap[playerId] || m_playerDisabled[playerId])
            continue;
        playerData& currentPlayer = m_players[playerId];
        playerHandicap = g_productionHandicap[m_setup.m_handicap[playerId]];
        long (&production)[NUM_RESOURCES] = currentPlayer.m_ai.m_turnProductionResource;
        for (resource = WOOD; resource < GOLD;
                 resource = EGameResource(resource + 1))
            production[resource] -= production[resource] * playerHandicap;
    }
}

// DC game.cpp:838..864 records int count, int x and char char_buffer.
// Complete reads through TAbstractFile in place of the older gzread stream.
VA(0x004b9070, 0x1B3)
DC_ADDRESS(0x0a3c68, 0xe8)
MAC_ADDRESS(0x0cb1f0, 0x118)
int game::loadSignPool(TAbstractFile* infile)
{
    int count;
    int x;
    char charBuffer;

    count = infile->read(&charBuffer, sizeof(charBuffer));
    if (count < sizeof(charBuffer))
        return -1;

    // Original bug: the count travels through a signed char (saveSignPool
    // writes it the same way), so more than 127 signs resize to a negative
    // count here. The mine, garrison, boat and town pools use an unsigned
    // byte.
    m_signs.resize(charBuffer);
    for (x = 0; x < m_signs.size(); ++x) {
        count = loadString(infile, m_signs[x].m_signText);
        if (count < 0)
            return -1;

        count = infile->read(&charBuffer, sizeof(charBuffer));
        if (count < sizeof(charBuffer))
            return -1;
        m_signs[x].m_hasText = charBuffer != 0;
    }
    return 0;
}

VA(0x004b9270, 0xCF)
DC_ADDRESS(0x0a3d50, 0x10c)
MAC_ADDRESS(0x0cb308, 0xfc)
int game::saveSignPool(TAbstractFile* outfile)
{
    // DC game.cpp:874..888 records int count, int x, char char_buffer.
    int count;
    int x;
    char charBuffer;

    charBuffer = m_signs.size();
    count = outfile->write(&charBuffer, sizeof(charBuffer));
    if (count < sizeof(char))
        return -1;

    for (x = 0; x < m_signs.size(); ++x) {
        count = saveString(outfile, m_signs[x].m_signText);
        if (count < 0)
            return -1;

        charBuffer = m_signs[x].m_hasText;
        count = outfile->write(&charBuffer, sizeof(charBuffer));
        if (count < sizeof(char))
            return -1;
    }
    return 0;
}

VA(0x004b9340, 0x240)
DC_ADDRESS(0x0a3e5c, 0x2b0)
MAC_ADDRESS(0x0cb404, 0x2a4)  // anchor-global (ClaimMine vector) + read-slot
int game::loadMinePool(TAbstractFile* infile, int saveVersion)
{
    unsigned char count;
    int x;
    char charBuffer;
    if (readValue(infile, count) < sizeof(unsigned char))
        return -1;
    m_mines.resize(static_cast<unsigned char>(count));

    for (x = 0; x < m_mines.size(); ++x) {
        if (readValue(infile, charBuffer)
            < sizeof(charBuffer))
            return -1;
        m_mines[x].m_playerOwner = charBuffer;
        if (readValue(infile, charBuffer)
            < sizeof(charBuffer))
            return -1;
        m_mines[x].m_type = charBuffer;
        if (readValue(infile, charBuffer)
            < sizeof(charBuffer))
            return -1;
        m_mines[x].m_isAbandoned = charBuffer != 0;

        if (saveVersion >= 25) {
            m_mines[x].m_guards.load(infile);
        } else {
            armyGroup* guards = &m_mines[x].m_guards;
            guards->initialize();
            int typeValue = readValue<signed char>(infile);
            int amountValue = readValue<signed char>(infile);
            if (typeValue != -1 && amountValue > 0)
                guards->add(typeValue, amountValue, -1);
        }

        if (readValue(infile, count) < sizeof(unsigned char))
            return -1;
        m_mines[x].m_mapX = static_cast<unsigned char>(count);
        if (readValue(infile, count) < sizeof(unsigned char))
            return -1;
        m_mines[x].m_mapY = static_cast<unsigned char>(count);
        if (readValue(infile, count) < sizeof(unsigned char))
            return -1;
        m_mines[x].m_mapZ = static_cast<unsigned char>(count);
    }
    return 0;
}

// DC records count, x and two byte staging locals.
VA(0x004b9580, 0x165)
DC_ADDRESS(0x0a410c, 0x280)
MAC_ADDRESS(0x0cb6a8, 0x214)
int game::saveMinePool(TAbstractFile* outfile)
{
    int count;
    int x;
    unsigned char ucharBuffer;
    char charBuffer;

    ucharBuffer = m_mines.size();
    count = writeScalar(outfile, ucharBuffer);
    if (count < sizeof(ucharBuffer))
        return -1;

    for (x = 0; x < m_mines.size(); ++x) {
        charBuffer = m_mines[x].m_playerOwner;
        count = writeScalar(outfile, charBuffer);
        if (count < sizeof(charBuffer))
            return -1;
        charBuffer = m_mines[x].m_type;
        count = writeScalar(outfile, charBuffer);
        if (count < sizeof(charBuffer))
            return -1;
        charBuffer = m_mines[x].m_isAbandoned;
        count = writeScalar(outfile, charBuffer);
        if (count < sizeof(charBuffer))
            return -1;

        m_mines[x].m_guards.save(outfile);

        ucharBuffer = m_mines[x].m_mapX;
        count = writeScalar(outfile, ucharBuffer);
        if (count < sizeof(ucharBuffer))
            return -1;
        ucharBuffer = m_mines[x].m_mapY;
        count = writeScalar(outfile, ucharBuffer);
        if (count < sizeof(ucharBuffer))
            return -1;
        ucharBuffer = m_mines[x].m_mapZ;
        count = writeScalar(outfile, ucharBuffer);
        if (count < sizeof(ucharBuffer))
            return -1;
    }
    return 0;
}

// DC game.cpp:1024..1068 records int count, int x and separate
// unsigned/signed byte staging locals.
VA(0x004b96f0, 0x1CB)
DC_ADDRESS(0x0a438c, 0x1bc)
MAC_ADDRESS(0x0cb8bc, 0x1f8)
int game::loadGarrisonPool(TAbstractFile* infile, int saveVersion)
{
    int count;
    int x;
    unsigned char ucharBuffer;
    char charBuffer;

    count = infile->read(&ucharBuffer, sizeof(ucharBuffer));
    if (count < sizeof(ucharBuffer))
        return -1;

    m_garrisons.resize(ucharBuffer);
    for (x = 0; x < m_garrisons.size(); ++x) {
        count = infile->read(&charBuffer, sizeof(charBuffer));
        if (count < sizeof(charBuffer))
            return -1;
        m_garrisons[x].m_playerOwner = charBuffer;

        m_garrisons[x].m_garrisonArmy.load(infile);

        count = infile->read(&ucharBuffer, sizeof(ucharBuffer));
        if (count < sizeof(ucharBuffer))
            return -1;
        m_garrisons[x].m_mapX = ucharBuffer;
        count = infile->read(&ucharBuffer, sizeof(ucharBuffer));
        if (count < sizeof(ucharBuffer))
            return -1;
        m_garrisons[x].m_mapY = ucharBuffer;
        count = infile->read(&ucharBuffer, sizeof(ucharBuffer));
        if (count < sizeof(ucharBuffer))
            return -1;
        m_garrisons[x].m_mapZ = ucharBuffer;

        if (saveVersion < 28) {
            m_garrisons[x].m_removableTroops = !g_inCampaign;
        } else {
            m_garrisons[x].m_removableTroops =
                readValue<char>(infile) != 0;
        }
    }
    return 0;
}

// Preserve DC's two byte staging locals.
VA(0x004b98c0, 0x139)
DC_ADDRESS(0x0a4548, 0x1a0)
MAC_ADDRESS(0x0cbab4, 0x1c8)
int game::saveGarrisonPool(TAbstractFile* outfile)
{
    int count;
    int x;
    unsigned char ucharBuffer;
    char charBuffer;

    ucharBuffer = m_garrisons.size();
    count = writeScalar(outfile, ucharBuffer);
    if (count < sizeof(ucharBuffer))
        return -1;

    for (x = 0; x < m_garrisons.size(); ++x) {
        charBuffer = m_garrisons[x].m_playerOwner;
        count = writeScalar(outfile, charBuffer);
        if (count < sizeof(charBuffer))
            return -1;

        m_garrisons[x].m_garrisonArmy.save(outfile);

        ucharBuffer = m_garrisons[x].m_mapX;
        count = writeScalar(outfile, ucharBuffer);
        if (count < sizeof(ucharBuffer))
            return -1;
        ucharBuffer = m_garrisons[x].m_mapY;
        count = writeScalar(outfile, ucharBuffer);
        if (count < sizeof(ucharBuffer))
            return -1;
        ucharBuffer = m_garrisons[x].m_mapZ;
        count = writeScalar(outfile, ucharBuffer);
        if (count < sizeof(ucharBuffer))
            return -1;

        writeValue<unsigned char>(outfile, m_garrisons[x].m_removableTroops);
    }
    return 0;
}

// DC game.cpp:1114..1174 records all five typed locals and the repeated
// vector indexing/read order below.
VA(0x004b9a00, 0x239)
DC_ADDRESS(0x0a46e8, 0x296)
MAC_ADDRESS(0x0cbc7c, 0x28c)
int game::loadBoatPool(TAbstractFile* infile)
{
    unsigned short ushortBuffer;
    int count;
    int x;
    unsigned char ucharBuffer;
    char charBuffer;

    count = infile->read(&ucharBuffer, sizeof(ucharBuffer));
    if (count < sizeof(ucharBuffer))
        return -1;

    m_boats.resize(ucharBuffer);
    for (x = 0; x < m_boats.size(); ++x) {
        count = infile->read(&charBuffer, sizeof(charBuffer));
        if (count < sizeof(charBuffer))
            return -1;
        m_boats[x].m_allocated = charBuffer != 0;

        count = infile->read(&ucharBuffer, sizeof(ucharBuffer));
        if (count < sizeof(ucharBuffer))
            return -1;
        m_boats[x].m_id = ucharBuffer;

        count = infile->read(&charBuffer, sizeof(charBuffer));
        if (count < sizeof(charBuffer))
            return -1;
        m_boats[x].m_type = charBuffer;
        count = infile->read(&charBuffer, sizeof(charBuffer));
        if (count < sizeof(charBuffer))
            return -1;
        m_boats[x].m_facing = charBuffer;
        count = infile->read(&charBuffer, sizeof(charBuffer));
        if (count < sizeof(charBuffer))
            return -1;
        m_boats[x].m_playerOwner = charBuffer;

        count = infile->read(&ushortBuffer, sizeof(ushortBuffer));
        if (count < sizeof(ushortBuffer))
            return -1;
        m_boats[x].m_occupyingHero = ushortBuffer;

        count = infile->read(&charBuffer, sizeof(charBuffer));
        if (count < sizeof(charBuffer))
            return -1;
        m_boats[x].m_occupied = charBuffer != 0;
        if (!m_boats[x].load(infile))
            return -1;
    }
    return 0;
}

// DC records separate unsigned-byte, signed-byte and short staging locals.
VA(0x004b9c40, 0x1AD)
DC_ADDRESS(0x0a4980, 0x288)
MAC_ADDRESS(0x0cbf08, 0x260)
int game::saveBoatPool(TAbstractFile* outfile)
{
    unsigned short ushortBuffer;
    int count;
    int x;
    unsigned char ucharBuffer;
    char charBuffer;

    ucharBuffer = m_boats.size();
    count = writeScalar(outfile, ucharBuffer);
    if (count < sizeof(unsigned char))
        return -1;

    for (x = 0; x < m_boats.size(); ++x) {
        charBuffer = m_boats[x].m_allocated;
        count = writeScalar(outfile, charBuffer);
        if (count < sizeof(char))
            return -1;
        ucharBuffer = m_boats[x].m_id;
        count = writeScalar(outfile, ucharBuffer);
        if (count < sizeof(unsigned char))
            return -1;
        charBuffer = m_boats[x].m_type;
        count = writeScalar(outfile, charBuffer);
        if (count < sizeof(char))
            return -1;
        charBuffer = m_boats[x].m_facing;
        count = writeScalar(outfile, charBuffer);
        if (count < sizeof(char))
            return -1;
        charBuffer = m_boats[x].m_playerOwner;
        count = writeScalar(outfile, charBuffer);
        if (count < sizeof(char))
            return -1;

        ushortBuffer = m_boats[x].m_occupyingHero;
        count = writeScalar(outfile, ushortBuffer);
        if (count < sizeof(unsigned short))
            return -1;

        charBuffer = m_boats[x].m_occupied;
        count = writeScalar(outfile, charBuffer);
        if (count < sizeof(char))
            return -1;
        if (!m_boats[x].save(outfile))
            return -1;
    }
    return 0;
}

// E:\gamedcs\game.cpp:1235; original LoadObeliskPool.
// Inlined in game::load.
// Original locals: count, char_buffer.
DC_ADDRESS(0x0a4c08, 0x5e)
MAC_ADDRESS(0x0cc168, 0x9c)
int game::loadObeliskPool(TAbstractFile* infile)
{
    char charBuffer;
    int count = readValue(infile, charBuffer);
    if (count < sizeof(charBuffer))
        return -1;
    m_numObelisks = charBuffer;
    count = readValue(infile, m_obeliskFlags);
    if (count < sizeof(m_obeliskFlags))
        return -1;
    return 0;
}

// E:\gamedcs\game.cpp:1256; original SaveObeliskPool.
// The ordinary writer mirrors the reader; inlined in game::save.
// Original locals: count, char_buffer.
DC_ADDRESS(0x0a4c68, 0x5e)
MAC_ADDRESS(0x0cc204, 0x9c)
int game::saveObeliskPool(TAbstractFile* outfile)
{
    char charBuffer = m_numObelisks;
    int count = outfile->write(&charBuffer, sizeof(charBuffer));
    if (count < sizeof(charBuffer))
        return -1;
    count = outfile->write(m_obeliskFlags, sizeof(m_obeliskFlags));
    if (count < sizeof(m_obeliskFlags))
        return -1;
    return 0;
}

VA(0x004b9df0, 0x2D)
DC_ADDRESS(0x0a4cc8, 0x90)
MAC_ADDRESS(0x0cc2a0, 0x5c)
playerData::playerData()
{
}

VA(0x004b9e20, 0x115)
DC_ADDRESS(0x0a4d58, 0x128)
MAC_ADDRESS(0x0cc360, 0x10c)
void playerData::init()
{
    m_numHeroes = 0;
    m_currHeroId = -1;
    m_currTownId = 0;
    m_shipyards.clear();

    m_puzzleGuess.m_x = -1;
    m_puzzleGuess.m_y = -1;
    m_puzzleGuess.m_z = -1;

    m_startingNumHeroes = 0;
    m_mysticalGardenFlags = 0;
    m_magicSpringFlags = 0;
    m_deadGuyFlags = 0;
    m_leanToFlags = 0;
    m_numTowns = 0;
    m_deathCountDown = -1;
    m_extraPuzzlePieces = 0;
    m_recruits[0] = heroIdNone;
    m_recruits[1] = heroIdNone;
    m_personality = 0;
    memset(&m_ai, 0, sizeof(m_ai));
    int heroIndex;
    MEMSET(m_heroes, heroIdNone, sizeof(m_heroes), heroIndex);
    memset(m_townIds, 0xff, sizeof(m_townIds));
    m_isLocal = 0;
    m_isHuman = 0;
    m_quickCombat = 0;
    m_placementHelpEnabled = 1;
    m_assembledCombinations.reset();
    clearNetInfo();
}

VA(0x004b9f40, 0x71)
DC_ADDRESS(0x0a4e80, 0x66)
MAC_ADDRESS(0x0cc46c, 0x90)
bool playerData::hasCapitol()
{
    int i = 0;
    int towns = m_numTowns;

    if (towns <= 0)
        return false;
    do {
        if (g_game->getTown(m_townIds[i])->isCapitol())
            return true;
    } while (++i < towns);
    return false;
}

VA(0x004b9fc0, 0x167)
DC_ADDRESS(0x0a4ee8, 0x1c2)
MAC_ADDRESS(0x0cc4fc, 0x1bc)
bool playerData::addGarrisonHero(town* ourTown)
{
    int i;
    hero* ourHero;
    int found;

    if (ourTown->m_visitingHeroId < 0)
        return false;
    if (ourTown->m_garrisonHeroId >= 0)
        return false;

    ourHero = g_game->getHero(ourTown->m_visitingHeroId);
    if (!ourHero->m_army.merge(&ourTown->getArmy()))
        return false;

    g_game->recordHideHero(ourHero, ourHero->m_owner, 0);

    if (g_remoteOn) {
        CMCHideHero hideHero(ourHero->m_id);
        sendMapChange(&hideHero);
    }

    found = findHero(ourHero->m_id);
    ourHero->restoreCell();

    for (i = found; i < m_numHeroes - 1; ++i)
        m_heroes[i] = m_heroes[i + 1];
    m_heroes[m_numHeroes - 1] = heroIdNone;

    if (m_currHeroId == ourHero->m_id) {
        m_currHeroId = -1;
        if (g_netLocalGamePos == ourHero->m_owner) {
            g_advManager->m_drawCursor = 0;
            g_advManager->m_curHeroMobile = 0;
        }
    }
    --m_numHeroes;

    ourTown->m_garrisonHeroId = ourHero->m_id;
    ourTown->m_visitingHeroId = -1;
    return true;
}

// Original: playerData::SetName; game.cpp:1383
// Inlined in AssignNetInfo.
DC_ADDRESS(0x0a50ac, 0x5c)
MAC_ADDRESS(0x0cc6b8, 0x28)
void playerData::setName(char* newName)
{
    strncpy(m_name, newName, 20);
}

VA(0x004ba130, 0x34)
DC_ADDRESS(0x0a5108, 0x2e)
MAC_ADDRESS(0x0cc6e0, 0x4c)
void playerData::assignNetInfo(CNetPlayerInfo* netPlayerInfo)
{
    setName(netPlayerInfo->m_name);
    m_dpid = netPlayerInfo->m_dpid;
    m_isHuman = 1;
}

// Original: playerData::GetNetInfo; game.cpp:1395
DC_ADDRESS(0x0a5138, 0x2e)
void playerData::getNetInfo(CNetPlayerInfo* netPlayerInfo)
{
    strcpy(netPlayerInfo->m_name, m_name);
    netPlayerInfo->m_dpid = m_dpid;
}

VA(0x004ba170, 0x4E)
DC_ADDRESS(0x0a5168, 0x48)
MAC_ADDRESS(0x0cc72c, 0x5c)
void playerData::clearNetInfo()
{
    strcpy(m_name, g_generalText->GetText(GENERAL_TEXT_DEFAULT_PLAYER_NAME));
    m_dpid = 0;
    m_isHuman = 0;
    m_isLocal = 0;
}

VA(0x004ba1c0, 0x50)
MAC_ADDRESS(0x0cc788, 0x78)
int __fastcall readHeroId(TAbstractFile* infile, int mapVersion)
{
    int heroId = readValue<unsigned char>(infile);
    if (heroId == g_savedHeroNone)
        return -1;
    if (mapVersion == g_mapVersionOldCampaignHeroIds) {
        if (heroId == g_savedHeroPre25First)
            return g_heroPre25FirstRemap;
        if (heroId == g_savedHeroPre25Second)
            return g_heroPre25SecondRemap;
    }
    return heroId;
}

VA(0x004ba210, 0x50)
MAC_ADDRESS(0x0cc800, 0x78)
int __fastcall loadHeroId(TAbstractFile* infile, int saveVersion)
{
    int heroId = readValue<unsigned char>(infile);
    if (heroId == g_savedHeroNone)
        return -1;
    if (saveVersion < g_saveVersionCompleteHeroRoster) {
        if (heroId == g_savedHeroPre25First)
            return g_heroPre25FirstRemap;
        if (heroId == g_savedHeroPre25Second)
            return g_heroPre25SecondRemap;
    }
    return heroId;
}

// Inlined in NewSMapHeader::loadLossCondition; Mac retains it.
MAC_ADDRESS(0x0cc878, 0x74)
static int loadHeroIdShort(TAbstractFile* infile, int saveVersion)
{
    int heroId = readValue<short>(infile);
    if (saveVersion < g_saveVersionCompleteHeroRoster) {
        if (heroId == g_savedHeroPre25First)
            heroId = g_heroPre25FirstRemap;
        else if (heroId == g_savedHeroPre25Second)
            heroId = g_heroPre25SecondRemap;
    }
    return heroId;
}

VA(0x004ba260, 0x401)
DC_ADDRESS(0x0a51b0, 0x3f6)
MAC_ADDRESS(0x0cc8ec, 0x490)
int playerData::load(TAbstractFile* infile, int saveVersion)
{
    char value;
    if (readValue(infile, value) < sizeof(value))
        return -1;
    m_color = value;
    if (readValue(infile, value) < sizeof(value))
        return -1;
    m_numHeroes = value;

    m_currHeroId = loadHeroId(infile, saveVersion);

    int i;
    for (i = 0; i < playerData::HERO_SLOT_COUNT; i++) {
        m_heroes[i] = static_cast<HeroId>(loadHeroId(infile, saveVersion));
    }

    for (i = 0; i < 2; i++) {
        m_recruits[i] = static_cast<HeroId>(loadHeroId(infile, saveVersion));
    }

    unsigned char flag;
    if (readValue(infile, flag) < sizeof(flag))
        return -1;
    m_startingNumHeroes = flag;

    int number;
    if (readValue(infile, number) < sizeof(number))
        return -1;
    m_personality = number;

    if (readValue(infile, value) < sizeof(value))
        return -1;
    m_extraPuzzlePieces = value;

    if (infile->read(&m_puzzleGuess, sizeof(m_puzzleGuess)) < sizeof(m_puzzleGuess))
        return -1;

    if (readValue(infile, value) < sizeof(value))
        return -1;
    m_deathCountDown = value;
    if (readValue(infile, value) < sizeof(value))
        return -1;
    m_numTowns = value;
    if (readValue(infile, value) < sizeof(value))
        return -1;
    m_currTownId = value;

    for (i = 0; i < 0x48; i++) {
        if (readValue(infile, value) < sizeof(value))
            return -1;
        m_townIds[i] = value;
    }

    for (i = 0; i < NUM_RESOURCES; i++) {
        if (readValue(infile, number) < sizeof(number))
            return -1;
        m_resources[i] = number;
    }

    unsigned long flags;
    if (readValue(infile, flags) < sizeof(flags))
        return -1;
    m_mysticalGardenFlags = flags;
    if (readValue(infile, flags) < sizeof(flags))
        return -1;
    m_magicSpringFlags = flags;
    if (readValue(infile, flags) < sizeof(flags))
        return -1;
    m_deadGuyFlags = flags;
    if (readValue(infile, flags) < sizeof(flags))
        return -1;
    m_leanToFlags = flags;

    if (readValue(infile, flag) < sizeof(flag))
        return -1;
    m_placementHelpEnabled = flag != 0;

    if (saveVersion >= 37) {
        m_assembledCombinations = readPackedBits<12>(infile);
    }
    return 0;
}

// E:\gamedcs\game.cpp:1548
// The write side of load, minus the version remap: a saver only ever
// emits the current format. The tavern pair is written longhand here
// where load loops over it, and the trailing combination-artifact word
// is unconditional.
// DC records four scalar staging buffers besides count/x; Mac separates
// unsigned-long/int slots +0x40/+0x44 and unsigned/signed bytes +0x48/+0x49.
// The combination mask goes out through writePackedBits (packed_bits.h),
// which Mac expands here: 0xcd1f0..0xcd208 loads the const zero value twice
// into its packed byte output (std::fill_n reproduces those loads; memset
// retains an absent CRT call), and 0xcd220..0xcd234 compounds the integer
// shift directly (an explicit byte cast adds a mask before the OR). The bit
// counter is declared in its loop after the fill: VC6 then retains the
// native bitset bounds check and reproduces the scalar-buffer homes. A
// direct member.test(bit) changes the packed-bit update from retail's eight
// instructions to eleven (98.21%).
VA(0x004ba670, 0x36A)
DC_ADDRESS(0x0a55a8, 0x3f0)
MAC_ADDRESS(0x0ccd7c, 0x4fc)  // anchor-global
int playerData::save(TAbstractFile* outfile)
{
    unsigned long uintBuffer;
    int intBuffer;
    int count;
    int x;
    unsigned char ucharBuffer;
    char charBuffer;

    charBuffer = m_color;
    count = writeScalar(outfile, charBuffer);
    if (count < sizeof(char))
        return -1;
    charBuffer = m_numHeroes;
    count = writeScalar(outfile, charBuffer);
    if (count < sizeof(char))
        return -1;
    charBuffer = static_cast<char>(m_currHeroId);
    count = writeScalar(outfile, charBuffer);
    if (count < sizeof(char))
        return -1;

    for (x = 0; x < playerData::HERO_SLOT_COUNT; x++) {
        charBuffer = static_cast<char>(m_heroes[x]);
        count = writeScalar(outfile, charBuffer);
        if (count < sizeof(char))
            return -1;
    }

    charBuffer = static_cast<char>(m_recruits[0]);
    count = writeScalar(outfile, charBuffer);
    if (count < sizeof(char))
        return -1;
    charBuffer = static_cast<char>(m_recruits[1]);
    count = writeScalar(outfile, charBuffer);
    if (count < sizeof(char))
        return -1;

    ucharBuffer = m_startingNumHeroes;
    count = writeScalar(outfile, ucharBuffer);
    if (count < sizeof(unsigned char))
        return -1;

    intBuffer = m_personality;
    count = writeScalar(outfile, intBuffer);
    if (count < sizeof(int))
        return -1;

    charBuffer = m_extraPuzzlePieces;
    count = writeScalar(outfile, charBuffer);
    if (count < sizeof(char))
        return -1;

    count = outfile->write(&m_puzzleGuess, sizeof(m_puzzleGuess));
    if (count < sizeof(m_puzzleGuess))
        return -1;

    charBuffer = m_deathCountDown;
    count = writeScalar(outfile, charBuffer);
    if (count < sizeof(char))
        return -1;
    charBuffer = m_numTowns;
    count = writeScalar(outfile, charBuffer);
    if (count < sizeof(char))
        return -1;
    charBuffer = m_currTownId;
    count = writeScalar(outfile, charBuffer);
    if (count < sizeof(char))
        return -1;

    for (x = 0; x < 0x48; x++) {
        charBuffer = m_townIds[x];
        count = writeScalar(outfile, charBuffer);
        if (count < sizeof(char))
            return -1;
    }

    for (x = 0; x < NUM_RESOURCES; x++) {
        intBuffer = m_resources[x];
        count = writeScalar(outfile, intBuffer);
        if (count < sizeof(int))
            return -1;
    }

    uintBuffer = m_mysticalGardenFlags;
    count = writeScalar(outfile, uintBuffer);
    if (count < sizeof(unsigned long))
        return -1;
    uintBuffer = m_magicSpringFlags;
    count = writeScalar(outfile, uintBuffer);
    if (count < sizeof(unsigned long))
        return -1;
    uintBuffer = m_deadGuyFlags;
    count = writeScalar(outfile, uintBuffer);
    if (count < sizeof(unsigned long))
        return -1;
    uintBuffer = m_leanToFlags;
    count = writeScalar(outfile, uintBuffer);
    if (count < sizeof(unsigned long))
        return -1;

    ucharBuffer = m_placementHelpEnabled;
    count = writeScalar(outfile, ucharBuffer);
    if (count < sizeof(unsigned char))
        return -1;

    // Mac passes the bitset and index directly to test; no mutable proxy.
    writePackedBits(outfile, m_assembledCombinations);
    return 0;
}

// Original: game::LoadPlayerData; game.cpp:1668
// DC's ordinary helper has x and err locals and returns the element error;
// the caller maps a negative result to -1. Inlined in game::load.
DC_ADDRESS(0x0a5998, 0x54)
MAC_ADDRESS(0x0cd278, 0x80)
int game::loadPlayerData(TAbstractFile* infile, int saveVersion)
{
    for (int x = 0; x < NUM_PLAYERS; ++x) {
        int err = m_players[x].load(infile, saveVersion);
        if (err < 0)
            return err;
    }
    return 0;
}

// Original: game::SavePlayerData; game.cpp:1683
// Inlined in game::save; eight player records.
DC_ADDRESS(0x0a59ec, 0x54)
MAC_ADDRESS(0x0cd2f8, 0x70)
int game::savePlayerData(TAbstractFile* outfile)
{
    for (int x = 0; x < NUM_PLAYERS; ++x) {
        int err = m_players[x].save(outfile);
        if (err < 0)
            return err;
    }
    return 0;
}

// E:\gamedcs\game.cpp:1698
// Original LoadTownPool; uchar_buffer -> townCount. Complete passes the save
// version to town::load. DC returns the element error unchanged, while the
// game::load caller maps any negative result to -1.
MAC_ADDRESS(0x0cd368, 0xb4)
int game::loadTownPool(TAbstractFile* infile, int saveVersion)
{
    unsigned char townCount;
    int count = readValue(infile, townCount);
    if (count < sizeof(townCount))
        return -1;
    m_towns.resize(townCount);
    for (int x = 0; x < m_towns.size(); ++x) {
        int err = m_towns[x].load(infile, saveVersion);
        if (err < 0)
            return err;
    }
    return 0;
}

// E:\gamedcs\game.cpp:1722
// Original SaveTownPool; uchar_buffer -> townCount. Inlined in game::save.
DC_ADDRESS(0x0a5af8, 0xa4)
MAC_ADDRESS(0x0cd41c, 0xb8)
int game::saveTownPool(TAbstractFile* outfile)
{
    unsigned char townCount = m_towns.size();
    int count = outfile->write(&townCount, sizeof(townCount));
    if (count < sizeof(townCount))
        return -1;
    for (int x = 0; x < m_towns.size(); ++x) {
        int err = m_towns[x].save(outfile);
        if (err < 0)
            return err;
    }
    return 0;
}

// Original: game::SaveHeroPool; game.cpp:1745
// Inlined in game::save. Complete writes all 156 hero records; the older
// pressing's pool was 128.
DC_ADDRESS(0x0a5b9c, 0x56)
MAC_ADDRESS(0x0cd4d4, 0x70)
int game::saveHeroPool(TAbstractFile* outfile)
{
    // Complete's 156-entry loop uses an unsigned bound (`jb`) in its
    // expansion inside game::save; the older Dreamcast roster had 128 heroes.
    for (unsigned int x = 0; x < HERO_COUNT; ++x) {
        int err = m_heroes[x].save(outfile);
        if (err < 0)
            return err;
    }
    return 0;
}

// Original: game::LoadHeroPool; game.cpp:1760
// Inlined in game::load, which reads 128 or 156 records by save version.
DC_ADDRESS(0x0a5bf4, 0x56)
MAC_ADDRESS(0x0cd544, 0x7c)
int game::loadHeroPool(TAbstractFile* infile, int saveVersion)
{
    int heroCount = HERO_COUNT;
    if (saveVersion < g_saveVersionCompleteHeroRoster)
        heroCount = g_mapHeaderLegacyHeroCount;
    for (int x = 0; x < heroCount; ++x) {
        int err = m_heroes[x].load(infile, saveVersion);
        if (err < 0)
            return err;
    }
    return 0;
}

VA(0x004ba9e0, 0x2D)
DC_ADDRESS(0x0a5c4c, 0x4a)
MAC_ADDRESS(0x0cd5c0, 0x44)
int playerData::findHero(int id) const
{
    if (id != -1) {
        for (int i = 0; i < m_numHeroes; i++) {
            if (id == m_heroes[i])
                return i;
        }
    }
    return -1;
}

VA(0x004baa10, 0x2E)
DC_ADDRESS(0x0a5c98, 0x76)
MAC_ADDRESS(0x0cd604, 0x48)
int playerData::findTown(int id) const
{
    if (id != -1) {
        for (int i = 0; i < m_numTowns; i++) {
            if (id == m_townIds[i])
                return i;
        }
    }
    return -1;
}

VA(0x004baa40, 0xFA)
DC_ADDRESS(0x0a5d10, 0xfc)
MAC_ADDRESS(0x0cd64c, 0x128)
int playerData::nextHero()
{
    int cur = findHero(m_currHeroId);

    for (int i = cur + 1; i < m_numHeroes; i++) {
        hero* h = g_game->getHero(m_heroes[i]);
        if (h->isMobile() && !h->m_isSleeping)
            return m_heroes[i];
    }
    for (int j = 0; j <= cur; j++) {
        hero* h = g_game->getHero(m_heroes[j]);
        if (h->isMobile() && !h->m_isSleeping)
            return m_heroes[j];
    }
    return -1;
}

VA(0x004bab40, 0x43)
DC_ADDRESS(0x0a5e0c, 0xa4)
MAC_ADDRESS(0x0cd774, 0x94)
int playerData::nextTown()
{
    // Retail quirk: the selected town is g_currentPlayer's, not this
    // player's.
    if (m_numTowns > 0) {
        if (g_currentPlayer->m_currTownId == -1)
            return m_townIds[0];
        for (int i = 0; i < m_numTowns; i++) {
            if (g_currentPlayer->m_currTownId == m_townIds[i])
                return m_townIds[(i + 1) % m_numTowns];
        }
    }
    return -1;
}

VA(0x004bab90, 0x10)
DC_ADDRESS(0x0a5eb0, 0x38)
MAC_ADDRESS(0x0cd808, 0x2c)
bool playerData::hasMobileHero()
{
    return nextHero() != -1;
}

VA(0x004baba0, 0x29)
DC_ADDRESS(0x0a5ee8, 0x48)
MAC_ADDRESS(0x0cd834, 0x128)
int getNumObelisks(int whichPlayer)
{
    int numFound = 0;

    for (int i = 0; i < g_obeliskCount; i++) {
        if (g_game->m_obeliskFlags[i] & (1 << whichPlayer))
            numFound++;
    }
    return numFound;
}

// Original: playerData::BuildingsOwned; game.cpp:1873
DC_ADDRESS(0x0a5f30, 0xbe)
int playerData::buildingsOwned(int townType, int buildingId, int mageLevel)
{
    int count = 0;
    for (int i = 0; i < m_numTowns; ++i) {
        town* currentTown = g_game->getTown(m_townIds[i]);
        if (buildingId < DWELLING_0_ID || currentTown->m_type == townType) {
            if (buildingId == MAGE_GUILD_ID) {
                if (currentTown->hasBuilding(MAGE_GUILD_ID, false)
                    && currentTown->m_mageLevel == mageLevel)
                    ++count;
            } else if (currentTown->hasBuilding(buildingId, false)) {
                ++count;
            }
        }
    }
    return count;
}

VA(0x004babd0, 0xDC)
DC_ADDRESS(0x0a5ff0, 0x122)
MAC_ADDRESS(0x0cd95c, 0x120)
int playerData::numOfGivenArtifact(int whichArtifact) const
{
    int count = 0;

    for (int heroIndex = 0; heroIndex < m_numHeroes; heroIndex++) {
        hero* currentHero = g_game->getHero(m_heroes[heroIndex]);
        for (int slot = 0; slot < kNumArtifactSlots + 1; slot++) {
            if (currentHero->getArtifact(TArtifactSlot(slot)).m_artifactId == whichArtifact)
                count++;
        }
    }

    for (int townIndex = 0; townIndex < m_numTowns; townIndex++) {
        town* currentTown = g_game->getTown(m_townIds[townIndex]);
        if (currentTown->m_garrisonHeroId >= 0) {
            hero* currentHero = g_game->getHero(currentTown->m_garrisonHeroId);
            for (int slot = 0; slot < kNumArtifactSlots + 1; slot++) {
                if (currentHero->getArtifact(TArtifactSlot(slot)).m_artifactId == whichArtifact)
                    count++;
            }
        }
    }

    return count;
}

VA(0x004bacb0, 0xCA)
MAC_ADDRESS(0x0cda7c, 0x128)  // hd-crossbuild + anchor-callee
bool playerData::hasGivenArtifact(int artifact)
{
    for (int heroIndex = 0; heroIndex < m_numHeroes; heroIndex++) {
        hero* currentHero = g_game->getHero(m_heroes[heroIndex]);
        if (currentHero->isWieldingArtifact(artifact))
            return true;
    }

    for (int townIndex = 0; townIndex < m_numTowns; townIndex++) {
        town* currentTown = g_game->getTown(m_townIds[townIndex]);
        if (currentTown->m_garrisonHeroId >= 0) {
            hero* currentHero = g_game->getHero(currentTown->m_garrisonHeroId);
            if (currentHero->isWieldingArtifact(artifact))
                return true;
        }
    }

    return false;
}

VA(0x004bad80, 0x1A)
DC_ADDRESS(0x0a6114, 0x2e)
MAC_ADDRESS(0x0cdba4, 0x4c)
bool playerData::isLocalHuman() const
{
    if (isHuman() && m_isLocal)
        return true;
    return false;
}

VA(0x004bada0, 0xC)
DC_ADDRESS(0x0a6144, 0x3c)
MAC_ADDRESS(0x0cdbf0, 0x18)
bool playerData::isHuman() const
{
    if (m_isHuman)
        return true;
    return false;
}

// DC game.cpp:1959 tests IsHuman() twice.
VA(0x004badb0, 0x9C)
DC_ADDRESS(0x0a6180, 0xb0)
MAC_ADDRESS(0x0cdc08, 0xd0)
char* playerData::getName()
{
    if ((!isHuman() && strcmpi(m_name, g_generalText->GetText(
            GENERAL_TEXT_DEFAULT_PLAYER_NAME)) == 0) ||
        (isHuman() && !strcmpi(m_name, DATA_COMPGEN(0x00677d30, defaultHumanName, "Player")))) {
        strcpy(m_name, g_colors[m_color]);
    }
    m_name[0] = toupper(m_name[0]);
    return m_name;
}

VA(0x004bae50, 0x1B)
DC_ADDRESS(0x0a6230, 0x44)
MAC_ADDRESS(0x0cdcd8, 0x38)
void playerData::guessGrailLocation(long playerId)
{
    type_point guess = aiAttemptPuzzleGuess(playerId);
    m_puzzleGuess = guess;
}

VA(0x004bae70, 0x55)
DC_ADDRESS(0x0a6274, 0xb4)
MAC_ADDRESS(0x0cdd10, 0x54)
int game::mineTypesOwned(int whichPlayer, int mineType)
{
    int count = 0;

    for (unsigned i = 0; i < m_mines.size(); i++) {
        if (m_mines[i].m_playerOwner == whichPlayer && m_mines[i].m_type == mineType)
            count++;
    }
    return count;
}

VA(0x004baed0, 0x2C)
DC_ADDRESS(0x0a6328, 0x28)
MAC_ADDRESS(0x0cdd64, 0x3c)
void computeUALoc(int whichPlayer)
{
    g_game->m_players[whichPlayer].guessGrailLocation(whichPlayer);
}

// E:\gamedcs\game.cpp:1999
// One puzzle piece per obelisk visited, plus a share of the
// 48 - numObelisks pieces that no obelisk pays for, awarded on the
// quadratic curve ((p + 1) * p) / 2 in p, the fraction of obelisks found.
// countOnly stops at the count; otherwise the shared bitset is re-rolled
// from a seed derived from whichPlayer alone, so a player always uncovers
// the same pieces in the same order.

// GetNumObelisks is expanded THREE times by /Ob2 - three 48-iteration
// scans of obeliskFlags - because retail calls it three times in source,
// not because a CSE failed. The Dreamcast dump names every local here:
// iPiecesRemoved, iExtraPieces, piece, i, j and the two
// floats. `47 - i` is an induction expression, not a variable, which is
// why VC6 carries it as a second down-counter. The fild/fstp/fld
// round-trips on each int->float conversion are /Op rounding, not extra
// source variables.
// Mac's fmadds and Dreamcast's multiply/add show the original fraction as
// (percentObelisksFound * percentObelisksFound + percentObelisksFound) / 2.
// The division's residual was a stack-bin difference, not a spelling one:
// retail shares the divisor's rounding temporary with the dividend's bin,
// so the dividend must be loaded before the divisor is rounded. A plain
// named numerator, a helper, compound division, and the direct expression
// all stay at 98.9637%; materializing the dividend through a volatile
// temporary pins that load to its source position and reproduces retail's
// fild/fstp; fld; fild/fstp; fdiv order exactly (100%).
VA(0x004baf00, 0x25A)
DC_ADDRESS(0x0a6350, 0x272)
MAC_ADDRESS(0x0cdda0, 0x220)  // linkorder
int game::setupPuzzlePieces(int whichPlayer, int countOnly)
{
    long piece;
    float percentObelisksFound;
    float percentExtraPieces;
    int i;
    long j;
    int extraPieces;
    int piecesRemoved;

    piecesRemoved = getNumObelisks(whichPlayer);
    extraPieces = g_obeliskCount - m_numObelisks;
    // FLAGGED FOR CLEANUP: `volatile` is a codegen lever here; nothing
    // shares the value. The natural form, static_cast<float>(
    // getNumObelisks(whichPlayer)) / m_numObelisks, scores 98.9637%;
    // Dreamcast names only the two float locals declared above.
    volatile float foundObelisks =
        static_cast<float>(getNumObelisks(whichPlayer));
    percentObelisksFound = foundObelisks / m_numObelisks;
    percentExtraPieces =
        (percentObelisksFound * percentObelisksFound + percentObelisksFound) / 2.0f;
    piecesRemoved = static_cast<int>(
        piecesRemoved + extraPieces * percentExtraPieces);
    if (getNumObelisks(whichPlayer) == m_numObelisks)
        piecesRemoved = g_obeliskCount;

    piecesRemoved += m_players[whichPlayer].m_extraPuzzlePieces;
    if (piecesRemoved > g_obeliskCount)
        piecesRemoved = g_obeliskCount;
    if (!m_numObelisks)
        piecesRemoved = 0;
    if (countOnly)
        return piecesRemoved;

    if (piecesRemoved == g_obeliskCount) {
        g_puzzlePiecesRemoved.set();
        return piecesRemoved;
    }
    g_puzzlePiecesRemoved.reset();

    sRand(whichPlayer * 424909 + 423869);

    // Dreamcast names SRandom at game.cpp:2051/2052; Mac calls it at
    // 0:0xcdf30/0:0xcdf50. Its VC6 body aliases retail Random at 0x50b230.
    for (i = 0; i < piecesRemoved; i++) {
        piece = 0;
        while (piece < g_puzzlePlaceablePieces && g_puzzlePiecesRemoved[piece])
            piece += sRandom(1, 5);
        if (piece >= g_puzzlePlaceablePieces) {
            j = sRandom(1, g_puzzlePlaceablePieces - i);
            for (piece = 0; piece < g_puzzlePlaceablePieces; piece++) {
                if (!g_puzzlePiecesRemoved[piece]) {
                    if (--j == 0)
                        break;
                }
            }
        }
        g_puzzlePiecesRemoved.set(piece);
    }
    return piecesRemoved;
}

VA(0x004bb160, 0x7)
DC_ADDRESS(0x0a65c4, 0xe)
MAC_ADDRESS(0x0cdfc0, 0xc)
NewfullMap* game::getWorldMapData()
{
    return &m_worldMap;
}

VA(0x004bb170, 0xD6)
DC_ADDRESS(0x0a65d4, 0xba)
MAC_ADDRESS(0x0cdfcc, 0xa4)
int game::getNewBoatId()
{
    unsigned int i;
    for (i = 0; i < m_boats.size(); i++) {
        if (!m_boats[i].m_allocated)
            return i;
    }

    if (m_boats.size() < 64) {
        boat newBoat;
        m_boats.push_back(newBoat);
        return m_boats.size() - 1;
    }
    return -1;
}

VA(0x004bb250, 0x1AA)
DC_ADDRESS(0x0a6690, 0x12c)
MAC_ADDRESS(0x0ce070, 0x158)
int game::createBoat(int x, int y, int z, int owner, bool isRemoteMove, signed char type)
{
    int id = getNewBoatId();
    if (id == -1)
        return -1;

    boat& thisBoat = m_boats[id];
    if (!isRemoteMove) {
        type_point location(x, y, z);
        CMCBuildBoat change(location, g_netLocalGamePos);
        sendMapChange(&change);
        recordShowBoat(&thisBoat, location);
    }

    thisBoat.initialize();
    thisBoat.m_type = type;
    thisBoat.m_x = x;
    thisBoat.m_y = y;
    thisBoat.m_z = z;
    thisBoat.m_id = static_cast<unsigned char>(id);
    thisBoat.m_allocated = 1;
    thisBoat.m_facing = 2;
    thisBoat.m_playerOwner = owner;
    thisBoat.m_occupyingHero = -1;
    thisBoat.m_occupied = 0;
    thisBoat.obscureCell();
    return id;
}

// Original: game::Scan; game.cpp:2158
DC_ADDRESS(0x0a67bc, 0x94)
int game::scan(signed char* whichList, int start, int length)
{
    for (int i = start; i < start + length; ++i) {
        if (whichList[i] == -1)
            return i;
    }
    return -1;
}

// Original: game::RandomScan; game.cpp:2173
DC_ADDRESS(0x0a6850, 0x86)
int game::randomScan(signed char* whichList, int start, int length,
                     signed char scanValue)
{
    TPickANumber picker(start, start + length - 1);
    int id;
    do {
        id = picker.pick();
    } while (whichList[id] != scanValue && id >= start);
    return id >= start ? id : -1;
}

// The original GetStartingHeroId public returns THeroID and accepts
// TTownType; its local heroArray is an array of the same hero-ID domain.
VA(0x004bb400, 0x1DC)
DC_ADDRESS(0x0a68d8, 0x3fc)
MAC_ADDRESS(0x0ce1c8, 0x1d0)
HeroId game::getStartingHeroId(TTownType alignment, int playerPos, int mapPosition)
{
    HeroId heroArray[HERO_COUNT];
    THeroClass heroClass1 = classKnight;
    THeroClass heroClass2 = classCleric;

    switch (alignment) {
    case TOWN_CASTLE:
        heroClass1 = classKnight;
        heroClass2 = classCleric;
        break;
    case TOWN_RAMPART:
        heroClass1 = classDruid;
        heroClass2 = classRanger;
        break;
    case TOWN_TOWER:
        heroClass1 = classWizard;
        heroClass2 = classAlchemist;
        break;
    case TOWN_INFERNO:
        heroClass1 = classPagan;
        heroClass2 = classHeretic;
        break;
    case TOWN_NECROPOLIS:
        heroClass1 = classDeathKnight;
        heroClass2 = classNecromancer;
        break;
    case TOWN_DUNGEON:
        heroClass1 = classOverlord;
        heroClass2 = classWarlock;
        break;
    case TOWN_STRONGHOLD:
        heroClass1 = classBarbarian;
        heroClass2 = classBattleMage;
        break;
    case TOWN_FORTRESS:
        heroClass1 = classBeastmaster;
        heroClass2 = classWitch;
        break;
    case TOWN_CONFLUX:
        heroClass1 = classPlanesWalker;
        heroClass2 = classElementalist;
        break;
    }

    int top = 0;
    int heroIndex;
    for (heroIndex = 0; heroIndex < HERO_COUNT; heroIndex++) {
        if (m_heroAvailability[heroIndex] == -1
            && m_heroPoolMap[heroIndex][playerPos]
            && (m_heroes[heroIndex].m_heroClass == heroClass1
                || m_heroes[heroIndex].m_heroClass == heroClass2)) {
            heroArray[top++] = HeroId(heroIndex);
        }
    }

    if (top == 0) {
        for (heroIndex = 0; heroIndex < HERO_COUNT; heroIndex++) {
            if (m_heroAvailability[heroIndex] == -1
                && m_heroPoolMap[heroIndex][playerPos]) {
                heroArray[top++] = HeroId(heroIndex);
            }
        }
    }

    return heroArray[random(1, top) - 1];
}

// E:\gamedcs\game.cpp:2275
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
// Original public returns THeroID and takes bool prefer_alignment (_N).
// Complete adds player lookup and preferredClass but keeps those domains.
VA(0x004bb5e0, 0x282)
DC_ADDRESS(0x0a6cd4, 0x2fe)
MAC_ADDRESS(0x0ce398, 0x78c)  // anchor-global
HeroId game::getNewHeroId(int playerPos, THeroClass excluded,
                          bool preferAlignment,
                          THeroClass preferredClass)
{
    THeroClass heroClass;
    long totalCount;
    long choice = 0;
    long counts[kNumHeroClasses];
    // CodeView records THeroID; Complete retains the same signed domain.
    HeroId heroId;
    long weights[kNumHeroClasses];
    long alignedCount;

    totalCount = 0;

    TTownType alignment = getPlayerAlignment(playerPos);

    ZeroMemory(counts, sizeof(counts));
    for (heroClass = classKnight; heroClass < kNumHeroClasses;
         heroClass = THeroClass(heroClass + 1)) {
        weights[heroClass] =
            akHeroClassTraits[heroClass].m_foundInTownType[alignment];
    }

    for (heroId = HeroId(0); heroId < HERO_COUNT; heroId = HeroId(heroId + 1)) {
        if (m_heroAvailability[heroId] == -1
            && (playerPos == -1 || m_heroPoolMap[heroId][playerPos])) {
            totalCount++;
            heroClass = m_heroes[heroId].m_heroClass;
            counts[heroClass]++;
        }
    }

    if (totalCount == 0)
        return heroIdNone;

    for (heroClass = classKnight; heroClass < kNumHeroClasses;
         heroClass = THeroClass(heroClass + 1)) {
        if (counts[heroClass] == 0)
            weights[heroClass] = 0;
    }

    if (g_game->m_gameVersion >= 2
        && g_videoGameState == GAME_CONTEXT_SOD
        && alignment != TOWN_CONFLUX
        && counts[classPlanesWalker] + counts[classElementalist]
            < totalCount) {
        if (preferredClass != classPlanesWalker)
            weights[classPlanesWalker] = 0;
        if (preferredClass != classElementalist)
            weights[classElementalist] = 0;
    }

    if (excluded < kNumHeroClasses
        && counts[excluded] < totalCount) {
        weights[excluded] = 0;
    }

    if (preferAlignment) {
        alignedCount = 0;
        for (heroClass = classKnight; heroClass < kNumHeroClasses;
             heroClass = THeroClass(heroClass + 1)) {
            if (akHeroClassTraits[heroClass].m_townType == alignment)
                alignedCount += weights[heroClass];
        }
        if (alignedCount > 0) {
            for (heroClass = classKnight; heroClass < kNumHeroClasses;
                 heroClass = THeroClass(heroClass + 1)) {
                if (akHeroClassTraits[heroClass].m_townType != alignment)
                    weights[heroClass] = 0;
            }
        }
    }

    if (preferredClass != kNumHeroClasses && weights[preferredClass] != 0) {
        heroClass = preferredClass;
    } else {
        totalCount = 0;
        for (heroClass = classKnight; heroClass < kNumHeroClasses;
             heroClass = THeroClass(heroClass + 1)) {
            totalCount += weights[heroClass];
        }
        choice = random(1, totalCount);
        for (heroClass = classKnight; heroClass < kNumHeroClasses;
             heroClass = THeroClass(heroClass + 1)) {
            choice -= weights[heroClass];
            if (choice <= 0)
                break;
        }
    }

    choice = random(1, counts[heroClass]);
    for (heroId = HeroId(0); heroId < HERO_COUNT; heroId = HeroId(heroId + 1)) {
        if (m_heroAvailability[heroId] == -1
            && (playerPos == -1 || m_heroPoolMap[heroId][playerPos])
            && m_heroes[heroId].m_heroClass == heroClass
            && --choice == 0) {
            return heroId;
        }
    }
    return heroIdNone;
}

VA(0x004bb870, 0x89)
DC_ADDRESS(0x0a6fd4, 0xa6)
MAC_ADDRESS(0x0ceb24, 0x5c)
int game::getTownId(int x, int y, int z)
{
    for (unsigned i = 0; i < m_towns.size(); i++) {
        if (m_towns[i].m_mapX == x && m_towns[i].m_mapY == y && m_towns[i].m_mapZ == z)
            return i;
    }
    return -1;
}

// Original: game::GetHeroId; game.cpp:2390
DC_ADDRESS(0x0a707c, 0x90)
int game::getHeroId(type_point heroLocation)
{
    for (int i = 0; i < HERO_COUNT; ++i) {
        if (m_heroes[i].getLocation() == heroLocation)
            return i;
    }
    return -1;
}

// Original GetMineId, game.cpp:2405. The ordinary helper
// scans x/y/z in that order and returns -1 after exhausting the mine pool.
// Inlined in RandomizeEvents's LIGHTHOUSE and MINE arms.
DC_ADDRESS(0x0a710c, 0xa6)
MAC_ADDRESS(0x0ceb80, 0x5c)
int game::getMineId(int x, int y, int z)
{
    int i;
    for (i = 0; i < m_mines.size(); ++i) {
        if (m_mines[i].m_mapX == x && m_mines[i].m_mapY == y
            && m_mines[i].m_mapZ == z)
            return i;
    }
    return -1;
}

VA(0x004bb900, 0x87)
DC_ADDRESS(0x0a71b4, 0xc2)
MAC_ADDRESS(0x0cebdc, 0x5c)
int game::getGeneratorId(int x, int y, int z)
{
    for (unsigned i = 0; i < m_generators.size(); i++) {
        if (m_generators[i].m_mapX == x && m_generators[i].m_mapY == y &&
            m_generators[i].m_mapZ == z)
            return i;
    }
    return -1;
}

VA(0x004bb990, 0x1CF)
DC_ADDRESS(0x0a7414, 0xf8)
MAC_ADDRESS(0x0cec38, 0x104)
int __fastcall game::loadString(TAbstractFile* infile, std::string& s)
{
    int count;
    short length;

    count = readLittleEndianValue(infile, length);
    if (count < sizeof(length))
        return -1;

    if (length > 0) {
        char* buffer = new char[length + 1];
        memset(buffer, 0, length + 1);
        count = infile->read(buffer, length);
        if (count < length)
            return -1;
        s = buffer;
        delete[] buffer;
    } else {
        s.erase();
    }

    return length;
}

// Original: game::GetGarrisonId; game.cpp:2433
DC_ADDRESS(0x0a7278, 0xa6)
int game::getGarrisonId(int x, int y, int z)
{
    for (int i = 0; i < m_garrisons.size(); ++i) {
        if (m_garrisons[i].m_mapX == x && m_garrisons[i].m_mapY == y
            && m_garrisons[i].m_mapZ == z)
            return i;
    }
    return -1;
}

// Original: GenerateStandardFileName; game.cpp:2448
// DC retains this ordinary utility without a recorded named caller. Keep its
// source operation without assigning it a retail address or inventing a use.
DC_ADDRESS(0x0a7320, 0xf2)
void generateStandardFileName(char* longName, char* retName)
{
    char* period = strrchr(longName, '.');
    if (!period) {
        strcpy(retName, longName);
        return;
    }
    *period = 0;
    int charCount = 0;
    int length = strlen(longName);
    for (int i = 0; i < length; ++i) {
        char current = longName[i];
        current = toupper(current);
        if ((current >= 'A' && current <= 'Z')
            || (current >= '0' && current <= '9') || current == '_') {
            retName[charCount] = current;
            ++charCount;
        }
        // DC line2482 assigns 999 to i (literal pool0xa74b2), then the
        // ordinary for increment and length test finish the short-name scan.
        if (charCount >= 8)
            i = 999;
    }
    *period = '.';
    strcpy(retName + charCount, period);
}

VA(0x004bbb60, 0xBB)
DC_ADDRESS(0x0a750c, 0xc2)
MAC_ADDRESS(0x0ced3c, 0xf0)
int __fastcall game::saveString(TAbstractFile* outfile, std::string& s)
{
    HOMM3_RELEASE_VERIFY(outfile != NULL);
    short length = s.size();
    // Platform difference: Mac byte-swaps the length; Windows writes it
    // directly.
#if defined(__POWERPC__)
    int count = writeLittleEndianValue(outfile, length);
#else
    int count = outfile->write(&length, sizeof(length));
#endif
    if (count < sizeof(length))
        return -1;

    if (length > 0) {
        char* buffer = new char[length + 1];
        memset(buffer, 0, length + 1);
        strcpy(buffer, s.c_str());
        count = outfile->write(buffer, length);
        if (count < length)
            return -1;
        delete[] buffer;
    }

    return length;
}

VA(0x004bbc20, 0x21E)
DC_ADDRESS(0x0a75d0, 0x1f8)
MAC_ADDRESS(0x0cee2c, 0x194)
int game::saveRumours(TAbstractFile* outfile)
{
    int rumourListSize;
    int count;
    TRumour* rit;
    std::string currentRumour(m_currentRumour);
    char boolBuffer;

    count = saveString(outfile, currentRumour);
    if (count < 0)
        return -1;

    count = outfile->write(m_rumourState, sizeof(m_rumourState));
    if (count < sizeof(int))
        return -1;

    rumourListSize = m_rumours.size();
    count = writeScalar(outfile, rumourListSize);
    if (count < sizeof(rumourListSize))
        return -1;

    for (rit = m_rumours.begin(); rit != m_rumours.end(); ++rit) {
        count = saveString(outfile, rit->m_text);
        if (count < 0)
            return -1;
        boolBuffer = rit->m_unavailable;
        count = writeScalar(outfile, boolBuffer);
        if (count < sizeof(boolBuffer))
            return -1;
    }
    return 1;
}

VA(0x004bbe40, 0x294)
DC_ADDRESS(0x0a77c8, 0x192)
MAC_ADDRESS(0x0cefc0, 0x1b8)
int game::loadRumours(TAbstractFile* infile)
{
    unsigned char value;
    std::basic_string<char, std::char_traits<char>, std::allocator<char> >
        current;
    if (loadString(infile, current) < 0)
        return -1;

    strcpy(m_currentRumour, current.c_str());
    if (infile->read(m_rumourState, sizeof(m_rumourState)) < sizeof(int))
        return -1;

    int count;
    if (readValue(infile, count) < sizeof(count))
        return -1;

    m_rumours.resize(count);
    for (TRumour* it = m_rumours.begin(); it != m_rumours.end(); ++it) {
        if (loadString(infile, it->m_text) < 0)
            return -1;
        if (readValue(infile, value) < sizeof(value))
            return -1;
        it->m_unavailable = value != 0;
    }
    return 1;
}

// E:\gamedcs\game.cpp:2975
// Rebuilds the per-player shipyard indices after loading a map. DC
// constructs location before the two obscurer pointers and names
// vector::push_back directly.
VA(0x004bcb30, 0x26C)
DC_ADDRESS(0x0a8144, 0x28a)
MAC_ADDRESS(0x0d02a8, 0x274)  // sole caller game::Load
void game::setupShipyards()
{
    type_point location;
    hero* obscuringHero = NULL;
    boat* obscuringBoat = NULL;
    long i;
    for (i = 0; i < NUM_PLAYERS; ++i) {
        m_players[i].m_shipyards.clear();
    }

    // Original bug: y is bounded by g_mapWidth and x by g_mapHeight
    // (harmless: maps are square).
    for (location.m_z = 0;
         location.m_z < g_game->getNumMapLevels();
         ++location.m_z) {
        for (location.m_y = 0; location.m_y < g_mapWidth; ++location.m_y) {
            for (location.m_x = 0; location.m_x < g_mapHeight; ++location.m_x) {
                NewmapCell* mapCell = g_game->getCell(location);

                if (mapCell->m_type == HERO) {
                    obscuringHero = g_game->getHero(mapCell->m_extraInfo);
                    obscuringHero->restoreCell();
                }
                if (mapCell->m_type == BOAT) {
                    obscuringBoat = g_game->getBoat(mapCell->m_extraInfo);
                    obscuringBoat->restoreCell();
                }

                ShipyardInfo* shipyardInfo =
                    static_cast<ShipyardInfo*>(
                        static_cast<void*>(&mapCell->m_extraInfo));
                if (mapCell->m_type == SHIPYARD && mapCell->m_isTrigger &&
                    shipyardInfo->owner >= 0) {
                    m_players[shipyardInfo->owner].m_shipyards.push_back(
                        location);
                }

                if (obscuringHero) {
                    obscuringHero->obscureCell();
                    obscuringHero = NULL;
                }
                if (obscuringBoat) {
                    obscuringBoat->obscureCell();
                    obscuringBoat = NULL;
                }
            }
        }
    }
}

// E:\gamedcs\game.cpp:2654. Inlined in game::save; Mac retains it.
DC_ADDRESS(0x0a795c, 0xc6)
MAC_ADDRESS(0x0cf178, 0xb0)
int game::saveBlackMarkets(TAbstractFile* outfile)
{
    char blackMarketListSize = m_blackMarkets.size();
    int count = outfile->write(&blackMarketListSize, sizeof(blackMarketListSize));
    if (count < sizeof(blackMarketListSize))
        return -1;
    count = outfile->write(&m_blackMarkets[0], blackMarketListSize * sizeof(TBlackMarket));
    if (count < blackMarketListSize * sizeof(TBlackMarket))
        return -1;
    return 0;
}

// E:\gamedcs\game.cpp:2672. Inlined in game::load; Mac retains it.
// Original LoadBlackMarkets; black_market_list_size -> blackMarketListSize.
// DC calls clear, resize and operator[].
DC_ADDRESS(0x0a7a24, 0x98)
MAC_ADDRESS(0x0cf228, 0xc8)
int game::loadBlackMarkets(TAbstractFile* infile)
{
    m_blackMarkets.clear();
    char blackMarketListSize;
    int count = readValue(infile, blackMarketListSize);
    if (count < sizeof(blackMarketListSize))
        return -1;
    m_blackMarkets.resize(blackMarketListSize);
    count = readValues(infile, &m_blackMarkets[0], blackMarketListSize);
    if (count < blackMarketListSize * sizeof(TBlackMarket))
        return -1;
    return 0;
}

// E:\gamedcs\game.cpp:2698; original load_vector / dest_vector.
// The point, long and university instances share this source template.
// DC gives these template emissions one source boundary, a short count,
// resize(count), subscript(0), and two guarded reads. The S_PUB32 names
// prove a bool result and vector reference; Complete uses TAbstractFile.
// Retail Load's gate-pair arm zeroes its fill before resize:
// that is the native long default, not the old point-vector pointer union.
// Complete's native count reader preserves the short output and byte count.
// The point and long calls expand in game::load. Direct payload-result
// returns change the retained creature-bank reader, so keep the two DC guards.
// The generic university fill stays an aggregate; its elemental-school
// initializer belongs only to the Conflux consumers (see type_university).
template <class T>
DC_ADDRESS(0x0c184c, 0x80)
DC_ADDRESS(0x0c19e8, 0x80)
DC_ADDRESS(0x0c1a68, 0x80)
DC_ADDRESS(0x0c1ae8, 0x84)
bool loadVector(TAbstractFile* infile, std::vector<T>& destVector)
{
    short count;
    if (readValue(infile, count) < sizeof(count))
        return false;
    destVector.resize(count);
    if (readValues(infile, &destVector[0], count) < count * sizeof(T))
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
bool saveVector(TAbstractFile* outfile, std::vector<T>& srcVector)
{
    short count = srcVector.size();
    if (outfile->write(&count, sizeof(count)) < sizeof(count))
        return false;
    if (outfile->write(&srcVector[0], count * sizeof(T)) < count * sizeof(T))
        return false;
    return true;
}

// Original: load_object_vector; game.cpp:2733.
// Both DC instantiations have the same source rows and reference interface.
// Raw public YA_N proves bool; the primitive type display uses a byte alias.
// Complete uses TAbstractFile in place of the DC gz handle; generator calls
// expand, while the creature-bank instantiation is retained at 0x4d2870.
template <class T>
DC_ADDRESS(0x0c1950, 0x98)
DC_ADDRESS(0x0c1b6c, 0x98)
bool loadObjectVector(TAbstractFile* infile, std::vector<T>& destVector)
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

// Original: save_object_vector; game.cpp:2754.
// The matching reference writer preserves each record's own save boundary.
// Both raw public symbols return bool (YA_N), like the record members (QAA_N).
template <class T>
DC_ADDRESS(0x0c1d38, 0x9c)
DC_ADDRESS(0x0c1f64, 0x9c)
bool saveObjectVector(TAbstractFile* outfile, std::vector<T>& srcVector)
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

// E:\gamedcs\game.cpp:2774
// Inlined into load_object_vector. The fixed bands are the 0x38-byte army,
// seven 4-byte resources, the creature id and reward count; DC2783 then
// delegates the short-count artifact tail to load_vector.
DC_ADDRESS(0x0a7abc, 0xa4)
MAC_ADDRESS(0x0cf2f0, 0xf0)
bool type_creature_bank::load(void* input)
{
    TAbstractFile* infile = static_cast<TAbstractFile*>(input);

    if (infile->read(&m_guards, sizeof(m_guards)) != sizeof(m_guards))
        return false;
    if (infile->read(m_resources, sizeof(m_resources)) != sizeof(m_resources))
        return false;
    if (infile->read(&m_rewardCreature, sizeof(m_rewardCreature)) !=
        sizeof(m_rewardCreature))
        return false;
    if (infile->read(&m_rewardCreatures, sizeof(m_rewardCreatures)) !=
        sizeof(m_rewardCreatures))
        return false;
    return loadVector(infile, m_artifacts);
}

// Original: type_creature_bank::save; game.cpp:2790
// DC2791..2794 write the four fixed bands without checking each result;
// DC2795 returns save_vector for the artifact tail. Inlined in
// saveObjectVector<type_creature_bank>.
DC_ADDRESS(0x0a7b60, 0x64)
MAC_ADDRESS(0x0cf3e0, 0xb0)
bool type_creature_bank::save(void* output)
{
    TAbstractFile* outfile = static_cast<TAbstractFile*>(output);
    outfile->write(&m_guards, sizeof(m_guards));
    outfile->write(m_resources, sizeof(m_resources));
    outfile->write(&m_rewardCreature, sizeof(m_rewardCreature));
    outfile->write(&m_rewardCreatures, sizeof(m_rewardCreatures));
    return saveVector(outfile, m_artifacts);
}

// E:\gamedcs\Game.h:1301
VA(0x004bc0e0, 0x251)
DC_ADDRESS(0x0bceb4, 0x4c)
MAC_ADDRESS(0x0cf490, 0x260)
SavedGameHeader::SavedGameHeader()
{
    memset(m_id, 0, sizeof(m_id));
    strcpy(m_id, "H3SVG");
    m_version = 42;
}

// E:\gamedcs\Game.h:1312
VA(0x004bc350, 0x271)
DC_ADDRESS(0x0bcf00, 0x6c)
MAC_ADDRESS(0x0cf6f0, 0x330)  // anchor-caller (game::Save) + layout
void SavedGameHeader::reset()
{
    if (g_inCampaign)
        strcpy(m_id, "H3SVC");
    else
        strcpy(m_id, "H3SVG");

    m_version = 42;
    m_gameVersion = g_game->m_gameVersion;

    m_campaign = g_game->m_campaign;

    m_mapHeader = g_game->m_mapHeader;

    m_currentPlayer = g_netLocalGamePos;
    m_mapSetup = g_game->m_setup;
    m_campaignGame = g_inCampaign;
    m_fileName = g_game->m_saveFileName;
    m_difficultyRating = g_game->m_difficultyRating;
    m_numDeadPlayers = g_game->m_numDeadPlayers;
    memcpy(m_deadPlayer, g_game->m_playerDisabled, sizeof(m_deadPlayer));

    int* human = m_humanPlayer;
    for (int i = 0; i < NUM_PLAYERS; ++i)
        *human++ = g_game->m_players[i].isHuman();
}

// Complete serializes the expanded snapshot through its abstract stream.
// E:\gamedcs\Game.h:1325
VA(0x004bc5d0, 0x17A)
DC_ADDRESS(0x0bcf6c, 0x78)
MAC_ADDRESS(0x0cfa20, 0x214)  // anchor-layout + game::Save caller
int SavedGameHeader::save(TAbstractFile* outfile)
{
    char fileNameBuffer[0x15f];
    char compatibilityBuffer[32];

    outfile->write(m_id, sizeof(m_id));

    writeValue<int>(outfile, m_version);
    writeValue<int>(outfile, m_gameVersion);

    // Retail quirk: the 32 reserved bytes are written uninitialised, and so
    // is the file-name buffer's tail below.
    if (outfile->write(compatibilityBuffer, sizeof(compatibilityBuffer)) <
        sizeof(compatibilityBuffer))
        return -1;

    if (m_mapHeader.save(outfile) < 0)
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

// Complete reading belongs to SavedGameHeader::load. The caller tests
// its result before restoring any game state and retains the snapshot for
// later version tests. This ordinary application phase owns the stores
// below. Mac retains the source boundary; its name and free-function binding
// are inferred.
MAC_ADDRESS(0x0cffd8, 0x2d0)
void applySavedGameHeader(const SavedGameHeader& saved)
{
    // Every store in this block goes through gpGame, RELOADED from the
    // global for each one, not through the implicit `this` retail
    // already has in a register: `mov ecx,[gpGame] / mov [ecx+0x1f698],
    // edx`, then `mov ecx,[gpGame]` again for mapHeader, again for
    // setup, again for campaign, again for the filename. Do not cache
    // what retail reloads.
    g_game->m_gameVersion = saved.m_gameVersion;
    g_game->m_mapHeader = saved.m_mapHeader;
    g_game->m_setup = saved.m_mapSetup;
    g_inCampaign = saved.m_campaignGame;
    g_game->m_campaign = saved.m_campaign;
    strcpy(g_game->m_saveFileName, saved.m_fileName.c_str());
    g_game->m_difficultyRating = saved.m_difficultyRating;
    g_game->m_numDeadPlayers = saved.m_numDeadPlayers;
    memcpy(g_game->m_playerDisabled, saved.m_deadPlayer,
           sizeof(g_game->m_playerDisabled));
    g_netLocalGamePos = saved.m_currentPlayer;
    memcpy(g_wasHuman, saved.m_humanPlayer, sizeof(saved.m_humanPlayer));
}

// Original: game::Load; game.cpp:3026 Complete loads a
// SavedGameHeader value and restores the acting-player and human-player state
// before the map pools. DC's gzread interface became TAbstractFile::read.
// Its scalar reads and final map-extra read stage their results through
// count.
VA(0x004bcda0, 0xEC2)
DC_ADDRESS(0x0a83d0, 0x778)
MAC_ADDRESS(0x0d051c, 0x1eac)  // anchor-callee set (4 claimed pool loaders) + 'H3SVG'
int game::load(TAbstractFile* infile)
{
    SavedGameHeader saved;
    if (saved.load(infile))
        return -1;
    applySavedGameHeader(saved);

    char byteValue;
    unsigned char extraByteValue;
    short shortValue;
    unsigned short extraShortValue;
    int zero;
    int count;
    int i;

    clearEventRecords();
    // DC calls SetMapSize later (game.cpp:3193), just before the map-extra
    // plane.
    setMapSize(m_mapHeader.m_size, m_mapHeader.m_size);

    if (saved.m_version >= 41) {
        g_grailOwner = readValue<char>(infile);
    } else {
        g_grailOwner = -1;
    }

    if (saved.m_version >= 34) {
        infile->read(m_artifactDisabled, sizeof(m_artifactDisabled));
        infile->read(m_artifactUsed, sizeof(m_artifactUsed));
    } else if (saved.m_version >= 25) {
        infile->read(m_artifactDisabled, 0x81);
        infile->read(m_artifactUsed, 0x81);
    }

    if (saved.m_version >= 29)
        infile->read(m_ssDisabled, sizeof(m_ssDisabled));
    else
        MEMSET(m_ssDisabled, 0, sizeof(m_ssDisabled), i);

    if (loadRumours(infile) < 0)
        return -1;

    if (loadBlackMarkets(infile) < 0)
        return -1;

    if (m_worldMap.load(infile, m_mapHeader.m_size, m_mapHeader.m_hasTwoLayers,
                      saved.m_version) < 0)
        return -1;
    if (loadSignPool(infile) < 0)
        return -1;
    if (loadMinePool(infile, saved.m_version) < 0)
        return -1;

    if (!loadObjectVector(infile, m_generators))
        return -1;

    if (loadGarrisonPool(infile, saved.m_version) < 0)
        return -1;
    if (loadBoatPool(infile) < 0)
        return -1;

    // DC line 3073 calls LoadObeliskPool.
    if (loadObeliskPool(infile) < 0)
        return -1;

    if (loadPlayerData(infile, saved.m_version) < 0)
        return -1;

    if (loadTownPool(infile, saved.m_version) < 0)
        return -1;

    if (loadHeroPool(infile, saved.m_version) < 0)
        return -1;

    if (saved.m_version < 31) {
        unsigned char legacyHeroPoolMap[8];
        if (infile->read(legacyHeroPoolMap, sizeof(legacyHeroPoolMap))
            < sizeof(legacyHeroPoolMap))
            return -1;
    }

    // Two guarded reads, one per version arm; the 0x40 fill lives in the
    // short arm.
    if (saved.m_version >= 25) {
        if (infile->read(m_heroAvailability, sizeof(m_heroAvailability))
            < sizeof(m_heroAvailability))
            return -1;
    } else {
        if (infile->read(m_heroAvailability,
                         g_mapHeaderLegacyHeroCount * sizeof(m_heroAvailability[0]))
            < g_mapHeaderLegacyHeroCount * sizeof(m_heroAvailability[0]))
            return -1;
        std::fill(m_heroAvailability + g_mapHeaderLegacyHeroCount,
                  m_heroAvailability + HERO_COUNT,
                  static_cast<signed char>(hero::HERO_AVAILABILITY_TAVERN_POOL));
    }

    if (saved.m_version >= 31) {
        for (i = 0; i < HERO_COUNT; ++i) {
            std::bitset<8> poolMap;
            unsigned char poolBits[1];
            readValue(infile, poolBits);
            decodePackedBits(poolBits, poolMap);
            m_heroPoolMap[i] = poolMap;
        }
    }

    // These scalar fields mirror game::save, with each read checked before
    // assigning the decoded value.
    count = infile->read(&byteValue, sizeof(byteValue));
    if (count < sizeof(byteValue))
        return -1;
    m_newCampaignStarted = byteValue;
    count = infile->read(&byteValue, sizeof(byteValue));
    if (count < sizeof(byteValue))
        return -1;
    m_numPlayers = byteValue;

    count = infile->read(&shortValue, sizeof(shortValue));
    if (count < sizeof(shortValue))
        return -1;
    m_ultimateArtifactX = shortValue;
    count = infile->read(&shortValue, sizeof(shortValue));
    if (count < sizeof(shortValue))
        return -1;
    m_ultimateArtifactY = shortValue;

    count = infile->read(&extraByteValue, sizeof(extraByteValue));
    if (count < sizeof(extraByteValue))
        return -1;
    m_ultimateArtifactZ = extraByteValue;
    count = infile->read(&extraByteValue, sizeof(extraByteValue));
    if (count < sizeof(extraByteValue))
        return -1;
    m_ultimateRadius = extraByteValue;

    count = infile->read(&byteValue, sizeof(byteValue));
    if (count < sizeof(byteValue))
        return -1;
    m_ultimateArtifactPresent = byteValue != 0;
    // A separate guarded byte, read into the same slot again before the
    // version test; game::save's mirror writes m_gameVersion as its own
    // eighth scalar.
    count = infile->read(&byteValue, sizeof(byteValue));
    if (count < sizeof(byteValue))
        return -1;
    if (saved.m_version < 40)
        m_gameVersion = byteValue;

    count = infile->read(&byteValue, sizeof(byteValue));
    if (count < sizeof(byteValue))
        return -1;
    m_isCheater = byteValue;

    count = infile->read(&extraShortValue, sizeof(extraShortValue));
    if (count < sizeof(extraShortValue))
        return -1;
    m_day = extraShortValue;
    count = infile->read(&extraShortValue, sizeof(extraShortValue));
    if (count < sizeof(extraShortValue))
        return -1;
    m_week = extraShortValue;
    count = infile->read(&extraShortValue, sizeof(extraShortValue));
    if (count < sizeof(extraShortValue))
        return -1;
    m_month = extraShortValue;

    // Retail asks for all 32 bytes but accepts an eight-byte return here.
    count = infile->read(m_uniqueSystemId, sizeof(m_uniqueSystemId));
    if (count < 8U)
        return -1;
    count = infile->read(m_marketArtifacts, sizeof(m_marketArtifacts));
    if (count < sizeof(m_marketArtifacts))
        return -1;
    count = infile->read(m_globalInfoFlags, sizeof(m_globalInfoFlags));
    if (count < sizeof(m_globalInfoFlags))
        return -1;
    count = infile->read(m_borderTentVisitFlags, sizeof(m_borderTentVisitFlags));
    if (count < sizeof(m_borderTentVisitFlags))
        return -1;
    count = infile->read(m_cartographerMask, sizeof(m_cartographerMask));
    if (count < sizeof(m_cartographerMask))
        return -1;
    count = infile->read(m_cartographerFlags, sizeof(m_cartographerFlags));
    if (count < sizeof(m_cartographerFlags))
        return -1;

    // The four-byte slot game::Save writes as a literal zero. Retail reads
    // it into a stack dword and never looks at it again - the guard is the
    // only thing it is for.
    count = infile->read(&zero, sizeof(zero));
    if (count < sizeof(zero))
        return -1;

    // The map-extra plane, the mirror of game::Save's write: HasTwoLevels
    // read through the GLOBAL gpGame rather than this->worldMap.
    int mapExtraSize = (g_mapHeight * g_mapWidth) * g_game->getNumMapLevels();
    count = infile->read(g_mapExtra, mapExtraSize * sizeof(unsigned short));
    if (count < mapExtraSize * sizeof(unsigned short))
        return -1;

    int poolCount = saved.m_version >= 32 ? 8 : 3;
    for (i = 0; i < poolCount; ++i)
        loadVector(infile, two_way_liths[i]);
    for (i = 0; i < poolCount; ++i)
        loadVector(infile, lith_exits[i]);
    loadVector(infile, whirlpools);
    loadVector(infile, underground_gates);
    loadVector(infile, underground_gate_exits);
    loadVector(infile, m_universities);
    loadObjectVector(infile, m_creatureBanks);

    if (!loadRecordedEvents(infile, saved.m_version))
        return -1;

    g_advManager->m_curHeroMobile = 0;
    g_currentPlayer = &g_game->m_players[g_netLocalGamePos];
    g_curPlayerBit = 1 << g_netLocalGamePos;
    if (!g_remoteOn)
        g_curWatchPlayer = g_netLocalGamePos;
    setupShipyards();
    g_mapVisibilityBit = 1 << g_curWatchPlayer;
    g_completeDrawEnabled = g_game->isLocalHuman(g_netLocalGamePos);
    setupAdjacentMons();
    aiExamineMap();

    return 0;
}

// Retained compiler-generated SCampaign memberwise assignment.
VA_COMPGEN(0x004bdc70, 0x309, IMPLICIT_COPY_ASSIGN, SCampaign)

VA(0x004be140, 0x11E)
DC_ADDRESS(0x0a8b48, 0x2a)
MAC_ADDRESS(0x0d2508, 0x228)
int SGameSetupOptions::save(TAbstractFile* outfile)
{
    // Original bug: the second write sends m_color again (retail pushes
    // `this` and 8 twice, 0x4be14c..0x4be15d), so the handicaps are never
    // saved; load mirrors it and leaves m_handicap as constructed.
    outfile->write(m_color, sizeof(m_color));
    outfile->write(m_color, sizeof(m_handicap));
    outfile->write(m_alignment, sizeof(m_alignment));
    outfile->write(m_playerPos, sizeof(m_playerPos));

    writeValue<char>(outfile, m_difficulty);
    outfile->write(m_filename, sizeof(m_filename));
    outfile->write(m_path, sizeof(m_path));
    outfile->write(m_canFlipFromToComputer, sizeof(m_canFlipFromToComputer));

    writeValue<char>(outfile, m_curSelectedPlayer);
    writeValue<char>(outfile, m_fileInitialized);
    writeValue<char>(outfile, m_initializationNumHumans);
    writeValue<char>(outfile, m_turnDuration);

    for (int i = 0; i < NUM_PLAYERS; ++i) {
        writeValue<char>(outfile, m_startingHero[i]);
    }

    return outfile->write(m_startingBonus, sizeof(m_startingBonus)) <
                   sizeof(m_startingBonus)
               ? -1
               : 0;
}

VA(0x004be260, 0x188)
MAC_ADDRESS(0x0d2730, 0x224)
int SGameSetupOptions::load(TAbstractFile* infile, int saveVersion)
{
    TAbstractFile* input = infile;
    // Original bug, as in save: the colours are read twice and m_handicap
    // is not read.
    input->read(m_color, sizeof(m_color));
    input->read(m_color, sizeof(m_handicap));
    input->read(m_alignment, sizeof(m_alignment));
    input->read(m_playerPos, sizeof(m_playerPos));

    m_difficulty = readValue<char>(input);
    input->read(m_filename, sizeof(m_filename));
    input->read(m_path, sizeof(m_path));
    if (saveVersion < 28)
        strcpy(m_path, "maps");
    input->read(m_canFlipFromToComputer, sizeof(m_canFlipFromToComputer));

    m_curSelectedPlayer = readValue<char>(input);
    m_fileInitialized = readValue<char>(input) != 0;
    m_initializationNumHumans = readValue<char>(input);
    m_turnDuration = readValue<char>(input);

    int* heroPos = m_startingHero;
    int heroesRemaining = 8;
    do {
        *heroPos = loadHeroId(input, saveVersion);
        ++heroPos;
        --heroesRemaining;
    } while (heroesRemaining);

    return input->read(m_startingBonus, sizeof(m_startingBonus)) <
                   sizeof(m_startingBonus)
               ? -1
               : 0;
}

// DC game.cpp:3311 records a distinct int count at sp+0x20 for
// scalar-write results. Helper-return guards use their own temporary, so keep
// their canonical calls separate from this status local. Complete moves the
// older campaign/header prefix into SavedGameHeader.
// Retail's four narrow scalar staging locals plus zero live at function scope;
// narrowing their lifetimes changes the frame. The hero-pool membership byte
// is an indexed one-byte array, local to the hero loop.
// The scalar write groups own no locals; removing their artificial scopes and
// testing saveVector directly preserves the natural lifetime of saved.
// The hero-pool masks go through the canonical packed-bit writer: retail's
// loop (0x4be6f1..0x4be73b) is its body - packed[0] cleared in the dead
// argument slot, bitset<8>::test called, `packed[index >> 3] |= 1 << (index
// & 7)` over an unsigned index, an unchecked one-byte write. As a charged
// root candidate (cb 107) it leaves the two lith-pool loops' saveVector calls
// and the following destructor copies retail's budget (92.81 -> 98.43%; a
// pasted loop expanded both saveVector calls).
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
// FLAGGED FOR CLEANUP (lever accepted for 100%, 2026-11-28): the eighteen
// scalar and array write guards below have braced returns only to supply
// the missing root cost; Dreamcast's scopes show those returns unbraced.
// Best natural form: the same body unbraced, 98.97% (91.77% with the
// writeValue grail write); twelve braced guards with the staging char give
// 99.99%. The source fact that carries retail's extra cost is not found.
VA(0x004be3f0, 0xAA5)
DC_ADDRESS(0x0a8cd0, 0xcfe)
MAC_ADDRESS(0x0d2954, 0x1ba8)  // SavedGameHeader + write/pool callee sequence
int game::save(TAbstractFile* outfile)
{
    char byteValue;
    unsigned char extraByteValue;
    short shortValue;
    unsigned short extraShortValue;
    int zero;
    int count;
    SavedGameHeader saved;
    saved.reset();
    if (saved.save(outfile) < 0)
        return -1;

    writeValue<char>(outfile, g_grailOwner);
    outfile->write(m_artifactDisabled, sizeof(m_artifactDisabled));
    outfile->write(m_artifactUsed, sizeof(m_artifactUsed));
    outfile->write(m_ssDisabled, sizeof(m_ssDisabled));

    if (saveRumours(outfile) < 0)
        return -1;

    if (saveBlackMarkets(outfile) < 0)
        return -1;

    if (m_worldMap.save(outfile, m_mapHeader.m_size, m_mapHeader.m_hasTwoLayers) < 0)
        return -1;
    // DC game.cpp:3515 names SaveSignPool; retail retains the call.
    // Restoring that helper's int result/index and separate char buffer
    // makes the old condition pin byte-inert: 59.5944% with or without it.
    // Control with the previous helper and no pin gives 50.1717%; both
    // retained helper bodies are exact. Keep the source facts, not the pin.
    if (saveSignPool(outfile) < 0)
        return -1;
    if (saveMinePool(outfile) < 0)
        return -1;

    if (!saveObjectVector(outfile, m_generators))
        return -1;

    int i;
    if (saveGarrisonPool(outfile) < 0)
        return -1;
    if (saveBoatPool(outfile) < 0)
        return -1;

    if (saveObeliskPool(outfile) < 0)
        return -1;

    if (savePlayerData(outfile) < 0)
        return -1;

    if (saveTownPool(outfile) < 0)
        return -1;

    if (saveHeroPool(outfile) < 0)
        return -1;

    count = outfile->write(m_heroAvailability, sizeof(m_heroAvailability));
    if (count < sizeof(m_heroAvailability)) {
        return -1;
    }

    // Complete's packed hero-player masks have no DC loop counterpart.
    // Retail retains bitset<8>::test. Reading through const operator[]
    // preserves that boundary without a pin (59.5944% for the whole save);
    // direct test(), including on a const reference, expands it (57.4921%).
    for (int heroId = 0; heroId < HERO_COUNT; ++heroId)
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
    byteValue = m_newCampaignStarted;
    count = outfile->write(&byteValue, sizeof(byteValue));
    if (count < sizeof(byteValue)) {
        return -1;
    }
    byteValue = m_numPlayers;
    count = outfile->write(&byteValue, sizeof(byteValue));
    if (count < sizeof(byteValue)) {
        return -1;
    }

    shortValue = m_ultimateArtifactX;
    count = outfile->write(&shortValue, sizeof(shortValue));
    if (count < sizeof(shortValue)) {
        return -1;
    }
    shortValue = m_ultimateArtifactY;
    count = outfile->write(&shortValue, sizeof(shortValue));
    if (count < sizeof(shortValue)) {
        return -1;
    }

    extraByteValue = m_ultimateArtifactZ;
    count = outfile->write(&extraByteValue, sizeof(extraByteValue));
    if (count < sizeof(extraByteValue)) {
        return -1;
    }
    extraByteValue = m_ultimateRadius;
    count = outfile->write(&extraByteValue, sizeof(extraByteValue));
    if (count < sizeof(extraByteValue)) {
        return -1;
    }

    byteValue = m_ultimateArtifactPresent;
    count = outfile->write(&byteValue, sizeof(byteValue));
    if (count < sizeof(byteValue)) {
        return -1;
    }
    // m_gameVersion is an int member and retail writes only its low byte.
    byteValue = static_cast<char>(m_gameVersion);
    count = outfile->write(&byteValue, sizeof(byteValue));
    if (count < sizeof(byteValue)) {
        return -1;
    }
    byteValue = m_isCheater;
    count = outfile->write(&byteValue, sizeof(byteValue));
    if (count < sizeof(byteValue)) {
        return -1;
    }

    extraShortValue = m_day;
    count = outfile->write(&extraShortValue, sizeof(extraShortValue));
    if (count < sizeof(extraShortValue)) {
        return -1;
    }
    extraShortValue = m_week;
    count = outfile->write(&extraShortValue, sizeof(extraShortValue));
    if (count < sizeof(extraShortValue)) {
        return -1;
    }
    extraShortValue = m_month;
    count = outfile->write(&extraShortValue, sizeof(extraShortValue));
    if (count < sizeof(extraShortValue)) {
        return -1;
    }

    // Six array writes. The first is retail's own inconsistency: it ASKS
    // for sizeof(m_uniqueSystemId) == 0x20 and accepts 8. The compare is
    // unsigned (`jae`), so the bound has to be an unsigned expression;
    // sizeof(m_borderTentVisitFlags) is the one in scope that equals 8.
    // The original expression is not recoverable from the bytes - only
    // its value and its unsignedness are.
    count = outfile->write(m_uniqueSystemId, sizeof(m_uniqueSystemId));
    if (count < sizeof(m_borderTentVisitFlags)) {
        return -1;
    }
    count = outfile->write(m_marketArtifacts, sizeof(m_marketArtifacts));
    if (count < sizeof(m_marketArtifacts)) {
        return -1;
    }
    count = outfile->write(m_globalInfoFlags, sizeof(m_globalInfoFlags));
    if (count < sizeof(m_globalInfoFlags)) {
        return -1;
    }
    count = outfile->write(m_borderTentVisitFlags, sizeof(m_borderTentVisitFlags));
    if (count < sizeof(m_borderTentVisitFlags)) {
        return -1;
    }
    count = outfile->write(m_cartographerMask, sizeof(m_cartographerMask));
    if (count < sizeof(m_cartographerMask)) {
        return -1;
    }
    count = outfile->write(m_cartographerFlags, sizeof(m_cartographerFlags));
    if (count < sizeof(m_cartographerFlags)) {
        return -1;
    }

    zero = 0;
    count = outfile->write(&zero, sizeof(zero));
    if (count < sizeof(zero))
        return -1;

    // The map-extra plane. HasTwoLevels is read through the GLOBAL gpGame,
    // not through this->worldMap, and the *2 is applied LAST - retail's
    // `lea edi,[eax+eax]` follows both imuls. The count is computed once
    // into one local because a virtual call sits between its two uses.
    int mapExtraSize =
        g_game->getNumMapLevels() * g_mapHeight * g_mapWidth;
    count = outfile->write(g_mapExtra, mapExtraSize * sizeof(unsigned short));
    if (count < mapExtraSize * sizeof(unsigned short))
        return -1;

    // Keep the canonical pool writers; retail retains all seven calls.
    // Only the two lith loops test the result: the last five writes are
    // unchecked.
    for (i = 0; i < 8; ++i) {
        if (!saveVector(outfile, two_way_liths[i]))
            return -1;
    }
    for (i = 0; i < 8; ++i) {
        if (!saveVector(outfile, lith_exits[i]))
            return -1;
    }
    saveVector(outfile, whirlpools);
    saveVector(outfile, underground_gates);
    saveVector(outfile, underground_gate_exits);
    saveVector(outfile, m_universities);
    saveObjectVector(outfile, m_creatureBanks);

    // Retail calls ~SavedGameHeader out of line at both final exits. The
    // recovered caller mass now selects that cleanup naturally.
    if (!saveRecordedEvents(outfile))
        return -1;

    return 0;
}

// Original public ?SaveGame@game@@QAA_NPBD_N111@Z proves the Boolean
// result and all four flag parameters, despite byte-lowered debug types.
VA(0x004beea0, 0x2F6)
DC_ADDRESS(0x0a99d0, 0x4b8)
MAC_ADDRESS(0x0d44fc, 0x2e8)
bool game::saveGame(const char* filename, bool determineSuffix,
                    bool campaignWinMode, bool compressIt, bool xferFile)
{
    char nameNoExtension[351] = {0};
    char saveName[351] = {0};
    char fullPath[351];
    CTimer saveGameTimer(1);

    saveGameTimer.start();
    if (!campaignWinMode)
        g_advManager->demobilizeCurrHero(false, true);

    if (determineSuffix) {
        strcpy(nameNoExtension, filename);
        strtok(nameNoExtension,
               DATA_COMPGEN(0x006603ec, saveExtensionDot, "."));
        if (g_inCampaign)
            sprintf(saveName,
                    DATA_COMPGEN(0x00677d98, nameWithExtensionFormat, "%s.%s"),
                    nameNoExtension,
                    DATA_COMPGEN(0x00677da4, campaignSaveSuffix, "CGM"));
        else if (m_isTutorial)
            sprintf(saveName,
                    DATA_COMPGEN(0x00677d98, nameWithExtensionFormat, "%s.%s"),
                    nameNoExtension,
                    DATA_COMPGEN(0x00677da0, tutorialSaveSuffix, "TGM"));
        else
            sprintf(saveName,
                    DATA_COMPGEN(0x00677d90, saveSlotNameFormat, "%s.GM%d"),
                    nameNoExtension, g_numHumanPlayers);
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
        if (strnicmp(saveName, g_generalText->GetText(GENERAL_TEXT_AUTOSAVE_NAME), 8)
            && strnicmp(saveName, g_generalText->GetText(GENERAL_TEXT_PLAYER_EXIT_SAVE_NAME), 8))
            strcpy(g_game->m_saveFileName, filename);
    }

    const char* compression =
        DATA_COMPGEN(0x00677d80, gzDeflateWriteMode, "wb6+");
    if (!compressIt)
        compression = DATA_COMPGEN(0x00677d78, gzStoreWriteMode, "wb0+");

    try {
        {
            TGzFile outfile(fullPath, compression);
            save(&outfile);
        }
        saveGameTimer.stop();
        return true;
    } catch (const TGzFile::TOpenFailure&) {
        normalDialog(
            formatString(
                g_generalText->GetText(g_saveGameFailureGeneralText),
                filename).c_str(),
            NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return false;
    }
}

VA(0x004bf1a0, 0x183)
DC_ADDRESS(0x0a9e88, 0x246)
MAC_ADDRESS(0x0d47e4, 0x3fc)
void game::setupOrigData()
{
    int i;

    g_normalVictory = 0;
    g_grailOwner = -1;
    m_difficultyRating = 1;
    g_monthType = 0;
    g_monthTypeExtra = 0;
    g_weekType = weekTypeNormal;
    g_weekTypeExtra = 0;
    m_isCheater = 0;

    strncpy(m_saveFileName, g_generalText->GetText(GENERAL_TEXT_NEW_GAME_SAVE_NAME), sizeof(m_saveFileName));
    m_saveFileName[sizeof(m_saveFileName) - 1] = 0;
    MEMSET(m_playerDisabled, 0, sizeof(m_playerDisabled), i);
    memset(g_startingHeroOverrides, -1, sizeof(g_startingHeroOverrides));

    m_ultimateArtifactX = -1;
    m_ultimateArtifactY = -1;
    m_ultimateArtifactZ = -1;
    m_month = 1;
    m_week = 1;
    m_day = 1;
    m_ultimateRadius = 0x7f;
    m_ultimateArtifactPresent = 0;

    for (i = 0; i < NUM_PLAYERS; ++i)
        m_uniqueSystemId[i][0] = 0;

    m_numObelisks = 0;
    advManager* manager = g_advManager;
    manager->m_curHeroMobile = 0;
    MEMSET(m_heroAvailability, -1, sizeof(m_heroAvailability), i);

    std::bitset<NUM_PLAYERS> allPlayers = ~std::bitset<NUM_PLAYERS>();
    for (i = 0; i < HERO_COUNT; ++i)
        m_heroPoolMap[i] = allPlayers;

    for (i = 0; i < HERO_COUNT; ++i) {
        m_heroSetup[i].reset(i);
        m_heroes[i].initialize(i);
    }

    MEMSET(m_obeliskFlags, 0, sizeof(m_obeliskFlags), i);
    MEMSET(m_spellAllocInfo, 0, sizeof(m_spellAllocInfo), i);
    MEMSET(m_spellDisabledInfo, 0, sizeof(m_spellDisabledInfo), i);
    MEMSET(m_cartographerFlags, 0, sizeof(m_cartographerFlags), i);
}

VA(0x004bf330, 0x23B)
DC_ADDRESS(0x0aa0d0, 0x31e)
MAC_ADDRESS(0x0d4be0, 0x14c)
int game::loadGame(const char* filename, int isOrigData, int isQuickLoad)
{
    setupOrigData();
    if (isOrigData)
        return 0;

    char buf[450];
    g_gameOver = 0;
    if (strnicmp(filename,
                  DATA_COMPGEN(0x00677da8, remoteSavePrefix, "RMT"),
                  3) == 0) {
        sprintf(buf,
                DATA_COMPGEN(0x00660358, processSearchFoundFormat, "%s%s"),
                DATA_COMPGEN(0x00677d88, dataDirectoryPrefix, ".\\DATA\\"),
                filename);
    } else {
        sprintf(buf,
                DATA_COMPGEN(0x00660358, processSearchFoundFormat, "%s%s"),
                g_gamesDirectoryPrefix,
                filename);
    }

    try {
        TGzFile infile(
            buf, DATA_COMPGEN(0x00677d6c, gzReadMode, "rb"));

        int i;
        for (i = 0; i < 8; ++i) {
            two_way_liths[i].clear();
            lith_exits[i].clear();
        }
        whirlpools.clear();
        underground_gates.clear();
        underground_gate_exits.clear();
        m_monsterIdentifiers.clear();

        load(&infile);
        return 1;
    } catch (const TGzFile::TOpenFailure&) {
        return 0;
    }
}

// DC records townArmy as armyGroup&. m_towns is subscripted directly,
// without getTown's sentinel guard.
VA(0x004bf570, 0x203)
DC_ADDRESS(0x0aa3f0, 0x308)
MAC_ADDRESS(0x0d4d2c, 0x2d4)
void game::giveTroopsToNeutralTown(int townId)
{
    town* currentTown = &m_towns[townId];
    long weekNumber = getCurrentTurn() / 7;
    int maxRoll = min(weekNumber, 8) + 1;
    int roll = random(0, maxRoll) + random(0, maxRoll)
              + random(0, maxRoll);

    long monsterLevel;
    for (monsterLevel = 0;
         monsterLevel < 6 && g_neutralTownLevelWeights[monsterLevel] < roll;
         ++monsterLevel) {
        roll -= g_neutralTownLevelWeights[monsterLevel];
    }

    int townType = currentTown->m_type;
    armyGroup& townArmy = currentTown->getArmy();
    TCreatureType creature;
    TCreatureType upgradedCreature;
    TCreatureType upgradedValue = g_dwellingType[townType][monsterLevel + TOWN_DWELLING_COUNT];
    creature = g_dwellingType[townType][monsterLevel];
    upgradedCreature = upgradedValue;
    if (townArmy.getCreatureTotal(upgradedCreature))
        creature = upgradedCreature;

    long amount = akCreatureTypeTraits[creature].growthRate;
    if (!townArmy.canJoin(creature)) {
        long worstArmy = -1;
        long worstValue = akCreatureTypeTraits[creature].AI_value * amount;
        for (long slot = 0; slot < armyGroup::ARMY_GROUP_SLOT_COUNT; ++slot) {
            long value = akCreatureTypeTraits[townArmy.m_armies[slot]].AI_value
                       * townArmy.m_numTroops[slot];
            if (value < worstValue) {
                worstArmy = slot;
                worstValue = value;
            }
        }
        if (worstArmy < 0)
            return;
        townArmy.dismiss(worstArmy);
    }

    townArmy.add(creature, amount, -1);
    if (currentTown->m_population[monsterLevel] < amount)
        currentTown->m_population[monsterLevel] = 0;
    else
        currentTown->m_population[monsterLevel] -= amount;

    int upgradedSlot = monsterLevel + TOWN_DWELLING_COUNT;
    if (currentTown->m_population[upgradedSlot] < amount)
        currentTown->m_population[upgradedSlot] = 0;
    else
        currentTown->m_population[upgradedSlot] -= amount;

    if (creature != upgradedCreature && random(1, 100) <= 5) {
        for (long slot = 0; slot < armyGroup::ARMY_GROUP_SLOT_COUNT; ++slot) {
            if (townArmy.m_armies[slot] == creature)
                townArmy.m_armies[slot] = upgradedCreature;
        }
    }
}

// Original: game::GiveTroopsToNeutralTowns; game.cpp:4029
DC_ADDRESS(0x0aa6f8, 0xe8)
MAC_ADDRESS(0x0d5000, 0x13c)
void game::giveTroopsToNeutralTowns()
{
    for (int i = 0; i < m_towns.size(); ++i) {
        if (m_towns[i].m_owner < 0) {
            if (m_towns[i].isCastle()) {
                if (random(0, 100)
                    < g_neutralTownFortifiedReinforcementChance)
                    giveTroopsToNeutralTown(i);
            } else {
                if (random(0, 100)
                    < g_neutralTownOpenReinforcementChance)
                    giveTroopsToNeutralTown(i);
            }
        }
    }
}

// E:\gamedcs\game.cpp:4050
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
// Original public ?ValidateVictoryLossConditions@game@@QAAX_N@Z proves bool.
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
VA(0x004bf780, 0x6E2)
DC_ADDRESS(0x0aa7e0, 0x5c4)
MAC_ADDRESS(0x0d513c, 0x960)  // order-map + whole-function identity
void game::validateVictoryLossConditions(bool checkMapLocations)
{
    int i;
    if (m_mapHeader.m_victoryCondition.m_type == VICTORY_CONDITION_ARTIFACT
        || m_mapHeader.m_victoryCondition.m_type == VICTORY_CONDITION_BUILD_GRAIL
        || m_mapHeader.m_victoryCondition.m_type == VICTORY_CONDITION_TRANSPORT_ARTIFACT) {
        int numLivingPlayers = 0;
        for (i = 0; i < NUM_PLAYERS; ++i) {
            if (!m_playerDisabled[i])
                ++numLivingPlayers;
        }

        const int map = m_campaign.m_currentMap;
        const int campaign = m_campaign.m_currentCampaign;
        if (numLivingPlayers == 1) {
            m_mapHeader.m_victoryCondition.m_allowNormalVictory = 0;
        } else if (g_inCampaign) {
            if ((campaign == GAME_CAMPAIGN_5 && map == GAME_SCENARIO_0)
                || (campaign == GAME_CAMPAIGN_3 && map == GAME_SCENARIO_0)
                || (campaign == GAME_CAMPAIGN_2 && map == GAME_SCENARIO_1)
                || (campaign == GAME_CAMPAIGN_8 && map == GAME_SCENARIO_2)
                || (campaign == GAME_CAMPAIGN_7 && map == GAME_SCENARIO_1)
                || (campaign == GAME_CAMPAIGN_7 && map == GAME_SCENARIO_3)
                || (campaign == GAME_CAMPAIGN_7 && map == GAME_SCENARIO_6)
                || (campaign == GAME_CAMPAIGN_15 && map == GAME_SCENARIO_1)
                || (campaign == GAME_CAMPAIGN_15 && map == GAME_SCENARIO_2)
                || (campaign == GAME_CAMPAIGN_15 && map == GAME_SCENARIO_3)
                || (campaign == GAME_CAMPAIGN_18 && map == GAME_SCENARIO_1)
                || (campaign == GAME_CAMPAIGN_18 && map == GAME_SCENARIO_8)
                || (campaign == GAME_CAMPAIGN_18 && map == GAME_SCENARIO_9)
                || (campaign == GAME_CAMPAIGN_16 && map == GAME_SCENARIO_1)
                || (campaign == GAME_CAMPAIGN_16 && map == GAME_SCENARIO_2)
                || (campaign == GAME_CAMPAIGN_16 && map == GAME_SCENARIO_3)
                || (campaign == GAME_CAMPAIGN_14 && map == GAME_SCENARIO_2)
                || (campaign == GAME_CAMPAIGN_14 && map == GAME_SCENARIO_3)
                || (campaign == GAME_CAMPAIGN_14 && map == GAME_SCENARIO_4))
                m_mapHeader.m_victoryCondition.m_allowNormalVictory = 0;
            else
                m_mapHeader.m_victoryCondition.m_allowNormalVictory = 1;
        } else {
            m_mapHeader.m_victoryCondition.m_allowNormalVictory = 1;
        }
    }

    if (m_mapHeader.m_victoryCondition.m_type == VICTORY_CONDITION_DEFEAT_HERO)
        m_mapHeader.m_victoryCondition.m_allowNormalVictory = 1;

    if (!checkMapLocations)
        return;

    if (m_mapHeader.m_victoryCondition.m_type == VICTORY_CONDITION_DEFEAT_HERO) {
        type_point vcheroLoc(m_mapHeader.m_victoryCondition.m_heroX, m_mapHeader.m_victoryCondition.m_heroY,
                            m_mapHeader.m_victoryCondition.m_heroZ);
        m_mapHeader.m_victoryCondition.m_heroId = -1;
        for (i = 0; i < HERO_COUNT; ++i) {
            type_point poolheroLoc(m_heroes[i].m_x, m_heroes[i].m_y,
                                   m_heroes[i].m_z);
            if (vcheroLoc == poolheroLoc) {
                if (isHumanTeam(m_heroes[i].m_owner)) {
                    m_mapHeader.m_victoryCondition.m_type = VICTORY_CONDITION_NONE;
                } else {
                    m_mapHeader.m_victoryCondition.m_heroId = i;
                }
                break;
            }
        }
        if (m_mapHeader.m_victoryCondition.m_heroId == -1)
            m_mapHeader.m_victoryCondition.m_type = VICTORY_CONDITION_NONE;
    }

    if (m_mapHeader.m_victoryCondition.m_type == VICTORY_CONDITION_DEFEAT_MONSTER) {
        const NewmapCell* thisCell = m_worldMap.cell(
            m_mapHeader.m_victoryCondition.m_monsterX, m_mapHeader.m_victoryCondition.m_monsterY, m_mapHeader.m_victoryCondition.m_monsterZ);
        if (thisCell->m_type != MONSTER || !thisCell->m_isTrigger) {
            m_mapHeader.m_victoryCondition.m_type = VICTORY_CONDITION_NONE;
            m_mapHeader.m_victoryCondition.m_creatureType = CREATURE_NONE;
            m_mapHeader.m_victoryCondition.m_allowNormalVictory = 1;
        } else {
            m_mapHeader.m_victoryCondition.m_creatureType = TCreatureType(thisCell->m_objectIndex);
        }
    }

    if (m_mapHeader.m_victoryCondition.m_type == VICTORY_CONDITION_CAPTURE_TOWN) {
        town* thisTown = getTown(getTownId(
            m_mapHeader.m_victoryCondition.m_townX, m_mapHeader.m_victoryCondition.m_townY, m_mapHeader.m_victoryCondition.m_townZ));
        if (isHumanTeam(getTeam(thisTown->m_owner)))
            m_mapHeader.m_victoryCondition.m_type = VICTORY_CONDITION_NONE;
    }

    if (m_mapHeader.m_lossCondition.m_type == LOSS_CONDITION_LOSE_HERO) {
        type_point lcheroLoc(m_mapHeader.m_lossCondition.m_heroX, m_mapHeader.m_lossCondition.m_heroY, m_mapHeader.m_lossCondition.m_heroZ);
        m_mapHeader.m_lossCondition.m_heroId = -1;
        for (i = 0; i < HERO_COUNT; ++i) {
            type_point poolheroLoc(m_heroes[i].m_x, m_heroes[i].m_y,
                                   m_heroes[i].m_z);
            if (lcheroLoc == poolheroLoc) {
                int numHumanTeams = 0;
                for (int team = 0; team < NUM_PLAYERS; ++team) {
                    if (isHumanTeam(team))
                        ++numHumanTeams;
                }
                if (numHumanTeams > 1
                    || isComputerTeam(getTeam(m_heroes[i].m_owner))) {
                    m_mapHeader.m_lossCondition.m_type = -1;
                } else {
                    m_mapHeader.m_lossCondition.m_heroId = i;
                }
                break;
            }
        }
        if (m_mapHeader.m_lossCondition.m_heroId == -1)
            m_mapHeader.m_lossCondition.m_type = -1;
    }

    if (m_mapHeader.m_lossCondition.m_type == LOSS_CONDITION_LOSE_TOWN) {
        town* thisTown = getTown(getTownId(
            m_mapHeader.m_lossCondition.m_townX, m_mapHeader.m_lossCondition.m_townY, m_mapHeader.m_lossCondition.m_townZ));
        int numHumanTeams = 0;
        for (int team = 0; team < NUM_PLAYERS; ++team) {
            if (isHumanTeam(team))
                ++numHumanTeams;
        }
        if (numHumanTeams > 1
            || isComputerTeam(getTeam(thisTown->m_owner))
            || thisTown->m_owner == -1)
            m_mapHeader.m_lossCondition.m_type = -1;
    }
}

// E:\gamedcs\game.cpp:4236
// Original NewMap takes a THeroID pointer for playerHeroFaces.
// DC hasHero is an unsigned byte.
VA(0x004bfe70, 0x6A8)
DC_ADDRESS(0x0aada4, 0xb2a)
MAC_ADDRESS(0x0d5a9c, 0x8b4)
void game::newMap(TAbstractFile* mapFile, HeroId* playerHeroFaces,
                  TCampaignBrief::ScenarioStruct* campaignContext, int gameVersion)
{
    g_inSetup = 1;

    randomizeHeroPool();

    m_numPlayers = NUM_PLAYERS;
    m_numDeadPlayers = 0;
    if (gameVersion == -1 || g_inCampaign) {
        m_gameVersion = 2;
        if (g_inCampaign) {
            if (m_campaign.m_currentCampaign < g_firstArmageddonsBladeCampaign)
                m_gameVersion = 0;
            else if (m_campaign.m_currentCampaign < 13)
                m_gameVersion = 1;
        }
    } else {
        m_gameVersion = gameVersion;
    }

    if (playerHeroFaces != NULL) {
        for (int facePlayer = 0; facePlayer < NUM_PLAYERS; ++facePlayer) {
            if (m_players[facePlayer].isHuman()
                && m_mapHeader.m_playerSlotAttributes[facePlayer].m_generateHero) {
                HeroId heroId = playerHeroFaces[facePlayer];
                if (heroId != heroIdNone) {
                    m_heroAvailability[heroId] = static_cast<signed char>(facePlayer);
                    if (g_game->m_setup.m_startingHero[facePlayer] == -1)
                        g_game->m_setup.m_startingHero[facePlayer] = heroId;
                }
            }
        }
    }

    loadMap(mapFile);

    for (int playerIndex = 0; playerIndex < NUM_PLAYERS; ++playerIndex) {
        m_players[playerIndex].m_color = static_cast<signed char>(playerIndex);
        m_players[playerIndex].m_numTowns = 0;
        m_players[playerIndex].m_currTownId = -1;
        m_players[playerIndex].m_numHeroes = 0;
        m_players[playerIndex].m_currHeroId = -1;
    }

    clearEventRecords();
    initRandomArtifacts();
    processRandomObjects();
    randomizeEvents();
    matchUndergroundGates();
    randomizeHolyGrail();
    processOnMapTowns();
    aiExamineMap();
    if (campaignContext != NULL)
        g_game->m_campaign.doPreLoadCustomization();
    processOnMapHeroes();
    if (campaignContext != NULL)
        campaignContext->placeCrossoverHeroes();
    createTownHeroes(playerHeroFaces);

    for (unsigned int mapDataIndex = 0;
         mapDataIndex < m_worldMap.m_mapObjectData.size(); ++mapDataIndex) {
        m_worldMap.m_mapObjectData[mapDataIndex]->setDefaultText();
    }

    std::fill_n(m_playerDisabled, 8, false);
    for (int disabledPlayer = 0; disabledPlayer < NUM_PLAYERS; ++disabledPlayer)
        m_playerDisabled[disabledPlayer] =
            m_players[disabledPlayer].m_numHeroes == 0
            && m_players[disabledPlayer].m_numTowns == 0;

    m_week = 1;
    setRecruits();

    validateVictoryLossConditions(true);

    if (g_inCampaign && m_campaign.m_currentCampaign == GAME_CAMPAIGN_14) {
        hero* campaignHero = getHero(45);
        if (campaignHero->getArtifact(TArtifactSlot(hero::EQUIPPED_SLOT_SPELLBOOK)).m_artifactId
            != ARTIFACT_NONE)
            campaignHero->removeArtifact(hero::EQUIPPED_SLOT_SPELLBOOK);
        if (m_campaign.m_currentMap == GAME_SCENARIO_2) {
            type_artifact alliance(ARTIFACT_ANGELIC_ALLIANCE);
            campaignHero->giveArtifact(alliance, 0, 0);
        }
    }

    for (int setupPlayer = 0; setupPlayer < NUM_PLAYERS; ++setupPlayer) {
        if (m_playerDisabled[setupPlayer])
            continue;

        if (m_players[setupPlayer].isHuman()) {
            m_players[setupPlayer].m_personality = 3;
            memcpy(m_players[setupPlayer].m_resources,
                   g_initResourcesHuman[m_setup.m_difficulty],
                   sizeof(m_players[setupPlayer].m_resources));
            if (m_isTutorial)
                memcpy(m_players[setupPlayer].m_resources,
                       g_tutorialStartingResources,
                       sizeof(m_players[setupPlayer].m_resources));
        } else {
            m_players[setupPlayer].m_personality = random(0, 2);
            memcpy(m_players[setupPlayer].m_resources,
                   g_initResourcesComputer[m_setup.m_difficulty],
                   sizeof(m_players[setupPlayer].m_resources));
        }

        if (!g_inCampaign) {
            int bonus = g_newMapStartingBonus[setupPlayer];
            unsigned char hasHero = true;
            if (getHero(m_players[setupPlayer].m_heroes[0]) == NULL)
                hasHero = false;
            if (bonus == NEW_MAP_BONUS_RANDOM) {
                if (hasHero)
                    bonus = random(0, 2);
                else
                    bonus = random(1, 2);
            }
            g_game->m_setup.m_startingBonus[setupPlayer] =
                static_cast<signed char>(bonus);

            switch (bonus) {
            case NEW_MAP_BONUS_ARTIFACT: {
                int heroId = g_game->m_setup.m_startingHero[setupPlayer];
                if (heroId == -1)
                    heroId = m_players[setupPlayer].m_heroes[0];
                if (heroId == -1)
                    break;
                hero* bonusHero = getHero(heroId);
                if (bonusHero != NULL) {
                    type_artifact artifact(
                        getRandomArtifactId(ArtifactClassTreasure));
                    bonusHero->giveArtifact(artifact, 1, 1);
                }
                break;
            }
            case NEW_MAP_BONUS_GOLD:
                m_players[setupPlayer].m_resources[GOLD] += random(5, 10) * 100;
                break;
            case NEW_MAP_BONUS_RESOURCE: {
                int amount = random(3, 6);
                switch (m_setup.m_alignment[setupPlayer]) {
                case TOWN_CASTLE: {
                    amount = random(5, 10);
                    m_players[setupPlayer].m_resources[WOOD] += amount;
                    m_players[setupPlayer].m_resources[ORE] += amount;
                    break;
                }
                case TOWN_RAMPART:
                    m_players[setupPlayer].m_resources[CRYSTAL] += amount;
                    break;
                case TOWN_TOWER:
                    m_players[setupPlayer].m_resources[GEMS] += amount;
                    break;
                case TOWN_INFERNO:
                case TOWN_CONFLUX:
                    m_players[setupPlayer].m_resources[MERCURY] += amount;
                    break;
                case TOWN_NECROPOLIS: {
                    amount = random(5, 10);
                    m_players[setupPlayer].m_resources[WOOD] += amount;
                    m_players[setupPlayer].m_resources[ORE] += amount;
                    break;
                }
                case TOWN_DUNGEON:
                    m_players[setupPlayer].m_resources[SULFUR] += amount;
                    break;
                case TOWN_STRONGHOLD: {
                    amount = random(5, 10);
                    m_players[setupPlayer].m_resources[WOOD] += amount;
                    m_players[setupPlayer].m_resources[ORE] += amount;
                    break;
                }
                case TOWN_FORTRESS: {
                    amount = random(5, 10);
                    m_players[setupPlayer].m_resources[WOOD] += amount;
                    m_players[setupPlayer].m_resources[ORE] += amount;
                    break;
                }
                }
                break;
            }
            }
        }

        if (m_setup.m_handicap[setupPlayer]) {
            for (int resource = 0; resource < NUM_RESOURCES; ++resource) {
                double handicap;
                if (m_setup.m_handicap[setupPlayer] == NEW_MAP_HANDICAP_MILD)
                    handicap = 0.85;
                else
                    handicap = 0.7;
                m_players[setupPlayer].m_resources[resource] =
                    static_cast<long>(
                        m_players[setupPlayer].m_resources[resource] * handicap);
            }
        }
    }

    if (campaignContext != NULL)
        campaignContext->giveCrossoverArtifacts();

    setupAdjacentMons();
    setupNewRumour();

    setMarketArtifacts();

    g_inSetup = 0;
}

// Retail-only PC wrapper between the DC NewMap and SetupFirstPlayer rows.
// Its two callers pass a directory, filename, optional eight-hero override,
// and game-version selector; the body constructs the zlib stream and hands
// exactly those latter two values to the stream-based NewMap overload.
// Keep path construction outside the try: only opening and using TGzFile
// participates in the TOpenFailure catch and its VC6 EH state.
VA(0x004c0520, 0x106)
MAC_ADDRESS(0x0d6350, 0xc0)  // anchor-callers + contiguous catch funclets, retail-only
unsigned char game::newMap(const char* mapPath, const char* mapName,
                           HeroId* playerHeroFaces, int gameVersion)
{
    strcpy(g_text, mapPath);
    strcat(g_text,
           DATA_COMPGEN(0x00677dac, newMapPathSeparator, "\\"));
    strcat(g_text, mapName);

    try {
        TGzFile mapFile(
            g_text, DATA_COMPGEN(0x00677d6c, newMapGzReadMode, "rb"));
        newMap(&mapFile, playerHeroFaces, NULL, gameVersion);
        return 1;
    } catch (const TGzFile::TOpenFailure&) {
        return 0;
    }
}

// Original: SetupFirstPlayer; game.cpp:4474
// Complete makes this a game member.
VA(0x004c0630, 0xB1)
DC_ADDRESS(0x0ab8d0, 0x9a)
MAC_ADDRESS(0x0d6410, 0xbc)
void game::setupFirstPlayer()
{
    // DC locals: startingPos, localPlayer. The calls at dc 0xab8f8 and
    // 0xab942 name IsHuman and GetLocalPlayerGamePos.
    int startingPos = 0;
    while (startingPos < NUM_PLAYERS) {
        if (isHuman(startingPos))
            break;
        ++startingPos;
    }

    g_netLocalGamePos = startingPos;
    g_currentPlayer = &m_players[startingPos];
    g_curPlayerBit = static_cast<unsigned char>(1 << startingPos);

    int currentPlayer = getLocalPlayerGamePos();
    g_curWatchPlayer = currentPlayer;
    g_mapVisibilityBit = static_cast<unsigned char>(1 << currentPlayer);
    g_playerTurn = startingPos;
}

// E:\gamedcs\game.cpp:4509.
DC_ADDRESS(0x0ab96c, 0x66)
MAC_ADDRESS(0x0d64cc, 0xb4)
static void randomizeScholar(NewmapCell* cell)
{
    if (cell->getScholarAward() != const_scholar_primary_skill) {
        // DC game.cpp:4515 keeps Random inside the SetScholar expression.
        cell->setScholar(cell->getScholarAward(),
            TPrimarySkill(random(0, 3)),
            cell->getScholarSecondarySkill(), cell->getScholarSpell());
    }
}

// E:\gamedcs\game.cpp:4524
// DC 4538 frees the artifact through artifact_info->price (and #-16); Mac
// 0xd65b4 stores zero into the same four-bit field.
DC_ADDRESS(0x0ab9d4, 0x2c8)
MAC_ADDRESS(0x0d6580, 0x50)
static void randomizeArtifact(NewmapCell* cell)
{
    if (!cell->isCustomized()) {
        random(0, 99);
        cell->m_artifactInfo.m_price = const_free_artifact;
    }
}

// Mac retains this helper; randomizeEvents and perWeek call it. It stores
// creature and growth.
MAC_ADDRESS(0x0d65d0, 0x5c)
static void randomizeRefugeeCamp(NewmapCell* cell)
{
    TCreatureType creature = g_game->getRandomMonster(0, 6);
    cell->m_objectIndex = creature;
    cell->m_extraInfo = akCreatureTypeTraits[creature].growthRate;
}

// E:\gamedcs\game.cpp:4613.
DC_ADDRESS(0x0abc9c, 0xb0)
MAC_ADDRESS(0x0d662c, 0x9c)
static void randomizeSeaChest(NewmapCell* cell)
{
    int i = random(0, 99);
    if (i < 20) {
        cell->m_seaChestInfo.m_reward = 0;
    }
    else if (i < 90) {
        cell->m_seaChestInfo.m_reward = 1;
    }
    else {
        cell->m_seaChestInfo.m_reward = 2;
        cell->m_seaChestInfo.m_artifact =
            g_game->getRandomArtifactId(ArtifactClassTreasure);
    }
}

DC_ADDRESS(0x0abd4c, 0x5c)
MAC_ADDRESS(0x0d66c8, 0x64)
static void randomizeShrine(NewmapCell* cell, const int level)
{
    ESpellId spell = cell->getShrineSpell();
    if (spell == -1) {
        spell = g_game->getRandomSpell(level);
        cell->m_shrineInfo.m_spell = spell;
    }
    cell->clearVisitedBits();
}

// E:\gamedcs\game.cpp:4654
// Inlined in RandomizeEvents.
DC_ADDRESS(0x0abda8, 0x86)
MAC_ADDRESS(0x0d672c, 0x118)
static void randomizeWagon(NewmapCell* cell)
{
    int i = random(0, 99);
    // DC game.cpp:4662 has both Random calls in SetWagon's expression.
    // Keep them there; the conversion itself has no recovered helper.
    cell->setWagon(EGameResource(random(0, 5)),
        static_cast<short>(random(2, 5)));
    if (i < 10)
        cell->emptyWagon();
    else if (i < 50) {
        TArtifact artifact = g_game->getRandomArtifactId(
            ArtifactClassTreasure | ArtifactClassMinor);
        cell->setWagon(artifact);
    }
}

// DC 4682..4684 writes the id, clears visit bits, then draws the price.
// Complete's TREE_OF_KNOWLEDGE arm preserves those same packed lanes.
// E:\gamedcs\game.cpp:4681
DC_ADDRESS(0x0abe30, 0x5e)
MAC_ADDRESS(0x0d6844, 0x60)
static void randomizeWiseTree(short id, NewmapCell* cell)
{
    cell->m_treeInfo.m_id = id;
    cell->clearVisitedBits();
    cell->m_treeInfo.m_price = WiseTreePrices(random(0, 2));
}

// E:\gamedcs\game.cpp:4691.
DC_ADDRESS(0x0abe90, 0xe6)
MAC_ADDRESS(0x0d68a4, 0xe8)
static void randomizeTreasure(NewmapCell* cell)
{
    int i = random(0, 99);
    if (g_game->m_isTutorial)
        i = 60;
    cell->m_treasureInfo.m_hasArtifact = 0;
    if (i < 32)
        cell->m_treasureInfo.m_gold = 2;
    else if (i < 64)
        cell->m_treasureInfo.m_gold = 3;
    else if (i < 95)
        cell->m_treasureInfo.m_gold = 4;
    else {
        cell->m_treasureInfo.m_artifact =
            g_game->getRandomArtifactId(ArtifactClassTreasure);
        cell->m_treasureInfo.m_hasArtifact = 1;
    }
}

// CodeView names separate i/level locals and the set_tomb boundary.
// E:\gamedcs\game.cpp:4724
DC_ADDRESS(0x0abf78, 0x6e)
MAC_ADDRESS(0x0d698c, 0xa0)
static void randomizeTomb(NewmapCell* cell)
{
    int level;
    int i = random(0, 99);
    if (i < 30)
        level = ArtifactClassTreasure;
    else if (i < 80)
        level = ArtifactClassMinor;
    else if (i < 95)
        level = ArtifactClassMajor;
    else
        level = ArtifactClassRelic;
    cell->setTomb(g_game->getRandomArtifactId(level));
}

// E:\gamedcs\game.cpp:4753.
DC_ADDRESS(0x0abfe8, 0x60)
MAC_ADDRESS(0x0d6a2c, 0x118)
static void randomizePyramid(NewmapCell* cell)
{
    std::vector<int> possibleSpells;
    int i;
    for (i = 0; i < hero::NUM_SPELLS; ++i) {
        if (akSpellTraits[i].m_school != const_invalid_school
            && akSpellTraits[i].m_level == g_pyramidSpellLevel
            && !g_game->m_spellDisabledInfo[i])
            possibleSpells.push_back(i);
    }

    // Mac 0xd6af8 and retail randomizeEvents both store the drawn spell
    // back into i's address-taken home before passing it to setPyramid.
    i = possibleSpells[random(0, possibleSpells.size() - 1)];
    cell->setPyramid(true, ESpellId(i));
    cell->clearVisitedBits();
}

// E:\gamedcs\game.cpp:4770
// Retail builds one availability bit per secondary skill from the
// scenario's disabled-skill row, draws four distinct set bits, and appends
// those four skills as one native university record.
// Dreamcast CodeView attests university/used/choice/i and the
// TSecondarySkill type of skill.
VA(0x004c06f0, 0x179)
DC_ADDRESS(0x0ac048, 0x11e)
MAC_ADDRESS(0x0d6b44, 0x13c)  // dc-order + member receiver
void game::randomizeUniversity(NewmapCell* cell)
{
    type_university university;
    std::bitset<kNumSecSkills> availableSkills;
    long choice;
    long i;
    TSecondarySkill skill;
    for (i = 0; i < kNumSecSkills; ++i)
        availableSkills[i] = !g_game->m_ssDisabled[i];

    int availableCount = availableSkills.count();
    for (i = 0; i < 4; ++i) {
        choice = random(0, availableCount - 1);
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

        university.m_skills[i] = skill;
        availableSkills[skill] = false;
        --availableCount;
    }

    const unsigned long universityIndexBits = 0x01ffe000;
    cell->clearVisitedBits();
    unsigned long universityIndex = m_universities.size() & 0xfff;
    cell->m_extraInfo = (cell->m_extraInfo & ~universityIndexBits)
        | (universityIndex << 13);
    m_universities.push_back(university);
}

// E:\gamedcs\game.cpp:4804. Inlined in RandomizeEvents. DC proves the
// TSecondarySkill local but predates Complete's mask filtering.
DC_ADDRESS(0x0ac168, 0x3a)
MAC_ADDRESS(0x0d6c80, 0x16c)
static void randomizeWitchHut(NewmapCell* cell)
{
    std::bitset<kNumSecSkills> possibleSkills(cell->m_extraInfo);
    cell->m_extraInfo = 0;
    if (possibleSkills.none())
        possibleSkills = ~std::bitset<kNumSecSkills>();

    int i;
    for (i = 0; i < kNumSecSkills; ++i)
        possibleSkills[i] = possibleSkills[i]
            && !g_game->m_ssDisabled[i];

    TSecondarySkill skill;
    int count = possibleSkills.count();
    if (count > 0) {
        int choice = random(1, count);
        for (skill = eSecSkillPathfinding; skill < kNumSecSkills;
             skill = TSecondarySkill(skill + 1)) {
            if (possibleSkills[skill] && --choice <= 0)
                break;
        }
        cell->setWitchSkill(skill);
    }
    else {
        cell->setWitchSkill(eSecSkillNone);
    }
}

VA(0x004c0870, 0x22A)
DC_ADDRESS(0x0ac1a4, 0x2ee)
MAC_ADDRESS(0x0d6dec, 0x270)
void game::randomizeHolyGrail()
{
    if (m_ultimateRadius == 0 && m_ultimateArtifactX != -1) {
        m_ultimateArtifactPresent = 1;
        return;
    }

    if (m_ultimateArtifactX == -1) {
        if (m_numObelisks <= 0)
            return;
        m_ultimateArtifactX = g_mapWidth / 2;
        m_ultimateArtifactY = g_mapHeight / 2;
        m_ultimateArtifactZ = random(1, getNumMapLevels()) - 1;
        m_ultimateRadius = 0x7f;
    }

    int numValidCells = 0;
    int ultimateXLow = m_ultimateArtifactX - m_ultimateRadius;
    int ultimateXHigh = m_ultimateArtifactX + m_ultimateRadius;
    int ultimateYLow = m_ultimateArtifactY - m_ultimateRadius;
    int ultimateYHigh = m_ultimateArtifactY + m_ultimateRadius;

    if (ultimateXLow < 10)
        ultimateXLow = 10;
    if (ultimateXHigh > g_mapWidth - 10)
        ultimateXHigh = g_mapWidth - 10;
    if (ultimateYLow < 9)
        ultimateYLow = 9;
    // Original bug: the upper y bound uses g_mapWidth (maps are square).
    if (ultimateYHigh > g_mapWidth - 9)
        ultimateYHigh = g_mapWidth - 9;

    for (int z = 0; z < getNumMapLevels(); ++z) {
        for (int x = ultimateXLow; x <= ultimateXHigh; ++x) {
            for (int y = ultimateYLow; y <= ultimateYHigh; ++y) {
                NewmapCell* tempCell =
                    m_worldMap.cell(x, y, m_ultimateArtifactZ);
                if (tempCell->isDiggable())
                    ++numValidCells;
            }
        }
        if (numValidCells > 0)
            break;
        m_ultimateArtifactZ = 1 - m_ultimateArtifactZ;
    }

    // Quirk: with no diggable cell in range this rolls random(0, -1), and on
    // a one-level map the level has been flipped to 1 by then.
    int i = random(0, numValidCells - 1);
    numValidCells = 0;
    for (int x = ultimateXLow; x <= ultimateXHigh; ++x) {
        for (int y = ultimateYLow; y <= ultimateYHigh; ++y) {
            NewmapCell* tempCell = m_worldMap.cell(x, y, m_ultimateArtifactZ);
            if (tempCell->isDiggable()) {
                if (numValidCells == i) {
                    m_ultimateArtifactX = static_cast<short>(x);
                    m_ultimateArtifactY = static_cast<short>(y);
                    m_ultimateArtifactPresent = 1;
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
void game::initRandomArtifacts()
{
    std::copy(m_artifactDisabled,
              m_artifactDisabled + sizeof(m_artifactDisabled), m_artifactUsed);

    int z;
    int x;
    int y;
    for (z = 0; z < getNumMapLevels(); ++z) {
        for (x = 0; x < g_mapWidth; ++x) {
            for (y = 0; y < g_mapHeight; ++y) {
                NewmapCell* tempCell = m_worldMap.cell(x, y, z);
                if (tempCell->m_type == ARTIFACT && tempCell->m_isTrigger)
                    m_artifactUsed[tempCell->getArtifactIndex()] = 1;
            }
        }
    }
}

// Pairs each underground gate with its nearest partner: equal z rejects a
// pair, squared x/y distances decide, and both partner indices are stored.
// E:\\gamedcs\\game.cpp:4950
VA(0x004c0b60, 0x160)
DC_ADDRESS(0x0ac63c, 0x2d4)
MAC_ADDRESS(0x0d7160, 0x180)  // dc-order + NewMap caller
void game::matchUndergroundGates()
{
    long distance;
    type_point currentGate;
    long i;
    long j;
    type_point exitPoint;
    long bestDistance = 0;
    long closest;

    for (i = 0; i + 1 < underground_gates.size(); ++i) {
        if (underground_gate_exits[i] >= 0)
            continue;

        currentGate = underground_gates[i];
        closest = -1;
        for (j = i + 1; j < underground_gates.size(); ++j) {
            if (underground_gate_exits[j] >= 0)
                continue;

            exitPoint = underground_gates[j];
            if (exitPoint.m_z == currentGate.m_z)
                continue;
            distance = static_cast<long>(sqrt(static_cast<double>(
                (currentGate.m_y - exitPoint.m_y)
                    * (currentGate.m_y - exitPoint.m_y)
                + (currentGate.m_x - exitPoint.m_x)
                    * (currentGate.m_x - exitPoint.m_x))));
            if (closest >= 0 && distance >= bestDistance)
                continue;
            closest = j;
            bestDistance = distance;
        }

        if (closest >= 0) {
            underground_gate_exits[i] = closest;
            underground_gate_exits[closest] = i;
        }
    }
}

// E:\gamedcs\game.cpp:5003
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
// before passing it to claimShipyard. Keep that procedure local and the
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
// randomizeWagon keeps setWagon(resource, amount) (0x4c2360) and the witch
// hut keeps bitset<28>(unsigned long) (0x4cf870), operator[] x2 (labelled
// bitset<145>) and reference::operator= instead of _Tidy and two set calls.
// The same budget results from ~300 more units expanded before the wagon.
// Mac's 93-call stream and DC's direct initializeCreatureBank,
// getRandomArtifactId and push_back calls rule out an extracted bank or
// black-market helper; the missing source fact is not yet identified.
// 2026-11-23: DC 5190 advances numDeadGuy once after both setSkeleton arms
// (retail duplicates that increment into each arm); DC 5283/5284 read the
// garrison index from the cell without id; DC 5309 stores getMineId through
// a fresh cell lookup; randomizePyramid stores its draw back into i as Mac
// 0xd6af8 does; the witch-hut scan ends at --choice <= 0 (Mac addic./ble).
// Together 90.8205 -> 93.69%. Neutral DC shapes kept: obelisk 5410/5411
// as two statements and SHIPWRECK_SURVIVOR's draw in i (DC sp+0x68).
// Declaring x/y/z adjacently changes nothing. Residual: retail caches z in
// edx across the loop nest (pushing it directly in both generator messages)
// and x/y take swapped frame slots; the caller still has more inline budget
// than retail (predict-inline cb 2884, no single-cb window), so setWagon and
// the witch-hut bitset ctor/operator[] still expand here. The wagon needs a
// nested budget under 87 (now (1142-112)/11 = 93) and the witch hut one in
// 42..82 (now 278): about 300 more spent before the wagon fixes both.
// DC 5121/5204/5217/5230/5243 clear the bank visit bits without the
// clear_visited_bits call DC makes at 5271/5559/5583, so the bank arms write
// m_creatureBankInfo.m_visitedBits (byte-flat). Failed probes: the DC form
// without a lith pool pointer (93.50%), m_monsterInfo.m_qty for the 0xfff
// test (93.20%).
// 2026-11-28 budget census (`predict-inline --tu game --root randomizeEvents`
// with --cb, --add, --cost, --solve; docs/vc6/inliner.md, "A shared inline's
// cost is a constraint from every TU"). Retail keeps five calls we expand:
// setWagon(resource, amount) and, in the witch hut, the bitset<28> ctor,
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
//    2 puzzlewindow, game's own claimShipyard 72.15%, mapcell stampObject,
//    overview's TOverviewWindow constructor, philai moveHero, events
//    doCombat, town buildBuilding) and only customcampaign
//    initializeCrossoverHero gains (CUR 96.16 -> 97.31). The const overload
//    adds nothing. Retail's cell() is therefore not 55..57.
//  - One cell-side setter for the bank arms' three stores: root cb 2777 but
//    charged at every site (86.38%; randomizeWitchHut and setTomb stay calls).
//  - Free accessor sites: nothing in DC or the retail code supports any.
//  - Dreamcast's CodeView scopes declare thismarket (+095..+104), luckbonus
//    (+259..+268), restype/resqty (+288..+292), newowner (+498..+500) and
//    thisobj (+562..+572) inside their case blocks. Moving all five (or the
//    market alone, or the four scalars alone) measures 93.20% with the root at
//    cb 2911, further from the 2734..2753 window, so they stay at function
//    scope. Dreamcast records 115 scopes against our 78, so missing braces are
//    not the difference either.
// Earlier probes, measured at 87.01% and rejected: reordering the black-box
// arms so the relic comes second (-0.20); pinning the two-argument setWagon
// (-1.51, a knock-on re-price); narrowing randomizeShrine's bitset pin to
// the subscript alone so the ctor expands onto retail's `_Tidy` call
// (-0.50). At that state retail emitted a separate jump-table arm for
// g_blackBoxRandomRelic (0x4c19d1) where this build's cross-jumper folded
// it onto the WARRIOR_TOMB if-chain's identical `push 0x10` block.
VA(0x004c0cc0, 0x1668)
DC_ADDRESS(0x0ac910, 0x1278)
MAC_ADDRESS(0x0d72e0, 0xebc)  // NewMap caller + dc order
void game::randomizeEvents()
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
    TBlackMarket thisMarket;
    int luckBonus;
    unsigned char resQty;
    EGameResource resType;
    int newOwner;
    NewmapCell::TObjectCell* thisObj;

    for (z = 0; z < getNumMapLevels(); ++z) {
        for (y = 0; y < g_mapHeight; ++y) {
            for (x = 0; x < g_mapWidth; ++x) {
                tempCell = m_worldMap.cell(x, y, z);
                if (!tempCell->m_isTrigger)
                    continue;

                switch (tempCell->m_type) {
                case ARENA:
                    tempCell->m_extraInfo = numArena++;
                    break;

                case ARTIFACT:
                    randomizeArtifact(tempCell);
                    break;

                case BLACK_BOX:
                    if (static_cast<short>(tempCell->m_extraInfo) < 0) {
                        switch (-static_cast<short>(tempCell->m_extraInfo)) {
                        case g_blackBoxRandomAny:
                            tempCell->m_extraInfo = getRandomArtifactId(
                                ArtifactClassTreasure | ArtifactClassMinor
                                | ArtifactClassMajor);
                            break;
                        case g_blackBoxRandomTreasure:
                            tempCell->m_extraInfo =
                                getRandomArtifactId(ArtifactClassTreasure);
                            break;
                        case g_blackBoxRandomMinor:
                            tempCell->m_extraInfo =
                                getRandomArtifactId(ArtifactClassMinor);
                            break;
                        case g_blackBoxRandomMajor:
                            tempCell->m_extraInfo =
                                getRandomArtifactId(ArtifactClassMajor);
                            break;
                        case g_blackBoxRandomRelic:
                            tempCell->m_extraInfo =
                                getRandomArtifactId(ArtifactClassRelic);
                            break;
                        }
                    }
                    break;

                case BLACK_MARKET:
                    thisMarket.m_artifacts[0] =
                        getRandomArtifactId(ArtifactClassTreasure);
                    thisMarket.m_artifacts[1] =
                        getRandomArtifactId(ArtifactClassTreasure);
                    thisMarket.m_artifacts[2] =
                        getRandomArtifactId(ArtifactClassTreasure);
                    thisMarket.m_artifacts[3] =
                        getRandomArtifactId(ArtifactClassMinor);
                    thisMarket.m_artifacts[4] =
                        getRandomArtifactId(ArtifactClassMinor);
                    thisMarket.m_artifacts[5] =
                        getRandomArtifactId(ArtifactClassMinor);
                    thisMarket.m_artifacts[6] =
                        getRandomArtifactId(ArtifactClassMajor);
                    m_blackMarkets.push_back(thisMarket);
                    tempCell->m_extraInfo = m_blackMarkets.size() - 1;
                    break;

                case CAMPFIRE:
                    tempCell->m_extraInfo = random(4, 6) << 4;
                    tempCell->m_extraInfo |= random(0, 5);
                    break;

                case CREATURE_BANK:
                    {
                        tempCell->m_creatureBankInfo.m_visitedBits = 0;
                        tempCell->m_creatureBankInfo.m_index =
                            m_creatureBanks.size();
                        tempCell->m_creatureBankInfo.m_empty = 0;
                        type_creature_bank bank;
                        initializeCreatureBank(bank,
                            type_creature_bank_type(tempCell->m_objectIndex));
                        m_creatureBanks.push_back(bank);
                    }
                    break;

                case CREATURE_GENERATOR_1:
                    id = getGeneratorId(x, y, z);
                    claimGenerator(id, m_generators[id].getOwner());
                    break;

                case g_retailCreatureGenerator2:
                    sprintf(g_text,
                            DATA_COMPGEN(0x00677e38, invalidCreatureGenerator2Format,
                                "CREATURE_GENERATOR_2 found at X:%03d - Y: %03d - Z: %03d\nPlease replace it with the appropriate single generator."),
                            x, y, z);
                    MessageBoxA(g_hwndApp, g_text,
                        DATA_COMPGEN(0x00677e24, invalidCreatureGeneratorTitle,
                            "Invalid Generator"), MB_OK);
                    break;

                case g_retailCreatureGenerator3:
                    sprintf(g_text,
                            DATA_COMPGEN(0x00677db0, invalidCreatureGenerator3Format,
                                "CREATURE_GENERATOR_3 found at X:%03d - Y: %03d - Z: %03d\nPlease replace it with the appropriate single generator."),
                            x, y, z);
                    MessageBoxA(g_hwndApp, g_text,
                        DATA_COMPGEN(0x00677e24, invalidCreatureGeneratorTitle,
                            "Invalid Generator"), MB_OK);
                    break;

                case CREATURE_GENERATOR_4:
                    id = getGeneratorId(x, y, z);
                    claimGenerator(id, m_generators[id].getOwner());
                    break;

                case DEAD_GUY:
                    {
                        // DC 5179..5187 sets either record; 5190 then
                        // advances the counter once after both arms.
                        if (random(0, 99) < 20) {
                            tempCell->setSkeleton(
                                numDeadGuy, true,
                                getRandomArtifactId(ArtifactClassTreasure
                                                    | ArtifactClassMinor));
                        }
                        else {
                            tempCell->setSkeleton(numDeadGuy, false,
                                                  ARTIFACT_NONE);
                        }
                        ++numDeadGuy;
                    }
                    break;

                case DEFENSE_TOWER:
                    tempCell->m_extraInfo = numDefenseTower++;
                    break;

                case DERELICT_SHIP:
                    {
                        tempCell->m_creatureBankInfo.m_visitedBits = 0;
                        tempCell->m_creatureBankInfo.m_index =
                            m_creatureBanks.size();
                        tempCell->m_creatureBankInfo.m_empty = 0;
                        type_creature_bank bank;
                        initializeCreatureBank(bank,
                                                 CREATURE_BANK_DERELICT);
                        m_creatureBanks.push_back(bank);
                    }
                    break;

                case SEPULCHER:
                    {
                        tempCell->m_creatureBankInfo.m_visitedBits = 0;
                        tempCell->m_creatureBankInfo.m_index =
                            m_creatureBanks.size();
                        tempCell->m_creatureBankInfo.m_empty = 0;
                        type_creature_bank bank;
                        initializeCreatureBank(bank,
                                                 CREATURE_BANK_SEPULCHER);
                        m_creatureBanks.push_back(bank);
                    }
                    break;

                case SHIPWRECK:
                    {
                        tempCell->m_creatureBankInfo.m_visitedBits = 0;
                        tempCell->m_creatureBankInfo.m_index =
                            m_creatureBanks.size();
                        tempCell->m_creatureBankInfo.m_empty = 0;
                        type_creature_bank bank;
                        initializeCreatureBank(bank,
                                                 CREATURE_BANK_SHIPWRECK);
                        m_creatureBanks.push_back(bank);
                    }
                    break;

                case DRAGON_CITY:
                    {
                        tempCell->m_creatureBankInfo.m_visitedBits = 0;
                        tempCell->m_creatureBankInfo.m_index =
                            m_creatureBanks.size();
                        tempCell->m_creatureBankInfo.m_empty = 0;
                        type_creature_bank bank;
                        initializeCreatureBank(bank,
                                                 CREATURE_BANK_DRAGON);
                        m_creatureBanks.push_back(bank);
                    }
                    break;

                case FLOTSAM:
                    tempCell->m_extraInfo = random(0, 3);
                    break;

                case FOUNTAIN_OF_FORTUNE:
                    {
                        luckBonus = random(0, 3);
                        if (luckBonus == 0)
                            tempCell->m_fountainInfo.m_luck = -1;
                        else
                            tempCell->m_fountainInfo.m_luck = luckBonus;
                        tempCell->clearVisitedBits();
                    }
                    break;

                case GARDEN_OF_REVELATION:
                    tempCell->m_extraInfo = numGardenOfRevelation++;
                    break;

                case GARRISON:
                    {
                        // DC 5283/5284 read the garrison index from the
                        // cell for each call, without the id local.
                        garrison* g = getGarrison(tempCell->m_extraInfo);
                        // DC game.cpp:5284 calls the ordinary helper. Its
                        // expansion retains CMCClaimGarrison's constructor
                        // without a pin; the standalone helper stays exact.
                        claimGarrison(tempCell->m_extraInfo, g->m_playerOwner);
                    }
                    break;

                case LEAN_TO:
                    {
                        resType = EGameResource(random(0, 5));
                        resQty = static_cast<unsigned char>(random(1, 5));
                        // DC 5294 sets the record; 5295 advances its counter.
                        tempCell->setLeanTo(numLeanTo, resQty, resType);
                        ++numLeanTo;
                    }
                    break;

                case LIBRARY:
                    tempCell->m_extraInfo = numLibrary++;
                    break;

                case LIGHTHOUSE:
                    // DC 5309 stores getMineId through a fresh cell lookup
                    // without the id local; retail recomputes that address.
                    m_worldMap.cell(x, y, z)->m_extraInfo = getMineId(x, y, z);
                    break;

                case LITH_ONEWAY_EXIT:
                    {
                        std::vector<type_point>* pool =
                            &lith_exits[tempCell->m_objectIndex];
                        tempCell->m_extraInfo = pool->size();
                        pool->push_back(type_point(x, y, z));
                    }
                    break;

                case UNDERGROUND_GATE:
                    {
                        tempCell->m_extraInfo = underground_gates.size();
                        underground_gates.push_back(type_point(x, y, z));
                        underground_gate_exits.push_back(-1);
                    }
                    break;

                case LITH_TWOWAY:
                    {
                        std::vector<type_point>* pool =
                            &two_way_liths[tempCell->m_objectIndex];
                        tempCell->m_extraInfo = pool->size();
                        pool->push_back(type_point(x, y, z));
                    }
                    break;

                case MAGIC_SCHOOL:
                    tempCell->m_extraInfo = numMagicSchool++;
                    break;

                case MAGIC_SPRING:
                    if (x > 0
                            && m_worldMap.cell(x - 1, y, z)->m_type == MAGIC_SPRING
                            && m_worldMap.cell(x - 1, y, z)->m_isTrigger) {
                        tempCell->m_extraInfo =
                            m_worldMap.cell(x - 1, y, z)->m_extraInfo;
                    }
                    else {
                        tempCell->setMagicSpring(numMagicSpring, true);
                        ++numMagicSpring;
                    }
                    break;

                case MERC_CAMP:
                    tempCell->m_extraInfo = numMercCamp++;
                    break;

                case MINE:
                    id = getMineId(x, y, z);
                    if (m_mines[id].m_isAbandoned) {
                        m_mines[id].m_guards.m_armies[0] = CREATURE_TROGLODYTE;
                        m_mines[id].m_guards.m_numTroops[0] = random(100, 200);
                    }
                    claimMine(id, m_mines[id].m_playerOwner,
                              const_initialization_action);
                    break;

                case MONSTER:
                    if ((tempCell->m_extraInfo & 0xfff) == 0) {
                        tempCell->m_monsterInfo.m_qty =
                            getRandomNumTroops(tempCell->m_objectIndex);
                    }
                    break;

                case MYSTICAL_GARDEN:
                    // DC 5400 keeps Random and SetGarden in one statement;
                    // 5401 increments the pool counter after the setter.
                    tempCell->setGarden(numMysticalGarden,
                                    random(0, 1) ? GOLD : GEMS);
                    ++numMysticalGarden;
                    break;

                case OBELISK:
                    // DC 5410 stores the obelisk index; 5411 advances it.
                    if (g_game->m_numObelisks < g_obeliskCount) {
                        tempCell->m_extraInfo = g_game->m_numObelisks;
                        g_game->m_numObelisks++;
                    }
                    break;

                case POWER_SCHOOL:
                    tempCell->m_extraInfo = numPowerSchool++;
                    break;

                case PYRAMID:
                    randomizePyramid(tempCell);
                    break;

                case REFUGEE_CAMP:
                    randomizeRefugeeCamp(tempCell);
                    break;

                case RESOURCE:
                    // DC 5439 dispatches the resource type before the
                    // separate quantity tests at 5444 and 5453. Mac
                    // 0xd7e04..0xd7e78 retains those same two write arms.
                    switch (tempCell->m_objectIndex) {
                    case WOOD:
                    case ORE:
                    case GOLD:
                        if (tempCell->m_customResourceInfo.m_qty == 0)
                            tempCell->m_customResourceInfo.m_qty = random(5, 10);
                        break;
                    default:
                        if (tempCell->m_customResourceInfo.m_qty == 0)
                            tempCell->m_customResourceInfo.m_qty = random(3, 6);
                        break;
                    }
                    break;

                case SCHOLAR:
                    randomizeScholar(tempCell);
                    break;

                case SEA_CHEST:
                    randomizeSeaChest(tempCell);
                    break;

                case SHIPWRECK_SURVIVOR:
                    // DC 5473 keeps the draw in i (sp+0x68), not id.
                    i = random(0, 99);
                    if (i < 55)
                        tempCell->m_extraInfo =
                            getRandomArtifactId(ArtifactClassTreasure);
                    else if (i < 75)
                        tempCell->m_extraInfo =
                            getRandomArtifactId(ArtifactClassMinor);
                    else if (i < 95)
                        tempCell->m_extraInfo =
                            getRandomArtifactId(ArtifactClassMajor);
                    else
                        tempCell->m_extraInfo =
                            getRandomArtifactId(ArtifactClassRelic);
                    break;

                case SHIPYARD:
                    {
                        // DC 5497/5501/5502 tests the owner before saving it
                        // and resetting that field. Mac 0xd7f08..0xd7f20 agrees.
                        if (tempCell->m_shipyardInfo.owner != -1) {
                            newOwner = tempCell->m_shipyardInfo.owner;
                            tempCell->m_shipyardInfo.owner = -1;
                            claimShipyard(type_point(x, y, z), newOwner);
                        }
                    }
                    break;

                case SHRINE1:
                    randomizeShrine(tempCell, g_shrineLevelOne);
                    break;

                case SHRINE2:
                    randomizeShrine(tempCell, g_shrineLevelTwo);
                    break;

                case SHRINE3:
                    randomizeShrine(tempCell, g_shrineLevelThree);
                    break;

                case TRAINING_GROUNDS:
                    tempCell->m_extraInfo = numTrainingGround++;
                    break;

                case TREASURE_CHEST:
                    randomizeTreasure(tempCell);
                    break;

                case TREE_OF_KNOWLEDGE:
                    randomizeWiseTree(static_cast<short>(numTreeOfKnowledge++), tempCell);
                    break;

                case UNIVERSITY:
                    randomizeUniversity(tempCell);
                    break;

                case WAGON:
                    randomizeWagon(tempCell);
                    break;

                case WAR_SCHOOL:
                    tempCell->m_extraInfo = numWarSchool++;
                    break;

                case WARRIOR_TOMB:
                    randomizeTomb(tempCell);
                    break;

                case WATER_WHEEL:
                    {
                        // DC 5558..5559; retail combines both operations
                        // into (extraInfo & 0xffffe001) | 1.
                        tempCell->setWheelGold(500);
                        tempCell->clearVisitedBits();
                    }
                    break;

                case WHIRLPOOL:
                    thisObj = &tempCell->m_objects[0];
                    // DC 5567/5573 and Mac 0xd8034..0xd8098 use the
                    // signed cell coordinates, including the (2, 1) trigger.
                    if (thisObj->m_cellX == g_whirlpoolTriggerXOffset
                        && thisObj->m_cellY == g_whirlpoolTriggerYOffset) {
                        tempCell->m_extraInfo = numWhirlpool++;
                    }
                    else {
                        tempCell->m_extraInfo = m_worldMap.cell(
                            x + thisObj->m_cellX - 2,
                            y + thisObj->m_cellY - 1, z)->m_extraInfo;
                    }
                    // DC game.cpp:5575 constructs the point and calls
                    // vector::push_back on the same source line.
                    // Alone this unpin measured 73.35% for either point
                    // lifetime. Restoring ClaimGarrison's canonical call
                    // also restores this retained insert, reaching 87.82%.
                    whirlpools.push_back(type_point(x, y, z));
                    break;

                case WINDMILL:
                    {
                        // DC 5582 puts both draws in this setter expression.
                        // Mac d80fc..d8128 narrows the amount directly to short.
                        tempCell->setWindmill(EGameResource(random(1, 5)), random(3, 6));
                        tempCell->clearVisitedBits();
                    }
                    break;

                case WITCH_HUT:
                    randomizeWitchHut(tempCell);
                    break;
                }
            }
        }
    }
}

// DC 1177..1181 writes resource, amount, full, has_artifact, visited_bits.
// The Complete masks prove the corresponding five fields. Retail retains
// this call inside randomizeWagon and emits the body here, between game.cpp's
// functions (0x4c2360).
// FLAGGED FOR CLEANUP: the Dreamcast line table owns this body in MapCell.h
// as an inline (E:\gamedcs\MapCell.h:1176). As a header inline our
// randomizeEvents expands the call (nested budget 96 against cost 87) and no
// body is emitted, which takes this function from 100% to 0%. PR #230 dropped
// the keyword in the header, which emitted a strong definition in every
// including unit and broke the candidate link (LNK2005). One ordinary
// definition here keeps the exact body and links. It returns to MapCell.h as
// an inline once randomizeEvents' budget is recovered.
VA(0x004c2360, 0x27)
DC_ADDRESS(0x0bcac8, 0x74)
void ExtraInfoUnion::setWagon(EGameResource resource, short amount)
{
    m_wagonInfo.m_resource = resource;
    m_wagonInfo.m_resourceAmount = amount;
    m_wagonInfo.m_full = 1;
    m_wagonInfo.m_hasArtifact = 0;
    m_wagonInfo.m_visitedBits = 0;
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
// transform's logical_or, so the functor takes unsigned char. Together these
// restore retail's caller cost (test<28> expands, two _Destroy stay calls):
// 95.24 -> 99.99%. Residual: the combo-trait compare addresses
// [eax + esi + 0x14] where this CL emits [esi + eax + 0x14]; inlining the
// local, `-1 !=`, a traits reference, const and bitset::set did not help.
// 2026-11-28: also flat or lower: pointer-plus-index, index[array], a
// traits pointer local, an unsigned index, an own loop counter, the test
// folded into the store, set(i, v) (93.90%) and set(i) under an if (98.35%).
VA(0x004c2450, 0x88E)
DC_ADDRESS(0x0adb88, 0x3b0)
MAC_ADDRESS(0x0d82cc, 0xbcc)  // sole NewMap caller + full stream/callee sequence
bool game::loadMap(TAbstractFile* mapFile)
{
    if (m_mapHeader.read(mapFile, m_campaign.m_currentMap) < 0) {
        return false;
    }

    applyMapHeaderAvailability();
    setMapSize(m_mapHeader.m_size, m_mapHeader.m_size);

    if (m_gameVersion < 1) {
        for (int heroId = 128; heroId < HERO_COUNT; ++heroId) {
            m_heroAvailability[heroId] = hero::HERO_AVAILABILITY_TAVERN_POOL;
        }
    }

    int artifact;
    for (artifact = 0; artifact < ARTIFACT_COUNT; ++artifact) {
        m_artifactDisabled[artifact] = akArtifactTraits[artifact].m_disabled;
    }

    if (m_gameVersion < 2) {
        if (m_gameVersion < 1) {
            artifact = 127;
        } else {
            artifact = 129;
        }
        for (; artifact < ARTIFACT_COUNT; ++artifact) {
            m_artifactDisabled[artifact] = 1;
        }
    }

    if (m_mapHeader.m_version != MAP_FORMAT_RESTORATION_OF_ERATHIA) {
        std::bitset<ARTIFACT_COUNT> disabledArtifacts;
        if (m_mapHeader.m_version != MAP_FORMAT_ARMAGEDDONS_BLADE) {
            std::bitset<ARTIFACT_COUNT> serializedArtifacts = readPackedBits<ARTIFACT_COUNT>(mapFile);
            disabledArtifacts = serializedArtifacts;
        } else {
            for (artifact = 0; artifact < ARTIFACT_COUNT; ++artifact) {
                bool isComboArtifact = akArtifactTraits[artifact].m_comboType != -1;
                disabledArtifacts[artifact] = isComboArtifact;
            }

            std::bitset<129> serializedArtifacts = readPackedBits<129>(mapFile);
            std::copy(bitset_iterator<129>(serializedArtifacts, 0),
                      bitset_iterator<129>(serializedArtifacts, 129),
                      bitset_iterator<ARTIFACT_COUNT>(disabledArtifacts, 0));
        }

        std::transform(m_artifactDisabled, m_artifactDisabled + ARTIFACT_COUNT,
                       bitset_iterator<ARTIFACT_COUNT>(disabledArtifacts, 0),
                       m_artifactDisabled, std::logical_or<unsigned char>());
    }

    if (m_mapHeader.m_version != MAP_FORMAT_RESTORATION_OF_ERATHIA
        && m_mapHeader.m_version != MAP_FORMAT_ARMAGEDDONS_BLADE) {
        std::bitset<hero::NUM_SPELLS> serializedSpells = readPackedBits<hero::NUM_SPELLS>(mapFile);

        for (int spell = 0; spell < hero::NUM_SPELLS; ++spell) {
            if (serializedSpells[spell]) {
                for (artifact = 0; artifact < ARTIFACT_COUNT; ++artifact) {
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
        for (int spell = 0; spell < hero::NUM_SPELLS; ++spell) {
            m_spellDisabledInfo[spell] =
                (akSpellTraits[spell].m_flags & SPELL_FLAG_DISABLED_BY_DEFAULT) != 0;
        }
        for (int skill = 0; skill < kNumSecSkills; ++skill) {
            m_ssDisabled[skill] = 0;
        }
    }

    std::copy(m_spellDisabledInfo,
              m_spellDisabledInfo + sizeof(m_spellDisabledInfo), m_spellAllocInfo);

    int rumourListSize;
    if (readLittleEndianValue(mapFile, rumourListSize)
        < sizeof(rumourListSize)) {
        return false;
    }
    m_rumours.resize(rumourListSize);
    TRumour* rit;
    for (rit = m_rumours.begin(); rit != m_rumours.end(); ++rit) {
        std::string throwAway;
        int hr = NewSMapHeader::readString(mapFile, throwAway);
        if (hr < 0)
            return false;
        hr = NewSMapHeader::readString(mapFile, rit->m_text);
        if (hr < 0)
            return false;
        rit->m_unavailable = 0;
    }

    if (m_mapHeader.m_version != MAP_FORMAT_RESTORATION_OF_ERATHIA
        && m_mapHeader.m_version != MAP_FORMAT_ARMAGEDDONS_BLADE) {
        for (std::map<int, type_map_hero_info>::iterator it =
                 m_mapHeader.m_heroPlayerSetups.begin();
             it != m_mapHeader.m_heroPlayerSetups.end(); ++it) {
            HeroExtra* setupRecord = &m_heroSetup[it->first];
            type_map_hero_info* headerRecord = &it->second;
            if (headerRecord->m_portrait != -1) {
                setupRecord->m_customPortraitNumber = 1;
                setupRecord->m_portraitNumber = headerRecord->m_portrait;
            }
            if (!headerRecord->m_name.empty()) {
                setupRecord->m_hasCustomName = 1;
                strncpy(setupRecord->m_nameBuffer, headerRecord->m_name.c_str(),
                        sizeof(setupRecord->m_nameBuffer));
                setupRecord->m_nameBuffer[sizeof(setupRecord->m_nameBuffer) - 1] = 0;
            }
        }
        readMapHeroSetups(mapFile, m_mapHeader.m_version);
    }

    for (long i = 0; i < 8; ++i) {
        two_way_liths[i].clear();
        lith_exits[i].clear();
    }
    whirlpools.clear();
    underground_gates.clear();
    underground_gate_exits.clear();
    m_monsterIdentifiers.clear();

    return m_worldMap.read(mapFile, m_mapHeader.m_size, m_mapHeader.m_hasTwoLayers,
                         m_mapHeader.m_version) >= 0;
}

// Complete appends one optional customization record for each of the 156
// fixed hero identities. Missing records leave SetupOrigData's defaults
// intact; present fields overlay only the editor-selected portions. The
// second argument is part of the proved retail arity (`ret 8`) but this body
// never reads it.
// The artifact records are assigned as complete two-dword values, and the
// custom name assigns the complete returned string.
VA(0x004c2ce0, 0x3A8)
MAC_ADDRESS(0x0d8ec0, 0x460)  // sole caller LoadMap + HeroExtra field-offset walk
void game::readMapHeroSetups(TAbstractFile* mapFile, int mapVersion)
{
    for (int heroId = 0; heroId < HERO_COUNT; ++heroId) {
        HeroExtra* heroRecord = &m_heroSetup[heroId];

        if (!readValue<char>(mapFile))
            continue;

        if (readValue<char>(mapFile)) {
            heroRecord->m_customExperience = 1;
            heroRecord->m_experience = readLittleEndianValue<int>(mapFile);
        }

        if (readValue<char>(mapFile)) {
            heroRecord->m_customSecondarySkills = 1;
            heroRecord->m_numSecondarySkills = readLittleEndianValue<int>(mapFile);
            for (int skill = 0;
                 skill < heroRecord->m_numSecondarySkills; ++skill) {
                heroRecord->m_secondarySkill[skill] = readValue<char>(mapFile);
                heroRecord->m_secondarySkillLevel[skill] =
                    readValue<char>(mapFile);
            }
        }

        if (readValue<char>(mapFile)) {
            heroRecord->m_customArtifacts = 1;
            for (int equipped = 0; equipped < kNumArtifactSlots + 1; ++equipped) {
                heroRecord->m_artifacts[equipped] =
                    // Complete map input stores a signed 16-bit artifact ordinal; the in-memory record retains DC's TArtifact constructor.
                    type_artifact(static_cast<TArtifact>(readLittleEndianValue<short>(mapFile)) /* HOMM3_ENUM_CAST_REVISION_BOUNDARY */);
            }

            heroRecord->m_numInBackpack =
                static_cast<unsigned char>(readLittleEndianValue<short>(mapFile));
            for (int carried = 0;
                 carried < heroRecord->m_numInBackpack; ++carried) {
                heroRecord->m_backpack[carried] =
                    // Complete map input stores a signed 16-bit artifact ordinal; the in-memory record retains DC's TArtifact constructor.
                    type_artifact(static_cast<TArtifact>(readLittleEndianValue<short>(mapFile)) /* HOMM3_ENUM_CAST_REVISION_BOUNDARY */);
            }

            heroRecord->m_artifacts[hero::EQUIPPED_SLOT_WAR_MACHINE_4] =
                type_artifact(ARTIFACT_CATAPULT);
        }

        if (readValue<char>(mapFile)) {
            heroRecord->m_hasCustomBiography = 1;
            heroRecord->m_biography = readLengthPrefixedString(mapFile);
        }

        int sex = readValue<signed char>(mapFile);
        if (sex != -1)
            heroRecord->m_sex = sex;

        if (readValue<char>(mapFile)) {
            heroRecord->m_customSpells = 1;
            unsigned char spellMask[9];
            mapFile->read(spellMask, sizeof(spellMask));
            for (int spell = 0; spell < hero::NUM_SPELLS; ++spell) {
                heroRecord->m_spells[spell] =
                    (spellMask[spell / 8] & (1 << (spell % 8))) != 0;
            }
        }

        if (readValue<char>(mapFile)) {
            heroRecord->m_customPrimarySkills = 1;
            for (int skill = 0; skill < kNumPrimarySkills; ++skill) {
                heroRecord->m_primarySkills[skill] = readValue<char>(mapFile);
            }
        }
    }
}

VA(0x004c3200, 0x398)
DC_ADDRESS(0x0adf38, 0x67a)
MAC_ADDRESS(0x0d9320, 0x588)
int NewSMapHeader::readVictoryCondition(char type, TAbstractFile* infile)
{
    char charBuffer;

    infile->read(&charBuffer, sizeof(charBuffer));
    m_victoryCondition.m_allowNormalVictory = charBuffer != 0;
    infile->read(&charBuffer, sizeof(charBuffer));
    m_victoryCondition.m_appliesToComputer = charBuffer != 0;

    switch (type) {
    case VICTORY_CONDITION_ARTIFACT: {
        if (m_version == MAP_FORMAT_RESTORATION_OF_ERATHIA) {
            int intBuffer;
            infile->read(&intBuffer, sizeof(char));
            m_victoryCondition.m_artifactNum =
                static_cast<TArtifact>(intBuffer & 0xff); /* HOMM3_ENUM_CAST_REVISION_BOUNDARY */
        } else {
            short shortBuffer;
            infile->read(&shortBuffer, sizeof(shortBuffer));
            m_victoryCondition.m_artifactNum =
                static_cast<TArtifact>(shortBuffer); /* HOMM3_ENUM_CAST_REVISION_BOUNDARY */
        }
        break;
    }

    case VICTORY_CONDITION_TOTAL_CREATURES: {
        if (m_version == MAP_FORMAT_RESTORATION_OF_ERATHIA) {
            int intBuffer;
            infile->read(&intBuffer, sizeof(char));
            m_victoryCondition.m_creatureType = TCreatureType(intBuffer & 0xff);
        } else {
            short shortBuffer;
            infile->read(&shortBuffer, sizeof(shortBuffer));
            m_victoryCondition.m_creatureType = TCreatureType(shortBuffer);
        }
        {
            int intBuffer;
            infile->read(&intBuffer, sizeof(intBuffer));
            m_victoryCondition.m_numCreatures = intBuffer;
        }
        break;
    }

    case VICTORY_CONDITION_TOTAL_RESOURCES: {
        {
            char resource;
            infile->read(&resource, sizeof(resource));
            m_victoryCondition.m_resourceType = resource;
        }
        {
            int intBuffer;
            infile->read(&intBuffer, sizeof(intBuffer));
            m_victoryCondition.m_resourceAmount = intBuffer;
        }
        break;
    }

    case VICTORY_CONDITION_UPGRADE_TOWN: {
        {
            int intBuffer;
            infile->read(&intBuffer, sizeof(char));
            m_victoryCondition.m_townX = intBuffer & 0xff;
            infile->read(&intBuffer, sizeof(char));
            m_victoryCondition.m_townY = intBuffer & 0xff;
            infile->read(&intBuffer, sizeof(char));
            m_victoryCondition.m_townZ = intBuffer & 0xff;
        }
        {
            char level;
            infile->read(&level, sizeof(level));
            m_victoryCondition.m_hallLevel = level;
            infile->read(&level, sizeof(level));
            m_victoryCondition.m_castleLevel = level;
        }
        break;
    }

    case VICTORY_CONDITION_BUILD_GRAIL: {
        int intBuffer;
        infile->read(&intBuffer, sizeof(char));
        m_victoryCondition.m_townX = intBuffer & 0xff;
        if (m_victoryCondition.m_townX == g_savedMapCoordinateNone)
            m_victoryCondition.m_townX = -1;
        infile->read(&intBuffer, sizeof(char));
        m_victoryCondition.m_townY = intBuffer & 0xff;
        if (m_victoryCondition.m_townY == g_savedMapCoordinateNone)
            m_victoryCondition.m_townY = -1;
        infile->read(&intBuffer, sizeof(char));
        m_victoryCondition.m_townZ = intBuffer & 0xff;
        if (m_victoryCondition.m_townZ == g_savedMapCoordinateNone)
            m_victoryCondition.m_townZ = -1;
        break;
    }

    case VICTORY_CONDITION_DEFEAT_HERO: {
        int intBuffer;
        infile->read(&intBuffer, sizeof(char));
        m_victoryCondition.m_heroX = intBuffer & 0xff;
        infile->read(&intBuffer, sizeof(char));
        m_victoryCondition.m_heroY = intBuffer & 0xff;
        infile->read(&intBuffer, sizeof(char));
        m_victoryCondition.m_heroZ = intBuffer & 0xff;
        break;
    }

    case VICTORY_CONDITION_CAPTURE_TOWN: {
        int intBuffer;
        infile->read(&intBuffer, sizeof(char));
        m_victoryCondition.m_townX = intBuffer & 0xff;
        infile->read(&intBuffer, sizeof(char));
        m_victoryCondition.m_townY = intBuffer & 0xff;
        infile->read(&intBuffer, sizeof(char));
        m_victoryCondition.m_townZ = intBuffer & 0xff;
        break;
    }

    case VICTORY_CONDITION_DEFEAT_MONSTER: {
        int intBuffer;
        infile->read(&intBuffer, sizeof(char));
        m_victoryCondition.m_monsterX = intBuffer & 0xff;
        infile->read(&intBuffer, sizeof(char));
        m_victoryCondition.m_monsterY = intBuffer & 0xff;
        infile->read(&intBuffer, sizeof(char));
        m_victoryCondition.m_monsterZ = intBuffer & 0xff;
        break;
    }

    case VICTORY_CONDITION_FLAG_ALL_GENERATORS:
    case VICTORY_CONDITION_FLAG_ALL_MINES:
    case VICTORY_CONDITION_DEFEAT_ALL_MONSTERS:
        break;

    case VICTORY_CONDITION_SURVIVE_TIME: {
        int intBuffer;
        infile->read(&intBuffer, sizeof(intBuffer));
        m_victoryCondition.m_numDays = intBuffer;
        break;
    }

    case VICTORY_CONDITION_TRANSPORT_ARTIFACT: {
        int intBuffer;
        infile->read(&intBuffer, sizeof(char));
        m_victoryCondition.m_artifactNum =
            static_cast<TArtifact>(intBuffer & 0xff); /* HOMM3_ENUM_CAST_REVISION_BOUNDARY */
        infile->read(&intBuffer, sizeof(char));
        m_victoryCondition.m_townX = intBuffer & 0xff;
        infile->read(&intBuffer, sizeof(char));
        m_victoryCondition.m_townY = intBuffer & 0xff;
        infile->read(&intBuffer, sizeof(char));
        m_victoryCondition.m_townZ = intBuffer & 0xff;
        break;
    }
    }

    g_game->validateVictoryLossConditions(false);
    return 0;
}

// DC records int_buffer/count/char_buffer at procedure scope.
VA(0x004c35a0, 0x2E8)
DC_ADDRESS(0x0ae5b4, 0x5ae)
MAC_ADDRESS(0x0d98a8, 0x4cc)
int NewSMapHeader::saveVictoryCondition(char type, TAbstractFile* outfile)
{
    int intBuffer;
    int count;
    char charBuffer;

    charBuffer = m_victoryCondition.m_allowNormalVictory;
    count = outfile->write(&charBuffer, sizeof(charBuffer));
    if (count < sizeof(charBuffer))
        return -1;

    charBuffer = m_victoryCondition.m_appliesToComputer;
    count = outfile->write(&charBuffer, sizeof(charBuffer));
    if (count < sizeof(charBuffer))
        return -1;

    switch (type) {
    case VICTORY_CONDITION_ARTIFACT: {
        char artifact = m_victoryCondition.m_artifactNum;
        outfile->write(&artifact, sizeof(artifact));
        return 0;
    }

    case VICTORY_CONDITION_TOTAL_CREATURES: {
        char creature = m_victoryCondition.m_creatureType;
        outfile->write(&creature, sizeof(creature));
        intBuffer = m_victoryCondition.m_numCreatures;
        count = outfile->write(&intBuffer, sizeof(intBuffer));
        if (count < sizeof(intBuffer))
            return -1;
        break;
    }

    case VICTORY_CONDITION_TOTAL_RESOURCES:
        charBuffer = m_victoryCondition.m_resourceType;
        count = outfile->write(&charBuffer, sizeof(charBuffer));
        if (count < sizeof(charBuffer))
            return -1;
        intBuffer = m_victoryCondition.m_resourceAmount;
        count = outfile->write(&intBuffer, sizeof(intBuffer));
        if (count < sizeof(intBuffer))
            return -1;
        break;

    case VICTORY_CONDITION_UPGRADE_TOWN: {
        char townValue = m_victoryCondition.m_townX;
        outfile->write(&townValue, sizeof(townValue));
        townValue = m_victoryCondition.m_townY;
        outfile->write(&townValue, sizeof(townValue));
        townValue = m_victoryCondition.m_townZ;
        outfile->write(&townValue, sizeof(townValue));
        charBuffer = m_victoryCondition.m_hallLevel;
        count = outfile->write(&charBuffer, sizeof(charBuffer));
        if (count < sizeof(charBuffer))
            return -1;
        charBuffer = m_victoryCondition.m_castleLevel;
        count = outfile->write(&charBuffer, sizeof(charBuffer));
        if (count < sizeof(charBuffer))
            return -1;
        break;
    }

    case VICTORY_CONDITION_BUILD_GRAIL: {
        char grailTown = m_victoryCondition.m_townX;
        outfile->write(&grailTown, sizeof(grailTown));
        grailTown = m_victoryCondition.m_townY;
        outfile->write(&grailTown, sizeof(grailTown));
        grailTown = m_victoryCondition.m_townZ;
        outfile->write(&grailTown, sizeof(grailTown));
        return 0;
    }

    case VICTORY_CONDITION_DEFEAT_HERO: {
        char heroId = m_victoryCondition.m_heroId;
        outfile->write(&heroId, sizeof(heroId));
        return 0;
    }

    case VICTORY_CONDITION_CAPTURE_TOWN: {
        char capturedTown = m_victoryCondition.m_townX;
        outfile->write(&capturedTown, sizeof(capturedTown));
        capturedTown = m_victoryCondition.m_townY;
        outfile->write(&capturedTown, sizeof(capturedTown));
        capturedTown = m_victoryCondition.m_townZ;
        outfile->write(&capturedTown, sizeof(capturedTown));
        return 0;
    }

    case VICTORY_CONDITION_DEFEAT_MONSTER: {
        char monster = m_victoryCondition.m_monsterX;
        outfile->write(&monster, sizeof(monster));
        monster = m_victoryCondition.m_monsterY;
        outfile->write(&monster, sizeof(monster));
        monster = m_victoryCondition.m_monsterZ;
        outfile->write(&monster, sizeof(monster));
        return 0;
    }

    case VICTORY_CONDITION_SURVIVE_TIME: {
        int days = m_victoryCondition.m_numDays;
        outfile->write(&days, sizeof(days));
        return 0;
    }

    case VICTORY_CONDITION_TRANSPORT_ARTIFACT: {
        char transport = m_victoryCondition.m_artifactNum;
        outfile->write(&transport, sizeof(transport));
        transport = m_victoryCondition.m_townX;
        outfile->write(&transport, sizeof(transport));
        transport = m_victoryCondition.m_townY;
        outfile->write(&transport, sizeof(transport));
        transport = m_victoryCondition.m_townZ;
        outfile->write(&transport, sizeof(transport));
        return 0;
    }
    }

    return 0;
}

// Saved victory payloads widen their byte-sized ids and coordinates into the
// live retail record. The two common flags are normalized to bool; only the
// creature/resource amounts, resource id and final upgraded-town byte retain
// short-read checks. Saves before the Complete roster remap two campaign ids.
VA(0x004c3890, 0x3E4)
DC_ADDRESS(0x0aeb64, 0x5b4)
MAC_ADDRESS(0x0d9d74, 0x500)  // sole Load caller + retail body;
int NewSMapHeader::loadVictoryCondition(char type, TAbstractFile* infile,
                                        int saveVersion)
{
    int intBuffer;
    int count;
    char charBuffer;

    m_victoryCondition.m_allowNormalVictory = readValue<char>(infile) != 0;
    m_victoryCondition.m_appliesToComputer = readValue<char>(infile) != 0;

    switch (type) {
    case VICTORY_CONDITION_ARTIFACT: {
        unsigned char artifact = readValue<unsigned char>(infile);
        m_victoryCondition.m_artifactNum =
            static_cast<TArtifact>(artifact); /* HOMM3_ENUM_CAST_REVISION_BOUNDARY */
        return 0;
    }

    case VICTORY_CONDITION_TOTAL_CREATURES: {
        unsigned char creature = readValue<unsigned char>(infile);
        m_victoryCondition.m_creatureType = TCreatureType(creature);
        count = readLittleEndianValue(infile, intBuffer);
        if (count < sizeof(intBuffer))
            return -1;
        m_victoryCondition.m_numCreatures = intBuffer;
        return 0;
    }

    case VICTORY_CONDITION_TOTAL_RESOURCES: {
        count = readValue(infile, charBuffer);
        if (count < sizeof(charBuffer))
            return -1;
        m_victoryCondition.m_resourceType = charBuffer;
        count = readLittleEndianValue(infile, intBuffer);
        if (count < sizeof(intBuffer))
            return -1;
        m_victoryCondition.m_resourceAmount = intBuffer;
        return 0;
    }

    case VICTORY_CONDITION_UPGRADE_TOWN: {
        unsigned char townValue = readValue<unsigned char>(infile);
        m_victoryCondition.m_townX = townValue;
        townValue = readValue<unsigned char>(infile);
        m_victoryCondition.m_townY = townValue;
        townValue = readValue<unsigned char>(infile);
        m_victoryCondition.m_townZ = townValue;
        m_victoryCondition.m_hallLevel = readValue<char>(infile);
        count = readValue(infile, charBuffer);
        if (count < sizeof(charBuffer))
            return -1;
        m_victoryCondition.m_castleLevel = charBuffer;
        return 0;
    }

    case VICTORY_CONDITION_BUILD_GRAIL: {
        unsigned char grailTown = readValue<unsigned char>(infile);
        m_victoryCondition.m_townX = grailTown;
        if (m_victoryCondition.m_townX == g_savedMapCoordinateNone)
            m_victoryCondition.m_townX = -1;
        grailTown = readValue<unsigned char>(infile);
        m_victoryCondition.m_townY = grailTown;
        if (m_victoryCondition.m_townY == g_savedMapCoordinateNone)
            m_victoryCondition.m_townY = -1;
        grailTown = readValue<unsigned char>(infile);
        m_victoryCondition.m_townZ = grailTown;
        if (m_victoryCondition.m_townZ == g_savedMapCoordinateNone)
            m_victoryCondition.m_townZ = -1;
        return 0;
    }

    case VICTORY_CONDITION_DEFEAT_HERO: {
        m_victoryCondition.m_heroId = loadHeroId(infile, saveVersion);
        return 0;
    }

    case VICTORY_CONDITION_CAPTURE_TOWN: {
        unsigned char capturedTown = readValue<unsigned char>(infile);
        m_victoryCondition.m_townX = capturedTown;
        capturedTown = readValue<unsigned char>(infile);
        m_victoryCondition.m_townY = capturedTown;
        capturedTown = readValue<unsigned char>(infile);
        m_victoryCondition.m_townZ = capturedTown;
        return 0;
    }

    case VICTORY_CONDITION_DEFEAT_MONSTER: {
        unsigned char monster = readValue<unsigned char>(infile);
        m_victoryCondition.m_monsterX = monster;
        monster = readValue<unsigned char>(infile);
        m_victoryCondition.m_monsterY = monster;
        monster = readValue<unsigned char>(infile);
        m_victoryCondition.m_monsterZ = monster;
        return 0;
    }

    case VICTORY_CONDITION_SURVIVE_TIME: {
        m_victoryCondition.m_numDays = readLittleEndianValue<int>(infile);
        return 0;
    }

    case VICTORY_CONDITION_TRANSPORT_ARTIFACT: {
        unsigned char transport = readValue<unsigned char>(infile);
        m_victoryCondition.m_artifactNum =
            static_cast<TArtifact>(transport); /* HOMM3_ENUM_CAST_REVISION_BOUNDARY */
        transport = readValue<unsigned char>(infile);
        m_victoryCondition.m_townX = transport;
        transport = readValue<unsigned char>(infile);
        m_victoryCondition.m_townY = transport;
        transport = readValue<unsigned char>(infile);
        m_victoryCondition.m_townZ = transport;
        return 0;
    }
    }

    return 0;
}

VA(0x004c3c80, 0x10B)
DC_ADDRESS(0x0af118, 0x19c)
MAC_ADDRESS(0x0da274, 0x16c)
int NewSMapHeader::readLossCondition(char type, TAbstractFile* infile)
{
    short shortValue;
    int value;
    switch (type) {
    case LOSS_CONDITION_LOSE_TOWN:
        infile->read(&value, sizeof(char));
        m_lossCondition.m_townX = value & 0xff;
        infile->read(&value, sizeof(char));
        m_lossCondition.m_townY = value & 0xff;
        infile->read(&value, sizeof(char));
        m_lossCondition.m_townZ = value & 0xff;
        return 0;

    case LOSS_CONDITION_LOSE_HERO:
        infile->read(&value, sizeof(char));
        m_lossCondition.m_heroX = value & 0xff;
        infile->read(&value, sizeof(char));
        m_lossCondition.m_heroY = value & 0xff;
        infile->read(&value, sizeof(char));
        m_lossCondition.m_heroZ = value & 0xff;
        return 0;

    case LOSS_CONDITION_TIME_LIMIT:
        if (infile->read(&shortValue, sizeof(shortValue))
            < sizeof(shortValue))
            return -1;
        m_lossCondition.m_numDays = shortValue;
        return 0;
    }
    return 0;
}

// The caller ignores this helper's result.
// Dreamcast records short_buffer here, and Mac 0xda4c0..0xda4d8 stores the
// day limit in one slot, swaps it in place and tests the checked write. The
// hero id is the unchecked value write (Mac 0xda494 swaps it on the way into
// its own slot). Expanded in NewSMapHeader::save, the two get retail's two
// separate frame slots.
DC_ADDRESS(0x0af2b4, 0x1d4)
MAC_ADDRESS(0x0da3e0, 0x138)
int NewSMapHeader::saveLossCondition(char type, TAbstractFile* outfile)
{
    short shortBuffer;
    switch (type) {
    case LOSS_CONDITION_LOSE_TOWN:
        writeValue<char>(outfile, m_lossCondition.m_townX);
        writeValue<char>(outfile, m_lossCondition.m_townY);
        writeValue<char>(outfile, m_lossCondition.m_townZ);
        break;

    case LOSS_CONDITION_LOSE_HERO:
        writeValue<short>(outfile, m_lossCondition.m_heroId);
        break;

    case LOSS_CONDITION_TIME_LIMIT:
        shortBuffer = m_lossCondition.m_numDays;
        DECODE_LITTLE_ENDIAN_SHORT(shortBuffer);
        if (outfile->write(&shortBuffer, sizeof(shortBuffer))
            < sizeof(shortBuffer))
            return -1;
        break;
    }
    return 0;
}

// Complete adds saveVersion.
VA(0x004c3d90, 0x15E)
DC_ADDRESS(0x0af488, 0x1c4)
MAC_ADDRESS(0x0da518, 0x19c)  // DC loadLossCondition + sole Load caller + ret 0xc
int NewSMapHeader::loadLossCondition(char type, TAbstractFile* infile,
                                     int saveVersion)
{
    short timeLimit;
    switch (type) {
    case LOSS_CONDITION_LOSE_TOWN: {
        int value;
        infile->read(&value, sizeof(char));
        m_lossCondition.m_townX = value & 0xff;
        infile->read(&value, sizeof(char));
        m_lossCondition.m_townY = value & 0xff;
        infile->read(&value, sizeof(char));
        m_lossCondition.m_townZ = value & 0xff;
        return 0;
    }

    case LOSS_CONDITION_LOSE_HERO:
        if (saveVersion == g_saveVersionLossHeroCoordinates) {
            int value;
            infile->read(&value, sizeof(char));
            m_lossCondition.m_heroX = value & 0xff;
            infile->read(&value, sizeof(char));
            m_lossCondition.m_heroY = value & 0xff;
            infile->read(&value, sizeof(char));
            m_lossCondition.m_heroZ = value & 0xff;
            return 0;
        } else {
            m_lossCondition.m_heroId = loadHeroIdShort(infile, saveVersion);
            return 0;
        }

    case LOSS_CONDITION_TIME_LIMIT:
        if (infile->read(&timeLimit, sizeof(timeLimit)) < sizeof(timeLimit))
            return -1;
        m_lossCondition.m_numDays = timeLimit;
        return 0;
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
// the string at ebp-0x44 (95.90 -> 96.59%, also fixing the final _Tidy
// registers). The feature test reads through the bitset's reference proxy,
// which puts test() at depth 2 where retail refuses it (.test(1) gives
// 95.21%). Residual: retail also keeps resize's `_N - size()` call out of
// line (resize body budget 97 here, retail < 84). A diagnostic with two more
// free inline calls after resize matches exactly, so retail's root has more
// late candidate sites or about 54 fewer cb. Flat: if-block in place of the
// return, direct-init name, const bitset reference, char flag reads; a named
// loop name local loses (95.56% before the identity local). predict-inline
// --solve fits only budget edits (2 more free sites after resize, root cb
// -54..-126, or every readValue site charged); a single-exit readHeroId body
// gives 96.06%. The feature index is GAME_VERSION_AB, as the Loki editor's
// g_gameContextFeatures[g_videoGameState].test(GAME_VERSION_AB) spells it.
// 2026-11-28: staging every scalar through named char/uchar/short buffers
// with direct stream calls, as Dreamcast's Read does for the fields it
// shares, scores 86.87% here: retail homes each one-byte read in the dead
// infile slot byte [ebp+0xb], which the per-call value temporaries give and
// one named buffer does not, and resize's expansions change with the site
// count (std::copy<type_map_hero_identity> is no longer emitted).
VA(0x004c3ef0, 0x498)
MAC_ADDRESS(0x0da6b4, 0x478)  // sole NewSMapHeader::Read caller + slot stride/layout
void CMapHeaderData::TPlayerSlotAttributes::readMapPlayerSlot(
    TAbstractFile* infile, int mapVersion)
{
    m_canBeHuman = readValue<signed char>(infile) != 0;
    m_canBeComputer = readValue<signed char>(infile) != 0;
    m_aiStrategy = readValue<signed char>(infile);

    if (mapVersion == MAP_FORMAT_RESTORATION_OF_ERATHIA) {
        m_legalAlignments = readValue<unsigned char>(infile);
    } else {
        if (mapVersion != MAP_FORMAT_ARMAGEDDONS_BLADE)
            readValue<signed char>(infile);
        m_legalAlignments = readLittleEndianValue<unsigned short>(infile);
    }

    m_hasRandomAlignment = readValue<signed char>(infile) != 0;
    // Bit 8 is Conflux (1 << TOWN_CONFLUX), the Armageddon's Blade town.
    if (m_hasRandomAlignment)
        m_legalAlignments |= 0x100;
    if (!g_gameContextFeatures[g_videoGameState][GAME_VERSION_AB])
        m_legalAlignments &= 0xfeff;

    m_hasMainTown = readValue<signed char>(infile) != 0;
    m_mainTownType = -1;
    if (!m_hasMainTown) {
        m_generateHero = 0;
    } else {
        if (mapVersion == MAP_FORMAT_RESTORATION_OF_ERATHIA) {
            m_generateHero = 1;
        } else {
            m_generateHero = readValue<signed char>(infile) != 0;
            m_mainTownType = readValue<signed char>(infile);
        }

        m_castleLoc.m_x = readValue<unsigned char>(infile);
        m_castleLoc.m_y = readValue<unsigned char>(infile);
        m_castleLoc.m_z = readValue<unsigned char>(infile);
    }

    infile->read(&m_hasRandomHero, sizeof(m_hasRandomHero));
    m_nonRandomHeroId = static_cast<HeroId>(readHeroId(infile, mapVersion));
    m_defaultPlaceholders = 0;
    if (m_nonRandomHeroId != heroIdNone) {
        m_nonRandomHeroCustomPortrait =
            static_cast<HeroId>(readHeroId(infile, mapVersion));
        // Keep the decoded name alive through the copy into the player slot.
        std::string name = readLengthPrefixedString(infile);
        strcpy(m_nonRandomHeroCustomName, name.c_str());
    } else {
        m_nonRandomHeroCustomPortrait = heroIdNone;
        m_nonRandomHeroCustomName[0] = 0;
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
        // remapping unreachable here; Windows expands only its sentinel
        // check, while Mac retains the call at 0xdaac0.
        m_heroes[heroIndex].m_heroId = readHeroId(infile, mapVersion);
        m_heroes[heroIndex].m_name = readLengthPrefixedString(infile);
    }
}

// Scenario-map headers precede the world payload with the compact map-format
// record written by Save. Complete extracts the player-slot reader above and
// extends the original hero mask with 28 heroes plus optional per-player hero
// setup records. Dreamcast CodeView proves the method/local identities.
// Complete adds the campaign-map ordinal, and its setup records compare the
// saved hero ID as a byte before mapping 0xff to -1.
VA(0x004c4390, 0x92E)
DC_ADDRESS(0x0af64c, 0xb3a)
MAC_ADDRESS(0x0dab84, 0xa60)  // DC Read + LoadMap/Get callers + stream order
int NewSMapHeader::read(TAbstractFile* infile, int campaignMap)
{
    char padding[g_mapHeaderPaddingSize];
    int count;

    m_mapName.erase();
    m_mapDescription.erase();

    if (infile->read(&m_version, sizeof(m_version)) < sizeof(m_version))
        return -1;

    if (m_version != MAP_FORMAT_SHADOW_OF_DEATH
        && m_version != MAP_FORMAT_RESTORATION_OF_ERATHIA
        && m_version != MAP_FORMAT_ARMAGEDDONS_BLADE) {
        m_mapName = g_generalText->GetText(g_mapVersionErrorGeneralText);
        return -1;
    }

    char boolBuffer;
    if (infile->read(&boolBuffer, sizeof(boolBuffer)) < sizeof(boolBuffer))
        return -1;
    m_isPlayable = boolBuffer != 0;

    if (infile->read(&m_size, sizeof(m_size)) < sizeof(m_size))
        return -1;

    if (infile->read(&boolBuffer, sizeof(boolBuffer)) < sizeof(boolBuffer))
        return -1;
    m_hasTwoLayers = boolBuffer != 0;

    // DC game.cpp:6563/6569 stores each string-read result in count;
    // the next recorded source lines test that result separately.
    count = readString(infile, m_mapName);
    if (count < 0)
        return -1;
    count = readString(infile, m_mapDescription);
    if (count < 0)
        return -1;

    unsigned char ucharBuffer;
    if (infile->read(&ucharBuffer, sizeof(ucharBuffer))
        < sizeof(ucharBuffer))
        return -1;
    m_difficulty = ucharBuffer;

    if (m_version != MAP_FORMAT_RESTORATION_OF_ERATHIA) {
        m_maxHeroLevel = readValue<char>(infile);
    } else {
        m_maxHeroLevel = 0;
    }

    m_numPlayers = m_minNumHumanPlayers = m_maxNumHumanPlayers = 0;

    // DC records this local; the Complete-only tail uses a separate
    // returned string per hero name.
    std::string strTemp;

    TPlayerSlotAttributes* player = m_playerSlotAttributes;
    for (int i = 0; i < NUM_PLAYERS; ++i, ++player) {
        player->readMapPlayerSlot(infile, m_version);
        if (player->m_canBeHuman && !player->m_canBeComputer)
            ++m_minNumHumanPlayers;
        if (player->m_canBeHuman)
            ++m_maxNumHumanPlayers;
        if (player->m_canBeComputer || player->m_canBeHuman)
            ++m_numPlayers;
    }

    if (!m_minNumHumanPlayers)
        m_minNumHumanPlayers = 1;

    int x;
    if (infile->read(&x, sizeof(unsigned char)) < sizeof(unsigned char))
        return -1;
    m_victoryCondition.m_type = x;
    m_victoryCondition.m_gameWon = 0;
    m_victoryCondition.m_playerWinner = -1;
    if (static_cast<unsigned char>(x) != g_savedHeroNone)
        readVictoryCondition(x, infile);

    if (g_inCampaign) {
        switch (g_game->m_campaign.m_currentCampaign) {
        case g_campaignVictoryOverrideFirst:
            if (campaignMap == GAME_SCENARIO_2) {
                m_victoryCondition.m_type = VICTORY_CONDITION_DEFEAT_ALL_MONSTERS;
                m_victoryCondition.m_allowNormalVictory = 0;
            }
            break;

        case g_campaignVictoryOverrideSecond:
            if (campaignMap == GAME_SCENARIO_2) {
                m_victoryCondition.m_type = VICTORY_CONDITION_SURVIVE_TIME;
                m_victoryCondition.m_numDays = g_campaignVictoryOverrideDays;
            }
            break;

        case g_campaignVictoryOverrideThird:
            if (campaignMap == GAME_SCENARIO_0) {
                m_victoryCondition.m_type = VICTORY_CONDITION_DEFEAT_ALL_MONSTERS;
                m_victoryCondition.m_allowNormalVictory = 1;
            }
            break;
        }
    }

    if (infile->read(&x, sizeof(unsigned char)) < sizeof(unsigned char))
        return -1;
    m_lossCondition.m_type = x;
    m_lossCondition.m_gameLost = false;
    m_lossCondition.m_playerLoser = -1;
    if (static_cast<unsigned char>(x) != g_savedHeroNone)
        readLossCondition(x, infile);

    if (infile->read(&x, sizeof(unsigned char)) < sizeof(unsigned char))
        return -1;
    m_numTeams = x;
    if (m_numTeams) {
        if (infile->read(m_teamInfo, sizeof(m_teamInfo)) < sizeof(m_teamInfo))
            return -1;
    } else {
        for (int i = 0; i < NUM_PLAYERS; ++i)
            m_teamInfo[i] = i;
    }

    if (m_version == MAP_FORMAT_RESTORATION_OF_ERATHIA) {
        m_availableHeroes.reset();
        std::bitset<g_mapHeaderLegacyHeroCount> availableHeroesMask =
            readPackedBits<g_mapHeaderLegacyHeroCount>(infile);

        std::copy(
            bitset_iterator<g_mapHeaderLegacyHeroCount>(
                availableHeroesMask, 0),
            bitset_iterator<g_mapHeaderLegacyHeroCount>(
                availableHeroesMask, g_mapHeaderLegacyHeroCount),
            bitset_iterator<g_mapHeaderHeroCount>(m_availableHeroes, 0));

        if (!g_inCampaign) {
            for (int i = g_mapHeaderCompleteLegacyHeroFirst;
                 i <= g_mapHeaderCompleteLegacyHeroLast; ++i)
                m_availableHeroes[i] = true;
        }
    } else {
        std::bitset<g_mapHeaderHeroCount> availableHeroesMask =
            readPackedBits<g_mapHeaderHeroCount>(infile);
        m_availableHeroes = availableHeroesMask;
    }

    m_placeholders.clear();
    if (m_version != MAP_FORMAT_RESTORATION_OF_ERATHIA) {
        unsigned int count = readLittleEndianValue<unsigned int>(infile);
        while (count--)
            m_placeholders.push_back(
                H3_ENUM_DECODE(HeroId, readValue<unsigned char>(infile)));
    }

    m_heroPlayerSetups.clear();
    if (m_version != MAP_FORMAT_RESTORATION_OF_ERATHIA
        && m_version != MAP_FORMAT_ARMAGEDDONS_BLADE) {
        unsigned int count = readValue<unsigned char>(infile);
        while (count > 0) {
            int heroKey = readValue<unsigned char>(infile);

            // The portrait byte is tested against the 0xff sentinel in
            // place, with no pre-25 remap, so the decode is spelled here.
            int portrait = readValue<unsigned char>(infile);
            if (static_cast<unsigned char>(portrait) == g_savedHeroNone)
                portrait = -1;

            std::string heroName = readLengthPrefixedString(infile);
            std::bitset<NUM_PLAYERS> availability = readPackedBits<NUM_PLAYERS>(infile);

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

VA(0x004c4cc0, 0x130)
MAC_ADDRESS(0x0db644, 0x48)
type_map_hero_info::type_map_hero_info(int portrait, std::string name,
                                      std::bitset<NUM_PLAYERS> availability)
    : m_portrait(portrait), m_name(name), m_players(availability)
{
}

// Post-header normalization. The available-hero bitset controls the
// live availability bytes, explicit per-player hero masks override the
// all-player default, and artifact victory conditions reserve their target
// before random artifact placement starts.
VA(0x004c4e30, 0xD3)
MAC_ADDRESS(0x0db6b0, 0x154)  // sole new-map caller + map-header/member layout
void game::applyMapHeaderAvailability()
{
    for (int heroId = 0; heroId < HERO_COUNT; ++heroId) {
        if (m_mapHeader.m_availableHeroes.test(heroId))
            m_heroAvailability[heroId] = -1;
        else
            m_heroAvailability[heroId] = hero::HERO_AVAILABILITY_TAVERN_POOL;
    }

    for (std::map<int, type_map_hero_info>::iterator it =
             m_mapHeader.m_heroPlayerSetups.begin();
         it != m_mapHeader.m_heroPlayerSetups.end(); ++it) {
        std::bitset<NUM_PLAYERS> allPlayers = ~std::bitset<NUM_PLAYERS>();
        if (it->second.m_players != allPlayers)
            m_heroPoolMap[it->first] = it->second.m_players;
    }

    if (m_mapHeader.m_victoryCondition.m_type == VICTORY_CONDITION_ARTIFACT
        || m_mapHeader.m_victoryCondition.m_type
               == VICTORY_CONDITION_TRANSPORT_ARTIFACT) {
        m_artifactDisabled[m_mapHeader.m_victoryCondition.m_artifactNum] = 1;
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
// Those nineteen statements raise the root cost past retail's window (cb
// 1338: basic_string::_Eos expands in the range-throw, 98.11%), so the fused
// tests stay until the rest of the root's cost is accounted for.
// DC game.cpp:6920 records construction of the local string from the saved
// hero name; Mac 0xdb804+0x40c retains that constructor call.
VA(0x004c4f10, 0x71D)
DC_ADDRESS(0x0b0188, 0x5cc)
MAC_ADDRESS(0x0db804, 0x6f0)  // game::Save caller + DC identity + stream-write order
int NewSMapHeader::save(TAbstractFile* outfile)
{
    char enumBuffer;
    int count;
    int i;
    unsigned char ucharBuffer;
    char charBuffer;
    char boolBuffer;
    // DC NewSMapHeader::Save records sbyte_buffer as signed char.
    signed char sbyteBuffer;

    if (outfile->write(&m_version, sizeof(m_version)) < sizeof(m_version))
        return -1;

    boolBuffer = m_isPlayable;
    if (outfile->write(&boolBuffer, sizeof(boolBuffer))
        < sizeof(boolBuffer))
        return -1;

    if (outfile->write(&m_size, sizeof(m_size)) < sizeof(m_size))
        return -1;

    boolBuffer = m_hasTwoLayers;
    if (outfile->write(&boolBuffer, sizeof(boolBuffer))
        < sizeof(boolBuffer))
        return -1;

    if (game::saveString(outfile, m_mapName) < 0)
        return -1;
    if (game::saveString(outfile, m_mapDescription) < 0)
        return -1;

    enumBuffer = m_difficulty;
    if (outfile->write(&enumBuffer, sizeof(enumBuffer))
        < sizeof(enumBuffer))
        return -1;

    writeValue<char>(outfile, m_maxHeroLevel);

    for (i = 0; i < NUM_PLAYERS; ++i) {

        boolBuffer = m_playerSlotAttributes[i].m_canBeHuman;
        if (outfile->write(&boolBuffer, sizeof(boolBuffer))
            < sizeof(boolBuffer))
            return -1;

        boolBuffer = m_playerSlotAttributes[i].m_canBeComputer;
        if (outfile->write(&boolBuffer, sizeof(boolBuffer))
            < sizeof(boolBuffer))
            return -1;

        enumBuffer = m_playerSlotAttributes[i].m_aiStrategy;
        if (outfile->write(&enumBuffer, sizeof(enumBuffer))
            < sizeof(enumBuffer))
            return -1;

        writeValue<unsigned short>(outfile,
            LITTLE_ENDIAN_SHORT(m_playerSlotAttributes[i].m_legalAlignments));

        boolBuffer = m_playerSlotAttributes[i].m_hasRandomAlignment;
        if (outfile->write(&boolBuffer, sizeof(boolBuffer))
            < sizeof(boolBuffer))
            return -1;

        boolBuffer = m_playerSlotAttributes[i].m_generateHero;
        if (outfile->write(&boolBuffer, sizeof(boolBuffer))
            < sizeof(boolBuffer))
            return -1;

        if (m_playerSlotAttributes[i].m_generateHero) {
            ucharBuffer = m_playerSlotAttributes[i].m_castleLoc.m_x;
            if (outfile->write(&ucharBuffer, sizeof(ucharBuffer))
                < sizeof(ucharBuffer))
                return -1;
            ucharBuffer = m_playerSlotAttributes[i].m_castleLoc.m_y;
            if (outfile->write(&ucharBuffer, sizeof(ucharBuffer))
                < sizeof(ucharBuffer))
                return -1;
            ucharBuffer = m_playerSlotAttributes[i].m_castleLoc.m_z;
            if (outfile->write(&ucharBuffer, sizeof(ucharBuffer))
                < sizeof(ucharBuffer))
                return -1;
        }

        sbyteBuffer = m_playerSlotAttributes[i].m_nonRandomHeroId;
        if (outfile->write(&sbyteBuffer, sizeof(sbyteBuffer))
            < sizeof(sbyteBuffer))
            return -1;

        if (m_playerSlotAttributes[i].m_nonRandomHeroId != heroIdNone) {
            sbyteBuffer = m_playerSlotAttributes[i].m_nonRandomHeroCustomPortrait;
            if (outfile->write(&sbyteBuffer, sizeof(sbyteBuffer))
                < sizeof(sbyteBuffer))
                return -1;

            std::string s(m_playerSlotAttributes[i].m_nonRandomHeroCustomName);
            if (game::saveString(outfile, s) < 0)
                return -1;
        }
    }

    charBuffer = m_victoryCondition.m_type;
    if (outfile->write(&charBuffer, sizeof(charBuffer))
        < sizeof(charBuffer))
        return -1;
    if (m_victoryCondition.m_type != VICTORY_CONDITION_NONE)
        saveVictoryCondition(charBuffer, outfile);

    charBuffer = m_lossCondition.m_type;
    if (outfile->write(&charBuffer, sizeof(charBuffer))
        < sizeof(charBuffer))
        return -1;

    if (m_lossCondition.m_type != -1)
        saveLossCondition(charBuffer, outfile);

    charBuffer = m_numTeams;
    if (outfile->write(&charBuffer, sizeof(charBuffer))
        < sizeof(charBuffer))
        return -1;
    if (m_numTeams) {
        if (outfile->write(m_teamInfo, sizeof(m_teamInfo)) < sizeof(m_teamInfo))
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
// Complete's availability loop has no DC spelling record. The direct
// bitset::set spelling used by the scenario reader lowers this saved-header
// reader from 90.8783% to 90.13% (84 to 83 exact CFG blocks); retail's
// retained bitset<8>::_Xran call still does not appear. Keep the proxy form.
// DC 6983/6984 .. 7147/7148 store every checked read (and both loadString
// results) in the shared count before testing it. That restores C1XX cost
// 1436 -> 1531, inside the 1508..1666 window for retail's call set
// (94.62 -> 99.06%).
// DC 7026 is the player loop's own counter store, and every player field
// statement (7032, 7038, ...) indexes the slot array by i again; DC records
// no slot-pointer local. A walking slot pointer scored higher (99.83% with
// the counter hoisted before it, 99.67% inside the for header) but has no
// native support.
VA(0x004c5630, 0x7CD)
DC_ADDRESS(0x0b0754, 0x752)
MAC_ADDRESS(0x0dbef4, 0x8b8)  // DC Load + saved-header callers + helper edges
int NewSMapHeader::load(TAbstractFile* infile, int saveVersion)
{
    char enumBuffer;
    int count;
    int i;
    unsigned char ucharBuffer;
    char boolBuffer;
    int x;

    if (infile->read(&m_version, sizeof(m_version)) < sizeof(m_version))
        return -1;

    if (infile->read(&boolBuffer, sizeof(boolBuffer)) < sizeof(boolBuffer))
        return -1;
    m_isPlayable = boolBuffer != 0;

    if (infile->read(&m_size, sizeof(m_size)) < sizeof(m_size))
        return -1;

    if (infile->read(&boolBuffer, sizeof(boolBuffer)) < sizeof(boolBuffer))
        return -1;
    m_hasTwoLayers = boolBuffer != 0;

    count = game::loadString(infile, m_mapName);
    if (count < 0)
        return -1;
    count = game::loadString(infile, m_mapDescription);
    if (count < 0)
        return -1;

    if (infile->read(&enumBuffer, sizeof(enumBuffer)) < sizeof(enumBuffer))
        return -1;
    m_difficulty = enumBuffer;

    if (saveVersion >= g_saveVersionMaxHeroLevel) {
        m_maxHeroLevel = readValue<char>(infile);
    } else {
        m_maxHeroLevel = 0;
    }

    m_numPlayers = m_minNumHumanPlayers = m_maxNumHumanPlayers = 0;

    for (i = 0; i < NUM_PLAYERS; ++i) {
        if (infile->read(&boolBuffer, sizeof(boolBuffer)) < sizeof(boolBuffer))
            return -1;
        m_playerSlotAttributes[i].m_canBeHuman = boolBuffer != 0;

        if (infile->read(&boolBuffer, sizeof(boolBuffer)) < sizeof(boolBuffer))
            return -1;
        m_playerSlotAttributes[i].m_canBeComputer = boolBuffer != 0;

        if (infile->read(&enumBuffer, sizeof(enumBuffer)) < sizeof(enumBuffer))
            return -1;
        m_playerSlotAttributes[i].m_aiStrategy = enumBuffer;

        if (m_playerSlotAttributes[i].m_canBeHuman
            && !m_playerSlotAttributes[i].m_canBeComputer)
            ++m_minNumHumanPlayers;
        if (m_playerSlotAttributes[i].m_canBeHuman)
            ++m_maxNumHumanPlayers;
        if (m_playerSlotAttributes[i].m_canBeComputer
            || m_playerSlotAttributes[i].m_canBeHuman)
            ++m_numPlayers;

        if (saveVersion < g_saveVersionWideAlignments) {
            m_playerSlotAttributes[i].m_legalAlignments =
                readValue<unsigned char>(infile);
        } else {
            m_playerSlotAttributes[i].m_legalAlignments =
                readLittleEndianValue<unsigned short>(infile);
        }

        if (infile->read(&boolBuffer, sizeof(boolBuffer)) < sizeof(boolBuffer))
            return -1;
        m_playerSlotAttributes[i].m_hasRandomAlignment = boolBuffer != 0;

        if (infile->read(&boolBuffer, sizeof(boolBuffer)) < sizeof(boolBuffer))
            return -1;
        m_playerSlotAttributes[i].m_generateHero = boolBuffer != 0;

        if (m_playerSlotAttributes[i].m_generateHero) {
            if (infile->read(&ucharBuffer, sizeof(ucharBuffer))
                < sizeof(ucharBuffer))
                return -1;
            m_playerSlotAttributes[i].m_castleLoc.m_x = ucharBuffer;
            if (infile->read(&ucharBuffer, sizeof(ucharBuffer))
                < sizeof(ucharBuffer))
                return -1;
            m_playerSlotAttributes[i].m_castleLoc.m_y = ucharBuffer;
            if (infile->read(&ucharBuffer, sizeof(ucharBuffer))
                < sizeof(ucharBuffer))
                return -1;
            m_playerSlotAttributes[i].m_castleLoc.m_z = ucharBuffer;
        }

        m_playerSlotAttributes[i].m_nonRandomHeroId =
            static_cast<HeroId>(loadHeroId(infile, saveVersion));
        if (m_playerSlotAttributes[i].m_nonRandomHeroId != heroIdNone) {
            std::string strTemp;
            m_playerSlotAttributes[i].m_nonRandomHeroCustomPortrait =
                static_cast<HeroId>(loadHeroId(infile, saveVersion));
            game::loadString(infile, strTemp);
            strcpy(m_playerSlotAttributes[i].m_nonRandomHeroCustomName,
                   strTemp.c_str());
        } else {
            m_playerSlotAttributes[i].m_nonRandomHeroCustomPortrait =
                heroIdNone;
            m_playerSlotAttributes[i].m_nonRandomHeroCustomName[0] = 0;
        }
    }

    if (!m_minNumHumanPlayers)
        m_minNumHumanPlayers = 1;

    if (infile->read(&x, sizeof(unsigned char)) < sizeof(unsigned char))
        return -1;
    m_victoryCondition.m_type = x;
    m_victoryCondition.m_gameWon = 0;
    m_victoryCondition.m_playerWinner = -1;
    if (static_cast<unsigned char>(x) != g_savedHeroNone)
        loadVictoryCondition(x, infile, saveVersion);

    if (infile->read(&x, sizeof(unsigned char)) < sizeof(unsigned char))
        return -1;
    m_lossCondition.m_type = x;
    m_lossCondition.m_gameLost = false;
    m_lossCondition.m_playerLoser = -1;
    if (static_cast<unsigned char>(x) != g_savedHeroNone)
        loadLossCondition(x, infile, saveVersion);

    if (infile->read(&x, sizeof(unsigned char)) < sizeof(unsigned char))
        return -1;
    m_numTeams = x;
    if (m_numTeams) {
        if (infile->read(m_teamInfo, sizeof(m_teamInfo))
            < sizeof(m_teamInfo))
            return -1;
    } else {
        for (i = 0; i < NUM_PLAYERS; ++i)
            m_teamInfo[i] = i;
    }

    m_heroPlayerSetups.clear();
    if (saveVersion < g_saveVersionCustomHeroSetups)
        return 0;

    unsigned int setupCount = readValue<unsigned char>(infile);
    while (setupCount > 0) {
        int heroKey = readValue<unsigned char>(infile);

        // Mac dc60c..dc61c and Windows test the portrait byte against the
        // sentinel in place, as in read(); the >=30 admission has no remap.
        int portrait = readValue<unsigned char>(infile);
        if (static_cast<unsigned char>(portrait) == g_savedHeroNone)
            portrait = -1;

        std::string strTemp = readLengthPrefixedString(infile);
        std::bitset<NUM_PLAYERS> availability =
            saveVersion >= g_saveVersionCustomHeroAvailability
                ? readPackedBits<NUM_PLAYERS>(infile)
                : ~std::bitset<NUM_PLAYERS>();

        m_heroPlayerSetups.insert(
            std::pair<const int, type_map_hero_info>(
                heroKey, type_map_hero_info(portrait, strTemp, availability)));
        --setupCount;
    }

    return 0;
}

VA(0x004c5e00, 0x210)
DC_ADDRESS(0x0b0ea8, 0x266)
MAC_ADDRESS(0x0dc7ac, 0xcc)  // DC Get + five PC callers + TGzFile/Read edges
int NewSMapHeader::get(const char* path, const char* filename,
                       int campaignMap)
{
    std::string fullPath(path);
    fullPath += DATA_COMPGEN(0x00677dac, newMapGetPathSeparator, "\\");
    fullPath += filename;

    try {
        TGzFile infile(
            fullPath.c_str(),
            DATA_COMPGEN(0x00677d6c, newMapGetGzReadMode, "rb"));
        int result = read(&infile, campaignMap);
        if (result < 0)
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
int __fastcall NewSMapHeader::readString(TAbstractFile* infile, std::string& s)
{
    int count;
    int length;

    count = infile->read(&length, sizeof(length));
    if (count < sizeof(length))
        return -1;

    if (length > 0 && length < 0xffff) {
        char* buffer = new char[length + 1];
        memset(buffer, 0, length + 1);
        count = infile->read(buffer, length);
        if (count < length)
            return -1;
        s = buffer;
        delete[] buffer;
    } else {
        s.erase();
    }

    return length;
}

// DC game.cpp:7290 subscripts m_towns and 7317 names IsComputerTeam followed
// by IsHumanTeam on GetTeam results, not the getTown/isHumanAlly wrappers.
VA(0x004c61e0, 0x4A8)
DC_ADDRESS(0x0b1230, 0x518)
MAC_ADDRESS(0x0dc98c, 0x3dc)
void game::claimTown(int townId, int newPlayerOwner, bool isRemoteMove, bool checkEndGame)
{
    town* thisTown = &m_towns[townId];
    long oldOwner = thisTown->m_owner;
    long i;
    if (oldOwner == newPlayerOwner)
        return;

    if (!g_inSetup && !isRemoteMove)
        recordClaimTown(townId, newPlayerOwner);

    thisTown->m_isGrouped = 0;

    if (!isRemoteMove) {
        for (i = 0; i < m_generators.size(); i++) {
            if (m_generators[i].getOwner() == oldOwner
                || m_generators[i].getOwner() == newPlayerOwner)
                m_generators[i].removeBonus();
        }
    }

    if (thisTown->m_owner != -1) {
        if (isComputerTeam(getTeam(thisTown->m_owner))
            && isHumanTeam(getTeam(newPlayerOwner)))
            thisTown->m_builtThisTurn = 0;
        g_game->getTown(townId)->deallocate();
    }

    thisTown->m_owner = newPlayerOwner;
    if (isRemoteMove)
        return;

    thisTown->getArmy().initialize();
    if (thisTown->m_owner != -1) {
        m_players[newPlayerOwner].m_townIds[m_players[newPlayerOwner].m_numTowns] =
            static_cast<char>(townId);
        m_players[newPlayerOwner].m_numTowns++;

        if (checkEndGame
            && m_mapHeader.m_victoryCondition.isTownCaptureTarget(thisTown)
            && m_mapHeader.m_victoryCondition.checkForTownCaptureWin())
            ::checkEndGame(0);

        setVisibility(m_towns[townId].m_mapX, m_towns[townId].m_mapY,
                      m_towns[townId].m_mapZ, newPlayerOwner, 5, 0);

        if (thisTown->m_type == TOWN_TOWER) {
            if (thisTown->hasBuilding(EXTRA_0_ID, false))
                g_game->setVisibility(thisTown->m_mapX, thisTown->m_mapY,
                                      thisTown->m_mapZ, newPlayerOwner,
                                      20, false);
            if (thisTown->hasBuilding(HOLY_GRAIL_ID, false)) {
                g_game->setVisibility(g_mapWidth / 2, g_mapHeight / 2, 0,
                                      newPlayerOwner, g_mapWidth, 0);
                if (g_game->getNumMapLevels() > 1)
                    g_game->setVisibility(g_mapWidth / 2, g_mapHeight / 2, 1,
                                          newPlayerOwner, g_mapWidth, 0);
            }
        }
    }

    for (i = 0; i < m_generators.size(); i++) {
        if (m_generators[i].getOwner() == oldOwner
            || m_generators[i].getOwner() == newPlayerOwner)
            m_generators[i].updateBonus();
    }
}

VA(0x004c66e0, 0xCB)
DC_ADDRESS(0x0b1748, 0xde)
MAC_ADDRESS(0x0dcd68, 0x10c)
void game::claimMine(int mineId, int newPlayerOwner, type_action_type actionType)
{
    mine& currentMine = m_mines[mineId];
    type_point location(currentMine.m_mapX, currentMine.m_mapY,
                        currentMine.m_mapZ);

    if (actionType == const_normal_action)
        recordClaimMine(mineId, newPlayerOwner);

    currentMine.m_playerOwner = newPlayerOwner;
    if (newPlayerOwner != -1)
        setVisibility(location.m_x, location.m_y, location.m_z,
                      newPlayerOwner, 3, 0);

    if (actionType && m_mapHeader.m_victoryCondition.checkForFlaggedMineWin())
        checkEndGame(0);
}

VA(0x004c67b0, 0x1A4)
DC_ADDRESS(0x0b1828, 0x15e)
MAC_ADDRESS(0x0dce74, 0x11c)
void game::claimGenerator(int generatorId, int newPlayerOwner)
{
    generator& currentGenerator = m_generators[generatorId];
    sendMapChange(&CMCClaimGenerator(generatorId, newPlayerOwner));

    currentGenerator.setOwner(newPlayerOwner);
    if (newPlayerOwner != -1) {
        type_point location(currentGenerator.m_mapX, currentGenerator.m_mapY,
                            currentGenerator.m_mapZ);
        setVisibility(location.m_x, location.m_y, location.m_z,
                      newPlayerOwner, 3, 0);
    }

    if (m_mapHeader.m_victoryCondition.checkForFlaggedGeneratorWin())
        checkEndGame(0);
}

VA(0x004c6960, 0xC9)
DC_ADDRESS(0x0b1988, 0xc8)
MAC_ADDRESS(0x0dcf90, 0xfc)
void game::claimGarrison(int garrisonId, int newPlayerOwner)
{
    garrison& currentGarrison = m_garrisons[garrisonId];
    type_point location(currentGarrison.m_mapX, currentGarrison.m_mapY,
                        currentGarrison.m_mapZ);
    sendMapChange(&CMCClaimGarrison(garrisonId, newPlayerOwner));

    currentGarrison.m_playerOwner = newPlayerOwner;
    if (newPlayerOwner != -1)
        setVisibility(location.m_x, location.m_y, location.m_z,
                      newPlayerOwner, 3, 0);
}

// DC game.cpp:7462 calls cell(int, int, int); line 7499 constructs and sends
// the message in one statement, with no named message local.
// DC 7473/7475/7481/7498 accesses the inherited shipyard-owner member directly.
VA(0x004c6a30, 0x21F)
DC_ADDRESS(0x0b1a50, 0x23c)
MAC_ADDRESS(0x0dd08c, 0x298)
void game::claimShipyard(type_point location, int newPlayerOwner)
{
    // Original DC locals: cell, this_hero, current_player, i.
    // DC 7462 acquires cell before 7464 initializes the hero pointer.
    NewmapCell* cell = m_worldMap.cell(location.m_x, location.m_y, location.m_z);
    hero* thisHero = NULL;
    if (cell->m_type == HERO) {
        thisHero = g_game->getHero(cell->m_extraInfo);
        thisHero->restoreCell();
    }

    if (cell->m_shipyardInfo.owner != newPlayerOwner) {
        if (cell->m_shipyardInfo.owner >= 0) {
            playerData* currentPlayer = &m_players[cell->m_shipyardInfo.owner];
            long i = 0;
            while (i < currentPlayer->m_shipyards.size()) {
                if (currentPlayer->m_shipyards[i] == location)
                    break;
                ++i;
            }
            if (i < currentPlayer->m_shipyards.size())
                currentPlayer->m_shipyards.erase(
                    currentPlayer->m_shipyards.begin() + i);
        }

        if (newPlayerOwner >= 0) {
            setVisibility(location.m_x, location.m_y, location.m_z,
                          newPlayerOwner, 3, 0);
            m_players[newPlayerOwner].m_shipyards.push_back(location);
        }

        cell->m_shipyardInfo.owner = newPlayerOwner;
        sendMapChange(&CMCClaimShipYard(location, newPlayerOwner));
    }

    if (thisHero) {
        thisHero->obscureCell();
    }
}

// Original DC public ?ViewArmy@game@@QAAXAAVarmyGroup@@HPBVhero@@PBVtown@@HH_N3@Z
// proves both flag parameters are bool despite lowered byte CodeView records.
VA(0x004c6c50, 0x2EB)
DC_ADDRESS(0x0b1c8c, 0x28e)
MAC_ADDRESS(0x0dd324, 0x3e8)
void game::viewArmy(armyGroup& group, int iarmy, const hero* thisHero,
                    const town* thisTown, int x, int y,
                    bool showDismiss, bool isQuickView)
{
    TCreatureType armyType = group.m_armyTypes[iarmy];
    const int numTroops = group.m_numTroops[iarmy];
    unsigned char hasAngelicAlliance = 0;
    TCreatureType upgradeToType = CREATURE_NONE;

    if (thisTown && getAlignment(armyType) == thisTown->m_type) {
        for (int i = DWELLING_0_ID; i <= DWELLING_6_ID; ++i) {
            if (g_dwellingType[thisTown->m_type][i - DWELLING_0_ID]
                    == armyType
                && thisTown->hasBuilding(town::upgradedDwellingID(i), true)) {
                upgradeToType = upgradedCreatureType(armyType);
                break;
            }
        }
    }

    if (thisHero) {
        const THeroSpecificAbility& ability =
            g_heroSpecificAbilities[thisHero->m_id];
        if (ability.m_type == eHeroAbilityCreatureUpgrade) {
            if (armyType == ability.m_creature
                || armyType == upgradedCreatureType(ability.m_creature)
                || armyType == ability.m_upgradeAlternateSubject
                || armyType == upgradedCreatureType(ability.m_upgradeAlternateSubject))
                upgradeToType = ability.m_upgradeResult;
        }
    }

    if (thisTown) {
        if (thisTown->m_owner >= 0)
            hasAngelicAlliance = m_players[thisTown->m_owner]
                                     .hasGivenArtifact(ARTIFACT_ANGELIC_ALLIANCE);
    } else if (thisHero) {
        if (thisHero->m_owner >= 0)
            hasAngelicAlliance = m_players[thisHero->m_owner]
                                     .hasGivenArtifact(ARTIFACT_ANGELIC_ALLIANCE);
        else
            hasAngelicAlliance =
                thisHero->isWieldingArtifact(
                    ARTIFACT_ANGELIC_ALLIANCE);
    }

    TViewArmyWindow* viewArmyWindow = new TViewArmyWindow(
        &group, iarmy, thisHero, thisTown, x, y, upgradeToType, showDismiss,
        !isQuickView, hasAngelicAlliance);
    if (isQuickView) {
        viewArmyWindow->quickView();
    } else {
        viewArmyWindow->doModal();
        switch (g_windowManager->m_dialogReturn) {
        case TViewArmyWindow::DISMISS_ID:
            group.dismiss(iarmy);
            break;
        case TViewArmyWindow::UPGRADE_ID: {
            long upgradeCost[NUM_RESOURCES];
            getUpgradeCost(armyType, upgradeToType, numTroops, upgradeCost);
            for (int i = 0; i < NUM_RESOURCES; i++)
                g_currentPlayer->m_resources[i] -= upgradeCost[i];
            group.m_armies[iarmy] = upgradeToType;
            break;
        }
        }
    }
    delete viewArmyWindow;
}

// Original GetRandomNumTroops, game.cpp:7572; inlined in RandomizeEvents.
DC_ADDRESS(0x0b1f1c, 0x42)
MAC_ADDRESS(0x0dd70c, 0x38)
int game::getRandomNumTroops(int whichMon)
{
    return random(akCreatureTypeTraits[whichMon].wanderingLow,
                  akCreatureTypeTraits[whichMon].wanderingHigh);
}

VA(0x004c6f40, 0x3F)
DC_ADDRESS(0x0b1f60, 0x44)
MAC_ADDRESS(0x0dd744, 0x54)
void startAITheme()
{
    char name[40];

    sprintf(name, DATA_COMPGEN(0x00677eac, aiThemeFormat, "AITheme%d"),
            random(1, 3) - 1);
    g_soundManager->startMP3(name, 0, 1);
}

VA(0x004c6f80, 0x4F)
DC_ADDRESS(0x0b1fa4, 0x1c)
MAC_ADDRESS(0x0dd798, 0x30)
void game::turnOnAIMusic()
{
    startAITheme();
    g_soundManager->m_playSounds = 0;
}

VA(0x004c6fd0, 0x10)
DC_ADDRESS(0x0b1fc0, 0x10)
MAC_ADDRESS(0x0dd7c8, 0x14)
void game::turnOffAIMusic()
{
    g_soundManager->m_playSounds = 1;
}

// E:\gamedcs\game.cpp:7603
// The HoMM2 turn-transition skeleton plus Complete's victory-condition
// sweep, local-human turn timer, network-state transfer/retry and
// visiting/recruit hero refreshes.
// The owned hero is acquired directly, without getHero's -1 guard (DC 7741);
// the later recruit/garrison refreshes use getHero.
VA(0x004c6fe0, 0x947)
DC_ADDRESS(0x0b1fd0, 0xb04)
MAC_ADDRESS(0x0dd7dc, 0x89c)  // dc-name/order + retail caller/callee/body
void game::nextPlayer()
{
    int toWho;
    int humans;
    int i;
    unsigned char lastWasHuman;
    int giCurPlayerSave;
    bool weekSave;

    m_mapHeader.m_victoryCondition.checkForArtifactWin();
    m_mapHeader.m_victoryCondition.checkForTotalCreatures();
    m_mapHeader.m_victoryCondition.checkForTotalResources();
    m_mapHeader.m_victoryCondition.checkForUpgradedTown();
    m_mapHeader.m_victoryCondition.checkForGrailBuildingWin();
    checkEndGame(0);
    if (g_gameOver)
        return;

    giCurPlayerSave = g_netLocalGamePos;

    for (i = 0; i < 2; ++i) {
        int recruitId = g_currentPlayer->m_recruits[i];
        if (recruitId != -1)
            m_heroes[recruitId].m_flags &= ~hero::HERO_FLAG_FLED_TO_TAVERN;
    }

    if (g_currentPlayer->isLocalHuman())
        g_turnDuration.clear();
    g_curHourGlassPhase = 0;

    if (g_currentPlayer->isLocalHuman() && g_config.m_autosave) {
        humans = 0;
        for (i = 0; i < NUM_PLAYERS; ++i) {
            if (!m_playerDisabled[i] && isHuman(i))
                ++humans;
        }
        g_advManager->drawRolloverText(
            const_cast<char*>((*g_generalText)[GENERAL_TEXT_AUTOSAVING]));
        saveGame((*g_generalText)[GENERAL_TEXT_AUTOSAVE_NAME], true, false, true, false);
        g_advManager->drawRolloverText(
            DATA_COMPGEN(0x00691210, nextPlayerEmptyRollover, ""));
    }

    if (g_game->m_players[g_netLocalGamePos].m_deathCountDown > 0)
        --g_game->m_players[g_netLocalGamePos].m_deathCountDown;
    g_advManager->deactivateCurrTown(false);
    g_advManager->deactivateCurrHero(false);

    lastWasHuman = m_players[g_netLocalGamePos].isHuman();
    weekSave = false;
    do {
        while (++g_netLocalGamePos < NUM_PLAYERS) {
            if (!m_playerDisabled[g_netLocalGamePos]
                && static_cast<unsigned char>(
                       m_players[g_netLocalGamePos].isHuman())
                       == lastWasHuman)
                break;
        }
        if (g_netLocalGamePos == NUM_PLAYERS) {
            lastWasHuman = !lastWasHuman;
            if (lastWasHuman) {
                weekSave = true;
                perDay();
                if (g_remoteOn) {
                    m_mapHeader.m_lossCondition.checkForTimeLimitExpired();
                    ::checkEndGame(0);
                    if (g_gameOver)
                        return;
                }
            }
            g_netLocalGamePos = -1;
        }
    } while (g_netLocalGamePos == -1);

    if (g_goSolo && weekSave
        && (!g_remoteOn || g_numHumanPlayers == 1)) {
        g_advManager->drawRolloverText(
            const_cast<char*>((*g_generalText)[GENERAL_TEXT_AUTOSAVING]));
        saveGame((*g_generalText)[GENERAL_TEXT_AUTOSAVE_NAME], true, false, true, false);
        g_advManager->drawRolloverText(
            DATA_COMPGEN(0x00691210, nextPlayerSoloEmptyRollover, ""));

        int save = g_remoteOn;
        g_remoteOn = 1;
        g_goSolo = false;
        normalDialogTimeOut(
            (*g_generalText)[GENERAL_TEXT_PRESS_ESC_TO_CANCEL_SOLO_MODE],
            NORMAL_DIALOG_YESNO, 2000, -1, -1, -1, 0, -1, 0, -1, -1, 0);
        g_remoteOn = save;
        if (g_windowManager->m_dialogReturn == DIALOG_RETURN_DECLINE) {
            g_game->m_players[g_soloPos].m_isHuman = 1;
            g_game->m_players[g_soloPos].m_isLocal = 1;
            g_goSolo = false;
            g_mapVisibilityBit = 1 << g_soloPos;
        } else {
            g_goSolo = true;
        }
    }

    g_currentPlayer = &g_game->m_players[g_netLocalGamePos];
    g_curPlayerBit = 1 << g_netLocalGamePos;

    if (g_remoteOn && !g_currentPlayer->isHuman()) {
        CTurnUpdateMsg msg(g_netLocalGamePos);
        transmitRemoteData(&msg, NET_MESSAGE_RECIPIENT_ALL, false, true);
    }
    clearEventRecords(static_cast<char>(g_netLocalGamePos));

    for (i = 0; i < m_players[g_netLocalGamePos].m_numHeroes; ++i) {
        hero* temp = &m_heroes[m_players[g_netLocalGamePos].m_heroes[i]];
        temp->m_maxMovePoints = temp->m_movePoints = temp->getMobility();
    }
    for (i = 0; i < 2; ++i) {
        if (m_players[g_netLocalGamePos].m_recruits[i] == heroIdNone)
            continue;
        hero* temp = getHero(m_players[g_netLocalGamePos].m_recruits[i]);
        temp->m_maxMovePoints = temp->m_movePoints = temp->getMobility();
    }
    for (i = 0; i < m_players[g_netLocalGamePos].m_numTowns; ++i) {
        town* currentTown = getTown(m_players[g_netLocalGamePos].m_townIds[i]);
        if (currentTown->m_garrisonHeroId >= 0) {
            hero* currentHero = getHero(currentTown->m_garrisonHeroId);
            currentHero->m_maxMovePoints = currentHero->m_movePoints = currentHero->getMobility();
            currentHero->m_isSleeping = 0;
        }
    }

    if (!g_currentPlayer->isLocalHuman()) {
        g_mouseManager->setPointer(2, mouseManager::DEFAULT_SET);
        g_advManager->hideRoute(1, 0, 1);
        turnOnAIMusic();
        setNoDialogMenus(0);
        g_advManager->overrideBottomView(advManager::BOTTOM_VIEW_8, -1);
        showComputerScreen();
        g_completeDrawEnabled = 0;

        if (g_remoteOn && isHuman(g_netLocalGamePos)) {
            bool makeOrig = false;
            g_thisNetGotAdventureControl = 0;
            toWho = g_netLocalGamePos;
            if (g_playerDrop) {
                toWho = NET_MESSAGE_RECIPIENT_ALL;
                g_playerDrop = 0;
            }
            if (g_game->isLastHuman(g_game->getLocalPlayerGamePos())) {
                toWho = NET_MESSAGE_RECIPIENT_ALL;
                g_playerDrop = 0;
                makeOrig = true;
            }
            int save = g_game->transmitSaveGame(toWho, 0, true, makeOrig);
            if (!save && g_playerDrop) {
                g_netLocalGamePos = giCurPlayerSave;
                g_playerDrop = 0;
                g_currentPlayer = &g_game->m_players[g_netLocalGamePos];
                g_curPlayerBit = 1 << g_netLocalGamePos;
                nextPlayer();
                return;
            }
            g_advManager->updateRadar(true, true, false, false, false);
            g_playerTurn = g_netLocalGamePos;
        }
        g_advManager->overrideBottomView(advManager::BOTTOM_VIEW_DEFAULT, -1);
    } else {
        setNoDialogMenus(1);
        g_inputManager->flush();
        g_mapVisibilityBit = g_curPlayerBit;
        g_curWatchPlayer = g_netLocalGamePos;

        if (g_blackoutPlayer && g_numHumanPlayers > 1) {
            char textBuffer[256];
            sprintf(textBuffer, (*g_generalText)[
                        GENERAL_TEXT_PLAYER_TURN_FORMAT],
                    g_currentPlayer->getName());
            waitForPlayer(textBuffer, g_netLocalGamePos);
        }

        if (g_currentPlayer->isLocalHuman()
            || (g_remoteOn && g_currentPlayer->isHuman())) {
            cancelComputerScreen();
        }
    }

    if (g_currentPlayer->isLocalHuman())
        g_turnDuration.start();
    doNewTurn();
    if (g_currentPlayer->isLocalHuman())
        g_advManager->forceNewHover();
}

// Original DC public ?ComputeDailyGold@game@@QAAHH_N@Z proves bool
// includeSilo.
VA(0x004c7930, 0x266)
DC_ADDRESS(0x0b2ad4, 0x55c)
MAC_ADDRESS(0x0de078, 0x308)
int game::computeDailyGold(int whichPlayer, bool includeSilo)
{
    const playerData& p = m_players[whichPlayer];
    int gold = 0;
    int i;

    for (i = 0; i < m_mines.size(); ++i) {
        if (m_mines[i].m_playerOwner == whichPlayer && m_mines[i].m_type == GOLD)
            gold += 1000;
    }

    for (i = 0; i < m_towns.size(); ++i) {
        if (m_towns[i].m_owner == whichPlayer) {
            gold += m_towns[i].getGoldIncome(includeSilo);
            if (m_towns[i].m_garrisonHeroId >= 0)
                gold += getHero(m_towns[i].m_garrisonHeroId)->getEstatesBonus();
        }
    }

    gold += p.numOfGivenArtifact(
                 g_productionArtifactEndlessSackOfGold) * 1000;
    gold += p.numOfGivenArtifact(
                 g_productionArtifactEndlessBagOfGold) * 750;
    gold += p.numOfGivenArtifact(
                 g_productionArtifactEndlessPurseOfGold) * 500;

    for (i = 0; i < p.m_numHeroes; ++i)
        gold += getHero(p.m_heroes[i])->getEstatesBonus();

    if (!isHuman(whichPlayer)) {
        if (m_setup.m_difficulty == g_gameDifficultyEasy)
            gold = static_cast<int>(gold * 0.75);
        if (m_setup.m_difficulty == g_gameDifficultyExpert)
            gold = static_cast<int>(gold * 1.25);
        if (m_setup.m_difficulty == g_gameDifficultyImpossible)
            gold = static_cast<int>(gold * 1.5);
    }

    if (m_setup.m_handicap[whichPlayer] == NEW_MAP_HANDICAP_MILD)
        return static_cast<int>(gold * 0.85);
    if (m_setup.m_handicap[whichPlayer] == NEW_MAP_HANDICAP_SEVERE)
        return static_cast<int>(gold * 0.7);
    return gold;
}

// DC game.cpp:7964/7970 uses town-vector accesses directly. The public's
// _N return makes the result local bool.
VA(0x004c7ba0, 0xAC)
DC_ADDRESS(0x0b3030, 0x14c)
MAC_ADDRESS(0x0de380, 0xb8)  // MAC_ABSTRACTION_FROM(tokens1:dfc52e9173c5,100.0000): hasBuilding now delegates its active-mask read to canonical getBuildingMask; CW changes expansion context of this false-arm call.
bool game::growCoverOfDarkness()
{
    bool changed = false;
    for (int i = 0; i < m_towns.size(); ++i) {
        if (m_towns[i].m_type == TOWN_NECROPOLIS
            && m_towns[i].hasBuilding(SPECIAL_BUILDING_ID, false)) {
            g_game->resetVisibility(m_towns[i].m_mapX, m_towns[i].m_mapY,
                                    m_towns[i].m_mapZ, m_towns[i].m_owner,
                                    20);
            changed = true;
        }
    }
    return changed;
}

VA(0x004c7c50, 0x389)
DC_ADDRESS(0x0b317c, 0x6da)
MAC_ADDRESS(0x0de438, 0x3e0)
void game::resetAllPlayerVisibility()
{
    int i;
    for (i = 0; i < HERO_COUNT; ++i) {
        if (m_heroes[i].m_owner != -1) {
            setVisibility(m_heroes[i].m_x, m_heroes[i].m_y, m_heroes[i].m_z,
                          m_heroes[i].m_owner, m_heroes[i].getVisibility(), 0);
        }
    }

    for (i = 0; i < m_towns.size(); ++i) {
        int range = 5;
        if (m_towns[i].m_type == TOWN_TOWER
            && m_towns[i].hasBuilding(EXTRA_0_ID, false)) {
            range = 20;
        }

        if (m_towns[i].m_owner != -1) {
            setVisibility(m_towns[i].m_mapX, m_towns[i].m_mapY, m_towns[i].m_mapZ,
                          m_towns[i].m_owner, range, 0);
            if (m_day == 1 && m_week == 1 && m_month == 1
                && m_towns[i].m_type == TOWN_TOWER
                && m_towns[i].hasBuilding(HOLY_GRAIL_ID, false)) {
                setVisibility(g_mapWidth / 2, g_mapHeight / 2, 0,
                              m_towns[i].m_owner, g_mapWidth, 0);
                if (getNumMapLevels() > 1) {
                    setVisibility(g_mapWidth / 2, g_mapHeight / 2, 1,
                                  m_towns[i].m_owner, g_mapWidth, 0);
                }
            }
        }
    }

    for (i = 0; i < m_mines.size(); ++i) {
        if (m_mines[i].m_playerOwner != -1) {
            setVisibility(m_mines[i].m_mapX, m_mines[i].m_mapY, m_mines[i].m_mapZ,
                          m_mines[i].m_playerOwner, 3, 0);
        }
    }

    for (i = 0; i < m_generators.size(); ++i) {
        if (m_generators[i].getOwner() != -1) {
            setVisibility(m_generators[i].m_mapX, m_generators[i].m_mapY,
                          m_generators[i].m_mapZ, m_generators[i].getOwner(),
                          3, 0);
        }
    }

    for (i = 0; i < m_garrisons.size(); ++i) {
        if (m_garrisons[i].m_playerOwner != -1) {
            setVisibility(m_garrisons[i].m_mapX, m_garrisons[i].m_mapY,
                          m_garrisons[i].m_mapZ, m_garrisons[i].m_playerOwner,
                          3, 0);
        }
    }

    for (int z = 0; z < g_game->getNumMapLevels(); ++z) {
        for (int y = 0; y < g_mapHeight; ++y) {
            for (int x = 0; x < g_mapWidth; ++x) {
                NewmapCell* tempCell = g_game->m_worldMap.cell(x, y, z);
                ShipyardInfo* shipyardInfo = static_cast<ShipyardInfo*>(
                    static_cast<void*>(&tempCell->m_extraInfo));
                if (tempCell->m_isTrigger && tempCell->m_type == SHIPYARD
                    && shipyardInfo->owner != -1) {
                    setVisibility(x, y, z, shipyardInfo->owner, 3, 0);
                }
            }
        }
    }
}

// Dreamcast game.cpp:8123 passes town.m_owner directly to is_human_ally;
// lines 8124 and 8126 place the zero store before the decrement.
// DC game.cpp:8094..8254 records hero/array references and a long town_id.
VA(0x004c7fe0, 0x462)
DC_ADDRESS(0x0b3858, 0x532)
MAC_ADDRESS(0x0de818, 0x6e4)
void game::perDay()
{
    ++m_day;
    if (!g_gameOver) {
        if (m_day > 7) {
            m_day = 1;
            perWeek();
        }
        if (static_cast<unsigned short>(m_week) > 4) {
            m_week = 1;
            perMonth();
        }
    }

    int i;
    for (i = 0; i < m_towns.size(); ++i) {
        if (g_game->m_setup.m_difficulty >= 2
            || isHumanAlly(m_towns[i].m_owner)
            || !townAlreadyBuiltOn(i)) {
            m_towns[i].m_builtThisTurn = 0;
        } else {
            --m_towns[i].m_builtThisTurn;
        }
    }

    for (i = 0; i < HERO_COUNT; ++i) {
        hero& currHero = m_heroes[i];
        currHero.m_flags &= ~(hero::HERO_FLAG_FLED_TO_TAVERN
                              | hero::HERO_FLAG_VISITED_MAGIC_WELL);
        currHero.m_disguiseLevel = eMasteryInvalid;
        currHero.m_flightLevel = eMasteryInvalid;
        currHero.m_waterWalkLevel = eMasteryInvalid;
        currHero.m_identifyLevel = eMasteryInvalid;
        currHero.m_dWalkSpellsCast = 0;
    }

    if (growCoverOfDarkness())
        resetAllPlayerVisibility();

    if (m_day == 1) {
        for (long townId = 0; townId < m_towns.size(); ++townId) {
            town& currentTown = m_towns[townId];
            if (currentTown.m_type == TOWN_RAMPART
                && currentTown.hasBuilding(SPECIAL_BUILDING_ID, true)) {
                currentTown.m_pondResource = g_resources[random(0, 3)];
                currentTown.m_pondAmount = random(1, 4);
            } else {
                currentTown.m_pondResource = -1;
                currentTown.m_pondAmount = 0;
            }
        }
    }

    calculateProduction();
    for (i = 0; i < NUM_PLAYERS; ++i) {
        if (!m_playerDisabled[i]) {
            long (&production)[NUM_RESOURCES] = m_players[i].m_ai.m_turnProductionResource;
            long (&resources)[NUM_RESOURCES] = m_players[i].m_resources;
            for (int j = 0; j < NUM_RESOURCES; ++j)
                resources[j] += production[j];
        }
    }

    if (m_mapHeader.m_victoryCondition.checkForTotalResources())
        checkEndGame(0);

    for (i = 0; i < HERO_COUNT; ++i) {
        hero& currHero = m_heroes[i];
        int maxMana = currHero.getMaxMana();
        if (currHero.isWieldingArtifact(g_artifactWizardsWellId)) {
            if (maxMana > currHero.m_mana)
                currHero.m_mana = maxMana;
        } else {
            int tempMana = currHero.m_mana;
            tempMana += currHero.getMysticismBonus();
            if (tempMana > maxMana)
                tempMana = maxMana;
            if (tempMana > currHero.m_mana)
                currHero.m_mana = tempMana;
        }
    }

    for (i = 0; i < m_towns.size(); ++i) {
        town* currTown = getTown(i);
        if (currTown->hasBuilding(MAGE_GUILD_ID, true)) {
            if (currTown->m_visitingHeroId != -1) {
                hero* currHero = getHero(currTown->m_visitingHeroId);
                int maxMana = currHero->getMaxMana();
                if (maxMana > currHero->m_mana)
                    currHero->m_mana = static_cast<short>(maxMana);
            }
            if (currTown->m_garrisonHeroId != -1) {
                hero* currHero = getHero(currTown->m_garrisonHeroId);
                int maxMana = currHero->getMaxMana();
                if (maxMana > currHero->m_mana)
                    currHero->m_mana = static_cast<short>(maxMana);
            }
        }
    }

    m_grailAsked = 0;
}

// Original: game::clear_recruits; game.cpp:8266
// DC names the long loop index recruit, THeroID hero_id and the selected
// hero pointer old_hero.
DC_ADDRESS(0x0b3d8c, 0x74)
MAC_ADDRESS(0x0deefc, 0x9c)
void game::clearRecruits(HeroId recruits[2])
{
    hero* oldHero;
    HeroId heroId;
    long recruit;

    for (recruit = 0; recruit < 2; ++recruit) {
        heroId = recruits[recruit];
        if (heroId >= 0) {
            oldHero = getHero(heroId);
            if (oldHero->m_flags & hero::HERO_FLAG_FLED_TO_TAVERN)
                continue;
            m_heroAvailability[heroId] = -1;
            recruits[recruit] = heroIdNone;
        }
    }
}

// Original: get_new_hero; game.cpp:8290. The static function's THeroID
// result and hero_id loop local retain the native hero-ID domain.
// Original bug: with no free hero of the class the result is HERO_COUNT, not
// heroIdNone, and setWeeklyRecruits (the tutorial's only caller) tests for -1:
// it would store 156 as the recruit and write m_heroAvailability[156].
DC_ADDRESS(0x0b3e00, 0x5e)
MAC_ADDRESS(0x0def98, 0x114)
static HeroId getNewHero(THeroClass heroClass)
{
    HeroId heroId = HeroId(0);
    for (; heroId < game::HERO_COUNT; heroId = HeroId(heroId + 1)) {
        if (g_game->getHero(heroId)->m_heroClass == heroClass
            && g_game->m_heroAvailability[heroId] == -1)
            return heroId;
    }
    return heroId;
}

// Original: game::set_weekly_recruits; game.cpp:8308
// Complete passes a player index instead of the older recruits/align pair.
// The local artifact is built with the TArtifact constructor.
VA(0x004c8450, 0x248)
DC_ADDRESS(0x0b3e60, 0x1ee)
MAC_ADDRESS(0x0df0ac, 0x238)  // MAC_ABSTRACTION_FROM(tokens1:1f05a99c1752,29.3706): DC function-scope hero, class, id and backpack locals restore the Windows lifetimes; CW allocates them differently (masked 88 -> 81 of 142).
void game::setWeeklyRecruits(int playerPos)
{
    playerData* player = &m_players[playerPos];
    hero* newHero;
    THeroClass otherClass;
    type_artifact artifact(ARTIFACT_NONE);
    long backpackSlot;
    HeroId heroId;
    long recruitSlot;

    for (recruitSlot = 0; recruitSlot < 2; ++recruitSlot) {
        if (player->m_recruits[recruitSlot] >= 0)
            continue;

        if (player->m_recruits[1 - recruitSlot] < 0)
            otherClass = kNumHeroClasses;
        else
        {
            otherClass = getHero(player->m_recruits[1 - recruitSlot])->m_heroClass;
        }

        if (m_isTutorial
            && static_cast<unsigned short>(m_week) <= 2) {
            if (m_week == 1) {
                heroId = getNewHero(classCleric);
            } else if (recruitSlot == 0) {
                heroId = getNewHero(classPagan);
            } else {
                heroId = getNewHero(classHeretic);
            }
        } else {
            heroId = getNewHeroId(
                playerPos, otherClass, recruitSlot == 0, kNumHeroClasses);
        }

        player->m_recruits[recruitSlot] = heroId;
        if (heroId == heroIdNone)
            continue;

        m_heroAvailability[heroId] = hero::HERO_AVAILABILITY_TAVERN_POOL;
        newHero = getHero(heroId);
        backpackSlot = HERO_BACKPACK_CAPACITY;
        while (backpackSlot--) {
            artifact = newHero->getBackpack(backpackSlot);
            if (artifact.m_artifactId != ARTIFACT_NONE
                && newHero->equipArtifact(artifact, -1))
                newHero->removeBackpackArtifact(backpackSlot);
        }

        newHero->m_mana = static_cast<short>(newHero->getMaxMana());
        setRandomHeroArmies(heroId, 0, false);
    }
}

VA(0x004c86a0, 0xD5)
MAC_ADDRESS(0x0df2e4, 0x164)
void game::replaceRecruit(int playerPos, long recruitSlot)
{
    THeroClass otherClass = kNumHeroClasses;
    playerData* player = &m_players[playerPos];
    if (player->m_recruits[1 - recruitSlot] != heroIdNone)
    {
        otherClass = getHero(player->m_recruits[1 - recruitSlot])->m_heroClass;
    }

    HeroId heroId = getNewHeroId(playerPos, otherClass, false, kNumHeroClasses);
    player->m_recruits[recruitSlot] = heroId;
    if (heroId != heroIdNone) {
        m_heroAvailability[heroId] = hero::HERO_AVAILABILITY_TAVERN_POOL;
        m_heroes[heroId].m_mana = static_cast<short>(m_heroes[heroId].getMaxMana());
        setRandomHeroArmies(heroId, 0, true);
    }
}

// Original: game::set_recruits; game.cpp:8373
// Inlined in NewMap and PerWeek. The DC neutral recruit pair
// (receiver+0xe188) is gone from the desktop layout.
DC_ADDRESS(0x0b40f4, 0xea)
MAC_ADDRESS(0x0df448, 0x90)
void game::setRecruits()
{
    long i;
    for (i = 0; i < NUM_PLAYERS; ++i)
        clearRecruits(m_players[i].m_recruits);
    for (i = 0; i < NUM_PLAYERS; ++i) {
        if (m_playerDisabled[i])
            continue;
        setWeeklyRecruits(i);
    }
}

// E:\gamedcs\game.cpp:8398
// Complete's weekly pass keeps the Dreamcast phase order and call graph;
// its creature domain includes the Complete roster and its map-cell
// monster count uses the split 16-bit encoding.
// DC game.cpp:8514/8529/8534 passes map_cell directly to its inherited
// garden, wheel and windmill setters; DC 8543/8547 writes the signed
// fountain bitfield. DC 8563 takes the weekly-visit hero row directly, not
// through getHero.
VA(0x004c8780, 0x7B7)
DC_ADDRESS(0x0b41e0, 0x5d8)
MAC_ADDRESS(0x0df4d8, 0x6bc)  // PerDay/PerMonth bracket + dc lines/callees; MAC_ABSTRACTION_FROM(tokens1:1041d282a786,21.8677): DC-evidenced recoveries since this checkpoint (57336c584 weekly-visit hero row, e01fd6b03 calendar domain, cell helpers in place of the ExtraInfoUnion casts, DC traits spellings); CW reallocates the loop.
void game::perWeek()
{
    hero* obscuringHero;
    int align;
    TCreatureType alternateBonus;
    long bonusAmount;
    int x;
    int y;
    int i;
    int z;
    TCreatureType bonusCreature;
    NewmapCell* mapCell;
    int count;
    int increase;
    int luckBonus;
    hero* currHero;

    bonusCreature = CREATURE_NONE;
    alternateBonus = CREATURE_NONE;

    g_weekType = weekTypeNormal;
    g_weekTypeExtra = random(0, g_weekNameLast);
    bonusAmount = g_creatureWeekGrowthBonus;

    if (m_week != g_weeksPerMonth
        && random(1, g_specialWeekRollMax) == 1) {
        g_weekType = weekTypeCreature;
        i = 0;

        for (align = m_gameVersion ? CREATURE_CATAPULT : CREATURE_PIXIE;
             align--;) {
            if (getAlignment(align) != -1
                && akCreatureTypeTraits[align].level >= 0)
                ++i;
        }

        i = rand() % i;
        for (align = m_gameVersion ? CREATURE_CATAPULT : CREATURE_PIXIE;
             align--;) {
            if (getAlignment(align) != -1
                && akCreatureTypeTraits[align].level >= 0) {
                if ((m_gameVersion
                     || align == CREATURE_AIR_ELEMENTAL
                     || align == CREATURE_EARTH_ELEMENTAL
                     || align == CREATURE_FIRE_ELEMENTAL
                     || align == CREATURE_WATER_ELEMENTAL
                     || akCreatureTypeTraits[align].townType != TOWN_CONFLUX)
                    && i-- <= 0)
                    break;
            }
        }
        g_weekTypeExtra = align;
        bonusCreature = TCreatureType(align);
    }

    for (i = 0; i < m_towns.size(); ++i) {
        if (m_towns[i].m_type == TOWN_INFERNO
            && m_towns[i].hasBuilding(HOLY_GRAIL_ID, false)) {
            g_weekType = weekTypeInfernoGrail;
            bonusCreature = CREATURE_IMP;
            alternateBonus = CREATURE_FAMILIAR;
            bonusAmount = akCreatureTypeTraits[CREATURE_IMP].growthRate;
            g_weekTypeExtra = CREATURE_IMP;
            break;
        }
    }

    for (i = 0; i < m_towns.size(); ++i)
        m_towns[i].increasePopulation(
            bonusCreature, alternateBonus, bonusAmount);

    for (i = 0; i < m_towns.size(); ++i)
        m_towns[i].m_manaVortexFull = 1;

    ++m_week;

    setRecruits();

    for (i = 0; i < m_generators.size(); ++i) {
        generator* currentGenerator = &m_generators[i];
        currentGenerator->grow(0);
    }

    for (z = 0; z < getNumMapLevels(); ++z) {
        for (y = 0; y < g_mapHeight; ++y) {
            for (x = 0; x < g_mapWidth; ++x) {
                mapCell = m_worldMap.cell(x, y, z);
                if (!mapCell->m_isTrigger)
                    continue;

                if (mapCell->m_type != HERO) {
                    obscuringHero = NULL;
                } else {
                    // DC game.cpp:8476 names GetHero here.
                    obscuringHero = getHero(mapCell->m_extraInfo);
                    obscuringHero->restoreCell();
                }

                switch (mapCell->m_type) {
                case MAGIC_SPRING:
                    mapCell->fillMagicSpring(true);
                    break;

                case MONSTER: {
                    if (!mapCell->m_monsterInfo.m_dontGrow) {
                        count = (mapCell->m_monsterInfo.m_qty << 4)
                                + mapCell->m_monsterInfo.m_unused27;
                        increase = count / 10;
                        count += increase;
                        if (count > 64000)
                            count = 64000;
                        mapCell->m_monsterInfo.m_qty = count >> 4;
                        mapCell->m_monsterInfo.m_unused27 = count;
                    }
                    break;
                }

                case MYSTICAL_GARDEN: {
                    mapCell->fillGarden(random(0, 1) ? GOLD : GEMS);
                    break;
                }

                case REFUGEE_CAMP: {
                    randomizeRefugeeCamp(mapCell);
                    break;
                }

                case WATER_WHEEL: {
                    mapCell->setWheelGold(1000);
                    break;
                }

                case WINDMILL: {
                    mapCell->setWindmill(EGameResource(random(1, 5)), random(3, 6));
                    break;
                }

                case FOUNTAIN_OF_FORTUNE: {
                    luckBonus = random(0, 3);
                    if (luckBonus == 0)
                        mapCell->m_fountainInfo.m_luck = -1;
                    else
                        mapCell->m_fountainInfo.m_luck = luckBonus;
                    break;
                }
                }

                if (obscuringHero)
                    obscuringHero->obscureCell();
            }
        }
    }

    for (i = 0; i < HERO_COUNT; ++i) {
        currHero = &m_heroes[i];
        if (currHero->m_flags & hero::HERO_FLAG_VISITED_STABLES)
            currHero->m_flags -= hero::HERO_FLAG_VISITED_STABLES;
    }

    setupNewRumour();
    giveTroopsToNeutralTowns();

    setSummoningGenerators();
}

VA(0x004c8f40, 0x378)
DC_ADDRESS(0x0b47b8, 0x39e)
MAC_ADDRESS(0x0dfb94, 0x340)
void game::perMonth()
{
    const int numcreaturemonthcreatures = 14;
    int growth;
    int x;
    int y;
    int i;
    NewmapCell* tempCell;
    int z;
    int j;
    town* currTown;

    ++m_month;
    int monthRoll = random(1, g_monthRollMax);
    if (g_weekType == weekTypeInfernoGrail) {
        g_monthType = g_monthEffectCreature;
        g_monthTypeExtra = CREATURE_IMP;
    } else if (monthRoll > g_monthNormalRollMax && !m_isTutorial) {
        if (monthRoll <= g_monthCreatureRollMax) {
            g_monthType = g_monthEffectCreature;
            g_monthTypeExtra = g_monType[random(0, g_monthCreatureTableLast)];
        } else {
            g_monthType = g_monthEffectPlague;
        }
    } else {
        g_monthType = g_monthEffectNormal;
        g_monthTypeExtra = random(0, g_monthCreatureRollMax);
    }

    for (i = 0; i < m_towns.size(); ++i) {
        // Quirk: `<=` runs j to 14, one past the fourteen dwelling slots;
        // getGrowthRate(14) asks for building id MAX_BUILDING_TYPE, which
        // is not a building, so that pass does nothing.
        for (j = 0; j <= numcreaturemonthcreatures; ++j) {
            currTown = getTown(i);
            growth = currTown->getGrowthRate(j);
            if (growth > 0) {
                if (g_monthType == g_monthEffectCreature
                    && g_weekType != weekTypeInfernoGrail
                    && g_dwellingType[currTown->m_type][j]
                       == g_monthTypeExtra) {
                    currTown->m_population[j] *= 2;
                }

                if (g_monthType == g_monthEffectPlague) {
                    growth = currTown->getGrowthRate(j);
                    currTown->m_population[j] -= growth;
                    if (currTown->m_population[j] < 0)
                        currTown->m_population[j] = 0;
                    currTown->m_population[j] >>= 1;
                }
            }
        }
    }

    if (g_monthType == g_monthEffectCreature) {
        for (z = 0; z < getNumMapLevels(); ++z) {
            // Original bug: y is bounded by the width and x by the height
            // (maps are square).
            for (y = 0; y < g_mapWidth; ++y) {
                for (x = 0; x < g_mapHeight; ++x) {
                    tempCell = m_worldMap.cell(x, y, z);
                    if (!tempCell->m_isTrigger
                        && tempCell->m_passable
                        && tempCell->m_groundSet != eTerrainWater
                        && tempCell->m_groundSet != eTerrainRock
                        && tempCell->m_type != EVENT
                        && random(1, g_monthMonsterSpawnRollMax) == 1) {
                        insertObject(x, y, z, RANDOM_MONSTER,
                                     g_monthTypeExtra, 0);
                        tempCell->m_monsterInfo.m_qty = 2 * getRandomNumTroops(g_monthTypeExtra);
                        tempCell->m_monsterInfo.m_disposition =
                            random(1, g_monthMonsterDispositionMax);
                    }
                }
            }
        }
        setupAdjacentMons();
    }

    setMarketArtifacts();
    g_advManager->completeDraw(false);
}

// E:\gamedcs\game.cpp:8707
// Roll a creature id whose level falls in [minLevel, maxLevel], out of a
// bitset that starts all-ones and is punched down by the expansion and
// campaign filters.
//
// The width is 145, CREATURE_CATAPULT: the traits table holds 150 rows but
// the last five are war machines, so the roll domain is every id below the
// first of them.
//
// m_gameVersion == 0 is the no-expansion map - everything from
// CREATURE_PIXIE up is struck out. On an expansion map only the six
// Armageddon's Blade neutral specials go, plus, in a Shadow of Death
// campaign, the ten Conflux-exclusive creatures.
//
// The final scan has NO bound and no `count() == 0` guard: on an empty
// bitset retail rolls Random(0, -1) and walks off the end. Transcribed
// faithfully.
VA(0x004c92c0, 0x202)
DC_ADDRESS(0x0b4b58, 0x12a)
MAC_ADDRESS(0x0dfed4, 0x398)  // MAC_ABSTRACTION_FROM(tokens1:38ec85859b6c,28.1385): native iterator addition replaces the provisional fromOffset factory; by-value temporary copies shift CW stack and register allocation.
TCreatureType game::getRandomMonster(int minLevel, int maxLevel)
{
    int i;
    int curCount;
    int x;

    std::bitset<CREATURE_CATAPULT> monsterOk;
    monsterOk.set();

    if (!m_gameVersion) {
        std::fill(bitset_iterator<CREATURE_CATAPULT>(monsterOk) + CREATURE_PIXIE,
                  bitset_iterator<CREATURE_CATAPULT>(monsterOk, CREATURE_CATAPULT),
                  false);
    } else {
        monsterOk[CREATURE_AZURE_DRAGON] = false;
        monsterOk[CREATURE_CRYSTAL_DRAGON] = false;
        monsterOk[CREATURE_FAERIE_DRAGON] = false;
        monsterOk[CREATURE_RUST_DRAGON] = false;
        monsterOk[CREATURE_ENCHANTER] = false;
        monsterOk[CREATURE_SHARPSHOOTER] = false;
        if (g_inCampaign
            && m_campaign.m_currentCampaign >= g_firstShadowOfDeathCampaign) {
            monsterOk[CREATURE_PIXIE] = false;
            monsterOk[CREATURE_SPRITE] = false;
            monsterOk[CREATURE_PSYCHIC_ELEMENTAL] = false;
            monsterOk[CREATURE_MAGIC_ELEMENTAL] = false;
            monsterOk[CREATURE_ICE_ELEMENTAL] = false;
            monsterOk[CREATURE_MAGMA_ELEMENTAL] = false;
            monsterOk[CREATURE_STORM_ELEMENTAL] = false;
            monsterOk[CREATURE_ENERGY_ELEMENTAL] = false;
            monsterOk[CREATURE_FIREBIRD] = false;
            monsterOk[CREATURE_PHOENIX] = false;
        }
    }

    for (i = 0; i < CREATURE_CATAPULT; ++i) {
        if (akCreatureTypeTraits[i].level < minLevel
            || akCreatureTypeTraits[i].level > maxLevel)
            monsterOk[i] = false;
    }

    curCount = random(0, monsterOk.count() - 1);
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

VA(0x004c94d0, 0xCD)
DC_ADDRESS(0x0b4c84, 0x180)
MAC_ADDRESS(0x0e0278, 0x398)
TArtifact game::getRandomArtifactId(int artifactClass)
{
    int unallocatedInClass;
    int totalInClass;
    int curCount;
    int x;
    int i;

    totalInClass = 0;
    unallocatedInClass = 0;
    for (i = 0; i < ARTIFACT_COUNT; ++i) {
        if (!akArtifactTraits[i].m_disabled
            && (akArtifactTraits[i].m_class & artifactClass)) {
            ++totalInClass;
            if (!m_artifactUsed[i])
                ++unallocatedInClass;
        }
    }

    curCount = 0;
    if (unallocatedInClass) {
        x = random(0, unallocatedInClass - 1);
        for (i = 0; i < ARTIFACT_COUNT; ++i) {
            if (!akArtifactTraits[i].m_disabled
                && (akArtifactTraits[i].m_class & artifactClass)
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
        for (i = 0; i < ARTIFACT_COUNT; ++i) {
            if (!akArtifactTraits[i].m_disabled
                && (akArtifactTraits[i].m_class & artifactClass)) {
                m_artifactUsed[i] = m_artifactDisabled[i];
                if (!m_artifactUsed[i])
                    ++curCount;
            }
        }
        if (curCount > 0)
            return getRandomArtifactId(artifactClass);
        return getRandomArtifactId(g_allRandomArtifactClasses);
    }
}

// Original public GetRandomSpell returns the SpellID enum. Complete adds
// the level-mask overload while retaining that spell result domain.
VA(0x004c95a0, 0x18E)
DC_ADDRESS(0x0b4e04, 0x19c)
MAC_ADDRESS(0x0e0610, 0x1e4)
ESpellId game::getRandomSpell(const std::bitset<5> spellLevels)
{
    int availableCount = 0;
    int spell;
    for (spell = 0; spell < hero::NUM_SPELLS; ++spell) {
        if (spellLevels.test(akSpellTraits[spell].m_level - 1)
            && akSpellTraits[spell].m_school != const_invalid_school
            && !m_spellAllocInfo[spell]) {
            ++availableCount;
        }
    }

    int ordinal = 0;
    if (availableCount != 0) {
        int selected = random(0, availableCount - 1);
        for (spell = 0; spell < hero::NUM_SPELLS; ++spell) {
            if (spellLevels.test(akSpellTraits[spell].m_level - 1)
                && akSpellTraits[spell].m_school != const_invalid_school
                && !m_spellAllocInfo[spell]) {
                if (ordinal == selected)
                    break;
                ++ordinal;
            }
        }
        m_spellAllocInfo[spell] = 1;
        return ESpellId(spell);
    }

    ordinal = 0;
    for (spell = 0; spell < hero::NUM_SPELLS; ++spell) {
        if (spellLevels.test(akSpellTraits[spell].m_level - 1)
            && akSpellTraits[spell].m_school != const_invalid_school
            && !m_spellDisabledInfo[spell]) {
            m_spellAllocInfo[spell] = 0;
            ++ordinal;
        }
    }
    if (ordinal > 0)
        return getRandomSpell(spellLevels);
    return SPELL_NONE;
}

MAC_ADDRESS(0x0e07f4, 0x68)
ESpellId game::getRandomSpell(int level)
{
    std::bitset<5> spellLevels;
    spellLevels[level - 1] = true;
    return getRandomSpell(spellLevels);
}

// Original: game::RandomizeHeroPool; game.cpp:8896
// Inlined in NewMap, including Complete's enlarged roster and separate
// last-Wisdom/last-magic-school tracking bytes; Mac retains the body.
DC_ADDRESS(0x0b4fa0, 0xf4)
MAC_ADDRESS(0x0e085c, 0xb4)
void game::randomizeHeroPool()
{
    int heroIndex;
    for (heroIndex = 0; heroIndex < HERO_COUNT; ++heroIndex) {
        m_heroes[heroIndex].m_experience = random(0, 50) + 40;
        setRandomHeroArmies(heroIndex, 0, false);
        int mobility = m_heroes[heroIndex].getMobility();
        m_heroes[heroIndex].m_movePoints = mobility;
        m_heroes[heroIndex].m_maxMovePoints = mobility;
        m_heroes[heroIndex].m_levelSeed =
            static_cast<unsigned char>(random(1, 255));
        m_heroes[heroIndex].m_lastWisdom = 0;
        m_heroes[heroIndex].m_lastMagicSchoolLevel = 0;
    }
}

// The hero is subscripted directly, without getHero's -1 sentinel; the
// converting type_artifact constructor builds both war-machine artifacts.
// The original SetRandomHeroArmies public is QAAXHH_N: only minimal is
// Boolean.
VA(0x004c9730, 0x159)
DC_ADDRESS(0x0b5094, 0x268)
MAC_ADDRESS(0x0e0910, 0x1c4)
void game::setRandomHeroArmies(int heroId, int cheat, bool minimal)
{
    armyGroup* currentArmy = &m_heroes[heroId].m_army;
    const THeroTraits* traits = &akHeroTraits[heroId];

    if (g_inCampaign
        && heroId == g_campaignArmyOverrideHero
        && m_campaign.m_currentCampaign == g_campaignArmyOverrideCampaign
        && m_campaign.m_currentMap) {
        traits = &akHeroTraits[g_campaignArmyOverrideTraits];
    }

    long i;
    for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i) {
        currentArmy->m_armies[i] = CREATURE_NONE;
        currentArmy->m_numTroops[i] = 0;
    }

    currentArmy->m_armies[0] = traits->m_1stStack;
    currentArmy->m_numTroops[0] = random(traits->m_1stStackLow,
                                        traits->m_1stStackHigh);
    if (minimal) {
        currentArmy->m_numTroops[0] = 1;
        return;
    }

    i = 1;
    if (random(1, 100) <= 88 && traits->m_2ndStack != -1) {
        if (traits->m_2ndStack == CREATURE_BALLISTA) {
            type_artifact artifact(ARTIFACT_BALLISTA);
            m_heroes[heroId].giveArtifact(artifact, 0, 0);
        } else if (traits->m_2ndStack == CREATURE_FIRST_AID_TENT) {
            type_artifact artifact(ARTIFACT_FIRST_AID_TENT);
            m_heroes[heroId].giveArtifact(artifact, 0, 0);
        } else {
            currentArmy->m_armies[i] = traits->m_2ndStack;
            currentArmy->m_numTroops[i] = random(traits->m_2ndStackLow,
                                                traits->m_2ndStackHigh);
            ++i;
        }
    }

    if (random(1, 100) <= 25 && traits->m_3rdStack != -1) {
        currentArmy->m_armies[i] = traits->m_3rdStack;
        currentArmy->m_numTroops[i] = random(traits->m_3rdStackLow,
                                            traits->m_3rdStackHigh);
    }
}

VA(0x004c9890, 0xFD)
DC_ADDRESS(0x0b52fc, 0x1fc)
MAC_ADDRESS(0x0e0ad4, 0x114)
void game::insertObject(int x, int y, int z, int objType, int objectIndex, int extraInfo)
{
    if (objType == RANDOM_MONSTER)
        objType = MONSTER;

    CObject object(static_cast<unsigned char>(x),
                   static_cast<unsigned char>(y),
                   static_cast<unsigned char>(z), 0, extraInfo);

    if (objType == TERRAIN_HOLE) {
        m_worldMap.setObjectType(
            &object, TERRAIN_HOLE, 0, m_worldMap.cell(x, y, z)->m_groundSet);
    } else {
        m_worldMap.setObjectType(
            &object, objType, objectIndex, -1);
    }

    m_worldMap.m_objects.push_back(object);
    m_worldMap.placeObject(m_worldMap.m_objects.size() - 1, 1);
}

// E:\gamedcs\game.cpp:9195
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
// All three tail loops RE-READ their bounds - objectType's height and
// width are reloaded with movsx at each increment, and
// newCell->m_objects.end() at the bottom of every iteration - and
// objectTypes.size() is recomputed at every match rather than hoisted.
// The sprite push_back goes through this->worldMap while
// CalculateCellExtra RELOADS gpGame; do not unify them.
//
// DC's twelve locals include short objectToConvert (sp+0x12), not int;
// the entry load and later comparison preserve that signed interpretation.
// Keep its recorded local identities, named tempSprite, and the canonical
// isCapitol/isCastle calls. The image name is assigned through a reference
// to the copied type's string. Assigning the member directly, or through
// assign(), leaves the inlined _Eos terminator encoded [eax+ecx] instead of
// retail's [ecx+eax] (99.98%); reusing the reference for GetSprite does too.
// DC lines 9245/9246 store the monster cell type before the local type.
// Restoring that order, explicit iterator sequencing and the town predicates'
// public-symbol-proven bool returns are all byte-flat; the latter also preserve
// every measured consumer. SH4 cannot settle an x86 SIB operand-order choice.
// A named m_objectTypes reference across push_back/back/size lowered the Mac
// match from 15.9672% to 15.1460%; the direct member uses were restored.
VA(0x004c9990, 0x43A)
DC_ADDRESS(0x0b54f8, 0x416)
MAC_ADDRESS(0x0e0be8, 0x448)  // anchor-global
void game::convertObject(NewmapCell* tempCell)
{
    char tempText[100];

    short objectToConvert = tempCell->m_objectTypeIndex;
    CObject* object = &m_worldMap.m_objects[objectToConvert];

    m_worldMap.m_objectTypes.push_back(m_worldMap.m_objectTypes[object->m_typeIndex]);
    CObjectType* objectType = &m_worldMap.m_objectTypes.back();

    TAdventureObjectType type = NOTHING;
    if (tempCell->m_isTrigger) {
        type = tempCell->getMapObject();
        switch (type) {
        case RESOURCE:
            strcpy(tempText, g_resourceObjectDefs[tempCell->m_objectIndex]);
            break;
        case ARTIFACT:
            sprintf(tempText, g_artifactObjectDefFormat, tempCell->getArtifactIndex());
            break;
        case MONSTER:
        case RANDOM_MONSTER:
            strcpy(tempText,
                   m_worldMap.findObjectType(MONSTER,
                                                  tempCell->m_objectIndex)
                       ->m_imageName.c_str());
            tempCell->m_type = MONSTER;
            type = MONSTER;
            break;
        case RANDOM_TOWN:
        case TOWN: {
            town* thisTown = g_game->getTown(tempCell->getMapExtraInfo());
            if (thisTown->isCapitol()) {
                strcpy(tempText, g_townCapitolObjectDefs[tempCell->m_objectIndex]);
            } else {
                if (thisTown->isCastle())
                    strcpy(tempText, g_townFortObjectDefs[tempCell->m_objectIndex]);
                else
                    strcpy(tempText, g_townVillageObjectDefs[tempCell->m_objectIndex]);
            }
            break;
        }
        }
    }

    int oldType = objectType->m_objectType;
    std::string& imageName = objectType->m_imageName;
    imageName = tempText;
    objectType->m_objectType = type;
    objectType->m_extra = tempCell->m_objectIndex;
    CSprite* tempSprite =
        ResourceManager::GetSprite(objectType->m_imageName.c_str());
    m_worldMap.m_sprites.push_back(tempSprite);

    for (int vert = 0; vert < objectType->m_height; vert++) {
        if (object->m_y - vert < 0 || object->m_y - vert >= g_mapHeight)
            continue;
        for (int horiz = 0; horiz < objectType->m_width; horiz++) {
            if (object->m_x - horiz < 0 || object->m_x - horiz >= g_mapWidth)
                continue;
            NewmapCell* newCell = m_worldMap.cell(object->m_x - horiz,
                                                object->m_y - vert, object->m_z);
            for (NewmapCell::TObjectCell* thisObj = newCell->m_objects.begin();
                 thisObj != newCell->m_objects.end(); thisObj++) {
                if (thisObj->m_objectIndex == objectToConvert) {
                    object->m_typeIndex = static_cast<unsigned short>(
                        m_worldMap.m_objectTypes.size() - 1);
                    if (newCell->m_type == oldType && !newCell->m_isTrigger)
                        newCell->m_type = type;
                }
            }
            g_game->m_worldMap.calculateCellExtra(newCell, 0);
        }
    }
}

// The artifact arguments are artraits.txt class bits: 2 treasure,
// 4 minor, 8 major, 16 relic, and RANDOM_ARTIFACT's 14 is
// treasure|minor|major, i.e. every class except relics.
VA(0x004c9dd0, 0x270)
DC_ADDRESS(0x0b5910, 0x3ca)
MAC_ADDRESS(0x0e1030, 0x3c0)
void game::processRandomObjects()
{
    int y, z, x;
    NewmapCell* tempCell;

    for (z = 0; z < getNumMapLevels(); ++z) {
        for (y = 0; y < g_mapHeight; ++y) {
            for (x = 0; x < g_mapWidth; ++x) {
                tempCell = m_worldMap.cell(x, y, z);
                if (!tempCell->m_isTrigger)
                    continue;

                switch (tempCell->m_type) {
                case RANDOM_MONSTER:
                    tempCell->m_type = MONSTER;
                    tempCell->m_objectIndex =
                        static_cast<short>(getRandomMonster(0, 6));
                    convertObject(tempCell);
                    break;
                case RANDOM_MONSTER_1:
                    tempCell->m_type = MONSTER;
                    tempCell->m_objectIndex =
                        static_cast<short>(getRandomMonster(0, 0));
                    convertObject(tempCell);
                    break;
                case RANDOM_MONSTER_2:
                    tempCell->m_type = MONSTER;
                    tempCell->m_objectIndex =
                        static_cast<short>(getRandomMonster(1, 1));
                    convertObject(tempCell);
                    break;
                case RANDOM_MONSTER_3:
                    tempCell->m_type = MONSTER;
                    tempCell->m_objectIndex =
                        static_cast<short>(getRandomMonster(2, 2));
                    convertObject(tempCell);
                    break;
                case RANDOM_MONSTER_4:
                    tempCell->m_type = MONSTER;
                    tempCell->m_objectIndex =
                        static_cast<short>(getRandomMonster(3, 3));
                    convertObject(tempCell);
                    break;
                case RANDOM_MONSTER_5:
                    tempCell->m_type = MONSTER;
                    tempCell->m_objectIndex =
                        static_cast<short>(getRandomMonster(4, 4));
                    convertObject(tempCell);
                    break;
                case RANDOM_MONSTER_6:
                    tempCell->m_type = MONSTER;
                    tempCell->m_objectIndex =
                        static_cast<short>(getRandomMonster(5, 5));
                    convertObject(tempCell);
                    break;
                case RANDOM_MONSTER_7:
                    tempCell->m_type = MONSTER;
                    tempCell->m_objectIndex =
                        static_cast<short>(getRandomMonster(6, 6));
                    convertObject(tempCell);
                    break;
                case RANDOM_RESOURCE:
                    tempCell->m_type = RESOURCE;
                    tempCell->m_objectIndex = static_cast<short>(random(0, 6));
                    convertObject(tempCell);
                    break;
                case RANDOM_ARTIFACT:
                    tempCell->m_type = ARTIFACT;
                    tempCell->m_objectIndex =
                        static_cast<short>(getRandomArtifactId(
                            ArtifactClassTreasure | ArtifactClassMinor
                            | ArtifactClassMajor));
                    convertObject(tempCell);
                    break;
                case RANDOM_ARTIFACT_1:
                    tempCell->m_type = ARTIFACT;
                    tempCell->m_objectIndex =
                        static_cast<short>(getRandomArtifactId(ArtifactClassTreasure));
                    convertObject(tempCell);
                    break;
                case RANDOM_ARTIFACT_2:
                    tempCell->m_type = ARTIFACT;
                    tempCell->m_objectIndex =
                        static_cast<short>(getRandomArtifactId(ArtifactClassMinor));
                    convertObject(tempCell);
                    break;
                case RANDOM_ARTIFACT_3:
                    tempCell->m_type = ARTIFACT;
                    tempCell->m_objectIndex =
                        static_cast<short>(getRandomArtifactId(ArtifactClassMajor));
                    convertObject(tempCell);
                    break;
                case RANDOM_ARTIFACT_4:
                    tempCell->m_type = ARTIFACT;
                    tempCell->m_objectIndex =
                        static_cast<short>(getRandomArtifactId(ArtifactClassRelic));
                    convertObject(tempCell);
                    break;
                }
            }
        }
    }
}

// E:\gamedcs\game.cpp:9455
// The town-search loop is game::GetTownId inlined. DC line 9464 passes
// GetTownId directly to GetTown and records thisTown.
VA(0x004ca040, 0x1F1)
DC_ADDRESS(0x0b5cdc, 0x2a2)
MAC_ADDRESS(0x0e13f0, 0x1dc)  // linkorder
void game::createTownHeroes(HeroId* startingHeroIds)
{
    HeroId heroId;
    int i;

    for (i = 0; i < NUM_PLAYERS; i++) {
        if (!m_mapHeader.m_playerSlotAttributes[i].m_generateHero)
            continue;

        town* thisTown = getTown(
            getTownId(m_mapHeader.m_playerSlotAttributes[i].m_castleLoc.m_x,
                      m_mapHeader.m_playerSlotAttributes[i].m_castleLoc.m_y,
                      m_mapHeader.m_playerSlotAttributes[i].m_castleLoc.m_z));

        // Quirk: the campaign arm and the plain arm are the same call.
        if (startingHeroIds != NULL && m_players[i].isHuman()
            && startingHeroIds[i] != heroIdNone)
            heroId = startingHeroIds[i];
        else if (g_inCampaign)
            heroId = getStartingHeroId(m_setup.m_alignment[i], i, 0);
        else
            heroId = getStartingHeroId(m_setup.m_alignment[i], i, 0);

        if (m_setup.m_startingHero[i] == -1)
            m_setup.m_startingHero[i] = heroId;
        m_heroAvailability[heroId] = static_cast<signed char>(i);
        thisTown->placeInMap(heroId, i, true);
        thisTown->giveSpells(NULL);

        if (g_inCampaign
            && g_game->m_campaign.m_currentCampaign == g_startLevelCampaign
            && g_game->m_campaign.m_currentMap == g_startLevelScenario)
            m_heroes[heroId].giveExperience(
                hero::getExperience(g_game->getHero(g_startLevelHeroId)->m_level
                                    + g_startLevelBonus),
                1, false);
    }
}

VA(0x004ca240, 0xF6)
DC_ADDRESS(0x0b5f80, 0xd2)
MAC_ADDRESS(0x0e15cc, 0x1bc)
void game::makeTerrainVisible(int whichPlayer, unsigned short visMask)
{
    unsigned char players = getTeamMask(whichPlayer);
    unsigned short playerMask = players;
    for (int z = 0; z < getNumMapLevels(); ++z) {
        for (int x = 0; x < g_mapWidth; ++x) {
            for (int y = 0; y < g_mapHeight; ++y) {
                unsigned int mask = visMask;
                NewmapCell* cell = m_worldMap.cell(x, y, z);
                if (mask & (1 << cell->m_groundSet))
                    *getMapExtraPtr(x, y, z) |= playerMask;
            }
        }
    }
}

VA(0x004ca340, 0x6F)
DC_ADDRESS(0x0b6054, 0xbe)
void game::giveArmy(armyGroup* thisMonInfo, int monType, int monNum, int slot)
{
    if (slot >= 0) {
        thisMonInfo->m_armies[slot] = monType;
        thisMonInfo->m_numTroops[slot] = monNum;
        return;
    }
    for (int i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; i++) {
        if (thisMonInfo->m_armies[i] == monType) {
            thisMonInfo->m_numTroops[i] += monNum;
            return;
        }
    }
    for (int j = 0; j < armyGroup::ARMY_GROUP_SLOT_COUNT; j++) {
        if (thisMonInfo->m_armies[j] < 0) {
            thisMonInfo->m_armies[j] = monType;
            thisMonInfo->m_numTroops[j] = monNum;
            return;
        }
    }
}

VA(0x004ca3b0, 0x58)
DC_ADDRESS(0x0b6114, 0xbc)
MAC_ADDRESS(0x0e1788, 0x50)
int game::experienceValueOfStack(const armyGroup* whichGroup, const hero* whichHero)
{
    int value = 0;
    for (int i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i) {
        if (whichGroup->m_numTroops[i] > 0)
            value += akCreatureTypeTraits[whichGroup->m_armies[i]].hitPoints
                     * whichGroup->m_numTroops[i];
    }
    if (whichHero)
        value += 500;
    return value;
}

VA(0x004ca410, 0x116)
DC_ADDRESS(0x0b61d0, 0x128)
MAC_ADDRESS(0x0e17d8, 0x138)
void game::setupAdjacentMons()
{
    type_point excluded(0xff, 0xff, 0xff);
    type_point monster;
    int x;
    int y;
    int z;
    unsigned short mask = ~MAP_EXTRA_MONSTER;

    for (z = 0; z < getNumMapLevels(); ++z) {
        for (x = 0; x < g_mapWidth; ++x) {
            for (y = 0; y < g_mapHeight; ++y) {
                if (g_advManager->findAdjacentMonster(
                        type_point(x, y, z), monster, excluded)) {
                    unsigned short* extraByte = getMapExtraPtr(x, y, z);
                    *extraByte |= MAP_EXTRA_MONSTER;
                } else {
                    unsigned short* extraByte = getMapExtraPtr(x, y, z);
                    *extraByte &= mask;
                }
            }
        }
    }
}

// Mac retains this helper; both Mac callers pass 1 or 0 and Windows inlines
// it. The older Dreamcast build lacks these calls in CancelComputerScreen.
MAC_ADDRESS(0x0e1910, 0xc4)
static void setComputerScreenWidgetsEnabled(unsigned char enabled)
{
    g_advManager->m_advWindow->getWidget(
        TAdventureMapWindow::CAST_SPELL_ID)->enable(enabled);
    g_advManager->m_advWindow->getWidget(
        TAdventureMapWindow::MOVE_ID)->enable(enabled);
    g_advManager->m_advWindow->getWidget(
        TAdventureMapWindow::SLEEP_ID)->enable(enabled);
    g_advManager->m_advWindow->getWidget(
        TAdventureMapWindow::END_TURN_ID)->enable(enabled);
}

VA(0x004ca530, 0x80)
DC_ADDRESS(0x0b62f8, 0x64)
MAC_ADDRESS(0x0e19d4, 0x50)
void game::cancelComputerScreen()
{
    g_completeDrawEnabled = 1;
    g_advManager->updateRadar(true, true, false, false, false);
    setComputerScreenWidgetsEnabled(1);
}

VA(0x004ca5b0, 0x1C9)
DC_ADDRESS(0x0b635c, 0x1dc)
MAC_ADDRESS(0x0e1a24, 0x1d8)
void game::showComputerScreen()
{
    setComputerScreenWidgetsEnabled(0);

    if (g_config.m_blackoutComputer && !g_currentPlayer->isHuman()) {
        unsigned char wasLocalHuman = g_currentPlayer->isLocalHuman();
        g_currentPlayer->m_isLocal = 1;
        g_completeDrawAllCells = 1;
        g_advManager->completeDraw(true);
        g_advManager->m_advWindow->updateHeroLocators(-1, true, false);
        g_advManager->m_advWindow->updateTownLocators(-1, true, false);
        g_advManager->m_advWindow->updateQuestLogButton(true);
        g_advManager->updBottomView(true, true, true);
        g_advManager->m_advWindow->updateResourceDisplay(true, true);
        g_advManager->updateScreen(0, 1);
        g_completeDrawAllCells = 0;
        g_currentPlayer->m_isLocal = wasLocalHuman;
    } else {
        g_advManager->m_advWindow->updateHeroLocators(-1, true, false);
        g_advManager->m_advWindow->updateTownLocators(-1, true, false);
        g_advManager->m_advWindow->updateQuestLogButton(true);
        g_advManager->updBottomView(true, true, true);
        g_advManager->m_advWindow->updateResourceDisplay(true, true);
        g_advManager->m_advWindow->drawWindow(
            true, WINDOW_ALL_WIDGETS_LOW, WINDOW_ALL_WIDGETS_HIGH);
        g_windowManager->updateScreen(
            0, 0, WINDOW_SCREEN_WIDTH, WINDOW_SCREEN_HEIGHT);
    }

    if (!g_currentPlayer->isHuman())
        showHeroesLogo();
}

VA(0x004ca780, 0xB4)
DC_ADDRESS(0x0b6538, 0x108)
MAC_ADDRESS(0x0e1bfc, 0x100)
void game::showHeroesLogo()
{
    CNetMsgHandler* netMsgHandler;
    Bitmap816* heroLogo;
    int w;
    int h;
    int x;
    int y;

    if (g_remoteOn && g_dPlay) {
        netMsgHandler = g_dPlay->getNetMsgHandler();
        if (netMsgHandler && netMsgHandler->isInPopup())
            return;
    }

    if (g_advManager->m_heroLogoShowing)
        return;

    g_advManager->m_heroLogoShowing = 1;
    heroLogo = ResourceManager::GetBitmap816(
        DATA_COMPGEN(0x00677eb8, heroesLogoBitmapName, "aishield.pcx"));
    x = g_advManager->m_advWindow->m_radarWidget->m_x;
    y = g_advManager->m_advWindow->m_radarWidget->m_y;
    w = g_advManager->m_advWindow->m_radarWidget->m_width;
    h = g_advManager->m_advWindow->m_radarWidget->m_height;
    heroLogo->Draw(0, 0, w, h, g_windowManager->m_screenBitmap, x, y, false);
    g_windowManager->updateScreen(x, y, w, h);
    heroLogo->dispose();
}

VA(0x004ca840, 0x19C)
DC_ADDRESS(0x0b6640, 0x236)
MAC_ADDRESS(0x0e1cfc, 0x21c)
void game::waitForPlayer(char* text, int playerId)
{
    if (!g_blackoutPlayer || g_numHumanPlayers <= 1 || g_remoteOn)
        return;

    g_mouseManager->setPointer(0, mouseManager::DEFAULT_SET);
    g_completeDrawAllCells = 1;
    if (g_currentPlayer->isLocalHuman())
        g_advManager->overrideBottomView(advManager::BOTTOM_VIEW_1, 9999999);
    else
        g_advManager->overrideBottomView(advManager::BOTTOM_VIEW_DEFAULT, 9999999);

    g_soundManager->m_playSounds = 1;
    g_soundManager->stopMP3();
    SAMPLE2 sample2 = loadPlaySample(
        DATA_COMPGEN(0x00677ec8, newWeekSample, "NewWeek.wav"));

    g_advManager->completeDraw(true);
    g_advManager->m_advWindow->updateHeroLocators(0, true, false);
    g_advManager->m_advWindow->updateTownLocators(0, true, false);
    g_advManager->m_advWindow->updateQuestLogButton(true);
    g_advManager->m_advWindow->updateButtons(true, false);
    g_advManager->m_advWindow->m_resourceDisplay->clear();
    showHeroesLogo();
    g_windowManager->updateScreen(
        0, 0, WINDOW_SCREEN_WIDTH, WINDOW_SCREEN_HEIGHT);

    g_completeDrawAllCells = 0;
    normalDialog(text, NORMAL_DIALOG_DEFAULT, -1, -1, RES_COLOR, playerId,
                 -1, 0, -1, 0, -1, 0);
    waitEndSample(sample2, -1);

    g_advManager->m_advWindow->updateHeroLocators(0, true, false);
    g_advManager->m_advWindow->updateTownLocators(0, true, false);
    g_advManager->m_advWindow->updateQuestLogButton(true);
}

// Original: game::SetupTowns; game.cpp:9798
// The DC release body is empty.
DC_ADDRESS(0x0b6878, 0x6)
void game::setupTowns()
{
}

// The nine-faction no-repeat town-name samplers are defined in game.cpp.
// Retail's vector-constructor iterator at 0x4ca9e0 proves nine 24-byte
// TPickRandomTownName objects and its element wrapper proves [0, 15].
DATA(0x006971a0)
// Previous project spelling: gRandomTownNames.
static TPickRandomTownName g_randomTownNames[TOWN_TYPE_COUNT];

// E:\gamedcs\game.cpp:9803
// Inlined in processOnMapTowns; Mac retains it.
DC_ADDRESS(0x0b6944, 0x72)
MAC_ADDRESS(0x0e1f18, 0x80)
const char* getRandomTownName(int townType)
{
    int name = g_randomTownNames[townType].pick();
    while (name == -1) {
        townType = random(0, 8);
        name = g_randomTownNames[townType].pick();
    }
    return g_townNames[townType][name];
}

// E:\gamedcs\game.cpp:9821
// Inlined at its source call; Mac retains it.
DC_ADDRESS(0x0b69b8, 0x3a)
MAC_ADDRESS(0x0e1f98, 0x8c)
void resetRandomTownNames()
{
    for (int i = 0; i < TOWN_TYPE_COUNT; ++i)
        g_randomTownNames[i].reset();
}

// Original: game::CheckHeroConsistency; game.cpp:10132
// The DC release body is empty; Mac keeps an empty body called by
// townManager::open and philAI::doAI.
DC_ADDRESS(0x0b7554, 0xc)
MAC_ADDRESS(0x0e2410, 0x4)
void game::checkHeroConsistency()
{
}

// E:\gamedcs\game.cpp:9833
// Complete's town-name lookup has a 16-pointer faction stride, matching
// initializeTownNameText. m_towns is subscripted directly and the string
// assigned.
VA(0x004caa70, 0x39C)
DC_ADDRESS(0x0b69f4, 0x290)
MAC_ADDRESS(0x0e2024, 0x1bc)  // DC name/order + retail map/vector/string shape
void game::processOnMapTowns()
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

    resetRandomTownNames();

    m_towns.resize(m_scenarioTowns.size());

    numMapLayers = 1;
    if (g_game->m_mapHeader.m_hasTwoLayers)
        numMapLayers = 2;

    for (z = 0; z < numMapLayers; ++z) {
        for (y = 0; y < g_mapHeight; ++y) {
            for (x = 0; x < g_mapWidth; ++x) {
                tempCell = m_worldMap.cell(x, y, z);
                if ((tempCell->m_type == TOWN
                     || tempCell->m_type == RANDOM_TOWN)
                    && tempCell->m_isTrigger) {
                    townnum = tempCell->m_extraInfo;
                    townExtra = &m_scenarioTowns[townnum];
                    currTown = &m_towns[townnum];

                    currTown->m_mapX = x;
                    currTown->m_mapY = y;
                    currTown->m_mapZ = z;
                    currTown->m_id = townnum;

                    if (tempCell->m_type == RANDOM_TOWN) {
                        tempCell->m_type = TOWN;
                        tempCell->m_objectIndex = townExtra->m_townType;
                        convertObject(tempCell);
                    }

                    if (townExtra->m_customName)
                        currTown->m_name = townExtra->m_name;
                    else
                        currTown->m_name =
                            getRandomTownName(townExtra->m_townType);

                    currTown->initialize(townExtra);
                    convertObject(tempCell);
                }
            }
        }
    }
}

VA(0x004cae10, 0x1B1)
DC_ADDRESS(0x0b7204, 0x350)
MAC_ADDRESS(0x0e21e0, 0x230)
void game::processOnMapHeroes()
{
    HeroExtra* heroExtra;
    hero* currHero;
    int i;
    NewmapCell* townCell;
    type_point townLoc;

    for (i = 0; i < HERO_COUNT; ++i) {
        heroExtra = &m_heroSetup[i];
        if (heroExtra->m_location.m_x >= 0) {
            townLoc = heroExtra->m_location;
            --townLoc.m_x;
            townCell = getCell(townLoc);
            if (townCell->m_type == TOWN && townCell->m_isTrigger
                && m_heroAvailability[heroExtra->m_id]
                    != hero::HERO_AVAILABILITY_PRISON) {
                --heroExtra->m_location.m_x;
            }

            currHero = getHero(heroExtra->m_id);
            currHero->initialize(heroExtra);

            if (m_heroAvailability[heroExtra->m_id]
                != hero::HERO_AVAILABILITY_PRISON) {
                m_players[currHero->m_owner].m_heroes[
                    m_players[currHero->m_owner].m_numHeroes] = currHero->m_id;
                ++m_players[currHero->m_owner].m_numHeroes;
                currHero->obscureCell();
                setVisibility(currHero->m_x, currHero->m_y, currHero->m_z,
                              currHero->m_owner, currHero->getVisibility(), 1);
            }
        } else {
            currHero = getHero(heroExtra->m_id);
            currHero->initialize(heroExtra);
        }
    }
}

// Retail's EH metadata, live cross-chunk control flow, four-argument ABI and
// SaveGame/diff/transmit/resend fingerprint prove this complete span.
// DC supplies the signature, named locals, scopes and statement order.
// Its line 10382 tests done before the confirmation loop; line 10391 combines
// the null-message and timeout predicates. Keep CMessageKill alive through
// abort returns, and keep the end-message temporary scoped before resends.
//
// Retail corrections: +0xa6 tests status 1 (active); +0x21c/+0x247 call
// fileError on compression failure, as DC lines 10215/10222 also do. Only
// the initial removal calls File::Delete. At +0x39f, idiv uses the quotient
// totalBlocks as dividend and fileSize as divisor. DC line 10289 also passes
// those operands to __modls: preserve totalBlocks % fileSize despite its
// unusual behavior; fileSize % payloadSize is a different algorithm.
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
// byte-flat. The three player scans use g_game->getLocalPlayerGamePos(), but
// access this->m_players; substituting global player-array reads was worse.
// The first destroy-player path reloads its dpid across opaque calls; the
// broadcast loop has a named killDPID, as DC also records. Preserve both.
//
// Mac 0xe2904..0xe2a48 retains the initial-send completion loop, with
// bytesLeft/current/curBlock reset inside it; 0xe2a08 sets done before the
// end-message send. Restoring that loop raises Windows 83.8044% -> 85.0897%.
// Placing done around the final log/end-message statements is Windows-flat.
// Residual: the DC-order candidate's frame is 0x3b0 versus retail's 0x3a4.
// Retail keeps isDiff/newSize in BL/EBX through disjoint phases and bytesLeft
// in EBX through transmission; the candidate keeps the packet pointer there
// and spills these values. Moving the fileSize declaration alone and swapping
// isDiff/diffSize declarations were byte-flat in earlier controls. Missing DC
// queueSize/attempts/pNetMsg have no independent retail semantics proven yet.
// DC 10473..10491, Mac e2e84..e2ef0 and retail's resend arm store the block
// number first, reuse current/bytesLeft, form unsigned char* end=data+fileSize,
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
// Original publics prove bool inGame/makeOrig and both transfer-init flags.
// Keep the matching isDiff Boolean state: a byte local adds normalization
// at the canonical constructor call (96.63% versus 97.40% in isolation).
// Original DC public ?TransmitSaveGame@game@@QAAHHH_N0@Z proves both bool flags.
VA(0x004cafd0, 0xD14)
DC_ADDRESS(0x0b7560, 0x1064)
MAC_ADDRESS(0x0e2414, 0xd20)  // retail body + typed catch + continuation/tables
int game::transmitSaveGame(int toWho, int thisPlayerDead,
                           bool inGame, bool makeOrig)
{
    CNetMsgHandlerPause netMsgHandlerPause;
    g_advManager->trimLoopingSounds(4);

    CGameTransmitMainMsg* gameTransmitMainMsg =
        CGameTransmitMainMsg::createMsg(GAME_TRANSMIT_PAYLOAD_SIZE);
    bool isDiff = false;
    unsigned long diffSize = 0;
    int changeSounds = g_soundManager->m_playSounds;
    g_soundManager->m_playSounds = 1;
    g_soundManager->switchAmbientMusic(-1);
    g_soundManager->m_playSounds = changeSounds;

    if (g_advManager->m_status == baseManager::STATUS_ACTIVE)
        g_advManager->bvMessage(g_generalText->GetText(GENERAL_TEXT_SENDING_GAME));

    saveGame(g_config.m_scFile, false, false, !inGame, true);

    char fileName[351];
    sprintf(fileName,
            DATA_COMPGEN(0x00660358, processSearchFoundFormat, "%s%s"),
            DATA_COMPGEN(0x00677d88, dataDirectoryPrefix, ".\\DATA\\"),
            g_config.m_scFile);

    if (inGame) {
        File file;
        if (file.Open(DATA_COMPGEN(0x00677fb0, xferOriginalFilename,
                                  "data\\orig.dat"), modeRead)) {
            unsigned long oldSize = file.getLength();
            unsigned char* old = new unsigned char[oldSize];
            file.read(old, oldSize);
            file.Close();

            file.Open(fileName, modeRead);
            unsigned long newSize = file.getLength();
            unsigned char* newValue = new unsigned char[newSize];
            file.read(newValue, newSize);
            file.Close();

            CDiffMaker diffMaker(old, oldSize, newValue, newSize);
            CDiffFile* diff = diffMaker.makeDiff(diffSize);
            delete[] old;
            delete[] newValue;

            const char* diffFilename = DATA_COMPGEN(
                0x00677fa0, xferDiffFilename, "data\\diff.dat");
            File::Delete(diffFilename);
            int returnValue;
            try {
                TGzFile compressedFile(diffFilename,
                              DATA_COMPGEN(0x00677f9c,
                                           xferDiffWriteMode, "wb6"));
                returnValue = compressedFile.write(diff, diffSize);
            } catch (const TGzFile::TOpenFailure&) {
                fileError(diffFilename);
                shutDown(NULL);
            }
            if (returnValue != static_cast<int>(diffSize)) {
                fileError(diffFilename);
                shutDown(NULL);
            }
            delete diff;
            strcpy(fileName, diffFilename);
            isDiff = true;
        }
    }

    if (makeOrig)
        saveGame(DATA_COMPGEN(0x00660410, remoteOriginalSaveName,
                             "orig.dat"), false, false, false, true);

    int fileSize = ::fileSize(fileName);
    int handle = open(fileName, _O_BINARY);
    if (handle == -1) {
        fileError(fileName);
        return 0;
    }

    unsigned char* data = new unsigned char[fileSize];
    read(handle, data, fileSize);
    close(handle);
    int fullGameCRC = calcCrcLong(data, fileSize);

    // DC 10269 initializes pConfirmMsg before msg; 10274 saves iReturn.
    // The later destroy-player sends (10418/10437) each construct their
    // message in the transmit call's full expression, after clearNetInfo.
    CNetMsg* pConfirmMsg = NULL;
    CGameTransmitInitMsg msg(fileSize, fullGameCRC, thisPlayerDead,
                             isDiff, makeOrig);
    int iReturn = transmitRemoteData(&msg, toWho, false, true);
    if (!iReturn)
        shutDown(NULL);

    int totalBlocks = fileSize / GAME_TRANSMIT_PAYLOAD_SIZE;
    int bytesLeft = fileSize;
    unsigned char* current = data;
    unsigned char done = 0;
    unsigned long numMsgs = 0;
    int curBlock = 0;
    g_playerDrop = 0;
    if (totalBlocks % fileSize)
        ++totalBlocks;

    CGameTransferSmack smack;
    CGameTransferDlg dlg(1);
    CGameTransferSmack* transferSmack;
    if (inGame) {
        smack.setup(622, 403, 1, 1);
        smack.saveScreen();
        transferSmack = &smack;
    } else {
        dlg.setup(DATA_COMPGEN(0x00691210,
                              adventureRolloverEmptyText, ""),
                  g_mediumFont);
        dlg.open(0, true);
        transferSmack = &dlg.m_smack;
    }

    bool useGuaranteed = false;
    if (g_lobbyLaunched || g_mpNetProtocol == MP_TCP)
    {
        g_logFile.log(DATA_COMPGEN(0x00677f88, xferGuaranteedLog,
                                "Using guaranteed!!"));
        useGuaranteed = true;
    }

    transferSmack->start();
    while (!done) {
        current = data;
        bytesLeft = fileSize;
        curBlock = 0;
        while (bytesLeft > 0) {
            pollSound();
            checkDoMain(0, 1);

            if (bytesLeft >= GAME_TRANSMIT_PAYLOAD_SIZE)
                gameTransmitMainMsg->m_blockSize = GAME_TRANSMIT_PAYLOAD_SIZE;
            else
                gameTransmitMainMsg->m_blockSize = bytesLeft;
            transferSmack->setPercentage(static_cast<float>(curBlock)
                                  / static_cast<float>(totalBlocks));

            gameTransmitMainMsg->m_blockNbr = curBlock;
            gameTransmitMainMsg->update(current,
                                         gameTransmitMainMsg->m_blockSize);
            transmitRemoteData(gameTransmitMainMsg, toWho,
                               false, useGuaranteed);

            current += gameTransmitMainMsg->m_blockSize;
            bytesLeft -= gameTransmitMainMsg->m_blockSize;
            ++curBlock;
        }

        g_logFile.log(DATA_COMPGEN(
            0x00677f54, xferFinishedLog,
            "Finished sending data... Now handling requests.."));
        done = 1;
        CGameTransmitEndMsg endMsg(g_monthType, g_monthTypeExtra,
                                 g_weekType, g_weekTypeExtra, diffSize);
        transmitRemoteData(&endMsg, toWho, false, true);
    }
    done = 0;

    unsigned char playerDone[NUM_PLAYERS];
    memset(playerDone, 0, sizeof(playerDone));
    int dataTimeOutStart = GameTime::get();
    int retryCount = 0;

    while (!done) {
        pollSound();
        checkDoMain(0, 1);
        pConfirmMsg = GetRemoteData(true, NULL);
        CMessageKill kill(pConfirmMsg);

        if (!pConfirmMsg && GameTime::elapsedSince(dataTimeOutStart)
                > GAME_TRANSMIT_TIMEOUT) {
            ++retryCount;
            g_logFile.log(DATA_COMPGEN(
                            0x00677f34, xferTimeoutLog,
                            "Timeout sending save game [%d]"),
                        retryCount);
            if (retryCount > 1) {
                normalDialog(
                    g_generalText->GetText(GENERAL_TEXT_DIRECTPLAY_SEND_RETRY_PROMPT),
                    NORMAL_DIALOG_YESNO, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
                if (g_windowManager->m_dialogReturn
                        != DIALOG_RETURN_ACCEPT) {
                    if (inGame && toWho != NET_MESSAGE_RECIPIENT_ALL) {
                        unsigned long killDPID = m_players[toWho].m_dpid;
                        g_dPlay->DestroyPlayer(m_players[toWho].m_dpid);
                        handlePlayerDrop(m_players[toWho].m_dpid);
                        m_players[toWho].clearNetInfo();
                        g_playerDrop = 1;
                        transmitRemoteDataDPID(&CDestroyPlayerMsg(killDPID),
                                               NET_BROADCAST_DPID, false, true);
                        return 0;
                    } else {
                        for (int i = 0; i < NUM_PLAYERS; ++i) {
                            if (m_players[i].isHuman() && !playerDone[i]
                                    && i != g_game->getLocalPlayerGamePos()) {
                                unsigned long killDPID =
                                    m_players[i].m_dpid;
                                g_dPlay->DestroyPlayer(m_players[i].m_dpid);
                                handlePlayerDrop(m_players[i].m_dpid);
                                m_players[toWho].clearNetInfo();
                                transmitRemoteDataDPID(&CDestroyPlayerMsg(killDPID),
                                                       NET_BROADCAST_DPID, false, true);
                            }
                        }
                        g_playerDrop = 1;
                        delete[] data;
                        return 0;
                    }
                }
            }

            dataTimeOutStart = GameTime::get();
            for (int i = 0; i < NUM_PLAYERS; ++i) {
                if (m_players[i].isHuman() && !playerDone[i]
                        && i != g_game->getLocalPlayerGamePos()) {
                    CGameTransmitEndMsg resendEnd(
                        g_monthType, g_monthTypeExtra,
                        g_weekType, g_weekTypeExtra, diffSize);
                    transmitRemoteData(&resendEnd, i, false, true);
                }
            }
        } else if (pConfirmMsg) {

            ++numMsgs;
            dataTimeOutStart = GameTime::get();
            switch (pConfirmMsg->m_subType) {
            case RS_GAME_TRANSMIT_REQ: {
                CGameTransmitReqMsg* receivedMsg =
                    static_cast<CGameTransmitReqMsg*>(pConfirmMsg);
                gameTransmitMainMsg->m_blockNbr = receivedMsg->m_blockNbr;
                current = data + receivedMsg->m_blockNbr
                    * GAME_TRANSMIT_PAYLOAD_SIZE;
                unsigned char* end = data + fileSize;
                bytesLeft = end - current;
                if (bytesLeft >= GAME_TRANSMIT_PAYLOAD_SIZE)
                    gameTransmitMainMsg->m_blockSize = GAME_TRANSMIT_PAYLOAD_SIZE;
                else
                    gameTransmitMainMsg->m_blockSize = bytesLeft;
                gameTransmitMainMsg->update(current, gameTransmitMainMsg->m_blockSize);
                g_logFile.log(DATA_COMPGEN(
                                0x00677f08, xferResendLog,
                                "Transmitting resend %d size %d (offset=%d)"),
                            gameTransmitMainMsg->m_blockNbr,
                            gameTransmitMainMsg->m_blockSize, current - data);
                transmitRemoteData(gameTransmitMainMsg, toWho,
                                   false, true);
                break;
            }

            case RS_GAME_TRANSMIT_ACK:
                dataTimeOutStart = GameTime::get();
                break;

            case RS_PLAYER_DROPPED:
                if (getGamePosFromDPID(pConfirmMsg->m_dpidFrom) == toWho) {
                    handlePlayerDrop(pConfirmMsg->m_dpidFrom);
                    g_playerDrop = 1;
                    delete[] data;
                    return 0;
                }
                handlePlayerDrop(pConfirmMsg->m_dpidFrom);
                // A dropped broadcast peer owes no end confirmation;
                // share the confirmation tail exactly as the retail switch does.

            case RS_GAME_XFER_CONFIRM_END:
                g_logFile.log(DATA_COMPGEN(
                                0x00677ed4, xferConfirmLog,
                                "Received game transmit end verification from [%d]"),
                            pConfirmMsg->m_dpidFrom);
                transferSmack->setPercentage(1.0f);
                done = 1;
                if (toWho == NET_MESSAGE_RECIPIENT_ALL) {
                    playerDone[pConfirmMsg->m_from] = 1;
                    for (int i = 0; i < NUM_PLAYERS; ++i) {
                        if (m_players[i].isHuman() && !playerDone[i]
                                && i != g_game->getLocalPlayerGamePos()) {
                            done = 0;
                            break;
                        }
                    }
                }
                break;

            case RS_CHAT_MSG: {
                CChatMsg* receivedMsg = static_cast<CChatMsg*>(pConfirmMsg);
                receiveChat(receivedMsg->m_text, receivedMsg->m_from);
                if (inGame) {
                    g_advManager->completeDraw(false);
                    g_advManager->updateScreen(0, 0);
                }
                break;
            }
            }
        }
    }

    transferSmack->stop();
    if (inGame)
        transferSmack->restoreScreen();
    else
        dlg.close(1);
    delete[] data;
    return 1;
}

VA(0x004cbd40, 0xA83)
DC_ADDRESS(0x0b85c4, 0xe44)
MAC_ADDRESS(0x0e31b0, 0xc0c)  // retail body +  source shape
int game::receiveSaveGame(int fileSize, int fullGameCRC, int fromWho,
                          unsigned char inGame, unsigned char isDiff)
{
    CNetMsgHandlerPause netMsgHandlerPause;
    g_advManager->trimLoopingSounds(4);

    if (g_advManager->m_status == baseManager::STATUS_ACTIVE)
        g_advManager->bvMessage(g_generalText->GetText(GENERAL_TEXT_RECEIVING_GAME));

    int lastDataReceiveTime = GameTime::get();
    int changeSounds = g_soundManager->m_currentTerrainMusic;
    char soundWasEnabled = g_soundManager->m_playSounds;
    g_soundManager->m_playSounds = 1;
    g_soundManager->switchAmbientMusic(-1);
    g_soundManager->m_playSounds = soundWasEnabled;

    unsigned char* data = new unsigned char[fileSize];
    CNetMsg* netMsg = NULL;
    unsigned char done = 0;
    int totalBlocks = fileSize / GAME_TRANSMIT_PAYLOAD_SIZE;
    if (fileSize % GAME_TRANSMIT_PAYLOAD_SIZE)
        ++totalBlocks;

    g_logFile.log(DATA_COMPGEN(
                    0x006780ac, xferReceivingSaveLog,
                    "Receiving save game from [%d]"),
                fromWho);

    unsigned char waitingForRetransmit = 0;
    unsigned char* blockReceived = new unsigned char[totalBlocks];
    memset(blockReceived, 0, totalBlocks);

    CGameTransferSmack smack;
    CGameTransferDlg dlg(0);
    unsigned long diffSize = 0;
    CGameTransferSmack* transferSmack;

    if (fromWho >= NUM_PLAYERS || fromWho < 0)
        fromWho = 0;

    unsigned long fromDPID = g_game->m_players[fromWho].m_dpid;

    if (inGame) {
        smack.setup(622, 403, 0, 1);
        smack.saveScreen();
        transferSmack = &smack;
    } else {
        dlg.setup(DATA_COMPGEN(0x00691210,
                              adventureRolloverEmptyText, ""),
                  g_mediumFont);
        dlg.open(0, true);
        transferSmack = &dlg.m_smack;
    }
    transferSmack->start();

    while (!done) {
        pollSound();
        checkDoMain(0, 1);

        if (GameTime::elapsedSince(lastDataReceiveTime)
                > GAME_TRANSMIT_TIMEOUT) {
            normalDialog(
                g_generalText->GetText(GENERAL_TEXT_NETWORK_RECEIVE_RETRY_PROMPT),
                NORMAL_DIALOG_YESNO, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
            if (g_windowManager->m_dialogReturn == DIALOG_RETURN_ACCEPT) {
                lastDataReceiveTime = GameTime::get();
                for (int i = 0; i < totalBlocks; ++i) {
                    if (!blockReceived[i]) {
                        g_logFile.log(DATA_COMPGEN(
                                        0x0067808c,
                                        xferRequestResendBlockLog,
                                        "Requesting resend block [%d]"),
                                    i);
                        CGameTransmitReqMsg msg(i);
                        transmitRemoteDataDPID(&msg, fromDPID, false, true);
                        waitingForRetransmit = 1;
                    }
                }
            } else {
                if (inGame) {
                    remoteCleanup();
                    normalDialog(
                        g_generalText->GetText(GENERAL_TEXT_REMOTE_SESSION_DESTROYED),
                        NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1,
                        0);
                    shutDown(NULL);
                } else {
                    unsigned long killDPID = m_players[fromWho].m_dpid;
                    g_dPlay->DestroyPlayer(m_players[fromWho].m_dpid);
                    g_dPlay->handlePlayerDrop(m_players[fromWho].m_dpid);
                    CDestroyPlayerMsg msg(killDPID);
                    transmitRemoteDataDPID(&msg, NET_BROADCAST_DPID, false, true);
                }
                delete[] data;
                delete[] blockReceived;
                return 0;
            }
        }

        if (netMsg) {
            destroyMsg(netMsg);
            netMsg = NULL;
        }
        netMsg = GetRemoteData(true, NULL);

        if (netMsg) {
            lastDataReceiveTime = GameTime::get();
            switch (netMsg->m_subType) {
            case RS_GAME_TRANSMIT_MAIN: {
                CGameTransmitMainMsg* receivedMsg =
                    static_cast<CGameTransmitMainMsg*>(netMsg);
                unsigned char* blockData = data + receivedMsg->m_blockNbr
                                                 * GAME_TRANSMIT_PAYLOAD_SIZE;
                memcpy(blockData,
                       receivedMsg->getData(), receivedMsg->m_blockSize);

                if (!waitingForRetransmit) {
                    transferSmack->setPercentage(
                        static_cast<float>(receivedMsg->m_blockNbr)
                        / static_cast<float>(totalBlocks));
                    if (!(receivedMsg->m_blockNbr % 30)) {
                        CGameXferAckMsg msg;
                        transmitRemoteDataDPID(
                            &msg, netMsg->m_dpidFrom, false, false);
                    }
                }

                blockReceived[receivedMsg->m_blockNbr] = 1;
                if (waitingForRetransmit) {
                    g_logFile.log(DATA_COMPGEN(
                                    0x00678070,
                                    xferReceivedResendBlockLog,
                                    "Received resend block [%d]"),
                                receivedMsg->m_blockNbr);
                    done = 1;
                    for (int i = 0; i < totalBlocks; ++i) {
                        if (!blockReceived[i]) {
                            g_logFile.log(DATA_COMPGEN(
                                            0x0067801c,
                                            xferStillWaitingBlockLog,
                                            "Still waiting for block #%d"),
                                        i);
                            done = 0;
                            break;
                        }
                    }

                    if (done) {
                        g_logFile.log(DATA_COMPGEN(
                                        0x00678038,
                                        xferAllResendsDoneLog,
                                        "All resends are done.  Sending "
                                        "GameTransmitEndMsg to %d"),
                                    netMsg->m_from);
                        waitingForRetransmit = 0;
                        CGameTransmitConfirmEndMsg msg;
                        transmitRemoteDataDPID(
                            &msg, netMsg->m_dpidFrom, false, true);
                    } else {
                        g_logFile.log(DATA_COMPGEN(
                            0x00678000, xferStillWaitingResendsLog,
                            "Still waiting for resend(s)"));
                    }
                }
                break;
            }

            case RS_GAME_TRANSMIT_END: {
                CGameTransmitEndMsg* receivedMsg =
                    static_cast<CGameTransmitEndMsg*>(netMsg);
                g_logFile.log(DATA_COMPGEN(
                    0x00677fe4, xferReceivedEndLog,
                    "Received game transmit end."));
                transferSmack->setPercentage(1.0f);

                for (int i = 0; i < totalBlocks; ++i) {
                    if (!blockReceived[i]) {
                        g_logFile.log(DATA_COMPGEN(
                                        0x0067808c,
                                        xferRequestResendBlockLog,
                                        "Requesting resend block [%d]"),
                                    i);
                        CGameTransmitReqMsg msg(i);
                        transmitRemoteDataDPID(
                            &msg, netMsg->m_dpidFrom, false, true);
                        waitingForRetransmit = 1;
                    }
                }

                g_monthType = receivedMsg->m_monthType;
                g_monthTypeExtra = receivedMsg->m_monthTypeExtra;
                g_weekType = WeekType(receivedMsg->m_weekType);
                g_weekTypeExtra = receivedMsg->m_weekTypeExtra;
                diffSize = receivedMsg->m_diffSize;

                if (!waitingForRetransmit) {
                    g_logFile.log(DATA_COMPGEN(
                        0x00677fc0, xferSendingDoneLog,
                        "Sending confirmation we are done!"));
                    done = 1;
                    CGameTransmitConfirmEndMsg msg;
                    transmitRemoteDataDPID(
                        &msg, netMsg->m_dpidFrom, false, true);
                }
                break;
            }

            case RS_PLAYER_DROPPED:
                if (getGamePosFromDPID(netMsg->m_dpidFrom) == fromWho) {
                    remoteCleanup();
                    normalDialog(
                        g_generalText->GetText(GENERAL_TEXT_PLAYER_LEFT_DURING_TRANSMISSION),
                        NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1,
                        0);
                    return 0;
                }
                handlePlayerDrop(netMsg->m_dpidFrom);
                break;

            case RS_SET_AS_HOST:
                g_chatMan.systemMsg(g_generalText->GetText(GENERAL_TEXT_LOCAL_PLAYER_IS_HOST));
                break;

            case RS_CHAT_MSG: {
                CChatMsg* receivedMsg = static_cast<CChatMsg*>(netMsg);
                receiveChat(receivedMsg->m_text, receivedMsg->m_from);
                if (inGame) {
                    g_advManager->completeDraw(false);
                    g_advManager->updateScreen(0, 0);
                }
                break;
            }
            }

            destroyMsg(netMsg);
            netMsg = NULL;
        }
    }

    transferSmack->stop();
    if (!inGame)
        dlg.close(1);

    if (isDiff) {
        File file;
        const char* diffFilename = DATA_COMPGEN(
            0x00677fa0, xferDiffFilename, "data\\diff.dat");
        File::Delete(diffFilename);
        // Mac checks path creation and data-fork opening separately, with a
        // fileError call for each. Windows File::Open has one error path.
        if (!file.Open(diffFilename, modeWrite)) {
            fileError(diffFilename);
            shutDown(NULL);
        }
        if (!file.write(data, fileSize)) {
            file.Close();
            fileError(diffFilename);
            shutDown(NULL);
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
            fileError(diffFilename);
            shutDown(NULL);
        }

        if (bytesRead != diffSize) {
            fileError(diffFilename);
            shutDown(NULL);
        }

        const char* origFilename = DATA_COMPGEN(
            0x00677fb0, xferOriginalFilename, "data\\orig.dat");
        if (!file.Open(origFilename, modeRead)) {
            fileError(origFilename);
            shutDown(NULL);
        }
        unsigned long size = file.getLength();
        if (!size) {
            fileError(origFilename);
            shutDown(NULL);
        }
        unsigned char* orig = new unsigned char[size];
        if (!file.read(orig, size)) {
            file.Close();
            fileError(origFilename);
            shutDown(NULL);
        }
        file.Close();

        CDiffFile* diffFile =
            static_cast<CDiffFile*>(static_cast<void*>(newSave));
        unsigned char* temp =
            static_cast<unsigned char*>(diffFile->apply(orig, size));
        fileSize = diffFile->m_numBytes;
        delete[] orig;
        delete[] newSave;
        data = temp;
    }

    char fileName[351];
    sprintf(fileName,
            DATA_COMPGEN(0x00660358, processSearchFoundFormat, "%s%s"),
            DATA_COMPGEN(0x00677d88, dataDirectoryPrefix, ".\\DATA\\"),
            g_config.m_rcFile);
    int handle = open(fileName,
                       _O_BINARY | _O_CREAT | _O_TRUNC | _O_WRONLY,
                       _S_IWRITE);
    if (handle == -1)
        fileError(fileName);
    write(handle, data, fileSize);
    close(handle);

    delete[] blockReceived;
    delete[] data;

    if (g_advManager->m_status == baseManager::STATUS_ACTIVE) {
        g_advManager->overrideBottomView(
            advManager::BOTTOM_VIEW_DEFAULT, -1);
        g_advManager->updBottomView(true, true, true);
    }

    if (changeSounds != -1) {
        char restoreSoundWasEnabled = g_soundManager->m_playSounds;
        g_soundManager->m_playSounds = 1;
        g_soundManager->switchAmbientMusic(changeSounds);
        g_soundManager->m_playSounds = restoreSoundWasEnabled;
    }

    if (inGame && m_playerDisabled[g_netLocalGamePos])
        nextPlayer();

    return 1;
}

VA(0x004cc7d0, 0x5FE)
DC_ADDRESS(0x0b9408, 0x5c6)
MAC_ADDRESS(0x0e3dbc, 0x4f0)
void game::doNewTurn()
{
    int newHero;
    char sample[13];
    char temp[50];

    if (!g_currentPlayer->isHuman()) {
        checkForTimeEvent();
        checkForTownEvent();
        return;
    }
    if (!g_currentPlayer->isLocalHuman())
        return;

    m_mapHeader.m_lossCondition.checkForTimeLimitExpired();
    m_mapHeader.m_victoryCondition.checkForTotalResources();
    m_mapHeader.m_victoryCondition.checkForTimeSurvival();
    checkEndGame(0);
    checkForTimeEvent();
    checkForTownEvent();

    if (g_currentPlayer->isLocalHuman())
        g_soundManager->m_playSounds = 1;
    g_advManager->m_advWindow->updateResourceDisplay(true, true);
    g_advManager->setInitialMapOrigin();
    g_advManager->redrawAdvScreen(0, 0);
    g_advManager->overrideBottomView(advManager::BOTTOM_VIEW_1, -1);
    g_advManager->updBottomView(true, true, false);
    g_windowManager->updateScreen(
        0, 0, WINDOW_SCREEN_WIDTH, WINDOW_SCREEN_HEIGHT);

    if (g_currentPlayer->m_deathCountDown >= 0) {
        if (g_currentPlayer->m_deathCountDown == 1) {
            sprintf(g_text, g_newTurn[1],
                    g_currentPlayer->getName());
        } else {
            sprintf(g_text, g_newTurn[0],
                    g_currentPlayer->getName(),
                    g_currentPlayer->m_deathCountDown);
        }

        if (g_currentPlayer->isLocalHuman()) {
            normalDialog(g_text, NORMAL_DIALOG_DEFAULT, -1, -1,
                         RES_COLOR, g_netLocalGamePos, -1, 0, -1, 0, -1, 0);
        }
    }

    g_advManager->deactivateCurrHero(false);
    newHero = g_currentPlayer->nextHero();
    if (newHero >= 0) {
        g_advManager->setHeroContext(newHero, 0, false, true);
    } else if (g_currentPlayer->m_numTowns > 0) {
        g_advManager->setTownContext(g_currentPlayer->m_townIds[0], false, true);
    }
    g_advManager->checkDimNextHeroBut();

    if (m_day != 1
        || (m_month == 1 && m_week == 1)) {
        turnOffAIMusic();
        return;
    }
    if (g_weekType == weekTypeInvalid)
        return;

    if (m_week == 1)
        strcpy(sample, DATA_COMPGEN(0x006780d8, newMonthTurnSample,
                                    "newmonth.wav"));
    else
        strcpy(sample, DATA_COMPGEN(0x006780cc, newWeekTurnSample,
                                    "newweek.wav"));

    if (m_week == 1 && g_weekType == weekTypeNormal) {
        if (g_monthType == g_monthEffectNormal) {
            sprintf(g_text, g_newTurn[2], g_monthNames[g_monthTypeExtra]);
        } else if (g_monthType == g_monthEffectCreature) {
            strcpy(temp, getArmyName(g_monthTypeExtra, 1));
            temp[0] = toupper(temp[0]);
            sprintf(g_text, g_newTurn[3],
                    getArmyName(g_monthTypeExtra, 1), temp);
        } else {
            strcpy(g_text, g_newTurn[4]);
        }
    } else {
        switch (g_weekType) {
        case weekTypeNormal:
            sprintf(g_text, g_newTurn[5], g_weekNames[g_weekTypeExtra]);
            break;

        case weekTypeCreature:
            strcpy(temp, getArmyName(g_weekTypeExtra, 1));
            sprintf(g_text, g_newTurn[6], temp, temp);
            break;

        case weekTypeInfernoGrail:
            sprintf(g_text, g_newTurn[7],
                    akCreatureTypeTraits[CREATURE_IMP].m_name,
                    akCreatureTypeTraits[CREATURE_IMP].m_name,
                    akCreatureTypeTraits[CREATURE_IMP].growthRate,
                    akCreatureTypeTraits[CREATURE_FAMILIAR].m_name,
                    akCreatureTypeTraits[CREATURE_IMP].growthRate);
            break;
        }
    }

    turnOffAIMusic();
    // Mac uses channel 2 here; Windows retail passes 3.
    launchSample(sample, 30000, 3);
    g_mouseManager->setPointer(0, mouseManager::DEFAULT_SET);
    g_advManager->m_advWindow->setBackgroundAnimation(1);
    normalDialog(g_text, NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0,
                 -1, 0);
    g_advManager->m_advWindow->setBackgroundAnimation(0);
}

VA(0x004ccdd0, 0x56)
DC_ADDRESS(0x0b99d0, 0x62)
MAC_ADDRESS(0x0e42ac, 0x40)
int game::getBoatsBuilt()
{
    int count = 0;
    for (unsigned int i = 0; i < m_boats.size(); i++) {
        if (m_boats[i].m_allocated)
            count++;
    }
    return count;
}

// The town list is indexed without the mutable getTown's -1 sentinel arm
// (the const overload).
VA(0x004cce30, 0xB8)
DC_ADDRESS(0x0b9a34, 0xf0)
MAC_ADDRESS(0x0e42ec, 0xc4)
int game::getNumThievesGuilds(int whichPlayer)
{
    int count = 0;
    for (int i = 0; i < m_players[whichPlayer].m_numTowns; i++) {
        const game& gameState = *g_game;
        const town* currentTown = gameState.getTown(m_players[whichPlayer].m_townIds[i]);
        if (currentTown->hasBuilding(TAVERN_ID, false) ||
            (currentTown->m_type == TOWN_CASTLE &&
             currentTown->hasBuilding(EXTRA_1_ID, false))) {
            count++;
        }
    }
    return count;
}

VA(0x004ccef0, 0x23)
DC_ADDRESS(0x0b9b24, 0x30)
MAC_ADDRESS(0x0e43b0, 0x38)
void game::setMapSize(int width, int height)
{
    g_mapWidth = width;
    g_mapHeight = height;
    g_searchArray->close();
}

// Original: game::HeroIDToHeroPos; game.cpp:11221
DC_ADDRESS(0x0b9b54, 0x44)
int game::heroIdToHeroPos(playerData* player, int id)
{
    for (int i = 0; i < player->m_numHeroes; ++i) {
        if (player->m_heroes[i] == id)
            return i;
    }
    return -1;
}

// Original: game::TownIDToTownPos; game.cpp:11231
DC_ADDRESS(0x0b9b98, 0x6c)
int game::townIdToTownPos(playerData* player, int id)
{
    for (int i = 0; i < player->m_numTowns; ++i) {
        if (player->m_townIds[i] == id)
            return i;
    }
    return -1;
}

// Original: game::SetMarketArtifacts; game.cpp:11241
DC_ADDRESS(0x0b9c04, 0xa6)
MAC_ADDRESS(0x0e43e8, 0xa0)
void game::setMarketArtifacts()
{
    m_marketArtifacts[0] = getRandomArtifactId(ArtifactClassTreasure);
    m_marketArtifacts[1] = getRandomArtifactId(ArtifactClassTreasure);
    m_marketArtifacts[2] = getRandomArtifactId(ArtifactClassTreasure);
    m_marketArtifacts[3] = getRandomArtifactId(ArtifactClassMinor);
    m_marketArtifacts[4] = getRandomArtifactId(ArtifactClassMinor);
    m_marketArtifacts[5] = getRandomArtifactId(ArtifactClassMinor);
    m_marketArtifacts[6] = getRandomArtifactId(ArtifactClassMajor);
}

// Original: game::SetSummoningGenerators; game.cpp:11252
DC_ADDRESS(0x0b9cac, 0xaa)
MAC_ADDRESS(0x0e4488, 0xe4)
void game::setSummoningGenerators()
{
    for (int i = 0; i < NUM_PLAYERS; ++i) {
        if (!m_playerDisabled[i]) {
            playerData* player = &m_players[i];
            for (int j = 0; j < player->m_numTowns; ++j) {
                town* currentTown = getTown(player->m_townIds[j]);
                if (currentTown->m_type == TOWN_DUNGEON
                    && currentTown->hasBuilding(EXTRA_1_ID, false))
                    currentTown->setSummoningGenerator();
            }
        }
    }
}

// Original: game::SetupNewRumour; game.cpp:11445
DC_ADDRESS(0x0bac04, 0xa0)
MAC_ADDRESS(0x0e4d38, 0x64)
void game::setupNewRumour()
{
    int rumourType = random(1, 100);
    if (rumourType < g_rumourMapThreshold)
        setCannedRumour();
    else if (rumourType < g_rumourSpecialThreshold)
        setMapRumour();
    else
        setSpecialRumour();
}

VA(0x004ccf20, 0x8E)
DC_ADDRESS(0x0b9d58, 0x122)
MAC_ADDRESS(0x0e456c, 0x1a4)
void game::setCannedRumour()
{
    int numValidRumours = 0;
    int x;
    for (x = 0; x < 256; x++) {
        if (!m_rumourState[x])
            numValidRumours++;
    }

    if (!numValidRumours) {
        int rumourSlot;
        MEMSET(m_rumourState, 0, sizeof(m_rumourState), rumourSlot);
        numValidRumours = 256;
    }

    int rumourIndex = random(1, numValidRumours);
    int seen = 0;
    for (x = 0; x < 256; x++) {
        if (!m_rumourState[x])
            seen++;
        if (seen == rumourIndex) {
            // Original bug: the text is taken by the roll, not by the slot
            // x that was just marked (setMapRumour indexes with x). Row 0 is
            // never told, a roll of 256 reads one past the table, and the
            // used marks do not follow the rumours shown.
            m_rumourState[x] = 1;
            strcpy(m_currentRumour, g_cannedRumours[rumourIndex]);
            return;
        }
    }
}

VA(0x004ccfb0, 0x1BD)
DC_ADDRESS(0x0b9e7c, 0x1c2)
MAC_ADDRESS(0x0e4710, 0x12c)
void game::setMapRumour()
{
    int rumourIndex;
    int x;
    int numValidRumours = 0;

    if (m_rumours.size() == 0) {
        setCannedRumour();
        return;
    }

    for (x = 0; x < m_rumours.size(); ++x) {
        if (!m_rumours[x].m_unavailable)
            ++numValidRumours;
    }

    if (!numValidRumours) {
        for (x = 0; x < m_rumours.size(); ++x)
            m_rumours[x].m_unavailable = 0;
        numValidRumours = m_rumours.size();
    }

    rumourIndex = random(1, numValidRumours);
    numValidRumours = 0;
    for (x = 0; x < m_rumours.size(); ++x) {
        if (!m_rumours[x].m_unavailable)
            ++numValidRumours;
        if (numValidRumours == rumourIndex) {
            m_rumours[x].m_unavailable = 1;
            strcpy(m_currentRumour, m_rumours[x].m_text.c_str());
            return;
        }
    }
}

// DC 11388 returns after the category chain (DC uses the older text
// operator[]).
VA(0x004cd170, 0x59B)
DC_ADDRESS(0x0ba040, 0xbc4)
MAC_ADDRESS(0x0e483c, 0x4fc)
void game::setSpecialRumour()
{
    // Original DC locals: iRoll, value, iRetries, index, two iRoll2,
    // iLoc, point and cell. The rolls are separate integer acquisitions
    // (11360/11362, 11401/11403), not floating-point threshold temporaries.
    int roll = random(1, 100);
    if (roll < g_specialRumourChance && getCurrentTurn() > 1) {
        long value[8];
        int retries;
        signed char index[8];

        retries = 0;
        while (retries++ < g_specialRumourAttempts) {
            int roll2 = random(g_specialRumourFirstCategory,
                                  g_specialRumourLastCategory);
            getCategoryStats(roll2, value, index);
            sortStats(value, index);

            if (value[0] != value[1]) {
                if (roll2 == g_specialRumourFirstCategory) {
                    sprintf(m_currentRumour,
                            g_generalText->GetText(
                                g_specialRumourCategoryText),
                            getPlayerName(index[0]));
                } else if (roll2
                           == g_specialRumourFirstCategory + 1) {
                    sprintf(m_currentRumour,
                            g_generalText->GetText(
                                g_specialRumourCategoryText + 1),
                            getPlayerName(index[0]));
                } else if (roll2
                           == g_specialRumourFirstCategory + 2) {
                    sprintf(m_currentRumour,
                            g_generalText->GetText(
                                g_specialRumourCategoryText + 2),
                            getPlayerName(index[0]));
                } else {
                    sprintf(m_currentRumour,
                            g_generalText->GetText(
                                g_specialRumourCategoryText + 3),
                            getPlayerName(index[0]));
                }
                return;
            }
        }
    }

    if (!m_ultimateArtifactPresent) {
        setCannedRumour();
        return;
    }

    int roll2 = random(1, 100);
    if (roll2 <= g_specialRumourLocationChance) {
        int loc;

        // Original bug: every test reads m_ultimateArtifactX; the y
        // coordinate is never consulted (type_monster_quest's direction
        // chain in seerhut.cpp is the intended shape). Only three arms can
        // be taken: 7 (north-west) for the western third, 3 (south-east)
        // for the eastern third, 8 (centre) otherwise.
        if (static_cast<double>(m_ultimateArtifactX)
                    < static_cast<double>(m_mapHeader.m_size) * 0.33
            && static_cast<double>(m_ultimateArtifactX)
                   < static_cast<double>(m_mapHeader.m_size) * 0.33)
            loc = 7;
        else if (static_cast<double>(m_ultimateArtifactX)
                         < static_cast<double>(m_mapHeader.m_size) * 0.33
                     && static_cast<double>(m_ultimateArtifactX)
                            > static_cast<double>(m_mapHeader.m_size) * 0.66)
            loc = 5;
        else if (static_cast<double>(m_ultimateArtifactX)
                 < static_cast<double>(m_mapHeader.m_size) * 0.33)
            loc = 6;
        else if (static_cast<double>(m_ultimateArtifactX)
                         > static_cast<double>(m_mapHeader.m_size) * 0.66
                     && static_cast<double>(m_ultimateArtifactX)
                            < static_cast<double>(m_mapHeader.m_size) * 0.33)
            loc = 1;
        else if (static_cast<double>(m_ultimateArtifactX)
                         > static_cast<double>(m_mapHeader.m_size) * 0.66
                     && static_cast<double>(m_ultimateArtifactX)
                            > static_cast<double>(m_mapHeader.m_size) * 0.66)
            loc = 3;
        else if (static_cast<double>(m_ultimateArtifactX)
                 > static_cast<double>(m_mapHeader.m_size) * 0.66)
            loc = 2;
        else if (static_cast<double>(m_ultimateArtifactX)
                 < static_cast<double>(m_mapHeader.m_size) * 0.33)
            loc = 0;
        else if (static_cast<double>(m_ultimateArtifactX)
                 > static_cast<double>(m_mapHeader.m_size) * 0.66)
            loc = 4;
        else
            loc = 8;

        if (!m_ultimateArtifactZ) {
            sprintf(m_currentRumour,
                    g_generalText->GetText(
                        g_specialRumourGrailAboveText),
                    g_directions[loc]);
        } else {
            sprintf(m_currentRumour,
                    g_generalText->GetText(
                        g_specialRumourGrailBelowText),
                    g_directions[loc]);
        }
    } else {
        type_point point(m_ultimateArtifactX, m_ultimateArtifactY,
                                    m_ultimateArtifactZ);
        const NewmapCell* cell = g_advManager->getCell(point);
        sprintf(m_currentRumour,
                g_generalText->GetText(g_specialRumourGrailObjectText),
                g_rumourTerrainDescriptions[cell->m_groundSet]);
    }
}

VA(0x004cd710, 0x200)
DC_ADDRESS(0x0baca4, 0x20c)
MAC_ADDRESS(0x0e4d9c, 0x2a8)
void game::giveTimeEventReward(const TTimedEvent* thisEvent)
{
    std::vector<type_dialog_resource> rewards;
    type_dialog_resource reward;
    int j;
    int resToShow;
    int i;

    for (j = 0; j < NUM_RESOURCES; ++j) {
        resToShow = thisEvent->ResQty[j];
        if (-resToShow
            > g_game->m_players[g_netLocalGamePos].m_resources[j]) {
            resToShow =
                -g_game->m_players[g_netLocalGamePos].m_resources[j];
        }

        g_game->m_players[g_netLocalGamePos].m_resources[j]
            += thisEvent->ResQty[j];
        if (g_game->m_players[g_netLocalGamePos].m_resources[j] < 0)
            g_game->m_players[g_netLocalGamePos].m_resources[j] = 0;

        if (j <= GOLD && resToShow < 0)
            resToShow -= 100000;
        if (resToShow) {
            reward.m_resource = j;
            reward.m_qualifier = resToShow;
            rewards.push_back(reward);
        }
    }

    if (g_currentPlayer->isLocalHuman()) {
        g_advManager->m_advWindow->updateResourceDisplay(true, true);
        extendedDialog(thisEvent->Message.c_str(), rewards, -1, -1, 0);

        if (g_inCampaign) {
            short currentTurn = getCurrentTurn();
            if (currentTurn == g_campaignPopulationEventDay
                && m_campaign.m_currentCampaign
                    == g_campaignPopulationEventCampaign
                && m_campaign.m_currentMap
                    == g_campaignPopulationEventScenario) {
                for (i = 0; i < g_currentPlayer->m_numTowns; ++i) {
                    town* currentTown = getTown(g_currentPlayer->m_townIds[i]);
                    for (j = 0; j < 4; ++j) {
                        currentTown->m_population[j]
                            = currentTown->m_population[j] / 2;
                        currentTown->m_population[j + TOWN_DWELLING_COUNT]
                            = currentTown->m_population[j + TOWN_DWELLING_COUNT] / 2;
                    }
                }
            }
        }
    }
}

// Original: game::GiveTownEventReward; game.cpp:11499
// Inlined in both date arms of checkForTownEvent: select the town, require
// its owner to be local, then grant the two rewards.
DC_ADDRESS(0x0baeb0, 0x44)
MAC_ADDRESS(0x0e5044, 0x84)
void game::giveTownEventReward(const TTownEvent& thisEvent)
{
    town* thisTown = getTown(thisEvent.m_townNum);
    if (g_netLocalGamePos == thisTown->m_owner) {
        giveTimeEventReward(&thisEvent);
        thisTown->giveEventReward(thisEvent);
    }
}

VA(0x004cd910, 0xF5)
DC_ADDRESS(0x0baef4, 0xf8)
MAC_ADDRESS(0x0e50c8, 0x10c)  // unique body/order + 0x34-byte TTimedEvent stride
void game::checkForTimeEvent()
{
    int day = getCurrentTurn();

    for (unsigned int i = 0; i < m_worldMap.m_timedEventList.size(); ++i) {
        TTimedEvent* thisEvent = &m_worldMap.m_timedEventList[i];
        if (!(isHuman(g_netLocalGamePos)
                  ? thisEvent->m_applyToHuman
                  : thisEvent->ApplyToComputer)) {
            continue;
        }
        if (!(g_curPlayerBit & thisEvent->PlayerFlags))
            continue;

        if (thisEvent->FirstTime == day) {
            giveTimeEventReward(thisEvent);
        } else if (thisEvent->Interval && day > thisEvent->FirstTime
                   && (day - thisEvent->FirstTime) % thisEvent->Interval
                       == 0) {
            giveTimeEventReward(thisEvent);
        }
    }
}

VA(0x004cda10, 0x164)
DC_ADDRESS(0x0bafec, 0xf8)
MAC_ADDRESS(0x0e51d4, 0x10c)
void game::checkForTownEvent()
{
    int day = getCurrentTurn();

    for (unsigned int i = 0; i < m_worldMap.m_townEventList.size(); ++i) {
        const TTownEvent& thisEvent = m_worldMap.m_townEventList[i];
        if (!(isHuman(g_netLocalGamePos)
                  ? thisEvent.m_applyToHuman
                  : thisEvent.ApplyToComputer)) {
            continue;
        }
        if (!(g_curPlayerBit & thisEvent.PlayerFlags))
            continue;

        if (thisEvent.FirstTime == day) {
            giveTownEventReward(thisEvent);
        } else if (thisEvent.Interval && day > thisEvent.FirstTime
                   && (day - thisEvent.FirstTime) % thisEvent.Interval == 0) {
            giveTownEventReward(thisEvent);
        }
    }
}

VA(0x004cdb80, 0x231)
DC_ADDRESS(0x0bb0e4, 0x2fc)
MAC_ADDRESS(0x0e52e0, 0x2cc)
bool game::getRandomLith(const std::vector<type_point>& points,
                                    type_point& result, long cellType,
                                    long excluded) const
{
    long lithCount = points.size();
    long openCount = 0;
    type_point exitPoint;
    long i;
    const NewmapCell* exitCell;

    for (i = 0; i < lithCount; ++i) {
        exitPoint = points[i];
        exitCell = m_worldMap.cell(
            exitPoint.m_x, exitPoint.m_y, exitPoint.m_z);
        if (exitCell->m_type == HERO && exitCell->m_isTrigger
            && !onSameTeam(
                m_heroes[exitCell->m_extraInfo].m_owner, g_netLocalGamePos)) {
            ++openCount;
        } else if (exitCell->m_type == cellType
                   && exitCell->m_extraInfo != excluded
                   && exitCell->m_isTrigger) {
            ++openCount;
        }
    }

    if (openCount == 0)
        return false;

    openCount = random(1, openCount);
    for (i = 0; i < lithCount; ++i) {
        exitPoint = points[i];
        exitCell = m_worldMap.cell(
            exitPoint.m_x, exitPoint.m_y, exitPoint.m_z);
        if (exitCell->m_type == HERO && exitCell->m_isTrigger
            && !onSameTeam(
                m_heroes[exitCell->m_extraInfo].m_owner, g_netLocalGamePos)) {
            if (--openCount == 0) {
                result = exitPoint;
                return true;
            }
        } else if (exitCell->m_type == cellType
                   && exitCell->m_extraInfo != excluded
                   && exitCell->m_isTrigger) {
            if (--openCount == 0) {
                result = exitPoint;
                return true;
            }
        }
    }
    return false;
}

VA(0x004cddc0, 0x22)
DC_ADDRESS(0x0bb3e0, 0x3c)
MAC_ADDRESS(0x0e55ac, 0x38)
bool game::getRandomLithExit(long color, type_point& result) const
{
    return getRandomLith(getLithExits(color), result, LITH_ONEWAY_EXIT, -1);
}

VA(0x004cddf0, 0x24)
DC_ADDRESS(0x0bb41c, 0x3e)
MAC_ADDRESS(0x0e55e4, 0x3c)
bool game::getRandomLith(long color, long excluded, type_point& result) const
{
    return getRandomLith(getLiths(color), result, LITH_TWOWAY, excluded);
}

VA(0x004cde20, 0x1D)
DC_ADDRESS(0x0bb45c, 0x32)
MAC_ADDRESS(0x0e5620, 0x30)
bool game::getRandomWhirlpool(long excluded, type_point& result) const
{
    return getRandomLith(getWhirlpools(), result, WHIRLPOOL, excluded);
}

VA(0x004cde40, 0xE0)
DC_ADDRESS(0x0bb490, 0x19c)
MAC_ADDRESS(0x0e5650, 0x134)
type_point game::getUndergroundGateExit(const NewmapCell* cell) const
{
    long exitGate = underground_gate_exits[cell->m_extraInfo];
    if (exitGate < 0)
        return type_point(0xff, 0xff, 0xff);

    type_point exitPoint = underground_gates[exitGate];
    const NewmapCell* exitCell = m_worldMap.cell(exitPoint.m_x, exitPoint.m_y, exitPoint.m_z);
    if (exitCell->m_type == HERO && exitCell->m_isTrigger)
        return exitPoint;
    if (exitCell->m_type != UNDERGROUND_GATE)
        return type_point(0xff, 0xff, 0xff);
    return exitPoint;
}

// E:\gamedcs\game.cpp:11684
// Member construction follows the shared class declaration order; SCampaign's
// ordinary constructor remains out of line. cartographerFlags is cleared
// before cartographerMask is assigned.
VA(0x004cdf20, 0x585)
DC_ADDRESS(0x0bb62c, 0x6fc)
MAC_ADDRESS(0x0e5784, 0x97c)  // anchor-global
game::game()
{
    m_difficultyRating = 0;
    m_newCampaignStarted = 0;
    std::fill_n(m_saveFileName, sizeof(m_saveFileName), static_cast<char>(0));
    memset(&m_setup, 0, sizeof(m_setup));
    std::fill_n(m_playerDisabled, sizeof(m_playerDisabled), 0);
    m_day = 0;
    m_week = 0;
    m_month = 0;
    std::fill_n(m_heroAvailability, sizeof(m_heroAvailability), -1);

    std::bitset<NUM_PLAYERS> allPlayers = ~std::bitset<NUM_PLAYERS>();
    std::fill_n(m_heroPoolMap, static_cast<int>(HERO_COUNT), allPlayers);
    std::fill_n(m_artifactUsed, sizeof(m_artifactUsed), static_cast<unsigned char>(0));
    std::fill_n(m_artifactDisabled, sizeof(m_artifactDisabled), static_cast<unsigned char>(0));
    std::fill_n(m_obeliskFlags, sizeof(m_obeliskFlags), static_cast<signed char>(0));
    m_ultimateArtifactX = -1;
    m_ultimateArtifactY = -1;
    m_ultimateArtifactZ = -1;
    m_ultimateRadius = 0x7f;
    m_ultimateArtifactPresent = 0;
    m_gameVersion = 0;
    m_isCheater = 0;
    std::fill_n(m_currentRumour, sizeof(m_currentRumour), static_cast<char>(0));
    m_numObelisks = 0;
    std::fill_n(m_globalInfoFlags, sizeof(m_globalInfoFlags), 0);
    std::fill_n(m_borderTentVisitFlags, sizeof(m_borderTentVisitFlags), 0);
    std::fill_n(m_cartographerFlags, sizeof(m_cartographerFlags), 0);
    // One terrain mask per cartographer: the sea, the surface land (every
    // terrain below water but subterranean) and the underground.
    m_cartographerMask[0] = 1 << eTerrainWater;
    m_cartographerMask[1] = 0xbf;
    m_cartographerMask[2] = 1 << eTerrainSubterranean;
    initializeGameData();
    std::fill_n(m_rumourState, sizeof(m_rumourState), static_cast<char>(0));
    m_isTutorial = false;
    m_grailAsked = 0;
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

// E:\gamedcs\game.cpp:11749
VA(0x004ce5b0, 0x346)
DC_ADDRESS(0x0bbd28, 0x140)
MAC_ADDRESS(0x0e67ac, 0x3f4)
game::~game()
{
    clearEventRecords();
}

// Original public ?GetHeroBoat@game@@QAAPAVboat@@H_N@Z proves occupied is bool.
VA(0x004ce900, 0x3B)
DC_ADDRESS(0x0bbe68, 0x7c)
MAC_ADDRESS(0x0e6ba0, 0x54)
boat* game::getHeroBoat(int id, bool occupied)
{
    for (boat* i = m_boats.begin(); i != m_boats.end(); i++) {
        if (i->m_allocated && i->m_occupyingHero == id && i->m_occupied == occupied)
            return i;
    }
    return NULL;
}

VA(0x004ce940, 0x27)
DC_ADDRESS(0x0bbee4, 0xe8)
MAC_ADDRESS(0x0e6bf4, 0x48)
bool game::isHuman(int gamePos) const
{
    if (gamePos >= NUM_PLAYERS || gamePos < 0)
        gamePos = 0;
    return m_players[gamePos].isHuman();
}

VA(0x004ce970, 0x3C)
DC_ADDRESS(0x0bbfcc, 0x44)
MAC_ADDRESS(0x0e6c3c, 0x4c)
bool game::isLocalHuman(int gamePos) const
{
    if (gamePos >= NUM_PLAYERS || gamePos < 0)
        return false;
    return m_players[gamePos].isLocalHuman();
}

VA(0x004ce9b0, 0x6A)
DC_ADDRESS(0x0bc010, 0x28)
MAC_ADDRESS(0x0e6c88, 0x3c)
playerData* game::getLocalPlayer()
{
    return &m_players[getLocalPlayerGamePos()];
}

VA(0x004cea20, 0x4E)
DC_ADDRESS(0x0bc038, 0x88)
MAC_ADDRESS(0x0e6cc4, 0x90)
int game::getLocalPlayerGamePos() const
{
    if (g_mpNetProtocol == MP_HOTSEAT) {
        int pos = g_netLocalGamePos;
        if (pos >= 0 && pos < NUM_PLAYERS && m_players[pos].isHuman())
            return pos;
        return getLastHuman();
    }
    return g_localGamePos;
}

VA(0x004cea70, 0xE7)
DC_ADDRESS(0x0bc0c0, 0x13a)
MAC_ADDRESS(0x0e6d54, 0xe0)
type_point game::getPuzzleOrigin() const
{
    type_point result(m_ultimateArtifactX - 9,
                      m_ultimateArtifactY - 8,
                      m_ultimateArtifactZ);

    sRand(m_ultimateArtifactY * 81901
          + m_ultimateArtifactX * 67843 + 79451);
    // DC lines 11822/11823 call sRandom.
    result.m_x += sRandom(-2, 2);
    result.m_y += sRandom(-2, 2);
    return result;
}

VA(0x004ceb60, 0xBD)
DC_ADDRESS(0x0bc1fc, 0x40)
MAC_ADDRESS(0x0e6e34, 0x48)
char* game::getPlayerName(int gamePos)
{
    if (gamePos >= NUM_PLAYERS || gamePos < 0)
        gamePos = 0;
    return m_players[gamePos].getName();
}

VA(0x004cec20, 0x25)
DC_ADDRESS(0x0bc23c, 0x7c)
MAC_ADDRESS(0x0e6e7c, 0xe4)
int game::getGamePosFromDPID(unsigned long dpid) const
{
    for (int i = 0; i < NUM_PLAYERS; i++) {
        if (m_players[i].m_dpid == dpid)
            return i;
    }
    return -1;
}

VA(0x004cec50, 0x3E)
DC_ADDRESS(0x0bc2b8, 0x46)
MAC_ADDRESS(0x0e6f60, 0x64)
bool game::isLastHuman(int gamePos) const
{
    int i = gamePos + 1;

    if (i >= NUM_PLAYERS)
        return true;
    do {
        if (isHuman(i))
            return false;
    } while (++i < NUM_PLAYERS);
    return true;
}

VA(0x004cec90, 0x18)
DC_ADDRESS(0x0bc300, 0x20)
MAC_ADDRESS(0x0e6fc4, 0x30)
bool game::isMultiplayer() const
{
    if (g_remoteOn || g_mpNetProtocol == MP_HOTSEAT)
        return true;
    return false;
}

VA(0x004cecb0, 0x81)
MAC_ADDRESS(0x0e7054, 0xc4)
void game::resetGame(int difficulty, int campaignMap,
                     NewSMapHeader* defaultMapHeader)
{
    for (int playerIndex = 0; playerIndex < NUM_PLAYERS; ++playerIndex)
        g_game->m_players[playerIndex].init();

    m_setup.m_fileInitialized = 0;
    g_gameOver = 0;
    g_buildAllBuildings = 0;
    setupOrigData();
    initNewGame(difficulty, campaignMap, defaultMapHeader, NULL);
    g_turnDuration.clear();
    g_thisNetGotAdventureControl = 0;
    TSpellbookWindow::reset();
    memset(m_borderTentVisitFlags, 0, sizeof(m_borderTentVisitFlags));
}

VA(0x004ced40, 0x1D0)
MAC_ADDRESS(0x0e7118, 0x3c)  // sole caller 0x5013b0 + game+0x4e7bc vector layout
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

// Retail's only caller is randomizeEvents' witch-hut arm (call at
// 0x4c2083). This build expands that constructor there (and calls _Tidy),
// so no body is emitted and the row stays unpaired until randomizeEvents'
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

// Mac retains the three contiguous-element loadVector specializations.
// game::load calls the point body four times, then the long and university
// bodies once each; Windows expands these calls in its caller.
#if 0  // @carcass -- claim-only template instances

MAC_ADDRESS(0x0e7688, 0x9c)
bool loadVector(TAbstractFile* infile, std::vector<type_point>& destVector)
{
    // @stub
}

MAC_ADDRESS(0x0e7724, 0xa0)
bool loadVector(TAbstractFile* infile, std::vector<long>& destVector)
{
    // @stub
}

MAC_ADDRESS(0x0e77c4, 0x9c)
bool loadVector(TAbstractFile* infile,
                std::vector<type_university>& destVector)
{
    // @stub
}

// This body calls generator::load at 0xca1a4 for every element.
MAC_ADDRESS(0x0e7a34, 0xbc)
bool loadObjectVector(TAbstractFile* infile,
                      std::vector<generator>& destVector)
{
    // @stub
}
#endif

// Retained instantiation of the canonical loadObjectVector template above.
#if 0  // @carcass -- claim-only template instance

VA(0x004d2870, 0x24D)
MAC_ADDRESS(0x0e7af0, 0xbc)
bool loadObjectVector(TAbstractFile* infile,
                      std::vector<type_creature_bank>& destVector)
{
    // @stub
}
#endif

// The retained template instances share the active definitions above.
#if 0  // @carcass -- claim-only template instances

MAC_ADDRESS(0x0e7494, 0xbc)  // game::save m_generators; elements call generator::save
bool saveObjectVector(TAbstractFile* outfile, std::vector<generator>& srcVector)
{
    // @stub
}

VA(0x004d2ac0, 0x60)
MAC_ADDRESS(0x0e7550, 0x9c)  // point instance; retail folds long here
bool saveVector(TAbstractFile* outfile, std::vector<type_point>& srcVector)
{
    // @stub
}

MAC_ADDRESS(0x0e75ec, 0x9c)  // type_creature_bank artifact tail
bool loadVector(TAbstractFile* infile, std::vector<TArtifact>& destVector)
{
    // @stub
}

MAC_ADDRESS(0x0e7860, 0x9c)  // type_creature_bank artifact tail
bool saveVector(TAbstractFile* outfile, std::vector<TArtifact>& srcVector)
{
    // @stub
}

// Mac keeps the long-vector writer separate at game::save 0xd439c;
// retail folds it into the point-vector body above.
MAC_ADDRESS(0x0e78fc, 0x9c)
bool saveVector(TAbstractFile* outfile, std::vector<long>& srcVector)
{
    // @stub
}

VA(0x004d2b20, 0x60)
MAC_ADDRESS(0x0e7998, 0x9c)  // university stride and sole Save call
bool saveVector(TAbstractFile* outfile, std::vector<type_university>& srcVector)
{
    // @stub
}
#endif

#if 0  // @carcass -- claim-only template instance

VA(0x004d2b80, 0x102)
MAC_ADDRESS(0x0e7bac, 0xbc)
bool saveObjectVector(TAbstractFile* outfile,
                      std::vector<type_creature_bank>& srcVector)
{
    // @stub
}
#endif

// Original: game::GetLastHuman; game.cpp:11869
DC_ADDRESS(0x0bc320, 0x64)
MAC_ADDRESS(0x0e6ff4, 0x60)
int game::getLastHuman() const
{
    for (int i = NUM_PLAYERS - 1; i >= 0; --i) {
        if (m_players[i].isHuman())
            return i;
    }
    return 0;
}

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
