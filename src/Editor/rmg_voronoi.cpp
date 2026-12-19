// Build a Delaunay triangulation of zone centres. Two centres joined
// by an edge have neighbouring Voronoi cells. The two triangles
// incident to that edge give the endpoints of the zone boundary.
//
//          C           A, B, C, D are sites
//         /|\          x = centre of the circle through A, B, C
//        / x \         y = centre of the circle through A, B, D
//       A--+--B        x to y is the Voronoi boundary for A and B
//        \ y /         A to B is a Delaunay edge
//         \|/
//          D
//
// Evidence: Complete groups these operations at 0x5fceb0..0x5fdf45.
// See docs/reference/rmg-voronoi-provenance.md for the integer geometry
// and the comparison with the Graphics Gems implementation.
#include "va.h"
#include "rmg_point.h"

#include <utility>
#include <math.h>

#include "rmg.h"

// The vector's length, rounded down.
VA(0x005fceb0, 0x39)
MAC_ADDRESS(0x25c018, 0x64)
OD_ADDRESS(0x7255f0, 0x46)
int type_2d_vector::length() const
{
    return static_cast<int>(sqrt(static_cast<double>(m_x * m_x + m_y * m_y)));
}

// A new edge between two sites: this half runs from the first site, and
// its twin, made here, from the second.
VA(0x005fcef0, 0x6c)
MAC_ADDRESS(0x25c07c, 0x98)
OD_ADDRESS(0x725650, 0xbd)
type_edge::type_edge(
    type_2d_point sitePosition, type_map_zone* zone, type_2d_point twinSitePosition, type_map_zone* twinZone)
{
    m_zone = zone;
    m_sitePosition = sitePosition;
    m_twin = new type_edge(twinSitePosition, twinZone, this);
    initialize();
}

// Build the reverse half of an edge. Its twin already exists.
//
// Evidence: Body assignments here keep the allocation path in
// create_edge. Initializers change the second insertion.
MAC_ADDRESS(0x25c114, 0x50)
type_edge::type_edge(
    type_2d_point sitePosition, type_map_zone* zone, type_edge* twin)
{
    m_sitePosition = sitePosition;
    m_zone = zone;
    m_twin = twin;
    initialize();
}

// Both halves start in a ring of one at their respective sites.
//
// Evidence: Mac keeps this helper. Duplicating the stores in the
// constructors changes which vector calls survive in create_edge.
MAC_ADDRESS(0x25c164, 0x20)
void type_edge::initialize()
{
    m_next = this;
    m_previous = this;
    m_vertexComputed = false;
    m_vertex.m_x = -1;
    m_vertex.m_y = -1;
}

// Splice joins two rings or splits one. Swap the back links first,
// while each edge still points to its old successor.
//
//      before                  after
//      a <--> c                a <--> d
//      b <--> d                b <--> c
//
// Evidence: Chinese SoD 0x725800 calls swap on both pairs directly.
VA(0x005fcf60, 0x31)
MAC_ADDRESS(0x25c184, 0x34)
void type_edge::splice(type_edge* other)
{
    std::swap(m_next->m_previous, other->m_next->m_previous);
    std::swap(m_next, other->m_next);
}

// Unlink each half from the ring at its own origin.
VA(0x005fcfa0, 0x61)
MAC_ADDRESS(0x25c1b8, 0x4c)
OD_ADDRESS(0x725860, 0x43)
void type_edge::disconnect()
{
    type_edge* previous = m_previous;
    type_edge* twinPrevious = m_twin->m_previous;
    splice(previous);
    m_twin->splice(twinPrevious);
}

// Flip a shared diagonal. Save both neighbours before disconnecting
// the edge so the two new endpoints can be found through their twins.
//
//           C                    C
//          / \                  /|\    replace AB with CP
//         A---B       ->       A | B
//          \ /                  \|/
//           P                    P
//
// Evidence: The editor at 0x4cc68e and Mac at 0x25c204 pass the
// edge as the receiver. The Chinese SoD jump fits rotate.
MAC_ADDRESS(0x25c204, 0xb0)
void type_edge::rotate()
{
    type_edge* previous = m_previous;
    type_edge* twinPrevious = m_twin->m_previous;
    disconnect();
    m_zone = previous->m_twin->m_zone;
    m_sitePosition = previous->m_twin->m_sitePosition;
    m_twin->m_zone = twinPrevious->m_twin->m_zone;
    m_twin->m_sitePosition = twinPrevious->m_twin->m_sitePosition;
    splice(previous->m_twin->m_previous);
    m_twin->splice(twinPrevious->m_twin->m_previous);
}

