#ifndef HOMM3_ERA_RELICS_H
#define HOMM3_ERA_RELICS_H
#include <string>
class hero;
class combatManager;
struct type_artifact;
namespace Era {
struct Inventory;
// Absolute equipped and backpack slots retain gaps and individual scroll spells.
void snapshotInventory(Inventory& inventory,const hero& who);
bool matchesInventory(const Inventory& inventory,const hero& who);

// The primary skill bonus of the item itself, before combination and set effects.
int wornBonus(int item,int skill,int level);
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

// The old copy goes into the backpack only when the rule for this artifact requires it.
int duplicateSlot(const hero* who,int item);
void changeEquipment(hero* who,int slot,const type_artifact& item,bool equip);
void restoreEquipment(hero* h);
// How many of a kind the hero wears and has in the backpack.
int carried(const hero* h,int item);
// The window with all sets of Advanced Classes.
bool artifactSets();
// The parts of a set for the right click in the hero screen, behind "text".
bool relicList(const hero* h,int item,std::string& text);
bool eagleSet(const hero* h);
void battleOwners(const hero* attacker,const hero* defender);
bool keptOwner(const hero* h,int side);
void setPrizes(hero* const* sides,bool human,int winner);
void setWins(hero* h);
void bankPrizes(hero* h,bool human,int winner);
}
#endif
