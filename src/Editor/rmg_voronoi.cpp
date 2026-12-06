// rmg_voronoi.cpp - the random-map generator's Voronoi subdivision.

#include <algorithm>
#include <math.h>

#include "exceptions.h"
#include "rmg.h"

s32 TRmgVector::length() const
{
    return static_cast<s32>(sqrt(static_cast<double>(m_x * m_x + m_y * m_y)));
}

// Both constructors start a half-edge as its own ring with no vertex.
void TRmgHalfEdge::initialize()
{
    m_next = this;
    m_previous = this;
    m_vertexComputed = false;
    m_vertex.m_x = -1;
    m_vertex.m_y = -1;
}

TRmgHalfEdge::TRmgHalfEdge(
    TRmgPoint sitePosition, TRmgZone* zone, TRmgHalfEdge* twin)
{
    m_sitePosition = sitePosition;
    m_zone = zone;
    m_twin = twin;
    initialize();
}

TRmgHalfEdge::TRmgHalfEdge(
    TRmgPoint sitePosition, TRmgZone* zone, TRmgPoint twinSitePosition, TRmgZone* twinZone)
    : m_zone(zone)
{
    m_sitePosition = sitePosition;
    m_twin = new TRmgHalfEdge(twinSitePosition, twinZone, this);
    initialize();
}

// Replacing the second pointer exchange with std::swap leaves this body exact
// but lowers the Voronoi constructor through expansion.
void TRmgHalfEdge::splice(TRmgHalfEdge* other)
{
    std::swap(m_next->m_previous, other->m_next->m_previous);
    TRmgHalfEdge* next = m_next;
    m_next = other->m_next;
    other->m_next = next;
}

void TRmgHalfEdge::detach()
{
    TRmgHalfEdge* previous = m_previous;
    TRmgHalfEdge* twinPrevious = m_twin->m_previous;
    splice(previous);
    m_twin->splice(twinPrevious);
}

// Starts as a large square split by a diagonal. North is up (y down); 1-4 are
// firstEdge..fourthEdge and 5 the connectEdges diagonal from first to third.
//   first --1--> second
//     ^  \         |
//     4    5       2
//     |      \     v
//   fourth <-3-- third
TRmgVoronoi::TRmgVoronoi()
{
    TRmgPoint first(-200, -200);
    TRmgPoint second(400, -200);
    TRmgPoint third(400, 400);
    TRmgPoint fourth(-200, 400);
    TRmgHalfEdge* firstEdge = createEdge(first, NULL, second, NULL);
    TRmgHalfEdge* secondEdge = createEdge(second, NULL, third, NULL);
    TRmgHalfEdge* thirdEdge = createEdge(third, NULL, fourth, NULL);
    TRmgHalfEdge* fourthEdge = createEdge(fourth, NULL, first, NULL);
    firstEdge->getTwin()->splice(secondEdge);
    secondEdge->getTwin()->splice(thirdEdge);
    thirdEdge->getTwin()->splice(fourthEdge);
    fourthEdge->getTwin()->splice(firstEdge);
    connectEdges(fourthEdge, thirdEdge);
    m_startingEdge = firstEdge;
}

// The subdivision owns every allocated half-edge and its pointer vector.
TRmgVoronoi::~TRmgVoronoi()
{
    for (s32 edge = 0; edge < m_edges.size(); ++edge)
        delete m_edges[edge];
}

TRmgHalfEdge* TRmgVoronoi::createEdge(TRmgPoint first, TRmgZone* firstZone,
    TRmgPoint second, TRmgZone* secondZone)
{
    TRmgHalfEdge* edge = new TRmgHalfEdge(first, firstZone, second, secondZone);
    m_edges.push_back(edge);
    m_edges.push_back(edge->getTwin());
    return edge;
}

// Quad-edge Connect(a, b): a new edge from first's destination to second's
// origin, spliced into first's left face and second's origin ring. Ordinary
// and shared.
TRmgHalfEdge* TRmgVoronoi::connectEdges(TRmgHalfEdge* first,
    TRmgHalfEdge* second)
{
    TRmgHalfEdge* edge = createEdge(first->getOppositeSitePosition(),
        first->getOppositeZone(), second->getSitePosition(), second->getZone());
    edge->splice(first->getLeftNext());
    edge->getTwin()->splice(second);
    return edge;
}

