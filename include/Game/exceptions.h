// The game throws TRuntimeError for invalid data and TAllocationFailure
// when it runs out of memory.
//
// Evidence: Complete ThrowInfo 0x6486c0 and 0x6486d0 identify the three
// types through descriptors 0x660430, 0x660498 and 0x660478. Their
// shared header is inferred.
#ifndef HOMM3_EXCEPTIONS_H
#define HOMM3_EXCEPTIONS_H

#include "va.h"

#include <stdexcept>

// Both errors can also be caught as TDebugBreak.
//
// Evidence: TRuntimeError occupies 32 bytes. Its std::runtime_error base
// starts at zero and TDebugBreak at +0x1d. Allocation failure adds no
// fields. See the copy constructors at 0x41b7b0 and 0x41b920.
class TDebugBreak {
public:
    // Evidence: Mac 0x2207b8 returns immediately. Complete 0x514dbd
    // calls 0x524360 for this base, folded with philAI's constructor.
    TDebugBreak();
};

class TRuntimeError : public TDebugBreak, public std::runtime_error {
public:
    // Evidence: At 0x514dba the game constructs the empty base, creates
    // a string and passes it to std::runtime_error. objnames uses the
    // same default error.
    TRuntimeError() : std::runtime_error(std::string()) {}
    TRuntimeError(const char* text);  // retained at 0x49a0c0
    TRuntimeError(const std::string& text);
};

class TAllocationFailure : public TRuntimeError {
public:
    // Evidence: All throws refer to the same array at 0x63de60.
    // The Loki editor names this 20-byte object at 0x839865d.
    static const char _s_kMessage[];

    VA(0x004d6b80, 0x17)  // anchor-callee 0x49a0c0 + anchor-vtable 0x63aba8, retail-only
    TAllocationFailure() : TRuntimeError(_s_kMessage) {}
};

#endif  /* HOMM3_EXCEPTIONS_H */
