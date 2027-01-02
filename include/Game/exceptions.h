// The game throws TRuntimeError for invalid data and TAllocationFailure
// when it runs out of memory.
#ifndef HOMM3_EXCEPTIONS_H
#define HOMM3_EXCEPTIONS_H

#include <stdexcept>
#include "Platform/Utf8.h"

// Both errors can also be caught as TDebugBreak.
class TDebugBreak {
public:
    TDebugBreak();
};

class TRuntimeError : public TDebugBreak, public std::runtime_error {
public:
    TRuntimeError() : std::runtime_error("") {}
    explicit TRuntimeError(utf8::View text);
};

class TAllocationFailure : public TRuntimeError {
public:
    TAllocationFailure() : TRuntimeError("Allocation failure.") {}
};

#endif
