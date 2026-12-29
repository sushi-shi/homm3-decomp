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

// "necromancy limit raising skeletons.erm": the Skeletons and Skeleton Warriors in
// the slots of a hero.
static void skeletons(const hero& h,int* counts)
{
    for (int i=0; i<7; ++i) {
        const int unit=h.heroArmy.armies[i];
        counts[i]=unit==eCreatureSkeleton || unit==eCreatureSkeletonWarrior
            ? max(0,h.heroArmy.numTroops[i]) : 0;
    }
}

static bool necromancer(const hero* h)
{
    return h && h->playerOwner==giCurPlayer && h->SSLevel[eSecSkillNecromancy];
}

// The first round, with the guards of the Santa Gremlins in place.
void setupModes(combatManager& battle)
{
    if (!handles(onRetinue))
        return;
    for (int side=0; side<2; ++side)
        for (int i=0; i<battle.numArmies[side]; ++i) {
            army& a=battle.Armies[side][i];
            if (!battle.ValidHex(a.gridIndex))
                continue;
            for (int dir=0; dir<6; ++dir) {
                int hex=battle.gAdjacentIndex[a.gridIndex][ECombatDirection(dir)];
                if (!battle.ValidHex(hex))
                    continue;
                army* b=battle.cell[hex].get_army();
                // Support bonuses belong to the leader's own side.
                // A wide stack may touch itself across the shared edge.
                if (!b || b==&a || b->group!=a.group || b->numTroops<=0)
                    continue;
                Retinue e={a.armyType,b->armyType,b->origPos,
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

// The AI estimate has no first round. Take the snapshot before either
// combat path and discard it when the attempt is settled.
void SkeletonLimit::begin(const hero* h)
{
    m_attacker=-1;
    if (!handles(onSkeletonGain) || !necromancer(h))
        return;
    m_attacker=h->id;
    m_owner=h->playerOwner;
    skeletons(*h,m_start);
}

void SkeletonLimit::apply(hero* h)
{
    if (m_attacker<0 || !necromancer(h) || h->id!=m_attacker || h->playerOwner!=m_owner)
        return;
    m_attacker=-1;
    SkeletonGain e={{0}};
    SkeletonGainResult r={0};
    int i;
    for (i=0; i<7; ++i)
        e.start[i]=m_start[i];
    skeletons(*h,e.finish);
    if (!emit(e,r))
        return;
    for (i=0; i<7; ++i)
        if (r.remove[i]<0 || r.remove[i]>max(0,e.finish[i]-e.start[i]))
            return;
    for (i=0; i<7; ++i)
        if (r.remove[i]>0) {
            h->heroArmy.numTroops[i]-=r.remove[i];
            if (!h->heroArmy.numTroops[i])
                h->heroArmy.Dismiss(i);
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

bool keepBlind(const army& a, const army& b)
{
    if (!handles(onFiringEffect) || b.spellInfluence[eSpellBlind]<=0)
        return false;
    const hero* h=gpCombatManager->Heroes[a.group];
    FiringEffect e={a.armyType,b.armyType,h ? h->id : -1,b.spellInfluence[eSpellBlind]};
    FiringEffectResult r={0};
    return emit(e,r) && r.preserveBlind;
}

}
