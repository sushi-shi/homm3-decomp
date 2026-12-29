// The windows of ERA Scripts 760, achievements.erm: opt760_1.txt, opt760_2.txt
// and the message in the panel of the adventure map.
#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "herotraits.h"
#include "advmgr.h"
#include "border.h"
#include "bottomviewsubwindow.h"
#include "font.h"
#include "iconwdgt.h"
#include "kb.h"
#include "resourcemanager.h"
#include "text.h"
#include "textwdgt.h"
#include "era.h"
#include "era_achievements.h"
#include "era_merit_windows.h"
#include "era_window.h"
#include "bridge.h"
#include "state.h"

#include <stdio.h>
#include <string.h>

namespace Era {

static std::string meritSprite(int kind)
{
    char name[16];
    sprintf(name, "opt760%d.def", kind);
    return name;
}

// +--------------------------------------+
// |        Achievements of hero          |
// |  [1]   [2]   [3]   [4]   [5]         |   the pictures, highest rank first,
// |  [6]   [7]   [8]   [9]   [10]        |   each with its rank below
// |  [11]  [12]  [13]  [14]  [15]        |
// |  text of the picture under     [ OK ]|
// |  the mouse                           |
// +--------------------------------------+
class MeritWindow : public WindowDriver {
    enum { Okay = 1, Words = 2, Heading = 4, Advice = 5, Pictures = 10, Ranks = 30 };
    const AchievementResult* m_cards;
    int m_player;
    int m_order[MeritCount];
    bool m_goals;

    const char* words(int place) const
    {
        const AchievementResult& card = m_cards[m_order[place]];
        return m_goals ? card.goal : card.message;
    }

public:
    MeritWindow(const hero* who, const AchievementResult* cards)
        : m_cards(cards), m_player(who->playerOwner), m_goals(false)
    {
        int n = 0;
        for (int rank = 9; rank >= 0; --rank)
            for (int i = 0; i < MeritCount; ++i)
                if (cards[i].rank == rank)
                    m_order[n++] = i;
    }

    virtual void answer(const Window& e, WindowResult& r)
    {
        int i;
        if (e.action == WindowActionOpen) {
            setOwner(r, m_player);
            setHint(r, Okay, m_cards[0].close);
            setText(r, Advice, m_cards[0].hint);
            setText(r, Heading, m_cards[0].title);
            for (i = 0; i < MeritCount; ++i) {
                const int rank = m_cards[m_order[i]].rank;
                if (rank) {
                    setSprite(r, Pictures + i, meritSprite(m_order[i]).c_str(), 0);
                    setFrame(r, Ranks + i, rank);
                }
                setHint(r, Pictures + i, words(i));
            }
        } else if (e.action == WindowActionRelease) {
            if (e.item == Okay) {
                r.close = WindowCloseAccept;
            } else if (e.item >= Pictures && e.item < Pictures + MeritCount) {
                m_goals = !m_goals;
                for (i = 0; i < MeritCount; ++i)
                    setHint(r, Pictures + i, words(i));
                setText(r, Words, words(e.item - Pictures));
            }
        }
    }
};

class AwardWindow : public WindowDriver {
    enum { Okay = 1, Heading = 4, Portrait = 5, Words = 7, Picture = 8, Rank = 9 };
    const hero* m_who;
    int m_kind;
    const AchievementResult& m_card;

public:
    AwardWindow(const hero* who, int kind, const AchievementResult& card)
        : m_who(who), m_kind(kind), m_card(card) {}

    virtual void answer(const Window& e, WindowResult& r)
    {
        if (e.action == WindowActionOpen) {
            setOwner(r, giCurPlayer);
            setText(r, Words, m_card.message);
            setText(r, Heading, m_card.title);
            setHint(r, Okay, m_card.close);
            change(r, WindowChangePicture, Portrait, 0, akHeroTraits[m_who->portrait].m_large_portrait_name);
            setSprite(r, Picture, meritSprite(m_kind).c_str(), 0);
            setFrame(r, Rank, m_card.rank);
        } else if (e.action == WindowActionRelease && e.item == Okay) {
            r.close = WindowCloseAccept;
        }
    }
};

void showMerits(const hero* who, const AchievementResult* cards)
{
    MeritWindow driver(who, cards);
    WindowState state;
    showWindow(WindowKindMerits, state, &driver);
}

void showAward(const hero* who, int kind, const AchievementResult& card)
{
    if (gbGoSolo)
        return;
    AwardWindow driver(who, kind, card);
    WindowState state;
    showWindow(WindowKindAward, state, &driver);
}

// ---------------------------------------------------------------- the panel

namespace {
struct Notice {
    std::string text;
    NoticePicture pictures[2];
};
Notice s_notice;

//  0                          176
//  +---------------------------+  0
//  |           text            | 10
//  |   +------+     +------+   |
//  |   | left |     | right|   | 28 below the text, or in the middle
//  |   +------+     +------+   |
//  |   caption      caption    |
//  +---------------------------+ 166
class NoticePanel : public type_bottom_view_window {
    enum { Edge = 10, Gap = 28, Foot = 4, Tall = 70 };

