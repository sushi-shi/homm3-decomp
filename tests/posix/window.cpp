// Opens the port's window on the host's own screen with a picture that
// shows whether it is right, and prints what the host made of it. It
// needs no game data. With 0 seconds it checks what the keys do to the focus
// (Platform/Focus.h). A person or a screenshot judges the picture:
//
//   +--------------------------+   red, green, blue and white corners of
//   |R            G            |   20x20 pixels, a frame one pixel wide,
//   |  | | || |||  color bars  |   lines one pixel apart and 32 bars that
//   |B            W            |   go from dark to light
//   +--------------------------+
//
//     homm3_window <seconds> [full]
#include "Platform/Focus.h"
#include "Platform/Window.h"

#include "../../src/Platform/Hosted/Host.h"
#include "../../src/Platform/Hosted/Window.h"

#include <SDL3/SDL.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

namespace {

using platform::window::kHeight;
using platform::window::kWidth;

void fill(i32 left, i32 top, i32 width, i32 height, u16 color)
{
    for (i32 y = top; y < top + height; ++y) {
        u16* row = platform::window::screen() + y * platform::window::screenPitch() / 2;
        for (i32 x = left; x < left + width; ++x)
            row[x] = color;
    }
}

void drawPicture()
{
    const u16 white = 0xffff;
    fill(0, 0, kWidth, kHeight, white);
    fill(1, 1, kWidth - 2, kHeight - 2, 0x2104);
    fill(0, 0, 20, 20, 0xf800);
    fill(kWidth - 20, 0, 20, 20, 0x07e0);
    fill(0, kHeight - 20, 20, 20, 0x001f);
    fill(kWidth - 20, kHeight - 20, 20, 20, white);
    for (i32 x = 100; x < 300; x += 2)
        fill(x, 100, 1, 200, white);
    for (i32 y = 100; y < 300; y += 2)
        fill(320, y, 200, 1, white);
    for (i32 i = 0; i < 32; ++i) {
        fill(80 + i * 20, 340, 20, 40, static_cast<u16>(i << 11));
        fill(80 + i * 20, 380, 20, 40, static_cast<u16>(i << 6));
        fill(80 + i * 20, 420, 20, 40, static_cast<u16>(i));
        fill(80 + i * 20, 460, 20, 40, static_cast<u16>(i << 11 | i << 6 | i));
    }
    platform::window::markDirty();
}

// What reached the game: "m" a move, "L" and "l" the left button down and up,
// "K" and "k" a key down and up with its number.
std::string g_got;

platform::MessageResult PLATFORM_CALL take(platform::WindowHandle, u32 id, platform::MessageWord word,
                                           platform::MessageLong)
{
    const std::string key = std::to_string(word & 0xff) + ' ';
    if (id == platform::messagePointerMove)
        g_got += "m ";
    else if (id == platform::messageLeftDown || id == platform::messageLeftDoubleClick)
        g_got += "L ";
    else if (id == platform::messageLeftUp)
        g_got += "l ";
    else if (id == platform::messageKeyDown)
        g_got += "K" + key;
    else if (id == platform::messageKeyUp)
        g_got += "k" + key;
    return 0;
}

std::string pump()
{
    SDL_Delay(2);  // the host's events are read once in a millisecond
    g_got.clear();
    while (platform::handleMessage())
        ;
    return g_got;
}

// --- The focus, in a window of three things side by side -------------------------

//     [0]  [1]  [2: a list]
i32 g_place = 0;
bool g_open = true;
bool g_typing = false;

platform::FocusStep stepTo(i32 place)
{
    platform::FocusStep step;
    step.taken = g_open;
    g_place = (place + 3) % 3;
    step.x = 100 + 200 * g_place;
    step.y = 50;
    return step;
}

platform::FocusFrame frameNow()
{
    platform::FocusFrame frame;
    frame.exists = frame.shown = g_open;
    frame.x = 80 + 200 * g_place;
    frame.y = 40;
    frame.width = 40;
    frame.height = 20;
    return frame;
}

void offerFocus()
{
    platform::focusStep = [](i32 dx, i32 dy) {
        platform::FocusStep step = stepTo(g_place + dx);
        step.key = dy != 0 && g_place == 2;
        return step;
    };
    platform::focusNext = [](i32 way) { return stepTo(g_place + way); };
    platform::keepFocus = [](i32 x, i32) {
        platform::FocusStep step = stepTo(g_place);
        step.taken = g_open && x != step.x;
        return step;
    };
    platform::focusPress = [] {
        platform::FocusPress press;
        press.taken = g_open;
        press.key = g_place == 2 ? "Return" : nullptr;
        return press;
    };
    platform::fieldTakes = [](platform::FieldKey) { return g_typing; };
    platform::focusFrame = frameNow;
}

void giveKey(SDL_Scancode scancode, bool down, bool repeat = false)
{
    SDL_Event event = {};
    event.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
    event.key.scancode = scancode;
    event.key.key = SDL_GetKeyFromScancode(scancode, SDL_KMOD_NONE, false);
    event.key.down = down;
    event.key.repeat = repeat;
    SDL_PushEvent(&event);
}

std::string press(SDL_Scancode scancode)
{
    giveKey(scancode, true);
    std::string got = pump();
    giveKey(scancode, false);
    return got + pump();
}

std::string moveMouse(float x, float y)
{
    SDL_Event event = {};
    event.type = SDL_EVENT_MOUSE_MOTION;
    event.motion.x = x;
    event.motion.y = y;
    SDL_PushEvent(&event);
    return pump();
}

std::string shown(const std::string& folder)
{
    const std::string path = folder + "/homm3-window.bmp";
    if (!platform::window::saveScreen(path))
        return "";
    std::ifstream file(path, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(file), {});
}

i32 g_wrong = 0;

void check(bool right, const char* what, const std::string& got = "")
{
    if (right)
        return;
    std::fprintf(stderr, "%s; the game got \"%s\"\n", what, got.c_str());
    ++g_wrong;
}

void expect(const std::string& got, const char* wanted, const char* what)
{
    check(got == wanted, what, got);
}

bool mouseAt(i32 x, i32 y)
{
    i32 nowX = 0, nowY = 0;
    platform::window::cursorPosition(nowX, nowY);
    return nowX == x && nowY == y;
}

void checkFocus(const std::string& folder)
{
    offerFocus();
    moveMouse(400, 300);
    const std::string plain = shown(folder);

    expect(press(SDL_SCANCODE_RIGHT), "K39 k39 ", "before Tab an arrow is the game's key");
    expect(press(SDL_SCANCODE_RETURN), "K13 k13 ", "before Tab Return is the game's key");
    check(shown(folder) == plain, "before Tab there is no frame");
    g_typing = true;
    expect(press(SDL_SCANCODE_TAB), "K9 k9 ", "a field that goes on with Tab keeps it");
    g_typing = false;

    expect(press(SDL_SCANCODE_TAB), "m ", "Tab moves the mouse to the focus");
    check(platform::focusLeads && mouseAt(100, 50), "Tab lets the focus lead");
    check(platform::drawnPointer.held && platform::drawnPointer.x == 400 && platform::drawnPointer.y == 300,
          "the drawn pointer stays");
    check(shown(folder) != plain, "the focus has a frame");

    expect(press(SDL_SCANCODE_RIGHT), "m ", "an arrow moves the focus");
    check(mouseAt(300, 50), "to the right");
    expect(press(SDL_SCANCODE_SPACE), "L l ", "Space clicks");
    giveKey(SDL_SCANCODE_RETURN, true);
    expect(pump(), "L ", "Return presses the button");
    giveKey(SDL_SCANCODE_RETURN, true, true);
    giveKey(SDL_SCANCODE_RIGHT, true);
    giveKey(SDL_SCANCODE_RIGHT, false);
    expect(pump(), "", "nothing moves or repeats while it is down");
    giveKey(SDL_SCANCODE_RETURN, false);
    expect(pump(), "l ", "and releases it");

    expect(press(SDL_SCANCODE_TAB), "m ", "Tab goes on");
    check(mouseAt(500, 50), "to the list");
    expect(press(SDL_SCANCODE_DOWN), "K40 k40 ", "a list gets its arrow key");
    expect(press(SDL_SCANCODE_RETURN), "K13 k13 ", "what is chosen gets the key that answers");
    expect(press(SDL_SCANCODE_ESCAPE), "K27 k27 ", "other keys stay the game's");
    g_typing = true;
    expect(press(SDL_SCANCODE_SPACE), "K32 k32 ", "a field takes Space");
    expect(press(SDL_SCANCODE_LEFT), "K37 k37 ", "and the arrows for its caret");
    g_typing = false;
    giveKey(SDL_SCANCODE_LSHIFT, true);
    pump();
    expect(press(SDL_SCANCODE_TAB), "m ", "Shift and Tab go back");
    check(mouseAt(300, 50), "to the one before");
    giveKey(SDL_SCANCODE_LSHIFT, false);
    pump();

    // Held, the focus goes slower than the keyboard repeats.
    giveKey(SDL_SCANCODE_LEFT, true);
    pump();
    giveKey(SDL_SCANCODE_LEFT, true, true);
    expect(pump(), "", "a repeated step waits");
    // The window closes meanwhile. The mouse returns to the pointer, and the
    // game sees nothing of the key.
    g_open = false;
    expect(pump(), "m ", "without a focus the mouse returns");
    check(mouseAt(400, 300) && !platform::drawnPointer.held, "to the drawn pointer");
    check(shown(folder) == plain, "a window that closes takes its frame along");
    giveKey(SDL_SCANCODE_LEFT, true, true);
    giveKey(SDL_SCANCODE_LEFT, false);
    expect(pump(), "", "a key stays with the focus until its release");
    // And the other way round.
    giveKey(SDL_SCANCODE_DOWN, true);
    expect(pump(), "K40 ", "without a focus an arrow is the game's key");
    g_open = true;
    expect(pump(), "m ", "a window that opens has a focus");
    giveKey(SDL_SCANCODE_DOWN, true, true);
    giveKey(SDL_SCANCODE_DOWN, false);
    expect(pump(), "K40 k40 ", "a key stays with the game until its release");

    // A game that is busy asks for no input.
    check(shown(folder) != plain, "the new focus has a frame");
    platform::focusEnded = true;
    platform::window::presentStanding();
    check(shown(folder) == plain, "a closed window's frame goes at once");
    pump();
    SDL_Delay(60);
    platform::window::presentStanding();
    check(shown(folder) == plain, "a busy game's frame goes after a while");
    pump();

    moveMouse(400, 300);
    check(platform::focusLeads, "a mouse that has not moved changes nothing");
    expect(moveMouse(410, 300), "m ", "the mouse moves");
    check(!platform::focusLeads && !platform::drawnPointer.held && mouseAt(410, 300), "and leads again");
    check(shown(folder) == plain, "without a frame");
    expect(press(SDL_SCANCODE_RIGHT), "K39 k39 ", "and an arrow is the game's key again");

    platform::arrowsLead = [] { return true; };
    expect(press(SDL_SCANCODE_RETURN), "K13 k13 ", "in a choice Return is still the game's key");
    g_place = 0;
    expect(press(SDL_SCANCODE_RIGHT), "m m ", "but an arrow gives it the focus and moves on");
    check(platform::focusLeads && mouseAt(300, 50), "to the next of the choice");
    expect(moveMouse(420, 300), "m ", "the mouse leads again");
    platform::arrowsLead = nullptr;

    // The battlefield, with places but no focus. Of its own keys it loses only
    // the arrows and Return, and those not before left or right.
    g_open = false;
    platform::arrowsPoint = [] { return true; };
    platform::focusStep = [](i32 dx, i32 dy) {
        platform::FocusStep step;
        step.taken = step.pointer = true;
        step.x = 420 + 44 * dx;
        step.y = 300 + 42 * dy;
        return step;
    };
    platform::focusPress = [] {
        platform::FocusPress press;
        press.taken = true;
        return press;
    };
    expect(press(SDL_SCANCODE_TAB), "K9 k9 ", "Tab is the battle's key");
    expect(press(SDL_SCANCODE_UP), "K38 k38 ", "up is, until left or right begins");
    expect(press(SDL_SCANCODE_RETURN), "K13 k13 ", "and so is Return");
    expect(press(SDL_SCANCODE_RIGHT), "m ", "right goes to a hex");
    check(platform::focusLeads && mouseAt(464, 300) && !platform::drawnPointer.held, "with the pointer");
    expect(pump(), "", "where it stays");
    expect(press(SDL_SCANCODE_UP), "m ", "then up does, too");
    check(mouseAt(420, 258), "to the hex above");
    expect(press(SDL_SCANCODE_RETURN), "L l ", "Return clicks there");
    expect(press(SDL_SCANCODE_SPACE), "K32 k32 ", "Space is still the battle's key");
    expect(press(SDL_SCANCODE_TAB), "K9 k9 ", "and Tab");
    expect(moveMouse(430, 300), "m ", "the mouse leads again");
    expect(press(SDL_SCANCODE_UP), "K38 k38 ", "and up is the battle's key again");
    platform::arrowsPoint = nullptr;
    platform::focusStep = nullptr;
    platform::focusNext = nullptr;
    platform::keepFocus = nullptr;
    platform::focusPress = nullptr;
    platform::fieldTakes = nullptr;
    platform::focusFrame = nullptr;
    expect(press(SDL_SCANCODE_TAB), "K9 k9 ", "a game without windows keeps Tab");
}

}

