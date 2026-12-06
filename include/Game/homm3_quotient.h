// Offset quotient used at the x87 division sites listed in
// docs/vc6/regalloc.md ("x87 rounding temporaries").
#ifndef HOMM3_QUOTIENT_H
#define HOMM3_QUOTIENT_H

// The quotient helper the division sites expand (its original name is
// unknown). Under VC6 the inlined `dividend + offset` node is still present
// when the division is ordered, so the dividend is loaded before the divisor
// is converted, as in retail; the back end then folds the zero offset away.
// A cast, named local or plain inline division keeps VC6's ordinary order.
// Mac and Dreamcast divide plainly at every caller (an inlined copy would
// keep CodeWarrior's add of the zero offset there), so those builds may have
// spelled it differently, e.g. as a macro.
template <class T>
inline T quotient(T dividend, T divisor, T offset = T(0))
{
    return (dividend + offset) / divisor;
}

#endif
