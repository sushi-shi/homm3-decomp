#ifndef HOMM3_QUESTLOGWINDOW_H
#define HOMM3_QUESTLOGWINDOW_H

#include <vector>

#include "fixed_ints.h"
#include "advmgr_popup.h"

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

// Open the log for a player, including the owner of the hero being
// inspected on the hero screen.
void DoQuestLog(i32 player);

#endif
