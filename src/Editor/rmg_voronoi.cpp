// rmg_voronoi.cpp - the random-map generator's Voronoi subdivision.
//
// Retail keeps the quad-edge subdivision and its point/vector arithmetic
// together at 0x5fceb0..0x5fdf45, after viewwrld's code: one object of its
// own in the original link order. The original file name is unknown.
#include "va.h"

#include <algorithm>
#include <math.h>

#include "exceptions.h"
#include "rmg.h"

VA(0x005fceb0, 0x39)
MAC_ADDRESS(0x25c018, 0x64)
s32 TRmgVector::length() const
{
    return static_cast<s32>(sqrt(static_cast<double>(m_x * m_x + m_y * m_y)));
}

// Both constructors start a half-edge as its own ring with no vertex. The
// ordinary helper is expanded in both; its /Ob2 cost of 60 is spent twice
// inside createEdge's paired-constructor expansion (126 + 60 + 81 + 60),
// which is what leaves the second insert's count-insert body a budget of
// 34 and keeps its first size() call as retail does. The same stores
// written inline in each constructor (costs 157 and 87..135) never spend
// enough, through 14 constructor spellings.
MAC_ADDRESS(0x25c164, 0x20)
void TRmgHalfEdge::initialize()
{
    m_next = this;
    m_previous = this;
    m_vertexComputed = false;
    m_vertex.m_x = -1;
    m_vertex.m_y = -1;
}

// The retained paired constructor expands this ordinary twin constructor
// into the successful allocation arm. The same site/zone fields feed the
// Voronoi vertex calculations. Body assignments (cost 81) keep createEdge
// exact; the initializer-list form costs 70 and loses it.
MAC_ADDRESS(0x25c114, 0x50)
TRmgHalfEdge::TRmgHalfEdge(
    TRmgPoint sitePosition, TRmgZone* zone, TRmgHalfEdge* twin)
{
    m_sitePosition = sitePosition;
    m_zone = zone;
    m_twin = twin;
    initialize();
}

VA(0x005fcef0, 0x6c)
MAC_ADDRESS(0x25c07c, 0x98) // anchor-callee 0x5fd078; Complete-only, ret 0x18
TRmgHalfEdge::TRmgHalfEdge(
    TRmgPoint sitePosition, TRmgZone* zone, TRmgPoint twinSitePosition, TRmgZone* twinZone)
{
    m_zone = zone;
    m_sitePosition = sitePosition;
    m_twin = new TRmgHalfEdge(twinSitePosition, twinZone, this);
    initialize();
}

// Replacing the second pointer exchange with std::swap leaves this body exact
// but lowers the Voronoi constructor through expansion. Graphics Gems order
// (other's next read first) is byte-identical in both images' constructors.
// The /Od SoD 3.1 game (0x725800) swaps both pairs with std::swap, and its
// connectEdges (0x7261f0) reads first->getTwin()->getZone() and splices
// first->getTwin()->getPrevious(). Written that way (all else here as the
// /Od build has it) the map editor's constructor is exact (99.79 -> 100)
// but the game's falls to 83.35 (92.48 with the connectEdges spelling
// alone): retail keeps the fifth createEdge and one splice out of line.
// Not adopted until the game's budget difference is found. With both /Od
// forms the game's inline oracle (2026-12-11) is flat at 83.35 over root
// costs 176..336 and fits only heavier callees at every site:
// getOppositeSitePosition +6..+28, getSitePosition +9..+31, splice +2..+12
// or createEdge +3..+5. The /Od accessors (0x60d7a0, 0x7277b0, getTwin
// 0x60c1f0, getZone 0x60c250, getPrevious 0x60e160) are the plain field
// reads written here, so they are not the difference.
VA(0x005fcf60, 0x31)
MAC_ADDRESS(0x25c184, 0x34) // anchor-callee 0x5fd308; thiscall, ret 4; Complete-only
void TRmgHalfEdge::splice(TRmgHalfEdge* other)
{
    std::swap(m_next->m_previous, other->m_next->m_previous);
    TRmgHalfEdge* next = m_next;
    m_next = other->m_next;
    other->m_next = next;
}

VA(0x005fcfa0, 0x61)
MAC_ADDRESS(0x25c1b8, 0x4c) // anchor-callee addSite 0x5fd790; thiscall, ret 0; Complete-only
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
VA(0x005fd010, 0x316)
MAC_ADDRESS(0x25c4e4, 0x14c) // anchor-caller 0x53e050 and five createEdge expansions/calls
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
// Its retained destructor proves the +0x04 vector and trivial edge cleanup.
VA(0x005fd330, 0x58)
MAC_ADDRESS(0x25c6b4, 0xa4) // anchor-callee 0x53e685; thiscall, ret 0
TRmgVoronoi::~TRmgVoronoi()
{
    for (s32 edge = 0; edge < m_edges.size(); ++edge)
        delete m_edges[edge];
}

