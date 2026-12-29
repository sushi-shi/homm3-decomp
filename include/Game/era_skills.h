#ifndef HOMM3_ERA_SKILLS_H
#define HOMM3_ERA_SKILLS_H

class hero;
class army;
class town;
class combatManager;

namespace Era {
bool hasMithril();
int mithrilValue();
bool hasMithril();
bool neutralTown();
int protectedDuration(const army* target, int spell, int rounds);
bool fliesBack(int creature);
bool upgradedTent();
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
int tentCount(const hero* who, bool creatureBank);
// Puts the tents of Field Hospital beside the hero's own or behind all other stacks.
void pitchTents(combatManager& battle, bool creatureBank);
void tentCure(combatManager& battle, const army* tents, const army* target);
// The spells of a First Aid specialist during a battle.
class HospitalSpells {
    hero* m_hero;
    hero* m_healer;
    int m_count;
    int m_spells[3];
    bool m_tent;
    bool m_known[3];
    bool m_available[3];
public:
    explicit HospitalSpells(hero* who);
    ~HospitalSpells();
    void end();
    // The hero has the spells again when the battle starts anew.
    void again();
};
void leaveHospital();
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
