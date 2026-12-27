// The time the platform layer puts between the player and the game, with
// SDL's dummy screen and sound and no game data (docs/porting.md, "Like
// the original"):
//
//     click ---> message ---> drawing ---> frame on the window
//                        \--> sound -----> the device's next block
//
// A small game loop answers each click with a drawing and a sound. The
// delays come from the platform's own log (Trace.h). They must be short
// from the start, stay so after the game stood still, after many clicks,
// and where the game computes or sleeps without pumping messages. Medians
// are judged, since a busy test machine holds up single ones.
//
//     homm3_timing <folder> record|plain
#include "Platform/Sound.h"
#include "Platform/Surface.h"
#include "Platform/Clock.h"
#include "Platform/Window.h"

#include "../../src/Platform/Hosted/Host.h"
#include "../../src/Platform/Hosted/Trace.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

namespace {

// One device block of 512 frames at 44100 Hz, and what is allowed on top.
const double kBlock = 512 * 1000.0 / 44100;
const double kMargin = 5;
// Reading input once a millisecond, and a frame 4 ms after the last one.
const double kInput = 4;
const double kFrame = 9;

platform::Surface g_screen;
platform::Surface g_picture;
platform::Sample g_sample;
SDL_WindowID g_window;

enum class Then { Pump, Sleep, Compute };
Then g_then = Then::Pump;

// Half a second of a loud square wave as a WAVE file.
std::vector<u8> wave()
{
    const u32 rate = 22050;
    const u32 length = rate / 2;
    std::vector<u8> file(44 + length, 0);
    auto put = [&](std::size_t at, u32 value, i32 bytes) {
        for (i32 i = 0; i < bytes; ++i)
            file[at + i] = static_cast<u8>(value >> (8 * i));
    };
    std::memcpy(&file[0], "RIFF", 4);
    put(4, 36 + length, 4);
    std::memcpy(&file[8], "WAVEfmt ", 8);
    put(16, 16, 4);
    put(20, 1, 2);
    put(22, 1, 2);
    put(24, rate, 4);
    put(28, rate, 4);
    put(32, 1, 2);
    put(34, 8, 2);
    std::memcpy(&file[36], "data", 4);
    put(40, length, 4);
    for (u32 i = 0; i < length; ++i)
        file[44 + i] = i / 25 % 2 ? 0xc0 : 0x40;
    return file;
}

i32 g_moves = 0;

platform::MessageResult answer(platform::WindowHandle, u32 message, platform::MessageWord,
                               platform::MessageLong)
{
    if (message == platform::messagePointerMove)
        ++g_moves;
    if (message != platform::messageLeftDown && message != platform::messageLeftDoubleClick)
        return 0;
    const RECT all = { 0, 0, 64, 64 };
    platform::blitSurface(g_screen, all, g_picture, all, platform::blitWait);
    platform::startSample(g_sample);
    if (g_then == Then::Sleep)
        platform::sleep(60);
    if (g_then == Then::Compute) {
        // Computing that looks at the clock every millisecond. It does not
        // sleep in between: a Mac makes such a sleep several times longer.
        const std::uint64_t start = SDL_GetTicksNS();
        for (std::uint64_t part = 1; part <= 60; ++part) {
            while (SDL_GetTicksNS() < start + part * 1000000) {
            }
            platform::milliseconds();
        }
    }
    return 0;
}

void pump(i32 milliseconds)
{
    const std::uint64_t end = SDL_GetTicksNS() + milliseconds * 1000000ull;
    while (SDL_GetTicksNS() < end)
        platform::handleMessage();
}

void button(bool down)
{
    SDL_Event event;
    SDL_zero(event);
    event.type = down ? SDL_EVENT_MOUSE_BUTTON_DOWN : SDL_EVENT_MOUSE_BUTTON_UP;
    event.button.windowID = g_window;
    event.button.button = SDL_BUTTON_LEFT;
    event.button.down = down;
    event.button.x = 32;
    event.button.y = 32;
    SDL_PushEvent(&event);
}

void windowEvent(SDL_EventType type)
{
    SDL_Event event;
    SDL_zero(event);
    event.type = type;
    event.window.windowID = g_window;
    SDL_PushEvent(&event);
}

// A fast mouse moved while the game stood still. Windows gives the game one
// message for all of it.
bool movesAreOne()
{
    pump(20);
    for (i32 i = 0; i < 1000; ++i) {
        SDL_Event event;
        SDL_zero(event);
        event.type = SDL_EVENT_MOUSE_MOTION;
        event.motion.windowID = g_window;
        event.motion.x = static_cast<float>(100 + i % 200);
        event.motion.y = 100;
        SDL_PushEvent(&event);
    }
    g_moves = 0;
    pump(50);
    std::printf("1000 moves of the mouse came as %d\n", g_moves);
    return g_moves == 1;
}

// The moments of the clicks, in the log's microseconds.
std::vector<std::vector<i64>> g_clicks;

void clicks(i32 count)
{
    g_clicks.emplace_back();
    for (i32 i = 0; i < count; ++i) {
        button(true);
        g_clicks.back().push_back(platform::trace::now());
        pump(37 + i % 5);
        button(false);
        pump(23);
    }
}

double median(std::vector<double> values)
{
    if (values.empty())
        return 1e9;
    std::sort(values.begin(), values.end());
    return values[values.size() / 2];
}

struct Event {
    i64 time;
    std::string name;
};

// The first event of a name at or after a moment.
i64 after(const std::vector<Event>& events, i64 time, const std::string& name)
{
    for (const Event& event : events) {
        if (event.time >= time && event.name == name)
            return event.time;
    }
    return time + 1000000000;
}

}

