#ifndef HOMM3_ERA_SKILLS_H
#define HOMM3_ERA_SKILLS_H

class hero;
class army;
class town;

namespace Era {
bool hasMithril();
bool neutralTown();
void morningArmy(hero* who);
int protectedDuration(const army* target, int spell, int rounds);
bool fliesBack(int creature);
bool upgradedTent();
bool warfareMember(int skill);
int warfareIcon(const hero* who);
void organizeSkills();
bool adjustWarfare(hero* who, int skill, int level);
int warfareOffer(const hero* who);
bool chooseSkill(hero* who, int skill, bool right);
bool witchHut(hero* who, int skill, bool human);
int estateIncome(const hero* who);
void estateDay();
int tentCount(const hero* who);
void cure(army* target, const hero* healer, int count);
class HospitalSpells {
    hero* m_hero;
    int m_count;
    bool m_known[3], m_available[3];
public:
    explicit HospitalSpells(hero* who);
    ~HospitalSpells();
};
void configureRoster();
void restoreRoster();
int growthReduction(int townType, int slot);
}

#endif
