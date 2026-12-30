#ifndef HOMM3_ERA_TALENTS_H
#define HOMM3_ERA_TALENTS_H

class army;
class hero;
class combatManager;
class TSpreadsheetResource;

namespace Era {
// One line of "crexpbon.txt": what a creature gains at each rank.
struct Talent {
    char kind;
    // A sign, a letter, or the number of a spell or a creature.
    unsigned char detail;
    unsigned char level[11];
};
enum { TALENTS = 14 };

void loadTalents();
const Talent* talents(int unit);
bool hasLine(int unit, char kind, int detail);
// Damage on its way to a stack. Nothing is left of it when a block holds.
bool landed(army* target, int& damage);
int strike(army& target, int& damage);
bool blockedReport(const army* target);
// Questions of the engine that the rules answer for a stack.
int creatureArmor(const army* attacker, const army* target, int defense);
int fearsome(const combatManager& battle, int side);
int deathBlow(const army* who);
int healing(const army* who);
int resistance(const army* who, int spell, int percent, bool friendly);
bool keepsSpells(const army* who, int spell, int side);
int spellShield(const army* who, int spell, int original, int damage);
}
#endif
