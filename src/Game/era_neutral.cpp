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
#include "era_commanders.h"
#include "era_difficulty.h"
#include "era_creatures.h"
#include "era_neutral.h"
#include "era_factions.h"
#include "era_changes.h"
#include "era_cells.h"
#include "era_ranks.h"
#include "era_sites.h"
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

// The Death Chamber is guarded or recovers. Its rule keeps the count.
void snapshotGuards(GuardView& view, const NewmapCell& c, const type_point& p)
{
    if (c.type != PYRAMID || c.objectIndex != 15)
        return;
    view.kind = GuardKindChamber;
    view.empty = !c.pyramid_is_guarded();
    view.timer = read(LandmarkState, tile(p)*8+2);
}

bool guardEdits(const GuardChange& r)
{
    return r.action != GuardActionNone || r.timer;
}

bool applyGuards(const GuardView& view, const GuardChange& r, NewmapCell& c, const type_point& p)
{
    GuardView now = {0};
    snapshotGuards(now, c, p);
    if (now.kind != GuardKindChamber || now.kind != view.kind || now.empty != view.empty || now.timer != view.timer ||
        r.action == GuardActionNone || (r.action == GuardActionRefill && !view.empty))
        return false;
    if (r.action == GuardActionRefill) {
        c.item_id.visited_bits = 0;
        c.set_pyramid(true, c.get_pyramid_spell());
    }
    store(LandmarkState, tile(p)*8+2, r.timer);
    return true;
}

enum { stageSetup, stagePlaced, stageRound, stageJoined };

// What the running battle has told of each side, for the later stages and for
// stacks that join it.
static bool s_asked[combatManager::NUM_SIDES];
static GuardForce s_force[combatManager::NUM_SIDES];
static char s_officerInfo[48];

void clearDefense()
{
    memset(s_asked,0,sizeof(s_asked));
}

static void guardStack(army& actor,GuardForce& e,int stage)
{
    if (actor.numTroops<=0 || unsigned(actor.armyType)>=kNumCreatureAndSiegeWeaponTypes)
        return;
    TCreatureTypeTraits& t=actor.sMonInfo;
    e.stage=stage;
    e.unit=actor.armyType;
    e.original=actor.origPos;
    e.tier=t.level;
    e.faction=t.townType;
    e.health=t.hitPoints;
    e.shooter=actor.Is(creatureShootingArmy);
    e.living=actor.Is(creatureAlive);
    e.summoned=actor.Is(creatureSummoned);
    GuardForceResult r={0};
    r.extra=-1;
    r.captain.spell=r.captain.additional=-1;
    // At placement each bank stack already has its copy of CO-4.
    // Only the presence of a charge is needed. A retained cast count
    // can exceed one on a creature or a borrowed hero's Commander.
    const bool caster=(stage==stagePlaced || stage==stageJoined) && e.side==1 && t.m_numSpells>0;
    r.spell=caster ? commanderSpell(actor) : -1;
    if (caster)
        r.casts=1;
    r.health=e.health;
    if (!emit(e,r) || r.health<1)
        return;
    if (r.commander) {
        const CommanderStatsResult& s=r.captain;
        if (stage!=stageSetup || !e.neutral || e.side!=1 || e.summoned ||
            e.unit<eCreatureCommanderDefender || !commanderUnit(e.unit) ||
            !s.hp || !s.speed || s.low>s.high)
            return;
        t.attackSkill=s.attack;
        t.defenseSkill=s.defense;
        t.damageLowBound=s.low;
        t.damageHighBound=s.high;
        t.speed=actor.origSpeed=s.speed;
        t.hitPoints=actor.origHitPoints=s.hp;
        if (*r.info) {
            strncpy(s_officerInfo,r.info,sizeof(s_officerInfo)-1);
            t.special_ability=s_officerInfo;
        }
        guardOfficer(actor,r.abilities,s);
    } else {
        if (caster && !r.casts)
            t.m_numSpells=0;
        if (r.rank)
            guardRank(actor,r.rank,r.exact!=0);
        t.attackSkill+=r.attack;
        t.defenseSkill+=r.defense;
        t.speed+=r.speed;
        actor.origSpeed+=r.speed;
        int health=r.health-e.health+t.hitPoints/15*r.fifteenths;
        t.hitPoints+=health;
        actor.origHitPoints+=health;
    }
    for (int i=0; i<2; ++i)
        if (r.percent[i]) {
            __int64 grown=__int64(t.hitPoints)*(100+r.percent[i])/100;
            int health=grown>INT_MAX ? INT_MAX : int(grown);
            actor.origHitPoints+=health-t.hitPoints;
            t.hitPoints=health;
        }
    if (r.mind) t.attributes|=creatureImmuneToMindSpells;
    if (r.fire) t.attributes|=creatureImmuneToFireSpells;
    if (r.bless)
        actor.SetSpellInfluence(eSpellBless,100,eMasteryExpert,NULL);
    if (r.precision)
        actor.SetSpellInfluence(eSpellPrecision,100,eMasteryExpert,NULL);
    if (r.extra>=0)
        actor.SetSpellInfluence(r.extra,100,TSkillMastery(r.mastery),NULL);
}

