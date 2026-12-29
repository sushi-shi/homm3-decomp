#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "army.h"
#include "cmbtmgr.h"
#include "creaturetype.h"
#include "spelldefs.h"
#include "inputmgr.h"
#include "era.h"
#include "era_actions.h"
#include "era_battle_hooks.h"
#include "era_creature_bank.h"
#include "era_battle_memory.h"
#include "era_field.h"
#include "era_factions.h"
#include "town.h"
#include "widget.h"
#include "combatwindow.h"
#include "era_rule_combat.h"
#include "era_strikes.h"
#include "era_world_impl.h"
#include "bridge.h"

#include <limits.h>
#include <string.h>

// A battle hook hands over the battle and its stacks by their numbers.
// Rules read and change them through src/Game/era_world_battle.cpp.
namespace Era {

// The attempt whose stacks are on the field.
static unsigned s_open;

bool battleOpen()
{
    return s_open && s_open == BattleStorage::serial() && gpCombatManager;
}

static bool s_settles;
// Set while stackTurn asks the rules, and the order they gave meanwhile.
static bool s_turning;
static int s_waitingFor = -1, s_waitingOrder;

bool battleSettles()
{
    return s_settles && battleOpen();
}

int stackHandle(const army* stack)
{
    if (!stack || stack->armyType == eCreatureNone)
        return -1;
    const int id = stackGeneration(*stack);
    return id > 0 ? id : -1;
}

// The computer weighs its moves on copies of a stack. The rules see the
// stack that the copy was made from.
static int original(const army* stack)
{
    if (!stack || !gpCombatManager || unsigned(stack->group) >= 2 ||
        unsigned(stack->index) >= combatManager::MAX_COMBAT_ARMIES)
        return -1;
    return stackHandle(&gpCombatManager->Armies[stack->group][stack->index]);
}

static char s_picture[24];

// The picture is loaded a little later, so it stays here.
void fieldChosen(combatManager& battle, const type_point& at)
{
    s_picture[0] = 0;
    if (!handles(onFieldChosen) || !at.is_valid())
        return;
    const int terrain = gpGame->get_cell(at)->GroundSet;
    FieldChosen e = { World::squareOf(at.x, at.y, at.z), randomLeader() ? -1 : World::heroHandle(battle.Heroes[1]),
                      battle.combatTown ? int(battle.combatTown->id) : -1, terrain,
                      battle.m_magicTerrain, battle.IsQuickCombat() };
    FieldChosenResult r = { battle.m_magicTerrain };
    if (!emit(e, r))
        return;
    battle.m_magicTerrain = TSpecialTerrainType(r.ground);
    strncpy(s_picture, r.picture, sizeof(s_picture) - 1);
}

const char* fieldPicture(const char* standard) { return s_picture[0] ? s_picture : standard; }

static bool s_laying, s_noTactics;

bool layingField() { return s_laying; }
bool fieldWithoutTactics() { return s_noTactics; }

bool fieldLaid(const combatManager& battle)
{
    FieldLaid e = { 0 };
    FieldLaidResult r = { false, true };
    s_laying = &battle == gpCombatManager && battleOpen();
    if (s_laying)
        emit(e, r);
    s_laying = false;
    s_noTactics = !r.tactics;
    return r.own != 0;
}

static const BattleSides* s_meeting;

BattleSides::~BattleSides() { s_meeting = m_outer; }

bool BattleSides::fights(int who)
{
    for (const BattleSides* sides = s_meeting; sides; sides = sides->m_outer)
        if (who >= 0 && (sides->hero[0] == who || sides->hero[1] == who))
            return true;
    return false;
}

BattleSides::BattleSides(const ::hero* left, const ::hero* right, int defender)
    : human(false), bank(BankFight::active()), m_outer(s_meeting)
{
    s_meeting = this;
    const ::hero* heroes[2] = {left, right};
    player[0] = left ? int(left->playerOwner) : -1;
    player[1] = defender;
    for (int side = 0; side < 2; ++side) {
        hero[side] = World::heroHandle(heroes[side]);
        mana[side] = heroes[side] ? max(0, int(heroes[side]->mana)) : 0;
        if (unsigned(player[side]) >= kNumPlayers)
            player[side] = -1;
        else if (gpGame->IsHuman(player[side]))
            human = true;
    }
}

void heroFights(const BattleSides& battle, const hero& who, int side)
{
    HeroFights e = {who.id, battle.hero[1 - side], battle.player[1 - side], side, battle.human, battle.bank};
    HeroFightsResult r;
    if (handles(onHeroFights) && World::heroHandle(&who) >= 0 && emit(e, r))
        World::settle();
}

void heroFought(const BattleSides& battle, const hero& who, int side, bool won, const armyGroup* before)
{
    if (!handles(onHeroFought) || World::heroHandle(&who) < 0)
        return;
    HeroFought e = {who.id, battle.hero[1 - side], battle.player[1 - side], side, battle.human, battle.bank, won,
                    battle.hero[side] == who.id ? battle.mana[side] : max(0, int(who.mana))};
    HeroFoughtResult r;
    for (int slot = 0; slot < armyGroup::ARMY_GROUP_SLOT_COUNT; ++slot) {
        const bool filled = before && before->armies[slot] != eCreatureNone && before->numTroops[slot] > 0;
        e.army[slot].unit = filled ? int(before->armies[slot]) : -1;
        e.army[slot].count = filled ? int(before->numTroops[slot]) : 0;
    }
    if (emit(e, r))
        World::settle();
}

int raisedSide(const hero& who, int side)
{
    Raising e = {who.id, side};
    RaisingResult r = {1 - side};
    return handles(onRaising) && World::heroHandle(&who) >= 0 && emit(e, r) ? int(r.fallen) : 1 - side;
}

void looting(const hero& winner, const hero& loser, std::vector<type_artifact>& trophies)
{
    Looting e = {World::heroHandle(&winner), World::heroHandle(&loser)};
    LootingResult r = {{-1, -1, -1, -1}};
    if (!handles(onLooting) || e.winner < 0 || e.loser < 0)
        return;
    const bool answered = emit(e, r);
    World::settle();
    for (int i = 0; answered && i < sizeof(r.trophies) / sizeof(r.trophies[0]); ++i)
        if (unsigned(r.trophies[i]) < kNumArtifactTypes)
            trophies.push_back(type_artifact(TArtifact(r.trophies[i])));
}

void battleSetup(combatManager& battle)
{
    s_waitingFor = -1;
    s_open = &battle == gpCombatManager ? BattleStorage::serial() : 0;
    if (!battleOpen())
        return;
    // What came with the army keeps its ranks through any change of shape.
    for (int home = 0; home < 2; ++home)
        for (int place = 0; place < battle.numArmies[home]; ++place) {
            const army& stack = battle.Armies[home][place];
            BattleOrigin* origin = battleOrigin(stack);
            if (origin && Rules::permanent(stack)) {
                origin->type = stack.armyType;
                origin->slot = stack.origPos;
            }
        }
    // The stacks were counted out before the rules could see them.
    if (handles(onStackNumber))
        for (int side = 0; side < 2; ++side)
            for (int slot = 0; slot < battle.numArmies[side]; ++slot)
                battle.Armies[side][slot].set_retaliation_count();
    if (!handles(onBattleSetup))
        return;
    BattleSetup e = {0};
    BattleSetupResult r;
    emit(e, r);
}

void battleStart(combatManager&)
{
    if (!battleOpen() || !handles(onBattleStarted))
        return;
    BattleStarted e = {0};
    BattleStartedResult r;
    emit(e, r);
}

void roundStart(combatManager&)
{
    if (!battleOpen())
        return;
    World::endTimedChanges();
    if (!handles(onRoundStarted))
        return;
    RoundStarted e = {0};
    RoundStartedResult r;
    emit(e, r);
}

void stackEntered(const army& stack)
{
    if (!battleOpen() || !handles(onStackEntered))
        return;
    StackEntered e = {0, stackHandle(&stack)};
    StackEnteredResult r;
    if (e.stack > 0)
        emit(e, r);
}

void stackReady(const army& stack)
{
    if (!battleOpen() || !handles(onStackReady))
        return;
    StackReady e = {0, stackHandle(&stack)};
    StackReadyResult r;
    if (e.stack > 0)
        emit(e, r);
}

void stackTurn(combatManager&, const army& stack, bool again)
{
    if (!battleOpen() || !handles(onStackTurn))
        return;
    StackTurn e = {0, stackHandle(&stack), again};
    StackTurnResult r;
    s_waitingFor = -1;
    s_turning = true;
    if (e.stack > 0)
        emit(e, r);
    s_turning = false;
}

bool expectsOrder(combatManager& battle, const army& stack)
{
    return !battle.InPlacementPhase && unsigned(battle.currControl) < 2 && stack.numTroops > 0 &&
           battle.get_current_army() == &stack && battle.IsLocalHuman[battle.currControl] &&
           !battle.is_computer_action(&stack) && (s_turning || battle.giNextAction == COMBAT_ACTION_NONE);
}

bool giveOrder(combatManager& battle, const army& stack, int order)
{
    if (!expectsOrder(battle, stack) ||
        (order == COMBAT_ACTION_ARMY_WAIT && (battle.is_in_second_phase() || stack.Is(creatureWaiting))))
        return false;
    if (s_turning) {
        s_waitingFor = stackHandle(&stack);
        s_waitingOrder = order;
    } else
        battle.giNextAction = order;
    return true;
}

void takeOrder(combatManager& battle)
{
    const army* stack = s_waitingFor > 0 && battleOpen() ? World::findStack(s_waitingFor) : NULL;
    s_waitingFor = -1;
    if (stack)
        giveOrder(battle, *stack, s_waitingOrder);
}

static int spellOf(const combatManager& battle, int order)
{
    return order == COMBAT_ACTION_CAST_SPELL && unsigned(battle.giNextActionExtra) < kNumSpellsAndCreatureEffects
        ? battle.giNextActionExtra : -1;
}

bool ordering(combatManager& battle)
{
    if (!battleOpen() || !handles(onOrdering))
        return true;
    const int hex = battle.giNextActionGridIndex;
    const bool onField = combatManager::ValidHex(hex);
    Ordering e = {0};
    e.stack = stackHandle(battle.get_current_army());
    e.order = battle.giNextAction;
    e.spell = spellOf(battle, battle.giNextAction);
    e.hex = onField ? hex : -1;
    e.target = onField ? stackHandle(battle.cell[hex].get_army()) : -1;
    e.computer = battle.is_computer_action();
    OrderingResult r = {0};
    if (!emit(e, r) || !r.cancel)
        return true;
    if (e.order == COMBAT_ACTION_CAST_SPELL && unsigned(battle.currControl) < 2) {
        battle.bSpellsCast[battle.currControl] = 1;
        battle.giNextAction = COMBAT_ACTION_SKIP_TURN;
        keepTurn(battle.get_current_army());
        if (!battle.IsQuickCombat() && battle.mainWindow)
            battle.mainWindow->WidgetSetStatus(TCombatWindow::COMBAT_CAST_SPELL_ID,
                                               widget::WIDGET_DIMMED | widget::WIDGET_UPDATE);
    } else
        // The computer would only choose the same order again.
        battle.giNextAction = e.computer || r.lose ? COMBAT_ACTION_SKIP_TURN : COMBAT_ACTION_NONE;
    battle.giNextActionGridIndex = combatManager::INVALID_HEX_INDEX;
    return false;
}

// Whether the hero whose turn it is could cast this spell there instead.
static bool castable(combatManager& battle, int spell, const army* target)
{
    return unsigned(battle.currControl) < 2 && battle.Heroes[battle.currControl] &&
           World::spellMastery(battle, battle.currControl, spell, target) >= 0;
}

void aiming(combatManager& battle)
{
    if (!battleOpen() || !handles(onAiming))
        return;
    const int hex = battle.giNextActionGridIndex;
    const bool onField = combatManager::ValidHex(hex);
    const army* target = onField ? battle.cell[hex].get_army() : NULL;
    Aiming e = {0};
    e.stack = stackHandle(battle.get_current_army());
    e.order = battle.giNextAction;
    e.spell = spellOf(battle, battle.giNextAction);
    e.hex = onField ? hex : -1;
    e.target = stackHandle(target);
    AimingResult r = {e.target, e.spell};
    if (!emit(e, r))
        return;
    if (e.order == COMBAT_ACTION_ARMY_SHOOT_ATTACK && r.aim != e.target) {
        const army* other = World::findStack(r.aim);
        if (other && other->numTroops > 0 && other != battle.get_current_army() &&
            combatManager::ValidHex(other->gridIndex))
            battle.giNextActionGridIndex = other->gridIndex;
    }
    if (e.spell >= 0 && r.spell != e.spell && target && castable(battle, r.spell, target))
        battle.giNextActionExtra = r.spell;
}

void ordered(combatManager& battle, int actor, int order, int hex, int target)
{
    if (!battleOpen() || !handles(onOrdered))
        return;
    Ordered e = {0};
    e.stack = World::findStack(actor) ? actor : -1;
    e.order = order;
    e.spell = spellOf(battle, order);
    e.hex = combatManager::ValidHex(hex) ? hex : -1;
    e.target = World::findStack(target) ? target : -1;
    OrderedResult r;
    emit(e, r);
}

bool hasProposals()
{
    return handles(onProposing);
}

static bool proposed(combatManager& battle, const army* target, bool alternate, bool computer, ProposingResult& r)
{
    const army* stack = battleOpen() && hasProposals() && !battle.InPlacementPhase ? battle.get_current_army() : NULL;
    if (!stack || !target || stack == target || stack->numTroops <= 0 || target->numTroops <= 0 ||
        battle.currControl != stack->get_controlling_side() ||
        !combatManager::ValidHex(stack->gridIndex) || battle.cell[stack->gridIndex].get_army() != stack ||
        !combatManager::ValidHex(target->gridIndex) || battle.cell[target->gridIndex].get_army() != target)
        return false;
    Proposing e = {0, stackHandle(stack), stackHandle(target), alternate, computer};
    memset(&r, 0, sizeof(r));
    if (e.stack <= 0 || e.target <= 0 || !emit(e, r))
        return false;
    r.hover[sizeof(r.hover) - 1] = 0;
    return r.hover[0] != 0;
}

static bool shiftHeld()
{
    return gpInputManager && (gpInputManager->GetCurrQuals() & MESSAGE_MODIFIER_SHIFT_KEYS) != 0;
}

bool hoverProposal(combatManager& battle, const army* target, std::string& line, int& cursor)
{
    ProposingResult r;
    if (!proposed(battle, target, shiftHeld(), false, r))
        return false;
    line = r.hover;
    cursor = r.cursor == 2 ? SELECT_FIRST_AID : r.cursor ? SELECT_SACRIFICE : SELECT_CREATURE_SPELL;
    return true;
}

// First Aid stays the order of a tent, so that lessons and other rules
// about it notice the treatment.
static void order(combatManager& battle, int hex, bool alternate)
{
    battle.giNextAction = battle.get_current_army()->armyType == eCreatureFirstAidTent
        ? COMBAT_ACTION_FIRST_AID_TENT_CURE : COMBAT_ACTION_STACK_ABILITY;
    battle.giNextActionGridIndex = hex;
    battle.giNextActionExtra = alternate;
}

bool clickProposal(combatManager& battle, int hex)
{
    ProposingResult r;
    const bool alternate = shiftHeld();
    if (!combatManager::ValidHex(hex) || !proposed(battle, battle.cell[hex].get_army(), alternate, false, r))
        return false;
    order(battle, hex, alternate);
    return true;
}

bool computerProposal(combatManager& battle, bool give)
{
    if (!hasProposals())
        return false;
    const army* best = NULL;
    int value = 0;
    for (int side = 0; side < 2; ++side)
        for (int slot = 0; slot < battle.numArmies[side]; ++slot) {
            const army* target = &battle.Armies[side][slot];
            ProposingResult r;
            if (proposed(battle, target, true, give, r) && (!best || r.value > value)) {
                best = target;
                value = r.value;
            }
        }
    if (!best)
        return false;
    if (give)
        order(battle, best->gridIndex, true);
    return true;
}

bool performing(combatManager& battle, const army* target)
{
    ProposingResult proposal;
    const bool alternate = battle.giNextActionExtra != 0, computer = battle.is_computer_action();
    if (!proposed(battle, target, alternate, computer, proposal))
        return false;
    Performing e = {0, stackHandle(battle.get_current_army()), stackHandle(target), alternate, computer};
    PerformingResult r = {0};
    return emit(e, r) && r.done;
}

void attacking(const army& source, const army& target, bool ranged)
{
    if (!battleOpen() || !handles(onAttacking))
        return;
    const StrikeFrame* blow = StrikeFrame::current();
    Attacking e = {0};
    e.source = stackHandle(&source);
    e.target = stackHandle(&target);
    e.ranged = ranged;
    e.role = blow ? int(blow->role) : int(StrikeOrdinary);
    e.strike = blow ? blow->ordinal : 1;
    // A wide target covers two hexes and the order names one of them.
    e.hex = gpCombatManager->giNextActionGridIndex;
    if (!combatManager::ValidHex(e.hex) || gpCombatManager->cell[e.hex].get_army() != &target)
        e.hex = target.gridIndex;
    AttackingResult r;
    if (e.source > 0 && e.target > 0 && combatManager::ValidHex(e.hex))
        emit(e, r);
}

bool attacked(const army& source, const army& target, bool ranged, int killed, int landedBase)
{
    if (!battleOpen() || !handles(onAttacked))
        return false;
    const StrikeFrame* blow = StrikeFrame::current();
    Attacked e = {0};
    e.source = stackHandle(&source);
    e.target = stackHandle(&target);
    e.ranged = ranged;
    e.role = blow ? int(blow->role) : int(StrikeOrdinary);
    e.strike = blow ? blow->ordinal : 1;
    e.killed = max(0, killed);
    e.landed = landedBase > 0;
    e.base = max(0, landedBase);
    AttackedResult r = {0};
    return e.source > 0 && e.target > 0 && emit(e, r) && r.silence;
}

int damaging(const army* source, const army& target, const hero* caster, int spell, int base, int amount,
             bool ranged, bool estimate)
{
    if (amount <= 0 || !battleOpen() || !handles(onDamaging))
        return amount;
    const StrikeFrame* blow = estimate ? NULL : StrikeFrame::current();
    Damaging e = {0};
    e.source = estimate ? original(source) : stackHandle(source);
    e.target = estimate ? original(&target) : stackHandle(&target);
    e.hero = World::heroHandle(caster);
    e.spell = unsigned(spell) < kNumSpellsAndCreatureEffects ? spell : -1;
    e.magic = e.spell >= 0;
    e.ranged = ranged;
    // The blast of a shot, a breath or a cloud reaches others than its target.
    e.beside = blow && blow->source == source && blow->target != &target;
    if (e.magic && !estimate && Cast::active(spell) &&
        (gpCombatManager->giNextAction == COMBAT_ACTION_CAST_SPELL ||
         gpCombatManager->giNextAction == COMBAT_ACTION_ARMY_CAST_SPELL))
        e.beside = target.gridIndex != gpCombatManager->giNextActionGridIndex;
    e.base = max(0, base);
    e.estimate = estimate;
    if (e.target <= 0)
        return amount;
    DamagingResult r = {amount};
    return emit(e, r) ? r.amount : amount;
}

void troopsLost(const army& stack, int count)
{
    if (count <= 0 || !battleOpen() || !handles(onTroopsLost))
        return;
    TroopsLost e = {0};
    e.stack = stackHandle(&stack);
    e.count = count;
    // A Fire Shield burns the attacker during its own blow.
    const StrikeFrame* blow = StrikeFrame::current();
    e.source = blow ? stackHandle(blow->source == &stack ? blow->target : blow->source) : -1;
    TroopsLostResult r;
    if (e.stack > 0)
        emit(e, r);
}

void spellCast(combatManager& battle, int spell, int hex, int kind, int rank, int power)
{
    if (!battleOpen() || !handles(onSpellCast) || unsigned(spell) >= kNumSpellsAndCreatureEffects)
        return;
    const bool creature = kind == combatManager::eCasterCreature;
    const hero* caster = !creature && unsigned(battle.currControl) < 2 ? battle.Heroes[battle.currControl] : NULL;
    SpellCast e = {0};
    e.spell = spell;
    e.hex = combatManager::ValidHex(hex) ? hex : -1;
    e.side = battle.currControl;
    e.caster = kind;
    e.hero = World::heroHandle(caster);
    e.source = creature ? stackHandle(battle.get_current_army()) : -1;
    e.rank = rank;
    e.power = max(0, power);
    SpellCastResult r;
    emit(e, r);
}

int stackNumber(const army& stack, StackNumbers number, int value, const army* other, bool ranged, int spell)
{
    if (!battleOpen() || !handles(onStackNumber))
        return value;
    StackNumber e = {0, original(&stack), number, value, original(other), ranged, spell};
    StackNumberResult r = {value};
    return e.stack > 0 && emit(e, r) ? r.value : value;
}

void battleEnds(combatManager&, int winner, bool retreat, bool surrender)
{
    if (!battleOpen())
        return;
    if (handles(onBattleEnded)) {
        BattleEnded e = {0};
        e.winner = unsigned(winner) < 2 ? winner : -1;
        e.retreat = retreat;
        e.surrender = surrender;
        BattleEndedResult r;
        s_settles = true;
        emit(e, r);
        s_settles = false;
    }
    s_open = 0;
}

}
