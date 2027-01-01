#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "artifact.h"
#include "sskilltraits.h"
#include "herospec.h"
#include "herotraits.h"
#include "advmgr.h"
#include "town.h"
#include "text.h"
#include "army.h"
#include "era.h"
#include "era_emissary.h"
#include "era_career.h"
#include "era_repairs.h"
#include "era_conversion.h"
#include "era_options.h"
#include "era_machines.h"
#include "era_balance.h"
#include "era_gear.h"
#include "era_magic.h"
#include "era_skills.h"
#include "era_creatures.h"
#include "era_sites.h"
#include "era_beasts.h"
#include "era_dwellings.h"
#include "era_calendar.h"
#include "era_difficulty.h"
#include "era_factions.h"
#include "era_roamers.h"
#include "era_mixed.h"
#include "era_fate.h"
#include "era_hooks.h"
#include "era_world_api.h"
#include "era_rules.h"
#include "bridge.h"
#include "era_rule_host.h"
#include "era_language.h"
#include "era_occasion.h"
#include "state.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>

// The game loads the English names and statistics into these tables once.
// Restore the loaded rows before opening another scenario in this process.
extern THeroSpecificAbility g_heroSpecificAbilitiesImp[kNumHeroes];
extern THeroTraits g_heroTraitsStorage[kNumHeroPortraits];
extern THeroClassTraits g_heroClassTraits[kNumHeroClasses];
extern TSSkillTraits aSecSkillTable[kNumSecSkills];

