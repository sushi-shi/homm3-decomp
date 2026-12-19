// Evidence: The Loki and Windows map editors both retain Error.cpp.
// The game uses the same constructors for resource and stream failures.
#include "va.h"

#include <string>

#include "exceptions.h"

DATA(0x0063de60) const char TAllocationFailure::_s_kMessage[] =
    "Allocation failure.";

MAC_ADDRESS(0x2207b8, 0x4)
TDebugBreak::TDebugBreak()
{
}

VA(0x0049a0c0, 0xF9)
MAC_ADDRESS(0x2207bc, 0x94)
OD_ADDRESS(0x50f7d0, 0x81)
TRuntimeError::TRuntimeError(const char* text)
    : std::runtime_error(text)
{
}

// Dead in retail (never called; SoD 3.1 /Od 0x50f880, unconfirmed in Complete):
// Callers pass a C string.
OD_ADDRESS(0x50f880, 0x38)
TRuntimeError::TRuntimeError(const std::string& text)
    : std::runtime_error(text)
{
}
