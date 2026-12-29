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
#include "era_rounds.h"
#include "era_challenge.h"
#include "era_creature_bank.h"
#include "era_rematch.h"
#include "era_career.h"
#include "era_difficulty.h"
#include "era_sites.h"
#include "era_ranks.h"
#include "era_talents.h"
#include "era_neutral.h"
#include "era_site_battle.h"
#include "era_creatures.h"
#include "era_repairs.h"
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

// Anzahl_Abilities_List: a line of crexpbon.txt each, by kind, detail and value.
struct Ability {
    unsigned char kind,detail,value;
};
static const Ability s_abilities[30]={
    {'f','D',1},{'L',29,30},{'L',29,30},{'j',16,50},{'c',78,100},{'f','F',1},{'f','c',1},{'f','R',1},
    {'e','=',100},{'l',114,25},{'f','b',1},{'K',15,75},{'f','s',1},{'f','B',1},{'f','A',1},{'f','E',1},
    {'f','r',1},{'j',15,50},{'k',15,50},{'k',21,25},{'K',50,50},{'j',52,50},{'j',45,50},{'w','m',1},
    {'a',74,20},{'K',17,25},{'w','E',1},{'s',30,0},{'g','%',50},{'W','+',30}
};

// The same army slot can be reused by a summon during the fight. Clear its
// temporary abilities in army::Init, even if the new stack is the same type.
// BFBody of crexpo.cpp: the lines that the stack has by nature come first.
struct Guard {
    const army* stack;
    Talent lines[TALENTS];
};
static Guard s_guards[2][combatManager::MAX_COMBAT_ARMIES+1];
// A retry rebuilds the troops. Preserve the selected abilities separately
// from the live stack records, which army::Init clears on reuse.
struct GuardChoice {
    int unit;
    int origin;
    GuardTalentResult talent;
};
static GuardChoice s_choices[combatManager::MAX_COMBAT_ARMIES+1];

void clearGuard(const army& stack)
{
    if (unsigned(stack.group)<2 && unsigned(stack.index)<=combatManager::MAX_COMBAT_ARMIES) {
        Guard& g=s_guards[stack.group][stack.index];
        if (g.stack==&stack)
            g.stack=NULL;
    }
}

const Talent* guardTalents(const army& a)
{
    if (unsigned(a.group)>=2 || unsigned(a.index)>combatManager::MAX_COMBAT_ARMIES)
        return NULL;
    const Guard& g=s_guards[a.group][a.index];
    return g.stack==&a ? g.lines : NULL;
}

// A temporary leader has no player.
static bool wild(const combatManager& b)
{
    return b.iPlayer[1]<0;
}

static void grantAbilities(combatManager& b,int object,int subtype)
{
    for (int i=0;i<b.numArmies[1];++i) {
        army& a=b.Armies[1][i];
        if (a.numTroops<=0 || a.Is(creatureSummoned | creatureClone | creatureSiegeWeapon))
            continue;
        GuardTalent e={{0}};
        challenge(e.options);
        e.unit=a.armyType;
        e.object=object;
        e.subtype=subtype;
        e.shots=min(1000,max(0,a.sMonInfo.numShots));
        e.casts=min(1000,max(0,a.sMonInfo.m_numSpells));
        // A henchman has no adventure slot. Its creature still owns the
        // permanent lines and determines the room for temporary ones.
        e.room=freeLines(a.armyType);
        int k;
        for (k=0;k<30;++k)
            if (hasLine(a.armyType,s_abilities[k].kind,s_abilities[k].detail))
                e.owned|=1<<k;
        GuardChoice& choice=s_choices[i];
        if (!rematchRuns()) {
            choice.unit=a.armyType;
            choice.origin=a.origPos;
            if (!emit(e,choice.talent))
                return;
        } else if (choice.unit!=a.armyType || choice.origin!=a.origPos)
            continue;
        const GuardTalentResult& r=choice.talent;
        if (!r.picks[0])
            continue;
        Guard& g=s_guards[1][i];
        g.stack=&a;
        memcpy(g.lines,talents(a.armyType),sizeof(g.lines));
        int next=0;
        TCreatureTypeTraits& t=a.sMonInfo;
        for (k=0;k<4 && r.picks[k];++k) {
            while (next<TALENTS && g.lines[next].kind)
                ++next;
            if (next==TALENTS)
                break;
            const Ability& pick=s_abilities[r.picks[k]-1];
            g.lines[next].kind=char(pick.kind);
            g.lines[next].detail=pick.detail;
            memset(g.lines[next].level,pick.value,sizeof(g.lines[next].level));
            if (pick.kind!='f')
                continue;
            switch (pick.detail) {
            case 'D': t.attributes|=creatureTwoAttacks; break;
            case 'F': t.attributes|=creatureFlyingArmy; break;
            case 'R': t.attributes|=creatureFreeAttack; break;
            case 'B': t.attributes|=creatureHasExtendedAttack; break;
            case 'A': t.attributes|=creatureMultiHeaded; break;
            case 'E': t.attributes|=creatureNoMeleePenalty; break;
            case 'r': if (t.m_numSpells<=0) t.m_numSpells=1; break;
            }
        }
    }
}

// After the armies are in place and before the bonuses of the guards.
void beginChallenge(combatManager& b,const type_point& p)
{
    memset(s_guards,0,sizeof(s_guards));
    if (!rematchRuns())
        memset(s_choices,0,sizeof(s_choices));
    // Lines 2803-2829 check option 900 even when GEM fights out a computer
    // battle. Its plugin lets BM inspect both armies there (0x75EF87).
    if (wild(b) && handles(onGuardTalent) && battleRanks()) {
        const NewmapCell* c=p.is_valid() ? gpGame->get_cell(p) : NULL;
        grantAbilities(b,b.combatTown ? TOWN : c ? c->type : -1,c ? c->objectIndex : -1);
    }
}

}
