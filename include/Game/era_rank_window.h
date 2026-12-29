#ifndef HOMM3_ERA_RANK_WINDOW_H
#define HOMM3_ERA_RANK_WINDOW_H
#include <string>
#include <vector>

class army;
class armyGroup;
class font;
class hero;
class heroWindow;

namespace Era {
// The stack that a creature's window tells about: one in battle, one of an army, or just
// a kind of creature.
struct RankSubject {
    const army* fighter;
    armyGroup* group;
    int slot;
    int unit;
    RankSubject() : fighter(0), group(0), slot(-1), unit(-1) {}
};

// The numbers of the window with all details of its experience.
struct RankSheet {
    enum { Ranks = 11 };
    int unit;
    int rankUnit;            // the creature whose ranks a transformed stack keeps
    int count;
    unsigned points;
    int rank;                // 0 to 10
    int steps[Ranks + 1];    // the experience that each rank needs, and what the window
                             // counts as the end of the last one
    int tenth;               // what rank ten needs
    int reserve;             // and what a stack can gain after it
    int single;              // the most from one battle
    int share;               // percent of a hero's experience
    int banner;              // the bonus of its Warlord's Banner from 0 to 8, -1 without one
    int banners;
    int bearer;              // the hero with this stack, -1 without

    int pointsNeeded() const;
    int recruits(unsigned pointsEach, int rankThreshold) const;
    static std::string cell(const std::string& text);
};

// era_ranks.cpp: false when creatures have no experience.
bool rankSheet(const RankSubject& subject, RankSheet& sheet);
// The same stack after its upgrade.
bool upgradedSheet(const RankSheet& sheet, int unit, RankSheet& upgraded);
void changeBanner(const RankSubject& subject, int kind);
// A left click in the rank window asks to return one banner to a hero.
bool returnBanner(const RankSubject& subject, bool upgraded);
// The marks of rank and banner above the number in the creature's window.
void showMarks(heroWindow& window, int label, const RankSubject& subject);

// era_talents.cpp: the texts of "zcrexp.txt", which has one on each line.
std::string rankText(int row, const char* fallback = "");

// A picture in the larger window of a creature.
struct RankAbility {
    int picture;             // of DlgCrExp.def, or of dlg_npc3.def for a Commander
    std::string text;
    std::string hint;
};
// The skill pictures enabled for this window and what the banner does, "" without one.
// False when experience or its pictures are switched off.
bool rankAbilities(const RankSubject& subject, std::vector<RankAbility>& abilities, std::string& banner);
// The letters identifying these skills in the stack description.
std::string commanderExtras(const army* actor, hero* owner, std::vector<RankAbility>& skills);

// The window itself. False when there is none for the stack. A popup lasts as long as the
// right button is down.
bool rankWindow(const RankSubject& subject, bool popup = false);
}
#endif
