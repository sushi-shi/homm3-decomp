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
#include "era_creatures.h"
#include "era_landmarks.h"
#include "era_calendar.h"
#include "era_ranks.h"
#include "era_skills.h"
#include "bridge.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>

namespace Era {

extern TCreatureTypeTraits (&creatureTable)[kNumCreatureAndSiegeWeaponTypes];
static const unsigned powers[] = {
    creatureFlyingArmy, creatureHasExtendedAttack, creatureUndead, creatureAlive,
    creatureNoMorale, creatureTwoAttacks, creatureMultiHeaded, creatureFreeAttack,
    creatureImmuneToMindSpells, creatureImmuneToFireSpells, creatureNoMeleePenalty
};

struct Enhancement {
    int unit;
    TCreatureTypeTraits base;
    char singular[40], plural[40], description[512];
};
static Enhancement s_changes[12];
static int s_count;

// Only persistent increases go into the save. Rebuild the table after
// adventure growth is restored and before temporary weekly bonuses.
enum SpeciesField {
    Visits, Step, Attack=Step+5, Defense, Damage, Health, Speed, Growth,
    Shots, Charges, Value, Powers, Title, Stride
};

void resetSpecies()
{
    while (s_count > 0) {
        const Enhancement& change = s_changes[--s_count];
        creatureTable[change.unit] = change.base;
    }
}

static Enhancement* original(int id)
{
    for (int i = 0; i < s_count; ++i)
        if (s_changes[i].unit == id)
            return s_changes+i;
    if (s_count >= 12)
        return NULL;
    Enhancement& base = s_changes[s_count++];
    base.unit = id;
    base.base = creatureTable[id];
    return &base;
}

static int increased(int start, int key, int maximum)
{
    int delta = read(SpeciesProgress,key);
    return delta > 0 && start <= maximum - delta ? start+delta : start;
}

static void refresh(Enhancement& change)
{
    const int key = change.unit * Stride;
    TCreatureTypeTraits& t = creatureTable[change.unit];
    const TCreatureTypeTraits& b = change.base;
    t.attackSkill = increased(b.attackSkill,key+Attack,1000);
    t.defenseSkill = increased(b.defenseSkill,key+Defense,1000);
    t.damageLowBound = increased(b.damageLowBound,key+Damage,1000000);
    t.damageHighBound = increased(b.damageHighBound,key+Damage,1000000);
    t.hitPoints = increased(b.hitPoints,key+Health,1000000);
    t.speed = increased(b.speed,key+Speed,1000);
    t.growthRate = increased(b.growthRate,key+Growth,1000);
    t.numShots = increased(b.numShots,key+Shots,1000);
    t.m_numSpells = increased(b.m_numSpells,key+Charges,1000);
    t.AI_value = increased(b.AI_value,key+Value,INT_MAX);
    int flags = read(SpeciesProgress,key+Powers);
    SpeciesTitle text = {read(SpeciesProgress,key+Title)};
    for (int i = 0; i < 11; ++i) {
        text.acquired[i] = (flags & (1<<i)) != 0;
        if (text.acquired[i])
            t.attributes |= powers[i];
    }
    if (text.acquired[2]) {
        t.attributes &= ~creatureAlive;
        t.attributes |= creatureNoMorale;
    } else if (text.acquired[3]) {
        t.attributes &= ~creatureUndead;
        if (!text.acquired[4])
            t.attributes &= ~creatureNoMorale;
    }
    SpeciesTitleResult label = {{0}};
    if (text.id<1 || text.id>76 || !handles(onSpeciesTitle) || !emit(text,label))
        return;
    if (label.prefix[0] && b.m_name && b.m_plural_name &&
        strlen(label.prefix)+strlen(b.m_name)+2<=sizeof(change.singular) &&
        strlen(label.prefix)+strlen(b.m_plural_name)+2<=sizeof(change.plural)) {
        sprintf(change.singular,"%s %s",label.prefix,b.m_name);
        sprintf(change.plural,"%s %s",label.prefix,b.m_plural_name);
        t.m_name = change.singular;
        t.m_plural_name = change.plural;
    }
    const char* old = b.special_ability ? b.special_ability : "";
    if (label.details[0] && strlen(old)+strlen(label.details)+2<=sizeof(change.description)) {
        sprintf(change.description,"%s %s",old,label.details);
        t.special_ability = change.description;
    }
}

void loadSpecies()
{
    if (!handles(onEmeraldTower))
        return;
    for (int id=0; id<kNumCreatureAndSiegeWeaponTypes; ++id) {
        int count = read(SpeciesProgress,id*Stride+Visits);
        if (!unitAvailable(id) || count<=0 || count>10000)
            continue;
        Enhancement* base = original(id);
        if (base)
            refresh(*base);
    }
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
    s.damage = t.damageLowBound;
    s.hp = t.hitPoints;
    s.speed = t.speed;
    s.charges = t.m_numSpells;
    s.shots = t.numShots;
    s.attack = t.attackSkill;
    s.defense = t.defenseSkill;
    s.shooter = (t.attributes & creatureShootingArmy)!=0;
    s.weekly = weekBonus(id);
    s.times = read(SpeciesProgress,key+Visits);
    int flags = read(SpeciesProgress,key+Powers);
    int i;
    for (i=0; i<11; ++i) {
        s.hits[i] = (t.attributes & powers[i])!=0;
        s.acquired[i] = (flags & (1<<i))!=0;
    }
    for (i=0; i<5; ++i)
        s.steps[i] = read(SpeciesProgress,key+Step+i);
}

static bool enhance(hero* who, const EmeraldTower& e, const EmeraldTowerResult& r)
{
    if (r.slot<0 || r.title==0)
        return false;
    const Species& s = e.species[r.slot];
    if (s.unit<0 || s.weekly || s.times>=10000 || (s.times==0 && e.total>=12))
        return false;
    int i;
    for (i=0; i<8; ++i)
        if (r.price[i]>e.funds[i] || (r.price[i]<0 && (i!=GEMS || e.funds[i]>INT_MAX+r.price[i])))
            return false;
    armyGroup& army = who->heroArmy;
    int remaining = r.sacrifice;
    bool alive = false;
    for (i=0; i<7; ++i) {
        int count = army.numTroops[i];
        if (army.armies[i]==s.unit && count>0) {
            int take = remaining<count ? remaining : count;
            remaining -= take;
            count -= take;
        }
        if (army.armies[i]>=0 && count>0)
            alive = true;
    }
    if (remaining || !alive)
        return false;
    int key = s.unit*Stride;
    int gains[] = {r.attack,r.defense,r.damage,r.hp,r.speed,r.growth,r.shots,r.charges,r.value};
    for (i=0; i<9; ++i) {
        int have = read(SpeciesProgress,key+Attack+i);
        if (have < 0 || have > INT_MAX-gains[i])
            return false;
    }
    Enhancement* base = original(s.unit);
    if (!base)
        return false;
    for (i=0; i<7; ++i)
        gpGame->player[who->playerOwner].resources[i] -= r.price[i];
    store(Mithril,who->playerOwner,e.funds[7]-r.price[7]);
    remaining = r.sacrifice;
    for (i=0; i<7 && remaining; ++i)
        if (army.armies[i]==s.unit && army.numTroops[i]>0) {
            int take = remaining<army.numTroops[i] ? remaining : army.numTroops[i];
            remaining -= take;
            army.numTroops[i] -= take;
            if (!army.numTroops[i])
                army.Dismiss(i);
        }
    syncRanks(army);
    store(SpeciesProgress,key+Visits,s.times+1);
    store(SpeciesProgress,key+Title,r.title);
    if (r.ability)
        store(SpeciesProgress,key+Powers,read(SpeciesProgress,key+Powers)|(1<<(r.ability-1)));
    for (i=0; i<5; ++i)
        store(SpeciesProgress,key+Step+i,r.steps[i]);
    for (i=0; i<9; ++i)
        store(SpeciesProgress,key+Attack+i,read(SpeciesProgress,key+Attack+i)+gains[i]);
    refresh(*base);
    return true;
}

bool improveSpecies(hero* who, const type_point& point, bool human)
{
    if (!handles(onEmeraldTower) || !who || unsigned(who->playerOwner)>=kNumPlayers)
        return false;
    EmeraldTower e = {0};
    e.human = human;
    e.mithril = hasMithril();
    e.day = gpGame->get_current_turn();
    e.used = read(LandmarkState,tile(point)*8);
    e.choice = -1;
    e.total = s_count;
    int i;
    for (i=0; i<4; ++i)
        e.roll[i] = roll16();
    for (i=0; i<7; ++i) {
        examine(e.species[i],who->heroArmy,i);
        e.funds[i] = gpGame->player[who->playerOwner].resources[i];
    }
    e.funds[7] = read(Mithril,who->playerOwner);
    for (int step=0; step<64; ++step) {
        EmeraldTowerResult r = {0};
        r.slot = -1;
        if (!emit(e,r))
            break;
        if (r.action==1 && human) {
            const char* labels[8];
            int count=0;
            while (count<8 && r.choices[count][0]) {
                labels[count]=r.choices[count];
                ++count;
            }
            if (!count)
                break;
            e.choice=choose(r.prompt,labels,count);
            e.phase=r.phase;
        } else {
            if (r.action==2 && human && r.price[GEMS]>0 && r.price[GEMS]<=e.funds[GEMS])
                gpGame->player[who->playerOwner].resources[GEMS]-=r.price[GEMS];
            if (r.action==3) {
                if (!enhance(who,e,r))
                    return false;
                store(LandmarkState,tile(point)*8,e.day);
            }
            if (human && r.prompt[0])
                NormalDialog(r.prompt,NORMAL_DIALOG_DEFAULT,-1,-1,-1,0,-1,0,-1,0,-1,0);
            return r.action==3;
        }
    }
    return false;
}
} // namespace Era
