#ifndef HOMM3_ERA_SKILLS_H
#define HOMM3_ERA_SKILLS_H
#include "spelldefs.h"
#include <vector>

class hero;
class army;
class town;
class combatManager;

namespace Era {
struct BattleSides;
bool hasMithril();
int mithrilValue();
bool hasMithril();
bool neutralTown();
int protectedDuration(const army* target, int spell, int rounds);
bool fliesBack(int creature);
bool warfareMember(int skill);
int warfareRankSkill();
int warfareIcon(const hero* who);
// Includes learned skills hidden by paging or a lower campaign limit.
int learnedSkills(const hero* who);
void organizeSkills();
void joinWarfare(bool join);
bool adjustWarfare(hero* who, int skill, int level);
// The rank of a skill as WoG scripts set it (HE:S). A ninth skill has no place.
void setSkill(hero* who, int skill, int level);
bool chooseWarfareSkill(hero* who, int skill, bool right);
// An eligible computer visitor takes the ordinary lesson without a prompt.
void offerHutLesson(hero* who, int skill, const char* prompt);
// Puts more First Aid Tents beside the hero's own or behind all other stacks.
void pitchTents(combatManager& battle);
// The spells that rules lend to the heroes of one battle, see `hero:lend`.
//
//   SpellLoans: heroFights -> lend ...   the fight   end -> again -> the fight   end
class SpellLoans {
    struct Loan { hero* who; SpellID spell; bool known, available; };
    std::vector<Loan> m_loans;
    bool m_open, m_lent;
public:
    SpellLoans(const BattleSides& sides, hero* left, hero* right);
    ~SpellLoans();
    // False when the battle has begun.
    bool lend(hero& who, SpellID spell);
    void end();
    // The heroes have the spells again when the battle starts anew.
    void again();
};
bool lendSpell(hero& who, SpellID spell);
void returnLoans();
void configureRoster();
void restoreRoster();
// While the game is configured: a town breeds other creatures in a tier from
// 0, or its castle adds fewer to the growth.
void changeLine(int town, int tier, int basic, int upgraded);
void slowCastle(int town, int tier, int less);
int originalDwelling(int town,int slot);
int castleGrowth(int faction, int unit, int growth);
}

#endif
