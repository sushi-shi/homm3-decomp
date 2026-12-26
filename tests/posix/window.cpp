// Opens the port's window on the host's own screen with a picture that
// shows whether it is right, and prints what the host made of it. It
// needs no game data. A person or a screenshot judges the picture:
//
//   +--------------------------+   red, green, blue and white corners of
//   |R            G            |   20x20 pixels, a frame one pixel wide,
//   |  | | || |||  color bars  |   lines one pixel apart and 32 bars that
//   |B            W            |   go from dark to light
//   +--------------------------+
//
//     homm3_window <seconds> [full]
#include "Platform/Pointer.h"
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
    const i32 kWidth = platform::window::width();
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
    platform::window::markDirty(platform::window::width() * platform::window::kHeight);
}

i32 g_moves = 0;

platform::MessageResult PLATFORM_CALL countMoves(platform::WindowHandle, u32 id, platform::MessageWord,
                                                 platform::MessageLong)
{
    g_moves += id == platform::messagePointerMove;
    return 0;
}

std::string shown(const std::string& folder)
{
    const std::string path = folder + "/homm3-window.bmp";
    if (!platform::window::saveScreen(path))
        return "";
    std::ifstream file(path, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(file), {});
}

platform::FocusFrame frame()
{
    platform::FocusFrame frame;
    frame.exists = frame.shown = true;
    frame.x = 600;
    frame.y = 150;
    frame.width = 60;
    frame.height = 30;
    return frame;
}

// The frame around the focus goes with its window, and from a game that is
// busy, though neither asks for input. True when it does.
bool frameGoes(const std::string& folder)
{
    const std::string plain = shown(folder);
    platform::focusFrame = frame;
    platform::focusLeads = true;
    const auto framed = [&] {
        platform::handleMessage();
        platform::window::presentStanding();
        return shown(folder) != plain;
    };
    bool right = !plain.empty() && framed();
    platform::focusEnded = true;
    platform::window::presentStanding();
    right = right && shown(folder) == plain && framed();
    SDL_Delay(60);
    platform::window::presentStanding();
    right = right && shown(folder) == plain && framed();
    platform::focusLeads = false;
    platform::focusFrame = nullptr;
    platform::handleMessage();
    return right && shown(folder) == plain;
}

// A window of another shape asks for another width, which the screen has only
// once the game takes it.
bool followsItsShape(SDL_Window* window)
{
    using namespace platform::window;
    if (!HOMM3_WIDE_SCREEN)
        return marginFor(1280, 720) == 0 && marginOfWidth(1064) == 0 && !marginWaits() && width() == 800;
    if (marginFor(1440, 1080) != 0 || marginFor(1280, 720) != 132 || marginFor(1728, 1080) != 80
        || marginFor(600, 900) != 0 || marginFor(5120, 1440) != kMostMargin)
        return false;
    const i32 before = width();
    const auto rests = [] {
        const Uint64 end = SDL_GetTicks() + 400;
        while (SDL_GetTicks() < end) {
            platform::handleMessage();
            SDL_Delay(2);
        }
    };
    SDL_SetWindowSize(window, 960, 540);
    rests();
    if (!marginWaits() || width() != before)
        return false;
    takeMargin();
    if (width() != 1064 || screenPitch() != 2 * 1064 || marginWaits())
        return false;
    SDL_SetWindowSize(window, 800, 600);
    rests();
    takeMargin();
    return width() == 800;
}

// While the mouse moves all the time, the game gets a turn without a move after
// each one with a move, but the pointer goes along in every turn.
bool leavesTurnsWithoutMoves()
{
    const auto turn = [] {
        SDL_Delay(2);  // the host's events are read once in a millisecond
        g_moves = 0;
        while (platform::handleMessage())
            ;
        return g_moves;
    };
    turn();
    turn();
    i32 before = 0, turns = 0;
    i32 lastX = -1;
    for (i32 i = 0; i < 40; ++i) {
        SDL_Event event = {};
        event.type = SDL_EVENT_MOUSE_MOTION;
        event.motion.x = 100.0f + 5.0f * static_cast<float>(i);
        event.motion.y = 100;
        SDL_PushEvent(&event);
        const i32 moves = turn();
        i32 x = 0, y = 0;
        platform::window::cursorPosition(x, y);
        if (moves > 1 || (moves && before) || x == lastX)
            return false;
        lastX = x;
        before = moves;
        turns += moves;
    }
    // The last place arrives too.
    return turns == 20 && turn() + turn() == 1 && turn() == 0;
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
    setup.procedure = countMoves;
    if (!platform::openWindow(setup))
        return 1;
    drawPicture();

    const Uint64 end = SDL_GetTicks() + static_cast<Uint64>(std::atoi(argv[1])) * 1000;
    do {
        platform::handleMessage();
    } while (SDL_GetTicks() < end);
    if (!frameGoes(folder)) {
        std::fprintf(stderr, "the frame around the focus stays\n");
        return 1;
    }
    if (!leavesTurnsWithoutMoves()) {
        std::fprintf(stderr, "a mouse that moves leaves the game no turn of its own\n");
        return 1;
    }

    i32 count = 0;
    SDL_Window** windows = SDL_GetWindows(&count);
    if (count != 1) {
        std::fprintf(stderr, "%d windows instead of one\n", count);
        return 1;
    }
    if (!setup.fullScreen && !followsItsShape(windows[0])) {
        std::fprintf(stderr, "the screen does not follow the window's shape\n");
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
