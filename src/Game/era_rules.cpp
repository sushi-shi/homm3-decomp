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
#include "era_enhancement.h"
#include "era_career.h"
#include "era_human_ai.h"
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
#include "bridge.h"

#include <limits.h>
#include <string.h>

// The game loads the English names and statistics into these tables once.
// Restore the loaded rows before opening another scenario in this process.
extern THeroSpecificAbility g_heroSpecificAbilitiesImp[kNumHeroes];
extern TSSkillTraits aSecSkillTable[kNumSecSkills];

namespace Era {
static bool s_flyBack[kNumCreatureAndSiegeWeaponTypes];
extern TCreatureTypeTraits (&creatureTable)[kNumCreatureAndSiegeWeaponTypes];
extern TArtifactTraits (&artifactTable)[kNumArtifactTypes];
void itemEffects(int id, const ArtifactResult& effects);
void configureRecipes();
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

void restoreTraits()
{
    skillFactors(false);
    resetMachines();
    resetPerks();
    memset(s_flyBack, 0, sizeof(s_flyBack));
    resetRecipes();
    resetGear();
    while (g_textChanges) {
        TextChange* entry = g_textChanges;
        *entry->target = entry->original;
        g_textChanges = entry->previous;
        delete[] entry->replacement;
        delete entry;
    }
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

static void description(const char*& target, int kind, int id, int rank = 0,
                        int ability = -1, int subject = -1)
{
    Description e = { kind, id, rank, ability, subject, handles(onScholar),
                      gpGame ? gpGame->sSetup.difficulty : 0 };
    DescriptionResult r = {0};
    const char* source = target ? target : "";
    if (strlen(source) >= sizeof(r.text))
        return;
    strcpy(r.text, source);
    if (!emit(e, r) || !strcmp(source, r.text))
        return;
    // The existing labels have fixed-width callers.
    if (strlen(r.text) > ((kind >= 5 && kind <= 7) || (kind == 2 && rank == 0) ? 39u : 511u))
        return;
    replaceText(target, r.text);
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

static void configureCreature(int id)
{
    TCreatureTypeTraits& t = creatureTable[id];
    Creature e = { id, t.level, unitAvailable(eCreatureDiamondDragon) };
    e.policy = factionPolicy();
    int peer = id == eCreatureFireMessenger ? eCreatureGriffin :
               id == eCreatureAirMessenger ? eCreatureRoyalGriffin :
               id == eCreatureRustDragon ? eCreatureBlackDragon : id;
    const TCreatureTypeTraits& source = g_originalCreatures[peer];
    e.peerFight = source.baseFightValue;
    e.peerValue = source.AI_value;
    e.peerGrowth = source.growthRate;
    e.peerHorde = source.horde_growth_rate;
    CreatureResult r = { t.townType, t.growthRate, t.baseFightValue, t.AI_value,
        (t.attributes & creatureAlive) != 0, (t.attributes & creatureNoMorale) == 0,
        t.hitPoints, t.speed, t.attackSkill, t.defenseSkill, t.damageLowBound,
        t.damageHighBound, t.numShots, t.m_numSpells };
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
    for (int i = 0; i < NUM_RESOURCES; ++i)
        r.cost[i] = t.cost[i];
    if (!emit(e, r) || r.maxDamage < r.minDamage || (!r.hitPoints && t.hitPoints > 0))
        return;
    for (i = 0; i < NUM_RESOURCES; ++i)
        t.cost[i] = r.cost[i];
    t.townType = TTownType(r.town);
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

void configureTraits()
{
    skillFactors(true);
    configurePerks();
    int i;
    if (handles(onMachineRules) || handles(onCreature) || handles(onVaryGrowth) || handles(onWeeklyGear)) {
        g_originalCreatures = new TCreatureTypeTraits[kNumCreatureAndSiegeWeaponTypes];
        memcpy(g_originalCreatures, creatureTable, sizeof(creatureTable));
        for (i = 0; i < kNumCreatureAndSiegeWeaponTypes; ++i)
            if (unitAvailable(i) || (i == eCreatureFirstAidTent && handles(onWarfare)) ||
                ((handles(onMachineRules) || advancedClasses()) && i>=eCreatureCatapult && i<=eCreatureAmmoCart))
                configureCreature(i);
        configureMachines();
    }
    if (handles(onArtifact) || handles(onCombination) || handles(onGearRoll) || handles(onMapOptions)) {
        g_originalArtifacts = new TArtifactTraits[kNumArtifactTypes];
        memcpy(g_originalArtifacts, artifactTable, sizeof(artifactTable));
        for (i = 0; i < kNumArtifactTypes; ++i) {
            TArtifactTraits& t = artifactTable[i];
            int rarity = 0;
            while (rarity < 5 && (1 << rarity) != t.m_class)
                ++rarity;
            Artifact e = { i };
            ArtifactResult r = { t.m_cost, rarity, t.m_disabled, -1 };
            if (emit(e, r)) {
                t.m_cost = r.cost;
                if (r.rarity < 5)
                    t.m_class = 1 << r.rarity;
                t.m_disabled = r.disabled != 0;
                itemEffects(i, r);
            }
        }
    }
    configureRecipes();
    applyArtifactRules();
    if (!handles(onDescription))
        return;
    for (i = 0; i < kNumCreatureAndSiegeWeaponTypes; ++i)
        if (unitAvailable(i) || ((handles(onMachineRules) || advancedClasses()) && i>=eCreatureCatapult && i<=eCreatureAmmoCart)) {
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
    }
    for (i = 0; i < kNumTownTypes; ++i)
        for (int slot = 0; slot < 11; ++slot)
            description(gBuildingInfoSpecial[i][slot], 8, i, 0, 0, SPECIAL_BUILDING_ID + slot);
    for (i = 0; i < kNumHeroes; ++i) {
        THeroSpecificAbility& a = g_heroSpecificAbilitiesImp[i];
        description(a.m_longText, 3, i, 0, a.m_type, a.m_subject);
    }
}

int hillFort(int type)
{
    if (!unitAvailable(type))
        return eCreatureNone;
    int original = UpgradedCreatureType(TCreatureType(type));
    HillFort e = { type };
    e.policy = factionPolicy();
    HillFortResult r = { original };
    if (!emit(e, r) || !unitAvailable(r.upgrade) || r.upgrade == type)
        return original;
    return r.upgrade;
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
    if (!owner || !handles(onFirstAid))
        return;
    FirstAid e = { owner->SSLevel[eSecSkillFirstAid], firstAidSpecialist(owner), count };
    FirstAidResult r = { low, high };
    if (emit(e, r) && r.minHeal <= r.maxHeal) {
        low = r.minHeal;
        high = r.maxHeal;
    }
}

bool specialty(int level, int type, TCreatureTypeTraits& t)
{
    CreatureSpecialty e = { level, type, (t.attributes & creatureSiegeWeapon) != 0 };
    if (unsigned(type)<kNumCreatureAndSiegeWeaponTypes) {
        const TCreatureTypeTraits& original=akCreatureTypeTraits[type];
        e.tier=original.level;
        e.attack=original.attackSkill;
        e.defense=original.defenseSkill;
        e.health=t.hitPoints;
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

bool meleeAction(army* stack, std::string& message)
{
    if (!handles(onMeleeAction))
        return false;
    TCreatureTypeTraits& t = stack->sMonInfo;
    MeleeAction e = { stack->armyType, stack->numTroops };
    MeleeActionResult r = { t.attackSkill, t.defenseSkill, "", 0 };
    if (!emit(e, r))
        return false;
    t.attackSkill = r.attack;
    t.defenseSkill = r.defense;
    message = r.notice;
    std::string::size_type index = message.find("@mon@");
    if (index != std::string::npos)
        message.replace(index, 5, stack->GetName());
    return r.frenzy != 0;
}

void endTurn()
{
    if (giCurPlayer < 0 || giCurPlayer >= kNumPlayers)
        return;
    aiTurn(giCurPlayer,true);
    finishTraining(giCurPlayer);
    studyMovement(giCurPlayer);
    autoSummon(giCurPlayer);
    snapshotStock(giCurPlayer);
    travelShroud(giCurPlayer);
    if (!handles(onEndTurn))
        return;
    EndTurn e = { giCurPlayer };
    EndTurnResult r = { -1 };
    int i;
    for (i = 0; i < kNumPlayers; ++i) {
        e.players[i].alive = !gpGame->playerDead[i];
        e.players[i].human = gpGame->IsHuman(i);
        e.players[i].team = gpGame->GetTeam(i);
    }
    if (!emit(e, r) || r.sendResourcesTo < 0 || r.sendResourcesTo == giCurPlayer)
        return;
    const Ally& src = e.players[giCurPlayer];
    const Ally& dst = e.players[r.sendResourcesTo];
    if (!src.alive || src.human || !dst.alive || dst.human || src.team < 0 || dst.team != src.team)
        return;
    playerData& giver = gpGame->player[giCurPlayer];
    playerData& receiver = gpGame->player[r.sendResourcesTo];
    for (i = 0; i < NUM_RESOURCES; ++i)
        if (giver.resources[i] < 0 || receiver.resources[i] > LONG_MAX - giver.resources[i])
            return;
    for (i = 0; i < NUM_RESOURCES; ++i) {
        receiver.resources[i] += giver.resources[i];
        giver.resources[i] = 0;
    }
}

} // namespace Era
