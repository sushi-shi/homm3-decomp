// The game's window on the host: one 16-bit screen presented through
// SDL3, and its input as the events of Platform/Input.h. C++17,
// platform only.
#ifndef HOMM3_PLATFORM_WINDOW_H
#define HOMM3_PLATFORM_WINDOW_H

#include <cstdint>
#include <string>

#include "fixed_ints.h"
#include "Platform/Input.h"
#include "Platform/Window.h"

namespace platform::window {

// Reads the replay script, if there is one, and starts SDL's video.
// A replay drives the game alone: the host's own mouse and keys are
// ignored, and a script that fails to parse stops the program. Without
// a replay, a record path names the file that keeps the host's input.
bool startup(const std::string& replayPath, const std::string& recordPath,
             const std::string& screenshotPrefix);
void shutdown();

// The screen's size. A program that opens no window has the plain game's
// 800 x 600. The pixels are 5:6:5 RGB, and the rows screenPitch bytes apart.
const ScreenFormat& format();
const std::uint32_t kRedMask = 0xf800;
const std::uint32_t kGreenMask = 0x07e0;
const std::uint32_t kBlueMask = 0x001f;
std::uint16_t* screen();
i32 screenPitch();
// One pixel of the screen as 0x00RRGGBB.
std::uint32_t screenColor(i32 x, i32 y);

bool open(const WindowSetup& setup);
DisplayRoom openingRoom(bool maximized);
void setFullscreen(bool fullscreen);
bool minimized();
// Puts the window back from its icon, and in front of the others.
void restore();
void raise();

// Something drew on the screen; present shows it, on the main thread.
void markDirty();
void present();
// The game draws straight on the screen, and the player saw each change at
// once. A change is presented at the next empty pump, but the game
// also computes, loads and sleeps without pumping. So where it waits, reads
// the clock or is about to draw again, a change that has stood for
// kStanding is presented first: longer than the pieces of one picture take,
// so that no half-drawn one is shown.
void presentStanding();

// The pointer of the window system, shown or not. The game draws its
// own pointer on the screen.
void showSystemCursor(bool visible);

// The next event from the host or the replay; false when there is
// none for now. Also takes the screenshots the replay asks for.
bool pollInput(InputEvent& event);
// The game closes its window itself: inputClose comes before the events
// that wait.
void requestClose();

// Writes the screen as a 24-bit BMP.
bool saveScreen(const std::string& path);

}

#endif
