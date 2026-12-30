#ifndef HOMM3_ERA_SKILLS_H
#define HOMM3_ERA_SKILLS_H
#include "secondaryskill.h"
#include "spelldefs.h"
#include <vector>

class hero;
class army;
class town;
class combatManager;

namespace Era {
// Fire, Air, Water and Earth Magic.
inline bool magicSchoolSkill(int skill) { return skill >= eSecSkillSchoolOfFireMagic && skill <= eSecSkillSchoolOfEarthMagic; }
bool hasMithril();
int protectedDuration(const army* target, int spell, int rounds);
bool fliesBack(int creature);
// Skills that a feature joins take one place on the hero screen and share
// their rank. The one that stands for them is 0 for a hero without any.
bool joinedSkill(int skill);
int joinedIcon(const hero* who);
// Lets another of them stand for all.
bool showSkill(hero& who, int skill);
// The skill that keeps a rank above expert: for joined skills always the same.
int rankSkill(int skill);
// Includes learned skills hidden by paging or a lower campaign limit.
int learnedSkills(const hero* who);
void organizeSkills();
void joinSkills(bool join);
bool adjustJoined(hero* who, int skill, int level);
// The rank of a skill as WoG scripts set it (HE:S). A ninth skill has no place.
void setSkill(hero* who, int skill, int level);
// An eligible computer visitor takes the ordinary lesson without a prompt.
void offerHutLesson(hero* who, int skill, const char* prompt);
// Puts more First Aid Tents beside the hero's own or behind all other stacks.
void pitchTents(combatManager& battle);
// The spells that rules lend to the heroes of one battle, see `hero:lend`.
//
//   SpellLoans -> lend ... -> close   the fight   end -> again -> the fight   end
class SpellLoans {
    struct Loan { hero* who; SpellID spell; bool known, available; };
    std::vector<Loan> m_loans;
    bool m_open, m_lent;
public:
    SpellLoans();
    ~SpellLoans();
    // False when the battle has begun.
    bool lend(hero& who, SpellID spell);
    void close() { m_open = false; }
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
