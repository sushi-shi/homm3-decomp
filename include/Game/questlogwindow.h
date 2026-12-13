#ifndef HOMM3_QUESTLOGWINDOW_H
#define HOMM3_QUESTLOGWINDOW_H

#include <vector>

#include "advmgr_popup.h"

// The constructor writes `byte [+0x60] = <a byte loaded from a stack
// local>` and then zeroes +0x64/+0x68/+0x6c - which is VC6's vector
// copy-constructing its empty allocator from the default argument's
// temporary and then nulling _First/_Last/_End. It zeroes one more dword
// at +0x70, and that is the whole of the object.

// The destructor closes it independently: it frees the pointer at +0x64
// and clears +0x64/+0x68/+0x6c, touching neither +0x60 nor +0x70. A
// leading byte member would push every one of those four offsets up by
// four, which is exactly the 4-byte error this pair caught.
class TQuestLogWindow : public CAdvPopup {
public:
    // Complete shows sixteen quest rows (text widget ids 1..16; Dreamcast's
    // loop had twelve) with the scroll slider as widget 17. Names invented.
    enum {
        QUEST_LOG_VISIBLE_ROWS = 16,
        QUEST_LOG_SLIDER_ID = 17
    };

    TQuestLogWindow();
    // DoQuestLog's listed quests: seer-hut indices, then quest-guard
    // indices offset by SeerHutList.size(); UpdateQuestLocator decodes both.
    std::vector<int> m_questLogList;
    // Scroll offset of the topmost listed quest: zeroed by the constructor,
    // untouched by the destructor, and read by UpdateQuestLocator (0x52e270)
    // as the base of the row index it then uses to select out of
    // m_questLogList, bailing when the sum reaches size(). The spelling is
    // a house placeholder; no dump names it.
    int m_firstVisibleQuest;  // +0x70

    virtual ~TQuestLogWindow();
    virtual int WindowHandler(message& msg);

private:
    void UpdateQuestLocator(int i);

public:
    void UpdateQuestLocators();
};
SIZE(TQuestLogWindow, 0x74);

// Defined in src/Game/questlogwindow.cpp. Declared here for its second
// consumer: THeroScreenWindow::WindowHandler's quest-log button arm calls
// it with the current hero's owner (/Gr, the id in ecx).
void DoQuestLog(int player);

#endif  /* HOMM3_QUESTLOGWINDOW_H */