i32 main(i32 argc, char** argv)
{
    if (argc != 3) {
        std::fprintf(stderr, "usage: homm3_timing <folder> record|plain\n");
        return 2;
    }
    const std::filesystem::path folder = argv[1];
    std::filesystem::remove_all(folder);
    std::filesystem::create_directories(folder / "user");
    const std::string log = (folder / "log.txt").string();
    setenv("HOMM3_DATA", folder.string().c_str(), 1);
    setenv("HOMM3_USER_DATA", (folder / "user").string().c_str(), 1);
    setenv("HOMM3_FEEL_LOG", log.c_str(), 1);
    setenv("HOMM3_INPUT_RECORD", std::strcmp(argv[2], "record") == 0 ? "" : "off", 1);
    unsetenv("HOMM3_INPUT_REPLAY");
    unsetenv("HOMM3_AUDIO_RENDER");
    setenv("SDL_VIDEODRIVER", "dummy", 1);
    setenv("SDL_RENDER_DRIVER", "software", 1);
    setenv("SDL_AUDIODRIVER", "dummy", 1);
    if (!platform::host::startup())
        return 1;
    if (platform::host::virtualClock() != (std::strcmp(argv[2], "record") == 0)) {
        std::fprintf(stderr, "FAIL: the recording is not as asked\n");
        return 1;
    }
    platform::WindowSetup setup = {};
    setup.title = "timing";
    setup.procedure = answer;
    if (!platform::openWindow(setup))
        return 1;
    i32 windows = 0;
    SDL_Window** all = SDL_GetWindows(&windows);
    g_window = windows ? SDL_GetWindowID(all[0]) : 0;
    SDL_free(all);
    platform::ColorMasks masks;
    g_screen = platform::openScreen({}, &masks);
    g_picture = platform::createSurface(64, 64);
    const std::vector<u8> sound = wave();
    platform::SoundDevice device = platform::openSoundDevice();
    if (!device) {
        std::fprintf(stderr, "FAIL: no sound device\n");
        return 1;
    }
    g_sample = platform::allocateSample(device);
    platform::setSampleFile(g_sample, sound.data());

    std::vector<std::string> phases;
    pump(300);
    phases.push_back("at the start");
    clicks(20);
    for (i32 stall : { 50, 200, 1000, 5000 }) {
        SDL_Delay(static_cast<Uint32>(stall));
        phases.push_back("after a stall of " + std::to_string(stall) + " ms");
        // The first pump finds everything the stall left behind.
        pump(1);
        clicks(10);
    }
    g_then = Then::Sleep;
    phases.push_back("before the game sleeps");
    clicks(10);
    g_then = Then::Compute;
    phases.push_back("before the game computes");
    clicks(10);
    g_then = Then::Pump;
    clicks(60);
    phases.push_back("on the way");
    windowEvent(SDL_EVENT_WINDOW_FOCUS_LOST);
    windowEvent(SDL_EVENT_WINDOW_MINIMIZED);
    pump(1500);
    windowEvent(SDL_EVENT_WINDOW_RESTORED);
    windowEvent(SDL_EVENT_WINDOW_FOCUS_GAINED);
    phases.push_back("minimized and restored");
    clicks(10);
    phases.push_back("after a long run");
    clicks(20);
    i32 failures = movesAreOne() ? 0 : 1;
    platform::host::shutdown();

    std::vector<Event> events;
    std::ifstream file(log);
    for (std::string line; std::getline(file, line);) {
        std::istringstream words(line);
        Event event;
        std::uint32_t clock;
        std::string argument;
        words >> event.time >> clock >> event.name >> argument;
        if (event.name == "in")
            event.name += " " + argument;
        events.push_back(event);
    }
    std::printf("%-30s %10s %10s %10s   (medians, ms)\n", "", "message", "picture", "sound");
    for (std::size_t phase = 0; phase < g_clicks.size(); ++phase) {
        std::vector<double> message;
        std::vector<double> picture;
        std::vector<double> heard;
        for (i64 click : g_clicks[phase]) {
            const i64 read = after(events, click, "in left-down");
            const i64 drawn = after(events, read, "draw");
            const i64 started = after(events, read, "sound");
            message.push_back(static_cast<double>(read - click) / 1000);
            picture.push_back(static_cast<double>(after(events, drawn, "shown") - drawn) / 1000);
            heard.push_back(static_cast<double>(after(events, started, "mixed") - started) / 1000);
        }
        const double delays[3] = { median(message), median(picture), median(heard) };
        const double limits[3] = { kInput, kFrame, kBlock + kMargin };
        std::printf("%-30s %10.1f %10.1f %10.1f\n", phases[phase].c_str(), delays[0], delays[1],
                    delays[2]);
        for (i32 i = 0; i < 3; ++i) {
            if (delays[i] > limits[i]) {
                std::printf("FAIL: %.1f ms, allowed are %.1f\n", delays[i], limits[i]);
                ++failures;
            }
        }
    }
    return failures ? 1 : 0;
}
