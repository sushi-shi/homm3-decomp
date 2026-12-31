// HOMM3_INPUT_REPLAY: a script of timed input for runs without a person.
// C++17, platform only; parsing is separate from SDL so it can be tested.
//
//     # comment                     blank lines and comments are skipped
//     0 move 320 240                 times are milliseconds of the game's
//     +40 left-down 320 240          clock from the start; "+n" is n after
//     +40 left-up 320 240            the line before
//     +500 click 100 200             left-down then left-up
//     +100 right-down 50 60          right-up, middle-down and middle-up
//                                    likewise
//     +100 wheel 100 200 -1          a notch towards the player
//     +100 key-down Return           SDL key names; quote names with spaces
//     +10 key-up Return
//     +100 key-down A U+0444         and the character it typed in the
//                                    player's layout, or on the keypad with
//                                    Num Lock on
//     +100 key Escape                key-down then key-up
//     +100 text U+4F60               a character of an input method
//     +1000 shot main-menu           HOMM3_SCREENSHOT + name + ".bmp"
//     +10 close                      asks the window to close
//     +10 exit 0                     ends the program with that status
//     +10 focus-lost                 the window lost the keyboard focus
//     +10 focus-gained               and got it back
//     +10 minimize                   the window was minimized
//     +10 restore                    and restored
//     +0 advance 25                  the clock moves on by itself: the time
//                                    a recorded game spent computing
//     0 date 1766400000              the time of day when the clock
//                                    starts, in seconds since 1970
//
// Coordinates are those of the game's screen, 800x600 unless the HD
// settings or the wide panels of the mods say otherwise. A key has its SDL
// name, so the numbers of Platform/Input.h are in no file. Times may not
// decrease; lines with the same time keep their order. A recording
// (HOMM3_INPUT_RECORD) writes the same format with absolute times.
#ifndef HOMM3_PLATFORM_INPUTREPLAY_H
#define HOMM3_PLATFORM_INPUTREPLAY_H

#include <cstdint>
#include <string>
#include <vector>

#include "fixed_ints.h"

namespace platform {

struct ReplayAction {
    enum class Kind {
        Move,
        LeftDown,
        LeftUp,
        RightDown,
        RightUp,
        MiddleDown,
        MiddleUp,
        Wheel,
        KeyDown,
        KeyUp,
        Text,
        Shot,
        Close,
        Exit,
        FocusLost,
        FocusGained,
        Minimize,
        Restore,
        Date,
        Advance,
    };
    std::uint32_t time = 0;
    Kind kind = Kind::Move;
    i32 x = 0;
    i32 y = 0;
    // The turns of a wheel (Platform/Input.h).
    i32 notches = 0;
    // The key name or the screenshot name.
    std::string name;
    // The character a key-down types or a text brings, in Unicode; 0 leaves
    // a key's to the game.
    std::uint32_t typed = 0;
    i32 status = 0;
    // The seconds of a date or the milliseconds of an advance.
    i64 seconds = 0;
    i32 line = 0;
};

// Parses a script. On failure returns false and describes the first bad
// line in error; actions is then unspecified.
bool parseReplay(const std::string& text, std::vector<ReplayAction>& actions,
                 std::string& error);

// One line of a script for the action, with its absolute time and no
// newline; parseReplay reads it back as the same action.
std::string formatAction(const ReplayAction& action);

}

#endif
