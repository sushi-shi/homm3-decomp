// The cups of the hero screen and the window with a hero's curses. The engine
// of WoG has them in every game, whatever the scripts do.
#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "font.h"
#include "text.h"
#include "textwdgt.h"
#include "kb.h"
#include "misc.h"
#include "era.h"
#include "era_language.h"
#include "era_curses.h"
#include "era_demolition.h"
#include "era_emissary.h"
#include "era_fate.h"
#include "era_frame.h"
#include "era_mortality.h"
#include "bridge.h"

#include <stdio.h>
#include <string>
#include <vector>

namespace Era {
// FillCurseStruct (0x754F71) skips ten rows after curse 40. Its
// permanent marker uses the original length to recognize 9999.
std::string FateLine::hint() const
{
    const int row = kind + (kind > 40 ? 90 : 80);
    const std::string duration = permanent ? std::string(wogText(72))
        : fillText(wogText(71), numberText(value), numberText(days));
    return std::string("{") + wogText(row) + "}\n(" + duration + ")";
}

namespace {
// "wog native dialogs.era" (0x1000C5C0).
//
//   +---------------------------------------+
//   | [ ] [ ] [ ] [ ] ...                   |  13 pictures of 44 in a row,
//   | [ ] ...                               |  45 from one to the next
//   |---------------------------------------|
//   |   name of the one under the    [ OK ] |
//   |   mouse and how long it lasts         |
//   +---------------------------------------+
class CurseWindow : public HintWindow {
    enum { Line = 2, Rule = 3, First = 11, Row = 13, Step = 45, Margin = 18, Width = 620 };

public:
    explicit CurseWindow(const std::vector<FateLine>& all)
        : HintWindow(Width, 92 + Step * ((all.size() + Row - 1) / Row), Line)
    {
        frame(gpGame->GetLocalPlayerGamePos(), false);
        append(new textWidget(8, height - 62, 518, 48, "", dialogFont(SmallFont), font::PRIMARY, Line,
                              font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED));
        append(new coloredBorder(Margin, height - 64, 584, 1, Rule, yellow(),
                                 widget::COLORED_BORDER));
        for (unsigned i = 0; i < all.size(); ++i) {
            const FateLine& one = all[i];
            append(new iconWidget(Margin + int(i % Row) * Step, Margin + int(i / Row) * Step, 44, 44,
                                  First + i, "WoGCurse.def", one.kind));
            hint(First + i, one.hint());
        }
        okay(520, height - 53, DIALOG_RETURN_OK, "iOkay.def", KEYCODE_ENTER);
        static_cast<button*>(GetWidget(DIALOG_RETURN_OK))->set_hotkey(KEYCODE_ESCAPE);
        hint(DIALOG_RETURN_OK, dialogText(84, "OK"));
    }

    virtual int handle_message(message& msg)
    {
        if (msg.id == MESSAGE_MOUSE_MOVE)
            hover(msg.mouseX, msg.mouseY);
        if (msg.id == MESSAGE_WIDGET && msg.codeX == widget::WIDGET_DESELECT &&
            msg.codeY == DIALOG_RETURN_OK)
            return finish(msg, DIALOG_RETURN_OK);
        return MESSAGE_DISPATCH_CONSUME;
    }

    void open() { show(); }
};
}

bool cupsShown()
{
    static int s_there = -1;
    if (!plugins())
        return false;
    if (s_there < 0)
        s_there = havePicture("of a hero", "ZGodBon.def", true);
    return s_there != 0;
}

//        63   113         0x007547C2, 0x00754842
//   180  +--+ +--+
//        |G | |C |        44 x 44
//        +--+ +--+
//
// These branches test IsWoG (0x7547DB and 0x75485B). ERA keeps it on
// even when the preference in option 5 is off (Erm.pas 9347 to 9376).
widget* newCup(Cup cup, int id)
{
    // 10SSkills puts both cups beside the experience.
    const bool moved = shownSkills() > kNumSecSkillsPerHero;
    const int x = cup == GodCup ? (moved ? 66 : 63) : 113;
    return new iconWidget(x, moved ? 171 : 180, 44, 44, id, "ZGodBon.def");
}

int cupFrame(const hero* who, Cup cup)
{
    if (cup == CurseCup)
        return 5;
    const int god = emissary(who);
    return god < 0 ? 6 : god;
}

bool openCup(const hero* who, Cup cup, bool popup)
{
    if (!cupsShown())
        return false;
    const int type = popup ? NORMAL_DIALOG_POPUP : NORMAL_DIALOG_DEFAULT;
    if (cup == GodCup) {
        const int god = emissary(who);
        if (god < 0) {
            NormalDialog(wogText(53), type);
            return true;
        }
        // BlessesDescr (0x754D69) uses the name of the skill from the
        // same zmess00.txt table as the message around it.
        const std::string text = fillText(wogText(54), wogText(55 + god), numberText(emissaryPoints(who)));
        NormalDialog(text.c_str(), type);
        return true;
    }
    std::vector<FateLine> all;
    listFates(who, all);
    if (all.empty()) {
        NormalDialog(wogText(70), type);
        return true;
    }
    // The right button opens the same window, and it stays open.
    if (havePicture("of the curses", "WoGCurse.def", true)) {
        CurseWindow window(all);
        window.open();
    }
    return true;
}
}