void joinDefense(army& actor)
{
    forgetRank(actor);
    if (actor.group==1 && s_asked[1] && s_force[1].neutral) {
        applyGuardOfficer(actor);
        guardStack(actor,s_force[1],stageJoined);
    }
}

void guardBattle(combatManager& battle,const type_point& p)
{
    if (!handles(onGuardForce) || unsigned(p.x)>=MAP_WIDTH || unsigned(p.y)>=MAP_HEIGHT ||
        unsigned(p.z)>=gpGame->GetNumMapLevels())
        return;
    const NewmapCell* c=gpGame->worldMap.cell(p.x,p.y,p.z);
    GuardForce e={gpGame->get_current_turn(),gpGame->sSetup.difficulty,
        battle.Heroes[0] ? battle.Heroes[0]->Level : 1,
        battle.combatTown ? TOWN : c->type,c->objectIndex};
    challenge(e.options);
    e.human=battle.IsHuman[0] || battle.IsHuman[1];
    e.attacker=battle.Heroes[0] && battle.IsHuman[0];
    for (int side=0; side<2; ++side) {
        e.side=side;
        // The temporary leader has no player and leaves the band neutral.
        const hero* lead=battle.Heroes[1];
        e.leader=side==1 && lead && randomLeader();
        e.owned=battle.iPlayer[side]>=0;
        e.neutral=side==1 && (!lead || e.leader) && guardEncounter(battle,*c);
        e.ai=e.owned && !battle.IsHuman[side];
        if (!e.neutral && !e.ai)
            continue;
        for (int i=0; i<battle.numArmies[side]; ++i)
            guardStack(battle.Armies[side][i],e,stageSetup);
        if (side==1 && e.neutral)
            for (int j=0; j<battle.numArmies[side]; ++j)
                applyGuardOfficer(battle.Armies[side][j]);
        s_force[side]=e;
        s_asked[side]=true;
    }
}

static void guardSides(combatManager& battle,bool owned,int stage)
{
    for (int side=0; side<combatManager::NUM_SIDES; ++side)
        for (int i=0; s_asked[side] && !s_force[side].owned==!owned && i<battle.numArmies[side]; ++i)
            guardStack(battle.Armies[side][i],s_force[side],stage);
}

void guardsPlaced(combatManager& battle)
{
    guardSides(battle,false,stagePlaced);
}

void rivalsPlaced(combatManager& battle)
{
    guardSides(battle,true,stagePlaced);
}

void rivalsRound(combatManager& battle)
{
    guardSides(battle,true,stageRound);
}

} // namespace Era
