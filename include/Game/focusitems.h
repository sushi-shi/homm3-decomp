#ifndef HOMM3_FOCUSITEMS_H
#define HOMM3_FOCUSITEMS_H

#include "fixed_ints.h"
#include "Platform/Focus.h"

class heroWindow;
class widget;

// What focus.cpp finds in a window, for a gamepad's pointer (gamepad.cpp). x
// and y are those of the screen. C++17, with HOMM3_WINDOW_FOCUS only.
namespace focusitems {

// A window is on top whose things can have the focus.
bool offered();
// The widget that gets a click there, NULL for none.
const widget* clicked(const heroWindow& window, i32 x, i32 y);
bool takesClicks(const widget* found);
// The thing there is chosen already, and the window's OK only has to confirm it.
bool isChosen(heroWindow& window, i32 x, i32 y);
// The chosen row of a list of games or scenarios, NULL for none in view.
const widget* chosenRow(heroWindow& window);
// Where an arrow points on the battlefield. One of dx and dy is 1 or -1, the
// other 0. Not taken where there is none.
platform::FocusStep stepOnField(i32 x, i32 y, i32 dx, i32 dy);
// The side to attack the creature there from. The way of dx and dy has any
// length but 0. Not taken where there is no creature.
platform::FocusStep attackFrom(i32 x, i32 y, float dx, float dy);

}

#endif
