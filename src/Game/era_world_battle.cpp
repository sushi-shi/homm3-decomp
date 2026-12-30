#include "era_world_impl.h"
#include "era_none.h"
#include "era_gifts.h"
#include "era_troops.h"
#include "era_factions.h"
#include "era_hooks.h"
#include "era_specialist.h"
#include "era_arcana.h"
#include "army.h"
#include "cmbtmgr.h"
#include "combatwindow.h"
#include "widget.h"
#include "creaturetype.h"
#include "spelldefs.h"
#include "era_actions.h"
#include "era_battle.h"
#include "era_battle_hooks.h"
#include "era_battle_memory.h"
#include "era_creatures.h"
#include "era_health_bars.h"
#include "era_magic.h"
#include "era_rematch.h"
#include "era_rounds.h"
#include "era_strikes.h"
#include "era_talents.h"
#include "era_store.h"
#include "resourcemanager.h"
#include "bridge.h"

#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include <map>
#include <string>
#include <vector>

namespace Era {
namespace World {

// ------------------------------------------------------------- subjects

// There is one battle at a time, number 0. A stack is numbered by its spawn,
// so a handle dies with its stack and never reaches the next one in the slot.
combatManager* findBattle(int id)
{
    return id == RunningBattle && battleOpen() ? gpCombatManager : NULL;
}

army* findStack(int id)
{
    if (id <= 0 || !battleOpen())
        return NULL;
    for (int side = 0; side < combatManager::NUM_SIDES; ++side)
        // A stack that is just being placed is not counted yet.
        for (int slot = 0; slot < combatManager::MAX_COMBAT_ARMIES; ++slot) {
            army& stack = gpCombatManager->Armies[side][slot];
            if (stack.armyType != eCreatureNone && stackGeneration(stack) == id)
                return &stack;
        }
    return NULL;
}

static bool validSide(int side) { return unsigned(side) < combatManager::NUM_SIDES; }

static bool combatSpell(int spell)
{
    return spell >= eSpellFirstCombatSpell && spell < kNumSpellsAndCreatureEffects;
}

static bool standing(const army& stack)
{
    return stack.numTroops > 0 && !stack.Is(creatureDead);
}

static bool visible(const combatManager& battle)
{
    return !battle.IsQuickCombat() && battle.mainWindow;
}

// A battle without a tactics phase starts before the field is drawn for the
// first time. The adventure map is still on the screen then.
static bool onScreen(const combatManager& battle)
{
    return visible(battle) && battle.status == baseManager::STATUS_ACTIVE;
}

// The number under a stack stays as it was drawn until the field is drawn
// again. A rule has changed one.
static bool s_recounted;

static void recounted(const army& stack)
{
    woundSeen(stack);
    s_recounted = true;
}

void showCounts()
{
    if (s_recounted && gpCombatManager && onScreen(*gpCombatManager))
        gpCombatManager->DrawFrame();
    s_recounted = false;
}


// -------------------------------------------------------- timed changes

// A change of a number that ends by itself. The exact amount is taken back,
// whatever else has changed the same number meanwhile.
struct TimedChange {
    unsigned battle;
    int stack, stat, amount, rounds;
};
static std::vector<TimedChange> s_changes;

enum Stat {
    StatAttack = CatalogStatAttack, StatDefense = CatalogStatDefense, StatSpeed = CatalogStatSpeed,
    StatHealth = CatalogStatHealth, StatMinDamage = CatalogStatMinDamage, StatMaxDamage = CatalogStatMaxDamage,
    StatShots = CatalogStatShots, StatCasts = CatalogStatCasts, StatReplies = CatalogStatReplies, StatCount = CatalogStatNamesCount
};

static int* statOf(army& stack, int stat)
{
    TCreatureTypeTraits& t = stack.sMonInfo;
    switch (stat) {
    case StatAttack: return &t.attackSkill;
    case StatDefense: return &t.defenseSkill;
    case StatSpeed: return &t.speed;
    case StatHealth: return &t.hitPoints;
    case StatMinDamage: return &t.damageLowBound;
    case StatMaxDamage: return &t.damageHighBound;
    case StatShots: return &t.numShots;
    case StatCasts: return &t.m_numSpells;
    case StatReplies: return &stack.retaliationCount;
    default: return NULL;
    }
}

static bool setStat(army& stack, int stat, int value)
{
    int* place = statOf(stack, stat);
    if (!place || value < (stat == StatHealth ? 1 : 0))
        return false;
    if (stat == StatHealth && value > INT_MAX / max(1, max(int(stack.numTroops), int(stack.origNumTroops))))
        return false;
    if (stat == StatSpeed)
        stack.origSpeed += value - *place;
    *place = value;
    if (stat == StatHealth) {
        stack.origHitPoints = value;
        stack.residualDamage = min(int(stack.residualDamage), value - 1);
    }
    if (stat == StatMinDamage && stack.sMonInfo.damageHighBound < value)
        stack.sMonInfo.damageHighBound = value;
    if (stat == StatMaxDamage && stack.sMonInfo.damageLowBound > value)
        stack.sMonInfo.damageLowBound = value;
    return true;
}

// Called once at the beginning of each round after the first.
void endTimedChanges()
{
    const unsigned battle = BattleStorage::serial();
    for (size_t i = 0; i < s_changes.size();) {
        TimedChange& change = s_changes[i];
        army* stack = change.battle == battle ? findStack(change.stack) : NULL;
        if (stack && --change.rounds > 0) {
            ++i;
            continue;
        }
        const int* place = stack ? statOf(*stack, change.stat) : NULL;
        if (place)
            setStat(*stack, change.stat, max(change.stat == StatHealth ? 1 : 0, *place - change.amount));
        s_changes.erase(s_changes.begin() + i);
    }
}


// ---------------------------------------------------------------- Battle

int gameBattle(Call& c) { return handle(c, battleOpen() ? int(RunningBattle) : CatalogIdNone); }
int battleRound(combatManager&, Call& c) { return number(c, max(0, roundNow() + 1)); }
int battleAttempt(combatManager&, Call& c) { return number(c, Era::battleAttempt()); }
int battlePlacement(combatManager& self, Call& c) { return number(c, self.InPlacementPhase); }
int battleQuick(combatManager& self, Call& c) { return number(c, self.IsQuickCombat()); }
int battleAutomatic(combatManager& self, Call& c) { return number(c, self.autoCombatOn != 0); }
int battleTerrain(combatManager& self, Call& c) { return number(c, self.combatTerrain); }
int battleGround(combatManager& self, Call& c) { return number(c, self.m_magicTerrain); }
int battleFort(combatManager& self, Call& c) { return number(c, self.fortificationLevel); }
int battleShips(combatManager& self, Call& c) { return number(c, self.OnBoats); }
int battleTown(combatManager& self, Call& c) { return number(c, self.combatTown ? int(self.combatTown->id) : CatalogIdNone); }
int battleMaySurrender(combatManager& self, Call& c)
{
    const int side = self.currControl;
    const bool heroes = validSide(side) && self.Heroes[COMBAT_ATTACKER] && self.Heroes[COMBAT_DEFENDER] &&
                        unsigned(self.iPlayer[COMBAT_ATTACKER]) < kNumPlayers &&
                        unsigned(self.iPlayer[COMBAT_DEFENDER]) < kNumPlayers && !randomLeader();
    const widget* button = self.mainWindow ? self.mainWindow->GetWidget(TCombatWindow::COMBAT_SURRENDER_ID) : NULL;
    return number(c, heroes && !(self.combatTown && side == COMBAT_DEFENDER) &&
                     !(button && (button->status & widget::WIDGET_DIMMED)));
}

int battleRansom(combatManager& self, Call& c)
{
    return number(c, validSide(self.currControl) && self.Heroes[COMBAT_ATTACKER] && self.Heroes[COMBAT_DEFENDER]
                     ? self.get_surrender_cost() : CatalogRansomNone);
}

int battleOfferRematch(combatManager&, Call& c)
{
    return battleSettles() && offerRematch() ? Done : refuse(c, "this battle cannot be fought again");
}

int battleLate(combatManager& self, Call& c) { return number(c, self.is_in_second_phase()); }
int battleArranged(combatManager&, Call& c) { return number(c, arranged()); }

int battleSpent(combatManager& self, Call& c)
{
    return validSide(c.args[0]) ? number(c, self.bSpellsCast[c.args[0]] != 0)
        : fault(c, "a side is 0 for the attacker or 1 for the defender");
}

int battleWall(combatManager& self, Call& c)
{
    const int hex = c.args[0];
    if (!combatManager::ValidHex(hex) || !(self.cell[hex].attributes & hexcell::IS_STONEWALL) ||
        unsigned(self.cell[hex].obstacleIndex) >= self.Obstacles.size())
        return refuse(c, "no wall stands there");
    return number(c, self.Obstacles[self.cell[hex].obstacleIndex].grid_index);
}

int battleControl(combatManager& self, Call& c) { return number(c, validSide(self.currControl) ? int(self.currControl) : CatalogSideNone); }

int battleSurrounded(combatManager& self, Call& c) { return number(c, self.IsSurrounded); }
int battleMachines(combatManager& self, Call& c) { return number(c, !self.IsSurrounded && !fieldWithoutMachines()); }

int battlePlace(combatManager& self, Call& c)
{
    const type_point at = self.GetMapPoint();
    const int square = squareOf(at.x, at.y, at.z);
    return number(c, findObject(square) ? square : CatalogIdNone);
}

int battleActive(combatManager& self, Call& c)
{
    if (!validSide(self.currArmyGroup) || unsigned(self.currArmyIndex) >= combatManager::MAX_COMBAT_ARMIES)
        return number(c, CatalogIdNone);
    return number(c, stackHandle(turnStack()));
}

int battleHero(combatManager& self, Call& c)
{
    if (!validSide(c.args[0]))
        return fault(c, "a side is 0 for the attacker or 1 for the defender");
    return number(c, heroHandle(self.Heroes[c.args[0]]));
}

int spellMastery(combatManager& battle, int side, int spell, const army* target)
{
    hero* caster = battle.Heroes[side];
    const SpellID id = SpellID(spell);
    if (!caster || !combatSpell(spell) || !caster->is_in_spellbook(id) ||
        caster->GetManaCost(id, battle.ArmyGroups[1 - side], battle.m_magicTerrain) > caster->mana ||
        !battle.ValidSpellTargetArmy(id, side, target, true, combatManager::eCasterHero))
        return eMasteryInvalid;
    return caster->get_spell_level(id, battle.m_magicTerrain);
}

int battleMastery(combatManager& self, Call& c)
{
    const army* target = findStack(c.args[2]);
    if (!validSide(c.args[0]) || !combatSpell(c.args[1]) || !target)
        return fault(c, "expected a side, a battle spell and a stack");
    return number(c, spellMastery(self, c.args[0], c.args[1], target));
}

int battlePlayer(combatManager& self, Call& c)
{
    if (!validSide(c.args[0]))
        return fault(c, "a side is 0 for the attacker or 1 for the defender");
    return number(c, owner(self.iPlayer[c.args[0]]));
}

int battleHuman(combatManager& self, Call& c)
{
    if (!validSide(c.args[0]))
        return fault(c, "a side is 0 for the attacker or 1 for the defender");
    return number(c, self.IsHuman[c.args[0]] != 0);
}

int battleStacks(combatManager& self, Call& c)
{
    if (!validSide(c.args[0]))
        return fault(c, "a side is 0 for the attacker or 1 for the defender");
    for (int slot = 0; slot < self.numArmies[c.args[0]] && slot < combatManager::MAX_COMBAT_ARMIES; ++slot) {
        const int id = stackHandle(&self.Armies[c.args[0]][slot]);
        if (id > 0)
            append(c, id);
    }
    return Done;
}

int battleStack(combatManager&, Call& c)
{
    return number(c, findStack(c.args[0]) ? c.args[0] : CatalogIdNone);
}

int battleAt(combatManager& self, Call& c)
{
    const int hex = c.args[0];
    return number(c, combatManager::ValidHex(hex) ? stackHandle(self.cell[hex].get_army()) : CatalogIdNone);
}

int battleFree(combatManager& self, Call& c)
{
    return number(c, openHex(self, c.args[0]));
}

static bool vacantCell(const combatManager& battle, int hex)
{
    return combatManager::ValidHex(hex) && !combatManager::InInvisibleColumn(hex) && battle.cell[hex].obstacleIndex < 0;
}

// Every stack leaves its hexes before the first one stands on its new ones.
int battleArrange(combatManager& self, Call& c)
{
    if (roundNow() >= FirstRound || layingField())
        return refuse(c, "the battle has begun");
    if (c.listc % 2)
        return fault(c, "expected pairs of a stack and a hex");
    bool used[COMBAT_GRID_CELLS] = {false};
    army* stacks[32];
    int i, side, slot;
    for (i = 0; i < c.listc; i += 2) {
        army* stack = findStack(c.list[i]);
        const int hex = c.list[i + 1];
        for (int j = 0; j < i; j += 2)
            if (c.list[j] == c.list[i])
                return fault(c, "a stack has two places");
        if (!stack || !combatManager::ValidHex(stack->gridIndex))
            return refuse(c, "a stack is not on the field");
        const int front = stack->Is(creatureDoubleWide) ? hex + stack->OffsetToFront() : hex;
        if (!vacantCell(self, hex) || !vacantCell(self, front) ||
            front / COMBAT_GRID_ROW_STRIDE != hex / COMBAT_GRID_ROW_STRIDE || used[hex] || used[front])
            return refuse(c, "a hex is blocked, taken twice or at the edge");
        used[hex] = used[front] = true;
        stacks[i / 2] = stack;
    }
    for (side = 0; side < combatManager::NUM_SIDES; ++side)
        for (slot = 0; slot < self.numArmies[side]; ++slot) {
            const army& stack = self.Armies[side][slot];
            for (i = 0; i < c.listc && stacks[i / 2] != &stack; i += 2) {}
            if (i >= c.listc && stack.numTroops > 0 && combatManager::ValidHex(stack.gridIndex) &&
                (used[stack.gridIndex] ||
                 (stack.Is(creatureDoubleWide) && used[stack.gridIndex + stack.OffsetToFront()])))
                return refuse(c, "somebody else stands on a hex");
        }
    for (i = 0; i < c.listc; i += 2)
        self.RemoveArmyFromGrid(*stacks[i / 2]);
    for (i = 0; i < c.listc; i += 2) {
        army& stack = *stacks[i / 2];
        stack.gridIndex = c.list[i + 1];
        self.PlaceArmyInGrid(stack, stack.gridIndex);
    }
    return Done;
}

int battleObstruct(combatManager& self, Call& c)
{
    if (!layingField())
        return refuse(c, "the field is laid already");
    return self.layObstacle(c.args[0], c.args[1]) ? Done
        : fault(c, "an obstacle needs a number of the game's list and a hex");
}

int battleMagic(combatManager& self, Call& c)
{
    bool works = !self.OnAntiMagicGarrison;
    for (int side = 0; side < combatManager::NUM_SIDES; ++side)
        works = works && !(self.Heroes[side] && self.Heroes[side]->IsWieldingArtifact(eArtifactOrbOfInhibition));
    return number(c, works);
}

int battleAllows(combatManager& self, Call& c)
{
    const int side = c.args[0], spell = c.args[1];
    if (!validSide(side) || unsigned(spell) >= kNumSpells)
        return fault(c, "expected a side and a spell");
    return number(c, self.Heroes[side] && !gpGame->m_spellDisabledInfo[spell] && spellPermitted(self.Heroes[side], spell));
}

int battleTargets(combatManager& self, Call& c)
{
    const int side = c.args[0], spell = c.args[1];
    if (!validSide(side) || !combatSpell(spell))
        return fault(c, "expected a side and a battle spell");
    for (int group = 0; group < combatManager::NUM_SIDES && self.Heroes[side]; ++group)
        for (int slot = 0; slot < self.numArmies[group] && slot < combatManager::MAX_COMBAT_ARMIES; ++slot) {
            army& stack = self.Armies[group][slot];
            if (stack.numTroops > 0 && combatManager::ValidHex(stack.gridIndex) && stackHandle(&stack) > 0 &&
                self.ValidSpellTargetArmy(SpellID(spell), side, &stack, true, combatManager::eCasterHero))
                append(c, stackHandle(&stack));
        }
    return Done;
}

int battleRecast(combatManager& self, Call& c)
{
    const int side = c.args[0];
    if (!validSide(side) || !self.Heroes[side])
        return refuse(c, "no hero leads this side");
    self.bSpellsCast[side] = false;
    if (visible(self) && side == self.currControl && self.IsLocalHuman[side])
        self.mainWindow->WidgetClearStatus(TCombatWindow::COMBAT_CAST_SPELL_ID,
                                           widget::WIDGET_DIMMED | widget::WIDGET_DIMMED_NODRAW);
    return Done;
}

int battleSpellCost(combatManager& self, Call& c)
{
    const int side = c.args[0], spell = c.args[1];
    if (!validSide(side) || !combatSpell(spell))
        return fault(c, "expected a side and a battle spell");
    if (!self.Heroes[side])
        return refuse(c, "no hero can cast it");
    return number(c, self.Heroes[side]->GetManaCost(SpellID(spell), self.ArmyGroups[1 - side], self.m_magicTerrain));
}

int battleShowAt(combatManager& self, Call& c)
{
    if (c.args[0] < 0 || c.args[0] >= kNumSpellEffects || !combatManager::ValidHex(c.args[1]))
        return fault(c, "expected a picture effect and a hex");
    if (!onScreen(self))
        return refuse(c, "nobody is watching");
    self.SpellEffect(c.args[0], c.args[1], combatManager::DEFAULT_FRAME_DELAY, false);
    return Done;
}

int battleShow(combatManager& self, Call& c)
{
    if (c.args[0] < 0 || c.args[0] >= kNumSpellEffects)
        return fault(c, "unknown picture effect");
    if (!onScreen(self))
        return refuse(c, "nobody is watching");
    bool lit[combatManager::NUM_SIDES][combatManager::MAX_COMBAT_ARMIES] = {{false}};
    for (int side = 0; side < combatManager::NUM_SIDES; ++side)
        for (int slot = 0; slot < self.numArmies[side] && slot < combatManager::MAX_COMBAT_ARMIES; ++slot)
            for (int i = 0; i < c.listc; ++i)
                if (stackHandle(&self.Armies[side][slot]) == c.list[i] && self.Armies[side][slot].numTroops > 0)
                    lit[side][slot] = true;
    self.ShowMassSpell(lit, c.args[0], false);
    return Done;
}

int battleSummon(combatManager& self, Call& c)
{
    const int side = c.args[0], unit = c.args[1], count = c.args[2], hex = c.args[3];
    if (!validSide(side) || count < 1 ||
        (!ordinaryUnit(unit) && !figureUnit(unit) && (unit < eCreatureCatapult || unit > eCreatureAmmoCart)))
        return fault(c, "a summons needs a side, a creature of this map and a positive count");
    const TCreatureTypeTraits& t = akCreatureTypeTraits[unit];
    if (count > INT_MAX / max(1, int(t.hitPoints)))
        return fault(c, "too many creatures for one stack");
    // War machines stand in the outer columns too, where nobody can go.
    const bool machine = (t.attributes & creatureSiegeWeapon) != 0;
    if (machine ? !combatManager::ValidHex(hex) || self.cell[hex].HasArmy() : !openHex(self, hex))
        return refuse(c, "the hex is taken");
    if (!machine && (t.attributes & creatureDoubleWide)) {
        const int rear = hex + (side == COMBAT_DEFENDER ? -1 : 1);
        if (rear / COMBAT_GRID_ROW_STRIDE != hex / COMBAT_GRID_ROW_STRIDE || !openHex(self, rear))
            return refuse(c, "a wide creature needs two free hexes");
    }
    army* arrival = self.AddArmy(ECombatSide(side), TCreatureType(unit), count, hex, 0, onScreen(self));
    return arrival ? number(c, stackHandle(arrival)) : refuse(c, "this side has no free slot");
}

int battleLanding(combatManager& self, Call& c)
{
    const int side = c.args[0], unit = c.args[1];
    if (!validSide(side) || !ordinaryUnit(unit))
        return fault(c, "expected a side and a creature of this map");
    const int hex = self.summonHex(ECombatSide(side), TCreatureType(unit));
    return hex == combatManager::INVALID_HEX_INDEX ? refuse(c, "no room for another stack") : number(c, hex);
}

int battleOverheard(combatManager& self, Call& c)
{
    if (!validSide(c.args[0]))
        return fault(c, "a side is 0 for the attacker or 1 for the defender");
    const std::set<SpellID>& caught = self.EagleEyeSpellLearned[c.args[0]];
    for (std::set<SpellID>::const_iterator spell = caught.begin(); spell != caught.end(); ++spell)
        append(c, *spell);
    return Done;
}

// A spell without its target would end the game. Two spells need a second
// choice, which a command has no room for.
static bool aimed(combatManager& battle, int side, SpellID spell, int hex, int rank, combatManager::TSpellCasterType kind)
{
    if (battle.m_magicTerrain == MAGIC_TERRAIN_MAGIC_PLAINS)
        rank = eMasteryExpert;
    if (SpellTargetsASingleArmy(spell, rank))
        return combatManager::ValidHex(hex) && battle.find_spell_target(spell, side, hex, true, kind) != NULL;
    if (spell == eSpellStoneWall || spell == eSpellFireWall) {
        // Every part of the wall needs a free hex. It leans to the side that casts.
        const ECombatSide control = battle.currControl;
        battle.currControl = ECombatSide(side);
        const bool fits = battle.ValidSpellTarget(spell, TSkillMastery(rank), hex, side, true, kind);
        battle.currControl = control;
        return fits;
    }
    switch (spell) {
    case eSpellFrostRing:
    case eSpellSpontaneousCombustion:
    case eSpellFireblast:
    case eSpellMeteorShower:
        return combatManager::ValidHex(hex);
    case eSpellRemoveObstacle:
        return combatManager::ValidHex(hex) &&
            unsigned(battle.cell[hex].obstacleIndex) < battle.Obstacles.size();
    default:
        return true;
    }
}

static bool twoTargets(int spell) { return spell == eSpellTeleport || spell == eSpellSacrifice; }

int battleCast(combatManager& self, Call& c)
{
    const int side = c.args[0], spell = c.args[1], hex = c.args[2], rank = c.args[3], power = c.args[4];
    if (!validSide(side) || !combatSpell(spell) || twoTargets(spell) || unsigned(rank) > eMasteryExpert || power < 0)
        return fault(c, "a spell needs a side, a battle spell with one target, a rank from 0 to 3 and its power");
    if (!self.Heroes[side])
        return refuse(c, "no hero can cast it");
    if (!aimed(self, side, SpellID(spell), hex, rank, combatManager::eCasterArtifact))
        return refuse(c, "nothing there can be its target");
    const ECombatSide control = self.currControl;
    const unsigned attempt = BattleStorage::serial();
    self.currControl = ECombatSide(side);
    self.CastSpell(SpellID(spell), combatManager::ValidHex(hex) ? hex : combatManager::INVALID_HEX_INDEX,
                   combatManager::eCasterArtifact, combatManager::INVALID_HEX_INDEX, TSkillMastery(rank),
                   min(power, INT_MAX / 100));
    if (BattleStorage::serial() == attempt)
        self.currControl = control;
    return Done;
}

int battleCastScroll(combatManager& self, Call& c)
{
    const int side = c.args[0], spell = c.args[1], hex = c.args[2], landing = c.args[3];
    if (!validSide(side) || unsigned(spell) >= kNumSpells || !combatSpell(spell) || spell == eSpellSacrifice ||
        (spell == eSpellTeleport) != combatManager::ValidHex(landing))
        return fault(c, "expected a side, a battle spell, its hex and for Teleport alone another one");
    if (!self.Heroes[side] || !scrollAllowed(self, spell))
        return refuse(c, "no scroll works here");
    const SpellID id = SpellID(spell);
    const TSkillMastery rank = self.targetMastery(*self.Heroes[side], id, combatManager::eCasterScroll);
    const army* target = combatManager::ValidHex(hex) ? self.cell[hex].get_army() : NULL;
    if (!aimed(self, side, id, hex, rank, combatManager::eCasterScroll) ||
        ((spell == eSpellQuicksand || spell == eSpellLandMine) && !canLayTrap(spell, self.OnNativeTerrain[1 - side])) ||
        (spell == eSpellRemoveObstacle && !self.ValidSpellTarget(id, rank, hex, side, true, combatManager::eCasterScroll)) ||
        (spell == eSpellTeleport && (!target || combatManager::InInvisibleColumn(landing) ||
                                     !self.is_valid_teleport(target, landing, rank))))
        return refuse(c, "nothing there can be its target");
    int power = self.iSideSpellPower[side];
    if (akSpellTraits[spell].m_flags & SPELL_FLAG_DURATION)
        power += self.Heroes[side]->GetSpellDurationBonus();
    const ECombatSide control = self.currControl;
    const unsigned attempt = BattleStorage::serial();
    self.currControl = ECombatSide(side);
    self.CastSpell(id, combatManager::ValidHex(hex) ? hex : combatManager::INVALID_HEX_INDEX, combatManager::eCasterScroll,
                   combatManager::ValidHex(landing) ? landing : combatManager::INVALID_HEX_INDEX, rank, power);
    if (BattleStorage::serial() == attempt)
        self.currControl = control;
    return Done;
}

int battleCastAsHero(combatManager& self, Call& c)
{
    const int side = c.args[0], spell = c.args[1], hex = c.args[2];
    if (!validSide(side) || unsigned(spell) >= kNumSpells || !combatSpell(spell) || twoTargets(spell))
        return fault(c, "expected a side and a hero's battle spell with one target");
    if (!self.can_cast_spells(ECombatSide(side), true))
        return refuse(c, "no hero can cast it");
    const int rank = self.Heroes[side]->get_spell_level(SpellID(spell), self.m_magicTerrain);
    if (!aimed(self, side, SpellID(spell), hex, rank, combatManager::eCasterHero))
        return refuse(c, "nothing there can be its target");
    const ECombatSide control = self.currControl;
    const bool unlimited = self.DebugNoSpellLimit;
    const int cast = self.bSpellsCast[side];
    const unsigned attempt = BattleStorage::serial();
    self.currControl = ECombatSide(side);
    self.DebugNoSpellLimit = true;
    {
        const FreeSpell gift(spell);
        self.CastSpell(SpellID(spell), hex, combatManager::eCasterHero, combatManager::INVALID_HEX_INDEX, eMasteryInvalid, 3);
    }
    self.DebugNoSpellLimit = unlimited;
    if (BattleStorage::serial() != attempt)
        return Done;
    self.bSpellsCast[side] = cast;
    self.currControl = control;
    return Done;
}


// ----------------------------------------------------------------- Stack

int stackId(army&, Call& c) { return number(c, c.id); }
int stackCreature(army& self, Call& c) { return number(c, self.armyType); }
int stackName(army& self, Call& c) { return words(c, self.GetName()); }
// The window reads the text through a pointer, so it stays where it is. A
// number of a stack comes again in a later battle, when nobody shows the
// old text any more.
static std::map<int, std::string> s_powers;

// The names are pointers too, one of them for a single creature.
static std::map<int, std::pair<std::string, std::string> > s_names;

int stackRename(army& self, Call& c)
{
    if (!*c.text || !*c.more || strlen(c.text) > 63 || strlen(c.more) > 63)
        return fault(c, "a creature needs two names of up to 63 characters");
    std::pair<std::string, std::string>& name = s_names[stackHandle(&self)];
    name.first = c.text;
    name.second = c.more;
    self.sMonInfo.m_name = name.first.c_str();
    self.sMonInfo.m_plural_name = name.second.c_str();
    return Done;
}

int stackPowers(army& self, Call& c)
{
    return words(c, self.sMonInfo.special_ability ? self.sMonInfo.special_ability : "");
}

int stackPowersSet(army& self, Call& c)
{
    std::string& text = s_powers[stackHandle(&self)];
    text = c.text;
    self.sMonInfo.special_ability = text.c_str();
    return Done;
}

int stackNative(army& self, Call& c) { return number(c, self.OnNativeTerrain); }
int stackSide(army& self, Call& c) { return number(c, self.group); }
int stackControl(army& self, Call& c) { return number(c, self.get_controlling_side()); }
int stackHero(army& self, Call& c) { return number(c, heroHandle(self.get_controller())); }
int stackOwner(army& self, Call& c) { return number(c, heroHandle(self.get_owner())); }
int stackSlot(army& self, Call& c) { return number(c, permanent(self) ? int(self.origPos) + 1 : CatalogRowNone); }
int stackTroop(army& self, Call& c)
{
    const armyGroup* group = unsigned(self.group) < combatManager::NUM_SIDES ? gpCombatManager->ArmyGroups[self.group] : NULL;
    return handle(c, group && permanent(self) ? Troops::place(*group, self.origPos) : CatalogIdNone);
}
int stackHex(army& self, Call& c) { return number(c, self.gridIndex); }
int stackAlive(army& self, Call& c) { return number(c, standing(self)); }
int stackDisabled(army& self, Call& c) { return number(c, self.IsIncapacitated()); }
int stackMorale(army& self, Call& c) { return number(c, self.GetMorale(true)); }
int stackLuck(army& self, Call& c) { return number(c, self.GetLuck(true)); }
int stackMirror(army& self, Call& c) { return number(c, max(0, min(100, int(self.get_backlash_chance())))); }

int stackMoraleSet(army& self, Call& c)
{
    if (abs(c.args[0]) > 24)
        return fault(c, "a morale is -24 to 24");
    self.adjustBattleMorale(c.args[0] - self.GetMorale(false));
    return Done;
}

int stackRawLuck(army& self, Call& c) { return number(c, self.GetLuck(false)); }

int stackLuckSet(army& self, Call& c)
{
    if (abs(c.args[0]) > 24)
        return fault(c, "a luck is -24 to 24");
    self.setBattleLuck(c.args[0]);
    return Done;
}
int stackTier(army& self, Call& c) { return number(c, self.sMonInfo.level + 1); }
int stackCount(army& self, Call& c) { return number(c, max(0, int(self.numTroops))); }
int stackInitial(army& self, Call& c) { return number(c, max(0, int(self.origNumTroops))); }
int stackWound(army& self, Call& c) { return number(c, standing(self) ? max(0, int(self.residualDamage)) : 0); }

int stackLife(army& self, Call& c)
{
    return number(c, Era::stackHealth(self.numTroops, self.sMonInfo.hitPoints, self.residualDamage));
}

int stackFront(army& self, Call& c) { return number(c, self.get_second_grid_index()); }

int stackCountSet(army& self, Call& c)
{
    if (!standing(self))
        return refuse(c, "the stack has fallen");
    if (c.args[0] < 1 || c.args[0] > self.origNumTroops)
        return refuse(c, "a stack has 1 to its initial number of creatures");
    self.numTroops = c.args[0];
    recounted(self);
    return Done;
}

int stackInitialSet(army& self, Call& c)
{
    if (c.args[0] < max(1, int(self.numTroops)) || c.args[0] > INT_MAX / max(1, int(self.sMonInfo.hitPoints)))
        return refuse(c, "the initial number is at least the present one");
    self.origNumTroops = c.args[0];
    return Done;
}

int stackWoundSet(army& self, Call& c)
{
    if (!standing(self))
        return refuse(c, "the stack has fallen");
    if (c.args[0] < 0 || c.args[0] >= self.sMonInfo.hitPoints)
        return refuse(c, "a wound is less than the health of one creature");
    self.residualDamage = c.args[0];
    woundSeen(self);
    return Done;
}

int stackBorrowed(army& self, Call& c) { return number(c, max(0, int(self.numTroopsBattleResurrected))); }

int stackBorrowedSet(army& self, Call& c)
{
    if (c.args[0] < 0 || c.args[0] > max(0, int(self.numTroops)))
        return refuse(c, "no more than the present creatures can be borrowed");
    self.numTroopsBattleResurrected = c.args[0];
    return Done;
}

int stackFits(army& self, Call& c)
{
    return number(c, unitAvailable(c.args[0]) && combatManager::ValidHex(self.gridIndex) && formFits(self, c.args[0]));
}

static int readStat(army& self, Call& c, int stat) { return number(c, *statOf(self, stat)); }

static int writeStat(army& self, Call& c, int stat)
{
    return setStat(self, stat, c.args[0]) ? Done : refuse(c, "the number is out of range for this stack");
}

int stackAttack(army& self, Call& c) { return readStat(self, c, StatAttack); }
int stackDefense(army& self, Call& c) { return readStat(self, c, StatDefense); }
int stackSpeed(army& self, Call& c) { return readStat(self, c, StatSpeed); }
int stackPace(army& self, Call& c) { return number(c, self.GetSpeed()); }
int stackHealth(army& self, Call& c) { return readStat(self, c, StatHealth); }
int stackMinDamage(army& self, Call& c) { return readStat(self, c, StatMinDamage); }
int stackMaxDamage(army& self, Call& c) { return readStat(self, c, StatMaxDamage); }
int stackShots(army& self, Call& c) { return readStat(self, c, StatShots); }
int stackCasts(army& self, Call& c) { return readStat(self, c, StatCasts); }
int stackReplies(army& self, Call& c) { return readStat(self, c, StatReplies); }
int stackAttackSet(army& self, Call& c) { return writeStat(self, c, StatAttack); }
int stackDefenseSet(army& self, Call& c) { return writeStat(self, c, StatDefense); }
int stackSpeedSet(army& self, Call& c) { return writeStat(self, c, StatSpeed); }
int stackHealthSet(army& self, Call& c) { return writeStat(self, c, StatHealth); }
int stackMinDamageSet(army& self, Call& c) { return writeStat(self, c, StatMinDamage); }
int stackMaxDamageSet(army& self, Call& c) { return writeStat(self, c, StatMaxDamage); }
int stackShotsSet(army& self, Call& c) { return writeStat(self, c, StatShots); }
int stackCastsSet(army& self, Call& c) { return writeStat(self, c, StatCasts); }
int stackRepliesSet(army& self, Call& c) { return writeStat(self, c, StatReplies); }

int stackIs(army& self, Call& c)
{
    if (c.args[0] >= TraitFearless && c.args[0] < TraitEnd)
        return number(c, marked(&self, StackTrait(c.args[0])));
    if (unsigned(c.args[0]) >= TraitFearless)
        return fault(c, "unknown trait");
    return number(c, self.Is(1U << c.args[0]));
}

int stackFade(army& self, Call&)
{
    self.sMonInfo.attributes |= creatureClone;
    return Done;
}

// Drawn in the place of the effect "Poof", as ES_PlayCustomAnimationOnStack
// of WoG does it (lines 851 to 885).
int stackPlay(army& self, Call& c)
{
    combatManager& battle = *gpCombatManager;
    if (!Store::validName(c.text))
        return fault(c, "a picture is the name of a .def file");
    if (!ResourceManager::PointToSpriteResource(c.text))
        return refuse(c, "the picture is missing");
    if (battle.IsQuickCombat())
        return Done;
    battle.LoadSpellEffect(eSpellEffectNone);
    battle.gCurLoadedSpellIcon = ResourceManager::GetSprite(c.text);
    battle.gCurLoadedSpellEffect = eSpellEffectPoof;
    battle.SpellEffect(eSpellEffectPoof, &self, 100, false);
    battle.LoadSpellEffect(eSpellEffectNone);
    return Done;
}

int stackEffect(army& self, Call& c)
{
    if (unsigned(c.args[0]) >= kNumSpellsAndCreatureEffects)
        return fault(c, "unknown spell");
    return number(c, self.spellInfluence[c.args[0]]);
}

int stackEffectRank(army& self, Call& c)
{
    if (unsigned(c.args[0]) >= kNumSpellsAndCreatureEffects)
        return fault(c, "unknown spell");
    return number(c, self.spellInfluence[c.args[0]] ? int(self.spell_level[c.args[0]]) : int(eMasteryNone));
}

int stackEffects(army& self, Call& c)
{
    for (int spell = 0; spell < kNumSpellsAndCreatureEffects; ++spell)
        if (self.spellInfluence[spell])
            append(c, spell);
    return Done;
}

int stackAccepts(army& self, Call& c)
{
    if (!combatSpell(c.args[0]) || !validSide(c.args[1]))
        return fault(c, "expected a battle spell and a side");
    return number(c, gpCombatManager->ValidSpellTargetArmy(SpellID(c.args[0]), c.args[1], &self, true,
                                                           combatManager::eCasterCreature));
}

int stackResistance(army& self, Call& c)
{
    if (!combatSpell(c.args[0]) || !validSide(c.args[1]))
        return fault(c, "expected a battle spell and a side");
    const float chance = gpCombatManager->SpellCastWorkChance(SpellID(c.args[0]), c.args[1], &self, false, true,
                                                              combatManager::eCasterHero);
    return number(c, 100 - min(100, max(0, int(chance * 100.0f))));
}

int stackResist(army& self, Call& c)
{
    if (!combatSpell(c.args[0]) || !validSide(c.args[1]))
        return fault(c, "expected a battle spell and a side");
    return gpCombatManager->SpellCastWorks(SpellID(c.args[0]), c.args[1], &self, false,
                                           combatManager::eCasterCreature) ? refuse(c, "the spell takes hold") : Done;
}

int stackDamage(army& self, Call& c)
{
    if (c.args[0] < 0)
        return fault(c, "damage cannot be negative");
    if (!standing(self))
        return refuse(c, "the stack has fallen");
    const int life = Era::stackHealth(self.numTroops, self.sMonInfo.hitPoints, self.residualDamage);
    int damage = min(c.args[0], min(life, INT_MAX - int(self.residualDamage)));
    const int killed = strike(self, damage);
    if (*c.text)
        gpCombatManager->damage_message(c.text, 1, damage, &self, killed);
    if (damage > 0)
        gpCombatManager->PowEffect(eSpellEffectNone, true);
    return number(c, killed);
}

int stackLose(army& self, Call& c)
{
    const int effect = c.args[1];
    if (c.args[0] < 1 || effect < eSpellEffectNone || effect >= kNumSpellEffects)
        return fault(c, "a loss needs a positive amount and a picture effect or -1");
    if (!standing(self))
        return refuse(c, "the stack has fallen");
    const int before = self.numTroops;
    self.Damage(min(c.args[0], Era::stackHealth(self.numTroops, self.sMonInfo.hitPoints, self.residualDamage)));
    self.bShowPowEffect = effect >= 0;
    gpCombatManager->PowEffect(TSpellEffectID(effect), true);
    gpCombatManager->checkRebirth();
    return number(c, before - max(0, int(self.numTroops)));
}

int stackHeal(army& self, Call& c)
{
    if (c.args[0] < 0)
        return fault(c, "healing cannot be negative");
    if (!standing(self))
        return refuse(c, "the stack has fallen");
    const int healed = min(c.args[0], max(0, int(self.residualDamage)));
    self.residualDamage -= healed;
    if (healed)
        woundSeen(self);
    return number(c, healed);
}

int stackRaise(army& self, Call& c)
{
    combatManager& battle = *gpCombatManager;
    if (c.args[0] < 1)
        return fault(c, "raising needs a positive amount of health");
    if (self.origNumTroops < 1 || self.sMonInfo.hitPoints < 1 || self.Is(creatureClone | creatureSacrificed))
        return refuse(c, "nothing is left of the stack");
    if (!standing(self)) {
        const int front = self.gridIndex, rear = self.Is(creatureDoubleWide) ? self.get_second_grid_index() : front;
        if (!combatManager::ValidHex(front) || !combatManager::ValidHex(rear) ||
            battle.cell[front].HasArmy() || battle.cell[rear].HasArmy())
            return refuse(c, "somebody stands on the fallen");
    }
    const int before = max(0, int(self.numTroops));
    const int life = Era::stackHealth(self.numTroops, self.sMonInfo.hitPoints, self.residualDamage);
    battle.Resurrect(&self, min(c.args[0], INT_MAX - int(self.sMonInfo.hitPoints) - life), !c.args[1]);
    return number(c, self.numTroops - before);
}

int stackMend(army& self, Call& c)
{
    const int hp = self.sMonInfo.hitPoints, before = self.numTroops;
    if (c.args[0] < 1)
        return fault(c, "mending needs a positive amount of health");
    if (!standing(self) || self.origNumTroops < before || hp < 1)
        return refuse(c, "the stack has fallen or outgrown its initial number");
    const __int64 wanted = __int64(before) * hp - self.residualDamage + c.args[0];
    const __int64 whole = __int64(self.origNumTroops) * hp;
    const __int64 life = wanted < whole ? wanted : whole;
    // Rounding up once leaves no wound for whole creatures.
    self.numTroops = 1 + int((life - 1) / hp);
    self.residualDamage = int(__int64(self.numTroops) * hp - life);
    recounted(self);
    return number(c, self.numTroops - before);
}

int stackAffect(army& self, Call& c)
{
    if (unsigned(c.args[0]) >= kNumSpellsAndCreatureEffects || c.args[1] < 1 || unsigned(c.args[2]) > eMasteryExpert)
        return fault(c, "an effect needs a spell, a number of rounds and a rank from 0 to 3");
    if (!standing(self))
        return refuse(c, "the stack has fallen");
    self.SetSpellInfluence(c.args[0], c.args[1], TSkillMastery(c.args[2]), findHero(c.args[3]));
    return Done;
}

int stackImbue(army& self, Call& c)
{
    const int spell = c.args[0], percent = c.args[3];
    if ((spell != eSpellShield && spell != eSpellAirShield && spell != eSpellFireShield) || c.args[1] < 1 ||
        unsigned(c.args[2]) > eMasteryExpert || percent < 0 || percent > 1000)
        return fault(c, "one of the three shields needs a number of rounds, a rank from 0 to 3 and 0 to 1000 percent");
    if (!standing(self))
        return refuse(c, "the stack has fallen");
    const bool fresh = !self.spellInfluence[spell];
    self.SetSpellInfluence(spell, c.args[1], TSkillMastery(c.args[2]), NULL);
    if (fresh && spell == eSpellShield)
        self.shieldDamageFactor = percent / 100.0;
    else if (fresh && spell == eSpellAirShield)
        self.airShieldDamageFactor = percent / 100.0;
    else if (fresh)
        self.fire_shield_strength = percent / 100.0;
    return Done;
}

int stackDispel(army& self, Call& c)
{
    if (!combatSpell(c.args[0]))
        return fault(c, "unknown spell");
    if (!self.spellInfluence[c.args[0]])
        return refuse(c, "the spell is not on the stack");
    self.CancelIndividualSpell(c.args[0]);
    return Done;
}

int stackChange(army& self, Call& c)
{
    const int stat = c.args[0], amount = c.args[1], rounds = c.args[2];
    if (unsigned(stat) >= StatCount || rounds < 0)
        return fault(c, "a change needs a known stat and a number of rounds");
    const int before = *statOf(self, stat), least = stat == StatHealth ? 1 : 0;
    const __int64 wanted = __int64(before) + amount;
    if (wanted > INT_MAX || !setStat(self, stat, max(least, int(wanted))))
        return refuse(c, "the number is out of range for this stack");
    const TimedChange change = { BattleStorage::serial(), c.id, stat, *statOf(self, stat) - before, rounds };
    if (rounds && change.amount)
        s_changes.push_back(change);
    return Done;
}

int stackMark(army& self, Call& c)
{
    if (c.args[0] >= TraitFearless && c.args[0] < TraitEnd) {
        markStack(self, c.args[0], c.args[1] != 0);
        return Done;
    }
    // The engine owns the shape of a stack and whether it lives.
    const unsigned fixed = creatureDoubleWide | creatureSiegeWeapon | creatureDead | creatureClone | creatureUnused;
    if (unsigned(c.args[0]) >= TraitFearless || (1U << c.args[0]) & fixed)
        return fault(c, "this trait cannot be changed");
    if (c.args[1])
        self.sMonInfo.attributes |= 1U << c.args[0];
    else
        self.sMonInfo.attributes &= ~(1U << c.args[0]);
    return Done;
}

static GivenSpell spellOf(const army& self)
{
    GivenSpell cast = {eSpellNone, eMasteryNone, 0, 0};
    castsGiven(self, cast);
    return cast;
}

int stackSpell(army& self, Call& c) { return number(c, spellOf(self).spell); }
int stackSpellRank(army& self, Call& c) { return number(c, spellOf(self).rank); }
int stackSpellPower(army& self, Call& c) { return number(c, spellOf(self).power); }

int stackSpellSet(army& self, Call& c)
{
    if (c.args[0] != eSpellNone && (!combatSpell(c.args[0]) || c.args[0] >= kNumSpells))
        return fault(c, "a stack casts a battle spell of a hero, or -1 for none");
    GivenSpell cast = spellOf(self);
    cast.spell = c.args[0];
    giveSpell(self, cast);
    return Done;
}

int stackSpellRankSet(army& self, Call& c)
{
    GivenSpell cast = spellOf(self);
    if (cast.spell < 0 || unsigned(c.args[0]) > eMasteryExpert)
        return fault(c, "a rank from 0 to 3 belongs to a spell, which comes first");
    cast.rank = c.args[0];
    giveSpell(self, cast);
    return Done;
}

int stackSpellPowerSet(army& self, Call& c)
{
    GivenSpell cast = spellOf(self);
    if (cast.spell < 0 || c.args[0] < 0)
        return fault(c, "a power from 0 upward belongs to a spell, which comes first");
    cast.power = c.args[0];
    giveSpell(self, cast);
    return Done;
}

int stackSpellEffect(army& self, Call& c) { return number(c, spellOf(self).effect); }

int stackSpellEffectSet(army& self, Call& c)
{
    GivenSpell cast = spellOf(self);
    if (cast.spell < 0 || c.args[0] < 0)
        return fault(c, "an effect from 0 upward belongs to a spell, which comes first");
    cast.effect = c.args[0];
    giveSpell(self, cast);
    return Done;
}

// The texts of a badge. The last one can be left out.
enum { HintWord, TextWord, LetterWord, Words };

int stackBadge(army& self, Call& c)
{
    std::vector<std::string> words;
    splitRows(c.more, words);
    Badge badge;
    if (!strlen(c.text) || c.args[1] < 0 || words.size() < LetterWord || words.size() > Words)
        return fault(c, "a badge needs a .def file, a frame, a hint and an explanation");
    badge.sprite = c.text;
    badge.frame = c.args[1];
    badge.hint = words[HintWord];
    badge.text = words[TextWord];
    if (words.size() == Words)
        badge.letter = words[LetterWord];
    giveBadge(self, badge);
    return Done;
}

// Spells that ask each target themselves need only a valid one here. All
// others try the target's resistance once, before the cast.
static bool lands(const army& caster, const army& target, SpellID spell, int rank)
{
    combatManager& battle = *gpCombatManager;
    const int side = caster.get_controlling_side();
    if (spellLimits(spell).creatureResistance || !SpellTargetsASingleArmy(spell, rank))
        return battle.ValidSpellTargetArmy(spell, side, &target, true, combatManager::eCasterCreature);
    return battle.SpellCastWorks(spell, side, &target, false, combatManager::eCasterCreature);
}

// The hex plus one that the next Quicksand or Land Mine has to take.
static int s_trap;

int trapHex() { return s_trap - 1; }

int stackTrap(army& self, Call& c)
{
    const int spell = c.args[0], hex = c.args[1];
    if (spell != eSpellQuicksand && spell != eSpellLandMine)
        return fault(c, "only Quicksand and Land Mine lie in hiding");
    combatManager& battle = *gpCombatManager;
    if (!standing(self) || !combatManager::ValidHex(hex) || combatManager::InInvisibleColumn(hex) ||
        (battle.cell[hex].attributes & hexcell::IS_OBSTACLIZED) || battle.cell[hex].HasArmy() || battle.cell[hex].iBodiesInHex)
        return refuse(c, "something is there");
    const int previous = s_trap, quick = gConfig.QuickCombat;
    gConfig.QuickCombat = true;
    s_trap = hex + 1;
    castAs(self, spell, hex, eMasteryExpert, 3, false);
    s_trap = previous;
    gConfig.QuickCombat = quick;
    return Done;
}

// One spell of a rule at a time. A cast inside of it has a depth of its own.
static const struct Blast* s_blast;
struct Blast {
    const Blast* outer;
    int stack, spell, damage, depth;
    bool spares;

