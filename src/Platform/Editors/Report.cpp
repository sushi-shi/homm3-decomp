#include "Platform/Report.h"

namespace platform {

void PLATFORM_CALL reportProblem(const char*, const char* line)
{
    OutputDebugStringA(line);
    OutputDebugStringA("\n");
}

void PLATFORM_CALL noteOnce(const char*, const char*)
{
}

}
