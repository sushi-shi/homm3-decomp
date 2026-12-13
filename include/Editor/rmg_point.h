// Integer geometry shared by the random map generator and its Voronoi
// subdivision. Mac retains orientation immediately before squared distance.
// VC6 emits both behind addSite and the operators behind buildVertices
// when the Voronoi source reads these definitions before the containers.
#ifndef HOMM3_RMG_POINT_H
#define HOMM3_RMG_POINT_H

#include "va.h"

struct TRmgVector {
    int m_x;
    int m_y;

    TRmgVector() {}
    TRmgVector(int newX, int newY) : m_x(newX), m_y(newY) {}

    int length() const;
    TRmgVector operator+(TRmgVector other) const;
    // The /Od SoD 3.1 game's comparison (0x5fd9d0), the outline walks'
    // closure test.
    bool operator!=(const TRmgVector& other) const
    {
        return m_x != other.m_x || m_y != other.m_y;
    }
    TRmgVector operator*(int scale) const;
    TRmgVector operator/(int divisor) const;
    // The analogous Graphics Gems vector dot is a tiny header inline. Retail
    // likewise expands both calls in buildVertices and retains no separate
    // body; the by-value operand also recovers that caller's register homes.
    // Mac multiplies the x components first in both circumcenter products
    // (0x25d048..0x25d074, 0x25d088..0x25d098). Byte-neutral in both Windows
    // images once the perpendicular is getRmgPerpendicular's; with the
    // constructed perpendicular, x first lowered the game's buildVertices
    // 96.19 -> 90.92.
    int dot(TRmgVector other) const
    {
        return m_x * other.m_x + m_y * other.m_y;
    }
};

// The random map generator's signed geometry point. Retail's RMG direction
// table (cinit at 0x530da0) and the Voronoi code construct it by value,
// which separates it from the TPoint<int> of the shared placement code
// (Point.h), whose retained TPoint<unsigned int> constructor (0x5b76b0)
// takes its coordinates by reference. The name is provisional. The absence
// of an atexit registration proves that destruction is trivial. The
// comparator is independently used by the RMG set cluster.
struct TRmgPoint {
    int m_x;
    int m_y;

    TRmgPoint() {}
    TRmgPoint(int newX, int newY) : m_x(newX), m_y(newY) {}

    bool operator==(const TRmgPoint& other) const
    {
        return m_x == other.m_x && m_y == other.m_y;
    }
    // Retail Mac sets the result on the first unequal component
    // (traceZoneBoundary 0x23de2c, 0x23e0e4): an || of two inequalities,
    // not a negated operator==.
    bool operator!=(const TRmgPoint& other) const
    {
        return m_x != other.m_x || m_y != other.m_y;
    }

    bool operator<(const TRmgPoint& other) const
    {
        return m_y < other.m_y || (m_y == other.m_y && m_x < other.m_x);
    }
};

// Retail Mac copies the offset before adding it (connectJunctionEntrance
// 0x247d28..0x247d54, drawStraightZoneBoundary 0x23dc50): a by-value
// operand. The /Od SoD 3.1 game's body (0x60b4f0) takes the point as its
// first argument, not as this: a free operator.
inline TRmgPoint& operator+=(TRmgPoint& point, TRmgVector offset)
{
    point.m_x += offset.m_x;
    point.m_y += offset.m_y;
    return point;
}

// Voronoi's circumcenter arithmetic separates displacement vectors from
// positions: vector+vector is a member call, point+vector and point-point
// are free calls. All carry two signed dwords; names remain provisional.
// Retail rmg.obj expands all five where its callers use them, while their
// retained bodies sit in the Voronoi object after buildVertices: header
// inline definitions, emitted by the object that still calls them.
VA(0x005FDCB0, 0x1E) // caller 0x5fdc49; thiscall, hidden result + eight-byte operand
inline TRmgVector TRmgVector::operator+(TRmgVector other) const
{
    return TRmgVector(m_x + other.m_x, m_y + other.m_y);
}

