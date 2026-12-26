// The Nintendo Switch.
#include "../Hosted/FileName.h"
#include "../Hosted/Host.h"
#include "../Hosted/System.h"

#include <SDL3/SDL.h>
#include <switch.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <sys/stat.h>
#include <thread>
#include <unistd.h>
#include <utility>

namespace {

// The console's own window for errors, which needs none of the program's.
void showError(const char* title, const char* text)
{
    ErrorApplicationConfig config;
    errorApplicationCreate(&config, title, text);
    errorApplicationShow(&config);
}

// The map scrolls while the pointer is within 16 pixels of the picture's
// edge, so a lifted finger leaves it just inside of them.
void leaveEdge(SDL_Window* window)
{
    SDL_Renderer* renderer = SDL_GetRenderer(window);
    float x = 0;
    float y = 0;
    if (!renderer || SDL_GetMouseState(&x, &y)
        || !SDL_RenderCoordinatesFromWindow(renderer, x, y, &x, &y))
        return;
    const float insideX = std::clamp(x, 18.0f, 782.0f);
    const float insideY = std::clamp(y, 18.0f, 582.0f);
    if ((insideX != x || insideY != y)
        && SDL_RenderCoordinatesToWindow(renderer, insideX, insideY, &x, &y))
        SDL_WarpMouseInWindow(window, x, y);
}

bool inPicture(SDL_WindowID id, float x, float y)
{
    SDL_Renderer* renderer = SDL_GetRenderer(SDL_GetWindowFromID(id));
    return renderer && SDL_RenderCoordinatesFromWindow(renderer, x, y, &x, &y)
        && x >= 0 && x < 800 && y >= 0 && y < 600;
}

// SDL makes mouse events of the first finger: a move to where it lands, the
// button, and moves until it lifts. One that lands on the black bars beside
// the picture does nothing until then; one that slides onto them goes on.
bool landedOutside(const SDL_Event& event)
{
    static bool outside = false;
    if (event.type == SDL_EVENT_MOUSE_MOTION && event.motion.state == 0)
        outside = !inPicture(event.motion.windowID, event.motion.x, event.motion.y);
    else if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN)
        outside = !inPicture(event.button.windowID, event.button.x, event.button.y);
    return outside;
}

// Sees every event before it is queued. The button's comes before the
// finger's own.
bool SDLCALL filterEvent(void*, SDL_Event* event)
{
    static bool quit = false;
    static bool ignored = false;
    const bool touch = (event->type == SDL_EVENT_MOUSE_MOTION
                        && event->motion.which == SDL_TOUCH_MOUSEID)
        || ((event->type == SDL_EVENT_MOUSE_BUTTON_DOWN
             || event->type == SDL_EVENT_MOUSE_BUTTON_UP)
            && event->button.which == SDL_TOUCH_MOUSEID);
    if (touch) {
        ignored = landedOutside(*event);
        return !ignored;
    }
    if (event->type == SDL_EVENT_FINGER_UP && !ignored)
        leaveEdge(SDL_GetWindowFromID(event->tfinger.windowID));
    if (event->type != SDL_EVENT_QUIT)
        return true;
    // SDL repeats it at every poll once the console wants the program to end.
    return !std::exchange(quit, true);
}

// The first player's controller: the left stick moves the pointer, A is the
// mouse's left button and B its right one.
SDL_Gamepad* g_gamepad = nullptr;

void openGamepad()
{
    if (!SDL_InitSubSystem(SDL_INIT_GAMEPAD))
        return;
    // The driver has a place for every player, with or without a controller.
    int count = 0;
    SDL_JoystickID* gamepads = SDL_GetGamepads(&count);
    if (gamepads && count > 0)
        g_gamepad = SDL_OpenGamepad(gamepads[0]);
    SDL_free(gamepads);
}

void movePointer()
{
    const float kDeadZone = 0.24f;
    const float kSpeed = 800;  // of the game's pixels a second
    const Uint64 kStep = 8;    // milliseconds
    static Uint64 last = 0;
    const Uint64 now = SDL_GetTicks();
    if (!g_gamepad || now - last < kStep)
        return;
    // A pause of the game makes no jump.
    const float seconds = std::min<Uint64>(now - last, 50) / 1000.0f;
    last = now;
    const float stickX = SDL_GetGamepadAxis(g_gamepad, SDL_GAMEPAD_AXIS_LEFTX) / 32767.0f;
    const float stickY = SDL_GetGamepadAxis(g_gamepad, SDL_GAMEPAD_AXIS_LEFTY) / 32767.0f;
    const float way = std::hypot(stickX, stickY);
    if (way <= kDeadZone)
        return;
    SDL_Window* window = SDL_GetKeyboardFocus();
    SDL_Renderer* renderer = window ? SDL_GetRenderer(window) : nullptr;
    float x = 0;
    float y = 0;
    // A finger on the screen goes first.
    if (!renderer || SDL_GetMouseState(&x, &y)
        || !SDL_RenderCoordinatesFromWindow(renderer, x, y, &x, &y))
        return;
    // The square keeps small moves exact.
    const float part = std::min((way - kDeadZone) / (1 - kDeadZone), 1.0f);
    const float pixels = part * part * kSpeed * seconds / way;
    x = std::clamp(x + stickX * pixels, 0.0f, 799.0f);
    y = std::clamp(y + stickY * pixels, 0.0f, 599.0f);
    if (SDL_RenderCoordinatesToWindow(renderer, x, y, &x, &y))
        SDL_WarpMouseInWindow(window, x, y);
}

