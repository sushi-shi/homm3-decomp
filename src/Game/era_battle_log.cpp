// The whole log of a battle in one window, "wog native dialogs.era" (0x1001B110).
#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "cmbtmgr.h"
#include "combatwindow.h"
#include "inputmgr.h"
#include "sample.h"
#include "soundmgr.h"
#include "textscroller.h"
#include "era.h"
#include "era_rounds.h"
#include "era_frame.h"

#include <string>

namespace Era {

// +----------------------------------+
// | +------------------------------+ |
// | | line of the log            |^| |
// | | line of the log            | | |
// | | the last line              |#| |
// | +------------------------------+ |
// |              [OK]                |
// +----------------------------------+
class BattleLogWindow : public FrameWindow {
    enum { Picture = 1, Dark = 2, Light = 3 };
    type_text_scroller* m_text;
    bool m_atEnd;

public:
    explicit BattleLogWindow(const std::vector<std::string*>& lines)
        : FrameWindow(-1, -1, 640, 464), m_text(NULL), m_atEnd(true)
    {
        frame(gpGame->GetLocalPlayerGamePos(), false);
        if (havePicture("of the battle log", "BattleLog.pcx", false))
            append(new bitmapBorder(32, 32, 576, 355, Picture, "BattleLog.pcx", widget::BITMAP_BORDER));
        outline(33, 33, 575, 353, Dark, dark());
        outline(32, 32, 575, 353, Light, dull());
        if (!lines.empty()) {
            std::string text;
            for (int i = 0; i < lines.size(); ++i)
                text += *lines[i] + " \n";
            m_text = new type_text_scroller(text.c_str(), 40, 38, 562, 344, "medfont2.fnt", font::PRIMARY,
                                            slider::BROWN);
            append(m_text);
            const int count = m_text->m_textSlider->numStates;
            m_text->m_textSlider->SetState(count - 1);
            m_text->m_textSlider->enable(count > 1);
        }
        okay(288, 403, DIALOG_RETURN_ACCEPT, "iOKAY.def", KEYCODE_ESCAPE);
        static_cast<button*>(GetWidget(DIALOG_RETURN_ACCEPT))->set_hotkey(KEYCODE_ENTER);
    }

    // The lines are at the end only after the window has been drawn once.
    virtual int handle_message(message& msg)
    {
        const int result = FrameWindow::handle_message(msg);
        if (m_text && m_atEnd) {
            m_atEnd = false;
            m_text->scroll_to(m_text->m_textSlider->currentState);
        }
        return result;
    }

    void run() { show(); }
};

// A click on the log or H, but not while the troops take their places. The HD edition's
// panels have a log of their own on that key and that place.
void battleLog(combatManager& battle, const message& msg)
{
    if (!plugins() || battle.InPlacementPhase || battle.IsQuickCombat() || !battle.mainWindow ||
        battle.mainWindow->HasCombatLog())
        return;
    const bool click = msg.id == MESSAGE_WIDGET && msg.codeX == widget::WIDGET_SELECT &&
                       msg.codeY == TCombatWindow::COMBAT_ROLLOVER_ID;
    if (!click && (msg.id != MESSAGE_KEY_DOWN || msg.codeX != KEYCODE_H))
        return;
    clickSound();
    BattleLogWindow window(battle.mainWindow->m_combatMessages);
    window.run();
}
}
