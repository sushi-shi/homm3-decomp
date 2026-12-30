#ifndef HOMM3_ERA_ACTIONS_H
#define HOMM3_ERA_ACTIONS_H

#include "era_choices.h"

class army;
class combatManager;
struct type_point;

namespace Era {
// The formation and wounds belong to this occupant of a battle slot.
// A fresh summon has no claim on the previous occupant's original form.
struct BattleOrigin {
    int generation, type, slot;
    bool temporaryStrike;
};
BattleOrigin* battleOrigin(const army& stack);
// Before the stacks of another battle.
void clearOrigins();
// A spawn keeps its identity through damage, resurrection and changes of shape. Zero means
// the argument is not a registered stack of this combat manager.
void startStack(const army& stack);
int stackGeneration(const army& stack);
int rankCreature(const army& stack);
// Whether anything on the field keeps the spell of a scroll from working.
bool scrollAllowed(const combatManager& battle, int spell);
enum ActionStage {
    RoundBegins = BattleActionStageRound, RegroupSide = BattleActionStageRegroup,
    ActivateStack = BattleActionStageActivate, OrderModifiers = BattleActionStageModifiers,
    ActedStack = BattleActionStageActed, SelectedStack = BattleActionStageSelected
};
// Retain the requested order and the actual target through a change of turn.
void battleAction(combatManager& battle, ActionStage stage, const army* actor,
                  int requested = 0, int order = 0, int hex = -1, const army* target = 0,
                  bool placement = false);
void regroup(combatManager& battle);
// Whether a creature has room where the stack stands.
bool formFits(const army& who, int id);
const char* scrollHint(int spell);
}
#endif
