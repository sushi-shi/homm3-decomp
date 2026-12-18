// includes.h - shared source helpers recovered from Dreamcast CodeView.
#ifndef HOMM3_INCLUDES_H
#define HOMM3_INCLUDES_H

#include "DC_precompiledheaders.h"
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

void debugTrace(const char* format, ...);  // game.cpp; no retail body
// Dead in retail (debug build only; SoD 3.1, unconfirmed in Complete): the
// trace calls compile to nothing in the release build.
// The debug build's trace lines. The unoptimized SoD 3.1 game (a _DEBUG
// link: debug CRT, NDEBUG still defined) calls debugTrace from the combat
// AI, GoBerserk, the save/load and network transfer code and
// soundManager::Close; Complete has none of their format strings, so the
// release build compiles the whole call out, arguments included. VC6 has no
// variadic macros: the argument list is passed in its own parentheses.
// No native name survives for the macro; DEBUG_TRACE is ours.
#ifdef _DEBUG
#define DEBUG_TRACE(args) debugTrace args
#else
#define DEBUG_TRACE(args)
#endif

// The wrapper owns argument
// copies, then dereferences the selector's returned argument address.
DC_ADDRESS(0x01ef28, 0x34)
DC_LOC(97, 1)
inline int max(int a, int b)
{
    return _cpp_max(a, b);
}

// The double overload, which army.cpp's poison penalty floor reaches.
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

// E:\gamedcs\includes.h:124 CodeView types all three
// parameters and the return as const references. The retained retail body and
// ordinary limit expansions use maximum < value for the upper clamp. Retail
// expands this helper through the by-value limit wrapper in the adventure and
// small-window TUs.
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

// The no-repeat random picker; retail's ctor/Pick pair byte-proves its
// layout. Its vector<bool> declaration selects VC6's generic byte container
// (allocator byte, _First, _Last, _End) and CodeWarrior's packed-bit
// specialization (three words). Native Mac pick calls the word-mask
// proxies at 0x99fb8/0xe73b8; no target-specific declaration is needed.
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

// E:\gamedcs\includes.h:175/178. The written inline constructor
// passes [0, 15] to the base; Reset is expanded into ProcessOnMapTowns.
// game.obj emits the Dreamcast copies but does not own their source bodies.
class TPickRandomTownName : public TPickANumber {
public:
    // game.cpp's array initializer takes this constructor's address.
    VA(0x004caa10, 0x10)
    DC_ADDRESS(0x0bc7c8, 0x24)
    DC_LOC(175, 1)
    TPickRandomTownName() : TPickANumber(0, 15) {}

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
