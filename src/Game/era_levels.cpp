#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "hdoptions.h"
#include "hero.h"
#include "kb.h"
#include "inputmgr.h"
#include "soundmgr.h"
#include "levelupwindow.h"
#include "era.h"
#include "era_frame.h"
#include "era_language.h"
#include "era_levels.h"
#include "era_window.h"
#include "era_rules.h"
#include "bridge.h"

namespace Era {
// The hero and Commander dialogs both ask for this key when the player opens them.
const char* skipHint()
{
    return modText("wnd.level_up_dlg.skip_hint");
}

namespace {
enum { SkipButton = 0x7e4 };
enum { NotAnswered = 0 };       // the message goes on to the window
LevelBatch* s_batch;
}

LevelBatch::LevelBatch(const hero* who, int levels)
    : m_outer(s_batch), m_who(who),
      m_many(plugins() && setting(World::SettingLevelWindows) && levels >= setting(World::SettingLevelWindows)), m_choice(Ask)
{
    s_batch = this;
}

LevelBatch::~LevelBatch()
{
    s_batch = const_cast<LevelBatch*>(m_outer);
}

bool LevelBatch::many(const hero* who)
{
    return s_batch && s_batch->m_who == who && s_batch->m_many;
}

// Keep the first automatic level distinct so it can still play the sound.
bool LevelBatch::beginLevel(const hero* who)
{
    if (many(who) && s_batch->m_choice == Silent)
        return false;
    launch_sample("nwherolv.82m");
    if (many(who) && s_batch->m_choice == FirstAutomatic) {
        s_batch->m_choice = Silent;
        return false;
    }
    return true;
}

void LevelBatch::skip()
{
    s_batch->m_choice = setting(World::SettingLevelFirst) ? FirstAutomatic : Silent;
}

void SkipFrame::Draw() const
{
    gpWindowManager->screenBitmap->FillRect(parentWindow->x + x, parentWindow->y + y, width, height, 0);
    coloredBorderFrame::Draw();
}

//   |  [skip]               [ OK ] |   as far from the left edge as OK from the right one
//   +------------------------------+
void openLevel(TLevelUpWindow& window, const hero* who)
{
    button* okay = static_cast<button*>(window.GetWidget(DIALOG_RETURN_OK));
    if (!plugins() || !okay)
        return;
    if (setting(World::SettingLevelSpace))
        okay->set_hotkey(KEYCODE_SPACE);
    if (!LevelBatch::many(who) || !havePicture("of a new level", "iOKAL.def", true))
        return;
    const int x = window.width - okay->x - DIALOG_BUTTON_WIDTH;
    widget* parts[2];
    parts[0] = new SkipFrame(x - 2, okay->y - 3, DIALOG_BUTTON_WIDTH + 4, DIALOG_BUTTON_HEIGHT + 6);
    parts[1] = new button(x, okay->y, DIALOG_BUTTON_WIDTH, DIALOG_BUTTON_HEIGHT, SkipButton, "iOKAL.def");
    for (int i = 0; i < 2; ++i) {
        window.Widgets.push_back(parts[i]);
        window.AddWidget(parts[i], APPEND_PRIORITY);
    }
}

static int leave(message& msg, int result)
{
    gpWindowManager->dialogReturn = result;
    if (result == DIALOG_RETURN_TIMEOUT)
        giDialogTimeout = 0;
    msg.id = MESSAGE_WIDGET;
    msg.codeX = msg.codeY = widget::WIDGET_END_DIALOG;
    return MESSAGE_DISPATCH_FORWARD;
}

// NativeDlg::IsCtrlConfirm checks the modifier on the message itself,
// including key presses before the player has selected a skill.
bool levelAutoConfirm(const message& msg)
{
    if (!setting(World::SettingLevelCtrl) || !(msg.qualifier & MESSAGE_MODIFIER_CONTROL))
        return false;
    if (msg.id == MESSAGE_KEY_DOWN || msg.id == MESSAGE_KEY_UP)
        return msg.codeX == KEYCODE_ENTER || msg.codeX == KEYCODE_ESCAPE || msg.codeX == KEYCODE_SPACE;
    return msg.id == MESSAGE_WIDGET && msg.codeY == DIALOG_RETURN_OK &&
           (msg.codeX == widget::WIDGET_SELECT || msg.codeX == widget::WIDGET_DESELECT);
}

LevelClicks::LevelClicks(const hero* who) : m_hero(who->id), m_picked(0), m_clicked(0) {}

int LevelClicks::input(int selected, message& msg)
{
    if (!plugins())
        return NotAnswered;
    const hero* who = gpGame->GetHero(THeroID(m_hero));
    if (LevelBatch::many(who)) {
        const bool skip = msg.id == MESSAGE_WIDGET && msg.codeY == SkipButton;
        if (skip && msg.codeX == widget::WIDGET_RIGHT_SELECT) {
            showPopup(skipHint());
            return MESSAGE_DISPATCH_CONSUME;
        }
        if (levelAutoConfirm(msg) || (skip && msg.codeX == widget::WIDGET_DESELECT)) {
            LevelBatch::skip();
            return leave(msg, DIALOG_RETURN_TIMEOUT);
        }
    }
    // The HD edition's window opens the hero screen from the portrait and
    // takes a skill by a double click itself.
    if (msg.id != MESSAGE_WIDGET || (gHDOptions.active && kHDLevelUpExtensions))
        return NotAnswered;
    const bool right = msg.codeX == widget::WIDGET_RIGHT_SELECT;
    if (setting(World::SettingLevelPortrait) && msg.codeY == TLevelUpWindow::PORTRAIT_ID &&
        (right || msg.codeX == widget::WIDGET_SELECT)) {
        HeroView(who->id, true, true, right);
        return MESSAGE_DISPATCH_CONSUME;
    }
    if (msg.codeX == widget::WIDGET_SELECT &&
        (msg.codeY == TLevelUpWindow::SKILLICON_1_ID || msg.codeY == TLevelUpWindow::SKILLICON_2_ID)) {
        const u32 now = GameTime::Get();
        if (m_picked == msg.codeY && selected == msg.codeY && now - m_clicked < u32(setting(World::SettingDoubleClick))) {
            m_picked = 0;
            return leave(msg, msg.codeY);
        }
        m_picked = msg.codeY;
        m_clicked = now;
    }
    return NotAnswered;
}
}
