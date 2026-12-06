#ifndef HOMM3_QUESTLOGWINDOW_H
#define HOMM3_QUESTLOGWINDOW_H

#include <vector>

#include "advmgr_popup.h"

// The destructor closes it independently. A leading byte member would
// push every one of those four offsets up by four, which is exactly the
// 4-byte error this pair caught.
class TQuestLogWindow : public CAdvPopup {
public:
    // Complete shows sixteen quest rows with the scroll slider as widget
    // 17.
    enum {
        QUEST_LOG_VISIBLE_ROWS = 16,
        QUEST_LOG_SLIDER_ID = 17
    };

    TQuestLogWindow();
    std::vector<int> m_seerHutLogList;
    // Scroll offset of the topmost listed quest: zeroed by the constructor,
    // untouched by the destructor, and read by UpdateQuestLocator as the
    // base of the row index it then uses to select out of seerHutLogList,
    // bailing when the sum reaches size().
    int m_firstVisibleQuest;

    virtual ~TQuestLogWindow();
    virtual int WindowHandler(message& msg);

    void UpdateQuestLocator(int i);
    void UpdateQuestLocators();
};

// Defined in src/Game/questlogwindow.cpp. Declared here for its second
// consumer: THeroScreenWindow::WindowHandler's quest-log button arm calls
// it with the current hero's owner.
void DoQuestLog(int player);

#endif
