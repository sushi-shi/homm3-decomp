#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "herospec.h"
#include "town.h"
#include "artifact.h"
#include "creaturetype.h"
#include "mapcell.h"
#include "text.h"
#include "kb.h"
#include "winmgr.h"
#include "misc.h"
#include "era.h"
#include "era_dialog.h"
#include "era_creatures.h"
#include "era_landmarks.h"
#include "era_calendar.h"
#include "era_ranks.h"
#include "era_changes.h"
#include "era_skills.h"
#include "army.h"
#include "era_neutral.h"
#include "era_window.h"
#include "era_mithril.h"
#include "bridge.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>
#include <string>
#include <vector>

namespace Era {

extern TCreatureTypeTraits (&creatureTable)[kNumCreatureAndSiegeWeaponTypes];
static const unsigned powers[] = {
    creatureFlyingArmy, creatureHasExtendedAttack, creatureUndead, creatureAlive,
    creatureNoMorale, creatureTwoAttacks, creatureMultiHeaded, creatureFreeAttack,
    creatureImmuneToMindSpells, creatureImmuneToFireSpells, creatureNoMeleePenalty
};

struct Enhancement {
    int unit;
    int healthGain;
    TCreatureTypeTraits base;
    std::string singular, plural, description;
};
static Enhancement s_changes[kNumCreatureAndSiegeWeaponTypes];
static int s_count;

// Only persistent increases go into the save. They are added after
// adventure growth is restored and before temporary weekly bonuses.
enum SpeciesField {
    Visits, Step, Attack=Step+5, Defense, Damage, Health, Speed, Growth,
    Shots, Charges, Value, Powers, Title, Stride
};
enum { Gains = Powers-Attack, Lessons = 11 };

void resetSpecies()
{
    while (s_count > 0) {
        const Enhancement& change = s_changes[--s_count];
        // A Wyvern Monarch can mature after the first lesson. Leave all
        // dated health and gold changes for resetCharter to remove once.
        TCreatureTypeTraits& live = creatureTable[change.unit];
        const int health = live.hitPoints - change.healthGain;
        const int gold = live.cost[GOLD];
        live = change.base;
        live.hitPoints = health;
        live.cost[GOLD] = gold;
    }
}

static Enhancement* original(int id)
{
    for (int i = 0; i < s_count; ++i)
        if (s_changes[i].unit == id)
            return s_changes+i;
    if (s_count >= kNumCreatureAndSiegeWeaponTypes)
        return NULL;
    Enhancement& base = s_changes[s_count++];
    base.unit = id;
    base.healthGain = 0;
    liftWeek(true);
    base.base = creatureTable[id];
    liftWeek(false);
    return &base;
}

static void increase(int& value, int gain)
{
    if (gain > 0)
        value = value <= INT_MAX - gain ? value + gain : INT_MAX;
}

static void add(Enhancement& change, const int* gains)
{
    TCreatureTypeTraits& t = creatureTable[change.unit];
    increase(t.attackSkill, gains[0]);
    increase(t.defenseSkill, gains[1]);
    increase(t.damageLowBound, gains[2]);
    increase(t.damageHighBound, gains[2]);
    const int health = t.hitPoints;
    increase(t.hitPoints, gains[3]);
    change.healthGain += t.hitPoints - health;
    increase(t.speed, gains[4]);
    increase(t.growthRate, gains[5]);
    increase(t.numShots, gains[6]);
    increase(t.m_numSpells, gains[7]);
    increase(t.AI_value, gains[8]);
}

// The abilities in the order in which they were bought.
static int lessons(int id, int* list)
{
    int count = 0;
    int left = read(SpeciesProgress,id*Stride+Powers);
    for (int i = 0; i < Lessons; ++i) {
        int one = read(SpeciesLessons,id*Lessons+i);
        if (one > 0 && one <= Lessons && (left & (1<<(one-1)))) {
            list[count++] = one;
            left &= ~(1<<(one-1));
        }
    }
    // Games saved before the order was kept.
    for (int j = 1; j <= Lessons; ++j)
        if (left & (1<<(j-1)))
            list[count++] = j;
    return count;
}

// The script receives only the flags the species system can change.
// In particular, changing the width of an occupied combat hex is impossible.
static bool applyLessons(TCreatureTypeTraits& traits, SpeciesTitle& e, SpeciesTitleResult& r)
{
    e.shooter = (traits.attributes & creatureShootingArmy) != 0;
    int i;
    for (i=0; i<Lessons; ++i)
        e.traits[i] = (traits.attributes & powers[i]) != 0;
    if (!emit(e,r))
        return false;
    unsigned flags = traits.attributes;
    for (i=0; i<Lessons; ++i) {
        if (r.changes[i]>0)
            flags |= powers[i];
        else if (r.changes[i]<0)
            flags &= ~powers[i];
    }
    if ((flags & creatureAlive) && (flags & creatureUndead))
        return false;
    traits.attributes = flags;
    return true;
}

static void restoreLessons(Enhancement& change)
{
    TCreatureTypeTraits& t = creatureTable[change.unit];
    const TCreatureTypeTraits& b = change.base;
    SpeciesTitle e = {read(SpeciesProgress,change.unit*Stride+Title)};
    e.described = b.special_ability && *b.special_ability;
    e.unit = change.unit;
    lessons(change.unit,e.gained);
    SpeciesTitleResult label = {{0}};
    if (e.id<1 || !applyLessons(t,e,label))
        return;
    if (label.prefix[0] && b.m_name && b.m_plural_name) {
        change.singular = std::string(label.prefix)+" "+b.m_name;
        change.plural = std::string(label.prefix)+" "+b.m_plural_name;
        t.m_name = change.singular.c_str();
        t.m_plural_name = change.plural.c_str();
    }
    if (label.details[0]) {
        change.description = std::string(b.special_ability ? b.special_ability : "")+label.details;
        t.special_ability = change.description.c_str();
    }
}

void loadSpecies()
{
    if (!handles(onSpeciesTitle))
        return;
    for (int id=0; id<kNumCreatureAndSiegeWeaponTypes; ++id) {
        const int key = id*Stride;
        if (!unitAvailable(id) || read(SpeciesProgress,key+Visits)<=0)
            continue;
        Enhancement* base = original(id);
        if (!base)
            continue;
        int gains[Gains], i;
        for (i=0; i<Gains; ++i)
            gains[i] = read(SpeciesProgress,key+Attack+i);
        add(*base,gains);
        restoreLessons(*base);
    }
}

void groundDevil(army& stack)
{
    if (!handles(onSpeciesTitle) || !unitAvailable(stack.armyType))
        return;
    SpeciesTitle e = {0};
    SpeciesTitleResult r = {{0}};
    e.unit = stack.armyType;
    e.battle = true;
    e.id = max(0,read(SpeciesProgress,e.unit*Stride+Title));
    lessons(e.unit,e.gained);
    applyLessons(stack.sMonInfo,e,r);
}

static void examine(Species& s, const armyGroup& group, int slot)
{
    int id = group.armies[slot];
    s.unit = -1;
    if (!unitAvailable(id) || group.numTroops[slot]<=0)
        return;
    int key = id*Stride;
    const TCreatureTypeTraits& t = creatureTable[id];
    s.unit = id;
    s.count = group.numTroops[slot];
    s.level = t.level;
    s.value = t.AI_value;
    s.growth = t.growthRate;
    s.damage = t.damageHighBound;
    s.hp = t.hitPoints;
    s.speed = t.speed;
    s.charges = t.m_numSpells;
    s.shots = t.numShots;
    s.shooter = (t.attributes & creatureShootingArmy)!=0;
    s.archer = battleRanks() && hasLine(id,'f','S');
    s.weekly = weekBonus(id);
    strncpy(s.one,t.m_name,sizeof(s.one)-1);
    strncpy(s.many,t.m_plural_name,sizeof(s.many)-1);
    s.times = read(SpeciesProgress,key+Visits);
    int flags = read(SpeciesProgress,key+Powers);
    int i;
    for (i=0; i<Lessons; ++i) {
        s.hits[i] = (t.attributes & powers[i])!=0;
        s.acquired[i] = (flags & (1<<i))!=0;
    }
    for (i=0; i<5; ++i)
        s.steps[i] = read(SpeciesProgress,key+Step+i);
}

static bool canSacrifice(const armyGroup& army, const Visit& e, int unit, int count)
{
    if (!unitAvailable(unit))
        return false;
    __int64 matching = 0;
    bool other = false;
    for (int i=0; i<7; ++i) {
        if (army.numTroops[i]<=0 || !unitAvailable(army.armies[i]))
            continue;
        if (army.armies[i]==unit && !e.troops[i].banners)
            matching += army.numTroops[i];
        else
            other = true;
    }
    return matching>=count && (other || matching>count);
}

static void sacrifice(armyGroup& army, const Visit& e, int unit, int count)
{
    for (int i=0; i<7 && count>0; ++i)
        if (army.armies[i]==unit && army.numTroops[i]>0 && !e.troops[i].banners) {
            int take = count<army.numTroops[i] ? count : army.numTroops[i];
            count -= take;
            army.numTroops[i] -= take;
            if (!army.numTroops[i])
                army.Dismiss(i);
        }
    Troops::settle(army);
}

static void enhance(int id, const SpeciesImprovement& r)
{
    Enhancement* base = original(id);
    if (!base) {
        report("No storage remains for another improved creature species.");
        return;
    }
    const int key = id*Stride;
    const int gains[Gains] = {r.attack,r.defense,r.damage,r.hp,r.speed,r.growth,r.shots,r.charges,r.value};
    int i;
    store(SpeciesProgress,key+Visits,read(SpeciesProgress,key+Visits)+1);
    store(SpeciesProgress,key+Title,r.title);
    for (i=0; i<5; ++i)
        store(SpeciesProgress,key+Step+i,r.steps[i]);
    for (i=0; i<Gains; ++i) {
        int value = read(SpeciesProgress,key+Attack+i);
        increase(value,gains[i]);
        store(SpeciesProgress,key+Attack+i,value);
    }
    add(*base,gains);
    if (r.ability) {
        int list[Lessons];
        store(SpeciesLessons,id*Lessons+lessons(id,list),r.ability);
        store(SpeciesProgress,key+Powers,read(SpeciesProgress,key+Powers)|(1<<(r.ability-1)));
    }
    restoreLessons(*base);
}

void describeSpecies(Visit& e, const hero& who)
{
    e.speciesCount = s_count;
    memset(e.species, 0, sizeof(e.species));
    for (int i = 0; i < 7; ++i)
        examine(e.species[i],who.heroArmy,i);
}

bool canImproveSpecies(const hero& who, const Visit& e, const SpeciesImprovement& gain)
{
    if (e.speciesCount < 0 || !handles(onSpeciesTitle) || unsigned(gain.slot) >= 7 ||
        s_count != e.speciesCount || !gain.title)
        return false;
    const Species& subject = e.species[gain.slot];
    const int unit = subject.unit;
    if (!unitAvailable(unit) || (s_count >= kNumCreatureAndSiegeWeaponTypes && !subject.times) ||
        subject.times != read(SpeciesProgress,unit*Stride+Visits) || subject.times == INT_MAX ||
        (gain.ability && subject.acquired[gain.ability-1]))
        return false;
    return gain.sacrifice > 0 && matchesArmy(e.troops,who.heroArmy) &&
        canSacrifice(who.heroArmy,e,unit,gain.sacrifice);
}

void improveSpecies(hero& who, const Visit& e, const SpeciesImprovement& gain)
{
    const int unit = e.species[gain.slot].unit;
    sacrifice(who.heroArmy,e,unit,gain.sacrifice);
    enhance(unit,gain);
}

} // namespace Era
