// The gamepads (src/Platform/Hosted/Gamepad.cpp and Controls.cpp) with SDL's
// virtual ones: what the game is given for each maker's buttons.
#include <SDL3/SDL.h>

#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "../../src/Platform/Hosted/Controls.h"
#include "Platform/Focus.h"
#include "Platform/Gamepad.h"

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
bool g_mouse = false;
std::vector<std::string> g_given;
i32 g_scrolledX = 0;
i32 g_scrolledY = 0;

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
    case Kind::FocusStart: g_given.push_back("focus-start"); return;
    case Kind::Scroll:
        g_scrolledX += action.columns;
        g_scrolledY += action.rows;
        return;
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
        // Where the pointer is drawn, which the test may move as a mouse does.
        platform::drawnPointer = { true, g_x, g_y };
        platform::controls::poll(g_mouse, take);
        g_mouse = false;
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

// Gamepads that come and go are looked for once a second.
const i32 kLooks = 1100;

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
        pass(kLooks);
    }
    ~Virtual()
    {
        SDL_CloseJoystick(device);
        SDL_DetachVirtualJoystick(id);
        pass(kLooks);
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
    platform::screenShown = []() PLATFORM_CALL { return platform::Screen::Battle; };
    check(pad.press(SDL_GAMEPAD_BUTTON_WEST) == "C", std::string(name) + ": the left button opens the spell book");
    platform::screenShown = []() PLATFORM_CALL { return platform::Screen::Map; };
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
        g_mouse = true;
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

    platform::screenShown = []() PLATFORM_CALL { return platform::Screen::Map; };
    platform::scrollStep = [](i32, i32) PLATFORM_CALL { return 32; };
    pad.slide({ 0.3f, 0.5f, 0.6f, 0.5f }, { 0.5f, 0.5f, 0.8f, 0.5f }, true);
    pad.fingersUp();
    check(g_scrolledX <= -3 && g_scrolledY == 0,
          "two fingers pull the map along, by " + std::to_string(g_scrolledX));
    check(given().empty(), "a scroll neither clicks nor gives keys");
    check(g_x == there, "the pointer stays while two fingers scroll");

    g_scrolledX = 0;
    pad.slide({ 0.2f, 0.5f, 0.8f, 0.5f }, { 0.4f, 0.5f, 0.6f, 0.5f }, true);
    // One finger is up first: the other does not move the pointer then.
    pad.finger(1, false, 0, 0);
    pass(10);
    pad.slide({ 0.4f, 0.5f, 0, 0 }, { 0.8f, 0.5f, 0, 0 }, false);
    pad.fingersUp();
    const std::string pinched = given();
    check(pinched.rfind("V", 0) == 0, "fingers that close in open the world view, not " + pinched);
    check(g_x == there && g_scrolledX == 0, "a pinch neither points nor scrolls");
    platform::screenShown = nullptr;
    platform::scrollStep = nullptr;
}

// The map's L, R and top button do one thing for a tap and another when held.
void checkMap()
{
    Virtual pad("Xbox", 0x045e, 0x02ea);
    platform::screenShown = []() PLATFORM_CALL { return platform::Screen::Map; };
    platform::selected = []() PLATFORM_CALL { return platform::Selected::Hero; };
    const auto hold = [&pad](SDL_GamepadButton which) {
        given();
        pad.button(which, true);
        pass(800);
        pad.button(which, false);
        pass(20);
        return given();
    };
    check(pad.press(SDL_GAMEPAD_BUTTON_LEFT_SHOULDER) == "H", "L goes to the next hero");
    check(hold(SDL_GAMEPAD_BUTTON_LEFT_SHOULDER) == "Return", "held, it opens the chosen one");
    check(pad.press(SDL_GAMEPAD_BUTTON_NORTH) == "K", "the upper button opens the overview");
    check(hold(SDL_GAMEPAD_BUTTON_NORTH) == "E", "held, it ends the turn, once");
    check(pad.press(SDL_GAMEPAD_BUTTON_EAST).empty(), "Back does nothing on the map");

    platform::scrollStep = [](i32, i32) PLATFORM_CALL { return 32; };
    g_scrolledX = g_scrolledY = 0;
    const i32 there = g_x;
    pad.axis(SDL_GAMEPAD_AXIS_RIGHTX, 1);
    pad.axis(SDL_GAMEPAD_AXIS_RIGHTY, 0.1f);
    pass(300);
    pad.axis(SDL_GAMEPAD_AXIS_RIGHTX, 0);
    pad.axis(SDL_GAMEPAD_AXIS_RIGHTY, 0);
    pass(20);
    check(g_scrolledX >= 3 && g_scrolledY == 0 && g_x == there,
          "the right stick scrolls straight, by " + std::to_string(g_scrolledX));
    platform::scrollStep = nullptr;
    platform::selected = nullptr;

    platform::screenShown = []() PLATFORM_CALL { return platform::Screen::Other; };
    platform::focusOffered = []() PLATFORM_CALL { return true; };
    check(pad.press(SDL_GAMEPAD_BUTTON_DPAD_DOWN) == "focus-start", "the cross gives a window a focus");
    platform::focusOffered = nullptr;
    platform::screenShown = nullptr;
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
    if (!platform::controls::startDevices()) {
        std::fprintf(stderr, "no gamepads: %s\n", SDL_GetError());
        return 1;
    }
    platform::controls::start();
    checkStates();
    checkMaker("Xbox One", 0x045e, 0x02ea, false);
    checkMaker("PS4", 0x054c, 0x09cc, false);
    checkMaker("PS5", 0x054c, 0x0ce6, false);
    checkMaker("Switch Pro", 0x057e, 0x2009, true);
    checkTouchpad();
    checkMap();
    if (g_failures == 0)
        std::puts("gamepad: passed");
    return g_failures ? 1 : 0;
}
