// The gamepads that SDL3 knows. Controls.h has what their buttons do.
#include "Controls.h"
#include "Host.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>
#include <vector>

namespace platform::controls {
namespace {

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

// Gamepads come and go while the game runs.
const std::uint64_t kLookInterval = 1000000000;  // nanoseconds
std::uint64_t g_lookAt = 0;

void openAndClose()
{
    i32 count = 0;
    SDL_JoystickID* ids = SDL_GetGamepads(&count);
    if (!ids)
        count = 0;
    for (std::size_t i = g_pads.size(); i-- > 0;) {
        if (std::find(ids, ids + count, g_pads[i].id) != ids + count)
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
        if (!device)
            continue;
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
    { SDL_GAMEPAD_BUTTON_NORTH, buttonTop },
    { SDL_GAMEPAD_BUTTON_WEST, buttonSide },
    { SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, buttonL },
    { SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, buttonR },
    { SDL_GAMEPAD_BUTTON_START, buttonStart },
    { SDL_GAMEPAD_BUTTON_BACK, buttonSelect },
    { SDL_GAMEPAD_BUTTON_TOUCHPAD, buttonClick },
    { SDL_GAMEPAD_BUTTON_LEFT_STICK, buttonStickL },
    { SDL_GAMEPAD_BUTTON_RIGHT_STICK, buttonStickR },
    { SDL_GAMEPAD_BUTTON_DPAD_LEFT, buttonLeft },
    { SDL_GAMEPAD_BUTTON_DPAD_UP, buttonUp },
    { SDL_GAMEPAD_BUTTON_DPAD_RIGHT, buttonRight },
    { SDL_GAMEPAD_BUTTON_DPAD_DOWN, buttonDown },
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
    return (SDL_GetGamepadButton(device, use) ? +buttonUse : 0u)
        | (SDL_GetGamepadButton(device, back) ? +buttonBack : 0u);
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

// The stick that leans further.
void readStick(SDL_Gamepad* device, SDL_GamepadAxis x, SDL_GamepadAxis y, Stick& stick)
{
    const Stick read = { axis(device, x), axis(device, y) };
    if (std::hypot(read.x, read.y) > std::hypot(stick.x, stick.y))
        stick = read;
}

// The touchpads of PlayStation's gamepads are about this much wider than high.
const float kTouchpadHeight = 0.5f;  // of its width

void readTouchpad(SDL_Gamepad* device, Devices& devices)
{
    if (devices.fingers > 0 || SDL_GetNumGamepadTouchpads(device) == 0)
        return;
    const i32 most = SDL_GetNumGamepadTouchpadFingers(device, 0);
    for (i32 finger = 0; finger < most && devices.fingers < 2; ++finger) {
        bool down = false;
        float x = 0;
        float y = 0;
        if (SDL_GetGamepadTouchpadFinger(device, 0, finger, &down, &x, &y, nullptr) && down)
            devices.finger[devices.fingers++] = { x, y * kTouchpadHeight };
    }
}

}

bool startDevices()
{
    if (!SDL_InitSubSystem(SDL_INIT_GAMEPAD)) {
        host::log("no gamepads: %s", SDL_GetError());
        return false;
    }
    // They are read here, and nobody takes their events.
    SDL_SetGamepadEventsEnabled(false);
    SDL_SetJoystickEventsEnabled(false);
    return true;
}

// All gamepads are one: a button is down when it is on any of them.
Devices readDevices()
{
    Devices devices;
    devices.time = SDL_GetTicksNS();
    SDL_UpdateGamepads();
    if (devices.time >= g_lookAt) {
        g_lookAt = devices.time + kLookInterval;
        openAndClose();
    }
    devices.gamepads = static_cast<i32>(g_pads.size());
    for (Pad& pad : g_pads) {
        for (const ButtonPair& pair : kButtons) {
            if (SDL_GetGamepadButton(pad.device, pair.device))
                devices.buttons |= pair.button;
        }
        devices.buttons |= useAndBack(pad.device);
        readTrigger(pad, SDL_GAMEPAD_AXIS_LEFT_TRIGGER, buttonZL);
        readTrigger(pad, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, buttonZR);
        devices.buttons |= pad.triggers;
        readStick(pad.device, SDL_GAMEPAD_AXIS_LEFTX, SDL_GAMEPAD_AXIS_LEFTY, devices.left);
        readStick(pad.device, SDL_GAMEPAD_AXIS_RIGHTX, SDL_GAMEPAD_AXIS_RIGHTY, devices.right);
        readTouchpad(pad.device, devices);
    }
    return devices;
}

}
