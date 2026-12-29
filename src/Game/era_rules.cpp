#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "artifact.h"
#include "sskilltraits.h"
#include "herospec.h"
#include "town.h"
#include "text.h"
#include "army.h"
#include "era.h"
#include "era_emissary.h"
#include "era_enhancement.h"
#include "era_career.h"
#include "era_human_ai.h"
#include "era_festival.h"
#include "era_repairs.h"
#include "era_conversion.h"
#include "era_options.h"
#include "era_field.h"
#include "era_machines.h"
#include "era_instinct.h"
#include "era_balance.h"
#include "era_gear.h"
#include "era_magic.h"
#include "era_skills.h"
#include "era_creatures.h"
#include "era_rule_orders.h"
#include "era_beasts.h"
#include "era_dwellings.h"
#include "era_calendar.h"
#include "era_charter.h"
#include "era_demolition.h"
#include "era_difficulty.h"
#include "era_factions.h"
#include "era_freelancers.h"
#include "era_inventory.h"
#include "era_mithril.h"
#include "era_mixed.h"
#include "era_party.h"
#include "era_fate.h"
#include "era_training.h"
#include "bridge.h"
#include "era_turn_order.h"
#include "state.h"

#include <limits.h>
#include <stdio.h>
#include <string.h>
#include <vector>

// The game loads the English names and statistics into these tables once.
// Restore the loaded rows before opening another scenario in this process.
extern THeroSpecificAbility g_heroSpecificAbilitiesImp[kNumHeroes];
extern TSSkillTraits aSecSkillTable[kNumSecSkills];