// One expression: Mac stores both products straight into the returned
// vector (computeRmgCircumcenter 0x25d078..0x25d084); a result local adds
// a second pair of stores there. Byte-neutral on Windows, the retained
// body included.
VA(0x005FDCD0, 0x1D) // caller 0x5fdc2f; thiscall, ret 8
inline TRmgVector TRmgVector::operator*(int scale) const
{
    return TRmgVector(m_x * scale, m_y * scale);
}

// SoD 3.1 uses this scalar-first overload at 0x60c700 for all four
// intersections in clipRmgBoundaryPoint. It takes the vector by value.
inline TRmgVector operator*(int scale, TRmgVector offset)
{
    return TRmgVector(offset.m_x * scale, offset.m_y * scale);
}

VA(0x005FDCF0, 0x25) // callers 0x5fdc36/0x5fdc50; signed division, ret 8
inline TRmgVector TRmgVector::operator/(int divisor) const
{
    return TRmgVector(m_x / divisor, m_y / divisor);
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
// former form: editor 90.29). No retained body and no native symbol: the
// name is role-derived, and free function against static member is not
// decided by any byte.
inline TRmgVector getRmgPerpendicular(TRmgVector vector)
{
    return TRmgVector(-vector.m_y, vector.m_x);
}

VA(0x005FDD20, 0x20)
inline TRmgPoint operator+(TRmgPoint point, TRmgVector offset)
{
    return TRmgPoint(point.m_x + offset.m_x, point.m_y + offset.m_y);
}

// The field-built result preserves all 32 retained bytes and improves the
// carveBranchingPaths expansion without adding a second arithmetic helper.
VA(0x005FDD40, 0x20)
inline TRmgVector operator-(TRmgPoint left, TRmgPoint right)
{
    return TRmgVector(left.m_x - right.m_x, left.m_y - right.m_y);
}

// Complete-only Voronoi addSite 0x5fd790 passes whole site positions to
// retained integer predicates. Aggregate-by-value arguments occupy the
// stack under /Gr: orientation 0x5fdae0 returns with ret 0x18, distance
// 0x5fdb10 with ret 0x10. Names describe the proven geometry operations.
VA(0x005fdae0, 0x2b)
MAC_ADDRESS(0x25c2b4, 0x50) // anchor-callee 0x5fd937/0x5fd97e; Complete-only
inline int getRmgPointOrientation(TRmgPoint first, TRmgPoint second, TRmgPoint third)
{
    return (second.m_x - first.m_x) * (third.m_y - first.m_y)
        - (second.m_y - first.m_y) * (third.m_x - first.m_x);
}

// addSite keeps its call. carveBranchingPaths squares its offset in place
// (Mac 0x24761c..0x24763c: x first, no operand copies), not through this body.
// One expression, no difference locals: the map editor's isPointOnSegment
// (0x4cc6f2) computes the edge first and forms each endpoint distance at its
// own test, which VC6 /O1 does only when the whole distance is a single-use
// expression; with dy and dx locals it kept all four differences ahead of
// the edge (59.01). The retained game body and addSite's three calls are
// byte-identical either way, and Mac 0x25c3b4 adds the x square to the y
// square as written here; the y term first lowers the retained body (99.71).
VA(0x005FDB10, 0x21)
MAC_ADDRESS(0x25c3b4, 0x38) // anchor-callee addSite; Complete-only, ret 0x10; MAC_ABSTRACTION_FROM(tokens1:311342e68a5c,100.0000): aa93e92de's retail object split makes the squared distance a header inline body that carveBranchingPaths expands; CodeWarrior emits no out-of-line copy for addSite's call.
inline int getRmgSquaredDistance(TRmgPoint first, TRmgPoint second)
{
    return (first.m_x - second.m_x) * (first.m_x - second.m_x)
        + (first.m_y - second.m_y) * (first.m_y - second.m_y);
}

SIZE(TRmgPoint, 0x08);

#endif
