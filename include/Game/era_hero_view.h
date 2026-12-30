#ifndef HOMM3_ERA_HERO_VIEW_H
#define HOMM3_ERA_HERO_VIEW_H

class hero;
namespace Era {
// A skill in a window. A level offer carries the proposed rank, all others
// the learned one that was shown when the player clicked.
struct SkillCard {
    int skill, rank;
    char label[80];
    const char* name() const;
    const char* rankText() const;
    int picture() const;
    bool current(const hero* who) const;
};

// Fills the places of a page and returns its number.
int heroSkills(hero* who, int requested, SkillCard* cards, int& pages);
bool changeSkillPage(int delta);
void sideSkills(hero* who, SkillCard* cards);
void offerCards(const int* offers, int count, SkillCard* cards);
}

#endif
