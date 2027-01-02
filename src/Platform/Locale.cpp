#include "Platform/Locale.h"

#include <SDL3/SDL_locale.h>
#include <SDL3/SDL_stdinc.h>

utf8::Text platform::preferredLanguage()
{
    int count = 0;
    SDL_Locale** locales = SDL_GetPreferredLocales(&count);
    const auto first = utf8::Text::fromBytes(count ? locales[0]->language : "");
    SDL_free(locales);
    return first;
}
