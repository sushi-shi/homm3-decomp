// The number of decimal digits of a maximum value, at compile time:
// TDigits<9999>::getDigits() is 4. Each bound calls the next smaller one,
// and TDigits<9> returns 1. The editor sizes its numeric entries with it.
#ifndef HOMM3_EDITOR_DIGITS_H
#define HOMM3_EDITOR_DIGITS_H

#include "fixed_ints.h"

template<u32 N>
class TDigits {
public:
    static u32 getDigits() { return N < 10 ? 1 : TDigits<N / 10>::getDigits() + 1; }
};

#endif