// Twice the signed area of the triangle. On the map, y grows down,
// so a positive value looks clockwise.
//
// Evidence: The game passes all three points by value at 0x5fdae0.
VA(0x005fdae0, 0x2b)
MAC_ADDRESS(0x25c2b4, 0x50)
OD_ADDRESS(0x725a30, 0x30)
static int getRmgPointOrientation(type_2d_point first, type_2d_point second, type_2d_point third)
{
    return (second.m_x - first.m_x) * (third.m_y - first.m_y)
        - (second.m_y - first.m_y) * (third.m_x - first.m_x);
}

// This is counterclockwise in the usual Cartesian convention.
//
// Evidence: Mac keeps this layer between the side test and the
// area calculation. In Complete, insert calls the area routine and
// locate_edge expands all three operations.
MAC_ADDRESS(0x25c304, 0x68)
static bool isRmgCounterClockwise(type_2d_point first, type_2d_point second, type_2d_point third)
{
    return getRmgPointOrientation(first, second, third) > 0;
}

// Reverse the last two points to test the right side of the edge.
//
// Evidence: Mac 0x25c36c and SoD 0x725990 both take the edge first.
MAC_ADDRESS(0x25c36c, 0x48)
bool type_edge::point_is_right(type_2d_point point) const
{
    return isRmgCounterClockwise(m_sitePosition, point, m_twin->m_sitePosition);
}

// Evidence: Mac 0x25c3b4 evaluates x first. Computing the distance
// in one expression lets the editor at 0x4cc6f2 delay each endpoint
// calculation until its test. Separate dx and dy variables prevent it.
VA(0x005FDB10, 0x21)
MAC_ADDRESS(0x25c3b4, 0x38)
OD_ADDRESS(0x725b80, 0x30)
static int getRmgSquaredDistance(type_2d_point first, type_2d_point second)
{
    return (first.m_x - second.m_x) * (first.m_x - second.m_x)
        + (first.m_y - second.m_y) * (first.m_y - second.m_y);
}

// First rule out points beyond either end of the segment. Then
// check that the point is exactly on the line. All distances are squared.
//
//    reject       test the line       reject
//       .   A---------P----------B        .
//           |<-- AP ->|<-- PB -->|
//           |<------- AB ------->|
//
// Evidence: Mac 0x25c3ec and Complete 0x5fd790 evaluate AP, PB,
// then AB before comparing. The editor computes AB first. Reading
// the origin directly avoids a second copy of its coordinates.
MAC_ADDRESS(0x25c3ec, 0xf8)
bool type_edge::point_on_edge(type_2d_point point) const
{
    type_2d_point opposite = m_twin->m_sitePosition;
    int firstDistance = getRmgSquaredDistance(point, m_sitePosition);
    int secondDistance = getRmgSquaredDistance(point, opposite);
    int edgeDistance = getRmgSquaredDistance(m_sitePosition, opposite);
    if (firstDistance > edgeDistance || secondDistance > edgeDistance)
        return false;
    int dx = opposite.m_x - m_sitePosition.m_x;
    int dy = opposite.m_y - m_sitePosition.m_y;
    int value = dy * point.m_x - dx * point.m_y
        - (dy * m_sitePosition.m_x - dx * m_sitePosition.m_y);
    return value == 0;
}

// Start with an enclosing square. Its four corners have no zones.
// The fifth edge splits the square into the first two triangles.
//
//   first --1--> second      (-200,-200) to (400,400)
//     ^  \         |          x grows right
//     4    5       2          y grows down
//     |      \     v
//   fourth <-3-- third
VA(0x005fd010, 0x316)
MAC_ADDRESS(0x25c4e4, 0x14c)
OD_ADDRESS(0x725bc0, 0x17a)
type_triangle_map::type_triangle_map()
{
    type_2d_point first(-200, -200);
    type_2d_point second(400, -200);
    type_2d_point third(400, 400);
    type_2d_point fourth(-200, 400);
    type_edge* firstEdge = create_edge(first, NULL, second, NULL);
    type_edge* secondEdge = create_edge(second, NULL, third, NULL);
    type_edge* thirdEdge = create_edge(third, NULL, fourth, NULL);
    type_edge* fourthEdge = create_edge(fourth, NULL, first, NULL);
    firstEdge->get_reverse_edge()->splice(secondEdge);
    secondEdge->get_reverse_edge()->splice(thirdEdge);
    thirdEdge->get_reverse_edge()->splice(fourthEdge);
    fourthEdge->get_reverse_edge()->splice(firstEdge);
    connect(fourthEdge, thirdEdge);
    m_startingEdge = firstEdge;
}

// Each half appears once in m_edges. Twins never delete each other.
VA(0x005fd330, 0x58)
MAC_ADDRESS(0x25c6b4, 0xa4)
OD_ADDRESS(0x725da0, 0x8f)
type_triangle_map::~type_triangle_map()
{
    unsigned int index;
    for (index = 0; index < m_edges.size(); ++index)
        delete m_edges[index];
}

