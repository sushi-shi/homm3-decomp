#include "Platform/Time.h"

#include <time.h>

namespace platform {

i32 PLATFORM_CALL currentTime()
{
    return static_cast<i32>(time(NULL));
}

}