void buttonToMouse(SDL_Event& event)
{
    if (event.type != SDL_EVENT_GAMEPAD_BUTTON_DOWN && event.type != SDL_EVENT_GAMEPAD_BUTTON_UP)
        return;
    // SDL names the buttons by their places: A is on the right, B below.
    const Uint8 button = event.gbutton.button;
    if (button != SDL_GAMEPAD_BUTTON_EAST && button != SDL_GAMEPAD_BUTTON_SOUTH)
        return;
    SDL_Event mouse = {};
    mouse.type = event.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN ? SDL_EVENT_MOUSE_BUTTON_DOWN
                                                             : SDL_EVENT_MOUSE_BUTTON_UP;
    mouse.button.timestamp = event.gbutton.timestamp;
    mouse.button.windowID = SDL_GetWindowID(SDL_GetKeyboardFocus());
    mouse.button.button = button == SDL_GAMEPAD_BUTTON_EAST ? SDL_BUTTON_LEFT : SDL_BUTTON_RIGHT;
    mouse.button.down = event.gbutton.down;
    mouse.button.clicks = 1;
    SDL_GetMouseState(&mouse.button.x, &mouse.button.y);
    event = mouse;
}

}

namespace platform::system {

// SDL makes the window as large as the display: 1280 x 720 in the hand and
// 1920 x 1080 in the dock. Its driver has no window without OpenGL.
const WindowKind kWindow = { SDL_WINDOW_FULLSCREEN | SDL_WINDOW_OPENGL, SDL_SCALEMODE_PIXELART,
                             FullScreen::ByPlayer };

void sleepUntil(std::chrono::steady_clock::time_point moment)
{
    std::this_thread::sleep_until(moment);
}

// The system runs beside the program.
void giveTurn() {}

// main, below, has named both folders.
std::string playerFolder() { return host::environment("HOMM3_USER_DATA"); }
std::optional<std::string> installedGame(Ask) { return std::nullopt; }

// The card's names are Unicode.
std::string hostName(const std::string& gameName) { return files::utf8Name(gameName); }
std::string gameName(const std::string& hostName) { return files::nameFromUtf8(hostName); }

void setSdlHints()
{
    // The driver's own kind of context. For another, SDL makes the window again
    // at 800 x 600, and the driver does not enlarge its surface to the full screen.
    SDL_SetHint(SDL_HINT_RENDER_DRIVER, "opengles2");
    SDL_SetHint(SDL_HINT_RENDER_VSYNC, "1");
    // Off on the console unless asked for.
    SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "1");
    SDL_SetEventFilter(filterEvent, nullptr);
    openGamepad();
}

audio::SoundPointer movieSound(movie::Movie& movie) { return movie.sound(); }

// The console's system writes its own crash reports.
void installCrashHandler(const std::string&, const std::string&) {}
void writeBacktrace(std::FILE*) {}
void callers(void**, i32) {}

}

// The linker sends every call of these six functions here (Platform.cmake),
// and __real_ is the library's own.
extern "C" {

int __real_main(int argc, char** argv);
int __wrap_main(int argc, char** argv)
{
    mkdir("/switch/homm3-saves", 0777);
    setenv("HOMM3_DATA", "/switch/homm3", 1);
    setenv("HOMM3_USER_DATA", "/switch/homm3-saves", 1);
    // The card is slow to write to, so sessions are not recorded.
    setenv("HOMM3_INPUT_RECORD", "off", 1);
    struct stat status;
    if (stat("/switch/homm3/Data/H3bitmap.lod", &status) != 0) {
        showError("Heroes III Complete is not on the SD card.",
                  "Copy its folders Data, Maps and Mp3 to sdmc:/switch/homm3/.");
        return 1;
    }
    return __real_main(argc, argv);
}

// The program's static objects fill the 32 places of the library's atexit
// before main starts, so exit calls the host's function itself.
static bool g_started = false;
int __real_atexit(void (*function)());
int __wrap_atexit(void (*function)())
{
    if (function != platform::host::shutdown)
        return __real_atexit(function);
    g_started = true;
    return 0;
}

[[noreturn]] void __real_exit(int status);
[[noreturn]] void __wrap_exit(int status)
{
    if (g_started) {
        g_started = false;
        platform::host::shutdown();
    }
    __real_exit(status);
}

// The console renames no file over another.
int __real_rename(const char* from, const char* to);
int __wrap_rename(const char* from, const char* to)
{
    struct stat status;
    if (stat(from, &status) == 0)
        std::remove(to);
    return __real_rename(from, to);
}

// SDL has no message box on the console.
bool __wrap_SDL_ShowSimpleMessageBox(SDL_MessageBoxFlags, const char* title, const char* text,
                                     SDL_Window*)
{
    showError(title, text);
    return true;
}

// The game reads its events here, and a stick that is held sends none.
bool __real_SDL_PollEvent(SDL_Event* event);
bool __wrap_SDL_PollEvent(SDL_Event* event)
{
    movePointer();
    if (!__real_SDL_PollEvent(event))
        return false;
    buttonToMouse(*event);
    return true;
}

// The console's C library declares pread and lacks it. The game's threads
// take turns, so nobody sees the descriptor moved.
ssize_t pread(int descriptor, void* data, size_t size, off_t offset)
{
    const off_t before = lseek(descriptor, 0, SEEK_CUR);
    if (before < 0 || lseek(descriptor, offset, SEEK_SET) < 0)
        return -1;
    const ssize_t got = read(descriptor, data, size);
    lseek(descriptor, before, SEEK_SET);
    return got;
}

}
