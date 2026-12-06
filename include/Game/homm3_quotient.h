// Offset quotient used at the x87 division sites listed in
// docs/vc6/regalloc.md ("x87 rounding temporaries").
#ifndef HOMM3_QUOTIENT_H
#define HOMM3_QUOTIENT_H

template <class T>
inline T quotient(T dividend, T divisor, T offset = T(0))
{
    return (dividend + offset) / divisor;
}

#endif