// Makes an edge and keeps both its halves in m_edges, which owns them.
VA(0x005fd390, 0x21c)
MAC_ADDRESS(0x25c758, 0x170)
OD_ADDRESS(0x725e60, 0xb9)
type_edge* type_triangle_map::create_edge(
    const type_2d_point first, type_map_zone* const firstZone,
    const type_2d_point second, type_map_zone* const secondZone)
{
    type_edge* const edge = new type_edge(first, firstZone, second, secondZone);
    m_edges.push_back(edge);
    m_edges.push_back(edge->get_reverse_edge());
    return edge;
}

// Erasing the first pointer moves everything that follows it. Look
// up the twin in the shortened vector before deleting the pair.
VA(0x005fd5b0, 0xff)
MAC_ADDRESS(0x25c8c8, 0x100)
OD_ADDRESS(0x725f50, 0xfe)
void type_triangle_map::delete_edge(type_edge* edge)
{
    edge->disconnect();
    unsigned int index;
    for (index = 0; index < m_edges.size(); ++index) {
        if (m_edges[index] == edge)
            break;
    }
    m_edges.erase(m_edges.begin() + index);
    type_edge* twin = edge->get_reverse_edge();
    for (index = 0; index < m_edges.size(); ++index) {
        if (m_edges[index] == twin)
            break;
    }
    m_edges.erase(m_edges.begin() + index);
    delete edge;
    delete twin;
}

// Walk from the last insertion to a triangle containing the point.
// At an existing site, return an edge that starts there.
VA(0x005fd6b0, 0xd7)
MAC_ADDRESS(0x25c9c8, 0x124)
OD_ADDRESS(0x726090, 0x115)
type_edge* type_triangle_map::locate_edge(type_2d_point point)
{
    type_edge* edge = m_startingEdge;
    while (1) {
        if (point == edge->get_start_point())
            return edge;
        if (point == edge->get_end_point())
            return edge->get_reverse_edge();
        if (edge->point_is_right(point)) {
            edge = edge->get_reverse_edge();
            continue;
        }
        type_edge* next = edge->get_next();
        if (!next->point_is_right(point)) {
            edge = next;
            continue;
        }
        type_edge* previous = edge->get_reverse_edge()->get_previous()->get_reverse_edge();
        if (previous->point_is_right(point))
            return edge;
        edge = previous;
    }
}

// Join the destination of first to the origin of second.
//
//       A --first--> B --new--> C --second--> D
//
// Evidence: Chinese SoD 0x7261f0 gets both the zone and the previous
// edge through the first edge's twin.
MAC_ADDRESS(0x25caec, 0x94)
type_edge* type_triangle_map::connect(type_edge* first, type_edge* second)
{
    type_edge* edge = create_edge(first->get_end_point(),
        first->get_reverse_edge()->get_zone(), second->get_start_point(), second->get_zone());
    edge->splice(first->get_reverse_edge()->get_previous());
    edge->get_reverse_edge()->splice(second);
    return edge;
}

// Decide whether P lies inside the circle through A, B and C.
// For this ordering, a positive determinant calls for an edge flip.
// A point on the circle leaves the current diagonal in place.
//
// Evidence: Mac 0x25cb80 and SoD 0x726520 calculate the four areas
// before the squares. The products need 64 bits. Combining the terms
// into one expression changes the editor's arithmetic.
MAC_ADDRESS(0x25cb80, 0x1c4)
VA_AT(h3maped, 0x004ccc7a, 0xef)
static bool isRmgPointInsideCircle(type_2d_point first, type_2d_point second,
    type_2d_point third, type_2d_point point)
{
    int firstArea = getRmgPointOrientation(second, third, point);
    int secondArea = getRmgPointOrientation(first, third, point);
    int thirdArea = getRmgPointOrientation(first, second, point);
    int pointArea = getRmgPointOrientation(first, second, third);
    __int64 firstSquare = first.m_x * first.m_x + first.m_y * first.m_y;
    __int64 secondSquare = second.m_x * second.m_x + second.m_y * second.m_y;
    __int64 thirdSquare = third.m_x * third.m_x + third.m_y * third.m_y;
    __int64 pointSquare = point.m_x * point.m_x + point.m_y * point.m_y;
    firstSquare *= firstArea;
    secondSquare *= secondArea;
    thirdSquare *= thirdArea;
    pointSquare *= pointArea;
    __int64 determinant = firstSquare - secondSquare + thirdSquare - pointSquare;
    return determinant > 0;
}

