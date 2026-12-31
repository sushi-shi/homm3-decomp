#ifndef HOMM3_BACKPACKWINDOW_H
#define HOMM3_BACKPACKWINDOW_H

#include "fixed_ints.h"
#include "artifact.h"

class hero;

// The HD edition's backpack window: all 64 places of a hero's backpack
// in an 8 x 8 grid, 405 x 459 pixels with its top-left corner at x, y
// on the screen. The pointer over an item names it in the status line.
// A left click on a place closes the window and returns the place
// (0..63), in the owner's turn or with anyTurn; a right click on an item
// shows it, or assembles or takes apart a combination there
// (BackpackRightClick), and then returns BACKPACK_WINDOW_CHANGED so that
// the caller shows the new backpack. Any other click or Esc returns
// BACKPACK_WINDOW_CLOSED. The caller acts on the place.
enum EBackpackWindowResult {
    BACKPACK_WINDOW_CLOSED = -1,
    BACKPACK_WINDOW_CHANGED = -2
};

enum {
    BACKPACK_WINDOW_WIDTH = 405,
    BACKPACK_WINDOW_HEIGHT = 459
};

i32 ShowBackpackWindow(i32 x, i32 y, hero& owner, bool dropShadow, bool anyTurn);

// The frame round the artifact picker's cells.
enum { ARTIFACT_PICKER_MARGIN = 18 };

// The HD edition's artifact picker for a doll slot (a Shift or middle
// click on it): the backpack items that fit the slot, the most valuable
// first and the spell scrolls, highest level first, on rows of their
// own, in a box placed at x, y and kept on the screen. Choosing one puts
// it in the slot and the slot's artifact in its place in the backpack;
// no combination is offered. A right click describes an item; any other
// click closes. Returns whether the hero changed. With no item that
// fits, only the click sound plays.
bool PickArtifactForSlot(i32 x, i32 y, hero& owner, TArtifactSlot slot);

// A right click on a backpack item (HD edition): a component whose
// other parts are all in the backpack offers to assemble the
// combination there, a combination offers to come apart into free
// places, anything else is shown as the game shows it. Returns whether
// the backpack changed. The hero's own screen and a meeting of heroes
// describe and assemble some items differently under the rules.
bool BackpackRightClick(hero& owner, i32 index, bool ownScreen);

#endif
