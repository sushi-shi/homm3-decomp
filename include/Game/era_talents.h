#ifndef HOMM3_ERA_TALENTS_H
#define HOMM3_ERA_TALENTS_H

class army;
class hero;
class combatManager;
class TSpreadsheetResource;

namespace Era {
struct RankRow;
// One line of "crexpbon.txt": what a creature gains at each rank.
struct Talent {
    char kind;
    // A sign, a letter, or the number of a spell or a creature.
    unsigned char detail;
    unsigned char level[11];
};
enum { TALENTS = 14 };

void loadTalents(const TSpreadsheetResource* sheet, bool basic);
// TALENTS lines. Those after the last have no kind.
const Talent* talents(int unit, const army* stack = 0);
void snapshotTalents(RankRow* rows, const Talent* lines);
float modified(float value, char sign, int amount);

bool landed(army* target, int& damage);
int strike(army& target, int& damage);
bool blockedReport(const army* target);
int creatureArmor(const army* attacker, const army* target, int defense);
bool braveTalent(const army* who);
int fearsome(const combatManager& battle, int side);
bool rebornTalent(const army* who);
int deathStare(const army* who);
int deathBlow(const army* who);
int hatred(const army* who, int enemy, bool natural);
int defending(const army* who, int bonus);
int healing(const army* who);
bool farShot(const army* who);
bool pastWalls(const army* who);
bool closeShot(const army* who);
bool chargeTalent(const army* who);
bool cheerfulTalent(const army* who);
bool shelterTalent(const army* who);
bool returnTalent(const army* who);
int thriftTalent(const hero* who, int discount, bool mages);
int resistance(const army* who, int spell, int percent, bool friendly);
bool keepsSpells(const army* who, int spell, int side);
int spellShield(const army* who, int spell, int original, int damage);
void talentCast(army& actor, army& target, bool after);
bool canCastAfterHit(const army& actor, const army* target);
void talentHit(army& actor, army* target, bool shot);
void creatureOmens(combatManager& battle);
void creatureStart(combatManager& battle);
void creatureTurn(army& who);
void applyLines(combatManager& battle, army& who, int earlier = -1);
void santaGuards(combatManager& battle);
void santaRelease(combatManager& battle);
void lycanthropy(army& actor, army& target);
}
#endif