// A duplicate site keeps its original zone. A site inside a triangle
// gets three spokes. On a shared edge, remove that edge first so all
// four corners of the two triangles can connect to the new site.
//
//        A               A                A
//       /|\             / \              /|\    * = new point on BC
//      / P \           B-*-C     ->     B-P-C
//     / / \ \           \ /              \|/
//    B-------C           D                D
//
// Walk the old perimeter, flipping any diagonal that fails the circle
// test. A flip exposes another edge to check before moving on.
VA(0x005fd790, 0x348)
MAC_ADDRESS(0x25cd44, 0x218)
void type_triangle_map::insert(type_2d_point point, type_map_zone* zone)
{
    type_edge* edge = locate_edge(point);
    if (point == edge->get_start_point() || point == edge->get_end_point())
        return;
    if (edge->point_on_edge(point)) {
        edge = edge->get_previous();
        delete_edge(edge->get_next());
    }
    type_edge* base = create_edge(edge->get_start_point(), edge->get_zone(), point, zone);
    base->splice(edge);
    m_startingEdge = base;
    do {
        base = connect(edge, base->get_reverse_edge());
        edge = base->get_previous();
    } while (edge->get_reverse_edge()->get_previous() != m_startingEdge);

    do {
        type_edge* previous = edge->get_previous();
        // Dead in retail (never read; SoD 3.1 /Od 0x7263d2, unconfirmed in Complete):
        // This walk saves both neighbours, but only uses the first.
        type_edge* twinPrevious = edge->get_reverse_edge()->get_previous();
        if (edge->point_is_right(previous->get_end_point())
            && isRmgPointInsideCircle(edge->get_start_point(),
                previous->get_end_point(), edge->get_end_point(), point)) {
            edge->rotate();
            edge = edge->get_previous();
        } else {
            if (edge->get_next() == m_startingEdge)
                return;
            edge = edge->get_next()->get_next()->get_reverse_edge();
        }
    } while (true);
}

// Evidence: The enclosing square constructor inserts four-byte edge
// pointers into m_edges at seven sites from 0x5fd091 to 0x5fd1d3.
VA_COMPGEN(0x005fdd60, 0x1b1, VECTOR_INSERT_SINGLE, type_edge)

// Evidence: create_edge and the insertion above use this word fill.
// The widget vectors use a different copy at 0x48d940.
VA_COMPGEN(0x005fdf20, 0x26, VECTOR_UFILL, type_edge)

// The centre lies on the perpendicular bisector of the first side.
// Apply the perpendicular offset before halving. Both divisions
// truncate towards zero, so changing their order can move a border.
//
//               third
//              /     \     site opposite the axis
//             /   o   \     o = circumcenter
//            /    |    \     perpendicular bisector
//      origin-----+-----second
//            <--- axis --->
//
// Evidence: The editor at 0x4ccd69 and Mac at 0x25d1e8 pass the three
// sites by value. Mac copies the axis into rotate_left at 0x25d054.
// A separate denominator changes both Windows builds.
MAC_ADDRESS(0x25cf5c, 0x1e8)
VA_AT(h3maped, 0x004ccd69, 0x93)
type_2d_point circumcenter(type_2d_point origin, type_2d_point second, type_2d_point third)
{
    type_2d_vector axis = second - origin;
    type_2d_vector perpendicular = rotate_left(axis);
    type_2d_vector secondSide = third - second;
    type_2d_vector thirdSide = origin - third;
    return origin + (axis + perpendicular * secondSide.dot(thirdSide)
        / perpendicular.dot(thirdSide)) / 2;
}

// Each triangle has just one Voronoi vertex. Starting with A -> B,
// next gives A -> C. Reverse that edge to visit C -> A, then repeat
// for B -> C. Store the same position on all three directed edges.
//
//     A -> B      next, twin      C -> A      next, twin      B -> C
//       |                           |                           |
//       +---------------------------+---------------------------+
//                                   |
//                           circumcenter(A,B,C)
VA(0x005FDB40, 0x16E)
VA_AT(h3maped, 0x004ccdfc, 0x99)
MAC_ADDRESS(0x25d144, 0x12c)
void type_triangle_map::compute_voronoi_vertices()
{
    unsigned int index;
    type_edge* edge;
    type_2d_point first;
    type_2d_point second;
    type_2d_point third;
    type_2d_point position;
    for (index = 0; index < m_edges.size(); ++index) {
        edge = m_edges[index];
        if (!edge->get_zone())
            continue;
        if (edge->voronoi_vertex_is_set())
            continue;
        first = edge->get_start_point();
        second = edge->get_end_point();
        third = edge->get_next()->get_end_point();
        position = circumcenter(first, second, third);
        edge->set_voronoi_vertex(position);
        edge = edge->get_next()->get_reverse_edge();
        edge->set_voronoi_vertex(position);
        edge = edge->get_next()->get_reverse_edge();
        edge->set_voronoi_vertex(position);
    }
}
