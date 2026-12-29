#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "town.h"
#include "herospec.h"
#include "artifact.h"
#include "creaturetype.h"
#include "army.h"
#include "cmbtmgr.h"
#include "era_creature_bank.h"
#include "era_deploy.h"
#include "era_creatures.h"
#include "era_battle_memory.h"
#include "era_before_battle.h"
#include "era_difficulty.h"
#include "era_engineering.h"
#include "era_rounds.h"
#include "era_site_battle.h"
#include "bridge.h"

#include <limits.h>
#include <string.h>

namespace Era {

namespace {
enum Stage {
    FormationStage = BattleDeployStageFormation, CommanderStage = BattleDeployStageCommander,
    RescueStage = BattleDeployStageRescue, OpeningStage = BattleDeployStageOpening,
    FieldStage = BattleDeployStageField, OpenedStage = BattleDeployStageOpened,
    ArenaStage = BattleDeployStageArena, GuardsStage = BattleDeployStageGuards,
    PlacedStage = BattleDeployStagePlaced, ReinforceStage = BattleDeployStageReinforce
};
enum { Slots = combatManager::MAX_COMBAT_ARMIES + 1 };

void describeLeader(const hero* actor, DeployLeader& leader)
{
    leader.id = leader.specialty = -1;
    if (!actor || unsigned(actor->id) >= kNumHeroes)
        return;
    leader.id = actor->id;
    const THeroSpecificAbility& ability = akHeroSpecificAbilities[actor->id];
    if (ability.m_type == eHeroAbilitySecondarySkill)
        leader.specialty = ability.m_subject;
    int i;
    for (i = 0; i < kNumSecSkills; ++i)
        leader.skills[i] = actor->SSLevel[i];
    for (i = 0; i < kNumArtifactTypes; ++i)
        leader.worn[i] = actor->IsWieldingArtifact(TArtifact(i));
}

void describeLeaders(BattleDeploy& e, const combatManager& battle)
{
    for (int side = 0; side < 2; ++side) {
        const hero* actor = battle.Heroes[side];
        if (actor && (unsigned(actor->hero_class) >= kNumHeroClasses || unsigned(actor->playerOwner) >= kNumPlayers))
            actor = NULL;
        e.human[side] = battle.IsHuman[side] != 0;
        describeLeader(actor, e.leaders[side]);
        if (e.leaders[side].id >= 0)
            engineering(actor, e.leaders[side].plan);
    }
}

// Field reinforcements may use the siege columns reserved during formation.
// The adjacent square matters even when the inserted stack itself is narrow.
void field(BattleDeploy& e, const combatManager& battle)
{
    e.surrounded = battle.IsSurrounded != 0;
    e.fortified = battle.fortificationLevel > eFortificationNone;
    siteDeployment(e);
    int i;
    for (i = 0; i < COMBAT_GRID_CELLS; ++i)
        e.blocked[i] = battle.cell[i].HasArmy() ||
            (e.stage == ReinforceStage && (battle.cell[i].attributes & hexcell::IS_OBSTACLIZED)) ||
            ((e.stage == GuardsStage || e.stage == PlacedStage || e.stage == ReinforceStage) &&
             (battle.cell[i].obstacleIndex >= 0 || combatManager::InInvisibleColumn(i) || battle.HexIsBlocked(i)));
    for (i = 0; i < 3; ++i)
        e.wide[i] = (akCreatureTypeTraits[eCreatureBallista + i].attributes & creatureDoubleWide) != 0;
    describeLeaders(e, battle);
    for (int side = 0; side < 2; ++side) {
        for (i = 0; i < Slots; ++i) {
            const army& stack = battle.Armies[side][i];
            const int index = side * Slots + i;
            e.vacant[index] = i < combatManager::MAX_COMBAT_ARMIES && combatManager::openArmySlot(stack);
            snapshotStack(e.stacks[index], i < battle.numArmies[side] ? &stack : NULL);
        }
    }
}

void board(BattleDeploy& e, const combatManager& battle, bool surrounded)
{
    e.surrounded = surrounded;
    e.fortified = battle.fortificationLevel > eFortificationNone;
    siteDeployment(e);
    for (int i = 0; i < COMBAT_GRID_CELLS; ++i) {
        const hexcell& cell = battle.cell[i];
        e.blocked[i] = combatManager::InInvisibleColumn(i) || cell.HasArmy() ||
                       cell.obstacleIndex >= 0 || battle.HexIsBlocked(i);
    }
    // Carts alone stand in the visible area. The other siege weapons
    // and towers have reserved positions outside it.
    if (!surrounded && !skipMachines()) {
        e.blocked[combatManager::LEFT_AMMOCART_GRIDINDEX] = true;
        e.blocked[combatManager::RIGHT_AMMOCART_GRIDINDEX] = true;
    }
}

bool reserve(const BattleDeploy& e, bool* occupied, int hex)
{
    if (!combatManager::ValidHex(hex) || e.blocked[hex] || occupied[hex])
        return false;
    occupied[hex] = true;
    return true;
}

// The principal cell of a wide stack is its rear. The second cell
// points in the direction of the enemy. Validate swaps as one layout.
//
//    attacker  [0][+]  --->       <---  [-][0]  defender
bool fits(const BattleDeploy& e, const int* proposed)
{
    bool occupied[COMBAT_GRID_CELLS] = {false};
    for (int i = 0; i < 14; ++i) {
        const DeploySlot& slot = e.slots[i];
        if (slot.unit < 0) {
            if (proposed[i])
                return false;
            continue;
        }
        const int hex = proposed[i] ? proposed[i] : slot.hex;
        if (!reserve(e, occupied, hex) ||
            (slot.wide && !reserve(e, occupied, hex + (i < 7 ? 1 : -1))))
            return false;
    }
    return true;
}

// Validate the full projected footprint, the nine placement limit and
// every existing target before army::Init or a stat change becomes visible.
bool validField(const BattleDeploy& e, const BattleDeployResult& r, combatManager* battle)
{
    bool occupied[COMBAT_GRID_CELLS] = {false};
    int placed = 0;
    bool gap[2] = {false};
    int i;
    for (i = 0; i < 2 * Slots; ++i) {
        const DeployChange& edit = r.stacks[i];
        // AddArmy fills the first available slot. Skipping one would
        // put the reinforcement outside the active army count.
        if (e.vacant[i] && !edit.unit)
            gap[i / Slots] = true;
        if (!edit.unit && !edit.hex && !edit.extra && !edit.morale && !edit.health && !edit.attack && !edit.defense)
            continue;
        if (!battle || gpCombatManager != battle || e.stage == GuardsStage || e.stage == PlacedStage ||
            e.stage == ReinforceStage)
            return false;
        const int side = i / Slots;
        const army& old = battle->Armies[side][i % Slots];
        if (edit.unit) {
            if (++placed > 9 || gap[side] || unsigned(edit.unit - eCreatureBallista) >= 3 || !e.vacant[i] ||
                !combatManager::openArmySlot(old) || !reserve(e, occupied, edit.hex) ||
                (edit.extra && (e.blocked[edit.extra] || occupied[edit.extra])))
                return false;
            if (e.wide[edit.unit - eCreatureBallista]) {
                const int front = edit.hex + (side ? -1 : 1);
                if (front / COMBAT_GRID_ROW_STRIDE != edit.hex / COMBAT_GRID_ROW_STRIDE ||
                    !reserve(e, occupied, front))
                    return false;
            }
        } else if (edit.hex || edit.extra || resolveStack(e.stacks[i]) != &old)
            return false;
        const TCreatureTypeTraits& t = edit.unit ? akCreatureTypeTraits[edit.unit] : old.sMonInfo;
        if (t.hitPoints > INT_MAX - edit.health || t.attackSkill > INT_MAX - edit.attack ||
            t.defenseSkill > INT_MAX - edit.defense)
            return false;
    }
    return true;
}

void applyField(const BattleDeployResult& r, combatManager* battle)
{
    if (!battle)
        return;
    int i;
    for (i = 0; i < 2 * Slots; ++i) {
        const DeployChange& edit = r.stacks[i];
        if (edit.unit)
            battle->placeArmyAt(ECombatSide(i / Slots), i % Slots, TCreatureType(edit.unit), 1, edit.hex, 0, 0);
    }
    for (i = 0; i < 2 * Slots; ++i) {
        const DeployChange& edit = r.stacks[i];
        if (!edit.morale && !edit.health && !edit.attack && !edit.defense)
            continue;
        army& a = battle->Armies[i / Slots][i % Slots];
        if (edit.morale)
            a.sMonInfo.attributes &= ~creatureNoMorale;
        if (edit.health) {
            a.sMonInfo.hitPoints += edit.health;
            a.origHitPoints = a.sMonInfo.hitPoints;
        }
        a.sMonInfo.attackSkill += edit.attack;
        a.sMonInfo.defenseSkill += edit.defense;
    }
}

bool validTerrain(const BattleDeploy& e, const BattleDeployResult& r)
{
    static const BattleTerrain empty = {0};
    if (!r.setTerrain)
        return !memcmp(&r.terrain, &empty, sizeof empty);
    const BattleChampion& c = r.terrain.champion;
    if (e.stage != ArenaStage || c.slot % Slots == combatManager::MAX_COMBAT_ARMIES ||
        (c.unit && !unitAvailable(c.unit)))
        return false;
    bool end = false;
    int i, total = 0;
    for (i = 0; i < 7; ++i) {
        const int n = r.terrain.guards[i];
        if (n > INT_MAX - total)
            return false;
        total += n;
    }
    // BF:O permits overlaps and edge cells. The engine reads a dense
    // list and stops at the first missing obstacle.
    for (i = 0; i < 90; ++i) {
        const Obstacle& wall = r.terrain.walls[i];
        if (!wall.hex)
            end = true;
        if (end && (wall.id || wall.hex))
            return false;
    }
    return true;
}

bool validArrivals(const BattleDeploy& e, const BattleArrivals& plan)
{
    static const BattleArrivals empty = {{{0}}};
    if (e.stage != GuardsStage && e.stage != PlacedStage && e.stage != ReinforceStage)
        return !memcmp(&plan, &empty, sizeof empty);
    if (!validReinforcements(plan.stacks))
        return false;
    int i;
    if (e.stage == ReinforceStage) {
        // The script chooses the final cells from the current board.
        // Check the whole wave before adding any of its stacks.
        bool occupied[COMBAT_GRID_CELLS] = {false};
        int room[2] = {0, 0};
        for (i = 0; i < 2 * Slots; ++i)
            if (e.vacant[i])
                ++room[i / Slots];
        for (i = 0; i < 15; ++i) {
            const GuardHex& stack = plan.stacks[i];
            if (!stack.count)
                continue;
            const int side = stack.ally ? 0 : 1;
            if (!room[side]-- || !reserve(e, occupied, stack.hex) ||
                (e.footprint[stack.unit] == 2 && !reserve(e, occupied, stack.hex + (side ? -1 : 1))))
                return false;
        }
        if (plan.radius)
            return false;
    }
    for (i = 0; i < 20; ++i)
        if (plan.mines[i] && combatManager::InInvisibleColumn(plan.mines[i]))
            return false;
    for (i = 0; i < 10; ++i)
        if (plan.sand[i] && combatManager::InInvisibleColumn(plan.sand[i]))
            return false;
    return true;
}

// Positions are provisional until all subscribers finish. A rejected
// edit leaves the previous complete plan for the next subscriber.
bool accept(BattleDeploy& e, const BattleDeployResult& r, combatManager* battle)
{
    int i;
    for (i = 0; i < 14 && !r.positions[i]; ++i) {}
    const bool positions = i < 14;
    const bool commander = r.commanderHex || r.support || r.number;
    const bool rescue = r.groups || r.rescueHex;
    if ((positions && e.stage != FormationStage) || (commander && e.stage != CommanderStage) ||
        (rescue && e.stage != RescueStage))
        return false;
    // Each listener sees the preceding accepted ranks. Check both sides
    // before applying a single edit, even for an otherwise valid layout.
    for (i = 0; i < 2 * kNumSecSkills; ++i) {
        if (!r.skillChanges[i])
            continue;
        const DeployLeader& leader = e.leaders[i / kNumSecSkills];
        const int level = leader.skills[i % kNumSecSkills] + r.skillChanges[i];
        if (e.stage != OpeningStage || leader.id < 0 || level < eMasteryNone || level > eMasteryExpert)
            return false;
    }
    if (!validTerrain(e, r) || !validArrivals(e, r.arrivals) || !validField(e, r, battle))
        return false;
    if (r.setTerrain)
        e.terrain = r.terrain;
    if (e.stage == OpeningStage) {
        for (i = 0; i < 2 * kNumSecSkills; ++i)
            e.leaders[i / kNumSecSkills].skills[i % kNumSecSkills] += r.skillChanges[i];
    } else if (positions) {
        if (!fits(e, r.positions))
            return false;
        for (i = 0; i < 14; ++i)
            if (r.positions[i])
                e.slots[i].hex = r.positions[i];
    } else if (commander) {
        if ((r.commanderHex && e.blocked[r.commanderHex]) || (r.support != 0) != (r.number != 0) ||
            (r.support && e.limit && (e.surrounded || r.number > e.limit)))
            return false;
        if (r.commanderHex)
            e.commanderHex = r.commanderHex;
        if (r.support) {
            e.support = r.support;
            e.number = r.number;
        }
    } else if (rescue) {
        if ((r.groups && (r.groups > e.enemies || e.enemies % r.groups)) ||
            (r.rescueHex && combatManager::InInvisibleColumn(r.rescueHex)))
            return false;
        if (r.groups)
            e.groups = r.groups;
        if (r.rescueHex)
            e.rescueHex = r.rescueHex;
    }
    return true;
}

} // namespace

static void deploy(BattleDeploy& e, combatManager* battle = NULL)
{
    Listener who;
    for (bool more = firstListener(onBattleDeploy, who); more; more = nextListener(who)) {
        if (battle)
            field(e, *battle);
        BattleMemory cells(who, e.left, e.right);
        BattleDeployResult r = {{{0}}};
        if (!emitOne(who, e, r) || !cells.prepare(r.left, r.right))
            continue;
        if (!accept(e, r, battle)) {
            rejectRequest(who, "invalid battle placement, count or phase");
            continue;
        }
        cells.commit();
        applyField(r, battle);
        if (battle && (e.stage == GuardsStage || e.stage == PlacedStage || e.stage == ReinforceStage))
            placeArrivals(*battle, r.arrivals);
    }
}

BattleSkills::BattleSkills(hero* left, hero* right)
{
    m_owner[0] = left;
    m_owner[1] = right;
    memset(m_saved, -1, sizeof(m_saved));
    if (!handles(onBattleDeploy))
        return;
    BattleDeploy e = {0};
    e.stage = OpeningStage;
    e.site = e.side = e.hero = -1;
    int side;
    for (side = 0; side < 2; ++side)
        describeLeader(m_owner[side], e.leaders[side]);
    deploy(e);
    for (side = 0; side < 2; ++side) {
        if (e.leaders[side].id < 0)
            continue;
        for (int i = 0; i < kNumSecSkills; ++i) {
            signed char& skill = m_owner[side]->SSLevel[i];
            if (skill != e.leaders[side].skills[i]) {
                m_saved[side][i] = skill;
                skill = static_cast<signed char>(e.leaders[side].skills[i]);
            }
        }
    }
}

BattleSkills::~BattleSkills()
{
    for (int side = 0; side < 2; ++side)
        for (int i = 0; i < kNumSecSkills; ++i)
            if (m_saved[side][i] >= 0)
                m_owner[side]->SSLevel[i] = m_saved[side][i];
}

OpeningFormation::OpeningFormation(const combatManager& battle, bool surrounded)
{
    // A formation maps the occupied slots to starting rows.
    // A surrounded army uses fixed hexes instead. With seven stacks,
    // the attackers A start inside the defenders D.
    //
    //          row   normal      surrounded (15 visible columns)
    //           0    A0  D0       .D.....D......D
    //           1                ...............
    //           2    A1  D1       ...............
    //           3                .....A...A.....
    //           4    A2  D2       ...............
    //           5    A3  D3      .D..A..A..A...D
    //           6    A4  D4       ...............
    //           7                .....A...A.....
    //           8    A5  D5       ...............
    //           9                ...............
    //          10    A6  D6       .D............D
    static const int initial_positions[2][armyGroup::ARMY_GROUP_SLOT_COUNT] = {
        { 1, 35, 69, 86, 103, 137, 171 },
        { 15, 49, 83, 100, 117, 151, 185 }
    };
    static const int spread_rows[armyGroup::ARMY_GROUP_SLOT_COUNT][armyGroup::ARMY_GROUP_SLOT_COUNT] = {
        { 3, 0, 0, 0, 0, 0, 0 },
        { 1, 5, 0, 0, 0, 0, 0 },
        { 1, 3, 5, 0, 0, 0, 0 },
        { 0, 2, 4, 6, 0, 0, 0 },
        { 0, 1, 3, 5, 6, 0, 0 },
        { 0, 1, 2, 4, 5, 6, 0 },
        { 0, 1, 2, 3, 4, 5, 6 }
    };
    static const int grouped_rows[armyGroup::ARMY_GROUP_SLOT_COUNT][armyGroup::ARMY_GROUP_SLOT_COUNT] = {
        { 3, 0, 0, 0, 0, 0, 0 },
        { 2, 4, 0, 0, 0, 0, 0 },
        { 2, 3, 4, 0, 0, 0, 0 },
        { 1, 2, 4, 5, 0, 0, 0 },
        { 1, 2, 3, 4, 5, 0, 0 },
        { 0, 1, 2, 4, 5, 6, 0 },
        { 0, 1, 2, 3, 4, 5, 6 }
    };
    BattleDeploy e = {0};
    e.side = e.hero = -1;
    e.stage = FormationStage;
    int side;
    for (side = 0; side < 2; ++side) {
        const hero* leader = battle.Heroes[side];
        const armyGroup& group = *battle.ArmyGroups[side];
        const bool grouped = leader && (leader->formation & hero::GroupedFormation) && battle.IsHuman[side];
        const int layout = group.GetNumArmies() - 1;
        int placed = 0;
        for (int i = 0; i < 7; ++i) {
            DeploySlot& slot = e.slots[side * 7 + i];
            slot.unit = group.armies[i];
            slot.ordinal = -1;
            if (slot.unit == eCreatureNone)
                continue;
            slot.ordinal = placed;
            slot.count = group.numTroops[i];
            slot.wide = (akCreatureTypeTraits[slot.unit].attributes & creatureDoubleWide) != 0;
            if (surrounded)
                slot.hex = bankHex(side, placed);
            else {
                const int ordinal = grouped ? grouped_rows[layout][placed] : spread_rows[layout][placed];
                slot.hex = initial_positions[side][ordinal];
            }
            ++placed;
        }
    }
    const bool active = handles(onBattleDeploy);
    if (surrounded || active)
        board(e, battle, surrounded);
    if (surrounded) {
        // Bank configuration validates distinct anchors before the troop
        // types are known. Check their footprints once the two armies meet.
        int unchanged[14] = {0};
        if (!fits(e, unchanged)) {
            for (int j = 0; j < 14; ++j)
                if (e.slots[j].ordinal >= 0)
                    e.slots[j].hex = bankHex(j / 7, e.slots[j].ordinal, true);
        }
    }
    if (active)
        deploy(e);
    for (int j = 0; j < 14; ++j)
        hex[j] = e.slots[j].hex;
}

void commanderDeployment(BattleDeploy& e, const combatManager& battle, int side, bool bank)
{
    e.stage = CommanderStage;
    e.side = side;
    e.hero = battle.Heroes[side]->id;
    board(e, battle, bank);
    deploy(e);
}

void fieldDeployment(combatManager& battle)
{
    if (!handles(onBattleDeploy))
        return;
    BattleDeploy e = {0};
    e.stage = FieldStage;
    e.side = e.hero = -1;
    deploy(e, &battle);
}

void planArena(BattleDeploy& e)
{
    e.stage = ArenaStage;
    deploy(e);
}

void addSiteTroops(combatManager& battle, bool placed)
{
    BattleDeploy e = {0};
    siteDeployment(e);
    if (e.site < 0)
        return;
    e.stage = placed ? PlacedStage : GuardsStage;
    e.side = e.hero = -1;
    deploy(e, &battle);
}

void reinforce(combatManager& battle)
{
    BattleDeploy e = {0};
    if (!BattlePreparation::wandering(e.encounter))
        return;
    e.stage = ReinforceStage;
    e.side = e.hero = -1;
    challenge(e.options);
    int i;
    for (i = 0; i < 112; ++i)
        e.roster[i] = gDwellingType[i / 14][i % 14];
    for (i = 0; i < 197; ++i)
        if (unitAvailable(i))
            e.footprint[i] = (akCreatureTypeTraits[i].attributes & creatureDoubleWide) ? 2 : 1;
    deploy(e, &battle);
}

void openedDeployment(const combatManager& battle)
{
    if (!handles(onBattleDeploy))
        return;
    BattleDeploy e = {0};
    e.stage = OpenedStage;
    e.site = e.side = e.hero = -1;
    describeLeaders(e, battle);
    deploy(e);
}

void rescueDeployment(BattleDeploy& e)
{
    e.stage = RescueStage;
    e.site = e.side = e.hero = -1;
    e.groups = 1;
    deploy(e);
}

} // namespace Era
