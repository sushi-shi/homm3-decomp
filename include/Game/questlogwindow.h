#ifndef HOMM3_QUESTLOGWINDOW_H
#define HOMM3_QUESTLOGWINDOW_H

#include <string>
#include <vector>

#include "fixed_ints.h"
#include "advmgr_popup.h"
#include "armygrp.h"
#include "primaryskill.h"
#include "struct.h"

class bitmapBackedTextWidget;
class bitmapBorder;
class iconWidget;
class slider;
class textWidget;
class type_quest;

class TQuestLogWindow : public CAdvPopup {
public:
    // Widget IDs 1..16 are the visible rows.
    enum {
        QUEST_LOG_VISIBLE_ROWS = 16,
        QUEST_LOG_SLIDER_ID = 17
    };

    TQuestLogWindow();
    // Entries refer to the unfiltered map pools. Add the total hut
    // count to each quest guard's index, even for huts omitted here.
    std::vector<i32> m_questLogList;
    i32 m_firstVisibleQuest;

    virtual ~TQuestLogWindow();
    virtual i32 WindowHandler(message& msg);

private:
    void UpdateQuestLocator(i32 i);

public:
    void UpdateQuestLocators();
};

// The HD edition's quest log. Each quest the player has heard of and can
// still finish gets a frame: the hut's or guard's picture, its name and
// the days left on the left, the requirement in pictures on the right,
// four frames at a time (five on screens at least 664 rows high). The
// window is as wide as its widest requirement needs.
//
//   +-----------------------------------------------------+
//   |                      Quest Log                      |  64 high
//   |  +-----------------+-----------------------------+  |
//   |[hut]  Days left: 3 | [slot][slot]                |#|  a frame every
//   |  |   Marco the Seer|   12    5                   |#|  90 rows, the
//   |  +-----------------+-----------------------------+#|  slider on the
//   |  ...                                              |#|  right
//   |                                          [close]   |
//   | status line                                         |
//   +-----------------------------------------------------+
//    0  30       131      291                    W - 46
//
// A click on a quest's picture, or on the monster of a monster quest,
// closes the window and shows that place on the map. The status line
// names what the pointer is on and gives the quest's requirement.
class TQuestListWindow : public CAdvPopup {
public:
    explicit TQuestListWindow(i32 player);
    virtual ~TQuestListWindow();
    // Run the window. True when the player chose a place to see; the
    // view that shows it is then in origin.
    bool Choose(type_point& origin);
    virtual i32 WindowHandler(message& msg);

    // Public: TRow sizes its arrays with these, and Visual C++ 6.0 gives
    // a nested class no access to its outer class's private names.
    enum {
        ROWS_SHORT_SCREEN = 4,
        ROWS_TALL_SCREEN = 5,
        MAX_ROWS = ROWS_TALL_SCREEN,
        SKILL_SLOTS = kNumPrimarySkills,
        ARTIFACT_SLOTS = 8,
        CREATURE_SLOTS = armyGroup::ARMY_GROUP_SLOT_COUNT,
        RESOURCE_SLOTS = NUM_RESOURCES,
        // A row's widgets are numbered from ROW_ID_STEP * (row + 1).
        ROW_ID_STEP = 1000,
        PLACE_ID = 0,
        NAME_ID = 1,
        DAYS_ID = 2,
        FRAME_ID = 3,
        MONSTER_ID = 4,
        MONSTER_MARK_ID = 5,
        TITLE_ID = 1,
        SLIDER_ID = 10,
        STATUS_ID = 11,
        FRAME_FIRST_ID = 100
    };

private:

    // A quest and the hut or guard that gives it.
    struct TEntry {
        type_quest* quest;
        std::string name;
        // The map picture of the hut or guard, and its entrance.
        std::string picture;
        type_point place;
    };

    // The widgets of one frame. Each kind of requirement has its own set,
    // shown only for a quest of that kind.
    struct TRow {
        iconWidget* place;
        textWidget* name;
        textWidget* days;
        bitmapBorder* frame;
        bitmapBorder* levelSlot;
        textWidget* level;
        iconWidget* levelIcon;
        bitmapBorder* skillSlots[SKILL_SLOTS];
        textWidget* skills[SKILL_SLOTS];
        iconWidget* skillIcons[SKILL_SLOTS];
        bitmapBorder* enemyHero;
        iconWidget* enemyHeroMark;
        iconWidget* monster;
        iconWidget* monsterMark;
        bitmapBorder* artifactSlots[ARTIFACT_SLOTS];
        iconWidget* artifacts[ARTIFACT_SLOTS];
        iconWidget* creatures[CREATURE_SLOTS];
        textWidget* creatureCounts[CREATURE_SLOTS];
        iconWidget* resources[RESOURCE_SLOTS];
        textWidget* resourceAmounts[RESOURCE_SLOTS];
        bitmapBorder* playerHero;
        iconWidget* crest;
    };

    static i32 GoalWidth(const type_quest* quest);
    void CollectQuests(i32 player);
    void AddRow(i32 row, i32 frameWidth);
    void HideRow(TRow& row);
    void ShowEntry(TRow& row, const TEntry& entry);
    void ShowRows();
    const char* HoverText(const widget* hit);
    static void SliderMoved(i32 position, heroWindow* window);

    std::vector<TEntry> m_entries;
    i32 m_rows;
    i32 m_top;
    TRow m_row[MAX_ROWS];
    bitmapBackedTextWidget* m_status;
    std::string m_statusText;
    bool m_chosen;
    type_point m_origin;
};

// Open the log for a player, including the owner of the hero being
// inspected on the hero screen. True when the HD edition's log moved the
// adventure map's view to a quest; the caller redraws the map.
bool DoQuestLog(i32 player);

#endif