VA(0x005fd390, 0x21c)
MAC_ADDRESS(0x25c758, 0x170) // anchor-callers 0x5fd010/0x5fd790; Complete-only, ret 0x18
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
// and shared; retail expands it in the constructor (0x5fd2c3) and addSite
// (0x5fd72a) while calling createEdge and the fan splices inside it. Its
// /Ob2 cost of 98 sits inside the constructor's 63..145 bracket; field
// reads (93), a named twin (103), chained accessors (113) or endpoint
// locals (122) keep the same bytes here, and 137 or more loses the
// constructor's first diagonal splice.
MAC_ADDRESS(0x25caec, 0x94)
TRmgHalfEdge* TRmgVoronoi::connectEdges(TRmgHalfEdge* first,
    TRmgHalfEdge* second)
{
    TRmgHalfEdge* edge = createEdge(first->getOppositeSitePosition(),
        first->getOppositeZone(), second->getSitePosition(), second->getZone());
    edge->splice(first->getLeftNext());
    edge->getTwin()->splice(second);
    return edge;
}

VA(0x005fd5b0, 0xff)
MAC_ADDRESS(0x25c8c8, 0x100) // anchor-caller 0x5fd790; Complete-only, thiscall ret 4
void TRmgVoronoi::removeEdge(TRmgHalfEdge* edge)
{
    edge->detach();
    u32 index;
    for (index = 0; index < m_edges.size(); ++index) {
        if (m_edges[index] == edge)
            break;
    }
    m_edges.erase(m_edges.begin() + index);
    TRmgHalfEdge* twin = edge->getTwin();
    for (index = 0; index < m_edges.size(); ++index) {
        if (m_edges[index] == twin)
            break;
    }
    m_edges.erase(m_edges.begin() + index);
    delete edge;
    delete twin;
}

// Provisional shared edge-side predicate, used by locate and legalization.
// docs/reference/rmg-voronoi-provenance.md records the adaptation evidence and its
// limits; this resemblance does not establish an original name/declaration.
// Graphics Gems IV delaunay/quadedge.C's RightOf(x, e) is ccw(x, Dest, Org)
// over TriArea; Complete uses integer by-value TRmgPoint and the canonical
// orientation below in the same cyclic order. The ccw layer is ordinary:
// addSite expands RightOf with a nested budget of 54, expands ccw (cost 31)
// and refuses the orientation call as retail does at 0x5fdfa7; locate's
// budgets expand all three. locate, addSite, removeEdge and the circle test
// are written as the /Od SoD 3.1 game has them (byte-equal at /Od /ZI;
// addSite keeps its unread twin-predecessor local); both images stay exact.
MAC_ADDRESS(0x25c304, 0x68)
static bool isRmgCounterClockwise(TRmgPoint first, TRmgPoint second, TRmgPoint third)
{
    return getRmgPointOrientation(first, second, third) > 0;
}

// Mac 0x25c36c keeps this test out of line for addSite and locate. It
// takes the edge in r3 and the point in r4/r5, then calls the ccw test with
// the edge's site, the point and the twin's site: a half-edge member, as
// the /Od SoD 3.1 game's body (0x725990, thiscall, ret 8) is.
MAC_ADDRESS(0x25c36c, 0x48)
bool TRmgHalfEdge::isRightOf(TRmgPoint point) const
{
    return isRmgCounterClockwise(m_sitePosition, point, m_twin->m_sitePosition);
}

VA(0x005fd6b0, 0xd7)
MAC_ADDRESS(0x25c9c8, 0x124) // anchor-callers 0x53dad0/0x53e050/0x5fd790; ret 8
TRmgHalfEdge* TRmgVoronoi::locate(TRmgPoint point)
{
    TRmgHalfEdge* edge = m_startingEdge;
    while (1) {
        if (point == edge->getSitePosition())
            return edge;
        if (point == edge->getOppositeSitePosition())
            return edge->getTwin();
        if (edge->isRightOf(point)) {
            edge = edge->getTwin();
            continue;
        }
        TRmgHalfEdge* next = edge->getNext();
        if (!next->isRightOf(point)) {
            edge = next;
            continue;
        }
        TRmgHalfEdge* previous = edge->getTwin()->getPrevious()->getTwin();
        if (previous->isRightOf(point))
            return edge;
        edge = previous;
    }
}

