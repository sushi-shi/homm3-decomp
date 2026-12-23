#ifndef HOMM3_STRIP_H
#define HOMM3_STRIP_H

#include "va.h"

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
//   strip       portrait  owner select   icons    numbers   selectors
//   top            122        123       101..107  108..114  115..121
//   bottom         124        125       126..132  133..139  140..146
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

// Evidence: The constructor at 0x5a9d20 stores the identified fields.
// The four town allocations request 0x78 bytes. The two gaps are unknown.
class strip {
public:
    char m_pad00[0x1c];  // +0x00 unused, probably Heroes II's window pointer and unused bytes
    int m_x;              // +0x1c ctor inX
    int m_y;              // +0x20 ctor inY
    int m_pos;            // +0x24 ctor inPos - widget-id family selector
    long m_owner;         // +0x28 ctor new_owner (dead in the retail bodies)
    int m_current; // +0x2c selected slot, -1 for owner, -2 for none
    char m_pad30[0x34];  // +0x30 untouched by the five retail bodies
    int m_icons;          // +0x64 ctor newIcons (icon-set id; 161 = owner crest)
    heroWindow* m_win;    // +0x68 ctor inWin
    armyGroup* m_group;   // +0x6c ctor groupToDraw (0 = empty strip)
    int m_iconFrame;      // +0x70 ctor newIconFrame (-1 = no owner picture)
    hero* m_thisHero;

    strip(int inX, int inY, int inPos, int newIcons, int newIconFrame,
          long new_owner, hero* new_hero, armyGroup* groupToDraw, int firstId,
          bool update, heroWindow* inWin);
    // Evidence: UnloadTown and SwapHeroes call the empty destructor
    // at 0x5bc690 before freeing a strip.
    ~strip();
    void Draw(TCreatureType divide_creature);
    void DrawIcons(bool update, TCreatureType divide_creature);

protected:
    void DrawNumber(int i);
    void DrawOwner(int frame);
    void DrawMonster(int i, int frame);
    void DrawSelector(int i);
};
SIZE(strip, 0x78);

#endif  /* HOMM3_STRIP_H */
