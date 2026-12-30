#ifndef HOMM3_HDHEROPICKER_H
#define HOMM3_HDHEROPICKER_H

#include "fixed_ints.h"

class hero;
class TSingleSelectionWindow;

// The HD edition's popups of Advanced Options in the new game window.

// The card of a hero as a random map starts with it, on HD's picture
// (HStInf.bmp): skills, biography, specialty, army, war machine and spell
// book. It stays while the right button is held.
void ShowStartingHeroCard(const hero& startingHero);

// The town and hero picker of a seat, its top left corner at a screen
// point. The towns offered are a mask of TTownType, none for no panel of
// towns; with heroes the
// chosen town's heroes stand beside them. Each choice is taken at once
// (TSingleSelectionWindow::TakeTown, TakeHero).
void PickTownAndHero(TSingleSelectionWindow& window, i32 pos, u16 towns,
                     bool heroes, i32 screenX, i32 screenY);

#endif
