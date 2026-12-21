#ifndef HOMM3_INCLUDES_H
#define HOMM3_INCLUDES_H

#include "DC_precompiledheaders.h"
#include "town_type.h"
#include "va.h"

#ifdef min
#undef min
#endif
#ifdef max
#undef max
#endif

#include <vector>

// VC6 supplies these two selectors in <xutility>. Other libraries
// use the definitions in DC_precompiledheaders.h.
#if defined(_MSC_VER) && _MSC_VER <= 1200
using std::_cpp_max;
using std::_cpp_min;
#endif

#if defined(__MWERKS__)
// When both arguments are long, MSL selects a reference to one of
// the original values. Mixed int and long calls use the int overload.
//
// Evidence: Mac make_gift at 0x2bff8 selects the surplus slot directly,
// while 0x2c0e4 copies both arguments. SoD calls the by-value int
// wrappers at 0x4580cf and 0x45829f.
#include <algorithm>
using std::max;
using std::min;
#endif

void DebugOut(char* format, ...);

// Dead in retail (debug build only; SoD 3.1, unconfirmed in Complete): The
// release build skips both the trace call and evaluation of its arguments.
// Pass the entire argument list in parentheses for VC6.
//
// Evidence: SoD calls DebugOut in the combat AI, save and load routines,
// network transfers and soundManager::Close. The macro name is inferred.
#ifdef _DEBUG
#define DEBUG_TRACE(args) DebugOut args
#else
#define DEBUG_TRACE(args)
#endif

// The selectors return a reference to one of their arguments. Returning
// by value here lets callers pass temporaries safely.
DC_ADDRESS(0x01ef28, 0x34)
DC_LOC(97, 1)
inline int max(int a, int b)
{
    return _cpp_max(a, b);
}

// Poison damage uses the double overload to limit the loss of health.
//
// Evidence: the Chinese SoD 3.1 debug build has its body at 0x482f40, both
// doubles by value, calling the double selector (0x488300), emitted behind
// its first caller army::SetSpellInfluence like the other inline wrappers.
// Dreamcast's includes.h has the matching min pair (lines 114 and 117); its
// army.cpp calls STLport's std::max<float> at these sites, so the port
// emits no max copy.
inline double max(double a, double b)
{
    return _cpp_max(a, b);
}

DC_ADDRESS(0x002da4, 0x28)
DC_LOC(114, 1)
inline int min(int a, int b)
{
    return _cpp_min(a, b);
}

DC_ADDRESS(0x04c9c0, 0x2c)
DC_LOC(117, 1)
inline double min(double a, double b)
{
    return _cpp_min(a, b);
}

// The middle argument is the value being clamped. At either endpoint
// an equal value keeps its own reference.
//
// Evidence: Dreamcast gives all three parameters and the return type
// as const references. The upper comparison also survives in Windows.
template <class T>
DC_ADDRESS(0x020d2c, 0x38)
DC_LOC(124, 8)
inline const T& t_limit(const T& min, const T& value,
                       const T& max)
{
    if (value < min) {
        return min;
    } else if (max < value) {
        return max;
    } else {
        return value;
    }
}

DC_ADDRESS(0x01ef5c, 0x38)
DC_LOC(134, 1)
inline int limit(int min, int value, int max)
{
    return t_limit(min, value, max);
}

// Draw without replacement. Pick chooses a rank among the available
// numbers and returns Low - 1 when no numbers remain.
//
//     number       5   6   7   8   9
//     Available    +   .   +   .   +      Low = 5, NumbersLeft = 3
//     rank         0       1       2
//                          |
//                 rank 1 picks 7 and clears Available[2]
//
// Evidence: VC6 stores a byte per element here. The Mac calls at
// 0x99fb8 and 0xe73b8 operate on packed bits. Both use vector<bool>.
class TPickANumber {
public:
    TPickANumber(int low, int high);
    int Pick();
    void MarkOut(int number);

    DC_ADDRESS(0x0fe374, 0x24)
    DC_LOC(166, 3)
    bool IsAvailable(int number) const
    {
        return Available[number - Low];
    }

protected:
    int Low;
    int NumbersLeft;
    std::vector<bool> Available;
};

// Each town type has its own pool of 16 names.
class TPickRandomTownName : public TPickANumber {
public:
    VA(0x004caa10, 0x10)
    DC_ADDRESS(0x0bc7c8, 0x24)
    DC_LOC(175, 1)
    TPickRandomTownName() : TPickANumber(0, TOWN_NAMES_PER_FACTION - 1) {}

    DC_ADDRESS(0x0bc7ec, 0x7c)
    DC_LOC(178, 7)
    void Reset()
    {
        for (int x = 0; x < Available.size(); ++x)
            Available[x] = true;
        NumbersLeft = Available.size();
    }
};

#endif
