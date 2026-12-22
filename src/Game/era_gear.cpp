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
#include "era_gear.h"
#include "era_career.h"
#include "era_night.h"
#include "era_ranks.h"
#include "sskilltraits.h"
#include "army.h"
#include "cmbtmgr.h"
#include "combatwindow.h"
#include "spelldefs.h"
#include "path.h"
#include "advmgr.h"
#include "bridge.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>

namespace Era {

extern TArtifactTraits (&artifactTable)[kNumArtifactTypes];
extern TCreatureTypeTraits (&creatureTable)[kNumCreatureAndSiegeWeaponTypes];
static GearRollResult s_assignment;
static char s_labels[10][768];
static const char* s_original[10];

void resetGear()
{
    memset(&s_assignment,0,sizeof(s_assignment));
}

static void wear(int (&worn)[kNumArtifactTypes],const hero* who)
{
    for (int i = 0; i < kNumArtifactSlots; ++i) {
        int id = who->get_artifact(TArtifactSlot(i)).type;
        if (unsigned(id) < kNumArtifactTypes)
            ++worn[id];
    }
}

void configureGear(bool loading)
{
    if (handles(onWeeklyGear)) {
        for (int i = 0; i < kNumCreatureAndSiegeWeaponTypes; ++i) {
            unsigned mask = read(TrainedType,i);
            if (unitAvailable(i))
                creatureTable[i].attributes |= mask & (creatureFreeAttack | creatureTwoAttacks);
        }
    }
    resetGear();
    if (!handles(onGearRoll) || !artifactTable[eArtifactAxeOfSmashing].m_name ||
        !artifactTable[eArtifactAxeOfSmashing].m_name[0])
        return;
    GearRollResult& r = s_assignment;
    if (loading && read(GearSeed,0)) {
        for (int i = 0; i < 10; ++i) {
            unsigned value = read(GearSeed,i+1);
            r.slots[i] = value & 15;
            r.values[i] = value >> 4 & 7;
            r.mask[i] = value >> 8 & 15;
            r.lessons[i] = int(value >> 12)-1;
        }
    } else {
        GearRoll e = {{0}};
        int i;
        for (i = 0; i < kNumSecSkills; ++i)
            e.available[i] = !gpGame->m_ssDisabled[i];
        for (i = 0; i < 20; ++i)
            e.draw[i] = roll16();
        e.warfare = handles(onWarfare);
        for (i = 0; i < 10; ++i)
            r.lessons[i] = -1;
        if (!emit(e,r))
            return;
        store(GearSeed,0,1);
        for (i = 0; i < 10; ++i)
            store(GearSeed,i+1,r.slots[i] | r.values[i]<<4 | r.mask[i]<<8 | (r.lessons[i]+1)<<12);
    }
    for (int i = 0; i < 10; ++i) {
        TArtifactTraits& t = artifactTable[eArtifactAxeOfSmashing+i];
        if (!t.m_name || !t.m_name[0] || !r.slots[i] || r.slots[i] > 9 || !r.values[i] ||
            r.values[i] > 5 || unsigned(r.lessons[i]) >= kNumSecSkills) {
            r.slots[i] = 0;
            continue;
        }
        t.m_allowableSlotMask = r.slots[i];
        t.m_disabled = false;
        if (t.m_description != s_labels[i])
            s_original[i] = t.m_description;
        sprintf(s_labels[i], "%.500s\n\nHero bonus +%d%s%s%s%s and one rank of %.55s.",
                s_original[i],r.values[i],r.mask[i]&1 ? " Attack" : "",
                r.mask[i]&2 ? " Defense" : "",r.mask[i]&4 ? " Power" : "",
                r.mask[i]&8 ? " Knowledge" : "",akSSkillTraits[r.lessons[i]].m_name);
        t.m_description = s_labels[i];
    }
}

int gearBonus(int item,int skill)
{
    int i = item-eArtifactAxeOfSmashing;
    return unsigned(i)<10 && s_assignment.slots[i] && (s_assignment.mask[i] & (1<<skill))
        ? s_assignment.values[i] : 0;
}

void gearChange(hero* who,int item,bool equip)
{
    int i = item-eArtifactAxeOfSmashing;
    if (unsigned(i)>=10 || !s_assignment.slots[i] || !handles(onGearChange))
        return;
    int skill = s_assignment.lessons[i];
    GearChange e = {skill,who->SSLevel[skill],equip,who->numSSs >= maxSkills()};
    GearChangeResult r = {e.mastery};
    if (emit(e,r) && e.mastery != r.mastery && (e.mastery || !e.full))
        who->SetSS(skill,r.mastery);
}

bool gearToggle(hero* who,int item)
{
    if (!who || !handles(onGearToggle) || unsigned(item)>=kNumArtifactTypes ||
        who->playerOwner != gpGame->GetLocalPlayerGamePos())
        return false;
    GearToggle e = {item,read(GearDisabled,who->id)};
    GearToggleResult r = {0};
    if (!emit(e,r) || !r.mask)
        return false;
    char text[320];
    sprintf(text,"%s the weekly effect of %.90s for %.40s?",
            e.disabled&r.mask ? "Enable" : "Disable",akArtifactTraits[item].m_name,who->name);
    NormalDialog(text,NORMAL_DIALOG_YESNO,-1,-1,RES_ARTIFACT,item,-1,0,-1,0,-1,0);
    if (gpWindowManager->dialogReturn == DIALOG_RETURN_ACCEPT)
        store(GearDisabled,who->id,e.disabled^r.mask);
    return true;
}

void gearPower(const hero* who,int unit,TCreatureTypeTraits& stats)
{
    if (!handles(onGearPower) || !unitAvailable(unit))
        return;
    GearPower e = {{0}};
    wear(e.worn,who);
    e.unit = unit;
    e.level = stats.level;
    e.living = (stats.attributes & creatureAlive) != 0;
    e.undead = (stats.attributes & creatureUndead) != 0;
    GearPowerResult r = {0,1};
    if (emit(e,r)) {
        stats.attackSkill += r.attack;
        stats.defenseSkill += r.defense;
        stats.speed += r.speed;
        stats.hitPoints += r.health;
    }
}

int negotiate(const hero* who,long& strength)
{
    int level = who->SSLevel[eSecSkillDiplomacy];
    if (!handles(onGearPower))
        return level;
    GearPower e = {{0}};
    wear(e.worn,who);
    e.unit = -1;
    e.diplomacy = level;
    GearPowerResult r = {level,1};
    if (!emit(e,r))
        return level;
    if (r.strength > 1)
        strength = strength<0 || strength>INT_MAX/r.strength ? INT_MAX : strength*r.strength;
    return r.diplomacy;
}

// The last three Complete IDs have different meanings in the WoG
// expansion sheet. Only that sheet can supply these relics.
static bool activeRelic(int id)
{
    return relicAvailable(id) && !akArtifactTraits[id].m_disabled;
}

int towerShots(const combatManager& battle)
{
    if (!activeRelic(142))
        return 1;
    const hero* attacker=battle.Heroes[0];
    const hero* defender=battle.Heroes[1];
    if (attacker && attacker->IsWieldingArtifact(TArtifact(142)))
        return 0;
    if (defender && defender->IsWieldingArtifact(TArtifact(142)))
        return 2+defender->SSLevel[eSecSkillSiegeBallistics];
    return 1;
}

static void transformItem(hero* who,TArtifactSlot slot)
{
    type_artifact item=who->get_artifact(slot);
    if (item.type<7 || item.type>=141 || akArtifactTraits[item.type].m_comboType>=0)
        return;
    TArtifact choices[kNumArtifacts];
    int n=0;
    for (int i=7; i<141; ++i) {
        const TArtifactTraits& t=akArtifactTraits[i];
        if (i!=item.type && !gpGame->reservedArtifactInfo[i] && !t.m_disabled &&
            t.m_comboType<0 && artifactAllowedInSlot(TArtifact(i),slot))
            choices[n++]=TArtifact(i);
    }
    if (n>0) {
        TArtifact next=choices[Random(0,n-1)];
        who->remove_artifact(slot);
        if (!who->equip_artifact(type_artifact(next),slot))
            who->equip_artifact(item,slot);
    }
}

void dailyRelics(hero* who)
{
    if (activeRelic(141) && gpGame->get_current_turn()>1 && who->IsWieldingArtifact(TArtifact(141))) {
        const int slots[][3]={{9,0,2},{10,3,4},{11,6,7},{12,5,8},{18,1,12}};
        for (int i=0; i<5; ++i)
            if (who->get_artifact(TArtifactSlot(slots[i][0])).type==141) {
                transformItem(who,TArtifactSlot(slots[i][1]));
                transformItem(who,TArtifactSlot(slots[i][2]));
            }
    }
    if (activeRelic(143) && gpGame->day==1 && who->IsWieldingArtifact(TArtifact(143))) {
        int types[7], count=0;
        for (int i=0; i<7; ++i) {
            int id=who->heroArmy.armies[i];
            if (unitAvailable(id) && who->heroArmy.numTroops[i]>0)
                types[count++]=id;
        }
        if (count)
            store(PrayerWeek,types[Random(0,count-1)],(gpGame->get_current_turn()-1)/7+1);
    }
}

void gearAuras(combatManager& battle)
{
    if (activeRelic(143)) {
        int week=(gpGame->get_current_turn()-1)/7+1;
        for (int g=0; g<2; ++g)
            for (int j=0; j<battle.numArmies[g]; ++j) {
                army& a=battle.Armies[g][j];
                if (a.numTroops>0 && unitAvailable(a.armyType) && read(PrayerWeek,a.armyType)==week)
                    a.SetSpellInfluence(eSpellPrayer,50,eMasteryExpert,NULL);
            }
    }
    if (!handles(onGearAuras))
        return;
    for (int side = 0; side < 2; ++side) {
        if (!battle.Heroes[side])
            continue;
        GearAuras e = {0};
        wear(e.worn,battle.Heroes[side]);
        GearAurasResult r = {{0}};
        int i;
        for (i = 0; i < 12; ++i)
            r.hostile[i] = r.friendly[i] = -1;
        if (!emit(e,r) || !r.duration)
            continue;
        for (int group = 0; group < 2; ++group) {
            int* spells = group==side ? r.friendly : r.hostile;
            for (int j = 0; j < battle.numArmies[group]; ++j) {
                army& a = battle.Armies[group][j];
                if (!unitAvailable(a.armyType) || a.numTroops < 1)
                    continue;
                for (i = 0; i < 12; ++i) {
                    int spell = spells[i];
                    if (spell < eSpellShield || spell > eSpellDisease ||
                        (spell == eSpellDisease && !a.Is(creatureAlive)))
                        continue;
                    a.SetSpellInfluence(spell,r.duration,TSkillMastery(r.mastery),NULL);
                }
            }
        }
    }
}

static int wornSlot(const hero* who,int item)
{
    for (int i = 0; i < kNumArtifactSlots; ++i)
        if (who->get_artifact(TArtifactSlot(i)).type == item)
            return i;
    return -1;
}

static bool trade(hero* who,const WeeklyGearResult& r)
{
    int slot = wornSlot(who,r.spend);
    if (slot < 0 || !r.prompt[0] || (r.lesson >= 0 &&
        (who->SSLevel[r.lesson] >= eMasteryExpert || (!who->SSLevel[r.lesson] && who->numSSs >= maxSkills()))))
        return false;
    NormalDialog(r.prompt,NORMAL_DIALOG_YESNO,-1,-1,RES_ARTIFACT,r.spend,
        r.lesson>=0 ? RES_SECONDARY_SKILL : r.modify>=0 ? RES_MONSTER : -1,
        r.lesson>=0 ? r.lesson*3+3+who->SSLevel[r.lesson] : r.modify,-1,0,-1,0);
    if (gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT)
        return false;
    who->remove_artifact(TArtifactSlot(slot));
    return true;
}

static void reward(hero* who,const WeeklyGear& e,const WeeklyGearResult& r)
{
    if (r.spend >= 0 && (!e.human || !trade(who,r)))
        return;
    if (r.artifact >= 0 && !akArtifactTraits[r.artifact].m_disabled)
        who->add_to_backpack(type_artifact(TArtifact(r.artifact)),-1);
    if (r.spell >= 0 && who->IsWieldingArtifact(eArtifactSpellbook))
        who->AddSpell(r.spell);
    if (r.reveal && who->mapX >= 0 && who->mapY >= 0)
        gpGame->SetVisibility(who->mapX,who->mapY,who->mapZ,who->playerOwner,r.reveal,false);
    if (r.knowledge)
        who->AdjustPrimarySkill(ePriSkillKnowledge,r.knowledge);
    if (r.movement && who->currMobility <= INT_MAX-r.movement)
        who->currMobility += r.movement;
    if (r.lesson >= 0 && who->SSLevel[r.lesson] < eMasteryExpert)
        who->GiveSS(r.lesson,1);
    if (r.modify >= 0 && unitAvailable(r.modify) && r.power) {
        int flag = r.power==1 ? creatureTwoAttacks : creatureFreeAttack;
        creatureTable[r.modify].attributes |= flag;
        store(TrainedType,r.modify,read(TrainedType,r.modify)|flag);
    }
    armyGroup& group = who->heroArmy;
    int i;
    for (i = 0; i < 7; ++i) {
        if (e.troops[i].unit < 0 || !unitAvailable(r.units[i]))
            continue;
        if (r.units[i] != group.armies[i])
            group.armies[i] = TCreatureType(r.units[i]);
        if (r.extra[i] && group.numTroops[i] <= INT_MAX-r.extra[i])
            group.numTroops[i] += r.extra[i];
    }
    syncRanks(group);
    for (i = 0; i < 9; ++i) {
        const Gift& gift = r.gifts[i];
        if (!gift.count || !unitAvailable(gift.unit))
            continue;
        bool fits = true;
        for (int j = 0; j < 7; ++j)
            if (group.armies[j] == gift.unit && group.numTroops[j] > INT_MAX-gift.count)
                fits = false;
        if (fits)
            group.Add(TCreatureType(gift.unit),gift.count,-1);
    }
    long& gold = gpGame->player[who->playerOwner].resources[GOLD];
    if (r.gold)
        gold = gold <= INT_MAX-r.gold ? gold+r.gold : INT_MAX;
    if (r.experience && who->experience <= INT_MAX-r.experience)
        who->GiveExperience(r.experience,true,e.human!=0);
}

void weeklyGear(hero* who,bool human)
{
    if (!handles(onWeeklyGear) || !who || unsigned(who->playerOwner)>=kNumPlayers)
        return;
    int enemy = -1,count = 0;
    int rolls[6];
    for (int j = 0; j < 6; ++j)
        rolls[j] = roll16();
    for (int phase = 0; phase <= (human ? 4 : 0); ++phase) {
        WeeklyGear e = {{0}};
        wear(e.worn,who);
        if (advancedClasses() && unsigned(who->id)<kNumHeroes) {
            Career path;
            getCareer(who,path);
            e.path=path.path;
            e.career=path.level;
            e.victories=min(1000,max(0,careerValue(who->id,SetVictories+2)));
        }
        e.hero = who->id;
        e.human = human;
        e.difficulty = gpGame->sSetup.difficulty;
        e.disabled = read(GearDisabled,who->id);
        e.phase = phase;
        e.defense = who->GetPrimarySkill(ePriSkillDefense);
        e.full = who->numSSs >= maxSkills();
        int i;
        for (i = 0; i < kNumSecSkills; ++i)
            e.skills[i] = who->SSLevel[i];
        for (i = 0; i < kNumSpells; ++i)
            e.spells[i] = who->is_in_spellbook(SpellID(i));
        for (i = 0; i < HERO_BACKPACK_CAPACITY; ++i)
            if (who->get_backpack(i).type == eArtifactDeadMansBoots)
                e.spareBoots = true;
        memcpy(e.roll,rolls,sizeof(rolls));
        WeeklyGearResult r = {{{0}}};
        r.spend = r.artifact = r.spell = r.lesson = r.modify = r.enemy = -1;
        for (i = 0; i < 7; ++i) {
            readCompany(e.troops[i],who,i);
            r.units[i] = e.troops[i].unit;
            if (r.units[i]>=0)
                e.flags[i] = akCreatureTypeTraits[r.units[i]].attributes;
        }
        if (!emit(e,r))
            return;
        if (phase==0) {
            enemy = r.enemy;
            count = r.count;
        }
        if (!phase || r.spend>=0)
            reward(who,e,r);
    }
    if (count && unitAvailable(enemy) && gpAdvManager && who->mapX >= 0 && who->mapY >= 0) {
        armyGroup group;
        group.Initialize();
        group.Add(TCreatureType(enemy),count,0);
        gpAdvManager->DoCombat(type_point(who->mapX,who->mapY,who->mapZ),who,&who->heroArmy,
                               -1,NULL,NULL,&group,-1,true,false);
    }
}

void weeklyEquipment(int player)
{
    int day = gpGame->get_current_turn();
    if (day<=1 || (day-1)%7 || !handles(onWeeklyGear))
        return;
    // A fight can change the player's list, so visit the original IDs.
    playerData& p = gpGame->player[player];
    bool eligible[kNumHeroes] = {false};
    int i;
    for (i = 0; i < p.numHeroes; ++i)
        if (unsigned(p.heroes[i])<kNumHeroes)
            eligible[p.heroes[i]] = true;
    for (i = 0; i < p.numTowns; ++i) {
        int garrison = gpGame->GetTown(p.towns[i])->garrisonHero;
        if (unsigned(garrison)<kNumHeroes)
            eligible[garrison] = true;
    }
    for (i = 0; i < kNumHeroes; ++i)
        if (eligible[i] && gpGame->GetHero(THeroID(i))->playerOwner == player)
            weeklyGear(gpGame->GetHero(THeroID(i)),gpGame->IsLocalHuman(player));
}

bool offerMedal(town* city)
{
    if (!handles(onMedal) || !city || city->playerOwner != gpGame->GetLocalPlayerGamePos())
        return false;
    int candidates[2] = {city->occupyingHero,city->garrisonHero};
    for (int j = 0; j < 2; ++j) {
        if (candidates[j] < 0)
            continue;
        hero* who = gpGame->GetHero(THeroID(candidates[j]));
        int slot = wornSlot(who,eArtifactStatesmansMedal);
        if (who->playerOwner != city->playerOwner || slot < 0)
            continue;
        Medal e = {city->townType};
        MedalResult r = {0};
        int i;
        for (i = 0; i < MAX_BUILDING_TYPE; ++i)
            e.built[i] = city->HasBuilding(i,false);
        for (i = 0; i < 4; ++i)
            r.build[i] = -1;
        if (!emit(e,r))
            return false;
        int n = 0;
        for (i = 0; i < 4; ++i)
            if (unsigned(r.build[i])<MAX_BUILDING_TYPE && city->can_ever_build(type_building_id(r.build[i])))
                ++n;
        if (!n)
            return false;
        NormalDialog("Trade the Statesman's Medal for available town improvements?",NORMAL_DIALOG_YESNO,
                     -1,-1,RES_ARTIFACT,eArtifactStatesmansMedal,-1,0,-1,0,-1,0);
        if (gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT)
            return false;
        for (i = 0; i < 4; ++i) {
            int id = r.build[i];
            if (unsigned(id)<MAX_BUILDING_TYPE && !city->HasBuilding(id,false) && city->can_ever_build(type_building_id(id)))
                city->BuildBuilding(id,false,true);
        }
        who->remove_artifact(TArtifactSlot(slot));
        return true;
    }
    return false;
}

} // namespace Era
