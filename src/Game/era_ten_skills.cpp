// The window of a hero in the mod 10SSkills by igrik.
//
//      20     67     114    162    209    255
//     +------+----------------------+--------+
//     | face | name, level and class| spec.  |  30
//     +------+------+------+------+------+---+
//     | att. | def. | pow. | know.| mor. |luck  97, the numbers from 141
//     +------+------+------+------+------+---+
//     | exp. |  god |curse | spell points    |  173
//     +------+------+------+-----------------+
//     | skill 1            | skill 2         |  229
//     |  ...               |  ...            |  276, 324, 372
//     | skill 9            | skill 10        |  420
//     +--------------------+-----------------+
#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "font.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "iconwdgt.h"
#include "message.h"
#include "secondaryskill.h"
#include "textwdgt.h"
#include "widget.h"
#include "era.h"
#include "era_frame.h"
#include "era_ten_skills.h"
#include "era_window.h"

#include <stdio.h>
#include <string.h>

namespace Era {
namespace {
typedef THeroScreenWindow Items;

struct Place {
    short id;
    short x;
    short y;
};
const Place s_places[] = {
    { Items::PRIMARY_SKILL_0_ID, 20, 97 },
    { Items::PRIMARY_SKILL_1_ID, 67, 97 },
    { Items::PRIMARY_SKILL_2_ID, 114, 97 },
    { Items::PRIMARY_SKILL_3_ID, 162, 97 },
    { Items::PRIMARY_VALUE_FIRST_ID, 20, 142 },
    { Items::PRIMARY_VALUE_FIRST_ID + ePriSkillDefense, 67, 142 },
    { Items::PRIMARY_VALUE_FIRST_ID + ePriSkillPower, 114, 142 },
    { Items::PRIMARY_VALUE_FIRST_ID + ePriSkillKnowledge, 162, 142 },
    { Items::MORALE_ID, 209, 98 },
    { Items::LUCK_ID, 255, 98 },
    { Items::SPECIALTY_ICON_ID, 250, 30 },
    { Items::EXPERIENCE_ICON_ID, 20, 173 },
    { Items::EXPERIENCE_LABEL_ID, 68, 176 },
    { Items::EXPERIENCE_TEXT_ID, 68, 196 },
    { Items::MANA_ICON_ID, 163, 173 },
    { Items::MANA_LABEL_ID, 212, 176 },
    { Items::MANA_TEXT_ID, 212, 196 }
};

// The heights of the first four rows of skills: picture, name, rank.
const short s_rows[kNumSecSkillsPerHero / 2][SkillPartCount] = {
    { 229, 252, 232 }, { 276, 300, 280 }, { 324, 348, 328 }, { 372, 396, 376 }
};
enum { AddedPictureY = 420, AddedNameY = 444, AddedRankY = 424, NameWidth = 166 };

// 10SSkills.dll 0x1000133b hides the four primary skill names and the two
// experience labels. The specialty widgets remain, including WoG's cups.
bool leftOut(int id)
{
    switch (id) {
    case Items::PRIMARY_NAME_FIRST_ID:
    case Items::PRIMARY_NAME_FIRST_ID + ePriSkillDefense:
    case Items::PRIMARY_NAME_FIRST_ID + ePriSkillPower:
    case Items::PRIMARY_NAME_FIRST_ID + ePriSkillKnowledge:
    case Items::EXPERIENCE_LABEL_ID:
    case Items::EXPERIENCE_TEXT_ID:
        return true;
    }
    return false;
}

void move(widget& item)
{
    for (int i = 0; i < sizeof(s_places) / sizeof(s_places[0]); ++i)
        if (s_places[i].id == item.id) {
            item.x = s_places[i].x;
            item.y = s_places[i].y;
        }
    int slot, part;
    if (findSkillItem(item.id, slot, part) && slot < kNumSecSkillsPerHero)
        item.y = s_rows[slot / 2][part];
    if (item.id == Items::HERO_NAME_ID || item.id == Items::HERO_LEVEL_CLASS_ID)
        item.width = NameWidth;
    if (leftOut(item.id))
        item.hide();
}

widget* newText(int x, int y, int w, int id, unsigned justify)
{
    return new textWidget(x, y, w, 18, NULL, "smalfont.fnt", font::PRIMARY, id, justify | font::VERT_CENTER_JUSTIFIED);
}

void showNumber(int id, int value)
{
    char text[16];
    sprintf(text, value > 0 ? "+%d" : "%d", value);
    heroWin->BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_TEXT, id, reinterpret_cast<intptr_t>(text));
}
}

int skillItem(int slot, int part)
{
    return slot < kNumSecSkillsPerHero
        ? Items::SKILL_ICON_FIRST_ID + part * kNumSecSkillsPerHero + slot
        : Items::ADDED_SKILL_FIRST_ID + (slot - kNumSecSkillsPerHero) * SkillPartCount + part;
}

bool findSkillItem(int item, int& slot, int& part)
{
    if (item >= Items::SKILL_ICON_FIRST_ID && item <= Items::SKILL_LEVEL_LAST_ID) {
        slot = (item - Items::SKILL_ICON_FIRST_ID) % kNumSecSkillsPerHero;
        part = (item - Items::SKILL_ICON_FIRST_ID) / kNumSecSkillsPerHero;
        return true;
    }
    if (item >= Items::ADDED_SKILL_FIRST_ID && item <= Items::ADDED_SKILL_LAST_ID &&
        shownSkills() > kNumSecSkillsPerHero) {
        slot = kNumSecSkillsPerHero + (item - Items::ADDED_SKILL_FIRST_ID) / SkillPartCount;
        part = (item - Items::ADDED_SKILL_FIRST_ID) % SkillPartCount;
        return true;
    }
    return false;
}

const char* heroScreenPicture(const char* usual)
{
    if (shownSkills() == kNumSecSkillsPerHero)
        return usual;
    const char* own = strcmp(usual, "heroscr3.pcx") ? "tenscr4.pcx" : "tenscr3.pcx";
    return havePicture("of a hero", own, false) ? own : usual;
}

void layOutTenSkills(std::vector<widget*>& items, const char* skillArt)
{
    if (shownSkills() == kNumSecSkillsPerHero)
        return;
    for (int i = 0; i < items.size(); ++i)
        if (items[i])
            move(*items[i]);
    for (int slot = kNumSecSkillsPerHero; slot < shownSkills(); ++slot) {
        const int x = slot & 1 ? 161 : 18;
        items.push_back(new iconWidget(x, AddedPictureY, 44, 44, skillItem(slot, SkillPartPicture),
                                       skillArt));
        items.push_back(newText(x + 50, AddedNameY, 90, skillItem(slot, SkillPartName), font::LEFT_JUSTIFIED));
        items.push_back(newText(x + 50, AddedRankY, 90, skillItem(slot, SkillPartRank), font::LEFT_JUSTIFIED));
    }
    items.push_back(newText(208, 141, 44, Items::MORALE_VALUE_ID, font::CENTER_JUSTIFIED));
    items.push_back(newText(255, 141, 44, Items::LUCK_VALUE_ID, font::CENTER_JUSTIFIED));
}

// The pictures stop at three, the numbers do not.
void showMoraleAndLuck(const hero* who)
{
    if (!heroWin || shownSkills() == kNumSecSkillsPerHero)
        return;
    showNumber(Items::MORALE_VALUE_ID, who->GetMorale(NULL, false, false));
    showNumber(Items::LUCK_VALUE_ID, who->GetLuck(NULL, false, false));
}
}
