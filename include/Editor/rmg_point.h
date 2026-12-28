// Integer geometry shared by the random map generator and its Voronoi
// subdivision.
#ifndef HOMM3_RMG_POINT_H
#define HOMM3_RMG_POINT_H

#include "fixed_ints.h"

// These points can lie outside the map. A Voronoi edge, for example,
// may start outside a zone and enter the playable area partway along.
// Clip the edge before using one of its endpoints as a tile index.
//
//         x increases to the right
//         0  1  2  3  4
//     0   .  .  .  .  .       P = (1, 1)
//     1   .  P  .  .  .       Q = (4, 3)
//     2   .  .  .  .  .   Q - P = (3, 2)
//     3   .  .  .  .  Q
//     +y  v
//
// Subtracting two points gives a displacement. Adding that displacement
// to any point makes the same move, three tiles east and two south.
struct type_2d_point {
    i32 m_x;
    i32 m_y;

    type_2d_point() {}
    type_2d_point(i32 newX, i32 newY) : m_x(newX), m_y(newY) {}

    bool operator==(const type_2d_point& other) const;
    bool operator!=(const type_2d_point& other) const;
};

// A level is a separate plane. Projecting a position onto its x and y
// coordinates discards the level. Compare z first when testing whether
// two positions refer to the same tile.
//
//       surface (z = 0)       underground (z = 1)
//           . . .                   . . .
//           . A .                   . B .
//           . . .                   . . .
//
// A and B have the same planar coordinates. Their planar distance is zero
// even when reaching B requires walking to a subterranean gate.
struct type_3d_point : type_2d_point {
    i32 m_z;

    type_3d_point() {}
    type_3d_point(i32 newX, i32 newY, i32 newZ)
    {
        m_x = newX;
        m_y = newY;
        m_z = newZ;
    }
};

inline bool type_2d_point::operator==(const type_2d_point& other) const
{
    return m_x == other.m_x && m_y == other.m_y;
}

inline bool type_2d_point::operator!=(const type_2d_point& other) const
{
    return m_x != other.m_x || m_y != other.m_y;
}

struct type_2d_vector {
    i32 m_x;
    i32 m_y;

    type_2d_vector() {}
    type_2d_vector(i32 newX, i32 newY) : m_x(newX), m_y(newY) {}

    // length() truncates the Euclidean length to an integer. The
    // displacements (1, 0) and (1, 1) both have length 1.
    i32 length() const;
    type_2d_vector operator+(type_2d_vector other) const;
    bool operator!=(const type_2d_vector& other) const;
    type_2d_vector operator*(i32 scale) const;
    type_2d_vector operator/(i32 divisor) const;
    // The dot product measures how far a displacement runs along
    // another vector, scaled by that vector's length. Its sign alone
    // puts a point on one side of a perpendicular through the origin.
    //
    //             dot < 0  |  dot > 0
    //                      |
    //                      O----------> axis
    //                      |
    //                   dot = 0
    i32 dot(type_2d_vector other) const
    {
        return m_x * other.m_x + m_y * other.m_y;
    }
};

inline bool type_2d_vector::operator!=(const type_2d_vector& other) const
{
    return m_x != other.m_x || m_y != other.m_y;
}

// Adding displacements is a member operation. Adding a displacement to
// a point or subtracting two points uses the free operators below.
inline type_2d_vector type_2d_vector::operator+(type_2d_vector other) const
{
    return type_2d_vector(m_x + other.m_x, m_y + other.m_y);
}

inline type_2d_vector type_2d_vector::operator*(i32 scale) const
{
    return type_2d_vector(m_x * scale, m_y * scale);
}

inline type_2d_vector operator*(i32 scale, type_2d_vector offset)
{
    return type_2d_vector(offset.m_x * scale, offset.m_y * scale);
}

inline type_2d_vector type_2d_vector::operator/(i32 divisor) const
{
    return type_2d_vector(m_x / divisor, m_y / divisor);
}

inline type_2d_point& operator+=(type_2d_point& point, type_2d_vector offset)
{
    point.m_x += offset.m_x;
    point.m_y += offset.m_y;
    return point;
}

inline type_3d_point& operator+=(type_3d_point& position, type_2d_vector offset)
{
    position.m_x += offset.m_x;
    position.m_y += offset.m_y;
    return position;
}

inline type_3d_point operator+(type_3d_point position, type_2d_vector offset)
{
    return type_3d_point(position.m_x + offset.m_x, position.m_y + offset.m_y, position.m_z);
}

inline type_2d_point operator+(type_2d_point point, type_2d_vector offset)
{
    return type_2d_point(point.m_x + offset.m_x, point.m_y + offset.m_y);
}

inline type_2d_vector operator-(type_2d_point left, type_2d_point right)
{
    return type_2d_vector(left.m_x - right.m_x, left.m_y - right.m_y);
}

// A perpendicular to the segment from A to B. The formula is a left
// turn on Cartesian axes. On the map, y grows down the screen, so an
// eastward segment produces a southward perpendicular.
//
//               +x
//         A ----------> B      B - A = (4, 0)
//         |                    rotate_left(B - A) = (0, 4)
//         |
//         v +y
//
// A zone boundary can wander to either side of the straight line by
// adding or subtracting a fraction of this perpendicular. The Voronoi
// construction uses it to follow the perpendicular bisector instead.
inline type_2d_vector rotate_left(type_2d_vector vector)
{
    return type_2d_vector(-vector.m_y, vector.m_x);
}

#endif