// Provisional edge flip: retail saves both predecessors before detach,
// transfers their opposite sites/zones, and splices into the new rings.
// Using the opposite-site/zone and left-face accessors throughout this flip,
// detach and addSite's closing test lowers addSite; the other support
// functions remain exact. Preserve the matched helper boundaries.
// A half-edge member: the map editor, whose free functions take stack
// arguments, passes the edge in ecx here (0x4cc68e) and in the segment test
// (0x4cc6f2, ret 8), while its circumcircle test leaves its 32 argument
// bytes to the caller; Mac 0x25c3ec likewise takes the edge first (r3).
MAC_ADDRESS(0x25c204, 0xb0)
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

// Provisional segment predicate, Graphics Gems IV's OnEdge: retail snapshots
// the opposite endpoint, calls the three squared distances, rejects a site
// beyond either endpoint, then evaluates the implicit line a*x + b*y + c
// (a = dy, b = -dx, c = -(a*org.x + b*org.y)) and materializes the zero
// test as a byte. Inside addSite this expansion gets a nested budget of 33
// (908 - 174 over 22 remaining sites), which refuses all three distance
// calls like retail; a TRmgLine constructor/evaluate pair is refused at
// that budget too, so the equation stays inline; an orientation call here
// is lower than the accessor form. The line origin is bound by reference to the site field, the
// way the flip helper reads it: retail loads org.x once into ecx and spills
// dx/dy to [ebp-8]/[ebp-0xc] for the four products, which only this binding
// reproduces; a by-value TRmgPoint copy through the accessor re-reads the
// field and keeps dx in a register. The edge's own fields, not its
// accessors, keep this ordinary member's cost (185 with them) under C1XX's
// 175 auto-inline save limit, so the game's addSite still expands it.
// Statement order is GG's t1, t2, t3 as Mac 0x25c3ec has it: both endpoint
// distances, then the edge, then the two compares. The game's addSite
// proves it: its expansion keeps the three distance calls in that order
// (point-origin, point-opposite, origin-opposite) and compares only after
// the third. The editor's expansion computes the edge first and each
// endpoint distance at its test; forming the distances in the tests after
// an edge local reproduces that (editor 87.12) but calls the edge first in
// the game, so addSite fell to 95.43 (5bef41cd9, 070c3cd92).
// The editor's schedule comes from the distance helper, not from this
// body: written as one expression (rmg.h) each endpoint distance is
// forward-substituted into its test and the editor is exact. Measured here
// while the helper still had dy and dx locals (editor 59.01): reversed
// compares (edge < first) 56.66, two separate if statements 51.74 (and the
// game's addSite 56.93), const distance locals 59.01 (addSite 56.93), an
// opposite reference 63.54 (addSite 95.22); the origin reference bound
// first, declarations ahead of the snapshot and the
// getOppositeSitePosition() snapshot are byte-identical.
MAC_ADDRESS(0x25c3ec, 0xf8)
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

// Mac 0x25cb80 retains four orientation calls, then combines the signed
// products as first - second + third - point; it squares the four sites
// together after the calls. The map editor expands the calls; the squared
// lengths as their own 64-bit locals after the areas, each multiplied in
// place, are the /Od SoD 3.1 game's (0x726520) and keep it exact. Squares embedded in the determinant kept the
// 0x18 frame but loaded first.x/first.y into other registers. The game's
// addSite expansion is identical either way.
MAC_ADDRESS(0x25cb80, 0x1c4)
VA_AT(h3maped, 0x004ccc7a, 0xef)
static bool isRmgPointInsideCircle(TRmgPoint first, TRmgPoint second,
    TRmgPoint third, TRmgPoint point)
{
    s32 firstArea = getRmgPointOrientation(second, third, point);
    s32 secondArea = getRmgPointOrientation(first, third, point);
    s32 thirdArea = getRmgPointOrientation(first, second, point);
    s32 pointArea = getRmgPointOrientation(first, second, third);
    s64 firstSquare = first.m_x * first.m_x + first.m_y * first.m_y;
    s64 secondSquare = second.m_x * second.m_x + second.m_y * second.m_y;
    s64 thirdSquare = third.m_x * third.m_x + third.m_y * third.m_y;
    s64 pointSquare = point.m_x * point.m_x + point.m_y * point.m_y;
    firstSquare *= firstArea;
    secondSquare *= secondArea;
    thirdSquare *= thirdArea;
    pointSquare *= pointArea;
    s64 determinant = firstSquare - secondSquare + thirdSquare - pointSquare;
    return determinant > 0;
}

