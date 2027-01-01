#ifndef HOMM3_ERA_CREATURE_BANK_H
#define HOMM3_ERA_CREATURE_BANK_H
#include "armygrp.h"
#include "creature_bank.h"
#include "era_choices.h"
#include <string>

class NewmapCell;
struct type_creature_bank_traits;

namespace Era {
// WoG's table has no bank of these numbers, see creature_bank.h.
enum { FirstUnusedBank = 22, SecondUnusedBank = 23 };
// These and all numbers behind that table are free for the banks of mods.
inline bool freeBank(int kind)
{
    return kind >= const_expanded_creature_bank_types || kind == FirstUnusedBank || kind == SecondUnusedBank;
}
// The ten banks of WoG, behind those of the game.
inline bool wogBank(int kind) { return kind >= CatalogBankHuntingLodge && kind <= CatalogBankGrotto; }
// Install profile rows after the spreadsheet provides its encounter sizes.
void expansionBank(int kind, type_creature_bank_traits& bank);
type_creature_bank_traits* namedBank(int id);
bool installBankChanges();
void restoreBanks();

// Four map objects have their own types but share the creature bank
// table. All four use subtype zero in the configuration.
int bankObject(int kind);
int bankOf(int type, int subtype);
// The base table has gaps at 22 and 23. Mods can fill those with a
// definition or declare extra rows, including higher subtypes.
bool extraBanksLoaded();
type_creature_bank_traits* addedBank(int kind);

// The fight for a bank. Some banks have their own places for the guards.
class BankFight {
public:
    explicit BankFight(const NewmapCell* cell);
    ~BankFight();
    static bool active();
    // False if both armies start as in the open.
    bool surrounded() const;
private:
    int m_previous;
};
struct BankFormation {
    bool isBank;
    int attackers[armyGroup::ARMY_GROUP_SLOT_COUNT];
    int defenders[armyGroup::ARMY_GROUP_SLOT_COUNT];
};
BankFormation& bankFormation(int kind);
int bankHex(int side, int place, bool standard = false);
// Startup overrides write the rows owned by the bank loader.
type_creature_bank_traits& bankTraits(int kind);

// A Dragon Utopia has a title in the visit text. Only type 16 receives
// a separate heading. The victory format takes the guards and the find.
enum BankMessage { BankChallenge, BankPlundered, BankVictory };
std::string bankMessage(const NewmapCell& cell, BankMessage kind, const char* text,
                        const char* guards = "", const char* reward = "");
bool askBank(const NewmapCell& cell, const char* text);
// The same for a crypt, a shipwreck and a derelict ship.
bool askLair(const char* text, const armyGroup& guards, bool empty);
// Between the name of a creature bank and the rest of its right-click text.
const char* bankSeparator();
}
#endif
