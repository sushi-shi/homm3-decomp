#include "Platform/Keyboard.h"

namespace platform {

// A key message brings no character here (typedCharacter), so there is
// nothing to encode, and the game's scan code tables answer.
i32 PLATFORM_CALL encodeCharacter(u32, i32, char*)
{
    return 0;
}

void PLATFORM_CALL useDoubleBytePage(i32, DoubleByteEncoder)
{
}

}
