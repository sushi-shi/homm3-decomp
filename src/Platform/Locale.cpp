#include "Platform/Locale.h"

#include <SDL3/SDL_locale.h>
#include <SDL3/SDL_stdinc.h>

std::string platform::preferredLanguage()
{
    int count = 0;
    SDL_Locale** locales = SDL_GetPreferredLocales(&count);
    const std::string first = count ? locales[0]->language : "";
    SDL_free(locales);
    return first;
}
