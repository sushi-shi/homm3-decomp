#ifndef HOMM3_REDRAWCHECK_H
#define HOMM3_REDRAWCHECK_H

#include "fixed_ints.h"

// A checker of partial redraws (docs/porting.md, Drawing), in builds that
// set HOMM3_REDRAW_CHECKS. At run time HOMM3_REDRAW_CHECK names a folder
// for its reports; without it nothing is checked.
//
//     game state ----> partial redraw ----> the player's screen
//          |                                        |
//          +---> complete redraw in memory ---> must be equal
//
// The battlefield is checked after each frame. Every other screen is
// checked when the game has shown something and waits for input:
//   - the player's screen holds what the game drew in its buffer;
//   - a window drawn again over its saved background, or over itself,
//     changes nothing, so nothing see-through was drawn twice and no
//     other drawing was left in it;
//   - the adventure map and the town draw every pixel of theirs;
//   - the world view, which moves its last picture when it is scrolled.
// positions.txt lists where the two maps stood, in their pixels.
// See-through drawing is watched all the time (drawprobe.h).
// HOMM3_REDRAW_COMBATS=1-40 plays those battles of redrawcombats.cpp.

#if HOMM3_REDRAW_CHECKS

class army;

namespace redraw_check {

// The battlefield, with a stack in flight on top if there is one.
void combatScreen(const char* where, army* flier = 0, i32 x = 0, i32 y = 0);
// The player's screen, or the battlefield on it, holds all that was drawn.
void buffer(const char* where, bool battlefield);
// Something was copied to the player's screen.
void shown();
// The game waits for input.
void idle();
// The adventure map is about to be drawn.
void mapDrawn();

// Battles made for the checks (redrawcombats.cpp).
bool combatsWanted();
void playCombats();
void chooseSpell();

}

#define HOMM3_CHECK_COMBAT_SCREEN(where) redraw_check::combatScreen(where)
#define HOMM3_CHECK_COMBAT_FLIGHT(where, flier, x, y) \
    redraw_check::combatScreen(where, flier, x, y)
#define HOMM3_CHECK_BUFFER(where) redraw_check::buffer(where, false)
#define HOMM3_CHECK_COMBAT_BUFFER(where) redraw_check::buffer(where, true)
#define HOMM3_CHECK_SHOWN() redraw_check::shown()
#define HOMM3_CHECK_IDLE() redraw_check::idle()
#define HOMM3_CHECK_MAP_DRAWN() redraw_check::mapDrawn()

#else

#define HOMM3_CHECK_COMBAT_SCREEN(where)
#define HOMM3_CHECK_COMBAT_FLIGHT(where, flier, x, y)
#define HOMM3_CHECK_BUFFER(where)
#define HOMM3_CHECK_COMBAT_BUFFER(where)
#define HOMM3_CHECK_SHOWN()
#define HOMM3_CHECK_IDLE()
#define HOMM3_CHECK_MAP_DRAWN()

#endif

#endif