namespace Era {
static bool s_flyBack[kMaxCreatureRows];
static CreatureDefinition s_definitions[kMaxCreatureRows];

const CreatureDefinition& definitionOf(int id)
{
    static const CreatureDefinition original = {0};
    return unsigned(id) < kMaxCreatureRows ? s_definitions[id] : original;
}

extern TArtifactTraits (&artifactTable)[kNumArtifactTypes];
void resetRecipes();
static TCreatureTypeTraits* g_originalCreatures;
static TArtifactTraits* g_originalArtifacts;

struct TextChange {
    const char** target;
    const char* original;
    char* replacement;
    TextChange* previous;
};
static TextChange* g_textChanges;

struct SpecialtyText {
    int kind, subject;
    std::string text;
};
static std::vector<SpecialtyText> s_specialtyTexts;

void restoreTraits()
{
    memset(s_flyBack, 0, sizeof(s_flyBack));
    memset(s_definitions, 0, sizeof(s_definitions));
    resetRecipes();
    World::forgetTitles();
    while (g_textChanges) {
        TextChange* entry = g_textChanges;
        *entry->target = entry->original;
        g_textChanges = entry->previous;
        delete[] entry->replacement;
        delete entry;
    }
    s_specialtyTexts.clear();
    if (g_originalArtifacts) {
        memcpy(artifactTable, g_originalArtifacts, sizeof(artifactTable));
        delete[] g_originalArtifacts;
        g_originalArtifacts = NULL;
    }
    if (g_originalCreatures) {
        memcpy(creatureTable, g_originalCreatures, sizeof(creatureTable));
        delete[] g_originalCreatures;
        g_originalCreatures = NULL;
    }
}

// The higher ranks share the base skill name. Their descriptions belong
// to the same scenario as the ordinary ranks, never to the last hero viewed.
static const char* s_masterSkills[kNumSecSkills][CatalogMasteryGrandmaster - eMasteryExpert];

static const char* skillDescription(int skill, int rank)
{
    if (unsigned(skill) >= kNumSecSkills || rank < eMasteryBasic || rank > CatalogMasteryGrandmaster)
        return "";
    if (rank > kNumMasteries && s_masterSkills[skill][rank-CatalogMasteryMaster])
        return s_masterSkills[skill][rank-CatalogMasteryMaster];
    return aSecSkillTable[skill].m_levelDescriptions[min(rank,int(eMasteryExpert))-eMasteryBasic];
}

const char* skillText(const hero* who, int skill)
{
    return skillDescription(skill,skillRank(who,skill));
}

const char* offerText(int offer)
{
    return skillDescription(offeredSkill(offer),offeredRank(offer));
}

static void replaceText(const char*& target, const char* text)
{
    TextChange* entry = new TextChange;
    entry->target = &target;
    entry->original = target;
    entry->replacement = new char[strlen(text) + 1];
    strcpy(entry->replacement, text);
    entry->previous = g_textChanges;
    g_textChanges = entry;
    target = entry->replacement;
}

// The old callers copy a label into a buffer of fixed width. Names and
// descriptions of artifacts go only into gText, dialogs and events.
static const char** textCell(int kind, int id, int rank, unsigned& longest)
{
    longest = 511;
    switch (kind) {
    case TextAbility:
        return &creatureTable[id].special_ability;
    case TextUnit:
        longest = 39;
        return &creatureTable[id].m_name;
    case TextUnits:
        longest = 39;
        return &creatureTable[id].m_plural_name;
    case TextArtifact:
        longest = 639;
        return &artifactTable[id].m_description;
    case TextArtifactName:
        longest = 63;
        return &artifactTable[id].m_name;
    case TextSkill:
        if (!rank) {
            longest = 39;
            return &aSecSkillTable[id].m_name;
        }
        // The higher ranks have texts of their own beside the three rows.
        return rank > kNumMasteries ? &s_masterSkills[id][rank - CatalogMasteryMaster]
                                    : &aSecSkillTable[id].m_levelDescriptions[rank - eMasteryBasic];
    case TextBuilding:
        return &gBuildingInfoSpecial[id][rank];
    case TextHeroName:
        longest = kMaxHeroNameLength;
        return &g_heroTraitsStorage[id].m_name;
    case TextProfession:
        longest = 19;
        return &g_heroClassTraits[id].m_name;
    case TextFaction:
        longest = 19;
        return &gTownTypeNames[id + 1];
    case TextDwelling:
        longest = 39;
        return &gDwellingNames[id][rank];
    case TextDwellingInfo:
        longest = 300;
        return &gDwellingInfo[id][rank];
    case TextGenerator:
        longest = 39;
        return &gCreatureGenerator1Names[id];
    case TextSharedGenerator:
        longest = 39;
        return &gCreatureGenerator4Names[id];
    }
    return NULL;
}

const char* tableText(int kind, int id, int rank)
{
    unsigned longest;
    const char** cell = textCell(kind, id, rank, longest);
    return cell && *cell ? *cell : "";
}

bool rewrite(int kind, int id, int rank, const char* text)
{
    unsigned longest;
    const char** cell = textCell(kind, id, rank, longest);
    if (!cell || strlen(text) > longest)
        return false;
    if (strcmp(text, *cell ? *cell : ""))
        replaceText(*cell, text);
    return true;
}

// The specialties can still change after the rules have spoken.
bool describeSpecialty(int kind, int subject, const char* text)
{
    SpecialtyText one;
    if (strlen(text) > 511)
        return false;
    one.kind = kind;
    one.subject = subject;
    one.text = text;
    s_specialtyTexts.push_back(one);
    return true;
}

bool fliesBack(int id)
{
    return id == eCreatureHarpy || id == eCreatureHarpyHag ||
           (unsigned(id) < kMaxCreatureRows && s_flyBack[id]);
}

void flyBack(int id, bool on)
{
    if (unsigned(id) < kMaxCreatureRows)
        s_flyBack[id] = on;
}

static int cell(const std::string& row, const char* name)
{
    const char* text = content(row + name);
    return text ? atoi(text) : 0;
}

// What the features define about a creature comes after what they compute.
static void defineCreature(int id)
{
    struct Trait {
        const char* name;
        unsigned bit;
        bool inverse;
    };
    static const Trait traits[] = {
        {"alive", creatureAlive}, {"morale", creatureNoMorale, true}, {"freeAttack", creatureFreeAttack},
        {"undead", creatureUndead}, {"dragon", creatureDragon}, {"twice", creatureTwoAttacks},
        {"fireImmune", creatureImmuneToFireSpells}, {"noMeleePenalty", creatureNoMeleePenalty},
        {"shooter", creatureShootingArmy}
    };
    const std::string row = "creatures." + numberText(id) + ".";
    TCreatureTypeTraits& t = creatureTable[id];
    for (int i = 0; i < sizeof(traits) / sizeof(traits[0]); ++i)
        if (const char* text = content(row + traits[i].name)) {
            const bool on = (atoi(text) != 0) != traits[i].inverse;
            t.attributes = on ? t.attributes | traits[i].bit : t.attributes & ~traits[i].bit;
        }
    if (const char* town = content(row + "faction"))
        t.townType = TTownType(atoi(town));
    if (const char* tier = content(row + "tier"))
        t.level = atoi(tier);
    if (const char* shots = content(row + "shots"))
        t.numShots = atoi(shots);
    if (const char* returns = content(row + "returnAfterAttack"))
        s_flyBack[id] = atoi(returns) != 0;
    if (const char* rate = content(row + "fightRate")) {
        const __int64 value = __int64(t.baseFightValue) * (10000 + atoi(rate)) / 10000;
        t.baseFightValue = value < 1 ? 1 : value > INT_MAX ? INT_MAX : int(value);
    }
    CreatureDefinition& own = s_definitions[id];
    own.spellImmune = cell(row, "spellImmune") != 0;
    own.walksOverCorpse = cell(row, "walksOverCorpse") != 0;
    own.teleports = cell(row, "teleports") != 0;
    own.resistance = cell(row, "resistance");
    own.massThreshold = cell(row, "massThreshold");
    own.revivalTier = cell(row, "revivalTier");
    own.resurrection = cell(row, "resurrection");
    own.elementalGuard = cell(row, "elementalGuard");
    own.drain = cell(row, "drain");
    own.stare = cell(row, "stare");
    own.lightning = cell(row, "lightning");
    own.acid = cell(row, "acid");
}

void keepTraits()
{
    g_originalCreatures = new TCreatureTypeTraits[kMaxCreatureRows];
    memcpy(g_originalCreatures, creatureTable, sizeof(creatureTable));
    g_originalArtifacts = new TArtifactTraits[kNumArtifactTypes];
    memcpy(g_originalArtifacts, artifactTable, sizeof(artifactTable));
}

// Giving an unused row a real level puts it in GetRandomMonster's pool.
// ConvertObject needs a matching template before it can copy the sprite.
bool validateWanderers()
{
    for (int id = 0; id < kNumCreatureTypes; ++id) {
        if (g_originalCreatures[id].level < 0 && creatureTable[id].level >= 0 && !hasTemplate(MONSTER, id)) {
            char error[128];
            sprintf(error, "Creature %d has a tier but no wandering monster template", id);
            report(error);
            return false;
        }
    }
    return true;
}

void configureTraits()
{
    int i;
    for (i = 0; i < kMaxCreatureRows; ++i) {
        if (!unitAvailable(i) && !Catalog::creatureSiege(i))
            continue;
        TCreatureTypeTraits& t = creatureTable[i];
        if (t.damageHighBound < t.damageLowBound)
            t.damageHighBound = t.damageLowBound;
        // The keep supplies the numbers of its own towers.
        if (i != eCreatureArrowTower)
            defineCreature(i);
    }
    configureMachines();
    applyArtifactRules();
    for (unsigned n = 0; n < s_specialtyTexts.size(); ++n) {
        const SpecialtyText& one = s_specialtyTexts[n];
        for (i = 0; i < kNumHeroes; ++i) {
            THeroSpecificAbility& a = g_heroSpecificAbilitiesImp[i];
            if (a.m_type == one.kind && (one.subject < 0 || a.m_subject == one.subject))
                replaceText(a.m_longText, one.text.c_str());
        }
    }
}

// What a creature can become. `usual` comes from the definitions and holds
// from the first look at the map. The rules add the others at the start.
struct Training {
    int usual, anywhere, fort;
    bool free;
};
static Training s_training[kMaxCreatureRows];
static bool s_trained;

static int definedUpgrade(const char* table, int unit)
{
    const char* next = contentRow(table, unit);
    if (next)
        s_trained = true;
    return next ? atoi(next) : eCreatureNone;
}

void configureUpgrades()
{
    s_trained = false;
    for (int i = 0; i < kMaxCreatureRows; ++i) {
        Training& t = s_training[i];
        t.usual = t.anywhere = definedUpgrade("upgrades", i);
        t.fort = definedUpgrade("fort", i);
        t.free = false;
    }
}

void trainInto(int unit, int next)
{
    s_trained = true;
    s_training[unit].anywhere = s_training[unit].fort = next;
}

bool retrain(int unit, int next, bool free)
{
    Training& t = s_training[unit];
    if (t.fort >= 0 || t.anywhere >= 0)
        return false;
    s_trained = true;
    t.fort = next;
    t.free = free;
    return true;
}

// A Hill Fort has offers of its own. "elsewhere" is any other place, for
// example when a wild stack splits.
static int upgradeAt(int type, int original, bool elsewhere, bool mapSetup = false)
{
    if (!unitAvailable(type))
        return eCreatureNone;
    if (!s_trained)
        return original;
    const Training& t = s_training[type];
    const int next = mapSetup ? t.usual : !elsewhere && t.fort >= 0 ? t.fort : t.anywhere;
    return unitAvailable(next) && next != type ? next : original;
}

int upgradedMonster(int type, int ordinary, bool mapSetup)
{
    return upgradeAt(type, ordinary, true, mapSetup);
}

int hillFort(int type)
{
    return upgradeAt(type, unitAvailable(type) ? UpgradedCreatureType(TCreatureType(type)) : eCreatureNone, false);
}

// The scripts change one table for the whole game (MA:U, FOH_UpgradeTo and
// FOH_CanBeUpgraded in the engine).
int upgradeOf(int type, int original)
{
    return s_trained ? upgradeAt(type, original, true) : original;
}

bool upgradable(int type, bool original)
{
    if (!s_trained)
        return original;
    return unitAvailable(type) && (original || upgradeAt(type, eCreatureNone, true) >= 0);
}

// A level, Scouting or a scope can reveal land during hero setup too.
// ProcessOnMapHeroes repeats the reveal without recording it, so the
// first call here is what puts the changed tiles in the replay.
void lookAround(const hero* who)
{
    if (!plugins() || !gpGame || !mapExtra || !who || who->playerOwner < 0 || who->playerOwner >= kNumPlayers
        || who->mapX < 0 || who->mapX >= MAP_WIDTH || who->mapY < 0 || who->mapY >= MAP_HEIGHT
        || who->mapZ < 0 || who->mapZ >= gpGame->GetNumMapLevels())
        return;
    gpGame->SetVisibility(who->mapX, who->mapY, who->mapZ, who->playerOwner,
                          who->GetVisibility(), false);
}

// A creature specialty covers the creature and its upgrade, in ERA also
// the upgrades of the upgrade.
bool specialCreature(int subject, int unit)
{
    if (unit == subject)
        return true;
    if (subject == eCreatureBallista)
        return false;
    if (!plugins())
        return unit == gpGame->get_upgraded_creature_type(TCreatureType(subject));
    // 0x10003790 keeps all the visited types. A chain can join a cycle
    // without ever returning to the first creature.
    bool seen[kMaxCreatureRows] = {false};
    while (unitAvailable(subject) && !seen[subject]) {
        seen[subject] = true;
        subject = upgradeOf(subject, UpgradedCreatureType(TCreatureType(subject)));
        if (subject >= 0 && subject == unit)
            return true;
    }
    return false;
}

bool freePromotion(int type)
{
    return s_trained && unitAvailable(type) && s_training[type].free;
}

// The items add to the hit points that the hero's skills have raised.
// Only the Elixir of Life goes by them, a quarter for the living.
int hitPointBonus(const hero* owner, int type, int original)
{
    if (!handles(onHeroNumber) || type < 0 || type >= kMaxCreatureRows)
        return original;
    const TCreatureTypeTraits& t = akCreatureTypeTraits[type];
    const int percent = (t.attributes & creatureAlive) && owner->IsWieldingArtifact(eArtifactElixirOfLife) ? 25 : 0;
    const int health = heroNumber(HeroNumberHealth, owner, t.hitPoints, t.hitPoints, type);
    const int items = original - t.hitPoints * percent / 100 + health * percent / 100;
    return health - t.hitPoints + heroNumber(HeroNumberHealthBonus, owner, items, health, type);
}

int spellDiscount(const hero& who, int spell, int points)
{
    return heroNumber(HeroNumberSpellDiscount, &who, points, points, spell);
}

void tentHealing(const hero* owner, int count, int& low, int& high)
{
    const int least = heroNumber(HeroNumberTentLow, owner, low, low, eCreatureFirstAidTent, count);
    const int most = heroNumber(HeroNumberTentHigh, owner, high, high, eCreatureFirstAidTent, count);
    if (least >= 0 && least <= most) {
        low = least;
        high = most;
    }
}

float necromancy(const hero& who, float base)
{
    const int percent = int(100 * base + 0.5f);
    const int raised = heroNumber(HeroNumberNecromancy, &who, percent, percent);
    return raised == percent ? base : max(0, min(raised, 100)) / 100.0f;
}

int siegeDamage(const hero* defender, int damage, bool moat)
{
    return defender ? max(0, heroNumber(moat ? HeroNumberMoatDamage : HeroNumberTowerDamage, defender, damage, damage)) : damage;
}

void endTurn()
{
    if (giCurPlayer < 0 || giCurPlayer >= kNumPlayers)
        return;
    Occasion rules(onTurnEnded, giCurPlayer);
    if (!rules.before(1100))
        return;
    rules.finish();
}

// CalledBeforeTurnNew and CalledBeforeTurn1New of the WoG engine: the daily rules
// of a player come right before the timed events of the map. In a hot seat game
// this person has the screen by then. It is the same for the first turn of a map.
void startTurn(int player)
{
    const bool first = opensDay();
    Occasion rules(onTurnStarted, player, first);
    if (!rules.before(14000))
        return;
    // The engine's own rules: DaylyCastle to DaylyAIExperience.
    // CalledBeforeTurn1New (0x7053BD) first calls DaylyAIExperience(-1).
    if (first && gpGame->get_current_turn() <= 1) {
        repairHeroLists();
        if (!rules.before(13990))
            return;
    }
    if (!rules.before(13800))
        return;
    beastMorning(player);
    if (!rules.before(13700))
        return;
    emissaryMorning(player);
    if (!rules.before(13500))
        return;
    fatesMorning(player);
    if (!rules.before(13400))
        return;
    pursueBands(player);
    if (!rules.before(13300))
        return;
    repairHeroLists();
    if (!rules.before(11800))
        return;
    // The scripts without a number follow by name.
    if (!rules.before(10000))
        return;
    doorsFor(player);
    rules.finish();
}

} // namespace Era
