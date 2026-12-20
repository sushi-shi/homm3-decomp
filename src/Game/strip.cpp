// Each army strip has an owner followed by seven troop slots.
//
//      m_current      -1       0    1    2    3    4    5    6
//                    owner    [ ]  [ ]  [ ]  [ ]  [ ]  [ ]  [ ]
//      DrawSelector    0       1    2    3    4    5    6    7
//
// A selection of -2 hides every selector.

#include "va.h"

#include <stdio.h>

#include "strip.h"

#include "hero.h"
#include "kb.h"
#include "message.h"
#include "terrain.h"
#include "widget.h"
#include "window.h"
#include "winmgr.h"

strip::strip(int inX, int inY, int inPos, int newIcons, int newIconFrame,
             long new_owner, hero* new_hero, armyGroup* groupToDraw,
             int firstId, bool update, heroWindow* inWin)
{
    m_current = -2;
    m_x = inX;
    m_y = inY;
    m_owner = new_owner;
    m_thisHero = new_hero;
    m_pos = inPos;
    m_icons = newIcons;
    m_iconFrame = newIconFrame;
    m_group = groupToDraw;
    m_win = inWin;
    DrawIcons(update, eCreatureNone);
}

strip::~strip()
{
}

void strip::Draw(TCreatureType divide_creature)
{
    DrawIcons(true, divide_creature);
    gpWindowManager->UpdateScreen(m_x, m_y, 494, 64);
}

// Splitting an army highlights other stacks of the same creature and
// empty destinations. Otherwise highlight the current selection.
void strip::DrawIcons(bool update, TCreatureType divide_creature)
{
    int i;
    message msg;
    msg.id = MESSAGE_WIDGET;

    DrawOwner(m_iconFrame);
    for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; i++) {
        if (m_group == NULL) {
            DrawMonster(i, 0);
        } else {
            TCreatureType type = m_group->armies[i];
            if (type != eCreatureNone && m_group->numTroops[i] > 0) {
                DrawMonster(i, type + 2);
                sprintf(gText, "%d", m_group->numTroops[i]);
                DrawNumber(i);
                if (divide_creature == type && i != m_current)
                    DrawSelector(i + 1);
            } else {
                DrawMonster(i, 0);
                if (divide_creature != eCreatureNone)
                    DrawSelector(i + 1);
            }
        }
    }
    if (divide_creature == eCreatureNone && m_current > -2)
        DrawSelector(m_current + 1);
    if (update)
        m_win->DrawWindow(false, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
}

void strip::DrawNumber(int i)
{
    message msg;
    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_SET_TEXT;
    msg.codeY = m_pos == 0 ? i + STRIP_TOP_NUMBER_ID
                             : i + STRIP_BOTTOM_NUMBER_ID;
    msg.extra = reinterpret_cast<int>(gText);
    m_win->BroadcastMessage(msg);
    msg.codeX = widget::WIDGET_SET_STATUS;
    msg.extra = widget::WIDGET_DRAWN;
    m_win->BroadcastMessage(msg);
}

