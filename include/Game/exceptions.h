// exceptions.h - the Complete runtime-error family shared by throw sites.
#ifndef HOMM3_EXCEPTIONS_H
#define HOMM3_EXCEPTIONS_H

#include <stdexcept>

// The catchable-type entries describe multiple inheritance, not a linear
// chain. Allocation failure adds no fields.
class TDebugBreak {
public:
    TDebugBreak();
};

class TRuntimeError : public TDebugBreak, public std::runtime_error {
public:
    TRuntimeError() : std::runtime_error(std::string()) {}
    TRuntimeError(const char* text);
};

class TAllocationFailure : public TRuntimeError {
public:
    static const char _s_kMessage[];

    TAllocationFailure() : TRuntimeError(_s_kMessage) {}
};

#endif
