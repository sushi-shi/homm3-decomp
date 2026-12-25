#ifndef HOMM3_PLATFORM_SCREENKEYBOARD_H
#define HOMM3_PLATFORM_SCREENKEYBOARD_H

#include <string>

#include "fixed_ints.h"

// A console has no keyboard on the desk but one on its screen, in which the
// player edits a whole text at once. It opens when a text field is clicked,
// and when the field that has the focus gets a key that types
// kEditWholeText, a character of the private use area.
// Only the builds with HOMM3_CONSOLE_INPUT have it, in C++17.
namespace platform {

const u32 kEditWholeText = 0xe000;
// Typed with Delete, it is meant for the chosen saved game and not for the
// text of the field that has the focus.
const u32 kDeleteFile = 0xe001;
// Typed with an Escape of a gamepad's button, which only closes and cancels.
const u32 kBackButton = 0xe002;
// Gives the player text to edit, in Unicode and at most longest characters.
// False when the player leaves it as it was or the host has no such keyboard.
bool editText(std::u32string& text, i32 longest);

// The character of one byte in a one-byte page, 0 when there is none.
u32 decodeCharacter(u8 byte, i32 codePage);

}

#endif
