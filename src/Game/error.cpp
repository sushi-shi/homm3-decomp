#include <string>

#include "exceptions.h"

const char TAllocationFailure::_s_kMessage[] =
    "Allocation failure.";

TDebugBreak::TDebugBreak()
{
}

TRuntimeError::TRuntimeError(const char* text)
    : std::runtime_error(text)
{
}

// The game passes a C string and never calls this one.
TRuntimeError::TRuntimeError(const std::string& text)
    : std::runtime_error(text)
{
}
