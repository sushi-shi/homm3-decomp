#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "army.h"
#include "soundmgr.h"
#include "creaturetype.h"
#include "cmbtmgr.h"
#include "combatwindow.h"
#include "csprite.h"
#include "misc.h"
#include "era.h"
#include "era_factions.h"
#include "era_field.h"
#include "era_site_battle.h"
#include "era_repairs.h"
#include "era_dialog.h"
#include "era_difficulty.h"
#include "era_mastery.h"
#include "era_engineering.h"
#include "era_officers.h"
#include "era_field_training.h"
#include "era_hits.h"
#include "era_strikes.h"
#include "era_damage.h"
#include "era_machines.h"
#include "era_instinct.h"
#include "era_health_bars.h"
#include "era_commanders.h"
#include "era_battle.h"
#include "era_battle_hooks.h"
#include "era_actions.h"
#include "era_rounds.h"
#include "battle_turns.h"
#include "era_magic.h"
#include "era_ranks.h"
#include "era_talents.h"
#include "modpicture.h"
#include "artifact.h"
#include "text.h"
#include "kb.h"
#include "inputmgr.h"
#include "winmgr.h"
#include "era_creatures.h"
#include "bridge.h"
#include "state.h"
#include "hero.h"
#include "town.h"
#include "mapcell.h"

#include <limits.h>
#include <stdio.h>
#include <string.h>

