#ifndef HOMM3_ERA_MAGIC_H
#define HOMM3_ERA_MAGIC_H

#include "era_choices.h"

class hero;
class combatManager;
class NewmapCell;
class army;
class armyGroup;

namespace Era {
enum CastStep {
    CastPrepare = BattleCastStepPrepare, CastQuantity = BattleCastStepQuantity,
    CastObservation = BattleCastStepWatch, CastSummon = BattleCastStepSummon, CastBoost = BattleCastStepBoost,
    CastOffer = BattleCastStepOffer, CastStart = BattleCastStepBegin, CastResolve = BattleCastStepResolve,
    CastSetup = BattleCastStepSetup, CastVisible = BattleCastStepVisible, CastRound = BattleCastStepRound,
    CastTurn = BattleCastStepTurn, CastOpening = BattleCastStepOpening, CastReflect = BattleCastStepReflect,
    CastRemember = BattleCastStepRemember, CastRecall = BattleCastStepRecall
};
struct Listener;
struct CastContext;
struct BattleCast;
struct BattleCastResult;
struct CastPacket;

// Each active cast owns its buffers, including during a nested spell.
// Rejected proposals leave the previous accepted result in place.
class CastDelivery {
    CastPacket* m_packet;
    CastDelivery(const CastDelivery&);
    void operator=(const CastDelivery&);
public:
    BattleCast& input;
    BattleCastResult& result;
    CastDelivery(CastStep step, const combatManager& battle);
    ~CastDelivery();
    bool send(const Listener& who);
    bool collect();
};
void snapshotCast(CastContext& cast, const hero* caster, int spell, int power, int mastery);
struct SpellLimits;
const SpellLimits& spellLimits(int spell);
bool canLayTrap(int spell, bool enemyNative);
bool acceptsSpellTarget(int spell, unsigned attributes);
bool spellWard(int spell, const hero* defender);
bool reflectsSpell(const army* target, int spell, int side);
void reflectMagic(combatManager& battle);
struct SpellQuote {
    int cost;
    bool available, affordable;
};
bool spellVisible(const hero& who, int spell, bool adventure);
SpellQuote spellQuote(const hero& who, int spell, const armyGroup* enemy, int terrain, bool adventure);
// What a right click on a scroll says, empty for the game's own text.
const char* scrollNote(int spell);
struct SpellCaption;
const SpellCaption& spellCaption(int spell);
void configureSpells();
void restoreSpells();
bool validQuantity(int spell, int amount, int creature, bool summon);
// Without a live battle this computes the book or adventure-map value.
int elemental(const hero* who, int spell, int power, int level, int& creature,
              const combatManager* battle = 0);
}
#endif
