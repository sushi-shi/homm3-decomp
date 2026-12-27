// The game throws TRuntimeError for invalid data and TAllocationFailure
// when it runs out of memory.
#ifndef HOMM3_EXCEPTIONS_H
#define HOMM3_EXCEPTIONS_H

#include <stdexcept>
#include <string>

// Both errors can also be caught as TDebugBreak.
class TDebugBreak {
public:
    TDebugBreak();
};

class TRuntimeError : public TDebugBreak, public std::runtime_error {
public:
    TRuntimeError() : std::runtime_error(std::string()) {}
    TRuntimeError(const char* text);
    TRuntimeError(const std::string& text);
};

class TAllocationFailure : public TRuntimeError {
public:
    static const char _s_kMessage[];

    TAllocationFailure() : TRuntimeError(_s_kMessage) {}
};

#endif
