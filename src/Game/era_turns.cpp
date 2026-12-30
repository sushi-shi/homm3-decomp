// The order shown by H3.ERA.BattleQueue.dll. The bar is a prediction, so subsequent
// decisions to wait and extra turns granted by good morale enter only after the action.
#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "army.h"
#include "cmbtmgr.h"
#include "era.h"
#include "era_choices.h"
#include "era_turns.h"
#include "era_machines.h"
#include "resourcemanager.h"
#include "spell_type.h"

#include <stdio.h>

namespace Era {
bool queueInstalled()
{
    return installed() && ResourceManager::PointToSpriteResource("BQframes.def") != NULL;
}

namespace {
enum Kind { Keep, Top, Bottom, Siege, Creature, Ballista, Tent, Absent };

// Match the siege action's target test, including the keep in a Citadel
// and the two side towers in a Castle. A broken gate is only one lost target.
static bool catapultTarget(combatManager& battle, const army& stack)
{
    if (battle.fortificationLevel == eFortificationNone || (plugins() && !stack.get_controller()))
        return false;
    for (int i = 0; i < kNumWallTargets; ++i)
        if (battle.valid_wall_target(TWallTargetId(i)))
            return true;
    return false;
}

static Kind kindOf(combatManager& battle, const army& stack)
{
    switch (stack.armyType) {
    case eCreatureNone:
    case eCreatureAmmoCart:
        return Absent;
    case eCreatureArrowTower:
        if (stack.gridIndex == combatManager::UPPER_TOWER_GRIDINDEX)
            return battle.get_wall_strength(eTargetUpperTower) > 0 ? Top : Absent;
        if (stack.gridIndex == combatManager::LOWER_TOWER_DRAW_GRIDINDEX)
            return battle.get_wall_strength(eTargetLowerTower) > 0 ? Bottom : Absent;
        return battle.get_wall_strength(eTargetMainBuilding) > 0 ? Keep : Absent;
    case eCreatureCatapult:
        if (fieldCatapult(&stack))
            return Creature;
        return catapultTarget(battle, stack) ? Siege : Absent;
    case eCreatureBallista:
        return Ballista;
    case eCreatureFirstAidTent:
        return Tent;
    default:
        return Creature;
    }
}

static int speedIn(const army& stack, int round)
{
    if (!round)
        return stack.GetSpeed();
    int speed = stack.sMonInfo.speed;
    // A canceled spell leaves its old magnitude behind, but the unit has
    // already lost that bonus. Only a live spell can expire in our forecast.
    const int prayer = stack.spellInfluence[eSpellPrayer];
    const int haste = stack.spellInfluence[eSpellTailWind];
    if (prayer > 0 && prayer <= round)
        speed -= stack.prayerBonus;
    if (haste > 0 && haste <= round)
        speed -= stack.tailwindBonus;
    if (stack.spellInfluence[eSpellMuckAndMire] > round)
        speed = int(speed * stack.slowPenalty);
    return speed > 0 ? speed : 1;
}

// Two for each half of a round and the wait before it, one less with good morale.
enum Phase { Selected = 1, Fresh, KeenWaiting, Waiting, KeenLate };

// The original sorts a list of up to 84 entries by round, then by these fields. Insert
// one round at a time. Ties enter in side and slot order.
struct Move {
    army* stack;
    Kind kind;
    int phase;
    int speed;

    bool before(const Move& other) const
    {
        if (phase != other.phase)
            return phase < other.phase;
        if (kind != other.kind)
            return kind < other.kind;
        if (phase == Fresh || phase == KeenLate)
            return speed > other.speed;
        if (phase == KeenWaiting || phase == Waiting)
            return speed < other.speed;
        // Phase 1 has one entry at most, the current selector.
        return false;
    }

