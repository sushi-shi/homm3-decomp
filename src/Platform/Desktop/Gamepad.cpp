// The gamepads that SDL3 knows, on Linux and the Mac. Hosted/Controls.h has
// what their buttons do in the game.
#include "../Hosted/Controls.h"
#include "../Hosted/Host.h"
#include "../Hosted/System.h"
#include "Platform/Pointer.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <vector>

namespace platform {
namespace {

using controls::Devices;
using controls::Stick;

// A trigger is a button that goes down here and comes up there, so that one
// that is held on the way does not flutter.
//
//     0 ----------- 0.3 ------ 0.5 ----------- 1
//        up          |  as it was  |     down
const float kTriggerDown = 0.5f;
const float kTriggerUp = 0.3f;

struct Pad {
    SDL_JoystickID id;
    SDL_Gamepad* device;
    u32 triggers = 0;  // those that are down
};
std::vector<Pad> g_pads;

// SDL's list of gamepads is another one than ours.
std::atomic<bool> g_listChanged { true };

bool SDLCALL watch(void*, SDL_Event* event)
{
    if (event->type == SDL_EVENT_GAMEPAD_ADDED || event->type == SDL_EVENT_GAMEPAD_REMOVED)
        g_listChanged = true;
    return true;
}

// SDL may tell of one gamepad twice.
void openAndClose()
{
    if (!g_listChanged.exchange(false))
        return;
    i32 count = 0;
    SDL_JoystickID* ids = SDL_GetGamepads(&count);
    const auto listed = [&](SDL_JoystickID id) { return ids && std::find(ids, ids + count, id) != ids + count; };
    for (std::size_t i = g_pads.size(); i-- > 0;) {
        if (listed(g_pads[i].id))
            continue;
        SDL_CloseGamepad(g_pads[i].device);
        g_pads.erase(g_pads.begin() + static_cast<std::ptrdiff_t>(i));
        host::log("a gamepad is gone");
    }
    for (i32 i = 0; i < count; ++i) {
        const SDL_JoystickID id = ids[i];
        if (std::any_of(g_pads.begin(), g_pads.end(), [id](const Pad& pad) { return pad.id == id; }))
            continue;
        SDL_Gamepad* device = SDL_OpenGamepad(id);
        if (!device) {
            host::log("a gamepad cannot be used: %s", SDL_GetError());
            continue;
        }
        g_pads.push_back({ id, device });
        const char* name = SDL_GetGamepadName(device);
        host::log("a gamepad is there: %s", name ? name : "without a name");
    }
    SDL_free(ids);
}

struct ButtonPair {
    SDL_GamepadButton device;
    u32 button;
};
// By their place. South and east are apart, in useAndBack.
const ButtonPair kButtons[] = {
    { SDL_GAMEPAD_BUTTON_NORTH, controls::buttonTop },
    { SDL_GAMEPAD_BUTTON_WEST, controls::buttonSide },
    { SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, controls::buttonL },
    { SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, controls::buttonR },
    { SDL_GAMEPAD_BUTTON_START, controls::buttonStart },
    { SDL_GAMEPAD_BUTTON_BACK, controls::buttonSelect },
    { SDL_GAMEPAD_BUTTON_TOUCHPAD, controls::buttonClick },
    { SDL_GAMEPAD_BUTTON_LEFT_STICK, controls::buttonStickL },
    { SDL_GAMEPAD_BUTTON_RIGHT_STICK, controls::buttonStickR },
    { SDL_GAMEPAD_BUTTON_DPAD_LEFT, controls::buttonLeft },
    { SDL_GAMEPAD_BUTTON_DPAD_UP, controls::buttonUp },
    { SDL_GAMEPAD_BUTTON_DPAD_RIGHT, controls::buttonRight },
    { SDL_GAMEPAD_BUTTON_DPAD_DOWN, controls::buttonDown },
};

// Nintendo's A is at the right and everyone else's at the bottom.
//
//        Y            X
//      X   B        Y   A
//        A            B
//      Xbox       Nintendo
u32 useAndBack(SDL_Gamepad* device)
{
    const bool nintendo = SDL_GetGamepadButtonLabel(device, SDL_GAMEPAD_BUTTON_EAST) == SDL_GAMEPAD_BUTTON_LABEL_A;
    const SDL_GamepadButton use = nintendo ? SDL_GAMEPAD_BUTTON_EAST : SDL_GAMEPAD_BUTTON_SOUTH;
    const SDL_GamepadButton back = nintendo ? SDL_GAMEPAD_BUTTON_SOUTH : SDL_GAMEPAD_BUTTON_EAST;
    return (SDL_GetGamepadButton(device, use) ? +controls::buttonUse : 0u)
        | (SDL_GetGamepadButton(device, back) ? +controls::buttonBack : 0u);
}

float axis(SDL_Gamepad* device, SDL_GamepadAxis which)
{
    return std::max(static_cast<float>(SDL_GetGamepadAxis(device, which)) / SDL_JOYSTICK_AXIS_MAX, -1.0f);
}

void readTrigger(Pad& pad, SDL_GamepadAxis which, u32 button)
{
    const float way = axis(pad.device, which);
    if (way >= kTriggerDown)
        pad.triggers |= button;
    else if (way <= kTriggerUp)
        pad.triggers &= ~button;
}

Stick stick(SDL_Gamepad* device, SDL_GamepadAxis x, SDL_GamepadAxis y)
{
    return { axis(device, x), axis(device, y) };
}

float wayOf(Stick stick)
{
    return std::hypot(stick.x, stick.y);
}

// The touchpads of PlayStation's gamepads are about this much wider than high.
const float kPadHeight = 0.5f;  // of its width

void readTouchpad(SDL_Gamepad* device, Devices& devices)
{
    if (devices.padFingers > 0 || SDL_GetNumGamepadTouchpads(device) == 0)
        return;
    const i32 most = SDL_GetNumGamepadTouchpadFingers(device, 0);
    for (i32 finger = 0; finger < most && devices.padFingers < 2; ++finger) {
        bool down = false;
        float x = 0;
        float y = 0;
        if (SDL_GetGamepadTouchpadFinger(device, 0, finger, &down, &x, &y, nullptr) && down)
            devices.padFinger[devices.padFingers++] = { x, y * kPadHeight };
    }
}

// A stick that leans less may only be worn.
const float kUsed = 0.3f;

// A thumb that rests on the touchpad uses nothing.
bool used(const Devices& devices, const Devices& before)
{
    for (i32 i = 0; i < std::min(devices.padFingers, before.padFingers); ++i) {
        if (devices.padFinger[i].x != before.padFinger[i].x || devices.padFinger[i].y != before.padFinger[i].y)
            return true;
    }
    return devices.buttons != 0 || wayOf(devices.left) > kUsed || wayOf(devices.right) > kUsed;
}

Devices g_read;

void tell(Gamepad state, const char* name, const system::GiveInput& give)
{
    if (gamepad == state)
        return;
    ReplayAction action;
    action.kind = ReplayAction::Kind::Gamepad;
    action.name = name;
    give(action);
}

}

// All gamepads are one: a button is down when it is on any of them, and the
// stick that leans furthest counts.
Devices controls::readDevices()
{
    openAndClose();
    Devices devices;
    devices.time = SDL_GetTicksNS();
    for (Pad& pad : g_pads) {
        for (const ButtonPair& pair : kButtons) {
            if (SDL_GetGamepadButton(pad.device, pair.device))
                devices.buttons |= pair.button;
        }
        devices.buttons |= useAndBack(pad.device);
        readTrigger(pad, SDL_GAMEPAD_AXIS_LEFT_TRIGGER, buttonZL);
        readTrigger(pad, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, buttonZR);
        devices.buttons |= pad.triggers;
        const Stick left = stick(pad.device, SDL_GAMEPAD_AXIS_LEFTX, SDL_GAMEPAD_AXIS_LEFTY);
        const Stick right = stick(pad.device, SDL_GAMEPAD_AXIS_RIGHTX, SDL_GAMEPAD_AXIS_RIGHTY);
        if (wayOf(left) > wayOf(devices.left))
            devices.left = left;
        if (wayOf(right) > wayOf(devices.right))
            devices.right = right;
        readTouchpad(pad.device, devices);
    }
    g_read = devices;
    return devices;
}

// Without gamepads the game is played as ever.
void system::startControls()
{
    if (!SDL_InitSubSystem(SDL_INIT_GAMEPAD)) {
        host::log("no gamepads: %s", SDL_GetError());
        return;
    }
    SDL_AddEventWatch(watch, nullptr);
    controls::start();
}

void system::pollControls(i32 pointerX, i32 pointerY, const GiveInput& give)
{
    const Devices before = g_read;
    const bool mouse = controls::poll(pointerX, pointerY, give);
    if (g_pads.empty())
        tell(Gamepad::None, "none", give);
    else if (used(g_read, before))
        tell(Gamepad::Leads, "leads", give);
    else if (mouse || gamepad == Gamepad::None)
        tell(Gamepad::Rests, "rests", give);
}

}
