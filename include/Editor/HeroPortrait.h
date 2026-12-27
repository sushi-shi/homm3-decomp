// The large portraits of the heroes, for the general pages.
#ifndef HOMM3_EDITOR_HEROPORTRAIT_H
#define HOMM3_EDITOR_HEROPORTRAIT_H

#include "fixed_ints.h"
#include "Dialogs/Control.h"

// A portrait by its number, 0..kNumHeroPortraits - 1, from the game's
// archives.
dialogs::Image heroPortrait(i32 portrait);

// Makes a portrait's control as large as the arrows beside it leave room for:
//
//     template                    after
//     +---+     +-+               +---------+-+
//     |   |     |^|               |         |^|
//     +---+     | |               |         | |
//               | |               |         | |
//               |v|               |         |v|
//               +-+               +---------+-+
//     portrait  spin              portrait   spin
void widenPortrait(dialogs::Picture& portrait, const dialogs::Spin& spin);

#endif
