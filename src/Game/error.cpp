#include "va.h"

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

// Never called.
// Callers pass a C string.
TRuntimeError::TRuntimeError(const std::string& text)
    : std::runtime_error(text)
{
}
