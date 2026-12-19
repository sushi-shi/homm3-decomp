// Integer geometry shared by the random map generator and its Voronoi
// subdivision.
#ifndef HOMM3_RMG_POINT_H
#define HOMM3_RMG_POINT_H

#include "va.h"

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
//
// Evidence: SoD 3.1 emits the points at 0x5fd6a0 and 0x5fd6c0 and the vectors
// at 0x5fd7f0 and 0x5fd8c0. See docs/reference/header-boundaries.md.
struct type_2d_point {
    int m_x;
    int m_y;

    type_2d_point() {}
    type_2d_point(int newX, int newY) : m_x(newX), m_y(newY) {}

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
    int m_z;

    type_3d_point() {}
    // Evidence: SoD 3.1 at 0x5fd6f0 default-constructs the base, then assigns
    // x, y and z.
    VA(0x005355C0, 0x1A)
    OD_ADDRESS(0x5fd6f0, 0x3a)
    type_3d_point(int newX, int newY, int newZ)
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

// Evidence: Mac traceZoneBoundary stops at the first mismatch (0x23de2c and
// 0x23e0e4).
inline bool type_2d_point::operator!=(const type_2d_point& other) const
{
    return m_x != other.m_x || m_y != other.m_y;
}

struct type_2d_vector {
    int m_x;
    int m_y;

    type_2d_vector() {}
    type_2d_vector(int newX, int newY) : m_x(newX), m_y(newY) {}

    // length() truncates the Euclidean length to an integer. The
    // displacements (1, 0) and (1, 1) both have length 1.
    int length() const;
    type_2d_vector operator+(type_2d_vector other) const;
    bool operator!=(const type_2d_vector& other) const;
    type_2d_vector operator*(int scale) const;
    type_2d_vector operator/(int divisor) const;
    // The dot product measures how far a displacement runs along
    // another vector, scaled by that vector's length. Its sign alone
    // puts a point on one side of a perpendicular through the origin.
    //
    //             dot < 0  |  dot > 0
    //                      |
    //                      O----------> axis
    //                      |
    //                   dot = 0
    //
    // Evidence: Mac forms the x product first in both circumcenter
    // calculations at 0x25d048 and 0x25d088.
    int dot(type_2d_vector other) const
    {
        return m_x * other.m_x + m_y * other.m_y;
    }
};

// Evidence: SoD tests whether the outline walk has closed at 0x5fd9d0.
inline bool type_2d_vector::operator!=(const type_2d_vector& other) const
{
    return m_x != other.m_x || m_y != other.m_y;
}

// Adding displacements is a member operation. Adding a displacement to
// a point or subtracting two points uses the free operators below.
VA(0x005FDCB0, 0x1E) // caller 0x5fdc49; thiscall, hidden result + eight-byte operand
inline type_2d_vector type_2d_vector::operator+(type_2d_vector other) const
{
    return type_2d_vector(m_x + other.m_x, m_y + other.m_y);
}

// Evidence: Mac stores both products directly in the returned vector at
// 0x25d078.
VA(0x005FDCD0, 0x1D) // caller 0x5fdc2f; thiscall, ret 8
inline type_2d_vector type_2d_vector::operator*(int scale) const
{
    return type_2d_vector(m_x * scale, m_y * scale);
}

// Evidence: SoD 3.1 uses this scalar-first overload at 0x60c700 for all four
// intersections in clipRmgBoundaryPoint. It takes the vector by value.
inline type_2d_vector operator*(int scale, type_2d_vector offset)
{
    return type_2d_vector(offset.m_x * scale, offset.m_y * scale);
}

VA(0x005FDCF0, 0x25) // callers 0x5fdc36/0x5fdc50; signed division, ret 8
inline type_2d_vector type_2d_vector::operator/(int divisor) const
{
    return type_2d_vector(m_x / divisor, m_y / divisor);
}

// Evidence: SoD 3.1 at 0x60b4f0 takes a point reference followed by a vector
// value. Mac copies the vector at 0x247d28 and 0x23dc50.
inline type_2d_point& operator+=(type_2d_point& point, type_2d_vector offset)
{
    point.m_x += offset.m_x;
    point.m_y += offset.m_y;
    return point;
}

// Evidence: SoD 3.1 at 0x61dc30 takes the position by reference followed by
// both components of the step, like the planar overload at 0x60b4f0.
inline type_3d_point& operator+=(type_3d_point& position, type_2d_vector offset)
{
    position.m_x += offset.m_x;
    position.m_y += offset.m_y;
    return position;
}

// Evidence: Mac ground (0x243c40), road (0x24c18c), object-score (0x24288c)
// and coast (0x24ced0) callers copy both operands. SoD 3.1's free operator
// (0x5fdc00) calls the three-coordinate constructor.
inline type_3d_point operator+(type_3d_point position, type_2d_vector offset)
{
    return type_3d_point(position.m_x + offset.m_x, position.m_y + offset.m_y, position.m_z);
}

VA(0x005FDD20, 0x20)
inline type_2d_point operator+(type_2d_point point, type_2d_vector offset)
{
    return type_2d_point(point.m_x + offset.m_x, point.m_y + offset.m_y);
}

VA(0x005FDD40, 0x20)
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
//
// Evidence: SoD 3.1 at 0x60b580 and the Mac copies at 0x25d054, 0x23d978,
// 0x23e618, 0x2473c0 and 0x247c88 support a free function taking its vector by
// value.
inline type_2d_vector rotate_left(type_2d_vector vector)
{
    return type_2d_vector(-vector.m_y, vector.m_x);
}

SIZE(type_2d_point, 0x08);

#endif
