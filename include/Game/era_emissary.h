#ifndef HOMM3_ERA_EMISSARY_H
#define HOMM3_ERA_EMISSARY_H

class armyGroup;
class combatManager;
class hero;
class NewmapCell;

// The Emissaries of War, Peace, Mana and Lore of WoG's engine (Monsters.cpp 997 to 1310 and
// 1992 to 2055). A hero gets one in the bank of a god and gains primary skill points as long
// as the Emissary stays:
//
//     bank   Monday   Monday ...   handed over, dismissed, lost in a battle
//      +1    +1 to 3  +1 to 3      all these points are gone; a new owner begins with +1
namespace Era {
// From 0 to 3, or -1 without an Emissary in the army.
int emissary(const hero* who);
// The points that the Emissary has given so far.
int emissaryPoints(const hero* who);
// The start of a player's turn.
void emissaryMorning(int player);
// After a battle of this hero.
void emissaryLost(hero* who);

// Check both original owners after the last replay, including quick combat.
// A guest who led a neutral army is not one of those owners.
class BattleEmissaries {
    hero* m_left;
    hero* m_right;
public:
    BattleEmissaries(hero* left, hero* right) : m_left(left), m_right(right) {}
    ~BattleEmissaries()
    {
        emissaryLost(m_left);
        emissaryLost(m_right);
    }
};
// The points do not go along to the next map of a campaign.
void carryEmissary(int id);
void leavePoints(hero* who);

// The visit of a bank that may be that of a god.
class GodVisit {
    hero* m_who;
    bool m_human;
    // The visit went on into the bank.
    bool m_entered;
    GodVisit(const GodVisit&);
    void operator=(const GodVisit&);

public:
    GodVisit(hero* who, const NewmapCell& bank, bool human);
    ~GodVisit();
    // The god has nothing for this hero.
    bool over() const;
};

// A person moves troops from one place to another. The gods can forbid it, and the person
// is asked.
class EmissaryMove {
    armyGroup* m_group[2];
    int m_slot[2];
    // The side with the Emissary, or -1.
    int m_giver;
    bool m_allowed;

public:
    EmissaryMove(armyGroup& from, int slot, armyGroup& to, int other);
    bool allowed() const { return m_allowed; }
    // After the troops have moved.
    void done();
};
// The creature window has accepted a dismissal. An Emissary also
// requires confirmation, and equipped banners need a recipient.
bool dismissTroops(armyGroup& group, int slot);

// A battle begins.
void emissaryBattle();
// Emissaries strike nobody. The resulting order always goes through the action handlers.
void emissaryOrder(combatManager& battle);
}
#endif
