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
    CastQuantity = BattleCastStepQuantity,
    CastObservation = BattleCastStepWatch, CastSummon = BattleCastStepSummon, CastBoost = BattleCastStepBoost,
    CastOffer = BattleCastStepOffer, CastStart = BattleCastStepBegin, CastResolve = BattleCastStepResolve,
    CastSetup = BattleCastStepSetup, CastVisible = BattleCastStepVisible, CastRound = BattleCastStepRound,
    CastTurn = BattleCastStepTurn, CastOpening = BattleCastStepOpening,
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
// How a spell works beside its row in the table. A rule changes it on
// Configuring.
enum SpellRecipientNames { SpellRecipientAny, SpellRecipientLiving, SpellRecipientUndead, SpellRecipientNonliving };
enum SpellTrapNames { SpellTrapOrdinary, SpellTrapHidden, SpellTrapHostile };
struct SpellLimits {
    int ward;                   // a worn artifact that keeps it off, -1 for none
    int recipient, trap;
    bool creatureResistance;    // a target can resist the spell of a creature
    bool mixedSummons;          // of more than one kind on a side
    bool fullArmyWarning;
    bool renews;                // a second cast lengthens the first
    bool amountShown;           // the spell book tells how much it does
};
const SpellLimits& spellLimits(int spell);
// NULL outside of Configuring.
SpellLimits* changeLimits(int spell);
bool canLayTrap(int spell, bool enemyNative);
bool acceptsSpellTarget(int spell, unsigned attributes);
bool spellWard(int spell, const hero* defender);
bool reflectsSpell(const army* target, int spell, int side);
struct SpellQuote {
    int cost;
    bool available, affordable;
};
bool spellVisible(const hero& who, int spell, bool adventure);
SpellQuote spellQuote(const hero& who, int spell, const armyGroup* enemy, int terrain, bool adventure);
// What a right click on a scroll says, empty for the game's own text.
const char* scrollNote(int spell);
void writeScroll(int spell, const char* text);
// The names and texts of the spells up to `last` from a table with the columns
// of sptraits.txt: of Advanced Classes, or of the ERA scripts.
bool readSpells(const char* file, bool classes, int last);
bool readRumours(const char* file);
void keepSpellTable();
void restoreSpells();
bool validQuantity(int spell, int amount, int creature, bool summon);
// Without a live battle this computes the book or adventure-map value.
int elemental(const hero* who, int spell, int power, int level, int& creature,
              const combatManager* battle = 0);
}
#endif
