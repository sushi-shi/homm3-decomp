// What Linux, the Mac and the browser each do in a way of their own. The
// folders Linux, Mac and Web define all of this, and the build takes one of
// them (docs/porting.md); no other file asks what it is compiled for.
// Desktop holds what Linux and the Mac have in common.
//
//     the rest of the platform layer
//                System.h
//        +----------+-----------+
//      Linux       Mac         Web
//        +-Desktop--+
#ifndef HOMM3_PLATFORM_SYSTEM_H
#define HOMM3_PLATFORM_SYSTEM_H

#include "Audio.h"
#include "Movie.h"

#include "fixed_ints.h"

#include <SDL3/SDL_surface.h>
#include <SDL3/SDL_video.h>

#include <chrono>
#include <cstdio>
#include <functional>
#include <memory>
#include <optional>
#include <string>

namespace platform::system {

// --- Time ----------------------------------------------------------------

// Stands still until moment, or not at all if it is past. A page goes on
// meanwhile, and always gets a turn.
void sleepUntil(std::chrono::steady_clock::time_point moment);

// The game waits, pumps an empty queue or reads the clock. A browser then
// gets a turn when one is due (Web/Time.cpp).
void giveTurn();

// --- Flows of control ----------------------------------------------------

// A flow of control with a stack of its own: a thread on Linux and the Mac,
// a fiber in a browser. One of them runs at a time, until it switches to
// another; the game's threads (Host.h) are built on them.
//
//     main  ---switchTo(a)          resumes---...
//                        \          /
//     a                   ---------switchTo(main)
class Flow {
public:
    // The flow the program started with, which makes this.
    Flow();
    // Runs body from the first switch to it. When body returns, the flow is
    // over and back resumes; only then may the flow be destroyed.
    Flow(std::function<void()> body, Flow& back);
    ~Flow();
    Flow(const Flow&) = delete;
    Flow& operator=(const Flow&) = delete;

    // This flow, which is the running one, rests until another switches back.
    void switchTo(Flow& next);

private:
    struct State;
    std::unique_ptr<State> m_state;
};

// --- Files -----------------------------------------------------------------

// The player's folder when HOMM3_USER_DATA names none.
std::string playerFolder();

// The folder of the installed game when HOMM3_DATA names none, if one is
// found. With Ask::Player the player may be asked for it.
enum class Ask { Player, Nobody };
std::optional<std::string> installedGame(Ask ask);

// A file name of the game, which is bytes of a code page, on the host and
// back (FileName.h).
std::string hostName(const std::string& gameName);
std::string gameName(const std::string& hostName);

// Makes a file, if it is not there, and holds it until the program ends, by a
// crash too. False if a program holds it already.
bool holdFile(const std::string& hostPath);

// --- The program -----------------------------------------------------------

// Starts the program again with these arguments, main's own, in the place of
// this one. The files that this one holds are free by then. What was started
// for a page is only ended.
[[noreturn]] void startAgain(char** arguments);

// --- Window and sound --------------------------------------------------------

// How the game's window differs. Whose decision full screen is: a page may
// only follow the player's own gesture.
enum class FullScreen { ByGame, ByPlayer };
struct WindowKind {
    SDL_WindowFlags flags;
    SDL_ScaleMode scaling;
    FullScreen fullScreen;
    // Whether the window can be drawn with programs of OpenGL 3.2
    // (Sdl3/Programs.h).
    bool programs;
};
extern const WindowKind kWindow;

// Before SDL starts.
void setSdlHints();

// The sound of a movie, or null if it has none.
audio::SoundPointer movieSound(movie::Movie& movie);

// --- Evidence ----------------------------------------------------------------

// Writes the last screen and a backtrace to these files when the program
// crashes or a signal ends it. The recording is flushed first (Session.h).
void installCrashHandler(const std::string& reportPath, const std::string& screenPath);

// The calls that led here, as text.
void writeBacktrace(std::FILE* file);

// The return addresses of the calls that led to the caller, innermost first.
// What the host does not know stays as it is.
void callers(void** addresses, i32 count);

}

#endif
