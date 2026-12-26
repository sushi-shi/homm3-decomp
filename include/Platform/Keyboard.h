#ifndef HOMM3_PLATFORM_KEYBOARD_H
#define HOMM3_PLATFORM_KEYBOARD_H

#include "fixed_ints.h"
#include "PlatformTypes.h"
#include "Platform/Window.h"

// The character a key types in the player's own keyboard layout. A key
// message can carry it, in Unicode, above the virtual key of its wParam:
//
//     wParam   cccccccc cccccccc cccccccc vvvvvvvv
//              character, 0 for none      virtual key
//
// Windows' own messages carry none, and there the game reads its scan code
// tables, as Complete did.
namespace platform {

inline u32 typedCharacter(MessageWord wParam)
{
    return static_cast<u32>(wParam) >> 8;
}

// Writes the character in a Windows code page and returns the count of
// its bytes, 0 when there is no character or the page does not have it.
// This is the one place where typed text leaves Unicode: 1250, 1251 and
// 1252 take one byte, and a double-byte page belongs here too.
const i32 kCharacterBytes = 2;
i32 PLATFORM_CALL encodeCharacter(u32 character, i32 codePage, char bytes[kCharacterBytes]);

// The characters of a double-byte page come with its language pack: the
// game names the function that gives a character's code, lead byte * 256 +
// trail byte or 0, for the page that is selected. NULL for none.
typedef i32 (PLATFORM_CALL* DoubleByteEncoder)(u32 character);
void PLATFORM_CALL useDoubleBytePage(i32 codePage, DoubleByteEncoder encoder);

}

#endif
