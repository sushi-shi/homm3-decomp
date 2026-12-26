// HOMM3_INPUT_REPLAY: a script of timed input for runs without a person.
// C++17, platform only; parsing is separate from SDL so it can be tested.
//
//     # comment                     blank lines and comments are skipped
//     0 move 320 240                 times are milliseconds of the game's
//     +40 left-down 320 240          clock from the start; "+n" is n after
//     +40 left-up 320 240            the line before
//     +500 click 100 200             left-down then left-up
//     +100 right-down 50 60          right-up likewise
//     +100 key-down Return           SDL key names; quote names with spaces
//     +10 key-up Return
//     +100 key-down A U+0444         and the character it typed in the
//                                    player's layout
//     +100 key Escape                key-down then key-up
//     +100 scroll-start 300 250      a finger goes down where the game scrolls
//     +16 scroll -8 0                and moves 8 pixels to the left
//     +16 scroll-end                 and is up
//     +16 zoom 300 250 -1            two fingers around that point: one
//                                    step closer, or away below 0
//     +16 scale 300 250 -1           a button does so in the world view,
//                                    and stays in it
//     +0 gamepad leads               a gamepad is used; rests, a mouse is in
//                                    place of it; none, it is gone
//     +0 screen 1064                 the display has the shape for a screen
//                                    1064 wide, 800 to 1400. At time 0 the
//                                    game starts with it, or else with 800
//     +0 lead focus                  the cross chooses in the windows;
//                                    pointer, a stick or a mouse does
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
// Coordinates are those of the 800x600 screen. On a wider one the
// adventure map's panel is further to the right, while windows stay where
// they are. An x with an r after it goes along with the panel, so that one
// script plays on both screens:
//
//     +500 click 725r 305            725, or 857 on one of 1064
//
// Times may not decrease;
// lines with the same time keep their order. A recording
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
        KeyDown,
        KeyUp,
        ScrollStart,
        Scroll,
        ScrollEnd,
        Zoom,
        Scale,
        Gamepad,
        Lead,
        Screen,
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
    // For a scroll, the way.
    i32 x = 0;
    i32 y = 0;
    // x counts from where it is on a screen of 800 to the right edge.
    bool fromRight = false;
    // The width of a screen too.
    i32 steps = 0;
    // The key name, the screenshot name or the word of a gamepad or lead.
    std::string name;
    // The character a key-down types, in Unicode; 0 leaves it to the game.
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
