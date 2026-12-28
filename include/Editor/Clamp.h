// clamp(lo, value, hi), the editor's range clamp. Call it as ::clamp. C++17's
// std::clamp takes the value first, and the editors use namespace std.
#ifndef HOMM3_EDITOR_CLAMP_H
#define HOMM3_EDITOR_CLAMP_H

template <class T>
inline const T& clamp(const T& lo, const T& value, const T& hi)
{
    return value < lo ? lo : (value > hi ? hi : value);
}

#endif
