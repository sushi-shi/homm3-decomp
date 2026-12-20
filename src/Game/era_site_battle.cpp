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
#include "era_site_battle.h"
#include "army.h"
#include "cmbtmgr.h"
#include "combatwindow.h"
#include "path.h"
#include "advmgr.h"
#include "spelldefs.h"
#include "bridge.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>

namespace Era {

struct LandmarkBattle {
    SiteBattle scene;
    SiteBattleResult start;
    int round;
};
static LandmarkBattle* s_battle;

bool siteFight(hero* who,const type_point& point,const Visit& e,const VisitResult& r)
{
    if (!gpAdvManager || !unitAvailable(r.enemy) || !r.quantity || !who->heroArmy.HasCreatures())
        return false;
    armyGroup enemy;
    enemy.Initialize();
    enemy.Add(r.enemy,r.quantity,0);
    LandmarkBattle encounter = {0};
    encounter.scene.site = e.site;
    encounter.scene.level = who->Level;
    encounter.scene.severity = r.severity;
    encounter.scene.human = e.human;
    encounter.scene.expanded = e.expanded;
    encounter.start.terrain = encounter.start.weaken = -1;
    encounter.round = -1;
    LandmarkBattle* previous = s_battle;
    s_battle = handles(onSiteBattle) && emit(encounter.scene,encounter.start) && r.severity ? &encounter : NULL;
    int winner = gpAdvManager->DoCombat(point,who,&who->heroArmy,-1,NULL,NULL,&enemy,-1,true,false);
    s_battle = previous;
    return winner==COMBAT_WINNER_LEFT && who->playerOwner==e.player;
}

int arenaTerrain(int current)
{
    return s_battle && s_battle->start.terrain>=0 ? s_battle->start.terrain : current;
}

bool skipTactics()
{
    return s_battle && s_battle->start.noTactics;
}

int arenaObstacle(int index,int& hex)
{
    if (!s_battle || unsigned(index)>=30 || !s_battle->start.walls[index].hex)
        return -1;
    const Obstacle& wall = s_battle->start.walls[index];
    hex = wall.hex;
    return wall.id;
}

static void reinforcements(combatManager& b,const SiteBattleResult& r)
{
    for (int i=0; i<15 && b.numArmies[1]<combatManager::MAX_COMBAT_ARMIES; ++i) {
        const GuardHex& stack = r.stacks[i];
        int hex = stack.hex;
        if (!stack.count || !unitAvailable(stack.unit) || !combatManager::ValidHex(hex) ||
            combatManager::InInvisibleColumn(hex) || b.cell[hex].HasArmy())
            continue;
        if (r.clear && b.cell[hex].obstacleIndex>=0)
            b.RemoveObstacle(b.cell[hex].obstacleIndex);
        if (b.HexIsBlocked(hex))
            continue;
        if ((akCreatureTypeTraits[stack.unit].attributes & creatureDoubleWide) &&
            (combatManager::InInvisibleColumn(hex+1) || b.cell[hex+1].HasArmy() || b.HexIsBlocked(hex+1)))
            continue;
        b.AddArmy(1,stack.unit,stack.count,hex,0,r.clear);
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
    e.roll = SRandom(0,65535);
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
    for (int i=0; i<3 && r.waves[i]; ++i) {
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
