// The gamepads of Linux and the Mac (src/Platform/Desktop/Gamepad.cpp) with
// SDL's virtual ones: what the game is given for each maker's buttons.
#include <SDL3/SDL.h>

#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "../../src/Platform/Hosted/System.h"
#include "../../src/Platform/Hosted/Window.h"
#include "Platform/Gestures.h"
#include "Platform/Pointer.h"

namespace {

using platform::Gamepad;
using platform::ReplayAction;
using Kind = ReplayAction::Kind;

i32 g_failures = 0;

void check(bool passed, const std::string& what)
{
    if (!passed) {
        std::fprintf(stderr, "FAIL: %s\n", what.c_str());
        ++g_failures;
    }
}

i32 g_x = 400;
i32 g_y = 300;
std::vector<std::string> g_given;
i32 g_scrolledX = 0;
i32 g_scrolledY = 0;
i32 g_zoomed = 0;

// As the game takes them (Hosted/Sdl3/Window.cpp).
void take(const ReplayAction& action)
{
    switch (action.kind) {
    case Kind::Gamepad:
        platform::gamepad = action.name == "leads" ? Gamepad::Leads
            : action.name == "rests"               ? Gamepad::Rests
                                                   : Gamepad::None;
        return;
    case Kind::KeyDown: g_given.push_back(action.name); return;
    case Kind::ScrollStart: g_given.push_back("scroll-start"); return;
    case Kind::Scroll:
        g_scrolledX += action.x;
        g_scrolledY += action.y;
        return;
    case Kind::ScrollEnd: g_given.push_back("scroll-end"); return;
    case Kind::Zoom: g_zoomed += action.steps; return;
    case Kind::LeftDown: g_given.push_back("left"); break;
    case Kind::RightDown: g_given.push_back("right"); break;
    case Kind::Move:
    case Kind::LeftUp:
    case Kind::RightUp: break;
    default: return;
    }
    g_x = action.x;
    g_y = action.y;
}

void pass(i32 milliseconds)
{
    const Uint64 end = SDL_GetTicks() + static_cast<Uint64>(milliseconds);
    do {
        platform::system::pollControls(g_x, g_y, take);
        SDL_Event event;
        while (SDL_PollEvent(&event)) {}
        SDL_Delay(2);
    } while (SDL_GetTicks() < end);
}

std::string given()
{
    std::string all;
    for (const std::string& one : g_given)
        all += (all.empty() ? "" : " ") + one;
    g_given.clear();
    return all;
}

struct Virtual {
    SDL_JoystickID id = 0;
    SDL_Joystick* device = nullptr;

