#pragma once

#include "../book.h"

namespace Era::Native {
// Each training option can stand alone. Neutral-only battles use the
// same thresholds and abilities without creating persistent army rows.
inline bool persistentRanks(const Book& game)
{
    return game.has("stack_experience") || game.has("battle_training") ||
           game.has("army_training") || game.has("basic_ranks") ||
           game.has("elite_training") || game.has("banner_orders");
}
}
