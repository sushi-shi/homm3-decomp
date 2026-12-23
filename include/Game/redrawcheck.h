#ifndef HOMM3_REDRAWCHECK_H
#define HOMM3_REDRAWCHECK_H

// A checker of partial redraws for the POSIX build (docs/porting.md,
// Drawing). HOMM3_REDRAW_CHECK names a folder for its reports; without
// it nothing is checked. The Win32 programs compile none of it.
//
//     game state ----> partial redraw ----> the player's screen
//          |                                        |
//          +---> complete redraw in memory ---> must be equal

#ifdef _WIN32

#define HOMM3_CHECK_COMBAT_SCREEN(where)
#define HOMM3_CHECK_COMBAT_FLIGHT(where, flier, x, y)
#define HOMM3_DRAWING_REFERENCE false

#else

class army;

namespace redraw_check {

// The battlefield, with a stack in flight on top if there is one.
void combatScreen(const char* where, army* flier = 0, int x = 0, int y = 0);

// A reference picture is being drawn: it must not poll the sound.
bool drawingReference();

}

#define HOMM3_CHECK_COMBAT_SCREEN(where) redraw_check::combatScreen(where)
#define HOMM3_CHECK_COMBAT_FLIGHT(where, flier, x, y) \
    redraw_check::combatScreen(where, flier, x, y)

#define HOMM3_DRAWING_REFERENCE redraw_check::drawingReference()

#endif

#endif
