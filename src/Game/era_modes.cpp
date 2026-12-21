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
#include "era_modes.h"
#include "era_creatures.h"
#include "army.h"
#include "cmbtmgr.h"
#include "combatwindow.h"
#include "spelldefs.h"
#include "bridge.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>

namespace Era {

// A mode hides ammunition only while choosing the next action. Use indices
// here so a retreat or the next battle never leaves a dangling stack pointer.
static int s_side=-1, s_slot, s_type, s_shots, s_casts;
static int s_initial[2];

static int skeletons(const armyGroup* army)
{
    if (!army)
        return 0;
    int total=0;
    for (int i=0; i<7; ++i) {
        if (army->armies[i]!=eCreatureSkeleton && army->armies[i]!=eCreatureSkeletonWarrior)
            continue;
        int n=army->numTroops[i];
        if (n>0)
            total+=min(n,INT_MAX-total);
    }
    return total;
}

void setupModes(combatManager& battle)
{
    s_side=-1;
    for (int side=0; side<2; ++side) {
        s_initial[side]=handles(onRaiseArmy) && battle.Heroes[side] ?
            skeletons(battle.ArmyGroups[side]) : 0;
        if (!handles(onRetinue))
            continue;
        for (int i=0; i<battle.numArmies[side]; ++i) {
            army& a=battle.Armies[side][i];
            if (a.numTroops<1 || !battle.ValidHex(a.gridIndex))
                continue;
            for (int dir=0; dir<6; ++dir) {
                int hex=battle.gAdjacentIndex[a.gridIndex][ECombatDirection(dir)];
                if (!battle.ValidHex(hex))
                    continue;
                army* b=battle.cell[hex].get_army();
                if (!b || b==&a || b->numTroops<=0)
                    continue;
                Retinue e={a.armyType,b->armyType,battle.iPlayer[b->group]==-1,
                    b->sMonInfo.hitPoints,b->sMonInfo.numShots};
                RetinueResult r={e.hp,e.shots};
                if (emit(e,r) && r.hp>0) {
                    if (r.hp!=e.hp) {
                        b->origHitPoints=b->sMonInfo.hitPoints=r.hp;
                        b->residualDamage=min(b->residualDamage,r.hp-1);
                    }
                    b->sMonInfo.numShots=r.shots;
                }
            }
        }
    }
}

int selectedUnit(const combatManager& b)
{
    if (b.InPlacementPhase || unsigned(b.currArmyGroup)>=2 ||
        unsigned(b.currArmyIndex)>=unsigned(b.numArmies[b.currArmyGroup]))
        return -1;
    const army& a=b.Armies[b.currArmyGroup][b.currArmyIndex];
    return a.numTroops>0 ? a.armyType : -1;
}

void restoreMode(combatManager& b)
{
    if (s_side<0)
        return;
    if (s_slot<b.numArmies[s_side]) {
        army& a=b.Armies[s_side][s_slot];
        if (a.armyType==s_type) {
            if (!a.sMonInfo.numShots)
                a.sMonInfo.numShots=s_shots;
            if (!a.sMonInfo.m_numSpells)
                a.sMonInfo.m_numSpells=s_casts;
        }
    }
    s_side=-1;
}

bool switchMode(combatManager& b, int key)
{
    if (selectedUnit(b)<0 || key<1 || key>3)
        return false;
    army& a=*b.get_current_army();
    if (s_side!=a.group || s_slot!=a.index || s_type!=a.armyType) {
        restoreMode(b);
        s_side=a.group;
        s_slot=a.index;
        s_type=a.armyType;
        s_shots=a.sMonInfo.numShots;
        s_casts=a.sMonInfo.m_numSpells;
    }
    if (key!=3)
        a.sMonInfo.numShots=key==2 ? s_shots : 0;
    a.sMonInfo.m_numSpells=key==3 ? s_casts : 0;
    return true;
}

int stackSpell(const army& a)
{
    if (!handles(onStackSpell) || a.sMonInfo.m_numSpells<=0)
        return -1;
    StackSpell e={a.armyType,a.numTroops,-1,0};
    StackSpellResult r={-1,0};
    return emit(e,r) ? r.spell : -1;
}

int stackSpellDamage(const army& a, int spell, int damage)
{
    if (damage<1 || !handles(onStackSpell))
        return damage;
    StackSpell e={a.armyType,a.numTroops,spell,damage};
    StackSpellResult r={spell,damage};
    return emit(e,r) ? r.damage : damage;
}

bool keepBlind(const army& a, const army& b)
{
    if (!handles(onFiringEffect) || b.spellInfluence[eSpellBlind]<=0)
        return false;
    const hero* h=gpCombatManager->Heroes[a.group];
    FiringEffect e={a.armyType,b.armyType,h ? h->id : -1,b.spellInfluence[eSpellBlind]};
    FiringEffectResult r={0};
    return emit(e,r) && r.preserveBlind;
}

void limitRaised(combatManager& b, int side)
{
    const hero* h=b.Heroes[side];
    if (!h || b.SkeletonsCreated<=0 || !handles(onRaiseArmy))
        return;
    RaiseArmy e={h->id,h->SSLevel[eSecSkillNecromancy],b.skeleton_type,s_initial[side],
        skeletons(b.ArmyGroups[side]),h->playerOwner==giCurPlayer,side==0};
    RaiseArmyResult r={b.SkeletonsCreated};
    if (emit(e,r))
        b.SkeletonsCreated=r.gain;
}
}
