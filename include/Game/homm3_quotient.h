// Offset quotient used at the x87 division sites listed in
// docs/vc6/regalloc.md ("x87 rounding temporaries").
#ifndef HOMM3_QUOTIENT_H
#define HOMM3_QUOTIENT_H

// FLAGGED FOR CLEANUP (accepted for 100%): the original form (helper or
// macro) is unknown. Mac and Dreamcast divide plainly at every caller, and
// an inlined copy of this body would keep CodeWarrior's add of the zero
// offset. Under VC6 the `dividend + offset` node is
// still present when the division is ordered, so the dividend is loaded
// before the divisor is converted, as in retail; the back end then folds
// the zero away. A cast, named local or plain inline division keeps VC6's
// ordinary order instead.
template <class T>
inline T quotient(T dividend, T divisor, T offset = T(0))
{
    return (dividend + offset) / divisor;
}

#endif
