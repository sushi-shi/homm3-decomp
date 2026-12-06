#include <string>

#include "exceptions.h"

const char TAllocationFailure::_s_kMessage[] =
    "Allocation failure.";

TDebugBreak::TDebugBreak()
{
}

// The body is the base list.
TRuntimeError::TRuntimeError(const char* text)
    : std::runtime_error(text)
{
}
