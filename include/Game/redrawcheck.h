#ifndef HOMM3_REDRAWCHECK_H
#define HOMM3_REDRAWCHECK_H

// A checker of partial redraws for the POSIX build (docs/porting.md,
// Drawing). HOMM3_REDRAW_CHECK names a folder for its reports; without
// it nothing is checked. The Win32 programs compile none of it.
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
//   - the adventure map and the town draw every pixel of theirs.
// See-through drawing is watched all the time (drawprobe.h).

#ifdef _WIN32

#define HOMM3_CHECK_COMBAT_SCREEN(where)
#define HOMM3_CHECK_COMBAT_FLIGHT(where, flier, x, y)
#define HOMM3_CHECK_SHOWN()
#define HOMM3_CHECK_IDLE()
#define HOMM3_CHECK_MAP_DRAWN()

#else

class army;

namespace redraw_check {

// The battlefield, with a stack in flight on top if there is one.
void combatScreen(const char* where, army* flier = 0, int x = 0, int y = 0);
// Something was copied to the player's screen.
void shown();
// The game waits for input.
void idle();
// The adventure map is about to be drawn.
void mapDrawn();

}

#define HOMM3_CHECK_COMBAT_SCREEN(where) redraw_check::combatScreen(where)
#define HOMM3_CHECK_COMBAT_FLIGHT(where, flier, x, y) \
    redraw_check::combatScreen(where, flier, x, y)
#define HOMM3_CHECK_SHOWN() redraw_check::shown()
#define HOMM3_CHECK_IDLE() redraw_check::idle()
#define HOMM3_CHECK_MAP_DRAWN() redraw_check::mapDrawn()

#endif

#endif
