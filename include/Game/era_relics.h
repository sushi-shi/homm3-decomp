#ifndef HOMM3_ERA_RELICS_H
#define HOMM3_ERA_RELICS_H
#include "artifact_type.h"
#include <string>
class hero;
class combatManager;
struct type_artifact;
namespace Era {
// The Diplomat's Suit, Mired in Neutrality and the Ironfist of the Ogre. The
// game has their numbers and disables them, and WoG finishes them.
inline bool unfinishedArtifact(int id) { return id >= eArtifactDiplomatsSuit && id <= eArtifactIronfistOfTheOgre; }
// These three and all that WoG adds behind them.
inline bool addedArtifact(int id) { return id >= eArtifactDiplomatsSuit; }
inline bool wogArtifact(int id) { return id >= eArtifactAxeOfSmashing; }

// The primary skill bonus of the item itself, before combination and set effects.
int wornBonus(int item,int skill);
// The sum applied by equip_artifact, including locked combination pieces.
int equippedBonus(const hero& who,int skill);

// The two combatants own these bonuses for one fight or one AI estimate.
// A retry evaluates both again against the restored equipment.
class BattleEquipment {
    const BattleEquipment* m_previous;
    const combatManager* m_battle;
    const hero* m_owners[2];
    int m_power[2];
    friend int combatPower(const hero* who,int base);
    BattleEquipment(const BattleEquipment&);
    BattleEquipment& operator=(const BattleEquipment&);
public:
    BattleEquipment(const hero* left,const hero* right,const combatManager* battle);
    ~BattleEquipment();
};

// What an artifact does by a rule beside its row in the table. The primary
// skills come on top of its own.
enum SpareCopies { SpareAnywhere, SpareForPeople, SpareForAll };
struct ArtifactEffects {
    int spell;                    // it lends the bearer, -1 for none
    int primary[4];
    bool freeAttack, packIncome;
    int spare;                    // whose second copy goes into the backpack
};
// NULL for an artifact that nobody can wear.
ArtifactEffects* artifactEffects(int id);
void lendSpell(int id, int spell);
// A new set. False if it does not fit on a body or there is no place for it.
bool addRecipe(int product, const int* parts, int count);

// The old copy goes into the backpack only when the rule for this artifact requires it.
int duplicateSlot(const hero* who,int item);
}
#endif
