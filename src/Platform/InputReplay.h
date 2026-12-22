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
//     +100 key Escape                key-down then key-up
//     +1000 shot main-menu           HOMM3_SCREENSHOT + name + ".bmp"
//     +10 close                      asks the window to close
//     +10 exit 0                     ends the program with that status
//
// Coordinates are those of the 800x600 screen. Times may not decrease;
// lines with the same time keep their order.
#ifndef HOMM3_PLATFORM_INPUTREPLAY_H
#define HOMM3_PLATFORM_INPUTREPLAY_H

#include <cstdint>
#include <string>
#include <vector>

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
        Shot,
        Close,
        Exit,
    };
    std::uint32_t time = 0;
    Kind kind = Kind::Move;
    int x = 0;
    int y = 0;
    // The key name or the screenshot name.
    std::string name;
    int status = 0;
    int line = 0;
};

// Parses a script. On failure returns false and describes the first bad
// line in error; actions is then unspecified.
bool parseReplay(const std::string& text, std::vector<ReplayAction>& actions,
                 std::string& error);

}

#endif
