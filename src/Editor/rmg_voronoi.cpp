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
#include "va.h"
#include "rmg_point.h"

#include <utility>
#include <math.h>

#include "rmg.h"

// The vector's length, rounded down.
int type_2d_vector::length() const
{
    return static_cast<int>(sqrt(static_cast<double>(m_x * m_x + m_y * m_y)));
}

// A new edge between two sites: this half runs from the first site, and
// its twin, made here, from the second.
type_edge::type_edge(
    type_2d_point sitePosition, type_map_zone* zone, type_2d_point twinSitePosition, type_map_zone* twinZone)
{
    m_zone = zone;
    m_sitePosition = sitePosition;
    m_twin = new type_edge(twinSitePosition, twinZone, this);
    initialize();
}

// Build the reverse half of an edge. Its twin already exists.
type_edge::type_edge(
    type_2d_point sitePosition, type_map_zone* zone, type_edge* twin)
{
    m_sitePosition = sitePosition;
    m_zone = zone;
    m_twin = twin;
    initialize();
}

// Both halves start in a ring of one at their respective sites.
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
void type_edge::splice(type_edge* other)
{
    std::swap(m_next->m_previous, other->m_next->m_previous);
    std::swap(m_next, other->m_next);
}

// Unlink each half from the ring at its own origin.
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
static int getRmgPointOrientation(type_2d_point first, type_2d_point second, type_2d_point third)
{
    return (second.m_x - first.m_x) * (third.m_y - first.m_y)
        - (second.m_y - first.m_y) * (third.m_x - first.m_x);
}

// This is counterclockwise in the usual Cartesian convention.
static bool isRmgCounterClockwise(type_2d_point first, type_2d_point second, type_2d_point third)
{
    return getRmgPointOrientation(first, second, third) > 0;
}

// Reverse the last two points to test the right side of the edge.
bool type_edge::point_is_right(type_2d_point point) const
{
    return isRmgCounterClockwise(m_sitePosition, point, m_twin->m_sitePosition);
}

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
//   first --1--> second      (-margin,-margin) to (2*margin,2*margin)
//     ^  \         |          x grows right
//     4    5       2          y grows down
//     |      \     v
//   fourth <-3-- third
type_triangle_map::type_triangle_map(int side)
{
    // Water and rock sites can be outside the map by a zone radius.
    const int margin = side > 200 ? side : 200;
    type_2d_point first(-margin, -margin);
    type_2d_point second(2 * margin, -margin);
    type_2d_point third(2 * margin, 2 * margin);
    type_2d_point fourth(-margin, 2 * margin);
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
type_triangle_map::~type_triangle_map()
{
    unsigned int index;
    for (index = 0; index < m_edges.size(); ++index)
        delete m_edges[index];
}

// Makes an edge and keeps both its halves in m_edges, which owns them.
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
        // Never read.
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
type_2d_point circumcenter(type_2d_point origin, type_2d_point second, type_2d_point third)
{
    type_2d_vector axis = second - origin;
    type_2d_vector perpendicular = rotate_left(axis);
    type_2d_vector secondSide = third - second;
    type_2d_vector thirdSide = origin - third;
    // The product is cubic in the side length. Divide before narrowing,
    // preserving the original integer truncation on each axis.
    const __int64 numerator = secondSide.dot(thirdSide);
    const int denominator = perpendicular.dot(thirdSide);
    type_2d_vector offset(static_cast<int>(perpendicular.m_x * numerator / denominator),
                          static_cast<int>(perpendicular.m_y * numerator / denominator));
    return origin + (axis + offset) / 2;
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
