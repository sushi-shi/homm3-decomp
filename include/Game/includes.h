#ifndef HOMM3_INCLUDES_H
#define HOMM3_INCLUDES_H

#include "DC_precompiledheaders.h"
#include "town_type.h"

#ifdef min
#undef min
#endif
#ifdef max
#undef max
#endif

#include <vector>

// Other libraries use the definitions in DC_precompiledheaders.h.
#if defined(_MSC_VER) && _MSC_VER <= 1200
using std::_cpp_max;
using std::_cpp_min;
#endif

void DebugOut(char* format, ...);

// Debug only. The release build skips both the trace call and evaluation
// of its arguments.
#ifdef _DEBUG
#define DEBUG_TRACE(args) DebugOut args
#else
#define DEBUG_TRACE(args)
#endif

// The selectors return a reference to one of their arguments. Returning
// by value here lets callers pass temporaries safely.
inline int max(int a, int b)
{
    return _cpp_max(a, b);
}

// Poison damage uses the double overload to limit the loss of health.
inline double max(double a, double b)
{
    return _cpp_max(a, b);
}

inline int min(int a, int b)
{
    return _cpp_min(a, b);
}

inline double min(double a, double b)
{
    return _cpp_min(a, b);
}

// VC6 ranks every integer to int conversion above integer to double, so
// it gives any two integers to the int overloads. Other compilers find
// those calls ambiguous; these templates make the same choice for them.
#if !defined(_MSC_VER)
template <class T> struct vc6_integer {};
template <> struct vc6_integer<bool> { typedef int type; };
template <> struct vc6_integer<char> { typedef int type; };
template <> struct vc6_integer<signed char> { typedef int type; };
template <> struct vc6_integer<unsigned char> { typedef int type; };
template <> struct vc6_integer<short> { typedef int type; };
template <> struct vc6_integer<unsigned short> { typedef int type; };
template <> struct vc6_integer<int> { typedef int type; };
template <> struct vc6_integer<unsigned int> { typedef int type; };
template <> struct vc6_integer<long> { typedef int type; };
template <> struct vc6_integer<unsigned long> { typedef int type; };
template <> struct vc6_integer<long long> { typedef int type; };
template <> struct vc6_integer<unsigned long long> { typedef int type; };

template <class A, class B>
inline typename vc6_integer<A>::type max(A a, B b, typename vc6_integer<B>::type* = 0)
{
    return max(static_cast<int>(a), static_cast<int>(b));
}

template <class A, class B>
inline typename vc6_integer<A>::type min(A a, B b, typename vc6_integer<B>::type* = 0)
{
    return min(static_cast<int>(a), static_cast<int>(b));
}
#endif

// The middle argument is the value being clamped. At either endpoint
// an equal value keeps its own reference.
template <class T>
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
class TPickANumber {
public:
    TPickANumber(int low, int high);
    int Pick();
    void MarkOut(int number);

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
    TPickRandomTownName() : TPickANumber(0, TOWN_NAMES_PER_FACTION - 1) {}

    void Reset()
    {
        for (int x = 0; x < Available.size(); ++x)
            Available[x] = true;
        NumbersLeft = Available.size();
    }
};

#endif
