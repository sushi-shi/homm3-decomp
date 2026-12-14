// 5 retail functions in link order (of 8 DC procs).

// DrawNumber (DC :124) and DrawSelector (DC :253) survive as ordinary
// helpers on Mac; Windows expands them inside DrawIcons 0x5a9db0
// (the SET_TEXT pair and three selector expansions at message slots
// -0x48/-0x68/-0x68). Keep their source bodies and calls below.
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

VA(0x005a9d20, 0x57)
DC_ADDRESS(0x158880, 0x62)
MAC_ADDRESS(0x19af44, 0x6c)
OD_ADDRESS(0x6aa090, 0x81)
DC_LOC(53, 13)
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

DC_ADDRESS(0x1588e4, 0x4)
MAC_ADDRESS(0x19afb0, 0x40)
DC_LOC(70, 2)  // DC stub
strip::~strip()
{
}

VA(0x005a9d80, 0x30)
DC_ADDRESS(0x1588e8, 0x28)
MAC_ADDRESS(0x19aff0, 0x50)
OD_ADDRESS(0x6aa160, 0x43)
DC_LOC(75, 4)
void strip::Draw(TCreatureType divide_creature)
{
    DrawIcons(true, divide_creature);
    gpWindowManager->UpdateScreen(m_x, m_y, 494, 64);
}

// DC lines 83-84 construct an unused message before DrawOwner and only
// write its id, separately from DrawNumber's live message; VC6 drops the
// dead local.
VA(0x005a9db0, 0x2A2)
DC_ADDRESS(0x158910, 0xf0)
MAC_ADDRESS(0x19b040, 0x15c)
OD_ADDRESS(0x6aa1c0, 0x166)
DC_LOC(81, 41)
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

// DC125 constructs message, 126 sets its id; inlined in DrawIcons.
DC_ADDRESS(0x158a00, 0x80)
MAC_ADDRESS(0x19b19c, 0xa8)
DC_LOC(124, 13)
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

VA(0x005aa060, 0x1CE)
DC_ADDRESS(0x158a80, 0x180)
MAC_ADDRESS(0x19b244, 0x24c)  // linkorder + body: akHeroTraits[frame] portrait via WIDGET_SET_IMAGE, owner widgets 100/122/123 (pos==0) and 124/125;
OD_ADDRESS(0x6aa430, 0x21d)
DC_LOC(139, 80)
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
        // SET_IMAGE is written before the portrait loads, with both
        // broadcasts.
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

VA(0x005aa230, 0xEE)
DC_ADDRESS(0x158c00, 0xba)
MAC_ADDRESS(0x19b490, 0x13c)
OD_ADDRESS(0x6aa6e0, 0x11d)
DC_LOC(221, 30)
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

// Ordinary helper inlined at all three DrawIcons call sites. DC254
// constructs message and 255 sets its id. i counts 1..7 for army slots and
// zero for the owner's selector widget.
DC_ADDRESS(0x158cbc, 0x78)
MAC_ADDRESS(0x19b5cc, 0xac)
DC_LOC(253, 23)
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
