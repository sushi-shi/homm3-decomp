#include "platform.h"
#include "includes.h"
#include "font.h"
#include "game.h"
#include "global.h"
#include "inputmgr.h"
#include "kb.h"
#include "misc.h"
#include "textwdgt.h"
#include "era.h"
#include "era_creature_view.h"
#include "era_frame.h"
#include "era_language.h"
#include "era_settings.h"

namespace Era {

static const struct {
    int Settings::* value;
    const char* text;
    const char* help;
} g_boxes[] = {
    { &Settings::battleDialog, "eci.settings.battle_dialog", "eci.settings.battle_dialog_hint" },
    { &Settings::armyDialog, "eci.settings.army_dialog", "eci.settings.army_dialog_hint" },
    { &Settings::recruitmentDialog, "eci.settings.recruitment_dialog", "eci.settings.recruitment_dialog_hint" },
    { &Settings::creatureSkills, "eci.settings.creature_skills", "eci.settings.creature_skills_hint" },
    { &Settings::inactiveCreatureSkills, "eci.settings.inactive_creature_skills",
      "eci.settings.inactive_creature_skills_hint" },
    { &Settings::commanderSkills, "eci.settings.commander_skills", "eci.settings.commander_skills_hint" },
    { &Settings::battlePanel, "eci.settings.battle_panel", "eci.settings.battle_panel_hint" }
};

// PluginSettingsDlg (0x1000C7C0) of "Interface_EnhancedCreatureInformation.era".
//
//   +-------------------------------------+
//   |     Creature Information Settings   |
//   |  [v] Enhanced creature dialog ...   |  seven lines, 30 pixels apart
//   |  ...                                |
//   | [Cancel]                     [ OK ] |
//   +-------------------------------------+
class CreatureOptions : public FrameWindow {
    enum { Boxes = sizeof(g_boxes) / sizeof(g_boxes[0]), Box = 100, Words = 200, Cancel = DIALOG_RETURN_CANCEL };
    bool m_on[Boxes];

    void toggle(int box)
    {
        m_on[box] = !m_on[box];
        static_cast<iconWidget*>(GetWidget(Box + box))->SetIconFrame(m_on[box]);
        clickSound();
        DrawWindow(true, Box + box, Box + box);
    }

public:
    CreatureOptions() : FrameWindow(DIALOG_CENTER, DIALOG_CENTER, 450, 348)
    {
        frame(gpGame->GetLocalPlayerGamePos(), false);
        append(new textWidget(24, 18, 402, 24, modText("eci.settings.title"), "bigfont.fnt", font::WHITE,
                              NO_WIDGET_ID, font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED));
        for (int i = 0; i < Boxes; ++i) {
            const int top = 55 + 30 * i;
            m_on[i] = settings().*g_boxes[i].value != 0;
            CSprite* sprite = ResourceManager::GetSprite("sysopchk.def");
            append(new iconWidget(34, top, sprite->GetWidth(), sprite->GetHeight(), Box + i, "sysopchk.def", m_on[i]));
            ResourceManager::Dispose(sprite);
            append(new textWidget(70, top, 390, 24, modText(g_boxes[i].text), "medfont.fnt", font::PRIMARY, Words + i,
                                  font::VERT_CENTER_JUSTIFIED));
            GetWidget(Box + i)->set_help_text(modText(g_boxes[i].help), NULL, true);
            GetWidget(Words + i)->set_help_text(modText(g_boxes[i].help), NULL, true);
        }
        append(new bitmapBorder(349, 287, 66, 32, NO_WIDGET_ID, "Box66x32.pcx", widget::BITMAP_BORDER));
        append(new button(350, 288, DIALOG_BUTTON_WIDTH, DIALOG_BUTTON_HEIGHT, DIALOG_RETURN_OK, "iOkay32.def",
                          button::eButtonNormal, button::eButtonSelected, true, KEYCODE_ENTER));
        append(new bitmapBorder(23, 287, BUTTON_BOX_WIDTH, BUTTON_BOX_HEIGHT, NO_WIDGET_ID, "Box64x30.pcx",
                                widget::BITMAP_BORDER));
        append(new button(24, 288, DIALOG_BUTTON_WIDTH, DIALOG_BUTTON_HEIGHT, Cancel, "iCancel.def",
                          button::eButtonNormal, button::eButtonSelected, true, KEYCODE_ESCAPE));
    }

    virtual int handle_message(message& msg)
    {
        if (msg.id != MESSAGE_WIDGET)
            return MESSAGE_DISPATCH_CONSUME;
        const int box = msg.codeY >= Words ? msg.codeY - Words : msg.codeY - Box;
        switch (msg.codeX) {
        case widget::WIDGET_SELECT:
            if (unsigned(box) < Boxes)
                toggle(box);
            break;
        case widget::WIDGET_RIGHT_SELECT:
            if (unsigned(box) < Boxes)
                NormalDialog(modText(g_boxes[box].help), NORMAL_DIALOG_POPUP);
            break;
        case widget::WIDGET_DESELECT:
            if (msg.codeY == DIALOG_RETURN_OK || msg.codeY == Cancel)
                return finish(msg, msg.codeY);
            break;
        }
        return MESSAGE_DISPATCH_CONSUME;
    }

    void run()
    {
        show();
        if (gpWindowManager->dialogReturn != DIALOG_RETURN_OK)
            return;
        for (int i = 0; i < Boxes; ++i)
            settings().*g_boxes[i].value = m_on[i];
        if (!saveSettings())
            NormalDialog(modText("eci.settings.save_failed"), NORMAL_DIALOG_DEFAULT);
    }
};

void creatureInfoOptions()
{
    CreatureOptions window;
    window.run();
}

}
