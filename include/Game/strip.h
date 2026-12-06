#ifndef HOMM3_STRIP_H
#define HOMM3_STRIP_H

#include "armygrp.h"

class hero;
class heroWindow;

// Name is a bootstrap invention - homm2's ctor slot was a
// portraitIconId.
enum EStripIconSet {
    STRIP_PORTRAIT_FRAME_SET = 0xa1
};

// The seven-slot troop strip: a widget-id remote control over an
// already-built heroWindow (all drawing goes through WIDGET_* messages
// to inWin; nothing touches a bitmap directly). `pos` selects one of
// two widget-id families on the same window:
//   pos == 0: owner frame 100, portrait 122, owner selector 123,
//             icons 101+i, numbers 108+i, selectors 115+i
//   pos != 0: portrait 124, owner selector 125,
//             icons 126+i, numbers 133+i, selectors 140+i
enum EStripWidgetIds {
    STRIP_TOP_OWNER_FRAME_ID = 100,
    STRIP_TOP_ICON_ID = 101,
    STRIP_TOP_NUMBER_ID = 108,
    STRIP_TOP_SELECTOR_ID = 115,
    STRIP_TOP_PORTRAIT_ID = 122,
    STRIP_TOP_OWNER_SELECTOR_ID = 123,
    STRIP_BOTTOM_PORTRAIT_ID = 124,
    STRIP_BOTTOM_OWNER_SELECTOR_ID = 125,
    STRIP_BOTTOM_ICON_ID = 126,
    STRIP_BOTTOM_NUMBER_ID = 133,
    STRIP_BOTTOM_SELECTOR_ID = 140
};

class strip {
public:
    char m_pad00[0x1c];
    int m_x;              // ctor inX
    int m_y;              // ctor inY
    int m_pos;            // ctor inPos - widget-id family selector
    long m_owner;
    int m_current;        // ctor -2; selected slot (-1 = owner, 0..6)
    char m_pad30[0x34];
    int m_icons;          // ctor newIcons (icon-set id; 161 = frame set)
    heroWindow* m_win;    // ctor inWin
    armyGroup* m_group;   // ctor groupToDraw (0 = empty strip)
    int m_iconFrame;      // ctor newIconFrame (-1 = no owner picture)
    hero* m_thisHero;

    strip(int inX, int inY, int inPos, int newIcons, int newIconFrame,
          long new_owner, hero* new_hero, armyGroup* groupToDraw, int firstId,
          bool update, heroWindow* inWin);
    ~strip();
    void Draw(TCreatureType divide_creature);
    void DrawIcons(bool update, TCreatureType divide_creature);

protected:
    void DrawNumber(int i);
    void DrawOwner(int frame);
    void DrawMonster(int i, int frame);
    void DrawSelector(int i);
};

#endif
