// The quotient used at the x87 division sites listed in
// docs/vc6/regalloc.md ("x87 rounding temporaries").
#ifndef HOMM3_QUOTIENT_H
#define HOMM3_QUOTIENT_H

#include <assert.h>
#include <float.h>

// The quotient helper the division sites expand (its original name is
// unknown). Under VC6 the inlined `dividend + offset` node is still present
// when the division is ordered, so the dividend is loaded before the divisor
// is converted, as in retail; the back end then folds the zero offset away.
// A cast, named local or plain inline division keeps VC6's ordinary order.
// Mac and Dreamcast divide plainly at every caller (an inlined copy would
// keep CodeWarrior's add of the zero offset there), so those builds may have
// spelled it differently, e.g. as a macro.
//
// The Chinese SoD 3.1 debug build expands nothing and calls no such function
// at any of the seven sites: checked_quotient below is the form it shows.
// The callers outside game.cpp still use this template; with the macro their
// SoD bodies come closer and five of the six stay exact in Complete
// (combatManager::AICheckRetreat's fight-value multiply needs the inlined
// call's register state, 99.56%).
template <class T>
inline T quotient(T dividend, T divisor, T offset = T(0))
{
    return (dividend + offset) / divisor;
}

// One operand behind a check that release code compiles out. What the check
// tested is unknown; the game builds define NDEBUG, so only the comma
// expression remains.
#define HOMM3_CHECKED_OPERAND(value) (assert(!_isnan(value)), (value))

// The same division as both Windows builds compile it (its original name is
// unknown).
//
// Evidence: both operands are the right side of a comma expression whose left
// side leaves no code. With the dividend behind a comma VC6 /O2 /Op loads it
// before it converts the divisor (`fild/fstp X; fld X; fild/fstp X; fdiv X`),
// as retail does; a bare cast, named local or inline division converts both
// first. With the divisor behind a comma VC6 /Od loads it separately
// (`fild; fild; fdivp`) where a bare conversion folds into `fidiv`: the
// Chinese SoD 3.1 debug build has that form at 0x53d5fc in
// SetupPuzzlePieces, with no call and no identity operation (`x + 0.0`,
// `x / 1.0` and `x - 0.0` each emit their instruction at /Od). A comma around
// the whole division or inside the casts changes neither build.
#define checked_quotient(dividend, divisor) \
    (HOMM3_CHECKED_OPERAND(dividend) / HOMM3_CHECKED_OPERAND(divisor))

#endif
