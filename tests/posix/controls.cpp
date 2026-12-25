// The Switch's controls (src/Platform/Switch/Controls.cpp) with devices of
// the test's own: what the game is given for each button, stick and finger.
#include <switch.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "../../src/Platform/Switch/Controls.h"
#include "../../src/Platform/Hosted/Window.h"
#include "Platform/Gestures.h"
#include "Platform/ScreenKeyboard.h"
#include "Platform/Pointer.h"

FakeDevices g_devices;

// The window of these tests fills the panel.
namespace platform::window {
i32 margin() { return 132; }
i32 width() { return 1064; }
}

namespace {

using platform::ReplayAction;
using Kind = ReplayAction::Kind;

const i32 kMargin = 132;
const i32 kStep = 4;  // milliseconds between two readings

i32 g_failures = 0;

void check(bool passed, const std::string& what)
{
    if (!passed) {
        std::fprintf(stderr, "FAIL: %s\n", what.c_str());
        ++g_failures;
    }
}

// Where the game has its pointer, in its own pixels.
i32 g_x = 400;
i32 g_y = 300;
std::vector<ReplayAction> g_given;

void pass(i32 milliseconds)
{
    for (i32 gone = 0; gone < milliseconds; gone += kStep) {
        g_devices.nanoseconds += kStep * 1000000ull;
        platform::console::pollControls(g_x + kMargin, g_y, [](const ReplayAction& given) {
            g_given.push_back(given);
            switch (given.kind) {
            case Kind::Move:
            case Kind::LeftDown:
            case Kind::LeftUp:
            case Kind::RightDown:
            case Kind::RightUp:
                g_x = given.x - kMargin;
                g_y = given.y;
                break;
            default:
                break;
            }
        });
    }
}

const char* nameOf(Kind kind)
{
    switch (kind) {
    case Kind::LeftDown: return "left-down";
    case Kind::LeftUp: return "left-up";
    case Kind::RightDown: return "right-down";
    case Kind::RightUp: return "right-up";
    case Kind::KeyDown: return "down";
    case Kind::KeyUp: return "up";
    case Kind::ScrollStart: return "scroll-start";
    case Kind::Scroll: return "scroll";
    case Kind::ScrollEnd: return "scroll-end";
    case Kind::Zoom: return "zoom";
    case Kind::Scale: return "scale";
    default: return "other";
    }
}

// What was given since the last call, without the pointer's moves and with
// scrolls in a row as one.
std::string given()
{
    std::string all;
    std::string last;
    for (const ReplayAction& action : g_given) {
        if (action.kind == Kind::Move)
            continue;
        std::string name = nameOf(action.kind);
        if (action.kind == Kind::KeyDown || action.kind == Kind::KeyUp)
            name += " " + action.name;
        if (name == "scroll" && last == "scroll")
            continue;
        last = name;
        all += (all.empty() ? "" : ", ") + name;
    }
    g_given.clear();
    return all;
}

void expect(const std::string& wanted, const std::string& what)
{
    const std::string got = given();
    check(got == wanted, what + ": expected \"" + wanted + "\", got \"" + got + "\"");
}

// Sums the scrolls given since the last call and forgets them.
struct Way {
    i32 x = 0;
    i32 y = 0;
};
Way scrolled()
{
    Way way;
    for (const ReplayAction& action : g_given) {
        if (action.kind == Kind::Scroll) {
            way.x += action.x;
            way.y += action.y;
        }
    }
    g_given.clear();
    return way;
}

// The touch screen has 1280x720 points for a picture of 1064x600, which
// leaves 1.6 points free on each side.
void touch(i32 finger, float x, float y)
{
    g_devices.touch.touches[finger].x = static_cast<u32>((x + kMargin) * 1.2f + 1.6f);
    g_devices.touch.touches[finger].y = static_cast<u32>(y * 1.2f);
    if (g_devices.touch.count <= finger)
        g_devices.touch.count = finger + 1;
}

void fingersUp() { g_devices.touch.count = 0; }

void drag(float fromX, float fromY, float toX, float toY, i32 milliseconds)
{
    for (i32 gone = 0; gone <= milliseconds; gone += 8) {
        const float part = static_cast<float>(gone) / static_cast<float>(milliseconds);
        touch(0, fromX + (toX - fromX) * part, fromY + (toY - fromY) * part);
        pass(8);
    }
}

// Lets everything end that a test before began.
void rest(i32 x = 400, i32 y = 300)
{
    g_devices.buttons = 0;
    g_devices.sticks[0] = g_devices.sticks[1] = {};
    fingersUp();
    pass(3000);
    g_x = x;
    g_y = y;
    pass(kStep);
    g_given.clear();
}

void checkButtons()
{
    const struct {
        u64 button;
        const char* name;
        const char* wanted;
    } kButtons[] = {
        { HidNpadButton_A, "A", "left-down, left-up" },
        { HidNpadButton_ZR, "ZR", "left-down, left-up" },
        { HidNpadButton_X, "X", "" },
        { HidNpadButton_ZL, "ZL", "right-down, right-up" },
        { HidNpadButton_B, "B", "down Escape, up Escape" },
        { HidNpadButton_Plus, "Plus", "down Return, up Return" },
        { HidNpadButton_Y, "Y", "" },
        { HidNpadButton_L, "L", "" },
        { HidNpadButton_R, "R", "" },
        { HidNpadButton_Left, "Left", "down Left, up Left" },
        { HidNpadButton_Up, "Up", "down Up, up Up" },
        { HidNpadButton_Right, "Right", "down Right, up Right" },
        { HidNpadButton_Down, "Down", "down Down, up Down" },
        { HidNpadButton_StickL, "left stick", "down Backspace, up Backspace" },
        { HidNpadButton_StickR, "right stick", "down Tab, up Tab" },
        { HidNpadButton_Minus, "Minus", "down F12, up F12" },
    };
    for (const auto& button : kButtons) {
        rest();
        g_devices.buttons = button.button;
        pass(40);
        g_devices.buttons = 0;
        pass(40);
        expect(button.wanted, std::string("button ") + button.name);
    }

    rest();
    g_devices.buttons = HidNpadButton_Right;
    pass(480);
    expect("down Right", "a held arrow before it repeats");
    pass(520);
    i32 repeats = 0;
    for (const ReplayAction& action : g_given)
        repeats += action.kind == Kind::KeyDown;
    check(repeats >= 13 && repeats <= 16,
          "a held arrow repeats about 30 times a second, got " + std::to_string(repeats));
    g_given.clear();
    g_devices.buttons = 0;
    pass(200);
    expect("up Right", "a held arrow ends");
}

platform::Screen g_screen = platform::Screen::Other;

void checkScreens()
{
    using platform::Screen;
    platform::screenShown = [] { return g_screen; };
    const auto press = [](u64 button, i32 milliseconds) {
        g_devices.buttons = button;
        pass(milliseconds);
        g_devices.buttons = 0;
        pass(40);
    };
    const struct {
        Screen screen;
        u64 button;
        const char* wanted;
    } kButtons[] = {
        { Screen::Map, HidNpadButton_ZR, "down M, up M" },
        { Screen::Map, HidNpadButton_B, "" },
        { Screen::WorldView, HidNpadButton_B, "down Escape, up Escape" },
        { Screen::Battle, HidNpadButton_B, "down Escape, up Escape" },
        { Screen::Map, HidNpadButton_ZL, "right-down, right-up" },
        { Screen::Map, HidNpadButton_L, "down H, up H" },
        { Screen::Map, HidNpadButton_R, "down T, up T" },
        { Screen::Map, HidNpadButton_Plus, "down O, up O" },
        { Screen::Map, HidNpadButton_Minus, "down V, up V" },
        { Screen::Map, HidNpadButton_Y, "down C, up C" },
        { Screen::Battle, HidNpadButton_Y, "down C, up C" },
        { Screen::Spellbook, HidNpadButton_Y, "down Escape, up Escape" },
        { Screen::Overview, HidNpadButton_X, "down Escape, up Escape" },
        { Screen::Overview, HidNpadButton_L, "down H, up H" },
        { Screen::Overview, HidNpadButton_R, "down T, up T" },
        { Screen::Town, HidNpadButton_L, "down H, up H" },
        { Screen::Town, HidNpadButton_R, "down T, up T" },
        { Screen::Hero, HidNpadButton_L, "down PageUp, up PageUp" },
        { Screen::Hero, HidNpadButton_R, "down PageDown, up PageDown" },
        { Screen::WorldView, HidNpadButton_ZR, "left-down, left-up" },
        { Screen::WorldView, HidNpadButton_Minus, "down Escape, up Escape" },
        { Screen::WorldView, HidNpadButton_Plus, "down P, up P" },
        { Screen::WorldView, HidNpadButton_Y, "down U, up U" },
        { Screen::WorldView, HidNpadButton_L, "scale" },
        { Screen::WorldView, HidNpadButton_R, "scale" },
        { Screen::Map, HidNpadButton_StickL, "down Space, up Space" },
        { Screen::Saves, HidNpadButton_X, "down Delete, up Delete" },
        { Screen::Saves, HidNpadButton_StickL, "down Backspace, up Backspace" },
        { Screen::Battle, HidNpadButton_L, "down W, up W" },
        { Screen::Battle, HidNpadButton_R, "down D, up D" },
        { Screen::Battle, HidNpadButton_ZR, "left-down, left-up" },
        { Screen::Battle, HidNpadButton_Plus, "down O, up O" },
        { Screen::Options, HidNpadButton_Plus, "down Escape, up Escape" },
        { Screen::Options, HidNpadButton_B, "down Escape, up Escape" },
        { Screen::Other, HidNpadButton_Plus, "down Return, up Return" },
        { Screen::Other, HidNpadButton_ZR, "left-down, left-up" },
    };
    for (const auto& button : kButtons) {
        g_screen = button.screen;
        rest();
        press(button.button, 40);
        expect(button.wanted, "screen " + std::to_string(static_cast<i32>(button.screen)));
    }

    // Another screen opens while the button is down.
    g_screen = Screen::Map;
    rest();
    g_devices.buttons = HidNpadButton_Minus;
    pass(40);
    g_screen = Screen::WorldView;
    press(0, 40);
    expect("down V, up V", "a key is released as it was pressed");

    // Held, it visits once.
    g_screen = Screen::Map;
    rest();
    press(HidNpadButton_StickL, 2000);
    expect("down Space, up Space", "a held left stick visits once");

    // The map opens while Backspace is down.
    g_screen = Screen::Other;
    rest();
    g_devices.buttons = HidNpadButton_StickL;
    pass(40);
    g_screen = Screen::Map;
    press(0, 40);
    expect("down Backspace, up Backspace", "Backspace is released on another screen");

    // X ends the turn once, after a while, and only on the map.
    g_screen = Screen::Map;
    rest();
    press(HidNpadButton_X, 400);
    expect("down K, up K", "a short X opens the kingdom overview");
    press(HidNpadButton_X, 2000);
    expect("down E, up E", "a held X ends the turn once");
    g_screen = Screen::Battle;
    rest();
    g_devices.buttons = HidNpadButton_X;
    pass(300);
    g_screen = Screen::Map;
    press(HidNpadButton_X, 2000);
    expect("", "a press from another screen ends no turn");

    // The X that closes the overview does not open it again.
    g_screen = Screen::Overview;
    rest();
    g_devices.buttons = HidNpadButton_X;
    pass(40);
    g_screen = Screen::Map;
    press(0, 40);
    expect("down Escape, up Escape", "X closes the kingdom overview for good");

    // L and R open the hero and the town when they are held.
    static platform::Selected chosen;
    static bool heroCanMove;
    platform::selected = [] {
        for (const ReplayAction& action : g_given) {
            if (action.kind == Kind::KeyUp && action.name == "T")
                chosen = platform::Selected::Town;
            if (action.kind == Kind::KeyUp && action.name == "H" && heroCanMove)
                chosen = platform::Selected::Hero;
        }
        return chosen;
    };
    const struct {
        platform::Selected chosen;
        bool heroCanMove;
        u64 button;
        i32 milliseconds;
        const char* wanted;
    } kHeld[] = {
        { platform::Selected::Town, true, HidNpadButton_R, 200, "down T, up T" },
        { platform::Selected::Town, true, HidNpadButton_R, 2000, "down Return, up Return" },
        { platform::Selected::Hero, true, HidNpadButton_R, 2000, "down T, up T, down Return, up Return" },
        { platform::Selected::Hero, true, HidNpadButton_L, 2000, "down Return, up Return" },
        { platform::Selected::Town, true, HidNpadButton_L, 2000, "down H, up H, down Return, up Return" },
        { platform::Selected::Town, false, HidNpadButton_L, 2000, "down H, up H" },
    };
    for (const auto& held : kHeld) {
        g_screen = Screen::Map;
        rest();
        chosen = held.chosen;
        heroCanMove = held.heroCanMove;
        press(held.button, held.milliseconds);
        expect(held.wanted, "L or R held on the map");
    }
    rest();
    g_devices.buttons = HidNpadButton_R;
    pass(100);
    g_screen = Screen::Other;
    pass(1000);
    press(0, 40);
    expect("", "what opened meanwhile gets nothing of a held R");
    g_screen = Screen::Map;
    platform::selected = nullptr;

    // The right stick shows what lies its way; the pointer stays.
    rest();
    g_devices.sticks[1] = { JOYSTICK_MAX, JOYSTICK_MAX };
    pass(500);
    const Way way = scrolled();
    check(way.x < -200 && way.y > 200, "the right stick moves the map");
    check(g_x == 400 && g_y == 300, "the pointer stays while the map moves");
    g_devices.sticks[1] = {};
    pass(40);
    expect("scroll-end", "the map stops with the stick");
    rest();
    g_devices.sticks[1] = { JOYSTICK_MAX * 9 / 10, JOYSTICK_MAX / 6 };
    pass(500);
    const Way straight = scrolled();
    check(straight.x < -200 && straight.y == 0, "a stick that is nearly level moves the map level");
    g_devices.sticks[1] = {};
    pass(40);
    given();
    // The cross moves the world view, and slants with two of its buttons.
    g_screen = Screen::WorldView;
    rest();
    g_devices.buttons = HidNpadButton_Right | HidNpadButton_Down;
    pass(500);
    const Way slanted = scrolled();
    check(slanted.x < -200 && slanted.y == slanted.x, "the cross moves the world view");
    g_devices.buttons = 0;
    pass(40);
    expect("scroll-end", "the world view stops with the cross");
    // In other windows it scrolls the list, wherever the pointer is.
    g_screen = Screen::Other;
    rest();
    static bool listThere;
    platform::listPlace = [](i32& x, i32& y) {
        x = 350;
        y = 200;
        return listThere;
    };
    for (bool there : { false, true }) {
        listThere = there;
        rest();
        g_devices.sticks[1] = { 0, -JOYSTICK_MAX };
        pass(500);
        if (there) {
            check(!g_given.empty() && g_given[0].x == 350 + kMargin && g_given[0].y == 200,
                  "the right stick scrolls at the list");
            check(scrolled().y < -100, "the right stick shows further rows");
        }
        g_devices.sticks[1] = {};
        pass(40);
        expect(there ? "scroll-end" : "", "a list stops with the stick");
    }
    platform::listPlace = nullptr;
    g_screen = Screen::Battle;
    rest();
    g_devices.sticks[1] = { JOYSTICK_MAX, 0 };
    pass(200);
    expect("", "in battle nothing scrolls");
    g_devices.sticks[1] = {};
    platform::screenShown = nullptr;
}

// The buttons of a message that is open, from x = 200 for 60 pixels.
bool g_message = false;
i32 g_targetWidth = 0;

platform::PointerSpot spotAt(i32 x, i32)
{
    platform::PointerSpot spot;
    if (x >= 200 && x < 200 + g_targetWidth)
        spot.target = 1;
    spot.confirms = g_message && !spot.target;
    return spot;
}

void checkMessages()
{
    platform::pointerSpot = spotAt;
    const auto press = [](u64 button) {
        g_devices.buttons = button;
        pass(40);
        g_devices.buttons = 0;
        pass(40);
    };
    g_targetWidth = 60;
    g_message = true;
    rest(400);
    press(HidNpadButton_A);
    expect("down Return, up Return", "A beside a message's buttons");
    press(HidNpadButton_ZR);
    expect("left-down, left-up", "ZR beside a message's buttons");
    rest(220);
    press(HidNpadButton_A);
    expect("left-down, left-up", "A on a message's button");
    rest(400);
    g_devices.buttons = HidNpadButton_A;
    pass(40);
    g_message = false;
    g_devices.buttons = 0;
    pass(40);
    expect("down Return, up Return", "the message goes while A is held");
    g_targetWidth = 0;
    platform::pointerSpot = nullptr;
}

// A window with a focus: three lines at x = 300 and a list that takes the
// arrow keys at x = 500. Left and right of a line choose with a click.
bool g_menu = false;
i32 g_opened = 0;

platform::FocusStep stepFrom(i32 x, i32 y, i32 dx, i32 dy)
{
    platform::FocusStep step;
    step.taken = g_menu;
    step.key = x == 500;
    step.click = dx != 0 && !step.key;
    step.x = step.key ? 500 : dx ? 300 + 50 * dx : 300;
    step.y = dy ? std::clamp(y + 100 * dy, 100, 300) : y;
    return step;
}

platform::FocusStep openedAt(i32, i32)
{
    platform::FocusStep step;
    step.taken = g_opened > 0;
    if (g_opened > 0)
        --g_opened;
    step.x = 300;
    step.y = 200;
    return step;
}

platform::FocusFrame menuFrame()
{
    platform::FocusFrame frame;
    frame.exists = g_menu;
    return frame;
}

bool drawnAt(i32 x, i32 y)
{
    if (platform::drawnPointer.held)
        return platform::drawnPointer.x == x && platform::drawnPointer.y == y;
    return g_x == x && g_y == y;
}

void checkFocus()
{
    platform::focusStep = stepFrom;
    platform::keepFocus = openedAt;
    platform::focusFrame = menuFrame;
    const auto press = [](u64 button, i32 time) {
        g_devices.buttons = button;
        pass(time);
        g_devices.buttons = 0;
        pass(40);
    };
    g_menu = true;
    rest(300, 100);
    press(HidNpadButton_A, 40);
    expect("left-down, left-up", "A while the pointer leads");
    check(g_x == 300 && g_y == 100, "A clicks at the pointer while that leads");
    press(HidNpadButton_Down, 40);
    expect("", "the cross in a menu gives no key and no click");
    check(g_x == 300 && g_y == 200, "the cross goes to the next line of a menu");
    check(platform::focusLeads, "the focus leads after the cross");
    check(drawnAt(300, 100), "the cross leaves the drawn pointer alone");
    press(HidNpadButton_Up, 40);
    check(g_y == 100, "the cross goes back up");
    press(HidNpadButton_Down, 600);
    check(g_y == 300, "a held cross goes on through the menu");
    given();
    press(HidNpadButton_A, 40);
    expect("left-down, left-up", "A on the focus");
    check(g_x == 300 && g_y == 300, "A clicks the focus");
    check(drawnAt(300, 100), "A leaves the drawn pointer alone");
    pass(1000);
    check(g_y == 300, "the mouse stays with the focus");
    press(HidNpadButton_ZL, 40);
    expect("right-down, right-up", "ZL on the focus");
    check(g_y == 300, "X tells about the focus");

    g_opened = 1;
    pass(40);
    check(g_x == 300 && g_y == 200, "a window that opens has a focus");
    press(HidNpadButton_ZR, 40);
    expect("left-down, left-up", "ZR while the focus leads");
    check(!platform::focusLeads && g_x == 300 && g_y == 100, "ZR clicks at the drawn pointer");

    press(HidNpadButton_Down, 40);
    g_devices.sticks[0].x = JOYSTICK_MAX;
    pass(100);
    g_devices.sticks[0] = {};
    pass(40);
    check(!platform::focusLeads, "a stick gives the lead to the pointer");

    // Worn sticks do not come back to the middle.
    rest(300, 100);
    g_devices.sticks[0] = { JOYSTICK_MAX / 5, 0 };
    g_devices.sticks[1] = { 0, JOYSTICK_MAX / 5 };
    pass(2000);
    check(g_x == 300 && given().empty(), "worn sticks move nothing");
    for (i32 lean : { JOYSTICK_MAX / 5, JOYSTICK_MAX * 28 / 100 }) {
        g_devices.sticks[0] = {};
        pass(40);
        press(HidNpadButton_Down, 40);
        g_devices.sticks[0] = { lean, 0 };
        pass(1000);
        check(platform::focusLeads && g_x == 300, "a stick that hardly leans leaves the lead to the cross");
    }
    g_devices.sticks[0] = {};
    g_devices.sticks[1] = {};
    // As far to the right as the stick before.
    rest(320, 100);

    // So does the right stick, but only where it scrolls something.
    static bool listThere;
    platform::listPlace = [](i32& x, i32& y) {
        x = 350;
        y = 200;
        return listThere;
    };
    for (bool there : { false, true }) {
        listThere = there;
        g_devices.sticks[1] = {};
        pass(40);
        press(HidNpadButton_Down, 40);
        check(platform::focusLeads, "the cross leads before the list scrolls");
        g_devices.sticks[1] = { 0, -JOYSTICK_MAX };
        pass(40);
        check(platform::focusLeads != there, "the frame goes when the right stick scrolls a list");
        check(platform::drawnPointer.held != there, "the mouse is back at the pointer when a list scrolls");
    }
    g_devices.sticks[1] = {};
    pass(40);
    platform::listPlace = nullptr;
    check(g_x > 300 && g_y == 100, "a stick moves the pointer on from its own place");
    given();
    const i32 away = g_x;
    press(HidNpadButton_A, 40);
    check(g_x == away, "A clicks at the pointer again after the stick");
    g_opened = 1;
    pass(40);
    check(g_x == away, "a window that opens leaves a pointer that leads");
    g_opened = 0;

    rest(300, 100);
    press(HidNpadButton_Right, 40);
    expect("left-down, left-up", "the cross chooses with a click");
    check(g_x == 350, "the click is at what is chosen");
    rest(500, 100);
    press(HidNpadButton_Down, 40);
    expect("down Down, up Down", "a list gets the arrow key");

    // A closes the window, over a map that the player had pointed at.
    rest(700, 150);
    press(HidNpadButton_Down, 40);
    g_devices.buttons = HidNpadButton_A;
    pass(40);
    g_menu = false;
    pass(40);
    check(g_x == 300, "the mouse stays until A is up");
    g_devices.buttons = 0;
    pass(40);
    check(g_x == 700 && g_y == 150 && !platform::drawnPointer.held,
          "the mouse is back at the pointer when no window has a focus");
    g_menu = true;

    // A finger takes the lead and leaves the pointer alone too.
    rest(700, 150);
    press(HidNpadButton_Down, 40);
    touch(0, 100, 400);
    pass(60);
    fingersUp();
    pass(400);
    check(!platform::focusLeads && g_x == 700 && g_y == 150, "a tap ends the focus");

    // The menu closes while the cross is down.
    rest(300, 100);
    g_devices.buttons = HidNpadButton_Down;
    pass(40);
    g_menu = false;
    pass(1000);
    g_devices.buttons = 0;
    pass(40);
    expect("", "the rest of a press is not for the next window");
    press(HidNpadButton_Down, 40);
    expect("down Down, up Down", "without a menu the cross is the arrow keys");
    platform::focusStep = nullptr;
    platform::keepFocus = nullptr;
    platform::focusFrame = nullptr;
    platform::focusLeads = false;
}

// Milliseconds the left stick, all the way over, takes from 140 to 260.
i32 timeAcross()
{
    rest(140);
    g_devices.sticks[0] = { JOYSTICK_MAX, 0 };
    i32 time = 0;
    while (g_x < 260 && time < 5000) {
        pass(kStep);
        time += kStep;
    }
    g_devices.sticks[0] = {};
    return time;
}

void checkSticks()
{
    const auto speed = [](i32 stick, float part) {
        rest(0);
        g_devices.sticks[stick] = { static_cast<s32>(part * JOYSTICK_MAX), 0 };
        pass(500);
        return g_x * 2;
    };
    check(speed(0, 0.1f) == 0, "a stick that hardly leans moves nothing");
    const i32 begins = speed(0, 1.0f);
    check(begins > 600 && begins < 900, "the left stick begins at a middle speed: " + std::to_string(begins));
    const i32 before = g_x;
    pass(300);
    check(g_x - before > 300, "held all the way over it gets faster");
    check(speed(0, 0.5f) < 200, "half the way is far less than half the speed");
    check(speed(1, 1.0f) == 0, "the right stick does not move the pointer");

    // An enemy whose middle is at 500, 300.
    platform::aimAttack = [](i32 x, i32 y, float dx, float dy) {
        platform::Aim aim;
        aim.taken = std::abs(x - 500) < 22 && std::abs(y - 300) < 21;
        aim.x = 500 + (dx > 0 ? 13 : dx < 0 ? -13 : 0);
        aim.y = 300 + (dy > 0 ? 13 : dy < 0 ? -13 : 0);
        return aim;
    };
    rest(490, 300);
    g_devices.sticks[1] = { JOYSTICK_MAX, JOYSTICK_MAX };
    pass(kStep);
    check(g_x == 513 && g_y == 287, "the right stick chooses the upper right side of an enemy");
    g_devices.sticks[1] = { -JOYSTICK_MAX / 4, 0 };
    pass(kStep);
    check(g_x == 513, "a stick on its way back keeps the side");
    rest(700, 300);
    g_devices.sticks[1] = { JOYSTICK_MAX, 0 };
    pass(200);
    check(g_x == 700, "off the enemy the right stick does nothing");
    g_devices.sticks[1] = {};
    platform::aimAttack = nullptr;

    platform::pointerSpot = spotAt;
    const i32 plain = timeAcross();
    g_targetWidth = 60;
    const i32 braked = timeAcross();
    check(braked > plain + 40, "the pointer brakes at a button: " + std::to_string(plain)
              + " ms without, " + std::to_string(braked) + " ms with it");
    // The game moves a mouse's pointer itself; nothing may hold that back.
    rest(190);
    for (i32 moved = 0; moved < 6; ++moved) {
        g_x += 10;
        pass(kStep);
    }
    check(g_x == 250 && g_given.empty(), "a mouse does not brake");
    g_targetWidth = 0;
    platform::pointerSpot = nullptr;
}

bool g_scrollable = true;

void checkTouch()
{
    platform::scrollsAt = [](i32, i32) { return g_scrollable; };

    rest(250, 250);
    touch(0, 700, 100);
    pass(60);
    fingersUp();
    pass(40);
    Way at;
    for (const ReplayAction& action : g_given) {
        if (action.kind == Kind::LeftDown)
            at = { action.x - kMargin, action.y };
    }
    check(std::abs(at.x - 700) <= 1 && std::abs(at.y - 100) <= 1, "a tap clicks where the finger is");
    expect("left-down, left-up", "a tap");
    check(platform::drawnPointer.held && platform::drawnPointer.x == 250
              && platform::drawnPointer.y == 250,
          "the drawn pointer stays where it was");
    pass(400);
    check(g_x == 250 && g_y == 250 && !platform::drawnPointer.held,
          "the pointer is back after a tap");

    rest(250, 250);
    touch(0, 700, 100);
    pass(60);
    fingersUp();
    pass(20);
    g_x = 500;
    g_y = 400;
    pass(400);
    check(g_x == 500 && g_y == 400, "a mouse that moves after a tap keeps its place");

    rest();
    touch(0, 700, 100);
    pass(360);
    expect("", "a finger that rests, before its time");
    pass(100);
    fingersUp();
    pass(40);
    expect("right-down, right-up", "a finger that rests");
}

void checkScrolling()
{
    // Slowly, and still at the end: the map goes as far as the finger. The
    // game's pointer stays, and with it what the game tells about.
    rest(250, 250);
    touch(0, 500, 300);
    pass(100);
    check(g_x == 250 && g_y == 250, "a finger that is only down does not move the pointer");
    drag(500, 300, 300, 200, 400);
    check(g_x == 250 && g_y == 250, "a scroll does not move the pointer");
    pass(200);
    fingersUp();
    pass(400);
    std::vector<ReplayAction> all = g_given;
    Way way = scrolled();
    check(std::abs(way.x + 200) <= 1 && std::abs(way.y + 100) <= 1,
          "a scroll goes as far as the finger, got " + std::to_string(way.x) + ","
              + std::to_string(way.y));
    g_given = all;
    expect("scroll-start, scroll, scroll-end", "a scroll");

    // Soon after a tap the pointer is still there, and comes back first.
    rest(250, 250);
    touch(0, 700, 100);
    pass(40);
    fingersUp();
    pass(40);
    check(g_x != 250, "the pointer is at the tap");
    drag(500, 300, 300, 300, 200);
    check(g_x == 250 && g_y == 250, "a scroll brings the pointer back from a tap");
    fingersUp();

    // Let go in motion it runs on, and out.
    rest();
    drag(500, 300, 300, 300, 100);
    scrolled();
    fingersUp();
    pass(100);
    way = scrolled();
    check(way.x < -30 && way.y == 0, "a scroll runs on, got " + std::to_string(way.x));
    pass(3000);
    expect("scroll, scroll-end", "a scroll runs out");
    pass(500);
    expect("", "nothing moves after that");

    // A tap stops it.
    rest();
    drag(500, 300, 300, 300, 100);
    fingersUp();
    pass(40);
    g_given.clear();
    touch(0, 500, 300);
    pass(40);
    fingersUp();
    pass(40);
    const std::string stopped = given();
    check(stopped.find("scroll-end") != std::string::npos, "a finger stops a scroll that runs on");
    pass(500);
    expect("", "it stays stopped");

    // Two fingers.
    const auto pinch = [](float from, float to) {
        rest();
        touch(0, 300, 300);
        touch(1, 300 + from, 300);
        pass(40);
        for (i32 step = 1; step <= 10; ++step) {
            touch(1, 300 + from + (to - from) * static_cast<float>(step) / 10, 300);
            pass(16);
        }
        fingersUp();
        pass(300);
        i32 steps = 0;
        for (const ReplayAction& action : g_given)
            steps += action.kind == Kind::Zoom ? action.steps : 0;
        check(given().find("left") == std::string::npos, "two fingers do not click");
        return steps;
    };
    check(pinch(100, 300) > 0, "fingers that spread make the scale larger");
    check(pinch(300, 100) < 0, "fingers that close in make it smaller");

    // Where nothing scrolls, a finger holds the left button.
    g_scrollable = false;
    rest();
    drag(300, 300, 400, 300, 100);
    fingersUp();
    pass(40);
    expect("left-down, left-up", "a drag where nothing scrolls");
    g_scrollable = true;
}

void checkKeyboard()
{
    rest();
    std::u32string text = U"N\u00e9w";
    g_devices.typed = "H\xc3\xa9ro \xe2\x82\xac";
    check(platform::console::editText(text, 20) && text == U"H\u00e9ro \u20ac", "the edited text comes back");
    check(g_devices.initial == "N\xc3\xa9w", "the keyboard opens with the text");
    text = U"abc";
    g_devices.cancelled = true;
    check(!platform::console::editText(text, 20) && text == U"abc", "cancelling keeps the text");
    g_devices.cancelled = false;

    // Plus closes the keyboard; the game does not see it.
    rest();
    g_devices.whileOpen = [] { g_devices.buttons = HidNpadButton_Plus; };
    platform::console::editText(text, 20);
    g_devices.whileOpen = nullptr;
    pass(40);
    g_devices.buttons = 0;
    pass(40);
    expect("", "the button that closed the keyboard");
}

}

i32 main()
{
    platform::console::startControls();
    checkButtons();
    checkMessages();
    checkFocus();
    checkScreens();
    checkSticks();
    checkTouch();
    checkScrolling();
    checkKeyboard();
    if (g_failures == 0)
        std::puts("controls: passed");
    return g_failures ? 1 : 0;
}