i32 main(i32 argc, char** argv)
{
    if (argc < 2) {
        std::fprintf(stderr, "homm3_window <seconds> [full]\n");
        return 2;
    }
    const std::string folder = std::filesystem::temp_directory_path().string();
    setenv("HOMM3_DATA", folder.c_str(), 1);
    setenv("HOMM3_USER_DATA", (folder + "/homm3-window").c_str(), 1);
    setenv("HOMM3_INPUT_RECORD", "off", 1);
    unsetenv("HOMM3_INPUT_REPLAY");
    if (!platform::host::startup())
        return 1;
    platform::WindowSetup setup = {};
    setup.title = "homm3_window";
    setup.fullScreen = argc > 2 && std::strcmp(argv[2], "full") == 0;
    setup.procedure = take;
    if (!platform::openWindow(setup))
        return 1;
    drawPicture();

    const Uint64 end = SDL_GetTicks() + static_cast<Uint64>(std::atoi(argv[1])) * 1000;
    do {
        platform::handleMessage();
    } while (SDL_GetTicks() < end);
    // A person's own mouse and keys would get in between.
    if (std::atoi(argv[1]) == 0) {
        checkFocus(folder);
        if (g_wrong)
            return 1;
    }

    i32 count = 0;
    SDL_Window** windows = SDL_GetWindows(&count);
    if (count != 1) {
        std::fprintf(stderr, "%d windows instead of one\n", count);
        return 1;
    }
    i32 width = 0, height = 0, pixelWidth = 0, pixelHeight = 0;
    SDL_GetWindowSize(windows[0], &width, &height);
    SDL_GetWindowSizeInPixels(windows[0], &pixelWidth, &pixelHeight);
    std::printf("%s: window %dx%d, %dx%d pixels, driver %s, renderer %s\n", SDL_GetPlatform(),
                width, height, pixelWidth, pixelHeight, SDL_GetCurrentVideoDriver(),
                SDL_GetRendererName(SDL_GetRenderer(windows[0])));
    SDL_free(windows);
    const bool wrong = platform::host::reported();
    platform::host::shutdown();
    return wrong ? 1 : 0;
}
