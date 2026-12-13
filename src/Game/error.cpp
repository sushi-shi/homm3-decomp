// error.cpp - the runtime-error constructors, original file Error.cpp.
// The map editor links it as its own object between EraseToolkit.cpp and
// Event.cpp (h3maped 0x418be8..0x418c73: its .CRT$XCU initializer, then
// TDebugBreak() and TRuntimeError(const char*)), and Loki's port names it
// (object 10, `_GLOBAL_.N.Error.cpp`). The game links the same object after
// dxplay: TRuntimeError(const char*) at 0x49a0c0, then its initializer
// 0x49a1c0, .CRT$XCU slot 334, before the next object's slot 335 at 0x49a1e0.
// Objnames' 0x41b500 expands the derived allocation-error initialization
// around a call here; gzinflatebuf retains and calls 0x4d6b80.
#include "va.h"

#include <string>

#include "exceptions.h"

DATA(0x0063de60) const char TAllocationFailure::_s_kMessage[] =
    "Allocation failure.";

// The game's empty-base calls reach a body shared with philAI::philAI; the
// editor keeps its own copy.
MAC_ADDRESS(0x2207b8, 0x4)
TDebugBreak::TDebugBreak()
{
}

// The body is the base list. RTTI proves the empty TDebugBreak base;
// its default constructor is declared in exceptions.h.
VA(0x0049a0c0, 0xF9)
MAC_ADDRESS(0x2207bc, 0x94)
OD_ADDRESS(0x50f7d0, 0x81)
TRuntimeError::TRuntimeError(const char* text)
    : std::runtime_error(text)
{
}

// Dead in retail (never called; SoD 3.1 /Od 0x50f880, unconfirmed in
// Complete): nothing calls it, so the linker drops its body.
// The message-string overload: unreferenced in SoD 3.1 (/Od 0x50f880,
// right after the const char* constructor) and linked out of every
// retail image.
OD_ADDRESS(0x50f880, 0x38)
TRuntimeError::TRuntimeError(const std::string& text)
    : std::runtime_error(text)
{
}