    static bool isPortrait(const NoticePicture& picture)
    {
        return ResourceManager::PointToBitmapResource(picture.name.c_str()) != NULL;
    }

public:
    NoticePanel(heroWindow* parent, const Notice& notice) : type_bottom_view_window(parent)
    {
        Widgets.push_back(new bitmapBorder(0, 0, Width, Height, BOTTOM_VIEW_BACKGROUND_ID, "AdStatOt.pcx",
                                           widget::BITMAP_BORDER));
        const int lines = smallFont->LineLength(notice.text.c_str(), Width - 2 * Edge);
        const int textHeight = min(lines * smallFont->fs.height, Height - 2 * Edge);
        const int top = textHeight + Gap;
        const int left[2] = { 0, Width / 2 + 2 };
        const int right[2] = { 92, Width - 2 };
        int x[2];
        int y[2];
        type_dialog_icon icons[2];
        int bottom = 0;
        int i;
        for (i = 0; i < 2; ++i) {
            type_dialog_icon& icon = icons[i];
            const NoticePicture& picture = notice.pictures[i];
            icon.set(GOLD, 0);
            icon.m_text = picture.caption;
            if (isPortrait(picture)) {
                icon.m_spriteWidth = HERO_PORTRAIT_WIDTH;
                icon.m_spriteHeight = HERO_PORTRAIT_HEIGHT;
            } else {
                CSprite* sprite = ResourceManager::GetSprite(picture.name.c_str());
                icon.m_spriteWidth = sprite->GetWidth() + 2;
                icon.m_spriteHeight = sprite->GetHeight() + 2;
                ResourceManager::Dispose(sprite);
            }
            icon.fitText();
            x[i] = left[i] + (right[i] - left[i] - icon.m_spriteWidth) / 2;
            y[i] = top;
            if (icon.m_spriteHeight < Tall)
                y[i] += (Height - Foot - top - icon.m_spriteHeight) / 2;
            bottom = max(bottom, y[i] + icon.m_spriteHeight);
        }
        Widgets.push_back(new textWidget(Edge, Edge, Width - 2 * Edge, textHeight, notice.text.c_str(),
                                         "smalfont.fnt", font::WHITE, BOTTOM_VIEW_TEXT_ID, 5, 0, 8));
        for (i = 0; i < 2; ++i) {
            const NoticePicture& picture = notice.pictures[i];
            const type_dialog_icon& icon = icons[i];
            const int id = BOTTOM_VIEW_RESOURCE_ICON_ID + i;
            if (isPortrait(picture))
                Widgets.push_back(new bitmapBorder(x[i], y[i], icon.m_spriteWidth, icon.m_spriteHeight, id,
                                                   picture.name.c_str(), widget::BITMAP_BORDER));
            else
                Widgets.push_back(new iconWidget(x[i], y[i], icon.m_spriteWidth, icon.m_spriteHeight, id,
                                                 picture.name.c_str(), picture.frame));
            if (!icon.m_textHeight)
                continue;
            const int w = max(icon.m_spriteWidth, icon.m_textWidth);
            Widgets.push_back(new textWidget(x[i] - (w - icon.m_spriteWidth) / 2, bottom - 2, w, icon.m_textHeight,
                                             icon.m_text.c_str(), "smalfont.fnt", font::PRIMARY, id + 2, 5, 0, 8));
        }
        for (TWidgetVector::iterator it = Widgets.begin(); it != Widgets.end(); ++it)
            AddWidget(*it, APPEND_PRIORITY);
    }
};
}

void showNotice(const char* text, const NoticePicture& left, const NoticePicture& right, int time)
{
    s_notice.text = text;
    s_notice.pictures[0] = left;
    s_notice.pictures[1] = right;
    gpAdvManager->showNotice(text, time);
}

type_bottom_view_window* noticePanel(heroWindow* parent, const std::string& text)
{
    return handles(onAchievement) && !text.empty() && text == s_notice.text ? new NoticePanel(parent, s_notice) : NULL;
}

} // namespace Era
