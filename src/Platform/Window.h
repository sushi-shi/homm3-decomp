// The game's window on the host: one 16-bit screen presented through
// SDL3, and its input as the messages of Platform/Window.h. C++17,
// platform only.
#ifndef HOMM3_PLATFORM_WINDOW_H
#define HOMM3_PLATFORM_WINDOW_H

#include <cstdint>
#include <string>

#include "fixed_ints.h"

namespace platform::window {

// Reads the replay script, if there is one, and starts SDL's video.
// A replay drives the game alone: the host's own mouse and keys are
// ignored, and a script that fails to parse stops the program. Without
// a replay, a record path names the file that keeps the host's input.
bool startup(const std::string& replayPath, const std::string& recordPath,
             const std::string& screenshotPrefix);
void shutdown();

// The screen is width x height pixels of 5:6:5 RGB, pitch bytes apart.
const i32 kWidth = 800;
const i32 kHeight = 600;
const std::uint32_t kRedMask = 0xf800;
const std::uint32_t kGreenMask = 0x07e0;
const std::uint32_t kBlueMask = 0x001f;
std::uint16_t* screen();
i32 screenPitch();

bool open(const char* title, bool fullscreen);
void setFullscreen(bool fullscreen);
bool minimized();
// Puts the window back from its icon, and in front of the others.
void restore();
void raise();

// Something drew on the screen; present shows it, on the main thread.
void markDirty();
void present();
// The game draws straight on the screen, and the player saw each change at
// once. A change is presented at the next empty message pump, but the game
// also computes, loads and sleeps without pumping. So where it waits, reads
// the clock or is about to draw again, a change that has stood for
// kStanding is presented first: longer than the pieces of one picture take,
// so that no half-drawn one is shown.
void presentStanding();

// The pointer of the window system, shown or not. The game draws its
// own pointer on the screen.
void showSystemCursor(bool visible);

// A window message for the game's window procedure.
struct Message {
    u32 id;
    u32 wParam;
    i32 lParam;
};

// The next message from the host or the replay; false when there is
// none for now. Also takes the screenshots the replay asks for.
bool pollMessage(Message& message);

// The pointer in screen coordinates (the screen's own: the window's
// client area starts at 0,0) and the state of a Windows virtual key.
void cursorPosition(i32& x, i32& y);
bool keyDown(i32 virtualKey);

// Writes the screen as a 24-bit BMP.
bool saveScreen(const std::string& path);

}

#endif
