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
#include "era_battle_hooks.h"
#include "era_rounds.h"
#include "era_deploy.h"
#include "era_actions.h"
#include "era_cave.h"
#include "era_strikes.h"
#include "era_actor.h"
#include "era_creatures.h"
#include "era_mastery.h"
#include "era_site_battle.h"
#include "era_rule_sites.h"
#include "era_field.h"
#include "era_training.h"
#include "army.h"
#include "cmbtmgr.h"
#include "combatwindow.h"
#include "path.h"
#include "advmgr.h"
#include "soundmgr.h"
#include "spelldefs.h"
#include "bridge.h"
#include "encounter.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>

namespace Era {

enum { FieldSlots = combatManager::MAX_COMBAT_ARMIES + 1 };

LandmarkBattle* LandmarkBattle::s_frame;

LandmarkBattle* LandmarkBattle::enter()
{
    LandmarkBattle* outer = s_frame;
    if (outer) {
        if (outer->m_claimed)
            s_frame = NULL;
        else
            outer->m_claimed = true;
    }
    return outer;
}

void LandmarkBattle::leave(LandmarkBattle* frame)
{
    s_frame = frame;
}

LandmarkBattle* LandmarkBattle::site()
{
    return s_frame && s_frame->scene.site >= 0 ? s_frame : NULL;
}

RescueTroops* LandmarkBattle::rescue()
{
    return s_frame ? s_frame->m_rescue : NULL;
}

void LandmarkBattle::retry()
{
    if (!s_frame)
        return;
    s_frame->helped = false;
    s_frame->championGeneration = 0;
    RescueTroops* plan = rescue();
    if (plan) {
        plan->left = plan->generation = 0;
        plan->slot = -1;
    }
}

LandmarkBattle::LandmarkBattle(RescueTroops* plan)
    : previous(s_frame), m_rescue(plan), m_claimed(false), m_enemy(NULL), title(""), championGeneration(0), helped(false)
{
    scene.site = -1;
    s_frame = this;
}

LandmarkBattle::LandmarkBattle(hero& who,const Visit& e,const VisitResult& r,armyGroup& enemy)
    : previous(s_frame), m_rescue(NULL), m_claimed(false), m_enemy(&enemy), title(""), championGeneration(0), helped(false)
{
    enemy.Initialize();
    memset(&scene,0,sizeof(scene));
    memset(&start,0,sizeof(start));
    scene.site = e.site;
    scene.attach = e.attach;
    scene.level = who.Level;
    scene.severity = r.severity;
    scene.human = e.human;
    scene.expanded = e.expanded;
    scene.seed = e.seed;
    scene.place[0] = e.x;
    scene.place[1] = e.y;
    scene.place[2] = e.z;
    s_frame = this;
    if (!r.severity)
        scene.site = -1;
    else {
        BattleDeploy plan = {0};
        siteDeployment(plan);
        plan.enemy = r.enemy;
        plan.enemies = r.quantity;
        plan.side = 0;
        plan.hero = who.id;
        plan.level = who.Level;
        plan.human[0] = e.human;
        for (int i = 0; i < 7; ++i) {
            DeploySlot& slot = plan.slots[i];
            slot.unit = who.heroArmy.armies[i];
            slot.count = slot.unit < 0 ? 0 : max(0, who.heroArmy.numTroops[i]);
        }
        planArena(plan);
        start = plan.terrain;
    }
    bool spread = false;
    for (int slot = 0; slot < 7; ++slot)
        if (start.guards[slot]) {
            enemy.Add(TCreatureType(r.enemy), start.guards[slot], slot);
            spread = true;
        }
    if (!spread)
        enemy.Add(TCreatureType(r.enemy), r.quantity, 0);
}

LandmarkBattle::~LandmarkBattle()
{
    s_frame = previous;
}

bool siteFight(hero* who,const type_point& point,Visit& e,const VisitResult& r)
{
    if (!gpAdvManager || !unitAvailable(r.enemy) || !r.quantity || !who->heroArmy.HasCreatures())
        return false;
    armyGroup enemy;
    LandmarkBattle encounter(*who,e,r,enemy);
    // challenge resolves only an eligible fight choice bound to this site.
    if (r.command[0]) {
        const bool won = Rules::challenge(*who,point,e.human != 0,r.command,r.enemy,r.quantity);
        e.helped = encounter.helped;
        return won;
    }
    // The fight command splits the monsters like those that wait on the map.
    int count = r.quantity;
    const int winner = gpAdvManager->CombatMonsterEvent(who,TCreatureType(r.enemy),&count,gpGame->get_cell(point),
        point,eCreatureNone,0,0,eCreatureNone,0,0);
    e.helped = encounter.helped;
    return winner==COMBAT_WINNER_LEFT && who->playerOwner==e.player;
}

// A prepared battlefield puts its own troops in the place of those the fight command split.
void spreadGuards(armyGroup& guards)
{
    LandmarkBattle* field = LandmarkBattle::site();
    if (field)
        for (int i = 0; i < 7; ++i)
            if (field->start.guards[i]) {
                guards = *field->m_enemy;
                return;
            }
}

bool cavernFight()
{
    LandmarkBattle* field = LandmarkBattle::site();
    return field && field->start.cavern;
}

const char* arenaPicture(const char* standard)
{
    return cavernFight() ? "CmBkSub.pcx" : standard;
}

bool siteFog()
{
    LandmarkBattle* field = LandmarkBattle::site();
    return field && field->start.fog;
}

// WoG's shared name lookup at 0x767BF6 covers both a spell announcement
// and the number of creatures summoned when there is no casting hero.
const char* casterTitle(const hero* caster)
{
    LandmarkBattle* field = LandmarkBattle::site();
    return caster ? caster->name : (field ? field->title : "");
}

bool skipTactics(const hero* leader)
{
    LandmarkBattle* field = LandmarkBattle::site();
    // At 0x462847 WoG tests the stronger hero's switch even for the
    // computer and in quick combat, before the game's human-only test.
    return fieldWithoutTactics() || (field && field->start.noTactics)
        || (plugins() && leader && !(leader->formation & hero::PlacementFormation));
}

bool skipMachines()
{
    LandmarkBattle* field = LandmarkBattle::site();
    return field && field->start.noMachines;
}

void siteDeployment(BattleDeploy& e)
{
    LandmarkBattle* field = LandmarkBattle::site();
    e.site = field ? field->scene.site : -1;
    e.attach = field ? field->scene.attach : SiteAttachNone;
    e.severity = field ? field->scene.severity : 0;
    if (field)
        e.terrain = field->start;
}

int arenaObstacle(int index,int& hex)
{
    LandmarkBattle* field = LandmarkBattle::site();
    if (!field || unsigned(index)>=90 || !field->start.walls[index].hex)
        return -1;
    const Obstacle& wall = field->start.walls[index];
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

bool validReinforcements(const GuardHex* stacks)
{
    for (int i = 0; i < 15; ++i) {
        const GuardHex& stack = stacks[i];
        if (!stack.count) {
            if (stack.hex || stack.unit || stack.ally)
                return false;
        } else if (!unitAvailable(stack.unit) || combatManager::InInvisibleColumn(stack.hex))
            return false;
    }
    return true;
}

static int reinforcements(combatManager& b,const GuardHex* stacks,bool clear,bool initial,int radius)
{
    LandmarkBattle* field = LandmarkBattle::site();
    // 8 wog:242-244. Clear the four Lich positions and redraw the
    // battlefield once, before the first of the new stacks appears.
    if (clear) {
        for (int j=0; j<15; ++j) {
            const int hex=stacks[j].hex;
            if (stacks[j].count && b.ValidHex(hex) && b.cell[hex].obstacleIndex>=0)
                b.RemoveObstacle(b.cell[hex].obstacleIndex);
        }
        b.PowEffect(eSpellEffectNone,0);
    }
    int arrived=0;
    for (int i=0; i<15; ++i) {
        const GuardHex& stack = stacks[i];
        int side=stack.ally ? 0 : 1;
        int hex = stack.hex;
        if (!stack.count || !unitAvailable(stack.unit) || !combatManager::ValidHex(hex))
            continue;
        // Check the entire footprint, including a wide stack's second
        // cell. Late waves may find another army at their original exit.
        hex = summonPosition(b, hex, side, stack.unit, radius);
        if (hex>=0 && b.AddArmy(ECombatSide(side),TCreatureType(stack.unit),stack.count,hex,0,!initial)) {
            ++arrived;
            if (field && stack.ally)
                field->helped = true;
        }
    }
    return arrived;
}

static bool championSlot(LandmarkBattle& field, const army& stack)
{
    const BattleChampion& c = field.start.champion;
    if (stack.armyType != c.unit || stack.group * FieldSlots + stack.index != c.slot)
        return false;
    const int generation = stackGeneration(stack);
    if (!field.championGeneration)
        field.championGeneration = generation;
    return generation && generation == field.championGeneration;
}

void deploySite(combatManager& battle)
{
    LandmarkBattle* field = LandmarkBattle::site();
    if (!field || !battle.numArmies[1])
        return;
    const BattleChampion& c = field->start.champion;
    const int side = c.slot / FieldSlots;
    const int index = c.slot % FieldSlots;
    army& leader = battle.Armies[side][index];
    if (index < battle.numArmies[side] && championSlot(*field, leader)) {
        TCreatureTypeTraits& t = leader.sMonInfo;
        if (c.hp)
            leader.origHitPoints = t.hitPoints = c.hp;
        if (c.speed)
            t.speed = c.speed;
        t.attackSkill += c.bonus;
        t.defenseSkill += c.bonus;
        t.damageLowBound += c.bonus;
        t.damageHighBound += c.bonus;
        if (c.twice) t.attributes |= creatureTwoAttacks;
        if (c.flying) t.attributes |= creatureFlyingArmy;
        if (c.melee) t.attributes |= creatureNoMeleePenalty;
        if (c.freeAttack) t.attributes |= creatureFreeAttack;
        if (c.adjacent) t.attributes |= creatureMultiHeaded;
        if (c.fire) t.attributes |= creatureImmuneToFireSpells;
    }
    addSiteTroops(battle, false);
}

// Guards and traps are separate from the ordinary army formation. A site
// can wait until all placements finish before adding its first wave.
void placeArrivals(combatManager& battle, const BattleArrivals& plan)
{
    reinforcements(battle, plan.stacks, false, true, plan.radius);
    if (!battle.numArmies[1])
        return;
    army& first = battle.Armies[1][0];
    int i;
    for (i = 0; i < 20; ++i)
        if (plan.mines[i])
            layTrap(battle, &first, eSpellLandMine, plan.mines[i], false);
    for (i = 0; i < 10; ++i)
        if (plan.sand[i])
            layTrap(battle, &first, eSpellQuicksand, plan.sand[i], false);
}

// The round starts as soon as the first stack resets. The King's own
// reset can come later, so supply this when that stack refreshes its count.
int siteRetaliations(const army& stack)
{
    LandmarkBattle* field = LandmarkBattle::site();
    if (field && field->start.champion.counters && championSlot(*field, stack))
        return field->start.champion.counters;
    return 0;
}

namespace {
enum SceneOp {
    NoEffect = SceneEffectOpNone, TakeTurn = SceneEffectOpActivate, Influence = SceneEffectOpInfluence,
    Cast = SceneEffectOpCast, Attempt = SceneEffectOpAttempt, Ground = SceneEffectOpGround
};
enum SceneTiming {
    AfterEffects = ScenePlanTimingAfter, BeforeArrivals = ScenePlanTimingBefore, OnArrival = ScenePlanTimingArrival
};

bool sceneStage(const BattleAction& e)
{
    return !e.battle.placement && (e.stage == EnvironmentRound ||
        ((e.stage == ResolveOrder || e.stage == BeforeOrder || e.stage == AfterOrder) && e.actor.count &&
         e.order != COMBAT_ACTION_CAST_SPELL));
}

army* member(combatManager& b, const BattleScene& scene, int index)
{
    const SceneMember& seen = scene.members[index];
    const int side = index / FieldSlots, slot = index % FieldSlots;
    if (!seen.generation || slot >= b.numArmies[side])
        return NULL;
    army& stack = b.Armies[side][slot];
    return stack.numTroops > 0 && stack.armyType == seen.unit &&
           stackGeneration(stack) == seen.generation ? &stack : NULL;
}

bool canCast(int spell)
{
    // Single-target damage, global damage and ordinary buffs or curses.
    // Spells requiring a corpse, a destination or a sacrifice need another
    // kind of request. None of those inputs are implicit here.
    return (spell >= eSpellMagicBolt && spell <= eSpellDecay) ||
           (spell >= eSpellDeathRipple && spell <= eSpellAntiMagic) ||
           (spell >= eSpellBless && spell <= eSpellBlind);
}

// These buffs have a duration and can be applied directly. Other
// spells may need a caster, a victim or a destination on the field.
bool groupSpell(int spell)
{
    return (spell >= eSpellShield && spell <= eSpellProtectionFromEarth) ||
        spell == eSpellBless || spell == eSpellBloodLust || spell == eSpellPrecision ||
        spell == eSpellToughSkin || spell == eSpellPrayer || spell == eSpellMirth ||
        spell == eSpellFortune || spell == eSpellTailWind || spell == eSpellSlayer ||
        spell == eSpellCounterstroke;
}

bool validGroup(combatManager& b, const BattleScene& scene, int side, const SceneGroup& group)
{
    int i;
    for (i = 0; i < 4; ++i) {
        const BattleSpell& spell = group.spells[i];
        if (!spell.spell && !spell.rank && !spell.power)
            continue;
        if (!spell.power || spell.power > 255 || !groupSpell(spell.spell))
            return false;
    }
    for (i = 0; i < FieldSlots; ++i) {
        if (!group.units[i]) {
            if (group.health[i])
                return false;
            continue;
        }
        const army* stack = member(b, scene, side * FieldSlots + i);
        if (!stack || stack->sMonInfo.attackSkill > INT_MAX - group.attack ||
            stack->sMonInfo.defenseSkill > INT_MAX - group.defense ||
            stack->sMonInfo.speed > INT_MAX - group.speed ||
            stack->origSpeed > INT_MAX - group.speed)
            return false;
        if (group.health[i] && (group.health[i] < stack->sMonInfo.hitPoints ||
            stack->sMonInfo.hitPoints != scene.members[side * FieldSlots + i].health))
            return false;
    }
    return true;
}

bool validSpellOrder(combatManager& b, const BattleAction& e, const ScenePlan& plan)
{
    const int side = e.battle.controller;
    if (e.battle.placement || unsigned(side) > 1 || side != b.currControl ||
        e.order != COMBAT_ACTION_CAST_SPELL || !b.Heroes[side] ||
        b.Heroes[side]->id != (side ? e.defender : e.attacker))
        return false;
    if (e.stage == SpentHeroSpell)
        return plan.refresh && e.scene.spent && b.bSpellsCast[side];
    if (!combatManager::ValidHex(e.battle.hex) || e.spell < eSpellMagicBolt || e.spell > eSpellDecay ||
        b.Heroes[side]->mana != e.scene.mana || e.scene.mana > SHRT_MAX - plan.loan)
        return false;
    bool any = false;
    for (int i = 0; i < FieldSlots; ++i) {
        if (!plan.echo[i])
            continue;
        const army* stack = member(b, e.scene, (1 - side) * FieldSlots + i);
        if (!stack || !combatManager::ValidHex(stack->gridIndex) ||
            stack == b.cell[e.battle.hex].get_army())
            return false;
        any = true;
    }
    return any;
}

bool validEffect(combatManager& b, const BattleAction& e, const SceneEffect& effect)
{
    const int spell = effect.spell;
    if (effect.op == TakeTurn)
        return e.stage == EnvironmentRound && !effect.source && !effect.hex && !spell &&
               !effect.power && !effect.rank && member(b, e.scene, effect.target);
    if (!effect.power)
        return false;
    if (effect.op == Influence)
        return !effect.source && !effect.hex && member(b, e.scene, effect.target) &&
               (spell == eSpellAntiMagic || spell == eSpellStoneGaze ||
                spell == eSpellPoison || spell == eSpellAge);
    if (!member(b, e.scene, effect.source))
        return false;
    if (effect.op == Ground)
        return !effect.target && !combatManager::InInvisibleColumn(effect.hex) &&
            (spell == eSpellRemoveObstacle || spell == eSpellFireWall);
    army* target = member(b, e.scene, effect.target);
    return !effect.hex && canCast(spell) && target && combatManager::ValidHex(target->gridIndex);
}

// A freshly created wall cannot share cells with a blocking obstacle,
// an occupied hex or another wall. Advanced adds the third row.
//     c
//    b
//     a
bool clearWall(const combatManager& b, int anchor, int rank)
{
    return available(b, anchor) &&
        available(b, anchor - 16 - ((anchor / COMBAT_GRID_ROW_STRIDE) & 1)) &&
        (rank < eMasteryAdvanced || available(b, anchor - 2 * COMBAT_GRID_ROW_STRIDE));
}

bool onField(combatManager& b, const BattleMemory& cells, const MemoryActor& map)
{
    return cells.sameAttempt() && map.current() && gpCombatManager == &b && !b.bBattleOver;
}

void grantGroup(combatManager& b, const BattleScene& scene, int side, const SceneGroup& group,
                const BattleMemory& cells, const MemoryActor& map)
{
    for (int i = 0; i < FieldSlots; ++i) {
        if (!group.units[i])
            continue;
        const int index = side * FieldSlots + i;
        for (int k = 0; k < 4; ++k) {
            const BattleSpell& spell = group.spells[k];
            if (!spell.spell)
                continue;
            if (!onField(b, cells, map))
                return;
            army* target = member(b, scene, index);
            if (target)
                target->SetSpellInfluence(spell.spell, spell.power, TSkillMastery(spell.rank), NULL);
        }
        if (!onField(b, cells, map))
            return;
        army* target = member(b, scene, index);
        if (!target)
            continue;
        TCreatureTypeTraits& t = target->sMonInfo;
        if (group.health[i])
            target->origHitPoints = t.hitPoints = group.health[i];
        t.attackSkill += group.attack;
        t.defenseSkill += group.defense;
        t.speed += group.speed;
        target->origSpeed += group.speed;
    }
}

// Extra targets receive ordinary hero spells in physical slot order.
// They must use the hero's actual mastery and spend the temporary mana
// one cast at a time, including against a resistant creature.
void castEchoes(combatManager& b, const BattleAction& e, const ScenePlan& plan,
                const BattleMemory& cells, const MemoryActor& map)
{
    const ECombatSide side = ECombatSide(e.battle.controller);
    const int id = b.Heroes[side]->id, owner = b.Heroes[side]->playerOwner;
    b.Heroes[side]->mana += plan.loan;
    for (int i = 0; i < FieldSlots; ++i) {
        if (!plan.echo[i])
            continue;
        army* stack = member(b, e.scene, (1 - side) * FieldSlots + i);
        if (!stack || !combatManager::ValidHex(stack->gridIndex) || !firstSpellTargetLives(b, stack->gridIndex))
            continue;
        b.CastSpell(SpellID(e.spell), stack->gridIndex, combatManager::eCasterHero, -1, eMasteryInvalid, 2);
        if (!cells.sameAttempt() || !map.current() || gpCombatManager != &b || !b.Heroes[side] ||
            b.Heroes[side]->id != id || b.Heroes[side]->playerOwner != owner)
            return;
        b.currControl = side;
        if (b.bBattleOver)
            break;
    }
    b.Heroes[side]->mana = short(e.scene.mana);
}

void perform(combatManager& b, const BattleScene& scene, const SceneEffect& effect,
             const BattleMemory& cells, const MemoryActor& map)
{
    const SpellID spell = SpellID(effect.spell);
    const TSkillMastery rank = TSkillMastery(effect.rank);
    if (effect.op == TakeTurn || effect.op == Influence) {
        army* target = member(b, scene, effect.target);
        if (!target)
            return;
        if (effect.op == TakeTurn) {
            target->new_turn();
            if (onField(b, cells, map) && member(b, scene, effect.target))
                b.SetNextArmy(ECombatSide(target->group), target->index);
        } else
            target->SetSpellInfluence(spell, effect.power, rank, NULL);
        return;
    }
    army* source = member(b, scene, effect.source);
    if (!source)
        return;
    if (effect.op == Ground) {
        if (spell == eSpellRemoveObstacle ?
            unsigned(b.cell[effect.hex].obstacleIndex) >= b.Obstacles.size() :
            !clearWall(b, effect.hex, rank))
            return;
        castAs(*source, spell, effect.hex, rank, effect.power, false);
        return;
    }
    army* target = member(b, scene, effect.target);
    if (!target || !combatManager::ValidHex(target->gridIndex))
        return;
    const bool check = effect.op == Attempt;
    if (check && !b.SpellCastWorks(spell, ECombatSide(source->group), target, true, combatManager::eCasterCreature))
        return;
    castAs(*source, spell, target->gridIndex, rank, effect.power, check);
}
} // namespace

void snapshotScene(combatManager& b, BattleAction& e)
{
    e.scene.site = -1;
    e.scene.attach = SiteAttachNone;
    if (e.battle.placement)
        return;
    if (e.stage == AimHeroSpell || e.stage == SpentHeroSpell) {
        const int side = e.battle.controller;
        if (unsigned(side) >= 2 || !b.Heroes[side])
            return;
        e.scene.mana = b.Heroes[side]->mana;
        e.scene.spent = e.stage == SpentHeroSpell && b.bSpellsCast[side];
        if (e.stage == SpentHeroSpell)
            return;
    } else if (e.stage != RoundBegins && (!sceneStage(e) || !b.numArmies[1]))
        return;
    LandmarkBattle* field = LandmarkBattle::site();
    if (field) {
        e.scene = field->scene;
        if (e.stage == AimHeroSpell)
            e.scene.mana = b.Heroes[e.battle.controller]->mana;
        e.scene.champion = field->championGeneration;
    } else
        e.scene.human = b.IsHuman[0] || b.IsHuman[1];
    for (int side = 0; side < 2; ++side) {
        if (e.stage == RoundBegins && b.Heroes[side])
            describeStudies(*b.Heroes[side], e.scene.study[side]);
        for (int i = 0; i < b.numArmies[side] && i < FieldSlots; ++i) {
            const army& stack = b.Armies[side][i];
            if (stack.numTroops < 1 || !unitAvailable(stack.armyType))
                continue;
            SceneMember& m = e.scene.members[side * FieldSlots + i];
            m.unit = stack.armyType;
            m.generation = stackGeneration(stack);
            m.hex = stack.gridIndex;
            m.tier = stack.sMonInfo.level;
            m.health = stack.sMonInfo.hitPoints;
            m.living = stack.Is(creatureAlive);
            m.fireShield = stack.get_spell_time(eSpellFireShield) != 0;
            m.counterstrike = stack.get_spell_time(eSpellCounterstroke) != 0;
        }
    }
}

bool validScene(combatManager& b, const BattleAction& e, const ScenePlan& plan)
{
    static const ScenePlan empty = {{{0}}};
    if (!memcmp(&plan, &empty, sizeof plan))
        return true;
    if (e.battle.placement)
        return false;
    if (e.stage == RoundBegins || e.stage == AimHeroSpell || e.stage == SpentHeroSpell) {
        ScenePlan requested = {{{0}}};
        if (e.stage == RoundBegins) {
            for (int side = 0; side < 2; ++side) {
                if (!validGroup(b, e.scene, side, plan.groups[side]))
                    return false;
                requested.groups[side] = plan.groups[side];
            }
        } else {
            if (!validSpellOrder(b, e, plan))
                return false;
            if (e.stage == SpentHeroSpell)
                requested.refresh = plan.refresh;
            else {
                requested.loan = plan.loan;
                memcpy(requested.echo, plan.echo, sizeof plan.echo);
            }
        }
        return !memcmp(&plan, &requested, sizeof plan);
    }
    if (plan.refresh || plan.loan || memcmp(plan.echo, empty.echo, sizeof plan.echo) ||
        memcmp(plan.groups, empty.groups, sizeof plan.groups))
        return false;
    if (!sceneStage(e) || !b.numArmies[1] || !validCue(plan.cue) || !validReinforcements(plan.stacks) ||
        (plan.title[0] && e.scene.site < 0) || (plan.timing && !plan.message[0]) ||
        ((plan.clear || plan.timing == OnArrival) && !plan.stacks[0].count))
        return false;
    if ((plan.focus || plan.cue.effect || plan.cue.sound[0] || plan.cue.message[0]) &&
        !member(b, e.scene, plan.focus))
        return false;
    bool end = false, activated = false;
    for (int i = 0; i < 24; ++i) {
        const SceneEffect& effect = plan.effects[i];
        if (!effect.op) {
            if (memcmp(&effect, &empty.effects[i], sizeof effect))
                return false;
            end = true;
        } else {
            if (end || !validEffect(b, e, effect) || (effect.op == TakeTurn && activated))
                return false;
            if (effect.op == TakeTurn)
                activated = true;
        }
    }
    return true;
}

void applyScene(combatManager& b, const BattleAction& e, const ScenePlan& plan,
                const BattleMemory& cells, const MemoryActor& map)
{
    static const ScenePlan empty = {{{0}}};
    if (!memcmp(&plan, &empty, sizeof plan))
        return;
    if (e.stage == RoundBegins) {
        for (int side = 0; side < 2; ++side)
            grantGroup(b, e.scene, side, plan.groups[side], cells, map);
        return;
    }
    if (e.stage == AimHeroSpell) {
        castEchoes(b, e, plan, cells, map);
        return;
    }
    if (e.stage == SpentHeroSpell) {
        b.bSpellsCast[e.battle.controller] = false;
        return;
    }
    LandmarkBattle* field = LandmarkBattle::site();
    const char* previous = field ? field->title : "";
    if (field)
        field->title = plan.title;
    for (int i = 0; i < 24 && plan.effects[i].op; ++i) {
        if (!onField(b, cells, map))
            break;
        perform(b, e.scene, plan.effects[i], cells, map);
    }
    if (field)
        field->title = previous;
    if (!onField(b, cells, map))
        return;
    if (plan.cue.sound[0] || plan.cue.message[0] || plan.cue.effect) {
        army* at = member(b, e.scene, plan.focus);
        if (at)
            showCue(*at, plan.cue);
    }
    if (plan.redraw && !b.IsQuickCombat())
        b.PowEffect(eSpellEffectNone, 0);
    const bool announce = plan.message[0] && e.scene.human;
    if (announce && plan.timing == BeforeArrivals)
        NormalDialog(plan.message, NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
    if (!onField(b, cells, map))
        return;
    const int arrived = reinforcements(b, plan.stacks, plan.clear, false, field ? 5 : 0);
    if (announce && (plan.timing == AfterEffects || (plan.timing == OnArrival && arrived)) && onField(b, cells, map))
        NormalDialog(plan.message, NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
}
} // namespace Era
