// What Linux, the Mac, the browser and the Switch each do in a way of their
// own. The folders Linux, Mac, Web and Switch define all of this, and the build takes one of
// them (docs/porting.md); no other file asks what it is compiled for.
// Desktop holds what Linux and the Mac have in common.
//
//     the rest of the platform layer
//                System.h
//        +----------+-----------+----------+
//      Linux       Mac         Web      Switch
//        +-Desktop--+
#ifndef HOMM3_PLATFORM_SYSTEM_H
#define HOMM3_PLATFORM_SYSTEM_H

#include "Audio.h"
#include "InputReplay.h"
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

// --- The program ---------------------------------------------------------

// First thing in main, before the host starts. False when the program cannot
// run; the player has then been told.
bool prepare();

// Calls the function when the program ends through exit or by returning from
// main.
void beforeExit(void (*function)());

// Ends the program without what beforeExit was given.
[[noreturn]] void endAtOnce(i32 status);

// Called by the thread that reads ahead (Platform/ReadAhead.h), to leave the
// game's thread its core.
void placeReader();

// Tells the player in a window of the system's.
void showError(const char* caption, const char* text);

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

// Gives a finished file the name of an older one, whose place it takes. False,
// with errno, when it cannot.
bool replaceFile(const std::string& finished, const std::string& name);
// Before the file is read: does what a replaceFile left undone that the
// program did not live to end.
void finishReplacing(const std::string& finished, const std::string& name);

// --- Input -------------------------------------------------------------------

// The devices of which SDL tells nothing here: a console's buttons, sticks and
// touch screen. pollControls gives what changed since its last call; pointerX
// and pointerY are where the game has its pointer now.
using GiveInput = std::function<void(const ReplayAction&)>;
void startControls();
void pollControls(i32 pointerX, i32 pointerY, const GiveInput& give);

// platform::editText (Platform/ScreenKeyboard.h).
bool editText(std::u32string& text, i32 longest);

// --- Window and sound --------------------------------------------------------

// How the game's window differs. Whose decision full screen is: a page may
// only follow the player's own gesture.
enum class FullScreen { ByGame, ByPlayer };
// The window starts as large as the game's screen, or it is the whole display
// and changes with it.
enum class WindowSize { Game, Display };
// Whether the game's screen takes the window's shape or is always 800 x 600.
enum class ScreenShape { Fixed, Window };
// Whether showing a picture stands still until the display takes it.
enum class Showing { AtOnce, WaitsForDisplay };
// SDL gives a request to quit once, or again at every poll.
enum class QuitRequests { Once, Repeated };
struct WindowKind {
    SDL_WindowFlags flags;
    SDL_ScaleMode scaling;
    FullScreen fullScreen;
    WindowSize size;
    ScreenShape shape;
    Showing showing;
    QuitRequests quitRequests;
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