namespace Era {
static void replace(std::string& line, const char* key, const char* value)
{
    size_t pos = line.find(key);
    if (pos != std::string::npos)
        line.replace(pos, strlen(key), value);
}

static void show(const army* stack, const char* text, TSpellEffectID effect,
                 const char* sound = NULL)
{
    if (!text[0] || !gpCombatManager || gpCombatManager->IsQuickCombat() || !gpCombatManager->mainWindow)
        return;
    std::string line = text;
    const char* name = stack->GetName();
    replace(line, "@mon@", name);
    replace(line, "@halfling@", name);
    gpCombatManager->mainWindow->combat_message(line.c_str(), true, false);
    // ES 750 and 995 all use SN:P followed by BM:V.
    // The animation starts with the sound and never waits for it to finish.
    if (sound)
        launch_sample(sound);
    if (effect != eSpellEffectNone)
        gpCombatManager->SpellEffect(effect, const_cast<army*>(stack), 100, false);
}

void actionNotice(const army& actor, const char* text, bool frenzy)
{
    show(&actor, text, frenzy ? eSpellEffectFrenzy : eSpellEffectNone, frenzy ? "FRENZY.wav" : NULL);
}

static int remaining(const army* stack)
{
    return stackHealth(stack->numTroops, stack->sMonInfo.hitPoints, stack->residualDamage);
}

const char* battlefield(combatManager& battle, const type_point& point, const char* standard)
{
    if (!handles(onBattlefield) || !point.is_valid() || siteFog())
        return standard;
    NewmapCell* tile = gpGame->get_cell(point);
    Battlefield e = {tile->get_map_object(), tile->objectIndex, tile->GroundSet, battle.m_magicTerrain,
                     battle.Heroes[1] != NULL && !randomLeader(), battle.combatTown != NULL, battle.IsQuickCombat()};
    BattlefieldResult r = {0};
    if (!emit(e,r) || !r.stem[0] || strspn(r.stem, "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789") != strlen(r.stem))
        return standard;
    static char files[101][13];
    int count = 0;
    for (int i = -1; i < 100; ++i) {
        char file[20];
        if (i < 0)
            sprintf(file, "Bk%s.pcx", r.stem);
        else
            sprintf(file, "Bk%s%d.pcx", r.stem, i);
        if (bitmapAvailable(file) || ResourceManager::HasModPicture(file))
            strcpy(files[count++], file);
    }
    if (!count)
        return standard;
    Backdrop choice = { count, tile->GroundIndex & 255 };
    BackdropResult pick = {0};
    if (!emit(choice,pick) || pick.index >= count)
        return standard;
    return files[pick.index];
}

int armor(const army* enemy, const army* target, int defense)
{
    defense = creatureArmor(enemy, target, commanderDefense(enemy, defense));
    return defense == 0 ? 0 : machineArmor(enemy, defense);
}

// Penetration belongs to this damage calculation, including previews.
// No change to a defender survives into a different hit or a counter.
int shotDefense(const army& shooter, const army& target, int defense)
{
    if (!handles(onBolt) || defense <= 0)
        return defense;
    Bolt e = {shooter.armyType, shooter.gridIndex, target.gridIndex, defense,
              target.get_spell_time(eSpellAirShield) != 0};
    BoltResult r = {0, defense};
    return emit(e,r) ? max(0,min(defense,r.defense)) : defense;
}

// Choose the adjacent direction most closely aligned with the bolt.
// Horizontal coordinates count half hexes. The diagonal unit vectors
// have horizontal component 1 and vertical component sqrt(3).
//
//      . .             . .  R
//     A . T R         A . T T
//      . .             . .  .
army* piercingTarget(combatManager& b, const army& shooter, const army& target, int& percent)
{
    percent = 0;
    if (!handles(onBolt) || !combatManager::ValidHex(shooter.gridIndex) ||
        !combatManager::ValidHex(target.gridIndex) || shooter.get_controlling_side() == target.group ||
        shooter.get_controlling_side() == target.get_controlling_side())
        return NULL;
    Bolt e = {shooter.armyType, shooter.gridIndex, target.gridIndex, 0,
              target.get_spell_time(eSpellAirShield) != 0};
    BoltResult r = {0};
    if (!emit(e, r) || r.pierce < 1 || r.pierce > 100)
        return NULL;
    percent = r.pierce;
    int hex = b.giNextActionGridIndex;
    if (!combatManager::ValidHex(hex) || b.cell[hex].get_army() != &target)
        hex = target.gridIndex;
    const int from = shooter.gridIndex;
    const int dy = b.GridY(hex)-b.GridY(from);
    const int dx = 2*(b.GridX(hex)-b.GridX(from)) + int(b.RowIsOdd(b.GridY(from))) - int(b.RowIsOdd(b.GridY(hex)));
    const bool east = dx > 0 || (!dx && shooter.group == COMBAT_ATTACKER);
    ECombatDirection direction;
    if (abs(dx) >= 3*abs(dy))
        direction = east ? COMBAT_DIRECTION_EAST : COMBAT_DIRECTION_WEST;
    else if (dy < 0)
        direction = east ? COMBAT_DIRECTION_NORTHEAST : COMBAT_DIRECTION_NORTHWEST;
    else
        direction = east ? COMBAT_DIRECTION_SOUTHEAST : COMBAT_DIRECTION_SOUTHWEST;
    hex = b.gAdjacentIndex[hex][direction];
    if (combatManager::ValidHex(hex) && b.cell[hex].get_army() == &target)
        hex = b.gAdjacentIndex[hex][direction];
    if (!combatManager::ValidHex(hex))
        return NULL;
    army* rear = b.cell[hex].get_army();
    return rear && rear != &target && rear->numTroops > 0 && !rear->Is(creatureDead) &&
           rear->group != shooter.get_controlling_side() &&
           rear->get_controlling_side() != shooter.get_controlling_side() ? rear : NULL;
}

static bool vacant(combatManager& battle, int hex)
{
    return combatManager::ValidHex(hex) && !combatManager::InInvisibleColumn(hex) &&
        !battle.cell[hex].HasArmy() && !(battle.cell[hex].attributes & hexcell::IS_OBSTACLIZED);
}

bool openHex(combatManager& battle, int hex)
{
    return vacant(battle,hex) && !battle.IsInMoat(hex,NULL) && !battle.HexIsBlocked(hex);
}

// OnStackToStackDamage, at the end of army::adjust_damage. Of the real hits only
// blows and shots come here.
int stackDamage(const army* attacker, const army* defender, int damage, bool ranged, bool simulated)
{
    damage = combatClamp(damage);
    const int untouched = damage;
    damage = damaging(attacker, *defender, attacker->get_controller(), -1, untouched, damage, ranged, simulated);
    if (ranged)
        damage = machineDamage(attacker,defender,damage,untouched,simulated);
    if (!simulated && openingShot())
        damage = openingShot();
    damage = weighHit(attacker,defender,damage,untouched,ranged,simulated);
    return adjustImpact(*attacker, *defender, untouched, damage, ranged, !simulated);
}

// OnMonsterPhysicalDamage for blows and shots. "lands" is false for a blow that
// the scripts have stopped, which still counts in the report with its damage.
int physicalDamage(const army* attacker, const army* defender, int damage, bool ranged, bool indirect,
                   bool& lands, int* preyHp, bool* blind)
{
    if (preyHp)
        *preyHp = 0;
    if (blind)
        *blind = false;
    bool blocked = false;
    const int kind = hitKind(attacker,ranged,indirect);
    damage = strikeHit(attacker,defender,damage,ranged,indirect,false,blocked);
    if (kind != kindBehind)
        damage = physicalImpact(PhysicalReaction, *attacker, *defender, damage, ranged, indirect, blocked, NULL, blind);
    damage = physicalImpact(PhysicalSecondary, *attacker, *defender, damage, ranged, indirect, blocked);
    damage = strikeHit(attacker,defender,damage,ranged,indirect,true,blocked);
    damage = physicalImpact(PhysicalImpact, *attacker, *defender, damage, ranged, indirect, blocked, preyHp);
    lands = !blocked;
    return damage;
}

bool avoidSpell(const army* target, bool indirect)
{
    if (!handles(onAvoidSpell) || !indirect)
        return false;
    AvoidSpell e = { target->armyType, indirect, target->IsIncapacitated() };
    AvoidSpellResult r = {0};
    if (!emit(e, r) || !r.evade)
        return false;
    show(target, r.log, eSpellEffectPartialBlock);
    return true;
}

static int rangeTo(const army* stack, int hex)
{
    int distance = combatManager::get_distance(stack->gridIndex, hex);
    if (stack->Is(creatureDoubleWide)) {
        int back = stack->gridIndex + stack->OffsetToFront(COMBAT_DIRECTION_NONE);
        int fromBack = combatManager::get_distance(back, hex);
        if (fromBack < distance)
            distance = fromBack;
    }
    return distance;
}

bool hasStackOrders()
{
    return handles(onStackAction);
}

// One order, one author. The action word keeps the selected listener,
// operation and modifier through targeting, networking and execution.
static bool option(army* who, army* target, bool computer, int selection,
                   StackActionResult& result, int* choice)
{
    if (!handles(onStackAction) || !who || !target || who == target ||
        who->numTroops <= 0 || target->numTroops <= 0 || !unitAvailable(who->armyType) ||
        !ordinaryUnit(target->armyType) || who->IsIncapacitated() ||
        who->Is(creatureDead | creatureClone) || target->Is(creatureDead | creatureClone) ||
        !gpCombatManager || gpCombatManager->InPlacementPhase || who->sMonInfo.hitPoints <= 0 ||
        target->sMonInfo.hitPoints <= 0 || (__int64)who->sMonInfo.hitPoints*who->numTroops > INT_MAX ||
        (__int64)target->sMonInfo.hitPoints*target->numTroops > INT_MAX ||
        !combatManager::ValidHex(who->gridIndex) || !combatManager::ValidHex(target->gridIndex) ||
        gpCombatManager->get_current_army() != who || gpCombatManager->currControl != who->get_controlling_side() ||
        !stackGeneration(*who) || !stackGeneration(*target) ||
        gpCombatManager->cell[who->gridIndex].get_army() != who ||
        gpCombatManager->cell[target->gridIndex].get_army() != target)
        return false;
    StackAction e = { who->armyType };
    strncpy(e.name, who->GetName(), sizeof(e.name) - 1);
    e.count = who->numTroops;
    e.initial = who->origNumTroops;
    e.health = remaining(who);
    e.hp = who->sMonInfo.hitPoints;
    e.casts = who->sMonInfo.m_numSpells;
    e.impaired = who->get_spell_time(eSpellBerserk) != 0 || who->get_spell_time(eSpellHypnotize) != 0;
    e.speed = who->GetSpeed();
    e.distance = rangeTo(who, target->gridIndex);
    if (target->Is(creatureDoubleWide)) {
        int back = rangeTo(who, target->gridIndex + target->OffsetToFront(COMBAT_DIRECTION_NONE));
        if (back < e.distance)
            e.distance = back;
    }
    e.alternate = selection >= 0 ? (selection & 4) != 0 :
        computer || (gpInputManager && (gpInputManager->GetCurrQuals() & MESSAGE_MODIFIER_SHIFT_KEYS));
    e.computer = computer;
    e.enemy = target->group != gpCombatManager->currControl &&
              target->get_controlling_side() != gpCombatManager->currControl;
    e.target = target->armyType;
    strncpy(e.targetName, target->GetName(), sizeof(e.targetName) - 1);
    e.living = target->Is(creatureAlive) && !target->Is(creatureUndead);
    e.summoned = target->Is(creatureSummoned | creatureClone | creatureSacrificed) ||
                 target->numTroopsBattleResurrected > 0 || unsigned(target->origPos) >= 7;
    e.machine = target->Is(creatureSiegeWeapon);
    e.tier = target->sMonInfo.level;
    e.fight = target->sMonInfo.baseFightValue;
    for (int id = 0; id < kNumCreatureAndSiegeWeaponTypes && id < sizeof(e.baseFight)/sizeof(e.baseFight[0]); ++id)
        e.baseFight[id] = akCreatureTypeTraits[id].baseFightValue;
    e.targetHp = target->sMonInfo.hitPoints;
    e.remaining = remaining(target);
    e.number = target->numTroops;
    Listener handler;
    if (!e.hp || !e.targetHp || !e.remaining || !firstListener(onStackAction, handler))
        return false;
    do {
        if (selection >= 0 && handler.index != unsigned(selection) >> 3)
            continue;
        StackActionResult r = {0};
        if (!emitOne(handler, e, r) || !r.action)
            continue;
        if (selection >= 0 && r.action != (selection & 3))
            return false;
        const bool validDamage = r.action == 1 && e.enemy && r.damage > 0;
        const bool validSacrifice = r.action == 2 && !e.enemy && !e.summoned && target->group == who->group &&
            !who->Is(creatureSummoned) && !target->get_spell_time(eSpellHypnotize) &&
            e.casts > 0 && r.count > 0 && r.count <= e.initial && r.lost >= 0 && r.lost < e.hp &&
            (__int64)r.count * e.hp - r.lost > e.health;
        if ((!validDamage && !validSacrifice) || !validCue(r.cue)) {
            rejectRequest(handler, "unavailable stack order");
            continue;
        }
        if (choice)
            *choice = (handler.index << 3) | (e.alternate ? 4 : 0) | r.action;
        result = r;
        return true;
    } while (nextListener(handler));
    return false;
}

bool stackAction(army* who, army* target, bool computer, bool apply, std::string* hint, int* cursor, int* selection)
{
    StackActionResult r = {0};
    const int chosen = apply && gpCombatManager ? gpCombatManager->giNextActionExtra : -1;
    if ((apply && chosen < 0) || !option(who, target, computer, chosen, r, selection))
        return false;
    if (hint)
        *hint = r.hover;
    if (cursor)
        *cursor = r.action == 1 ? SELECT_CREATURE_SPELL : SELECT_SACRIFICE;
    if (!apply)
        return true;
    combatManager& b = *gpCombatManager;
    if (r.action == 1) {
        showCue(*target, r.cue);
        target->Damage(min(r.damage,remaining(target)));
        b.PowEffect(eSpellEffectNone, 0);
        b.checkRebirth();
    } else {
        // A sacrifice bypasses dodge, retaliation and on-hit powers.
        target->sMonInfo.attributes |= creatureSacrificed;
        target->Damage(remaining(target));
        target->bShowPowEffect = true;
        who->numTroops = r.count;
        who->residualDamage = r.lost;
        woundSeen(*who);
        --who->sMonInfo.m_numSpells;
        b.PowEffect(eSpellEffectSacrifice_Slay, 1);
        showCue(*who, r.cue);
    }
    return true;
}

// The AI selects an ordinary stack order. Validation, payment and turn
// consumption then take the same path as a player's click.
bool autoAction(army* who)
{
    if (!hasStackOrders() || !who || !gpCombatManager)
        return false;
    combatManager& b = *gpCombatManager;
    int score = INT_MAX, chosen = -1;
    army* best = NULL;
    for (int side = 0; side < combatManager::NUM_SIDES; ++side) {
        for (int i = 0; i < b.numArmies[side]; ++i) {
            army* candidate = &b.Armies[side][i];
            StackActionResult r = {0};
            int selection;
            if (option(who, candidate, true, -1, r, &selection) && (!best || r.rank < score)) {
                best = candidate;
                score = r.rank;
                chosen = selection;
            }
        }
    }
    if (!best)
        return false;
    b.giNextAction = COMBAT_ACTION_STACK_ABILITY;
    b.giNextActionGridIndex = best->gridIndex;
    b.giNextActionExtra = chosen;
    return true;
}

// BM:C and BH:C ask about the live occupant. The cell names the same
// stack for either hex of a wide creature and stores its corpses separately.
bool firstSpellTargetLives(const combatManager& b, int hex)
{
    if (!combatManager::ValidHex(hex))
        return false;
    const hexcell& cell = b.cell[hex];
    if (unsigned(cell.armyGroup) >= combatManager::NUM_SIDES ||
        unsigned(cell.armyIndex) >= combatManager::MAX_COMBAT_ARMIES)
        return false;
    const army& stack = b.Armies[cell.armyGroup][cell.armyIndex];
    return stack.armyType != eCreatureNone && stack.numTroops > 0;
}

// BM:C lets a stack cast even when it is not its turn.
void castAs(const army& who, int spell, int hex, int mastery, int power, bool look)
{
    if (who.numTroops <= 0)
        return;
    combatManager& b = *gpCombatManager;
    if (look && !firstSpellTargetLives(b,hex))
        return;
    const ECombatSide group = b.currArmyGroup;
    const int index = b.currArmyIndex;
    const unsigned attempt = BattleStorage::serial();
    b.currArmyGroup = ECombatSide(who.group);
    b.currArmyIndex = who.index;
    b.CastSpell(SpellID(spell), hex, combatManager::eCasterCreature, -1, TSkillMastery(mastery), power);
    if (gpCombatManager == &b && BattleStorage::serial() == attempt) {
        b.currArmyGroup = group;
        b.currArmyIndex = index;
    }
}

// A creature's spell, power and count come from its physical slot.
// Hypnotize changes only the controlling hero.
const army& spellCasterSlot(const combatManager& battle)
{
    return *battle.get_current_army();
}

// era.dll wraps CastSpell (0x5A0140, wrapper 0x4724B0). A script lets a creature cast
// outside of its turn: its traps, walls and curses then belong to the side that commands
// it, which is the other one for a hypnotized stack. All casts restore the
// acting stack and controller on return (0x47259A).
int CasterSide::depth()
{
    return BattleStorage::turns().castDepth;
}

CasterSide::CasterSide(combatManager& battle, int kind)
    : m_battle(plugins() ? &battle : NULL), m_attempt(BattleStorage::serial())
{
    if (!m_battle)
        return;
    ++BattleStorage::turns().castDepth;
    m_control = battle.currControl;
    m_group = battle.currArmyGroup;
    m_index = battle.currArmyIndex;
    if (kind == combatManager::eCasterCreature && unsigned(m_group) < 2 &&
        unsigned(m_index) < combatManager::MAX_COMBAT_ARMIES)
        battle.currControl = battle.get_current_army()->get_controlling_side();
}

CasterSide::~CasterSide()
{
    if (!m_battle || BattleStorage::serial() != m_attempt)
        return;
    --BattleStorage::turns().castDepth;
    if (m_battle != gpCombatManager)
        return;
    m_battle->currControl = ECombatSide(m_control);
    m_battle->currArmyGroup = ECombatSide(m_group);
    m_battle->currArmyIndex = m_index;
}

// During an ordinary answer, the striker becomes the acting stack for
// spell attribution. Track the answer explicitly for damage modifiers.
// The Gnolls' first strike leaves both roles with the original attacker.
Answer::Answer(const army& striker)
    : m_battle(plugins() && !answering() ? gpCombatManager : NULL), m_attempt(BattleStorage::serial())
{
    if (!m_battle)
        return;
    BattleTurns& turns = BattleStorage::turns();
    turns.turnGroup = m_battle->currArmyGroup;
    turns.turnIndex = m_battle->currArmyIndex;
    const army* stack = turnStack();
    turns.turnGeneration = stack ? stackGeneration(*stack) : 0;
    m_battle->currArmyGroup = striker.group;
    m_battle->currArmyIndex = striker.index;
    turns.answering = true;
}

Answer::~Answer()
{
    if (!m_battle || BattleStorage::serial() != m_attempt)
        return;
    BattleTurns& turns = BattleStorage::turns();
    turns.answering = false;
    if (m_battle == gpCombatManager) {
        m_battle->currArmyGroup = ECombatSide(turns.turnGroup);
        m_battle->currArmyIndex = turns.turnIndex;
    }
}

bool answering()
{
    return BattleStorage::turns().answering;
}

const army* turnStack()
{
    if (!gpCombatManager)
        return NULL;
    const BattleTurns& turns = BattleStorage::turns();
    const int side = turns.answering ? turns.turnGroup : int(gpCombatManager->currArmyGroup);
    const int slot = turns.answering ? turns.turnIndex : gpCombatManager->currArmyIndex;
    if (unsigned(side) >= 2 || unsigned(slot) > combatManager::MAX_COMBAT_ARMIES)
        return NULL;
    const army* actor = &gpCombatManager->Armies[side][slot];
    if (turns.answering && turns.turnGeneration && stackGeneration(*actor) != turns.turnGeneration)
        return NULL;
    return actor;
}
}
