// A tile extent stores its top-left corner and its size.
// The right and bottom edges are exclusive.
//
// Loki h3maped has signed TPoint offsets and unsigned tile positions.
// SoD 3.1 at 0x5f8580..0x5f9090 uses x() and y() in the map adapters.
#ifndef HOMM3_POINT_H
#define HOMM3_POINT_H

#include "va.h"

template<class T>
class TPoint {
public:
    typedef T value_type;

    TPoint() {}
    // VA instance: TPoint<unsigned int>::TPoint(const unsigned int&, const unsigned int&)
    VA(0x005B76B0, 0x18) // the terrain painter's retained body; ret 8
    TPoint(const T& x, const T& y) : m_x(x), m_y(y) {}
    // The terrain painter expands this conversion; the line walker's object
    // keeps the retained instance.
    template<class U>
    // VA instance: TPoint<unsigned int>::TPoint(const TPoint<int>&)
    VA(0x004fa520, 0x16)
    MAC_ADDRESS(0x2228a4, 0x14) // anchor-callee 0x4f9f77; thiscall, ret 4; MAC_ABSTRACTION_FROM(tokens1:0e00ed15f0a6,100.0000): aa93e92de's retail object split makes this conversion a header inline body that the terrain painter expands; CodeWarrior emits no out-of-line copy for the retained call.
    TPoint(const TPoint<U>& other) : m_x(other.x()), m_y(other.y()) {}

    // SoD 3.1 emits the setters together at 0x59de90 and 0x59dec0,
    // then the two getters at 0x59def0 and 0x59df10.
    void x(const T& newX) { m_x = newX; }
    void y(const T& newY) { m_y = newY; }
    T x() const { return m_x; }
    T y() const { return m_y; }

    // VA instance: TPoint<int>::operator+=
    VA(0x004fa540, 0x21) // anchor-callers 0x4f9f00/0x4fa3c0; thiscall, ret 4
    TPoint& operator+=(const TPoint& other)
    {
        m_x += other.m_x;
        m_y += other.m_y;
        return *this;
    }
    TPoint& operator-=(const TPoint& other)
    {
        m_x -= other.m_x;
        m_y -= other.m_y;
        return *this;
    }

    T m_x;
    T m_y;
};

template<class T1, class T2>
inline const TPoint<T1> operator+(const TPoint<T1>& lhs, const TPoint<T2>& rhs)
{
    TPoint<T1> result = lhs;
    return result += rhs;
}

template<class T1, class T2>
inline const TPoint<T1> operator-(const TPoint<T1>& lhs, const TPoint<T2>& rhs)
{
    TPoint<T1> result = lhs;
    return result -= rhs;
}

// Row-major order (y, then x): the order of TerrainPlacement.cpp's tile sets.
template<class T1, class T2>
// VA instance: bool operator< <unsigned int, unsigned int>(const TPoint<unsigned int>&, const TPoint<unsigned int>&)
VA(0x005b8ca0, 0x20) // anchor-callee 0x5b4e96; fastcall, two point references
bool operator<(const TPoint<T1>& lhs, const TPoint<T2>& rhs)
{
    return lhs.y() < rhs.y() || (lhs.y() == rhs.y() && lhs.x() < rhs.x());
}

template<class TCoord, class TDim>
class TExtent {
public:
    typedef TPoint<TCoord> TPosition;
    typedef TPoint<TDim> TSize;

    TExtent() {}
    TExtent(const TPosition& topLeft, const TSize& size)
        : _m_topLeft(topLeft), _m_size(size) {}

    TCoord left() const { return _m_topLeft.x(); }
    void left(const TCoord& newLeft) { _m_topLeft.x(newLeft); }
    TCoord top() const { return _m_topLeft.y(); }
    void top(const TCoord& newTop) { _m_topLeft.y(newTop); }
    TCoord right() const { return _m_topLeft.x() + _m_size.x(); }
    TCoord bottom() const { return _m_topLeft.y() + _m_size.y(); }
    TDim width() const { return _m_size.x(); }
    TDim height() const { return _m_size.y(); }
    const TPosition bottomRight() const { return _m_topLeft + _m_size; }

    TExtent& operator&=(const TExtent& other);
    TExtent& operator|=(const TExtent& other);

private:
    TPosition _m_topLeft;
    TSize _m_size;
};

// Loki keeps both compound extent operators out of line.
template<class TCoord, class TDim>
TExtent<TCoord, TDim>& TExtent<TCoord, TDim>::operator&=(const TExtent& other)
{
    TPosition br = bottomRight();
    left(left() > other.left() ? left() : other.left());
    top(top() > other.top() ? top() : other.top());
    br.x(br.x() < other.right() ? br.x() : other.right());
    br.y(br.y() < other.bottom() ? br.y() : other.bottom());
    _m_size = br - _m_topLeft;
    return *this;
}

template<class TCoord, class TDim>
TExtent<TCoord, TDim>& TExtent<TCoord, TDim>::operator|=(const TExtent& other)
{
    TPosition br = bottomRight();
    left(left() < other.left() ? left() : other.left());
    top(top() < other.top() ? top() : other.top());
    br.x(br.x() > other.right() ? br.x() : other.right());
    br.y(br.y() > other.bottom() ? br.y() : other.bottom());
    _m_size = br - _m_topLeft;
    return *this;
}

template<class TCoord1, class TDim1, class TCoord2, class TDim2>
inline const TExtent<TCoord1, TDim1> operator&(const TExtent<TCoord1, TDim1>& lhs, const TExtent<TCoord2, TDim2>& rhs)
{
    TExtent<TCoord1, TDim1> result = lhs;
    return result &= rhs;
}

template<class TCoord1, class TDim1, class TCoord2, class TDim2>
inline const TExtent<TCoord1, TDim1> operator|(const TExtent<TCoord1, TDim1>& lhs, const TExtent<TCoord2, TDim2>& rhs)
{
    TExtent<TCoord1, TDim1> result = lhs;
    return result |= rhs;
}

template<class TCoord1, class TDim1, class TCoord2, class TDim2>
inline bool intersect(const TExtent<TCoord1, TDim1>& lhs, const TExtent<TCoord2, TDim2>& rhs)
{
    return lhs.left() < rhs.right() && lhs.top() < rhs.bottom()
        && lhs.right() > rhs.left() && lhs.bottom() > rhs.top();
}

// Both the origin and the size of a tile extent are tile points.
typedef TPoint<unsigned int> TTilePoint;
typedef TExtent<TTilePoint::value_type, TTilePoint::value_type> TTileExtent;

#endif  /* HOMM3_POINT_H */
