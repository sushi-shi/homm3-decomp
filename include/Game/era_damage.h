#ifndef HOMM3_ERA_DAMAGE_H
#define HOMM3_ERA_DAMAGE_H

#include "era_choices.h"

class army;
class combatManager;
class hero;

namespace Era {

enum DamageStep {
    MagicDamage = DamageContextStepMagic, PhysicalAdjustment = DamageContextStepAdjust,
    PhysicalImpact = DamageContextStepImpact, SpellQuantity = DamageContextStepQuantity,
    MagicWard = DamageContextStepWard, SpellCorrection = DamageContextStepCorrection,
    SpellHelp = DamageContextStepStudy, SpellChance = DamageContextStepChance,
    StrikeFortune = DamageContextStepFortune, MagicArtillery = DamageContextStepArtillery,
    ReflectedFire = DamageContextStepShield, BurningStack = DamageContextStepBurn,
    PhysicalContact = DamageContextStepContact, PhysicalReaction = DamageContextStepReaction,
    PhysicalSecondary = DamageContextStepSecondary, SpellRadius = DamageContextStepRadius,
    ActiveSpell = DamageContextStepActiveSpell, SiegeEstimate = DamageContextStepSiege
};
struct BattleEstimate;
struct BattleEstimateResult;
struct DamageTeam;
void snapshotDamageTeam(DamageTeam& out, int side, const combatManager* battle = 0);

// In combat each listener reads its own cells while estimates accumulate.
// Adventure spell quantities run outside the encounter and read zeroes.
bool estimateBattle(BattleEstimate& e, BattleEstimateResult& result);

// A chance of success in [0, 1], before the Unicorn aura.
float spellGuard(const combatManager& battle, int side, const army* target, int spell, float chance,
                 bool hostile = false);

// A live enemy spell reaches an active Shield before creature resistance.
int wardImpact(const combatManager& battle, const army& target, int spell, int amount);

// A reflected melee hit and a later fire tick have different sources.
int reflectImpact(const army& shield, const army& target, int amount, int physical, bool cast);
void burnImpact(army& target, int spell, int amount, int accumulated);

// After creature resistance and before school protection. Estimates can
// supply a proposed caster instead of using the current combat order.
int spellImpact(const combatManager& battle, const army& target, int spell,
                int base, int amount, bool live, const hero* caster = 0,
                const army* source = 0);

// Attack estimates share the adjustment. Only a live blow reaches impact.
int adjustImpact(const army& source, const army& target, int base, int amount, bool ranged, bool live);
int physicalImpact(DamageStep step, const army& source, const army& target, int amount, bool ranged,
                   bool indirect, bool& blocked, int* preyHp = 0, bool* blind = 0);

} // namespace Era

#endif