    bool tied(const Move& other) const
    {
        return phase == other.phase && kind == other.kind && speed == other.speed;
    }
};

// BattleQueue limits both the number of rounds (0x10002023) and the number
// of turns before sorting (0x100021BA) to 84.
// Sort only the filled portion of each round, including very short lists.
enum { Slots = combatManager::MAX_COMBAT_ARMIES + 1, PerRound = combatManager::NUM_SIDES * Slots, QueueLimit = 2 * PerRound };
}

// 0x10001E90, 0x10001DA0, 0x10001870. First alternate sides at equal speeds and only
// then leave out a tent with nobody to heal. Reversing those steps changes ties.
int upcomingTurns(combatManager& battle, bool secondPhase, BattleTurn (&turns)[QueueSize])
{
    bool wounded[combatManager::NUM_SIDES] = { false, false };
    int shown = 0, previous = CatalogSideNone, remaining = QueueLimit;
    for (int round = 0; round < QueueLimit && remaining && shown < QueueSize; ++round) {
        Move moves[PerRound];
        int count = 0;
        int awake = 0;
        for (int side = 0; side < combatManager::NUM_SIDES; ++side) {
            for (int index = 0; index < battle.numArmies[side] && index < Slots; ++index) {
                army& stack = battle.Armies[side][index];
                if (stack.armyType == eCreatureNone || stack.numTroops <= 0)
                    continue;
                Move move;
                move.stack = &stack;
                move.kind = kindOf(battle, stack);
                if (move.kind == Absent)
                    continue;
                if (!stack.Is(creatureDead | creatureSiegeWeapon) && stack.residualDamage > 0)
                    wounded[side] = true;
                // 0x10002039 tests placement before choosing the current or a
                // future round. Even the last slot previews a placement.
                if (battle.InPlacementPhase && (stack.Is(creatureSiegeWeapon) || stack.group != battle.currControl))
                    continue;
                if (count == remaining || (!round && stack.Is(creatureDone)))
                    continue;
                const int disabled = max(stack.spellInfluence[eSpellBlind],
                                         max(stack.spellInfluence[eSpellStoneGaze],
                                             stack.spellInfluence[eSpellParalyze]));
                if (disabled > round) {
                    if (!awake || disabled < awake)
                        awake = disabled;
                    continue;
                }
                if (round && stack.Is(creatureSiegeWeapon))
                    move.speed = move.kind == Creature ? stack.GetSpeed() : 0;
                else
                    move.speed = speedIn(stack, round);
                move.phase = Fresh;
                if (!round) {
                    if (&stack == battle.m_selectorArmy)
                        move.phase = Selected;
                    else {
                        // Only the selector gets phase 1. Good morale can advance
                        // a waiting stack, but the clamp at 0x10002172 is 2.
                        int phase = 2 * (1 + int(secondPhase) + int(stack.Is(creatureWaiting)));
                        move.phase = max(int(Fresh), phase - int(stack.Is(creatureMorale)));
                    }
                }
                int at = count++;
                while (at > 0 && move.before(moves[at - 1])) {
                    moves[at] = moves[at - 1];
                    --at;
                }
                moves[at] = move;
            }
        }
        if (!count) {
            if (!round)
                continue; // Every stack may have acted in this round.
            if (!awake || awake >= QueueLimit)
                break;
            round = awake - 1;
            continue;
        }
        for (int i = 0; i < count && remaining && shown < QueueSize; ++i) {
            // Use the first remaining slot on the other side. Keep the order within each side.
            int at = i;
            while (at < count && moves[i].tied(moves[at]) && moves[at].stack->group == previous)
                ++at;
            if (at == count || !moves[i].tied(moves[at]))
                at = i;
            Move chosen = moves[at];
            for (; at > i; --at)
                moves[at] = moves[at - 1];
            previous = chosen.stack->group;
            --remaining;
            if (chosen.kind == Tent && !wounded[previous])
                continue;
            turns[shown].stack = chosen.stack;
            turns[shown].round = round;
            ++shown;
        }
    }
    return shown;
}

// BattleQueue 0x10004E75 rounds to hundreds and prints one digit after the
// point even for a six-digit stack. Carry a rounded thousand to the next unit.
void turnCount(int troops, char (&text)[16])
{
    if (troops < 10000) {
        sprintf(text, "%d", troops);
        return;
    }
    const char* unit = "kMB";
    while (troops >= 1000000) {
        ++unit;
        troops /= 1000;
    }
    int tenths = (troops + 50) / 100;
    if (tenths == 10000) {
        ++unit;
        tenths = 10;
    }
    sprintf(text, "%d.%d%c", tenths / 10, tenths % 10, *unit);
}
}
