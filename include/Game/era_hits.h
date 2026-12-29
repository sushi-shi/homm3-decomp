#ifndef HOMM3_ERA_HITS_H
#define HOMM3_ERA_HITS_H

#include "era_choices.h"

class hero;
class army;
class combatManager;
namespace Era {
struct StackDescription;
struct StackDescriptionResult;
struct BonusTable;
struct BonusTableResult;
bool battleWords(int side, StackDescription& view, StackDescriptionResult& text);
bool battleWords(int side, BonusTable& view, BonusTableResult& text);
struct HitSide;
// Physical effects can last for a hit, a whole strike or the order.
void beginHits();
void finishHits(hero* who,int side,bool alive);
// After the window of the battle and the new levels.
void payHits();
void beginAction(combatManager& battle,army* actor,int action,int targetHex);
void endAction(combatManager& battle,army* actor);
// Reactions deferred until the next stack has been chosen.
void closeAction(combatManager& battle);
// The victim a blow or shot is aimed at, unlike those around it.
void aimAt(const army* target);
int moreStrikes(const army* attacker,const army* target,bool shooting);
// The rules of OnStackToStackDamage, for estimates too. "constant" is the damage
// before any script.
int weighHit(const army* attacker,const army* target,int damage,int constant,bool ranged,bool simulated);
// Those of a real hit. "last" is the part behind the rules of the Master spells.
int strikeHit(const army* attacker,const army* target,int damage,bool ranged,bool indirect,bool last,bool& blocked);
void showLichCloud(combatManager& battle,int hex);
// Damage to a stack that is neither a blow nor a shot.
void countDamage(const army& target,int damage);
// The scope of follow-up attacks is the current blow.
struct StrikeQuote;
struct StrikeArea;
int takeDrain();
int killedStacks(const army& target, bool ranged);
bool freshAnswer();
bool quoteArea(const army& source, const army& target, int spell, StrikeQuote& out);
void castArea(army& source, army& target, const StrikeArea& spell);
void followStrike(army& source, army& target, bool shot);
// Bind a one-hit bonus only if the intended stack receives this cast.
class OfficerInfluence {
    const OfficerInfluence* m_previous;
    int m_target, m_spell;
public:
    OfficerInfluence(const army* target,int spell);
    ~OfficerInfluence();
    static void change(const army& stack,int spell,bool applied);
};
struct DamageContext;
struct BattleDamageResult;
struct PhysicalEffects;
struct SpellState;
void snapshotEffects(SpellState& out, const army& stack);
void snapshotPhysical(DamageContext& hit, const army& source, const army& target);
bool validatePhysical(const DamageContext& hit, const PhysicalEffects& r, bool allowBlind);
void applyPhysical(const DamageContext& hit, const PhysicalEffects& r, army& a, army& d);
void snapshotSchool(DamageContext& hit, const army& target, const army* actor);
bool validSchool(const DamageContext& hit, const BattleDamageResult& result, const army& target);
void applySchool(const DamageContext& hit, const BattleDamageResult& result, army& target);
// The fire of a commander: 1 burns surely, 0 never, -1 for any other spell.
int commanderFire(const army* target,int spell);
void spellSide(int side,HitSide& s);
int siegeStrength(const hero* defender,int damage);
int between(const army* a,const army* b);
// For the rules of the Master spells.
struct HitStack;
void hitStackInfo(const army* a,HitStack& s);
void hitNote(const char* text);
void hitSound(const char* name);
void hitPicture(int effect,army* a);
enum {
    kindMelee = HitKindMelee, kindShot = HitKindShot, kindAround = HitKindAround, kindFireball = HitKindFireball,
    kindCloud = HitKindCloud, kindBehind = HitKindBehind
};
int hitKind(const army* a,bool ranged,bool indirect);
// The victim of the running blow or shot.
const army* victimOf();
// The ordered half of a wide target. An unscripted follow-up uses its front.
int impactHex(const army* target);
// What the class of a commander has collected in this battle.
void officerScore(int side,StackDescription& note);
}
#endif
