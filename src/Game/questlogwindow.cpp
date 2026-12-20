#include "va.h"

#include <string.h>

#include "questlogwindow.h"

#include "border.h"
#include "button.h"
#include "game.h"
#include "inputmgr.h"
#include "kb.h"
#include "message.h"
#include "mousemgr.h"
#include "seerhut.h"
#include "slider.h"
#include "terrain.h"
#include "textwdgt.h"
#include "widget.h"
#include "winmgr.h"

static TQuestLogWindow* g_questLogWnd;

static void QuestSliderCallback(int state, heroWindow* parent_window)
{
    g_questLogWnd->m_firstVisibleQuest = state;
    g_questLogWnd->UpdateQuestLocators();
    g_questLogWnd->DrawWindow(
        true, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
}

TQuestLogWindow::TQuestLogWindow()
  : CAdvPopup(205, 32, 389, 535, SAVEBACK),
    m_firstVisibleQuest(0)
{
    Widgets.reserve(20);
    Widgets.push_back(new bitmapBorder(
        0, 0, width, height, 0, "QuestLog.pcx", widget::BITMAP_BORDER));

    Widgets.push_back(new textWidget(
        45, 122, 285, 20, NULL, "smalfont.fnt", font::PRIMARY, 1,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(
        45, 142, 285, 20, NULL, "smalfont.fnt", font::PRIMARY, 2,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(
        45, 162, 285, 20, NULL, "smalfont.fnt", font::PRIMARY, 3,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(
        45, 182, 285, 20, NULL, "smalfont.fnt", font::PRIMARY, 4,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(
        45, 202, 285, 20, NULL, "smalfont.fnt", font::PRIMARY, 5,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(
        45, 222, 285, 20, NULL, "smalfont.fnt", font::PRIMARY, 6,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(
        45, 242, 285, 20, NULL, "smalfont.fnt", font::PRIMARY, 7,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(
        45, 262, 285, 20, NULL, "smalfont.fnt", font::PRIMARY, 8,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(
        45, 282, 285, 20, NULL, "smalfont.fnt", font::PRIMARY, 9,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(
        45, 302, 285, 20, NULL, "smalfont.fnt", font::PRIMARY, 10,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(
        45, 322, 285, 20, NULL, "smalfont.fnt", font::PRIMARY, 11,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(
        45, 342, 285, 20, NULL, "smalfont.fnt", font::PRIMARY, 12,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(
        45, 362, 285, 20, NULL, "smalfont.fnt", font::PRIMARY, 13,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(
        45, 382, 285, 20, NULL, "smalfont.fnt", font::PRIMARY, 14,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(
        45, 402, 285, 20, NULL, "smalfont.fnt", font::PRIMARY, 15,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(
        45, 422, 285, 20, NULL, "smalfont.fnt", font::PRIMARY, 16,
        font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));

    Widgets.push_back(new slider(
        335, 112, 16, 343, QUEST_LOG_SLIDER_ID, 10, QuestSliderCallback,
        slider::BROWN, QUEST_LOG_VISIBLE_ROWS, false));
    Widgets.push_back(new button(
        324, 470, 32, 32, DIALOG_RETURN_OK, "QLexit.def",
        0, 1, true, KEYCODE_ENTER, widget::BUTTON));

    for (std::vector<widget*>::iterator it = Widgets.begin();
         it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, -1);
        else
            MemError();
    }
}

TQuestLogWindow::~TQuestLogWindow()
{
    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it)
        delete *it;
}

// The slider gives the top entry in the filtered list. Decode the
// map object at that position plus the visible row number.
void TQuestLogWindow::UpdateQuestLocator(int i)
{
    message msg;
    msg.id = MESSAGE_WIDGET;

    if (m_firstVisibleQuest + i < m_questLogList.size()) {
        int quest = m_questLogList[m_firstVisibleQuest + i];

        if (quest >= gpGame->worldMap.SeerHutList.size()) {
            quest -= gpGame->worldMap.SeerHutList.size();
            type_quest_guard& guard = gpGame->worldMap.m_questGuardList[quest];
            strcpy(gText, guard.get_log_text().c_str());
        } else {
            TSeerHut& hut = gpGame->worldMap.SeerHutList[quest];
            strcpy(gText, hut.get_log_text().c_str());
        }

        msg.codeX = widget::WIDGET_SET_TEXT;
        msg.codeY = i + 1;
        msg.extra = reinterpret_cast<int>(gText);
        BroadcastMessage(msg);
    }
}

void TQuestLogWindow::UpdateQuestLocators()
{
    for (int i = 0; i < QUEST_LOG_VISIBLE_ROWS; ++i)
        UpdateQuestLocator(i);
}

int TQuestLogWindow::WindowHandler(message& msg)
{
    int result = CAdvPopup::WindowHandler(msg);
    if (result)
        return result;
    return TrueFalseDialogHandler(msg);
}

// Collect the player's visible quests in map order, huts before guards.
// For a map with three huts and two guards the entry numbers are
//
//       hut 0    hut 1    hut 2    guard 0    guard 1
//         0        1        2         3          4
//
// A player who knows only hut 2 and guard 0 sees entries 2 and 3.
// The slider clamps a nonpositive resolution to a single position.
void DoQuestLog(int player)
{
    int i;
    message msg;

    gpMouseManager->SetPointer(0, mouseManager::DEFAULT_SET);

    g_questLogWnd = new TQuestLogWindow;
    if (!g_questLogWnd)
        MemError();

    int numberSeerHuts = gpGame->worldMap.SeerHutList.size();
    for (i = 0; i < numberSeerHuts; ++i) {
        TSeerHut& hut = gpGame->worldMap.SeerHutList[i];
        if (hut.has_log_text() && hut.has_quest(player))
            g_questLogWnd->m_questLogList.push_back(i);
    }

    for (i = 0; i < gpGame->worldMap.m_questGuardList.size(); ++i) {
        type_quest_guard& guard = gpGame->worldMap.m_questGuardList[i];
        if (guard.has_log_text() && guard.has_quest(player))
            g_questLogWnd->m_questLogList.push_back(i + numberSeerHuts);
    }

    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_SET_SLIDER_RESOLUTION;
    msg.codeY = TQuestLogWindow::QUEST_LOG_SLIDER_ID;
    msg.extra = g_questLogWnd->m_questLogList.size()
        - (TQuestLogWindow::QUEST_LOG_VISIBLE_ROWS - 1);
    g_questLogWnd->BroadcastMessage(msg);

    g_questLogWnd->UpdateQuestLocators();
    g_questLogWnd->DoModal(false);
    delete g_questLogWnd;
}
