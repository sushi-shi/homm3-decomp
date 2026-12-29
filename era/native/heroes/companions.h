#pragma once

#include "../book.h"

namespace Era::Native {
// All profiles share the roster, settlement and campaign transfer.
inline bool commandersActive(const Book& game)
{
    return game.has("commanders") || game.has("hire_commanders") || game.has("commander_class") ||
           game.has("enhanced_commanders") || game.has("officers");
}
}
