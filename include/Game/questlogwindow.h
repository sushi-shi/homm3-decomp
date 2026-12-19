#ifndef HOMM3_QUESTLOGWINDOW_H
#define HOMM3_QUESTLOGWINDOW_H

#include <vector>

#include "advmgr_popup.h"

// Evidence: at +0x60 VC6 constructs the vector's allocator, followed
// by its three pointers. The destructor releases the array at +0x64.
// The scroll position at +0x70 follows the vector.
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
    std::vector<int> m_questLogList;
    int m_firstVisibleQuest;  // +0x70

    virtual ~TQuestLogWindow();
    virtual int WindowHandler(message& msg);

private:
    void UpdateQuestLocator(int i);

public:
    void UpdateQuestLocators();
};
SIZE(TQuestLogWindow, 0x74);

// Open the log for a player, including the owner of the hero being
// inspected on the hero screen.
void DoQuestLog(int player);

#endif  /* HOMM3_QUESTLOGWINDOW_H */
