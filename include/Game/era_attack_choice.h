#ifndef HOMM3_ERA_ATTACK_CHOICE_H
#define HOMM3_ERA_ATTACK_CHOICE_H
#include "era_wog_text.h"
class army;
class combatManager;
namespace Era {
// WoG's orders behind a right click on Defend belong to a stack for this battle.
struct AttackOrderRows {
    enum { First = 10 };
    enum Kind { None, Weapon, Return, Spell } kind;
    Wog::Message labels[3];
    int count;
    AttackOrderRows(int type, bool talent, bool casts);
    int row(int buttonId) const;
};
void clearAttackOrders();
void chooseAttackOrder(combatManager& battle);
bool staysAfterAttack(const army& stack);

// GEM's ChooseAttack.dll: how a stack acts that can act in several ways.
enum AttackChoice { AnyAttack, MeleeAttack, RangedAttack, CastAttack, MoveOnly, StrikeAndReturn, StrikeAndStay };
AttackChoice attackChoice();
void offerAttacks(combatManager& battle, bool afterSpell = false);
void nextAttack(combatManager& battle);
// The button after the panel has been made anew.
void showAttackChoice(combatManager& battle);
const char* attackChoiceText(bool explain);
const char* attackChoiceIcon();
const char* battleButton(const char* usual, const char* narrow);
bool creatureMayCast(const combatManager& battle);
}
#endif
