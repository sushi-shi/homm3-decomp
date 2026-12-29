#ifndef HOMM3_ERA_TEN_SKILLS_H
#define HOMM3_ERA_TEN_SKILLS_H
#include "era_choices.h"
#include <vector>
class hero;
class widget;

// The mod 10SSkills: ten secondary skills in the window of a hero.
namespace Era {
// The three items of a skill in that window. Slots count from 0, and the last two that
// the mod adds have items with numbers of their own.
enum SkillPart {
    SkillPartPicture = HeroCommandPartIcon, SkillPartName = HeroCommandPartName,
    SkillPartRank = HeroCommandPartRank, SkillPartCount = HeroCommandPartNamesCount
};
int skillItem(int slot, int part);
// False for an item that belongs to no skill on this profile's page.
bool findSkillItem(int item, int& slot, int& part);

// The picture behind the window, "usual" without the mod.
const char* heroScreenPicture(const char* usual);
// Moves the items of the window to their places in the mod's picture and adds the new ones.
void layOutTenSkills(std::vector<widget*>& items, const char* skillArt);
// The numbers below the pictures of morale and luck.
void showMoraleAndLuck(const hero* who);
}
#endif
