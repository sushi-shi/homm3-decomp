// The keys the dialogs and the menus know, with the numbers Windows gives
// them. A letter or a digit is its character, a letter the capital:
// Key('S'). Other letters are their byte in the code page of the texts.
#ifndef HOMM3_DIALOGS_KEY_H
#define HOMM3_DIALOGS_KEY_H

#include "fixed_ints.h"

namespace dialogs {

enum class Key : i32 {
    None = 0,
    Backspace = 0x08,
    Tab = 0x09,
    Enter = 0x0D,
    Escape = 0x1B,
    Space = 0x20,
    PageUp = 0x21,
    PageDown = 0x22,
    End = 0x23,
    Home = 0x24,
    Left = 0x25,
    Up = 0x26,
    Right = 0x27,
    Down = 0x28,
    Insert = 0x2D,
    Delete = 0x2E,
    F1 = 0x70,
    F2 = 0x71,
    F3 = 0x72,
    F4 = 0x73,
    F5 = 0x74,
    F6 = 0x75,
    F7 = 0x76,
    F8 = 0x77,
    F9 = 0x78,
    F10 = 0x79,
    F11 = 0x7A,
    F12 = 0x7B,
};

inline bool isCharacter(Key key)
{
    const i32 value = static_cast<i32>(key);
    return (value >= '0' && value <= '9') || (value >= 'A' && value <= 'Z') || (value >= 0x80 && value <= 0xFF);
}

enum Modifier : u32 { kShift = 1, kControl = 2, kAlt = 4 };

struct KeyPress {
    Key key;
    u32 modifiers = 0;
};

inline bool operator==(KeyPress left, KeyPress right)
{
    return left.key == right.key && left.modifiers == right.modifiers;
}

}

#endif
