// The part of SDL3 that reads gamepads (Hosted/Gamepad.cpp), declared here so
// that the Windows build needs no SDL. The functions are pointers into the
// player's own SDL3.dll (Windows/Sdl3.cpp):
//
//     SDL3.dll beside the game --> loadSdl --> SDL_GetGamepads, ...
//     no SDL3.dll ---------------> no gamepads, and nothing else changes
//
// The names, numbers and types are those of SDL 3.2's binary interface, which
// every SDL3 keeps. tests/posix/sdl_numbers.cpp compares them with SDL's own
// headers.
#ifndef HOMM3_WINDOWS_SDL_H
#define HOMM3_WINDOWS_SDL_H

#include <cstdint>

using SDL_JoystickID = std::uint32_t;
struct SDL_Gamepad;

const std::uint32_t SDL_INIT_GAMEPAD = 0x2000;
const int SDL_JOYSTICK_AXIS_MAX = 32767;

enum SDL_GamepadButton {
    SDL_GAMEPAD_BUTTON_SOUTH = 0,
    SDL_GAMEPAD_BUTTON_EAST = 1,
    SDL_GAMEPAD_BUTTON_WEST = 2,
    SDL_GAMEPAD_BUTTON_NORTH = 3,
    SDL_GAMEPAD_BUTTON_BACK = 4,
    SDL_GAMEPAD_BUTTON_START = 6,
    SDL_GAMEPAD_BUTTON_LEFT_STICK = 7,
    SDL_GAMEPAD_BUTTON_RIGHT_STICK = 8,
    SDL_GAMEPAD_BUTTON_LEFT_SHOULDER = 9,
    SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER = 10,
    SDL_GAMEPAD_BUTTON_DPAD_UP = 11,
    SDL_GAMEPAD_BUTTON_DPAD_DOWN = 12,
    SDL_GAMEPAD_BUTTON_DPAD_LEFT = 13,
    SDL_GAMEPAD_BUTTON_DPAD_RIGHT = 14,
    SDL_GAMEPAD_BUTTON_TOUCHPAD = 20
};

enum SDL_GamepadButtonLabel { SDL_GAMEPAD_BUTTON_LABEL_A = 1 };

enum SDL_GamepadAxis {
    SDL_GAMEPAD_AXIS_LEFTX = 0,
    SDL_GAMEPAD_AXIS_LEFTY = 1,
    SDL_GAMEPAD_AXIS_RIGHTX = 2,
    SDL_GAMEPAD_AXIS_RIGHTY = 3,
    SDL_GAMEPAD_AXIS_LEFT_TRIGGER = 4,
    SDL_GAMEPAD_AXIS_RIGHT_TRIGGER = 5
};

// Each with its result, its name and its arguments.
#define HOMM3_SDL_FUNCTIONS(F) \
    F(bool, SDL_SetHint, (const char*, const char*)) \
    F(bool, SDL_InitSubSystem, (std::uint32_t)) \
    F(void, SDL_QuitSubSystem, (std::uint32_t)) \
    F(const char*, SDL_GetError, (void)) \
    F(void, SDL_free, (void*)) \
    F(std::uint64_t, SDL_GetTicksNS, (void)) \
    F(void, SDL_SetGamepadEventsEnabled, (bool)) \
    F(void, SDL_SetJoystickEventsEnabled, (bool)) \
    F(void, SDL_UpdateGamepads, (void)) \
    F(SDL_JoystickID*, SDL_GetGamepads, (int*)) \
    F(SDL_Gamepad*, SDL_OpenGamepad, (SDL_JoystickID)) \
    F(void, SDL_CloseGamepad, (SDL_Gamepad*)) \
    F(const char*, SDL_GetGamepadName, (SDL_Gamepad*)) \
    F(bool, SDL_GetGamepadButton, (SDL_Gamepad*, SDL_GamepadButton)) \
    F(SDL_GamepadButtonLabel, SDL_GetGamepadButtonLabel, (SDL_Gamepad*, SDL_GamepadButton)) \
    F(std::int16_t, SDL_GetGamepadAxis, (SDL_Gamepad*, SDL_GamepadAxis)) \
    F(int, SDL_GetNumGamepadTouchpads, (SDL_Gamepad*)) \
    F(int, SDL_GetNumGamepadTouchpadFingers, (SDL_Gamepad*, int)) \
    F(bool, SDL_GetGamepadTouchpadFinger, (SDL_Gamepad*, int, int, bool*, float*, float*, float*))

#define HOMM3_DECLARE(result, name, arguments) extern result (__cdecl* name) arguments;
HOMM3_SDL_FUNCTIONS(HOMM3_DECLARE)
#undef HOMM3_DECLARE

// False when there is no SDL3.dll beside the program or it lacks a function.
bool loadSdl();

#endif
