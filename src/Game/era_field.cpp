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
#include "era_career.h"
#include "era_engineering.h"
#include "era_sites.h"
#include "era_landmarks.h"
#include "era_skills.h"
#include "era_creatures.h"
#include "army.h"
#include "armygrp.h"
#include "cmbtmgr.h"
#include "combatwindow.h"
#include "spelldefs.h"
#include "advmgr.h"
#include "era_field.h"
#include "era_magic.h"
#include "era_training.h"
#include "era_dialog.h"
#include "soundmgr.h"
#include "philai.h"
#include "era_relics.h"
#include "era_ranks.h"
#include "era_rule_combat.h"
#include "era_human_ai.h"
#include "townmgr.h"
#include "era_battle_hooks.h"
#include "era_hooks.h"
#include "bridge.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>

namespace Era {

static void wornItems(const hero& h, int* worn)
{
    for (int i=0; i<kNumArtifactSlots; ++i) {
        const int id=h.get_artifact(TArtifactSlot(i)).type;
        if (unsigned(id)<kNumArtifactTypes)
            worn[id]=1;
    }
}

static void fieldSkills(const hero& h, SkillRules& e)
{
    for (int i=0; i<kNumSecSkills; ++i)
        e.skills[i]=skillRank(&h,i);
    e.sailing=(h.flags&hero::HERO_FLAG_IN_BOAT)!=0;
    wornItems(h,e.worn);
}

// Keep the incoming floating point chance until all equipment effects
// have been applied. Nearby creature auras are evaluated afterwards.
float resistanceSet(const hero* target,const hero* caster,float chance)
{
    if (chance<=0.0f || !target)
        return chance;
    const int more=heroNumber(HeroNumberResistance,target,0,0,caster ? int(caster->id) : -1);
    return more ? max(0.0f,chance-more/100.0f) : chance;
}

// Includes machines, reinforcements and summoned creatures.
void sail(army& stack)
{
    const hero* who=unsigned(stack.group)<2 ? gpCombatManager->Heroes[stack.group] : NULL;
    if (!who || !handles(onSkillRules) || unsigned(stack.armyType)>=kNumCreatureAndSiegeWeaponTypes)
        return;
    SkillRules e={0,SkillContextArrival};
    e.unit=stack.armyType;
    fieldSkills(*who,e);
    SkillRulesResult r={{0}};
    if (emit(e,r)) {
        stack.sMonInfo.attackSkill=min(INT_MAX-r.stackAttack,stack.sMonInfo.attackSkill)+r.stackAttack;
        stack.sMonInfo.defenseSkill=min(INT_MAX-r.stackDefense,stack.sMonInfo.defenseSkill)+r.stackDefense;
    }
}

// The stack that keeps its turn after the spell of its hero was countered.
static army* s_resumed;

void keepTurn(army* stack) { s_resumed=stack; }

army* resumeTurn(army* next)
{
    if (!s_resumed)
        return next;
    army* stack=s_resumed;
    s_resumed=NULL;
    stack->sMonInfo.attributes&=~creatureDone;
    return stack;
}

FieldSkills::FieldSkills(const BattleSides& sides) : m_sides(sides)
{
    owners[0]=owners[1]=NULL;
    groups[0]=groups[1]=NULL;
    memset(units,-1,sizeof(units));
    memset(quantity,0,sizeof(quantity));
}

void FieldSkills::begin(hero* left,hero* right,armyGroup* attack,armyGroup* defense)
{
    const bool clear=replaceTactics();
    if (left && (clear || rates(left->SSLevel[eSecSkillBattleTactics]).clearPlacement))
        left->formation&=~hero::PlacementFormation;
    if (right && (clear || rates(right->SSLevel[eSecSkillBattleTactics]).clearPlacement))
        right->formation&=~hero::PlacementFormation;
    if (plugins())
        clearCare();
    if (handles(onBattleTraining) || handles(onBattleReward))
        battleOwners(left,right);
    if (!handles(onHeroFought) && !handles(onBattleReward))
        return;
    owners[0]=left;
    owners[1]=right;
    groups[0]=attack;
    groups[1]=defense;
    for (int side=0; side<2; ++side) {
        if (!owners[side])
            continue;
        if (groups[side])
            for (int i=0; i<7; ++i) {
                units[side][i]=groups[side]->armies[i];
                quantity[side][i]=groups[side]->numTroops[i];
            }
    }
}

void FieldSkills::returned(const hero& who,int side,bool won) const
{
    armyGroup before;
    const bool own=groups[side]==&who.heroArmy;
    for (int i=0; own && i<7; ++i) {
        before.armies[i]=TCreatureType(units[side][i]);
        before.numTroops[i]=quantity[side][i];
    }
    heroFought(m_sides,who,side,won,own ? &before : NULL);
}

void FieldSkills::reward(hero* left,hero* right,int winner,bool human)
{
    hero* sides[2]={left,right};
    // The victor first.
    for (int i=0; i<2; ++i) {
        const int side=winner==1 ? 1-i : i;
        if (sides[side] && unsigned(sides[side]->playerOwner)<kNumPlayers)
            returned(*sides[side],side,side==winner);
    }
    spoils(sides,units,quantity,winner,human);
}

void clearResumedTurn()
{
    s_resumed=NULL;
}
}