    Virtual(const char* name, Uint16 vendor, Uint16 product)
    {
        SDL_VirtualJoystickDesc desc;
        SDL_INIT_INTERFACE(&desc);
        desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
        desc.naxes = SDL_GAMEPAD_AXIS_COUNT;
        desc.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
        SDL_VirtualJoystickTouchpadDesc touchpad = {};
        touchpad.nfingers = 2;
        desc.ntouchpads = vendor == 0x054c ? 1 : 0;
        desc.touchpads = &touchpad;
        desc.vendor_id = vendor;
        desc.product_id = product;
        desc.name = name;
        id = SDL_AttachVirtualJoystick(&desc);
        device = SDL_OpenJoystick(id);
        // Triggers rest at their lower end.
        axis(SDL_GAMEPAD_AXIS_LEFT_TRIGGER, -1);
        axis(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, -1);
        pass(20);
    }
    ~Virtual()
    {
        SDL_CloseJoystick(device);
        SDL_DetachVirtualJoystick(id);
        pass(20);
    }
    void button(SDL_GamepadButton which, bool down) { SDL_SetJoystickVirtualButton(device, which, down); }
    void axis(SDL_GamepadAxis which, float way)
    {
        SDL_SetJoystickVirtualAxis(device, which, static_cast<Sint16>(way * SDL_JOYSTICK_AXIS_MAX));
    }
    void finger(i32 which, bool down, float x, float y)
    {
        SDL_SetJoystickVirtualTouchpad(device, 0, which, down, x, y, down ? 1.0f : 0.0f);
    }
    // Two fingers, or one where both begin and end at the same place.
    void slide(SDL_FRect from, SDL_FRect to, bool two)
    {
        for (i32 step = 0; step <= 20; ++step) {
            const float part = static_cast<float>(step) / 20;
            finger(0, true, from.x + (to.x - from.x) * part, from.y + (to.y - from.y) * part);
            if (two)
                finger(1, true, from.w + (to.w - from.w) * part, from.h + (to.h - from.h) * part);
            pass(8);
        }
    }
    void fingersUp()
    {
        finger(0, false, 0, 0);
        finger(1, false, 0, 0);
        pass(20);
    }
    std::string press(SDL_GamepadButton which)
    {
        given();
        button(which, true);
        pass(20);
        button(which, false);
        pass(20);
        return given();
    }
};

void checkMaker(const char* name, Uint16 vendor, Uint16 product, bool useIsEast)
{
    Virtual pad(name, vendor, product);
    const std::string south = pad.press(SDL_GAMEPAD_BUTTON_SOUTH);
    const std::string east = pad.press(SDL_GAMEPAD_BUTTON_EAST);
    check(south == (useIsEast ? "Escape" : "left"), std::string(name) + ": the lower button gives " + south);
    check(east == (useIsEast ? "left" : "Escape"), std::string(name) + ": the right button gives " + east);
    platform::screenShown = [] { return platform::Screen::Battle; };
    check(pad.press(SDL_GAMEPAD_BUTTON_WEST) == "C", std::string(name) + ": the left button opens the spell book");
    platform::screenShown = [] { return platform::Screen::Map; };
    check(pad.press(SDL_GAMEPAD_BUTTON_BACK) == "V", std::string(name) + ": Select opens the world view");
    platform::screenShown = nullptr;
    check(pad.press(SDL_GAMEPAD_BUTTON_START) == "Return", std::string(name) + ": Start is Return");
    check(pad.press(SDL_GAMEPAD_BUTTON_DPAD_UP) == "Up", std::string(name) + ": the cross gives arrow keys");
}

void checkStates()
{
    pass(20);
    check(platform::gamepad == Gamepad::None, "no gamepad at first");
    {
        Virtual pad("Xbox", 0x045e, 0x02ea);
        check(platform::gamepad == Gamepad::Rests, "a gamepad that nobody used rests");
        pad.axis(SDL_GAMEPAD_AXIS_LEFTX, 0.05f);
        pass(40);
        check(platform::gamepad == Gamepad::Rests && g_x == 400, "a worn stick is not used");
        pad.axis(SDL_GAMEPAD_AXIS_LEFTX, 1);
        pass(100);
        pad.axis(SDL_GAMEPAD_AXIS_LEFTX, 0);
        pass(20);
        check(platform::gamepad == Gamepad::Leads && g_x > 420, "the left stick moves the pointer to the right");
        g_x = 100;
        pass(20);
        check(platform::gamepad == Gamepad::Rests, "a mouse takes the lead");
        check(g_x == 100, "a mouse keeps its place");

        given();
        pad.axis(SDL_GAMEPAD_AXIS_LEFT_TRIGGER, -0.2f);
        pass(20);
        check(given().empty(), "a trigger that hardly leans does nothing");
        pad.axis(SDL_GAMEPAD_AXIS_LEFT_TRIGGER, 0.4f);
        pass(20);
        pad.axis(SDL_GAMEPAD_AXIS_LEFT_TRIGGER, -0.2f);
        pass(20);
        pad.axis(SDL_GAMEPAD_AXIS_LEFT_TRIGGER, 0.4f);
        pass(20);
        check(given() == "right", "a trigger that is held on its way is one press");
        pad.axis(SDL_GAMEPAD_AXIS_LEFT_TRIGGER, -1);
        pass(20);

        Virtual second("PS5", 0x054c, 0x0ce6);
        check(second.press(SDL_GAMEPAD_BUTTON_EAST) == "Escape", "a second gamepad works too");
        check(pad.press(SDL_GAMEPAD_BUTTON_EAST) == "Escape", "and so does the first");
        second.button(SDL_GAMEPAD_BUTTON_DPAD_UP, true);
        pass(20);
    }
    check(platform::gamepad == Gamepad::None, "the gamepads are gone");
    given();
    pass(700);
    check(given().empty(), "a button of a gamepad that went is up");
}

void checkTouchpad()
{
    Virtual pad("PS5", 0x054c, 0x0ce6);
    given();
    g_x = 400;
    g_y = 300;
    pass(10);
    pad.slide({ 0.5f, 0.5f, 0, 0 }, { 0.505f, 0.5f, 0, 0 }, false);
    check(g_x == 400 && g_y == 300, "a thumb that rests moves nothing");
    pad.fingersUp();
    pad.slide({ 0.3f, 0.5f, 0, 0 }, { 0.6f, 0.5f, 0, 0 }, false);
    pad.fingersUp();
    check(g_x > 480 && std::abs(g_y - 300) <= 1, "a finger moves the pointer, to " + std::to_string(g_x));
    check(platform::gamepad == Gamepad::Leads, "a finger on the touchpad uses the gamepad");
    const i32 there = g_x;
    pad.slide({ 0.1f, 0.2f, 0, 0 }, { 0.1f, 0.2f, 0, 0 }, false);
    pad.fingersUp();
    check(g_x == there, "a finger that comes down elsewhere leaves the pointer");
    check(given().empty(), "one finger does not click");

    // A finger that slips a little while it presses.
    pad.slide({ 0.4f, 0.5f, 0, 0 }, { 0.5f, 0.5f, 0, 0 }, false);
    const i32 aimed = g_x;
    pad.button(SDL_GAMEPAD_BUTTON_TOUCHPAD, true);
    pad.slide({ 0.5f, 0.5f, 0, 0 }, { 0.51f, 0.5f, 0, 0 }, false);
    pad.button(SDL_GAMEPAD_BUTTON_TOUCHPAD, false);
    pass(20);
    check(given() == "left" && g_x == aimed, "a press on the touchpad clicks at the pointer");
    pad.fingersUp();
    g_x = there;
    pass(10);

    platform::screenShown = [] { return platform::Screen::Map; };
    platform::scrollsAt = [](i32, i32) { return true; };
    pad.slide({ 0.3f, 0.5f, 0.6f, 0.5f }, { 0.5f, 0.5f, 0.8f, 0.5f }, true);
    pass(200);
    pad.fingersUp();
    pass(100);
    check(g_scrolledX > 100 && std::abs(g_scrolledY) < 5 && g_zoomed == 0,
          "two fingers scroll the map, by " + std::to_string(g_scrolledX));
    check(given() == "scroll-start scroll-end", "a scroll begins and ends");
    check(g_x == there, "the pointer stays while two fingers scroll");

    g_scrolledX = 0;
    pad.slide({ 0.45f, 0.5f, 0.55f, 0.5f }, { 0.2f, 0.5f, 0.8f, 0.5f }, true);
    pad.fingersUp();
    check(g_zoomed > 0 && g_scrolledX == 0, "fingers that spread make the scale larger");
    g_zoomed = 0;
    pad.slide({ 0.2f, 0.5f, 0.8f, 0.5f }, { 0.45f, 0.5f, 0.55f, 0.5f }, true);
    // One finger is up first: the other does not move the pointer then.
    pad.finger(1, false, 0, 0);
    pass(10);
    pad.slide({ 0.45f, 0.5f, 0, 0 }, { 0.8f, 0.5f, 0, 0 }, false);
    pad.fingersUp();
    check(g_zoomed < 0, "fingers that close in make it smaller");
    check(g_x == there, "a finger that is left of two does nothing");
    check(given().empty(), "a pinch neither clicks nor scrolls");
    platform::screenShown = nullptr;
    platform::scrollsAt = nullptr;
}

}

i32 main()
{
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS)) {
        std::fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
        return 1;
    }
    // A person's own gamepad does not take part.
    SDL_SetHint(SDL_HINT_JOYSTICK_HIDAPI, "0");
    platform::system::startControls();
    checkStates();
    checkMaker("Xbox One", 0x045e, 0x02ea, false);
    checkMaker("PS4", 0x054c, 0x09cc, false);
    checkMaker("PS5", 0x054c, 0x0ce6, false);
    checkMaker("Switch Pro", 0x057e, 0x2009, true);
    checkTouchpad();
    if (g_failures == 0)
        std::puts("gamepad: passed");
    return g_failures ? 1 : 0;
}
