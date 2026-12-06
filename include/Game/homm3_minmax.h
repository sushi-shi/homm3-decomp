#ifndef HOMM3_MINMAX_H
#define HOMM3_MINMAX_H

#include "includes.h"
#include <algorithm>

#if defined(_MSC_VER) && _MSC_VER <= 1200
namespace std {
template<class T>
inline const T& min(const T& left, const T& right)
{
    return right < left ? right : left;
}

template<class T>
inline const T& max(const T& left, const T& right)
{
    return left < right ? right : left;
}
}
#endif

#endif
