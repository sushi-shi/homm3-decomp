#ifndef HOMM3_STRIP_H
#define HOMM3_STRIP_H

#include "fixed_ints.h"
#include "armygrp.h"

class hero;
class heroWindow;

// Without a hero, DrawOwner uses the player's crest frame.
enum EStripIconSet {
    STRIP_OWNER_CREST_SET = 0xa1
};

// A strip controls seven sets of widgets in an existing hero window.
// Add the slot number (0..6) to each base ID.
//
// The top strip also has a crest widget (100).
enum EStripWidgetIds {
    STRIP_TOP_OWNER_CREST_ID = 100,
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

// strip::m_pos: the garrison's strip stands above the visiting hero's.
enum EStripPosition {
    STRIP_TOP = 0,
    STRIP_BOTTOM = 1
};

// The owner's picture and the seven troop slots.
enum EStripLayout {
    STRIP_WIDTH = 494,
    STRIP_HEIGHT = 64
};

// strip::m_current, and the slots the town manager remembers, when nothing
// is selected. NO_ARMY_SLOT stands for the owner's picture.
#define NO_STRIP_SELECTION (-2)
// strip::m_iconFrame of a strip without an owner.
#define NO_OWNER_PICTURE (-1)

class strip {
public:
    char m_pad00[0x1c];  // unused, probably Heroes II's window pointer and unused bytes
    i32 m_x;              // ctor inX
    i32 m_y;              // ctor inY
    i32 m_pos;            // ctor inPos - widget-id family selector
    i32 m_owner;
    i32 m_current; // selected slot, -1 for owner, -2 for none
    char m_pad30[0x34];
    i32 m_icons;          // ctor newIcons (icon-set id; 161 = owner crest)
    heroWindow* m_win;    // ctor inWin
    armyGroup* m_group;   // ctor groupToDraw (0 = empty strip)
    i32 m_iconFrame;      // ctor newIconFrame (-1 = no owner picture)
    hero* m_thisHero;

    strip(i32 inX, i32 inY, i32 inPos, i32 newIcons, i32 newIconFrame,
          i32 new_owner, hero* new_hero, armyGroup* groupToDraw, i32 firstId,
          bool update, heroWindow* inWin);
    ~strip();
    void Draw(TCreatureType divide_creature);
    void DrawIcons(bool update, TCreatureType divide_creature);

protected:
    void DrawNumber(i32 i);
    void DrawOwner(i32 frame);
    void DrawMonster(i32 i, i32 frame);
    void DrawSelector(i32 i);
};

#endif
