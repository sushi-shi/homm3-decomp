// Integer geometry shared by the random map generator and its Voronoi
// subdivision.
#ifndef HOMM3_RMG_POINT_H
#define HOMM3_RMG_POINT_H

#include "va.h"

// Order: the point, the map position, then the vector. The unoptimized
// SoD 3.1 generator object emits the point's and the position's default
// constructors (0x5fd6a0, 0x5fd6c0) ahead of the vector's (0x5fd7f0), all
// three out of the precompiled header and ahead of the ten terrain masks
// (0x5fe4a0), so these types were defined in that order and before
// terrain.h was read.
// The three names are inferred from the joint SoD jump order, including
// the shared STL specializations (docs/reference/header-boundaries.md).
// The random map generator's signed geometry point. Retail's RMG direction
// table (cinit at 0x530da0) and the Voronoi code construct it by value,
// which separates it from the TPoint<int> of the shared placement code
// (Point.h), whose retained TPoint<unsigned int> constructor (0x5b76b0)
// takes its coordinates by reference. The absence
// of an atexit registration proves that destruction is trivial.
struct type_2d_point {
    int m_x;
    int m_y;

    type_2d_point() {}
    type_2d_point(int newX, int newY) : m_x(newX), m_y(newY) {}

    bool operator==(const type_2d_point& other) const
    {
        return m_x == other.m_x && m_y == other.m_y;
    }
    // Retail Mac sets the result on the first unequal component
    // (traceZoneBoundary 0x23de2c, 0x23e0e4): an || of two inequalities,
    // not a negated operator==.
    bool operator!=(const type_2d_point& other) const
    {
        return m_x != other.m_x || m_y != other.m_y;
    }
};

// The native distance callers pass the position's XY subobject as a type_2d_point
// value, without constructing another point. This shared base reproduces
// that conversion; the retained Windows constructor keeps offsets 0/4/8
// and the same twelve-byte position layout.
struct type_3d_point : type_2d_point {
    int m_z;

    type_3d_point() {}
    // SoD 0x5fd6f0 follows the default constructor in the precompiled
    // geometry header. It constructs the base and assigns all three
    // coordinates. Initializing the base with x and y instead changes
    // Complete's ground connection and seer hut expansions.
    VA(0x005355C0, 0x1A)
    OD_ADDRESS(0x5fd6f0, 0x3a)
    type_3d_point(int newX, int newY, int newZ)
    {
        m_x = newX;
        m_y = newY;
        m_z = newZ;
    }
};

struct type_2d_vector {
    int m_x;
    int m_y;

    type_2d_vector() {}
    type_2d_vector(int newX, int newY) : m_x(newX), m_y(newY) {}

    int length() const;
    type_2d_vector operator+(type_2d_vector other) const;
    // The /Od SoD 3.1 game's comparison (0x5fd9d0), the outline walks'
    // closure test.
    bool operator!=(const type_2d_vector& other) const
    {
        return m_x != other.m_x || m_y != other.m_y;
    }
    type_2d_vector operator*(int scale) const;
    type_2d_vector operator/(int divisor) const;
    // The analogous Graphics Gems vector dot is a tiny header inline. Retail
    // likewise expands both calls in buildVertices and retains no separate
    // body; the by-value operand also recovers that caller's register homes.
    // Mac multiplies the x components first in both circumcenter products
    // (0x25d048..0x25d074, 0x25d088..0x25d098). Byte-neutral in both Windows
    // images once the perpendicular is getRmgPerpendicular's; with the
    // constructed perpendicular, x first lowered the game's buildVertices
    // 96.19 -> 90.92.
    int dot(type_2d_vector other) const
    {
        return m_x * other.m_x + m_y * other.m_y;
    }
};