void TRmgVoronoi::removeEdge(TRmgHalfEdge* edge)
{
    edge->detach();
    u32 index = 0;
    while (index < m_edges.size() && m_edges[index] != edge)
        ++index;
    m_edges.erase(m_edges.begin() + index);
    TRmgHalfEdge* twin = edge->getTwin();
    index = 0;
    while (index < m_edges.size() && m_edges[index] != twin)
        ++index;
    m_edges.erase(m_edges.begin() + index);
    delete edge;
    delete twin;
}

// Graphics Gems IV delaunay/quadedge.C's RightOf(x, e) is ccw(x, Dest, Org) over
// TriArea. The ccw layer is ordinary.
static s32 isRmgCounterClockwise(TRmgPoint first, TRmgPoint second, TRmgPoint third)
{
    return getRmgPointOrientation(first, second, third) > 0;
}

// It takes the edge in r3 and the point in r4/r5, then calls the ccw test
// with the edge's site, the point and the twin's site.
static s32 isRmgPointRightOfEdge(TRmgPoint point, TRmgHalfEdge* edge)
{
    TRmgHalfEdge* twin = edge->m_twin;
    return isRmgCounterClockwise(edge->m_sitePosition, point, twin->m_sitePosition);
}

TRmgHalfEdge* TRmgVoronoi::locate(TRmgPoint point)
{
    TRmgHalfEdge* edge = m_startingEdge;
    for (;;) {
        TRmgPoint origin = edge->getSitePosition();
        if (point == origin)
            break;
        TRmgPoint destination = edge->getOppositeSitePosition();
        if (point == destination) {
            edge = edge->m_twin;
            break;
        }
        if (isRmgPointRightOfEdge(point, edge)) {
            edge = edge->m_twin;
        } else {
            TRmgHalfEdge* next = edge->m_next;
            if (!isRmgPointRightOfEdge(point, next)) {
                edge = next;
                continue;
            }
            TRmgHalfEdge* previous = edge->m_twin->m_previous->m_twin;
            if (isRmgPointRightOfEdge(point, previous))
                break;
            edge = previous;
        }
    }
    return edge;
}

void TRmgHalfEdge::flip()
{
    TRmgHalfEdge* previous = m_previous;
    TRmgHalfEdge* twinPrevious = m_twin->m_previous;
    detach();
    m_zone = previous->m_twin->m_zone;
    m_sitePosition = previous->m_twin->m_sitePosition;
    m_twin->m_zone = twinPrevious->m_twin->m_zone;
    m_twin->m_sitePosition = twinPrevious->m_twin->m_sitePosition;
    splice(previous->m_twin->m_previous);
    m_twin->splice(twinPrevious->m_twin->m_previous);
}

// The line origin is bound by reference to the site field, the way the flip helper reads it.
// The edge's own fields. The editor's expansion computes the edge first and each endpoint
// distance at its test; forming the distances in the tests after an edge local reproduces that
// but calls the edge first in the game. The editor's schedule comes from the distance helper,
// not from this body. Measured here while the helper still had dy and dx locals.
bool TRmgHalfEdge::isPointOnSegment(TRmgPoint point) const
{
    TRmgPoint opposite = m_twin->m_sitePosition;
    s32 firstDistance = getRmgSquaredDistance(point, m_sitePosition);
    s32 secondDistance = getRmgSquaredDistance(point, opposite);
    s32 edgeDistance = getRmgSquaredDistance(m_sitePosition, opposite);
    if (firstDistance > edgeDistance || secondDistance > edgeDistance)
        return false;
    const TRmgPoint& origin = m_sitePosition;
    s32 dx = opposite.m_x - origin.m_x;
    s32 dy = opposite.m_y - origin.m_y;
    s32 c = -(dy * origin.m_x - dx * origin.m_y);
    return dy * point.m_x - dx * point.m_y + c == 0;
}