namespace Era {
static bool s_flyBack[kNumCreatureAndSiegeWeaponTypes];
static CreatureCombat s_combatTraits[kNumCreatureAndSiegeWeaponTypes];

const CreatureCombat& combatTraits(int id)
{
    static const CreatureCombat original = {0};
    return unsigned(id) < kNumCreatureAndSiegeWeaponTypes ? s_combatTraits[id] : original;
}

extern TArtifactTraits (&artifactTable)[kNumArtifactTypes];
void itemEffects(int id, const ArtifactResult& effects);
void configureRecipes();
void resetRecipes();
static TCreatureTypeTraits* g_originalCreatures;
static TArtifactTraits* g_originalArtifacts;
static unsigned char s_lateClass[kNumArtifactTypes];
static const char* s_lateName[kNumArtifactTypes];

struct TextChange {
    const char** target;
    const char* original;
    char* replacement;
    TextChange* previous;
};
static TextChange* g_textChanges;

// By now the game has filled the Seer texts and assigned the monster loot.
// Later visits see the new labels, but the requests keep their original wording.
void lateClasses()
{
    for (int i = 0; i < kNumArtifactTypes; ++i) {
        if (s_lateClass[i])
            artifactTable[i].m_class = s_lateClass[i];
        if (s_lateName[i])
            artifactTable[i].m_name = s_lateName[i];
    }
}

void restoreTraits()
{
    resetMachines();
    resetPerks();
    memset(s_flyBack, 0, sizeof(s_flyBack));
    memset(s_combatTraits, 0, sizeof(s_combatTraits));
    resetRecipes();
    resetGear();
    while (g_textChanges) {
        TextChange* entry = g_textChanges;
        *entry->target = entry->original;
        g_textChanges = entry->previous;
        delete[] entry->replacement;
        delete entry;
    }
    memset(s_lateClass, 0, sizeof(s_lateClass));
    memset(s_lateName, 0, sizeof(s_lateName));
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

// The name of a skill before the scripts change any.
const char* plainSkillName(int id)
{
    const char* name = aSecSkillTable[id].m_name;
    for (const TextChange* i = g_textChanges; i; i = i->previous)
        if (i->target == &aSecSkillTable[id].m_name)
            name = i->original;
    return name ? name : "";
}

// The higher ranks share the base skill name. Their descriptions belong
// to the same scenario as the ordinary ranks, never to the last hero viewed.
static const char* s_masterSkills[kNumSecSkills][2];

static const char* skillDescription(int skill, int rank)
{
    if (unsigned(skill) >= kNumSecSkills || rank < 1 || rank > 5)
        return "";
    if (rank > kNumMasteries && s_masterSkills[skill][rank-4])
        return s_masterSkills[skill][rank-4];
    return aSecSkillTable[skill].m_levelDescriptions[min(rank,3)-1];
}

const char* skillText(const hero* who, int skill)
{
    return skillDescription(skill,skillRank(who,skill));
}

const char* offerText(int offer)
{
    return skillDescription(offeredSkill(offer),offeredRank(offer));
}

static void replaceText(const char*& target, const char* text, const char** deferred = NULL)
{
    TextChange* entry = new TextChange;
    entry->target = &target;
    entry->original = target;
    entry->replacement = new char[strlen(text) + 1];
    strcpy(entry->replacement, text);
    entry->previous = g_textChanges;
    g_textChanges = entry;
    if (deferred)
        *deferred = entry->replacement;
    else
        target = entry->replacement;
}

static void description(const char*& target, int kind, int id, int rank = 0,
                        int ability = -1, int subject = -1)
{
    Description e = { kind, id, rank, ability, subject, gpGame ? gpGame->sSetup.difficulty : 0 };
    if ((kind == 2 || kind == 9) && rank >= 1 && rank <= 5) {
        const char* name = rankName(rank);
        if (name)
            strncpy(e.rankName, name, sizeof(e.rankName)-1);
    }
    DescriptionResult r = { {0}, 0 };
    const char* source = target ? target : "";
    if (strlen(source) >= sizeof(r.text))
        return;
    strcpy(r.text, source);
    if (!emit(e, r) || !strcmp(source, r.text))
        return;
    // The existing labels have fixed-width callers. Names and descriptions of
    // artifacts go only into gText, dialogs and the texts of the events.
    const unsigned limit = kind == 1 ? 639 : kind == 7 ? 63 :
        kind == 5 || kind == 6 || (kind == 2 && rank == 0) ? 39 : 511;
    if (strlen(r.text) > limit) {
        char text[160];
        sprintf(text, "Description of kind %d, id %d, rank %d is too long (%d) and stays unchanged", kind, id, rank, strlen(r.text));
        report(text);
        return;
    }
    replaceText(target, r.text, kind == 7 && r.afterQuests ? &s_lateName[id] : NULL);
}

static bool g_converted[kNumHeroes];

void changeNavigation(int id, const char* text)
{
    THeroSpecificAbility& a = g_heroSpecificAbilitiesImp[id];
    if (a.m_type != eHeroAbilitySecondarySkill || a.m_skill != eSecSkillNavigation)
        return;
    g_converted[id] = true;
    a.m_skill = eSecSkillLogistics;
    replaceText(a.m_longText, text);
}

void restoreNavigators()
{
    for (int i = 0; i < kNumHeroes; ++i)
        if (g_converted[i]) {
            g_heroSpecificAbilitiesImp[i].m_skill = eSecSkillNavigation;
            g_converted[i] = false;
        }
}

bool fliesBack(int id)
{
    return id == eCreatureHarpy || id == eCreatureHarpyHag ||
           (unsigned(id) < kNumCreatureAndSiegeWeaponTypes && s_flyBack[id]);
}

// The Difficulty Mod loads its Mixed Neutrals settings after creature
// setup. Retain the proposed towns of unaffiliated creatures only, so an
// explicit town roster or another active mod keeps its own assignments.
static TTownType s_mixedTowns[kNumCreatureAndSiegeWeaponTypes];

void mixTowns(bool move)
{
    if (!handles(onMixSeed))
        return;
    for (int i=0; i<kNumCreatureAndSiegeWeaponTypes; ++i)
        if (s_mixedTowns[i] != eTownNeutral)
            creatureTable[i].townType = move ? s_mixedTowns[i] : eTownNeutral;
}

static void configureCreature(int id)
{
    TCreatureTypeTraits& t = creatureTable[id];
    Creature e = { id, t.level, unitAvailable(eCreatureDiamondDragon) };
    e.policy = factionPolicy();
    // Reference prices and growth must be independent of visit order.
    for (int other = 0; other < kNumCreatureAndSiegeWeaponTypes; ++other) {
        const TCreatureTypeTraits& source = g_originalCreatures[other];
        CreatureBase& original = e.original[other];
        original.fight = source.baseFightValue;
        original.value = source.AI_value;
        original.growth = source.growthRate;
        original.horde = source.horde_growth_rate;
    }
    CreatureResult r = { t.townType, t.growthRate, t.baseFightValue, t.AI_value,
        (t.attributes & creatureAlive) != 0, (t.attributes & creatureNoMorale) == 0,
        t.hitPoints, t.speed, t.attackSkill, t.defenseSkill, t.damageLowBound,
        t.damageHighBound, t.numShots, t.m_numSpells };
    r.mixTown = eTownNeutral;
    r.undead = (t.attributes & creatureUndead) != 0;
    r.dragon = (t.attributes & creatureDragon) != 0;
    r.king = (t.attributes & creatureKing1) != 0;
    r.tier = t.level;
    r.horde = t.horde_growth_rate;
    r.low = t.wanderingLow;
    r.high = t.wanderingHigh;
    r.flying = (t.attributes & creatureFlyingArmy) != 0;
    r.mindImmune = (t.attributes & creatureImmuneToMindSpells) != 0;
    r.breath = (t.attributes & creatureHasExtendedAttack) != 0;
    r.shooter = (t.attributes & creatureShootingArmy) != 0;
    r.noMeleePenalty = (t.attributes & creatureNoMeleePenalty) != 0;
    r.wide = (t.attributes & creatureDoubleWide) != 0;
    r.fireImmune = (t.attributes & creatureImmuneToFireSpells) != 0;
    r.twice = (t.attributes & creatureTwoAttacks) != 0;
    r.freeAttack = (t.attributes & creatureFreeAttack) != 0;
    r.around = (t.attributes & creatureMultiHeaded) != 0;
    int i;
    for (i = 0; i < NUM_RESOURCES; ++i)
        r.cost[i] = t.cost[i];
    if (!emit(e, r) || r.maxDamage < r.minDamage || (!r.hitPoints && t.hitPoints > 0))
        return;
    // The creature-cast command supplies one live army and one hex.
    // Teleport and Sacrifice need an additional selection.
    CombatCaster& caster = r.combat.caster;
    if (caster.spell && (caster.spell < eSpellFirstCombatSpell || caster.spell >= kNumSpells ||
        caster.spell == eSpellTeleport || caster.spell == eSpellSacrifice ||
        !SpellTargetsASingleArmy(caster.spell, caster.rank)))
        caster.spell = 0;
    s_combatTraits[id] = r.combat;
    // The keep supplies its own tower stats. It still uses the combat
    // settings of its creature type when the stack enters the battle.
    if (id == eCreatureArrowTower)
        return;
    for (i = 0; i < NUM_RESOURCES; ++i)
        t.cost[i] = r.cost[i];
    t.townType = TTownType(r.town);
    if (t.townType == eTownNeutral && r.mixTown >= 0)
        t.townType = s_mixedTowns[id] = TTownType(r.mixTown);
    if (r.undead) t.attributes |= creatureUndead;
    else t.attributes &= ~creatureUndead;
    if (r.dragon) t.attributes |= creatureDragon;
    else t.attributes &= ~creatureDragon;
    if (r.king) t.attributes |= creatureKing1;
    else t.attributes &= ~creatureKing1;
    t.level = r.tier;
    t.horde_growth_rate = short(r.horde);
    t.wanderingLow = r.low;
    t.wanderingHigh = r.high;
    if (r.flying) t.attributes |= creatureFlyingArmy;
    else t.attributes &= ~creatureFlyingArmy;
    if (r.mindImmune) t.attributes |= creatureImmuneToMindSpells;
    else t.attributes &= ~creatureImmuneToMindSpells;
    if (r.breath) t.attributes |= creatureHasExtendedAttack;
    else t.attributes &= ~creatureHasExtendedAttack;
    if (r.shooter) t.attributes |= creatureShootingArmy;
    else t.attributes &= ~creatureShootingArmy;
    if (r.noMeleePenalty) t.attributes |= creatureNoMeleePenalty;
    else t.attributes &= ~creatureNoMeleePenalty;
    if (r.wide) t.attributes |= creatureDoubleWide;
    else t.attributes &= ~creatureDoubleWide;
    if (r.fireImmune) t.attributes |= creatureImmuneToFireSpells;
    else t.attributes &= ~creatureImmuneToFireSpells;
    if (r.twice) t.attributes |= creatureTwoAttacks;
    else t.attributes &= ~creatureTwoAttacks;
    if (r.freeAttack) t.attributes |= creatureFreeAttack;
    else t.attributes &= ~creatureFreeAttack;
    if (r.around) t.attributes |= creatureMultiHeaded;
    else t.attributes &= ~creatureMultiHeaded;
    s_flyBack[id] = r.returnAfterAttack != 0;
    t.growthRate = r.growth;
    t.baseFightValue = r.fight;
    t.AI_value = r.value;
    if (r.alive) t.attributes |= creatureAlive;
    else t.attributes &= ~creatureAlive;
    if (r.morale) t.attributes &= ~creatureNoMorale;
    else t.attributes |= creatureNoMorale;
    t.hitPoints = r.hitPoints;
    t.speed = r.speed;
    t.attackSkill = r.attack;
    t.defenseSkill = r.defense;
    t.damageLowBound = r.minDamage;
    t.damageHighBound = r.maxDamage;
    t.numShots = r.shots;
    t.m_numSpells = r.casts;
}

bool creatureDefaults(CreatureDefaultsResult& defaults, bool generating, bool ranks)
{
    const CreatureDefaults input = { generating, ranks };
    for (int id = 0; id < kNumCreatureTypes; ++id) {
        const TCreatureTypeTraits& unit = creatureTable[id];
        defaults.tiers[id] = unit.level;
        defaults.shots[id] = unit.numShots;
        defaults.shooters[id] = (unit.attributes & creatureShootingArmy) != 0;
    }
    return generating ? queryMenu(input, defaults) : emit(input, defaults);
}

void configureTraits(bool persistentRanks)
{
    configurePerks();
    int i;
    for (i=0; i<kNumCreatureAndSiegeWeaponTypes; ++i)
        s_mixedTowns[i] = eTownNeutral;
    const MixRules defaults = {0};
    setMixRules(defaults);
    g_originalCreatures = new TCreatureTypeTraits[kNumCreatureAndSiegeWeaponTypes];
    memcpy(g_originalCreatures, creatureTable, sizeof(creatureTable));
    CreatureDefaultsResult roster = {{0}};
    if (creatureDefaults(roster, false, persistentRanks))
        for (i = 0; i < kNumCreatureTypes; ++i) {
            TCreatureTypeTraits& unit = creatureTable[i];
            unit.level = roster.tiers[i];
            unit.numShots = roster.shots[i];
            if (roster.shooters[i])
                unit.attributes |= creatureShootingArmy;
            else
                unit.attributes &= ~creatureShootingArmy;
        }
    if (handles(onMachineRules) || handles(onCreature) || handles(onVaryGrowth) || speciesTraining()) {
        for (i = 0; i < kNumCreatureAndSiegeWeaponTypes; ++i)
            if (unitAvailable(i) || (i>=eCreatureCatapult && i<=eCreatureArrowTower))
                configureCreature(i);
        configureMachines();
    }
    if (handles(onArtifact) || handles(onCombination) || handles(onGearRoll) || handles(onMapOptions) ||
        handles(onBattleExperience)) {
        g_originalArtifacts = new TArtifactTraits[kNumArtifactTypes];
        memcpy(g_originalArtifacts, artifactTable, sizeof(artifactTable));
        for (i = 0; i < kNumArtifactTypes; ++i) {
            TArtifactTraits& t = artifactTable[i];
            int rarity = 0;
            while (rarity < 5 && (1 << rarity) != t.m_class)
                ++rarity;
            Artifact e = { i };
            ArtifactResult r = { t.m_cost, rarity, false, t.m_disabled, -1 };
            if (emit(e, r)) {
                t.m_cost = r.cost;
                if (r.rarity < 5 && r.late)
                    s_lateClass[i] = (unsigned char)(1 << r.rarity);
                else if (r.rarity < 5)
                    t.m_class = 1 << r.rarity;
                t.m_disabled = r.disabled != 0;
                if (r.slot && t.m_name && t.m_name[0])
                    t.m_allowableSlotMask = r.slot;
                itemEffects(i, r);
            }
        }
    }
    configureRecipes();
    applyArtifactRules();
    if (!handles(onDescription))
        return;
    for (i = 0; i < kNumCreatureAndSiegeWeaponTypes; ++i)
        if (unitAvailable(i) || (i>=eCreatureCatapult && i<=eCreatureAmmoCart)) {
            description(creatureTable[i].special_ability, 0, i);
            description(creatureTable[i].m_name, 5, i);
            description(creatureTable[i].m_plural_name, 6, i);
        }
    for (i = 0; i < kNumArtifactTypes; ++i) {
        description(artifactTable[i].m_description, 1, i);
        description(artifactTable[i].m_name, 7, i);
    }
    for (i = 0; i < kNumSecSkills; ++i) {
        description(aSecSkillTable[i].m_name, 2, i);
        for (int j = 0; j < kNumMasteries; ++j)
            description(aSecSkillTable[i].m_levelDescriptions[j], 2, i, j + 1);
        // Extra ranks have separate captions from the three stock rows.
        for (int rank = 4; rank <= 5; ++rank)
            description(s_masterSkills[i][rank-4], 9, i, rank);
    }
    for (i = 0; i < kNumTownTypes; ++i)
        for (int slot = 0; slot < 11; ++slot)
            description(gBuildingInfoSpecial[i][slot], 8, i, 0, 0, SPECIAL_BUILDING_ID + slot);
    for (i = 0; i < kNumHeroes; ++i) {
        THeroSpecificAbility& a = g_heroSpecificAbilitiesImp[i];
        description(a.m_longText, 3, i, 0, a.m_type, a.m_subject);
    }
}

// Again after a change of the options, from the text as it stands.
void describeArtifact(int id)
{
    if (handles(onDescription))
        description(artifactTable[id].m_description, 1, id);
}

static int upgradeAt(int type, int original, bool elsewhere, bool mapSetup = false)
{
    if (!unitAvailable(type) || read(LostUpgrade, type))
        return eCreatureNone;
    HillFort e = { type };
    e.policy = factionPolicy();
    e.elsewhere = elsewhere;
    e.mapSetup = mapSetup;
    HillFortResult r = { original };
    if (!emit(e, r) || !unitAvailable(r.upgrade) || r.upgrade == type)
        return original;
    return r.upgrade;
}

// GetUpgradedMonster (9999 era - stdlib.erm:3042) calls FOH_UpgradeTo
// directly. For a disabled upgrade, game bug fixes extended.dll keeps
// -2 through the ordinary fallback test (0x74ED27) and changes it to
// -1 on return (0x74ED5C). The raw MA:U query still reads -2.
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
    return handles(onHillFort) ? upgradeAt(type, original, true) : original;
}

int upgradeEntry(int type)
{
    return unitAvailable(type) && read(LostUpgrade, type) ? -2 : upgradeAt(type, -1, true);
}

bool upgradable(int type, bool original)
{
    if (!handles(onHillFort))
        return original;
    if (!unitAvailable(type) || read(LostUpgrade, type))
        return false;
    return original || upgradeAt(type, eCreatureNone, true) >= 0;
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
    bool seen[kNumCreatureAndSiegeWeaponTypes] = {false};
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
    if (!handles(onHillFort) || !unitAvailable(type))
        return false;
    HillFort e = {type};
    e.policy = factionPolicy();
    HillFortResult r = {-1};
    return emit(e,r) && r.free;
}

static bool firstAidSpecialist(const hero* owner)
{
    if (owner->id < 0 || owner->id >= kNumHeroes)
        return false;
    const THeroSpecificAbility& a = akHeroSpecificAbilities[owner->id];
    return a.m_type == eHeroAbilitySecondarySkill && a.m_skill == eSecSkillFirstAid;
}

int hitPointBonus(const hero* owner, int type, int original)
{
    if (!handles(onHealth) || type < 0 || type >= kNumCreatureAndSiegeWeaponTypes)
        return original;
    const TCreatureTypeTraits& t = akCreatureTypeTraits[type];
    Health e = { (t.attributes & creatureAlive) != 0, t.hitPoints, owner->SSLevel[eSecSkillFirstAid],
        firstAidSpecialist(owner), owner->IsWieldingArtifact(eArtifactRingOfVitality),
        owner->IsWieldingArtifact(eArtifactRingOfLife), owner->IsWieldingArtifact(eArtifactVialOfLifeblood),
        owner->IsWieldingArtifact(eArtifactElixirOfLife) };
    int percent = (e.living && e.elixir) ? 25 : 0;
    HealthResult r = { original - t.hitPoints * percent / 100, percent, 0 };
    if (!emit(e, r))
        return original;
    return r.extra + r.medicine + (t.hitPoints + r.medicine) * r.percent / 100;
}

void tentHealing(const hero* owner, int count, int& low, int& high)
{
    if (!handles(onFirstAid))
        return;
    FirstAid e = { owner ? owner->SSLevel[eSecSkillFirstAid] : 0,
                   owner && firstAidSpecialist(owner), count, owner != NULL };
    FirstAidResult r = { low, high };
    if (emit(e, r) && r.minHeal <= r.maxHeal) {
        low = r.minHeal;
        high = r.maxHeal;
    }
}

// The stack can be an upgrade of the specialty's subject. Expose both
// sets of base stats so the rule can choose how to scale the bonus.
bool specialty(int level, int subject, int type, TCreatureTypeTraits& t)
{
    if (unsigned(type) >= kNumCreatureAndSiegeWeaponTypes)
        return false;
    CreatureSpecialty e = { level, type, (t.attributes & creatureSiegeWeapon) != 0 };
    const TCreatureTypeTraits& original = akCreatureTypeTraits[type];
    e.tier = original.level;
    e.attack = original.attackSkill;
    e.defense = original.defenseSkill;
    e.health = t.hitPoints;
    e.subject = -1;
    if (unsigned(subject) < kNumCreatureAndSiegeWeaponTypes) {
        const TCreatureTypeTraits& base = akCreatureTypeTraits[subject];
        e.subject = subject;
        e.subjectTier = base.level;
        e.subjectAttack = base.attackSkill;
        e.subjectDefense = base.defenseSkill;
    }
    CreatureSpecialtyResult r = {0};
    if (!emit(e, r) || !r.replace)
        return false;
    t.attackSkill += r.attack;
    t.defenseSkill += r.defense;
    t.speed += r.speed;
    t.damageLowBound += r.damage;
    t.damageHighBound += r.damage;
    if (r.health)
        t.hitPoints=r.health>0 && t.hitPoints>INT_MAX-r.health ? INT_MAX : max(1,int(t.hitPoints)+r.health);
    return true;
}

float necromancy(int rank, float base)
{
    Necromancy e = { rank };
    NecromancyResult r = { int(100 * base + 0.5f) };
    if (emit(e, r))
        return r.percent / 100.0f;
    return base;
}

int siegeDamage(const hero* defender, int damage, bool moat)
{
    if (!defender || !handles(onFortificationDamage))
        return damage;
    FortificationDamage e = { moat, defender->SSLevel[eSecSkillSiegeBallistics] };
    FortificationDamageResult r = { damage };
    emit(e, r);
    return r.damage;
}

void endTurn()
{
    if (giCurPlayer < 0 || giCurPlayer >= kNumPlayers)
        return;
    Rules::turn(giCurPlayer, false);
    Occasion rules(onTurnEnded, giCurPlayer);
    TurnOrder end(TurnPhaseEnd, giCurPlayer, false, -1, &rules);
    if (!end.before(1599))
        return;
    aiTurn(giCurPlayer,true);
    if (!end.before(1500))
        return;
    machineEvening(giCurPlayer);
    if (!end.before(1400))
        return;
    automaticSpells(giCurPlayer);
    if (!end.before(1300))
        return;
    snapshotStock(giCurPlayer);
    if (!end.before(1200))
        return;
    travelShroud(giCurPlayer);
    if (!end.before(1100))
        return;
    turnClock(giCurPlayer,false);
    end.finish();
}

// CalledBeforeTurnNew and CalledBeforeTurn1New of the WoG engine: the daily rules
// of a player come right before the timed events of the map. In a hot seat game
// this person has the screen by then. It is the same for the first turn of a map.
void startTurn(int player)
{
    const bool first = opensDay();
    // The rules on TurnStarted with a priority above 10000 run in this
    // phase, the others once the interest of the morning is paid.
    Occasion rules(onTurnStarted, player, first);
    TurnOrder begin(TurnPhaseBegin, player, first, -1, &rules, 10000);
    const bool later = gpGame->get_current_turn() > 1;
    if (!begin.before(4000))
        return;
    // The engine's own rules: DaylyCastle to DaylyAIExperience.
    // CalledBeforeTurn1New (0x7053BD) first calls DaylyAIExperience(-1).
    if (first && !later) {
        repairHeroLists();
        // Confirm the starting heroes before a rule hands them experience.
        TurnOrder starting(TurnPhaseStarting, player, first);
        if (!starting.finish())
            return;
        startAI();
        rules.before(13990);
    }
    Rules::turn(player, true);
    if (!begin.before(3900))
        return;
    ruinMorning(player);
    if (!begin.before(3800))
        return;
    beastMorning(player);
    if (!begin.before(3700))
        return;
    godsMorning(player);
    if (!begin.before(3600))
        return;
    emissaryMorning(player);
    if (!begin.before(3500))
        return;
    fatesMorning(player);
    if (!begin.before(3400))
        return;
    pursueBands(player);
    if (!begin.before(3300))
        return;
    passTraining(player);
    if (!begin.before(3200))
        return;
    // OnEveryDay, from the script with the highest number down.
    charterMorning(player);
    if (!begin.before(2600))
        return;
    revealWeek(player);
    if (!begin.before(2500))
        return;
    // Script 42 rolls for the mills and gardens in OnEveryDay. On
    // day one WoGification can replace them after the resource piles
    // were seeded. The game restocks them itself on later Mondays.
    if (first && gpGame->get_current_turn()==1)
        mithrilWeek();
    if (!begin.before(2400))
        return;
    relationsMorning(player);
    if (!begin.before(2300))
        return;
    weeklyResearch(player);
    if (!begin.before(2200))
        return;
    monsterMorning(player);
    if (!begin.before(2100))
        return;
    machineDay(player);
    if (!begin.before(1800))
        return;
    // The scripts without a number follow by name.
    turnClock(player,true);
    if (!begin.before(1600))
        return;
    if (!begin.before(1598))
        return;
    aiTurn(player, false);
    if (!begin.before(1596))
        return;
    if (!begin.before(1500))
        return;
    if (first && later) {
        // gem_fixes.erm 978 removes corrupt stacks through UN:O, which
        // records the current player in the newly opened turn's replay.
        repairMonsters();
        if (!begin.before(1400))
            return;
        festivalDay(false,false);
    }
    if (!begin.before(1100))
        return;
    if (!begin.before(1000))
        return;
    bountyTurn(player, true);
    // Behind the bars of Mithril and the interest of this morning: an ally who is
    // next is paid only for the bars that he had before.
    if (!begin.finish() || !settleTurn(first))
        return;
    TurnOrder ready(TurnPhaseReady, player, first, -1, &rules);
    if (!ready.before(2900))
        return;
    if (first)
        invaders();
    // The taverns in 764 use timerOwner, including on the first Monday.
    // Option 745 promotes monsters between the mill draws and this point.
    if (!ready.before(2700))
        return;
    tavernArmies(player);
    if (!ready.before(2500))
        return;
    tyrantNotice(player);
    if (!ready.before(2400))
        return;
    capTowns(player);
    if (!ready.before(2300))
        return;
    if (first && gpGame->day == 1)
        focusAI();
    if (!ready.before(1900))
        return;
    // Timer 97 runs after the first player's daily handlers and sees the
    // promoted monsters. Its formations persist for the remaining turns.
    if (first && !later)
        seedMixes();
    ready.finish();
}

} // namespace Era