void strip::DrawOwner(int frame)
{
    message msg;
    msg.id = MESSAGE_WIDGET;
    if (m_pos == 0) {
        if (m_iconFrame == -1) {
            msg.codeX = widget::WIDGET_CLEAR_STATUS;
            msg.extra = widget::WIDGET_DRAWN;
            msg.codeY = STRIP_TOP_OWNER_CREST_ID;
            m_win->BroadcastMessage(msg);
            msg.codeY = STRIP_TOP_PORTRAIT_ID;
            m_win->BroadcastMessage(msg);
        } else if (m_icons == STRIP_OWNER_CREST_SET) {
            msg.codeY = STRIP_TOP_OWNER_CREST_ID;
            msg.codeX = widget::WIDGET_SET_ICON_FRAME;
            msg.extra = frame;
            m_win->BroadcastMessage(msg);
            msg.codeX = widget::WIDGET_SET_STATUS;
            msg.extra = widget::WIDGET_DRAWN;
            m_win->BroadcastMessage(msg);
            msg.codeY = STRIP_TOP_PORTRAIT_ID;
            msg.codeX = widget::WIDGET_CLEAR_STATUS;
            msg.extra = widget::WIDGET_DRAWN;
            m_win->BroadcastMessage(msg);
        } else {
            msg.codeY = STRIP_TOP_PORTRAIT_ID;
            msg.codeX = widget::WIDGET_SET_IMAGE;
            msg.extra = reinterpret_cast<int>(akHeroTraits[frame].m_large_portrait_name);
            m_win->BroadcastMessage(msg);
            msg.codeX = widget::WIDGET_SET_STATUS;
            msg.extra = widget::WIDGET_DRAWN;
            m_win->BroadcastMessage(msg);
            msg.codeY = STRIP_TOP_OWNER_CREST_ID;
            msg.codeX = widget::WIDGET_CLEAR_STATUS;
            msg.extra = widget::WIDGET_DRAWN;
            m_win->BroadcastMessage(msg);
        }
        msg.codeY = STRIP_TOP_OWNER_SELECTOR_ID;
        msg.codeX = widget::WIDGET_CLEAR_STATUS;
        msg.extra = widget::WIDGET_DRAWN;
        m_win->BroadcastMessage(msg);
        return;
    }
    msg.codeY = STRIP_BOTTOM_PORTRAIT_ID;
    if (m_iconFrame == -1) {
        msg.codeX = widget::WIDGET_CLEAR_STATUS;
        msg.extra = widget::WIDGET_DRAWN;
        m_win->BroadcastMessage(msg);
    } else {
        msg.codeX = widget::WIDGET_SET_IMAGE;
        msg.extra = reinterpret_cast<int>(akHeroTraits[frame].m_large_portrait_name);
        m_win->BroadcastMessage(msg);
        msg.codeX = widget::WIDGET_SET_STATUS;
        msg.extra = widget::WIDGET_DRAWN;
        m_win->BroadcastMessage(msg);
    }
    msg.codeY = STRIP_BOTTOM_OWNER_SELECTOR_ID;
    msg.codeX = widget::WIDGET_CLEAR_STATUS;
    msg.extra = widget::WIDGET_DRAWN;
    m_win->BroadcastMessage(msg);
}

void strip::DrawMonster(int i, int frame)
{
    message msg;
    msg.id = MESSAGE_WIDGET;
    msg.codeY = m_pos == 0 ? i + STRIP_TOP_ICON_ID
                             : i + STRIP_BOTTOM_ICON_ID;
    if (frame == 0) {
        msg.codeX = widget::WIDGET_CLEAR_STATUS;
        msg.extra = widget::WIDGET_DRAWN;
        m_win->BroadcastMessage(msg);
        msg.codeY = m_pos == 0 ? i + STRIP_TOP_NUMBER_ID
                                 : i + STRIP_BOTTOM_NUMBER_ID;
        m_win->BroadcastMessage(msg);
    } else {
        msg.codeX = widget::WIDGET_SET_ICON_FRAME;
        msg.extra = frame;
        m_win->BroadcastMessage(msg);
        msg.codeX = widget::WIDGET_SET_STATUS;
        msg.extra = widget::WIDGET_DRAWN;
        m_win->BroadcastMessage(msg);
    }
    msg.codeY = m_pos == 0 ? i + STRIP_TOP_SELECTOR_ID
                             : i + STRIP_BOTTOM_SELECTOR_ID;
    msg.codeX = widget::WIDGET_CLEAR_STATUS;
    msg.extra = widget::WIDGET_DRAWN;
    m_win->BroadcastMessage(msg);
}

void strip::DrawSelector(int i)
{
    message msg;
    msg.id = MESSAGE_WIDGET;
    if (m_pos == 0) {
        if (i == 0)
            msg.codeY = STRIP_TOP_OWNER_SELECTOR_ID;
        else
            msg.codeY = i + (STRIP_TOP_SELECTOR_ID - 1);
    } else {
        if (i == 0)
            msg.codeY = STRIP_BOTTOM_OWNER_SELECTOR_ID;
        else
            msg.codeY = i + (STRIP_BOTTOM_SELECTOR_ID - 1);
    }
    msg.codeX = widget::WIDGET_SET_STATUS;
    msg.extra = widget::WIDGET_DRAWN;
    m_win->BroadcastMessage(msg);
}
