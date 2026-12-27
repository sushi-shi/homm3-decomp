// What the Windows build declares of SDL itself
// (src/Platform/Windows/include/SDL3/SDL.h) against SDL's own headers. There is
// nothing to run: it compiles, or a number or a function differs.
#include <cstdint>
#include <type_traits>

#include <SDL3/SDL.h>

// SDL has these two as macros, which would replace the names below.
constexpr auto kInitGamepad = SDL_INIT_GAMEPAD;
constexpr auto kAxisMax = SDL_JOYSTICK_AXIS_MAX;
#undef SDL_INIT_GAMEPAD
#undef SDL_JOYSTICK_AXIS_MAX

#ifndef _WIN32
#define __cdecl
#endif
namespace ours {
#include "../../src/Platform/Windows/include/SDL3/SDL.h"
}

namespace {

static_assert(ours::SDL_INIT_GAMEPAD == kInitGamepad);
static_assert(ours::SDL_JOYSTICK_AXIS_MAX == kAxisMax);

#define HOMM3_SAME(name) static_assert(static_cast<int>(ours::name) == static_cast<int>(::name), #name);
HOMM3_SAME(SDL_GAMEPAD_BUTTON_SOUTH)
HOMM3_SAME(SDL_GAMEPAD_BUTTON_EAST)
HOMM3_SAME(SDL_GAMEPAD_BUTTON_WEST)
HOMM3_SAME(SDL_GAMEPAD_BUTTON_NORTH)
HOMM3_SAME(SDL_GAMEPAD_BUTTON_BACK)
HOMM3_SAME(SDL_GAMEPAD_BUTTON_START)
HOMM3_SAME(SDL_GAMEPAD_BUTTON_LEFT_STICK)
HOMM3_SAME(SDL_GAMEPAD_BUTTON_RIGHT_STICK)
HOMM3_SAME(SDL_GAMEPAD_BUTTON_LEFT_SHOULDER)
HOMM3_SAME(SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER)
HOMM3_SAME(SDL_GAMEPAD_BUTTON_DPAD_UP)
HOMM3_SAME(SDL_GAMEPAD_BUTTON_DPAD_DOWN)
HOMM3_SAME(SDL_GAMEPAD_BUTTON_DPAD_LEFT)
HOMM3_SAME(SDL_GAMEPAD_BUTTON_DPAD_RIGHT)
HOMM3_SAME(SDL_GAMEPAD_BUTTON_TOUCHPAD)
HOMM3_SAME(SDL_GAMEPAD_BUTTON_LABEL_A)
HOMM3_SAME(SDL_GAMEPAD_AXIS_LEFTX)
HOMM3_SAME(SDL_GAMEPAD_AXIS_LEFTY)
HOMM3_SAME(SDL_GAMEPAD_AXIS_RIGHTX)
HOMM3_SAME(SDL_GAMEPAD_AXIS_RIGHTY)
HOMM3_SAME(SDL_GAMEPAD_AXIS_LEFT_TRIGGER)
HOMM3_SAME(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER)
#undef HOMM3_SAME

// Numbers are the same type. An enumeration or a structure of ours has the same
// name as SDL's but is not the same type, so the kind and the size count.
template <class Ours, class Real>
constexpr bool matches()
{
    if constexpr (std::is_same_v<Ours, Real>)
        return true;
    else if constexpr (std::is_enum_v<Ours> && std::is_enum_v<Real>)
        return sizeof(Ours) == sizeof(Real);
    else if constexpr (std::is_pointer_v<Ours> && std::is_pointer_v<Real>)
        return std::is_class_v<std::remove_pointer_t<Ours>> && std::is_class_v<std::remove_pointer_t<Real>>;
    else
        return false;
}

template <class OurResult, class... Ours, class RealResult, class... Real>
constexpr bool sameFunction(OurResult(__cdecl*)(Ours...), RealResult(__cdecl*)(Real...))
{
    if constexpr (sizeof...(Ours) == sizeof...(Real))
        return matches<OurResult, RealResult>() && (matches<Ours, Real>() && ...);
    else
        return false;
}

#define HOMM3_SAME(result, name, arguments) \
    static_assert(sameFunction(static_cast<decltype(ours::name)>(nullptr), \
                               static_cast<decltype(&::name)>(nullptr)), #name);
HOMM3_SDL_FUNCTIONS(HOMM3_SAME)
#undef HOMM3_SAME

}

int main()
{
    return 0;
}
