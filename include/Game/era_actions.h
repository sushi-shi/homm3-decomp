#ifndef HOMM3_ERA_ACTIONS_H
#define HOMM3_ERA_ACTIONS_H
class army;
class combatManager;
struct type_point;

namespace Era {
// The formation and wounds belong to this occupant of a battle slot.
// A fresh summon has no claim on the previous occupant's original form.
struct BattleOrigin {
    int generation, type, count, slot;
    __int64 lostHealth;
    bool temporaryStrike;
};
BattleOrigin* battleOrigin(const army& stack);
// A spawn keeps its identity through damage, resurrection and changes of shape. Zero means
// the argument is not a registered stack of this combat manager.
void startStack(const army& stack);
int stackGeneration(const army& stack);
int rankCreature(const army& stack);
void actionSetup(combatManager& battle, const type_point& point);
enum ActionStage { BeforeOrder, ResolveOrder, ConcludingOrder, AfterOrder, RoundBegins, TurnBegins,
                   ScrollEquipment, ScrollAim, RegroupSide, ActivateStack, EnvironmentRound, MeasureOrder,
                   ReadyStack, OrderModifiers, ActedStack, SelectedStack,
                   AimHeroSpell, SpentHeroSpell, RedirectSpell };
enum ScrollCommand { KeepScrolls, EnableScrolls, DisableScrolls, ChargeScrolls, CastScroll, AimScroll };
struct Listener;
struct BattleAction;
struct BattleActionResult;
void resetScrollChance();
void snapshotScrolls(const combatManager& battle, BattleAction& e);
void useScrolls(combatManager& battle, const Listener& who, const BattleAction& e, const BattleActionResult& r);
// Retain the requested order and the actual target through a change of turn.
void battleAction(combatManager& battle, ActionStage stage, const army* actor,
                  int requested = 0, int order = 0, int hex = -1, const army* target = 0,
                  bool placement = false);
void regroup(combatManager& battle);
void actionNotice(const army& actor, const char* text, bool frenzy);
army* transform(army* who, army* victim);
// Whether a creature has room where the stack stands.
bool formFits(const army& who, int id);
void restoreForms(combatManager& battle);
const char* scrollHint(int spell);
}
#endif
