#ifndef HOMM3_INCLUDES_H
#define HOMM3_INCLUDES_H

#include "DC_precompiledheaders.h"

#ifdef min
#undef min
#endif
#ifdef max
#undef max
#endif

#include <vector>

// Unqualified min/max also reach std's templates.
using namespace std;

// The wrapper owns argument
// copies, then dereferences the selector's returned argument address.
inline int max(int a, int b)
{
    return cppMax(a, b);
}

inline int min(int a, int b)
{
    return cppMin(a, b);
}

inline double min(double a, double b)
{
    return cppMin(a, b);
}

template <class T>
inline const T& t_limit(const T& minimum, const T& value,
                       const T& maximum)
{
    if (value < minimum) {
        return minimum;
    } else if (maximum < value) {
        return maximum;
    } else {
        return value;
    }
}

inline int limit(int min, int value, int max)
{
    return t_limit(min, value, max);
}

// The no-repeat random picker.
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

class TPickRandomTownName : public TPickANumber {
public:
    // game.cpp's array initializer takes this constructor's address.
    TPickRandomTownName() : TPickANumber(0, 15) {}

    void Reset()
    {
        for (int x = 0; x < Available.size(); ++x)
            Available[x] = true;
        NumbersLeft = Available.size();
    }
};

#endif
