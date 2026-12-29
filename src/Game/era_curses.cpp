// The two hero status controls use the installed WoG graphics and language.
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
#include "era_hero_view.h"
#include "era_wog_text.h"
#include "era_emissary.h"
#include "era_fate.h"
#include "era_frame.h"
#include "era_mortality.h"
#include "bridge.h"

#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>

namespace Era {
std::string FateLine::hint(const hero& who) const
{
    const std::string duration = permanent ? std::string(wogText(Wog::PermanentCurse))
        : fillText(wogText(Wog::CurseDuration), numberText(value), numberText(days));
    HeroDetail e = {0};
    e.topic = TopicFate;
    e.subject = kind;
    e.amount = value;
    e.days = days;
    e.permanent = permanent;
    strncpy(e.name, Wog::curseName(kind), sizeof(e.name)-1);
    strncpy(e.base, duration.c_str(), sizeof(e.base)-1);
    DetailNote note;
    if (heroDetail(who, e, note))
        return note.text;
    return std::string(e.name) + "\n" + duration;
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
    CurseWindow(const hero& who, const std::vector<FateLine>& all)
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
            hint(First + i, one.hint(who));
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
    if (!handles(onHeroSheet))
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

static bool cupDetails(const hero& who, Cup cup, DetailNote& note, std::vector<FateLine>& all)
{
    HeroDetail e = {0};
    if (cup == GodCup) {
        e.topic = TopicBlessing;
        e.subject = emissary(&who);
        e.amount = emissaryPoints(&who);
        if (e.subject >= 0) {
            strncpy(e.name, Wog::emissarySkill(e.subject), sizeof(e.name)-1);
            const std::string text = fillText(wogText(Wog::EmissaryBlessing), e.name, numberText(e.amount));
            strncpy(e.base, text.c_str(), sizeof(e.base)-1);
        } else {
            strncpy(e.base, wogText(Wog::NoBlessing), sizeof(e.base)-1);
        }
    } else {
        listFates(&who, all);
        e.topic = TopicCurses;
        e.amount = int(all.size());
        strncpy(e.base, wogText(Wog::NoCurses), sizeof(e.base)-1);
    }
    return heroDetail(who, e, note);
}

int cupFrame(const hero* who, Cup cup)
{
    DetailNote note;
    std::vector<FateLine> all;
    return who && cupDetails(*who, cup, note, all) ? note.cup : 6;
}

bool openCup(const hero* who, Cup cup, bool popup)
{
    if (!who || !cupsShown())
        return false;
    DetailNote note;
    std::vector<FateLine> all;
    if (!cupDetails(*who, cup, note, all))
        return false;
    if (!note.showFates || all.empty()) {
        NormalDialog(note.text, popup ? NORMAL_DIALOG_POPUP : NORMAL_DIALOG_DEFAULT);
        return true;
    }
    // The right button opens the same window, and it stays open.
    if (havePicture("of the curses", "WoGCurse.def", true)) {
        CurseWindow window(*who, all);
        window.open();
    }
    return true;
}
}
