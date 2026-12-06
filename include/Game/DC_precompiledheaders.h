#ifndef HOMM3_DC_PRECOMPILEDHEADERS_H
#define HOMM3_DC_PRECOMPILEDHEADERS_H

#include "platform.h"

template<class T>
inline const T& cppMax(const T& left, const T& right)
{
    return left < right ? right : left;
}

// The selectors return operand references; includes.h provides the by-value
// integer wrappers used by callers that need copies.
template<class T>
inline const T& cppMin(const T& left, const T& right)
{
    return right < left ? right : left;
}

#endif