// Voronoi's circumcenter arithmetic separates displacement vectors from
// positions: vector+vector is a member call, point+vector and point-point
// are free calls. All carry two signed dwords; names remain provisional.
// Retail rmg.obj expands all five where its callers use them, while their
// retained bodies sit in the Voronoi object after buildVertices: header
// inline definitions, emitted by the object that still calls them.
VA(0x005FDCB0, 0x1E) // caller 0x5fdc49; thiscall, hidden result + eight-byte operand
inline type_2d_vector type_2d_vector::operator+(type_2d_vector other) const
{
    return type_2d_vector(m_x + other.m_x, m_y + other.m_y);
}

// Mac ground (0x243c40), road (0x24c18c), object-score (0x24288c)
// and coast (0x24ced0) callers copy both operands. SoD 3.1's free
// operator (0x5fdc00) calls the three-coordinate constructor.
inline type_3d_point operator+(type_3d_point position, type_2d_vector offset)
{
    return type_3d_point(position.m_x + offset.m_x, position.m_y + offset.m_y, position.m_z);
}

// One expression: Mac stores both products straight into the returned
// vector (computeRmgCircumcenter 0x25d078..0x25d084); a result local adds
// a second pair of stores there. Byte-neutral on Windows, the retained
// body included.
VA(0x005FDCD0, 0x1D) // caller 0x5fdc2f; thiscall, ret 8
inline type_2d_vector type_2d_vector::operator*(int scale) const
{
    return type_2d_vector(m_x * scale, m_y * scale);
}

// SoD 3.1 uses this scalar-first overload at 0x60c700 for all four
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

// Retail Mac copies the offset before adding it (connectJunctionEntrance
// 0x247d28..0x247d54, drawStraightZoneBoundary 0x23dc50): a by-value
// operand. The /Od SoD 3.1 game's body (0x60b4f0) takes the point as its
// first argument, not as this: a free operator.
inline type_2d_point& operator+=(type_2d_point& point, type_2d_vector offset)
{
    point.m_x += offset.m_x;
    point.m_y += offset.m_y;
    return point;
}

VA(0x005FDD20, 0x20)
inline type_2d_point operator+(type_2d_point point, type_2d_vector offset)
{
    return type_2d_point(point.m_x + offset.m_x, point.m_y + offset.m_y);
}

// The field-built result preserves all 32 retained bytes and improves the
// carveBranchingPaths expansion without adding a second arithmetic helper.
VA(0x005FDD40, 0x20)
inline type_2d_vector operator-(type_2d_point left, type_2d_point right)
{
    return type_2d_vector(left.m_x - right.m_x, left.m_y - right.m_y);
}

// The quarter turn (-y, x) of a displacement. Mac copies the whole vector
// into an eight-byte temporary and builds the turned one from that copy at
// all five sites: computeRmgCircumcenter 0x25d054..0x25d06c,
// drawIrregularZoneBoundary 0x23d978..0x23d998, drawIslandBoundary
// 0x23e618..0x23e638, carveBranchingPaths 0x2473c0..0x2473e0 and
// connectJunctionEntrance 0x247c88..0x247ca8: an inline taking its operand
// by value, like the operators around it. With it CodeWarrior emits
// computeRmgCircumcenter's 488 bytes word for word and the map editor's
// body is exact (90.29 -> 100); the three exact path callers stay exact in
// both images and the game's carveBranchingPaths gains (99.12 -> 99.26).
// Measured alternatives in the circumcenter: a const-reference operand
// (editor 55.06, no Mac copy), a const member (editor flat, the game's
// buildVertices 83.15, no Mac copy), the constructor written in place (the
// former form: editor 90.29). SoD 3.1 retains the operation at 0x60b580.
// The helper's name and whether it was a free function or a static
// member remain uncertain.
inline type_2d_vector getRmgPerpendicular(type_2d_vector vector)
{
    return type_2d_vector(-vector.m_y, vector.m_x);
}

// SoD 3.1 at 0x61dc30 takes the position by reference followed by
// both components of the step, like the planar overload at 0x60b4f0.
inline type_3d_point& operator+=(type_3d_point& position, type_2d_vector offset)
{
    position.m_x += offset.m_x;
    position.m_y += offset.m_y;
    return position;
}

SIZE(type_2d_point, 0x08);

#endif
