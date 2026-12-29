#ifndef HOMM3_ERA_MAGIC_H
#define HOMM3_ERA_MAGIC_H

class hero;
class combatManager;
class NewmapCell;
class army;
class armyGroup;

namespace Era {
enum CastStep { CastPrepare, CastQuantity, CastObservation, CastSummon, CastBoost,
                CastOffer, CastStart, CastResolve, CastSetup, CastVisible,
                CastRound, CastTurn, CastOpening, CastReflect, CastRemember, CastRecall };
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
void assignSiteSpells();
int siteSpell(const NewmapCell* cell);
bool castAdventureSpell(hero* who, int spell, bool human);
int travelCost(int spell, int maxMobility, int level, int ordinary, bool human);
struct SpellQuote {
    int cost;
    bool available, affordable;
};
bool spellVisible(const hero& who, int spell, bool adventure);
SpellQuote spellQuote(const hero& who, int spell, const armyGroup* enemy, int terrain, bool adventure);
void automaticSpells(int player);
struct ScrollSpec;
const ScrollSpec& scrollSpec(int spell);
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