// Squares embedded in the determinant kept the 0x18 frame but loaded
// first.x/first.y into other registers. The game's addSite expansion is
// identical either way.
static bool isRmgPointInsideCircle(TRmgPoint first, TRmgPoint second,
    TRmgPoint third, TRmgPoint point)
{
    s32 firstArea = getRmgPointOrientation(second, third, point);
    s32 secondArea = getRmgPointOrientation(first, third, point);
    s32 thirdArea = getRmgPointOrientation(first, second, point);
    s32 pointArea = getRmgPointOrientation(first, second, third);
    s32 firstSquare = first.m_x * first.m_x + first.m_y * first.m_y;
    s32 secondSquare = second.m_x * second.m_x + second.m_y * second.m_y;
    s32 thirdSquare = third.m_x * third.m_x + third.m_y * third.m_y;
    s32 pointSquare = point.m_x * point.m_x + point.m_y * point.m_y;
    s64 determinant = static_cast<s64>(firstSquare) * firstArea
        - static_cast<s64>(secondSquare) * secondArea
        + static_cast<s64>(thirdSquare) * thirdArea
        - static_cast<s64>(pointSquare) * pointArea;
    return determinant > 0;
}

void TRmgVoronoi::addSite(TRmgPoint point, TRmgZone* zone)
{
    TRmgHalfEdge* edge = locate(point);
    TRmgPoint origin = edge->getSitePosition();
    if (point == origin)
        return;
    TRmgPoint destination = edge->getOppositeSitePosition();
    if (point == destination)
        return;
    if (edge->isPointOnSegment(point)) {
        edge = edge->getPrevious();
        removeEdge(edge->getNext());
    }
    TRmgHalfEdge* base = createEdge(edge->getSitePosition(), edge->getZone(), point, zone);
    base->splice(edge);
    m_startingEdge = base;
    do {
        base = connectEdges(edge, base->getTwin());
        edge = base->getPrevious();
    } while (edge->getTwin()->getPrevious() != m_startingEdge);

    for (;;) {
        TRmgHalfEdge* previous = edge->getPrevious();
        if (isRmgPointRightOfEdge(previous->getTwin()->getSitePosition(), edge)) {
            if (isRmgPointInsideCircle(edge->getSitePosition(),
                    previous->getTwin()->getSitePosition(), edge->getOppositeSitePosition(), point)) {
                edge->flip();
                edge = edge->getPrevious();
                continue;
            }
        }
        if (edge->getNext() == m_startingEdge)
            return;
        edge = edge->getNext()->getNext()->getTwin();
    }
}

s32 getRmgPointOrientation(TRmgPoint first, TRmgPoint second, TRmgPoint third)
{
    return (second.m_x - first.m_x) * (third.m_y - first.m_y)
        - (second.m_y - first.m_y) * (third.m_x - first.m_x);
}

// Each uncomputed interior half-edge identifies an incident triangle.

// Circumcenter of the triangle with these three sites. The perpendicular
// is the by-value helper's. Measured with the perpendicular constructed in
// place; a named offset (scaled / denominator), a named numerator: flat.
static TRmgPoint computeRmgCircumcenter(TRmgPoint origin, TRmgPoint second, TRmgPoint third)
{
    TRmgVector axis = second - origin;
    TRmgVector perpendicular = getRmgPerpendicular(axis);
    TRmgVector secondSide = third - second;
    TRmgVector thirdSide = origin - third;
    return origin + (axis + perpendicular * secondSide.dot(thirdSide)
        / perpendicular.dot(thirdSide)) / 2;
}

void TRmgVoronoi::buildVertices()
{
    for (unsigned int index = 0; index < m_edges.size(); ++index) {
        TRmgHalfEdge* edge = m_edges[index];
        if (edge->getZone() && !edge->isPositionComputed()) {
            const TRmgPoint& second = edge->getOppositeSitePosition();
            TRmgPoint position = computeRmgCircumcenter(
                edge->getSitePosition(), second, edge->getNext()->getOppositeSitePosition());
            edge->setPosition(position);
            edge = edge->getNext()->getTwin();
            edge->setPosition(position);
            edge = edge->getNext()->getTwin();
            edge->setPosition(position);
        }
    }
}
