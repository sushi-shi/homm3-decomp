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
#include "era_garrison.h"
#include "era_creatures.h"
#include "era_site_battle.h"
#include "army.h"
#include "cmbtmgr.h"
#include "combatwindow.h"
#include "path.h"
#include "advmgr.h"
#include "spelldefs.h"
#include "bridge.h"
#include "encounter.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>

namespace Era {

static LandmarkBattle* s_battle;

LandmarkBattle::LandmarkBattle(hero& who,const Visit& e,const VisitResult& r,armyGroup& enemy)
    : previous(s_battle), round(-1)
{
    enemy.Initialize();
    memset(&scene,0,sizeof(scene));
    memset(&start,0,sizeof(start));
    scene.site = e.site;
    scene.level = who.Level;
    scene.severity = r.severity;
    scene.human = e.human;
    scene.expanded = e.expanded;
    start.terrain = start.weaken = -1;
    s_battle = handles(onSiteBattle) && emit(scene,start) && r.severity ? this : NULL;
    if (s_battle && start.spread) {
        for (int slot=0; slot<7; ++slot) {
            int amount = r.quantity/7;
            if (start.mirror && who.heroArmy.armies[slot]>=0)
                amount = who.heroArmy.numTroops[slot];
            enemy.Add(TCreatureType(r.enemy),amount>0 ? amount : 1,slot);
        }
    } else
        enemy.Add(TCreatureType(r.enemy),r.quantity,0);
}

LandmarkBattle::~LandmarkBattle()
{
    s_battle = previous;
}

bool siteFight(hero* who,const type_point& point,const Visit& e,const VisitResult& r)
{
    if (!gpAdvManager || !unitAvailable(r.enemy) || !r.quantity || !who->heroArmy.HasCreatures())
        return false;
    armyGroup enemy;
    LandmarkBattle encounter(*who,e,r,enemy);
    int winner = gpAdvManager->DoCombat(point,who,&who->heroArmy,-1,NULL,NULL,&enemy,-1,true,false);
    return winner==COMBAT_WINNER_LEFT && who->playerOwner==e.player;
}

int arenaTerrain(int current)
{
    return s_battle && s_battle->start.terrain>=0 ? s_battle->start.terrain : current;
}

bool skipTactics()
{
    return defendingPass() || (s_battle && s_battle->start.noTactics);
}

bool skipMachines()
{
    return s_battle && s_battle->start.noMachines;
}

int siteHex(int side,int slot,int fallback)
{
    if (!s_battle || unsigned(side)>1 || unsigned(slot)>=7)
        return fallback;
    int hex=s_battle->start.start[side*7+slot];
    return hex && combatManager::ValidHex(hex) && !combatManager::InInvisibleColumn(hex) ? hex : fallback;
}

int hazard(int index,int& hex)
{
    if (passMine(index,hex))
        return 3;
    if (!s_battle || unsigned(index)>=30)
        return 0;
    hex = index<20 ? s_battle->start.flames[index] : s_battle->start.sand[index-20];
    return !hex ? 0 : (index<20 ? 1 : 2);
}

int arenaObstacle(int index,int& hex)
{
    if (defendingPass())
        return passObstacle(index,hex);
    if (!s_battle || unsigned(index)>=90 || !s_battle->start.walls[index].hex)
        return -1;
    const Obstacle& wall = s_battle->start.walls[index];
    hex = wall.hex;
    return wall.id;
}

static bool available(const combatManager& battle, int hex)
{
    return combatManager::ValidHex(hex) && !combatManager::InInvisibleColumn(hex) &&
        !battle.cell[hex].HasArmy() && battle.cell[hex].obstacleIndex < 0 && !battle.HexIsBlocked(hex);
}

static bool fits(const combatManager& battle, int hex, int second)
{
    return available(battle,hex) && (!second || available(battle,hex+second));
}

int summonPosition(const combatManager& battle,int proposed,int side,int unit,int distance)
{
    if (!combatManager::ValidHex(proposed) || unsigned(side)>1 || !unitAvailable(unit))
        return -1;
    const int second=(akCreatureTypeTraits[unit].attributes & creatureDoubleWide) ? (side ? -1 : 1) : 0;
    if (fits(battle,proposed,second))
        return proposed;

    // WOG_GetValidPositionForStack retains x,y beyond the edges of the
    // board. In 2.306 the first step is direction 3 (increasing y).
    //         5 0
    //        4 @ 1
    //         3 2
    int x=proposed%17, y=proposed/17;
    for (int d=1; d<=distance && d<=19; ++d) {
        int candidates[6*19], count=0;
        for (int i=0; i<6*d; ++i) {
            int dir=i ? i/d : 3;
            if (dir==1 || dir==4)
                x+=dir==1 ? 1 : -1;
            else {
                x+=(dir<=2 ? 1 : 0)-(y&1);
                y+=(dir==0 || dir==5) ? -1 : 1;
            }
            if (unsigned(x)<17 && unsigned(y)<11 && fits(battle,x+17*y,second))
                candidates[count++]=x+17*y;
        }
        if (count)
            return candidates[Random(0,count-1)];
    }
    return -1;
}

static void reinforcements(combatManager& b,const SiteBattleResult& r)
{
    for (int i=0; i<15; ++i) {
        const GuardHex& stack = r.stacks[i];
        int side=stack.ally ? 0 : 1;
        if (b.numArmies[side]>=combatManager::MAX_COMBAT_ARMIES)
            continue;
        int hex = stack.hex;
        if (!stack.count || !unitAvailable(stack.unit) || !combatManager::ValidHex(hex))
            continue;
        if (r.clear && b.cell[hex].obstacleIndex>=0)
            b.RemoveObstacle(b.cell[hex].obstacleIndex);
        hex=summonPosition(b,hex,side,stack.unit,s_battle->scene.site==57 && !stack.ally ? 19 : 0);
        if (hex>=0)
            b.AddArmy(ECombatSide(side),TCreatureType(stack.unit),stack.count,hex,0,r.clear);
    }
}

void deploySite(combatManager& battle)
{
    if (!s_battle || !battle.numArmies[1])
        return;
    s_battle->round = -1;
    const SiteBattleResult& r = s_battle->start;
    army& king = battle.Armies[1][0];
    TCreatureTypeTraits& t = king.sMonInfo;
    if (r.hp) king.origHitPoints=t.hitPoints=r.hp;
    if (r.speed) king.origSpeed=t.speed=r.speed;
    if (r.counters) king.retaliationCount=r.counters;
    t.attackSkill += r.bonus;
    t.defenseSkill += r.bonus;
    t.damageLowBound += r.bonus;
    t.damageHighBound += r.bonus;
    if (r.twice) t.attributes |= creatureTwoAttacks;
    if (r.flying) t.attributes |= creatureFlyingArmy;
    if (r.melee) t.attributes |= creatureNoMeleePenalty;
    if (r.freeAttack) t.attributes |= creatureFreeAttack;
    if (r.adjacent) t.attributes |= creatureMultiHeaded;
    if (r.fire) t.attributes |= creatureImmuneToFireSpells;
    reinforcements(battle,r);
}

static int casterFor(combatManager& b,int unit)
{
    if (!unitAvailable(unit))
        return -1;
    for (int i=b.numArmies[1]-1; i>=0; --i) {
        const army& stack=b.Armies[1][i];
        if (stack.armyType==unit && stack.numTroops>0)
            return i;
    }
    return -1;
}

void siteRound(combatManager& b)
{
    defendPass(b);
    if (!s_battle || b.InPlacementPhase || !b.numArmies[1] || b.turn_number<1)
        return;
    if (s_battle->start.counters)
        b.Armies[1][0].retaliationCount=s_battle->start.counters;
    SiteBattle e=s_battle->scene;
    e.stage=1;
    e.round=b.turn_number-1;
    SiteBattleResult r={0};
    r.protect=r.volley=r.weaken=r.terrain=-1;
    if (!emit(e,r))
        return;
    int i;
    for (i=0; i<b.numArmies[0]; ++i) {
        army& a=b.Armies[0][i];
        if (a.numTroops<1 || !unitAvailable(a.armyType))
            continue;
        if (r.stone)
            a.SetSpellInfluence(eSpellStoneGaze,r.stone,eMasteryNone,NULL);
        if (r.poison && a.Is(creatureAlive))
            a.SetSpellInfluence(eSpellPoison,r.poison,eMasteryExpert,NULL);
    }
    for (i=0; i<3; ++i) {
        int hex=r.remove[i];
        if (hex && b.ValidHex(hex) && b.cell[hex].obstacleIndex>=0)
            b.RemoveObstacle(b.cell[hex].obstacleIndex);
    }
    reinforcements(b,r);
    int protect=casterFor(b,r.protect);
    if (protect>=0)
        b.Armies[1][protect].SetSpellInfluence(eSpellAntiMagic,3,eMasteryExpert,NULL);
    int caster=casterFor(b,r.volley);
    if (caster<0)
        return;
    const ECombatSide side=b.currControl,group=b.currArmyGroup;
    int index=b.currArmyIndex;
    b.currControl=b.currArmyGroup=COMBAT_DEFENDER;
    b.currArmyIndex=caster;
    for (i=0; i<20 && r.flames[i]; ++i) {
        int anchor=r.flames[i];
        int above=anchor-16-((anchor/17)%2);
        if (b.ValidHex(above) && b.ValidHex(anchor) && !b.HexIsBlocked(anchor) &&
            !b.HexIsBlocked(above) && !b.cell[anchor].HasArmy() && !b.cell[above].HasArmy() &&
            b.cell[anchor].obstacleIndex<0 && b.cell[above].obstacleIndex<0)
            b.CastSpell(eSpellFireWall,anchor,combatManager::eCasterCreature,-1,eMasteryBasic,1);
    }
    if (!r.flames[0])
        for (i=0; i<b.numArmies[0]; ++i) {
            army& target=b.Armies[0][i];
            if (target.numTroops>0 && b.Armies[1][caster].numTroops>0)
                b.CastSpell(eSpellMagicBolt,target.gridIndex,combatManager::eCasterCreature,-1,eMasteryBasic,1);
        }
    b.currControl=side;
    b.currArmyGroup=group;
    b.currArmyIndex=index;
}

void siteAction(combatManager& b,army* actor)
{
    if (!s_battle || !actor || actor->numTroops<=0 || b.InPlacementPhase ||
        b.giNextAction==COMBAT_ACTION_CAST_SPELL || !b.numArmies[1])
        return;
    SiteBattle e = s_battle->scene;
    e.stage = 2;
    e.round = b.turn_number>0 ? b.turn_number-1 : 0;
    e.side = actor->group;
    e.index = actor->index;
    switch (b.giNextAction) {
    case COMBAT_ACTION_ARMY_MOVE: e.action=1; break;
    case COMBAT_ACTION_ARMY_MELEE_ATTACK: e.action=2; break;
    case COMBAT_ACTION_ARMY_SHOOT_ATTACK: e.action=3; break;
    case COMBAT_ACTION_ARMY_DEFENSE: e.action=4; break;
    }
    e.roll = roll16();
    SiteBattleResult r = {0};
    r.weaken = r.terrain = -1;
    if (!emit(e,r))
        return;
    if (r.ward) {
        if (!actor->get_spell_time(eSpellFireShield))
            actor->SetSpellInfluence(eSpellFireShield,r.power,eMasteryBasic,NULL);
        if (!actor->get_spell_time(eSpellCounterstroke))
            actor->SetSpellInfluence(eSpellCounterstroke,r.power,eMasteryBasic,NULL);
    }
    if (r.weaken>=0 && b.SpellCastWorks(SpellID(r.weaken),1,actor,false,combatManager::eCasterCreature))
        actor->SetSpellInfluence(r.weaken,r.power,eMasteryBasic,NULL);
    if (!r.waves[0])
        return;
    int i;
    for (i=0; i<3 && r.waves[i]; ++i) {
        TSkillMastery school = r.waves[i]>3 ? eMasteryExpert : TSkillMastery(r.waves[i]);
        b.CastSpell(eSpellDeathRipple,actor->gridIndex,combatManager::eCasterCreature,-1,school,r.waves[i]);
    }
    if (s_battle->round!=e.round) {
        s_battle->round=e.round;
        reinforcements(b,r);
    }
    if (r.age)
        for (i=0; i<b.numArmies[0]; ++i) {
            army& target=b.Armies[0][i];
            if (target.numTroops>0 && target.Is(creatureAlive) && !target.get_spell_time(eSpellAge))
                target.SetSpellInfluence(eSpellAge,5,eMasteryExpert,NULL);
        }
}
} // namespace Era
