#include "exceptions.h"

TDebugBreak::TDebugBreak()
{
}

TRuntimeError::TRuntimeError(utf8::View text)
    : std::runtime_error(text.c_str())
{
}
