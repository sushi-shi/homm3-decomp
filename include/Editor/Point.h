// A tile extent stores its top-left corner and its size.
// The right and bottom edges are exclusive.
#ifndef HOMM3_POINT_H
#define HOMM3_POINT_H

#include "fixed_ints.h"

template<class T>
class TPoint {
public:
    typedef T value_type;

    TPoint() {}
    TPoint(const T& x, const T& y) : m_x(x), m_y(y) {}
    template<class U>
    TPoint(const TPoint<U>& other) : m_x(other.x()), m_y(other.y()) {}

    void x(const T& newX) { m_x = newX; }
    void y(const T& newY) { m_y = newY; }
    T x() const { return m_x; }
    T y() const { return m_y; }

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

template<class T1, class T2>
bool operator==(const TPoint<T1>& lhs, const TPoint<T2>& rhs)
{
    return lhs.x() == rhs.x() && lhs.y() == rhs.y();
}

template<class T1, class T2>
bool operator!=(const TPoint<T1>& lhs, const TPoint<T2>& rhs)
{
    return !(lhs == rhs);
}

// Row-major order (y, then x): the order of TerrainPlacement.cpp's tile sets.
template<class T1, class T2>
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
typedef TPoint<u32> TTilePoint;
typedef TExtent<TTilePoint::value_type, TTilePoint::value_type> TTileExtent;

#endif
