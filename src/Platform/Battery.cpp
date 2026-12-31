#include "Platform/Battery.h"

#include "Host.h"

#include <SDL3/SDL_power.h>

i32 platform::batteryCharge()
{
    if (host::virtualClock())
        return -1;
    int percent = -1;
    const SDL_PowerState state = SDL_GetPowerInfo(nullptr, &percent);
    return state == SDL_POWERSTATE_NO_BATTERY || percent < 0 || percent > 100 ? -1 : percent;
}
