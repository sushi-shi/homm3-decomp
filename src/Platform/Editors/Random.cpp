#include "Platform/Random.h"

#include <stdlib.h>

namespace platform {

void PLATFORM_CALL msvcSrand(u32 seed)
{
    srand(seed);
}

i32 PLATFORM_CALL msvcRand()
{
    return rand();
}

}