    Blast(int caster, int id, int amount, bool friends)
        : outer(s_blast), stack(caster), spell(id), damage(amount), depth(CasterSide::depth() + 1), spares(friends)
    {
        s_blast = this;
    }
    ~Blast() { s_blast = outer; }
    bool casts(int id) const { return id == spell && CasterSide::depth() == depth; }
};

int blastDamage(int spell, int usual)
{
    return s_blast && s_blast->casts(spell) ? s_blast->damage : usual;
}

int blastReaches(const army& target, int spell)
{
    const army* caster = s_blast && s_blast->spares && s_blast->casts(spell) ? findStack(s_blast->stack) : NULL;
    return caster ? &target != caster && target.group != caster->get_controlling_side() : NotSet;
}

int stackBlast(army& self, Call& c)
{
    const int spell = c.args[0], hex = c.args[1], damage = c.args[2];
    if (unsigned(spell) >= kNumSpells || !(akSpellTraits[spell].m_flags & SPELL_FLAG_DAMAGE) ||
        spell == eSpellLandMine || spell == eSpellFireWall || damage < 1)
        return fault(c, "expected a spell that deals damage at once, and how much");
    if (!standing(self))
        return refuse(c, "the stack has fallen");
    if (!aimed(*gpCombatManager, self.get_controlling_side(), SpellID(spell), hex, eMasteryExpert, combatManager::eCasterCreature))
        return refuse(c, "nothing there can be its target");
    const Blast fixed(c.id, spell, damage, c.args[3] != 0);
    castAs(self, spell, combatManager::ValidHex(hex) ? hex : combatManager::INVALID_HEX_INDEX, eMasteryExpert, 1, false);
    return Done;
}

int stackCast(army& self, Call& c)
{
    const int spell = c.args[0], hex = c.args[1], rank = c.args[2], power = c.args[3];
    if (!combatSpell(spell) || twoTargets(spell) || unsigned(rank) > eMasteryExpert || power < 0)
        return fault(c, "a spell needs a battle spell with one target, a rank from 0 to 3 and its power");
    if (!standing(self))
        return refuse(c, "the stack has fallen");
    if (!aimed(*gpCombatManager, self.get_controlling_side(), SpellID(spell), hex, rank, combatManager::eCasterCreature))
        return refuse(c, "nothing there can be its target");
    const army* target = combatManager::ValidHex(hex) ? gpCombatManager->cell[hex].get_army() : NULL;
    if (target && !lands(self, *target, SpellID(spell), rank))
        return refuse(c, "the target resists");
    castAs(self, spell, combatManager::ValidHex(hex) ? hex : combatManager::INVALID_HEX_INDEX, rank,
           min(power, INT_MAX / 100), false);
    return Done;
}

// Part of a stack shoots, or is asked what it would do.
static struct { int stack, count, percent; } s_volley;

struct VolleyScope {
    VolleyScope(int stack, int count, int percent)
    {
        s_volley.stack = stack;
        s_volley.count = count;
        s_volley.percent = percent;
    }
    ~VolleyScope() { s_volley.stack = NoStack; }
};

bool volley(const army& stack, int& count, int& percent)
{
    if (!s_volley.stack || stackHandle(&stack) != s_volley.stack)
        return false;
    count = s_volley.count;
    percent = s_volley.percent;
    return true;
}

static bool validPart(const army& self, int count, int percent)
{
    return count > 0 && count <= self.numTroops && percent > 0 && percent <= 10000;
}

static army* victim(army& self, Call& c)
{
    army* target = findStack(c.args[0]);
    if (!target || target == &self || !standing(self) || !standing(*target) || self.IsIncapacitated() ||
        !combatManager::ValidHex(self.gridIndex) || !combatManager::ValidHex(target->gridIndex))
        return NULL;
    return target;
}

int stackStrike(army& self, Call& c)
{
    army* target = victim(self, c);
    if (!target || self.get_attack_direction(target) == COMBAT_DIRECTION_NONE)
        return refuse(c, "the stack cannot reach it");
    self.followUp(target);
    return Done;
}

int stackSplash(army& self, Call& c)
{
    army* target = victim(self, c);
    if (!target)
        return refuse(c, "the stack cannot reach it");
    if (c.args[1] < 1)
        return fault(c, "a splash needs a positive base damage");
    i32 damage = 0, killed = 0;
    self.DamageEnemy(target, &damage, &killed, c.args[2] != 0, true, NULL, c.args[1]);
    gpCombatManager->PowEffect(eSpellEffectNone, true);
    gpCombatManager->damage_message(self.GetName(), self.numTroops, damage, target, killed);
    return Done;
}

int stackArmed(army& self, Call& c)
{
    return number(c, standing(self) && !self.cannot_attack() && !self.spellInfluence[eSpellBerserk] &&
                     (self.armyType != eCreatureBallista || self.get_controller()) && self.can_shoot(NULL));
}

int stackForecast(army& self, Call& c)
{
    army* target = victim(self, c);
    if (!validPart(self, c.args[1], c.args[2]))
        return fault(c, "a forecast needs 1 to all creatures and 1 to 10000 percent");
    if (!target || (self.armyType == eCreatureBallista && !self.get_controller()))
        return number(c, 0);
    const VolleyScope part(c.id, c.args[1], c.args[2]);
    return number(c, max(0, self.adjust_damage(target, self.ComputeBaseDamage(true), c.args[3] != 0, true,
                                               self.joustBonus, NULL)));
}

// The damage of a shot that a rule has fixed, 0 for any other.
static int s_fixedShot;
// The stack whose turn comes first may have fallen to such a shot.
static bool s_bombarded;

int fixedShot() { return s_fixedShot; }

bool bombarded()
{
    const bool was = s_bombarded;
    s_bombarded = false;
    return was;
}

int stackBombard(army& self, Call& c)
{
    army* target = victim(self, c);
    if (c.args[1] < 1)
        return fault(c, "a shot needs a positive damage");
    if (!target || !self.Is(creatureShootingArmy))
        return refuse(c, "the stack cannot shoot at it");
    combatManager& b = *gpCombatManager;
    const ECombatSide group = b.currArmyGroup, control = b.currControl;
    const int index = b.currArmyIndex, hex = b.giNextActionGridIndex, previous = s_fixedShot;
    army* selector = b.m_selectorArmy;
    const unsigned attempt = BattleStorage::serial();
    b.giNextActionGridIndex = target->gridIndex;
    b.currControl = self.get_controlling_side();
    b.currArmyGroup = self.group;
    b.currArmyIndex = self.index;
    b.m_selectorArmy = &self;
    self.groupToAttack = target->group;
    self.indexToAttack = target->index;
    self.targetCellIndex = target->gridIndex;
    s_fixedShot = c.args[1];
    self.openingShot(target);
    s_fixedShot = previous;
    if (BattleStorage::serial() != attempt)
        return Done;
    b.giNextActionGridIndex = hex;
    b.currControl = control;
    b.currArmyGroup = group;
    b.currArmyIndex = index;
    b.m_selectorArmy = selector;
    s_bombarded = true;
    return Done;
}

int stackVolley(army& self, Call& c)
{
    army* target = victim(self, c);
    if (!validPart(self, c.args[1], c.args[2]))
        return fault(c, "a volley needs 1 to all creatures and 1 to 10000 percent");
    if (!target || (self.armyType == eCreatureBallista && !self.get_controller()) || !self.can_shoot(NULL))
        return refuse(c, "the stack cannot shoot at it");
    combatManager& b = *gpCombatManager;
    const ECombatSide group = b.currArmyGroup, control = b.currControl;
    const int index = b.currArmyIndex, action = b.giNextAction, extra = b.giNextActionExtra;
    const int first = b.giNextActionGridIndex, second = b.giNextActionGridIndex2, aim = c.args[0];
    const unsigned attempt = BattleStorage::serial();
    b.currControl = self.get_controlling_side();
    b.currArmyGroup = self.group;
    b.currArmyIndex = self.index;
    b.giNextAction = COMBAT_ACTION_ARMY_SHOOT_ATTACK;
    b.giNextActionExtra = 0;
    b.giNextActionGridIndex = target->gridIndex;
    b.giNextActionGridIndex2 = combatManager::INVALID_HEX_INDEX;
    self.targetCellIndex = target->gridIndex;
    {
        const VolleyScope part(c.id, c.args[1], c.args[2]);
        self.openingShot(target);
    }
    if (BattleStorage::serial() != attempt)
        return Done;
    ordered(b, c.id, COMBAT_ACTION_ARMY_SHOOT_ATTACK, b.giNextActionGridIndex, aim);
    b.currControl = control;
    b.currArmyGroup = group;
    b.currArmyIndex = index;
    b.giNextAction = action;
    b.giNextActionExtra = extra;
    b.giNextActionGridIndex = first;
    b.giNextActionGridIndex2 = second;
    return Done;
}

static int command(army& self, Call& c, int order)
{
    return giveOrder(*gpCombatManager, self, order) ? Done : refuse(c, "no order of the player is expected");
}

int stackWait(army& self, Call& c) { return command(self, c, COMBAT_ACTION_ARMY_WAIT); }
int stackDefend(army& self, Call& c) { return command(self, c, COMBAT_ACTION_ARMY_DEFENSE); }

int stackAwaits(army& self, Call& c)
{
    return number(c, expectsOrder(*gpCombatManager, self));
}

int stackShoot(army& self, Call& c)
{
    army* target = victim(self, c);
    if (!target || !self.Is(creatureShootingArmy) || self.sMonInfo.numShots < 1)
        return refuse(c, "the stack cannot shoot at it");
    self.targetCellIndex = target->gridIndex;
    self.shootAt(target);
    return Done;
}

int stackMove(army& self, Call& c)
{
    combatManager& battle = *gpCombatManager;
    if (!standing(self) || !combatManager::ValidHex(c.args[0]) || self.IsIncapacitated())
        return refuse(c, "the stack cannot move there");
    const ECombatSide group = battle.currArmyGroup, control = battle.currControl;
    const int index = battle.currArmyIndex;
    const unsigned attempt = BattleStorage::serial();
    battle.currArmyGroup = self.group;
    battle.currArmyIndex = self.index;
    battle.currControl = self.get_controlling_side();
    const bool open = self.Is(creatureFlyingArmy) ? self.ValidFlight(c.args[0], true) : self.ValidPath(c.args[0], true);
    const bool moved = open && self.move_to(c.args[0], true);
    if (BattleStorage::serial() == attempt) {
        battle.currArmyGroup = group;
        battle.currArmyIndex = index;
        battle.currControl = control;
    }
    return moved ? Done : refuse(c, "no way leads there");
}

int stackDismiss(army& self, Call& c)
{
    combatManager& battle = *gpCombatManager;
    if (roundNow() >= FirstRound) {
        if (!standing(self))
            return refuse(c, "the stack has fallen");
        // PowEffect removes its spells and lets it vanish without a body.
        self.sMonInfo.attributes |= creatureSacrificed | creatureGreyColoring;
        self.bAllUnitsKilled = true;
        self.numTroops = self.origNumTroops = 0;
        battle.PowEffect(eSpellEffectSacrifice_Slay, true);
        return Done;
    }
    self.remove_aura();
    self.remove_binding();
    battle.RemoveArmyFromGrid(self);
    // Nobody misses it, and another stack may take the place in the list.
    self.numTroops = self.origNumTroops = 0;
    self.sMonInfo.attributes |= creatureDead | creatureSummoned | creatureDone;
    return Done;
}

int stackActivate(army& self, Call& c)
{
    combatManager& battle = *gpCombatManager;
    if (!standing(self) || battle.InPlacementPhase)
        return refuse(c, "the stack cannot act");
    self.new_turn();
    if (gpCombatManager == &battle && findStack(c.id) == &self && standing(self))
        battle.SetNextArmy(ECombatSide(self.group), self.index);
    return Done;
}

int stackBecome(army& self, Call& c)
{
    const int unit = c.args[0], count = c.args[1];
    if (!ordinaryUnit(unit) || count < 1 || count > INT_MAX / max(1, int(akCreatureTypeTraits[unit].hitPoints)))
        return fault(c, "a new shape needs a creature of this map and a positive count");
    if (!standing(self) || self.Is(creatureSiegeWeapon) || !formFits(self, unit))
        return refuse(c, "the new shape does not fit here");
    self.changeForm(TCreatureType(unit), count);
    return Done;
}

int stackSettle(army& self, Call& c)
{
    const int unit = c.args[0], count = c.args[1], initial = c.args[2];
    if (!ordinaryUnit(unit) || count < 0 || initial < count || initial < 1)
        return fault(c, "settling needs a creature, a count and at least as many before");
    if (!battleSettles())
        return refuse(c, "the battle is not over");
    self.armyType = TCreatureType(unit);
    self.numTroops = count;
    self.origNumTroops = initial;
    return Done;
}

int stackShow(army& self, Call& c)
{
    if (c.args[0] < 0 || c.args[0] >= kNumSpellEffects)
        return fault(c, "unknown picture effect");
    if (!onScreen(*gpCombatManager))
        return refuse(c, "nobody is watching");
    gpCombatManager->SpellEffect(c.args[0], &self, combatManager::DEFAULT_FRAME_DELAY, false);
    return Done;
}

}
}
