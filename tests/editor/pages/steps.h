// The steps of a *.steps file beside this one, played in the window of an
// editor on SDL's dummy screen. The browser's test (web/test/editor-test.mjs)
// plays the same files in the pages and compares what comes out.
//
//     key Ctrl+O               a key, by SDL's name for it
//     type Arrogance.h3m       letters, one after the other
//     point 300 200            the pointer in the window, 1200 by 900 pixels
//     click 300 200
//     double-click 300 200
//     drag 300 200 400 250
//     open Gem.h3c             a file of the player's computer, by File|Open
//     shot 1-new               a picture of the window
//
// A line is one step. The rest of a line behind "#" is a remark.
#ifndef HOMM3_TESTS_EDITOR_PAGES_STEPS_H
#define HOMM3_TESTS_EDITOR_PAGES_STEPS_H

#include "../../dialogs/Hand.h"

#include "Dialogs/Desktop.h"
#include "Platform/File.h"
#include "Platform/Folder.h"

#include <cstdio>
#include <exception>
#include <filesystem>
#include <fstream>
#include <functional>
#include <sstream>
#include <vector>

namespace steps {

enum { kWidth = 1200, kHeight = 900 };

// "Ctrl+O"
inline void pressKey(Hand& hand, const std::string& name)
{
    const size_t plus = name.rfind('+');
    const SDL_Keycode key = SDL_GetKeyFromName(name.substr(plus + 1).c_str());
    if (key == SDLK_UNKNOWN)
        throw std::runtime_error("SDL knows no key " + name);
    hand.key(key, plus == std::string::npos ? SDL_KMOD_NONE : SDL_KMOD_LCTRL);
}

inline SDL_FPoint readPoint(std::istream& words)
{
    SDL_FPoint point{};
    words >> point.x >> point.y;
    return point;
}

// Hands the steps of a line to the hand.
inline void take(Hand& hand, const std::string& line)
{
    std::istringstream words(line);
    std::string what;
    words >> what;
    if (what.empty())
        return;
    if (what == "point") {
        hand.then([&hand, at = readPoint(words)] { hand.point(at); });
        return;
    }
    if (what == "click" || what == "double-click") {
        const SDL_FPoint at = readPoint(words);
        hand.then([&hand, at] { hand.point(at); });
        hand.then([&hand, isDouble = what == "double-click"] {
            if (isDouble) {
                hand.doubleClick();
                return;
            }
            hand.button(true);
            hand.button(false);
        });
        return;
    }
    if (what == "drag") {
        const SDL_FPoint from = readPoint(words);
        const SDL_FPoint to = readPoint(words);
        hand.then([&hand, from] { hand.point(from); });
        hand.then([&hand] { hand.button(true); });
        hand.then([&hand, to] { hand.point(to); });
        hand.then([&hand] { hand.button(false); });
        return;
    }
    std::string rest;
    std::getline(words >> std::ws, rest);
    rest.erase(rest.find_last_not_of(' ') + 1);
    if (what == "key")
        hand.then([&hand, rest] { pressKey(hand, rest); });
    else if (what == "type")
        hand.then([&hand, rest] { hand.text(rest); });
    else if (what == "shot")
        hand.then([&hand, rest] { hand.save(rest.c_str()); });
    else if (what == "open") {
        // In the page it comes into the same folder.
        const std::string path = platform::playersFolder("Maps").bytes() + "/" + rest;
        hand.then([&hand] { pressKey(hand, "Ctrl+O"); });
        hand.then([&hand, path] { hand.text(path); });
        hand.then([&hand] { pressKey(hand, "Return"); });
    } else {
        throw std::runtime_error("no step " + line);
    }
}

// Plays a file from the start of the editor to its end, which closes the
// window: nothing may be unsaved then. run gets the desktop and shows the main
// window. The pictures go to a folder. The result is the program's status.
inline int play(const std::string& file, const std::string& pictures, const dialogs::Resources& resources,
                const std::function<void()>& run)
{
    try {
        std::filesystem::remove_all(pictures);
        std::filesystem::create_directories(pictures);
        const std::unique_ptr<dialogs::WindowPainter> window = openHiddenWindow("Editor", { kWidth, kHeight });
        Hand hand(*window, pictures);
        dialogs::Desktop desktop(hand, resources);
        std::ifstream lines(file);
        if (!lines)
            throw std::runtime_error("cannot read " + file);
        for (std::string line; std::getline(lines, line);)
            take(hand, line.substr(0, line.find('#')));
        hand.then([] {
            SDL_Event event{};
            event.type = SDL_EVENT_QUIT;
            SDL_PushEvent(&event);
        });
        run();
        if (!hand.isDone())
            throw std::runtime_error(std::to_string(hand.stepsLeft()) + " steps are left");
        return 0;
    } catch (const std::exception& error) {
        std::printf("FAILED: %s\n", error.what());
        return 1;
    }
}

}

#endif
