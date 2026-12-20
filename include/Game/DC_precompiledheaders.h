#ifndef HOMM3_DC_PRECOMPILEDHEADERS_H
#define HOMM3_DC_PRECOMPILEDHEADERS_H

#include "va.h"

#include "platform.h"

// The two reference selectors behind includes.h's min and max. Only the
// other compilers need these copies.
#if !defined(_MSC_VER) || _MSC_VER > 1200

template<class T>
inline const T& _cpp_max(const T& _X, const T& _Y)
{
    return _X < _Y ? _Y : _X;
}

template<class T>
inline const T& _cpp_min(const T& _X, const T& _Y)
{
    return _Y < _X ? _Y : _X;
}

#endif

#endif
