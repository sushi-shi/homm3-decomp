// The windows of ERA Scripts 725, bounty hunting.erm: opt725b.txt, opt725f.txt,
// opt725r.txt and opt725r2.txt, all on the same sheet of paper.
#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "herotraits.h"
#include "textwdgt.h"
#include "window.h"
#include "resourcemanager.h"
#include "era_language.h"
#include "era.h"
#include "era_bounty_windows.h"
#include "era_input.h"
#include "era_window.h"
#include "bridge.h"

#include <stdio.h>

namespace Era {

static const char* portrait(const hero& who)
{
    return akHeroTraits[who.portrait].m_large_portrait_name;
}

static void setNumber(WindowResult& r, int item, int value)
{
    char text[16];
    sprintf(text, "%d", value);
    setText(r, item, text);
}

// +-----------------------------+
// |      Discovered a gang      |
// | +--------+  Leader: name    |
// | |portrait|  [A] [D] [P] [K] |
// | +--------+   3   2   1   2  |
// | [unit]  [unit] [unit] [unit]|
// |   12      30     8          |
// |     Bounty available for    |
// | (gold)   750 gold    [ OK ] |
// +-----------------------------+
class WantedWindow : public WindowDriver {
    enum { Okay = 1, Found = 12, Leader = 13, Bounty = 15, Gold = 16, Portrait = 20, Primary = 31, Units = 41,
           Counts = 51, Troops = 4 };
    const hero& m_leader;
    const BountyNewsResult& m_words;

public:
    WantedWindow(const hero& leader, const BountyNewsResult& words) : m_leader(leader), m_words(words) {}

    virtual void answer(const Window& e, WindowResult& r)
    {
        if (e.action == WindowActionRelease && e.item == Okay)
            r.close = WindowCloseAccept;
        if (e.action != WindowActionOpen)
            return;
        setText(r, Found, m_words.lines[0]);
        setText(r, Leader, m_words.lines[1]);
        setText(r, Bounty, m_words.lines[2]);
        setText(r, Gold, m_words.lines[3]);
        setHint(r, Okay, m_words.close);
        change(r, WindowChangePicture, Portrait, 0, portrait(m_leader));
        for (int i = 0; i < Troops; ++i) {
            setNumber(r, Primary + i, m_leader.GetPrimarySkill(i));
            const int count = m_leader.heroArmy.numTroops[i];
            if (m_leader.heroArmy.armies[i] >= 0 && count > 0) {
                setFrame(r, Units + i, m_leader.heroArmy.armies[i] + 2);
                setNumber(r, Counts + i, count);
            } else {
                enableItem(r, Units + i, false);
                setText(r, Counts + i, "");
            }
        }
    }
};

class KingdomWindow : public WindowDriver {
    enum { Okay = 1, Above = 12, Below = 13, Flag = 20 };
    int m_color;
    const BountyNewsResult& m_words;

public:
    KingdomWindow(int color, const BountyNewsResult& words) : m_color(color), m_words(words) {}

    virtual void answer(const Window& e, WindowResult& r)
    {
        if (e.action == WindowActionRelease && e.item == Okay) {
            r.close = WindowCloseAccept;
        } else if (e.action == WindowActionOpen) {
            setText(r, Above, m_words.lines[0]);
            setText(r, Below, m_words.lines[1]);
            setHint(r, Okay, m_words.close);
            setFrame(r, Flag, m_color);
        }
    }
};

// Without a place for another hero the window has the button for the gold only.
class CaptiveWindow : public WindowDriver {
    enum { Hire = 3, Execute = 4, Title = 10, Words = 11, HeroFrame = 70, GoldFrame = 71, Portrait = 80, Name = 90,
           Gold = 91 };

    // Both captive sheets leave twenty pixels for the title and eighty
    // above the portraits. Preserve the sheet's font when the text fits.
    void caption(WindowResult& r, int id, const char* text)
    {
        setText(r, id, text);
        widget* item = window->GetWidget(id);
        if (!item || item->style != widget::TEXT_WIDGET)
            return;
        textWidget* label = static_cast<textWidget*>(item);
        const DialogFont sizes[] = { MediumFont, SmallFont };
        for (int i = 0; i < 2; ++i) {
            font* face = label->Font;
            if (face->LineLength(text, label->width) * face->fs.height <= label->height)
                break;
            label->Font = ResourceManager::GetFont(dialogFont(sizes[i]));
            ResourceManager::Dispose(face);
        }
    }

    int m_leader;
    const BattleRewardResult& m_words;

public:
    bool hired;

    CaptiveWindow(int leader, const BattleRewardResult& words) : m_leader(leader), m_words(words), hired(false) {}

    virtual void answer(const Window& e, WindowResult& r)
    {
        hero* leader = gpGame->GetHero(THeroID(m_leader));
        if (e.action == WindowActionOpen) {
            caption(r, Title, m_words.title);
            caption(r, Words, m_words.prompt);
            setText(r, Name, leader->name);
            setNumber(r, Gold, m_words.payment.change[GOLD]);
            change(r, WindowChangePicture, Portrait, 0, portrait(*leader));
            setHint(r, HeroFrame, m_words.hints[0]);
            setHint(r, GoldFrame, m_words.hints[1]);
            setHint(r, Hire, m_words.hints[2]);
            setHint(r, Execute, m_words.hints[3]);
        } else if (e.action == WindowActionRight && e.item == HeroFrame) {
            quickHeroScreen(leader);
        } else if (e.action == WindowActionRelease && (e.item == Hire || e.item == Execute)) {
            hired = e.item == Hire;
            r.close = WindowCloseAccept;
        }
    }
};

void showWanted(const hero& leader, const BountyNewsResult& words)
{
    WantedWindow driver(leader, words);
    WindowState state;
    showWindow(WindowKindWanted, state, &driver);
}

void showKingdom(int color, const BountyNewsResult& words)
{
    KingdomWindow driver(color, words);
    WindowState state;
    showWindow(WindowKindKingdom, state, &driver);
}

int askCaptive(int leader, bool canHire, const BattleRewardResult& words)
{
    CaptiveWindow driver(leader, words);
    WindowState state;
    if (!showWindow(canHire ? WindowKindCaptive : WindowKindExecution, state, &driver))
        return -1;
    return driver.hired;
}

} // namespace Era
