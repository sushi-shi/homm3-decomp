#ifndef HOMM3_ERA_CREATURE_BANK_H
#define HOMM3_ERA_CREATURE_BANK_H
#include "armygrp.h"
#include <string>

class NewmapCell;
struct type_creature_bank_traits;

namespace Era {
// Supply the guards for the WoG table and the extra bank types. The
// second pass uses the final, validated property overrides.
bool generationBank(int kind, type_creature_bank_traits& bank, bool configured);

// Four map objects have their own types but share the creature bank
// table. All four use subtype zero in the configuration.
int bankObject(int kind);
int bankOf(int type, int subtype);
// The base table has gaps at 22 and 23. Mods can fill those or define
// higher subtypes. Only a declared, usable extra row can enter a map.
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
bool guardingBank();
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
