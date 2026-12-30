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
#include "era_creatures.h"
#include "era_battle_memory.h"
#include "era_field.h"
#include "era_factions.h"
#include "era_hooks.h"
#include "town.h"
#include "widget.h"
#include "combatwindow.h"
#include "era_strikes.h"
#include "era_world_impl.h"
#include "resourcemanager.h"
#include "bridge.h"

#include <limits.h>
#include <map>
#include <string.h>

// A battle hook hands over the battle and its stacks by their numbers.
// Rules read and change them through src/Game/era_world_battle.cpp.
namespace Era {

// The rules get these numbers of the engine as they are. A choice of the
// schema that no longer agrees with them does not compile.
#define ORDER_AGREES(engine, name) (int(engine) == int(FieldOrder##name))
typedef char CheckOrders[ORDER_AGREES(COMBAT_ACTION_NONE, None) && ORDER_AGREES(COMBAT_ACTION_CAST_SPELL, Spell) &&
    ORDER_AGREES(COMBAT_ACTION_ARMY_MOVE, Move) && ORDER_AGREES(COMBAT_ACTION_ARMY_DEFENSE, Defend) &&
    ORDER_AGREES(COMBAT_ACTION_RETREAT, Retreat) && ORDER_AGREES(COMBAT_ACTION_SURRENDER, Surrender) &&
    ORDER_AGREES(COMBAT_ACTION_ARMY_MELEE_ATTACK, Melee) && ORDER_AGREES(COMBAT_ACTION_ARMY_SHOOT_ATTACK, Shoot) &&
    ORDER_AGREES(COMBAT_ACTION_ARMY_WAIT, Wait) && ORDER_AGREES(COMBAT_ACTION_CATAPULT_SHOOT, Wall) &&
    ORDER_AGREES(COMBAT_ACTION_ARMY_CAST_SPELL, CreatureSpell) &&
    ORDER_AGREES(COMBAT_ACTION_FIRST_AID_TENT_CURE, Heal) && ORDER_AGREES(COMBAT_ACTION_SKIP_TURN, Skip) &&
    ORDER_AGREES(COMBAT_ACTION_STACK_ABILITY, Ability) ? 1 : -1];
#undef ORDER_AGREES
typedef char CheckCasters[int(combatManager::eCasterHero) == SpellCastCasterHero &&
    int(combatManager::eCasterCreature) == SpellCastCasterCreature &&
    int(combatManager::eCasterArtifact) == SpellCastCasterArtifact &&
    int(combatManager::eCasterScroll) == SpellCastCasterScroll ? 1 : -1];
typedef char CheckBlows[int(StrikeOrdinary) == BlowRoleAttack && int(StrikePreemptive) == BlowRolePreempt &&
    int(StrikeCounter) == BlowRoleReply && int(StrikeExtraCounter) == BlowRoleExtra ? 1 : -1];

// The attempt whose stacks are on the field.
static unsigned s_open;

bool battleOpen()
{
    return s_open && s_open == BattleStorage::serial() && gpCombatManager;
}

static bool s_settles;
// Set while stackTurn asks the rules, and the order they gave meanwhile.
static bool s_turning;
static int s_waitingFor = CatalogIdNone, s_waitingOrder;

bool battleSettles()
{
    return s_settles && battleOpen();
}

int stackHandle(const army* stack)
{
    if (!stack || stack->armyType == eCreatureNone)
        return CatalogIdNone;
    const int id = stackGeneration(*stack);
    return id > NoStack ? id : CatalogIdNone;
}

// The computer weighs its moves on copies of a stack. The rules see the
// stack that the copy was made from.
int originalStack(const army* stack)
{
    if (!stack || !gpCombatManager || unsigned(stack->group) >= combatManager::NUM_SIDES ||
        unsigned(stack->index) >= combatManager::MAX_COMBAT_ARMIES)
        return CatalogIdNone;
    return stackHandle(&gpCombatManager->Armies[stack->group][stack->index]);
}

static char s_picture[24];
static bool s_noMachines;

bool fieldWithoutMachines() { return s_noMachines; }

// The picture is loaded a little later, so it stays here.
void fieldChosen(combatManager& battle, const type_point& at)
{
    s_picture[0] = 0;
    s_noMachines = false;
    if (!handles(onFieldChosen) || !at.is_valid())
        return;
    const int terrain = gpGame->get_cell(at)->GroundSet;
    FieldChosen e = { World::squareOf(at.x, at.y, at.z),
                      randomLeader() ? eHeroNone : World::heroHandle(battle.Heroes[COMBAT_DEFENDER]),
                      battle.combatTown ? int(battle.combatTown->id) : CatalogIdNone, terrain,
                      battle.m_magicTerrain, battle.IsQuickCombat() };
    FieldChosenResult r = { battle.combatTerrain, battle.m_magicTerrain };
    r.machines = true;
    if (!emit(e, r))
        return;
    battle.combatTerrain = r.terrain;
    s_noMachines = !r.machines;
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

int raisedSide(const hero& who, int side)
{
    return heroNumber(HeroNumberFallen, &who, 1 - side, 1 - side, side) == side ? side : 1 - side;
}

void looting(const hero& winner, const hero& loser, std::vector<type_artifact>& trophies)
{
    Looting e = {World::heroHandle(&winner), World::heroHandle(&loser)};
    LootingResult r = {{eArtifactNone, eArtifactNone, eArtifactNone, eArtifactNone}};
    if (!handles(onLooting) || e.winner < 0 || e.loser < 0)
        return;
    const bool answered = emit(e, r);
    World::settle();
    for (int i = 0; answered && i < sizeof(r.trophies) / sizeof(r.trophies[0]); ++i)
        if (unsigned(r.trophies[i]) < kNumArtifactTypes)
            trophies.push_back(type_artifact(TArtifact(r.trophies[i])));
}

// The traits that rules gave the stacks of this battle, by their number.
static std::map<int, unsigned> s_marks;
// Both armies stand. Until then a stack is formed, afterwards it enters.
static bool s_placed;

void battleOpens(combatManager& battle)
{
    s_waitingFor = CatalogIdNone;
    s_placed = false;
    s_marks.clear();
    clearOrigins();
    s_open = &battle == gpCombatManager ? BattleStorage::serial() : NoAttempt;
}

bool permanent(const army& stack)
{
    return unsigned(stack.origPos) < armyGroup::ARMY_GROUP_SLOT_COUNT &&
           !stack.Is(creatureSummoned | creatureClone | creatureSiegeWeapon) && !figureUnit(stack.armyType);
}

void stackFormed(const army& stack, bool again)
{
    if (!battleOpen() || !handles(onStackFormed))
        return;
    StackFormed e = {World::RunningBattle, stackHandle(&stack), again};
    StackFormedResult r;
    if (e.stack > 0)
        emit(e, r);
}

void armiesFormed(combatManager& battle)
{
    for (int side = 0; side < combatManager::NUM_SIDES; ++side)
        for (int slot = 0; slot < battle.numArmies[side]; ++slot)
            stackFormed(battle.Armies[side][slot], false);
}

bool marked(const army* stack, StackTrait trait)
{
    const std::map<int, unsigned>::const_iterator found = battleOpen() ? s_marks.find(originalStack(stack)) : s_marks.end();
    return found != s_marks.end() && (found->second & (1U << (trait - TraitFearless))) != 0;
}

void markStack(const army& stack, int trait, bool on)
{
    unsigned& marks = s_marks[stackHandle(&stack)];
    const unsigned bit = 1U << (trait - TraitFearless);
    marks = on ? marks | bit : marks & ~bit;
}

bool landing(army& target, int& damage)
{
    if (damage <= 0 || !battleOpen() || !handles(onLanding))
        return true;
    Landing e = {World::RunningBattle, stackHandle(&target)};
    LandingResult r = {damage, false};
    if (e.stack <= 0 || !emit(e, r))
        return true;
    if (r.amount < damage)
        damage = r.amount;
    return !r.blocked;
}

int regenerated(const army& stack, int amount)
{
    if (!battleOpen() || !handles(onRegenerating))
        return amount;
    Regenerating e = {World::RunningBattle, stackHandle(&stack)};
    RegeneratingResult r = {amount};
    return e.stack > 0 && emit(e, r) ? r.amount : amount;
}

void battleSetup(combatManager& battle)
{
    if (!battleOpen())
        return;
    s_placed = true;
    // What came with the army keeps its ranks through any change of shape.
    for (int home = 0; home < combatManager::NUM_SIDES; ++home)
        for (int place = 0; place < battle.numArmies[home]; ++place) {
            const army& stack = battle.Armies[home][place];
            BattleOrigin* origin = battleOrigin(stack);
            if (origin && permanent(stack)) {
                origin->type = stack.armyType;
                origin->slot = stack.origPos;
            }
        }
    // The stacks were counted out before the rules could see them.
    if (handles(onStackNumber))
        for (int side = 0; side < combatManager::NUM_SIDES; ++side)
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
    World::showCounts();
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
    World::showCounts();
}

void stackEntered(const army& stack)
{
    if (!s_placed)
        stackFormed(stack, false);
    if (!battleOpen() || !s_placed || !handles(onStackEntered))
        return;
    StackEntered e = {World::RunningBattle, stackHandle(&stack)};
    StackEnteredResult r;
    if (e.stack > 0)
        emit(e, r);
}

void stackReady(const army& stack)
{
    if (!battleOpen() || !handles(onStackReady))
        return;
    StackReady e = {World::RunningBattle, stackHandle(&stack)};
    StackReadyResult r;
    if (e.stack > 0)
        emit(e, r);
    World::showCounts();
}

void stackTurn(combatManager&, const army& stack, bool again)
{
    if (!battleOpen() || !handles(onStackTurn))
        return;
    StackTurn e = {World::RunningBattle, stackHandle(&stack), again};
    StackTurnResult r;
    s_waitingFor = CatalogIdNone;
    s_turning = true;
    if (e.stack > 0)
        emit(e, r);
    s_turning = false;
}

bool expectsOrder(combatManager& battle, const army& stack)
{
    return !battle.InPlacementPhase && unsigned(battle.currControl) < combatManager::NUM_SIDES && stack.numTroops > 0 &&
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
    s_waitingFor = CatalogIdNone;
    if (stack)
        giveOrder(battle, *stack, s_waitingOrder);
}

static int spellOf(const combatManager& battle, int order)
{
    return order == COMBAT_ACTION_CAST_SPELL && unsigned(battle.giNextActionExtra) < kNumSpellsAndCreatureEffects
        ? battle.giNextActionExtra : eSpellNone;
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
    e.hex = onField ? hex : combatManager::INVALID_HEX_INDEX;
    e.target = onField ? stackHandle(battle.cell[hex].get_army()) : CatalogIdNone;
    e.computer = battle.is_computer_action();
    OrderingResult r = {0};
    if (!emit(e, r) || !r.cancel)
        return true;
    if (e.order == COMBAT_ACTION_CAST_SPELL && unsigned(battle.currControl) < combatManager::NUM_SIDES) {
        battle.bSpellsCast[battle.currControl] = true;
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
    return unsigned(battle.currControl) < combatManager::NUM_SIDES && battle.Heroes[battle.currControl] &&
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
    e.hex = onField ? hex : combatManager::INVALID_HEX_INDEX;
    e.target = stackHandle(target);
    AimingResult r = {e.target, e.spell};
    if (!emit(e, r))
        return;
    if (r.miss && (e.order == COMBAT_ACTION_ARMY_MELEE_ATTACK || e.order == COMBAT_ACTION_ARMY_SHOOT_ATTACK)) {
        battle.giNextActionGridIndex = combatManager::INVALID_HEX_INDEX;
        battle.get_current_army()->sMonInfo.attributes |= creatureDone;
        return;
    }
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
    e.stack = World::findStack(actor) ? actor : CatalogIdNone;
    e.order = order;
    e.spell = spellOf(battle, order);
    e.hex = combatManager::ValidHex(hex) ? hex : combatManager::INVALID_HEX_INDEX;
    e.target = World::findStack(target) ? target : CatalogIdNone;
    OrderedResult r;
    emit(e, r);
    World::showCounts();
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
    Proposing e = {World::RunningBattle, stackHandle(stack), stackHandle(target), alternate, computer};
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
    cursor = r.cursor == ProposingResultCursorHeal ? SELECT_FIRST_AID :
        r.cursor == ProposingResultCursorSacrifice ? SELECT_SACRIFICE : SELECT_CREATURE_SPELL;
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
    for (int side = 0; side < combatManager::NUM_SIDES; ++side)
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
    Performing e = {World::RunningBattle, stackHandle(battle.get_current_army()), stackHandle(target), alternate, computer};
    PerformingResult r = {0};
    Listener who;
    for (bool more = firstListener(onPerforming, who); more; more = nextListener(who))
        if (emitOne(who, e, r) && r.handled)
            return true;
    return false;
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

void struck(const army& source, const army& target, int lost, bool ranged, bool beside)
{
    if (lost <= 0 || !battleOpen() || !handles(onStruck))
        return;
    const StrikeFrame* blow = StrikeFrame::current();
    Struck e = {0};
    e.source = stackHandle(&source);
    e.target = stackHandle(&target);
    e.ranged = ranged;
    e.beside = beside;
    e.role = blow ? int(blow->role) : int(StrikeOrdinary);
    e.lost = lost;
    StruckResult r;
    if (e.source > 0 && e.target > 0)
        emit(e, r);
}

void towerShot(const army& target)
{
    if (!battleOpen() || !handles(onTowerShot))
        return;
    TowerShot e = {World::RunningBattle, stackHandle(&target)};
    TowerShotResult r;
    if (e.target > 0)
        emit(e, r);
}

bool attacked(const army& source, const army& target, bool ranged, int killed, int lost, int landedBase)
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
    e.lost = max(0, lost);
    e.landed = landedBase > 0;
    e.base = max(0, landedBase);
    AttackedResult r = {0};
    return e.source > 0 && e.target > 0 && emit(e, r) && r.silence;
}

SpellTaken::~SpellTaken()
{
    if (!battleOpen() || !handles(onSpellTook) || unsigned(m_spell) >= kNumSpellsAndCreatureEffects ||
        m_stack.spellInfluence[m_spell] == 0)
        return;
    SpellTook e = {World::RunningBattle, stackHandle(&m_stack), m_spell,
                   max(int(eMasteryNone), min(int(eMasteryExpert), m_rank)), World::heroHandle(m_caster)};
    SpellTookResult r;
    if (e.stack > 0)
        emit(e, r);
}

void spellLeft(const army& stack, int spell)
{
    if (!battleOpen() || !handles(onSpellLeft) || unsigned(spell) >= kNumSpellsAndCreatureEffects)
        return;
    SpellLeft e = {World::RunningBattle, stackHandle(&stack), spell,
                   max(int(eMasteryNone), min(int(eMasteryExpert), int(stack.spell_level[spell])))};
    SpellLeftResult r;
    if (e.stack > 0)
        emit(e, r);
}

const char* spellPicture(int effect, const char* standard)
{
    static char s_file[24];
    const int spell = Cast::present();
    if (!standard || !battleOpen() || !handles(onSpellPicture) || unsigned(spell) >= kNumSpellsAndCreatureEffects ||
        akSpellTraits[spell].m_effect != effect || strlen(standard) >= sizeof(s_file))
        return standard;
    SpellPicture e = {World::RunningBattle, spell};
    SpellPictureResult r = {""};
    strcpy(r.sprite, standard);
    if (!emit(e, r) || !strcmp(r.sprite, standard) || !ResourceManager::PointToSpriteResource(r.sprite))
        return standard;
    strcpy(s_file, r.sprite);
    return s_file;
}

static bool s_held;
bool heldOff()
{
    const bool was = s_held;
    s_held = false;
    return was;
}

static bool s_arranged;
bool arranged() { return s_arranged; }
void setArranged(bool phase) { s_arranged = phase; }

int damaging(const army* source, const army& target, const hero* caster, int spell, int base, int amount,
             bool ranged, bool estimate)
{
    if (amount <= 0 || !battleOpen() || !handles(onDamaging))
        return amount;
    const StrikeFrame* blow = estimate ? NULL : StrikeFrame::current();
    Damaging e = {0};
    // A creature's own spell comes from the stack whose turn it is.
    if (!source && !estimate && gpCombatManager->giNextAction == COMBAT_ACTION_ARMY_CAST_SPELL && Cast::active(spell))
        source = gpCombatManager->get_current_army();
    e.source = estimate ? originalStack(source) : stackHandle(source);
    e.target = estimate ? originalStack(&target) : stackHandle(&target);
    e.hero = World::heroHandle(caster);
    e.spell = unsigned(spell) < kNumSpellsAndCreatureEffects ? spell : eSpellNone;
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
    e.role = blow ? int(blow->role) : int(StrikeOrdinary);
    if (e.target <= 0)
        return amount;
    DamagingResult r = {amount};
    if (!emit(e, r))
        return amount;
    if (r.blocked && !estimate && !e.magic)
        s_held = true;
    return r.amount;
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
    e.source = blow ? stackHandle(blow->source == &stack ? blow->target : blow->source) : CatalogIdNone;
    TroopsLostResult r;
    if (e.stack > 0)
        emit(e, r);
}

void spellCast(combatManager& battle, int spell, int hex, int kind, int rank, int power)
{
    if (!battleOpen() || !handles(onSpellCast) || unsigned(spell) >= kNumSpellsAndCreatureEffects)
        return;
    const bool creature = kind == combatManager::eCasterCreature;
    const hero* caster = !creature && unsigned(battle.currControl) < combatManager::NUM_SIDES
        ? battle.Heroes[battle.currControl] : NULL;
    SpellCast e = {0};
    e.spell = spell;
    e.hex = combatManager::ValidHex(hex) ? hex : combatManager::INVALID_HEX_INDEX;
    e.side = battle.currControl;
    e.caster = kind;
    e.hero = World::heroHandle(caster);
    e.source = creature ? stackHandle(battle.get_current_army()) : CatalogIdNone;
    e.rank = rank;
    e.power = max(0, power);
    SpellCastResult r;
    emit(e, r);
}

static bool onGrid(const combatManager& battle, const army& stack)
{
    return stack.armyType > eCreatureNone && stack.numTroops > 0 && !stack.Is(creatureDead) &&
           combatManager::ValidHex(stack.gridIndex) && battle.cell[stack.gridIndex].get_army() == &stack;
}

army* spellReaches(combatManager& battle, army& target, int spell, int caster, int& reflection)
{
    const int side = battle.currControl;
    const SpellID id = SpellID(spell);
    const combatManager::TSpellCasterType source = combatManager::TSpellCasterType(caster);
    // A spell that another one sets off, or that is on its way back already,
    // is not the order any more.
    if (!battleOpen() || !handles(onSpellReaches) || CasterSide::depth() != 1 || battle.bBattleOver ||
        reflection != combatManager::INVALID_HEX_INDEX || unsigned(side) > COMBAT_DEFENDER ||
        !combatManager::ValidHex(battle.giNextActionGridIndex) ||
        battle.cell[battle.giNextActionGridIndex].get_army() != &target ||
        (source == combatManager::eCasterHero && battle.giNextActionExtra != spell) ||
        target.group == side || target.get_controlling_side() == side || !onGrid(battle, target) ||
        !battle.ValidSpellTargetArmy(id, side, &target, true, source))
        return &target;
    SpellReaches e = {0};
    e.spell = spell;
    e.side = side;
    e.caster = caster;
    e.target = stackHandle(&target);
    SpellReachesResult r = {e.target, CatalogIdNone};
    if (e.target <= 0 || !emit(e, r) || battle.bBattleOver)
        return &target;
    army* taker = World::findStack(r.taker);
    if (!taker || (taker != &target && (!onGrid(battle, *taker) || taker->IsIncapacitated() ||
                                        taker->get_controlling_side() == side ||
                                        !battle.ValidSpellTargetArmy(id, side, taker, true, source))))
        return &target;
    const army* back = World::findStack(r.mirror);
    if (back && back->armyType != eCreatureArrowTower && onGrid(battle, *back) &&
        back->get_controlling_side() == side &&
        battle.SpellCastWorkChance(id, side, back, true, true, source) > 0.0)
        reflection = back->gridIndex;
    return taker;
}

static int askNumber(const army& stack, StackNumbers number, int value, int base, const army* other, bool ranged, int spell,
                     bool friendly)
{
    if (!battleOpen() || !handles(onStackNumber))
        return value;
    StackNumber e = {World::RunningBattle, originalStack(&stack), number, base, originalStack(other), ranged, spell, friendly};
    StackNumberResult r = {value};
    return e.stack > 0 && emit(e, r) ? r.value : value;
}

int stackNumber(const army& stack, StackNumbers number, int value, const army* other, bool ranged, int spell, bool friendly)
{
    return askNumber(stack, number, value, value, other, ranged, spell, friendly);
}

int stackNumber(const army& stack, StackNumbers number, int value, int base, int spell)
{
    return askNumber(stack, number, value, base, NULL, false, spell, false);
}

Reply answers(const army& stack, const army& attacker, bool ranged)
{
    if (stack.retaliationCount <= 0 || stack.spellInfluence[eSpellStoneGaze])
        return NoReply;
    const int value = stackNumber(stack, NumberAnswer, !ranged && stack.can_retaliate(attacker), &attacker, ranged);
    return value <= 0 ? NoReply : value == ReplyAfter ? ReplyAfter : ReplyBefore;
}

int failure(const army& stack, int spell, int percent, bool friendly)
{
    return stackNumber(stack, NumberFailure, percent, NULL, false, spell, friendly);
}

int extraBlows(const army& source, const army& target, bool ranged)
{
    return max(0, min(20, stackNumber(source, NumberBlows, 0, &target, ranged)));
}

int towerShots(const combatManager& battle)
{
    int shots = 1;
    for (int side = COMBAT_DEFENDER; side >= COMBAT_ATTACKER; --side)
        if (battle.Heroes[side])
            shots = heroNumber(HeroNumberTowerShots, battle.Heroes[side], shots, 1, side);
    return max(0, min(20, shots));
}

void battleEnds(combatManager&, int winner, bool retreat, bool surrender)
{
    if (!battleOpen())
        return;
    if (handles(onBattleEnded)) {
        BattleEnded e = {0};
        e.winner = unsigned(winner) < combatManager::NUM_SIDES ? winner : COMBAT_WINNER_NONE;
        e.retreat = retreat;
        e.surrender = surrender;
        BattleEndedResult r;
        s_settles = true;
        emit(e, r);
        s_settles = false;
    }
    s_open = NoAttempt;
}

}