VA(0x005fd790, 0x348)
MAC_ADDRESS(0x25cd44, 0x218) // anchor-caller 0x53e050; Complete-only, thiscall ret 0xc
void TRmgVoronoi::addSite(TRmgPoint point, TRmgZone* zone)
{
    TRmgHalfEdge* edge = locate(point);
    if (point == edge->getSitePosition() || point == edge->getOppositeSitePosition())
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

    do {
        TRmgHalfEdge* previous = edge->getPrevious();
        TRmgHalfEdge* twinPrevious = edge->getTwin()->getPrevious();
        if (edge->isRightOf(previous->getOppositeSitePosition())
            && isRmgPointInsideCircle(edge->getSitePosition(),
                previous->getOppositeSitePosition(), edge->getOppositeSitePosition(), point)) {
            edge->flip();
            edge = edge->getPrevious();
        } else {
            if (edge->getNext() == m_startingEdge)
                return;
            edge = edge->getNext()->getNext()->getTwin();
        }
    } while (1);
}

VA(0x005fdae0, 0x2b)
MAC_ADDRESS(0x25c2b4, 0x50) // anchor-callee 0x5fd937/0x5fd97e; Complete-only
s32 getRmgPointOrientation(TRmgPoint first, TRmgPoint second, TRmgPoint third)
{
    return (second.m_x - first.m_x) * (third.m_y - first.m_y)
        - (second.m_y - first.m_y) * (third.m_x - first.m_x);
}

// The subdivision constructor retains seven single-edge insertions at
// 0x5fd091/0x5fd0f6/0x5fd10e/0x5fd15a/0x5fd172/0x5fd1bb/0x5fd1d3.
// Four-byte elements, ret 8 and the owning m_edges vector identify this
// ordinary Dinkumware specialization independently of its ICF helper names.
VA_COMPGEN(0x005fdd60, 0x1b1, VECTOR_INSERT_SINGLE, TRmgHalfEdge)

// Retail's only callers of the four-byte fill at 0x5fdf20 are
// TRmgVoronoi::createEdge (0x5fd4b9, 0x5fd53d) and the boundary-vertex insert
// above (0x5fde8c): it is this unit's vector<TRmgHalfEdge*> _Ufill.
// Widget vectors reach the folded copy at 0x48d940 instead.
VA_COMPGEN(0x005fdf20, 0x26, VECTOR_UFILL, TRmgHalfEdge)

// Each uncomputed interior half-edge identifies an incident triangle. Retail
// computes its integer circumcenter through canonical point/vector operations,
// then shares it with the other two incident half-edges. These Complete-only
// helper names/interfaces remain provisional: no DC counterpart was found.
// The first subtraction expands inside an ordinary three-point helper; two
// later subtractions and five arithmetic operations remain calls. Flattening
// that boundary or exposing the edge-navigation body inside the helper does
// not reproduce the retained call sequence. No inline-depth pin is needed.
// The tiny by-value vector dot lives in the header, matching the analogous
// explicitly-inline Graphics Gems helper. Both calls expand; ordinary and
// in-class definitions produce the same buildVertices bytes, while the member
// ownership is what restores retail's arithmetic allocation. Preserve its
// y-before-x products and the left-operand receivers below.

// Circumcenter of the triangle with these three sites. The retained map
// helper at 0x4ccd69 and Mac call at 0x25d1e8 independently establish the
// by-value order origin, second, third. Mac's helper also preserves the
// secondSide/perpendicular dot receivers and thirdSide argument copies.
// The perpendicular is the by-value helper's (rmg.h has the evidence): Mac
// copies axis into it at 0x25d054..0x25d06c, and with that copy VC6 keeps
// the numerator in EAX through both scaled components and sums the
// denominator after them, as the map editor's retail body does. Both
// bodies are exact: the editor's 147 bytes and Mac's 488.
// Measured with the perpendicular constructed in place (editor 90.29):
// a named scaled vector (perpendicular * dot) 87.35; a named offset
// (scaled / denominator), a named numerator: flat; a named denominator
// 57.55, both named 80.49 (buildVertices in the game 83.46 with either); a
// named sum ahead of the halving flat, the game's buildVertices 89.08.
MAC_ADDRESS(0x25cf5c, 0x1e8)
VA_AT(h3maped, 0x004ccd69, 0x93)
static TRmgPoint computeRmgCircumcenter(TRmgPoint origin, TRmgPoint second, TRmgPoint third)
{
    TRmgVector axis = second - origin;
    TRmgVector perpendicular = getRmgPerpendicular(axis);
    TRmgVector secondSide = third - second;
    TRmgVector thirdSide = origin - third;
    return origin + (axis + perpendicular * secondSide.dot(thirdSide)
        / perpendicular.dot(thirdSide)) / 2;
}

// The game inlines computeRmgCircumcenter. The map editor calls it out of line.
VA(0x005FDB40, 0x16E)
VA_AT(h3maped, 0x004ccdfc, 0x99)
MAC_ADDRESS(0x25d144, 0x12c) // anchor-caller 0x53e050; Complete-only, thiscall ret 0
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
