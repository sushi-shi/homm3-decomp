// What the gestures of a touch screen do in the game (Platform/Gestures.h):
//
//     adventure map     a finger moves the map; two that close in open the
//                       world view
//     world view        a finger moves it; two change its scale, and spread
//                       beyond the largest they return to the map there
//     list, long text   a finger moves the rows
//     spell book        a finger to the side turns one page
#include "gestures.h"

#include "Platform/Gestures.h"

#include "adventuremapwindow.h"
#include "advmgr.h"
#include "cmbtmgr.h"
#include "combatwindow.h"
#include "findpath.h"
#include "remote.h"
#include "inputmgr.h"
#include "message.h"
#include "mousemgr.h"
#include "prefs.h"
#include "slider.h"
#include "spellbookwindow.h"
#include "textscroller.h"
#include "viewwrld.h"
#include "window.h"
#include "winmgr.h"

#include <algorithm>
#include <cstdlib>

namespace {

// The way to the side that turns a page.
const i32 kPageWay = 60;
// The rows of a slider that does not know how many it shows.
const i32 kPlainRow = 24;

// Gestures wait here for CarryOutGesture. One that was meant for a window
// that is no longer on top is dropped.
struct Scroll {
    const heroWindow* window = NULL;
    i32 startX = 0;
    i32 startY = 0;
    // The way that is not carried out yet.
    i32 dx = 0;
    i32 dy = 0;
    bool pageTurned = false;
    // A finger is down or what it threw still runs.
    bool going = false;
};
Scroll g_scroll;

// Fingers go on from the world view's largest scale to the map, and from the
// map to the world view. A button only changes the scale.
enum class ZoomBy { Fingers, Button };

struct Zoom {
    ZoomBy by = ZoomBy::Fingers;
    const heroWindow* window = NULL;
    i32 x = 0;
    i32 y = 0;
    i32 steps = 0;
};
Zoom g_zoom;

// While the game computes or moves a hero, no loop asks for gestures. What the
// fingers do then is not for later.
const u32 kStale = 300;
u32 g_asked = 0;

bool gameWaits()
{
    return GameTime::ElapsedSince(g_asked) < static_cast<i32>(kStale);
}

heroWindow* topWindow()
{
    return gpWindowManager ? gpWindowManager->GetTopWindow() : NULL;
}

bool usable(const widget& found)
{
    const i32 off = widget::WIDGET_DISABLED | widget::WIDGET_DIMMED | widget::WIDGET_DIMMED_NODRAW;
    return (found.status & widget::WIDGET_ACTIVE) && (found.status & widget::WIDGET_DRAWN)
        && !(found.status & off);
}

bool inside(const widget& found, i32 x, i32 y)
{
    return x >= found.x && x < found.x + found.width && y >= found.y && y < found.y + found.height;
}

// The slider that moves what is at a point of the window, NULL for none.
// A text knows its own. Rows stand left of their slider, and right of one
// at the window's left edge, as in the kingdom overview:
//
//     +---------------+--+--------+       +--+--------------+
//     | rows          |^ | text  ^|       |^ | rows         |
//     |               |# |       #|       |# |              |
//     |               |v |       v|       |v |              |
//     +---------------+--+--------+       +--+--------------+
//
// On the slider itself a finger drags the knob.
slider* sliderFor(const heroWindow& window, i32 x, i32 y)
{
    x -= window.x;
    y -= window.y;
    slider* found = NULL;
    for (widget* at = window.tailWidget; at; at = at->prevWidget) {
        if (type_text_scroller* text = dynamic_cast<type_text_scroller*>(at)) {
            if (inside(*text, x, y))
                return usable(*text->m_textSlider) && !inside(*text->m_textSlider, x, y)
                        && text->m_textSlider->numStates > 1
                    ? text->m_textSlider : NULL;
        } else if (slider* bar = dynamic_cast<slider*>(at)) {
            if (bar->height <= bar->width || !usable(*bar))
                continue;
            if (inside(*bar, x, y))
                return NULL;
            const bool rowsRight = bar->x < bar->width;
            const bool beside = rowsRight ? x > bar->x : x < bar->x;
            if (bar->numStates > 1 && beside && y >= bar->y && y < bar->y + bar->height)
                found = bar;
        }
    }
    // The slider of a text that the point is not in.
    for (const widget* at = found ? window.tailWidget : NULL; at; at = at->prevWidget) {
        const type_text_scroller* text = dynamic_cast<const type_text_scroller*>(at);
        if (text && text->m_textSlider == found)
            return NULL;
    }
    return found;
}

bool isMap(const heroWindow* window)
{
    return gpAdvManager && window == gpAdvManager->advWindow;
}

bool scrollsAt(i32 x, i32 y)
{
    const heroWindow* top = topWindow();
    if (!top)
        return false;
    if (isMap(top))
        return gpAdvManager->InMapArea(x, y);
    if (const TViewWorldWindow* world = dynamic_cast<const TViewWorldWindow*>(top))
        return world->ShowsMapAt(x, y);
    return dynamic_cast<const TSpellbookWindow*>(top) || sliderFor(*top, x, y);
}

// Beside the first slider that moves something:
//
//     | rows     x |^ |        |^ |x     rows |
bool listPlace(i32& x, i32& y)
{
    const heroWindow* top = topWindow();
    if (!top || isMap(top) || dynamic_cast<const TViewWorldWindow*>(top)
        || (gpCombatManager && top == gpCombatManager->mainWindow))
        return false;
    if (dynamic_cast<const TSpellbookWindow*>(top)) {
        x = top->x + top->width / 2;
        y = top->y + top->height / 2;
        return true;
    }
    for (const widget* at = top->headWidget; at; at = at->nextWidget) {
        const type_text_scroller* text = dynamic_cast<const type_text_scroller*>(at);
        const slider* bar = text ? text->m_textSlider : dynamic_cast<const slider*>(at);
        if (!bar || bar->height <= bar->width)
            continue;
        const i32 besideIt = 4;
        x = top->x + (bar->x < bar->width ? bar->x + bar->width + besideIt : bar->x - besideIt);
        y = top->y + bar->y + bar->height / 2;
        if (sliderFor(*top, x, y))
            return true;
    }
    return false;
}

void endScroll()
{
    g_scroll.going = false;
}

void scroll(i32 dx, i32 dy)
{
    if (!gameWaits())
        return;
    g_scroll.dx += dx;
    g_scroll.dy += dy;
}

void askForZoom(ZoomBy by, i32 x, i32 y, i32 steps)
{
    if (!gameWaits())
        return;
    const heroWindow* top = topWindow();
    if (g_zoom.window != top || g_zoom.by != by)
        g_zoom = Zoom();
    g_zoom.by = by;
    g_zoom.window = top;
    g_zoom.x = x;
    g_zoom.y = y;
    g_zoom.steps += steps;
}

void zoom(i32 x, i32 y, i32 steps)
{
    askForZoom(ZoomBy::Fingers, x, y, steps);
}

void scale(i32 x, i32 y, i32 steps)
{
    askForZoom(ZoomBy::Button, x, y, steps);
}

// The whole steps in a way; the rest of it waits for the next.
i32 wholeSteps(i32& way, i32 step)
{
    const i32 steps = way / step;
    way -= steps * step;
    return steps;
}

message keyMessage(i32 id, i32 key)
{
    message made;
    made.id = id;
    made.codeX = key;
    return made;
}

bool g_releaseEscape = false;

// Fingers are read more often than pictures are shown. The console's screen
// sets the pace, as showing a picture waits for it; this only keeps a host
// that does not wait from drawing for nothing.
const i32 kMapPeriod = 8;
u32 g_mapMoved = 0;

// The square under the pointer.
type_point pointedSquare()
{
    i32 x;
    i32 y;
    gpMouseManager->MouseCoords(x, y);
    return type_point(gpAdvManager->map_origin.x + gpAdvManager->ColumnAt(x),
                      gpAdvManager->map_origin.y + gpAdvManager->RowAt(y), gpAdvManager->map_origin.z);
}

// False when the map ends there.
bool moveMap(i32 dx, i32 dy)
{
    g_mapMoved = GameTime::Get();
    const type_point before = pointedSquare();
    const bool moved = gpAdvManager->ScrollByPixels(dx, dy);
    if (pointedSquare() != before)
        gpAdvManager->ForceNewHover();
    return moved;
}

struct Way {
    i32 x;
    i32 y;
};

// The map scrolled by the pointer at its edge or by keys. It goes as far as
// the original's jumps of whole squares, in a step for every picture:
//
//     original  |---------------|---------------|   a jump each period
//     here      |--|--|--|--|--|--|--|--|--|--|--|
struct Glide {
    i32 x = 0;
    i32 y = 0;
    // The time for one square in each of the directions above.
    i32 period = 0;
    u32 last = 0;
    // Parts of a pixel left over, in periods.
    i32 part = 0;
};

// The original's pace at the edge.
const i32 kEdgePeriod = 70;
// Held keys repeat 30 times a second; a little slower, the map does not run
// out of steps between two of them.
const i32 kKeyPeriod = 35;
// A slow picture does not make the map jump further than this.
const i32 kLongestStep = 100;

// A map that was scrolled goes on to a whole square, unless it may stay between
// two (StaysBetweenSquares). After a finger or a stick that is the nearest one;
// after the edge or a key the next one ahead, at the same pace:
//
//     squares    |---------------|---------------|
//     finger     |<---- let go here
//     edge       |     left here ---->|
struct Settle {
    // Where the map was going, 0 for the nearest square.
    i32 headingX = 0;
    i32 headingY = 0;
    i32 period = 0;
    Glide glide;
};

// The time for a whole square after a finger. The way is half a one at most.
const i32 kSettlePeriod = 200;

Settle g_mapSettle;
Settle g_worldSettle;

void startScroll(i32 x, i32 y)
{
    g_scroll = Scroll();
    g_scroll.window = topWindow();
    g_scroll.startX = x;
    g_scroll.startY = y;
    g_scroll.going = true;
    g_mapSettle = Settle();
    g_worldSettle = Settle();
}

Glide g_edge;
// The map loop has seen the pointer at the edge since the last picture.
bool g_atEdge = false;
bool g_edgeEnds = false;

Glide g_key;
// The pixels the keys still ask for, in each of their directions.
i32 g_keyWay = 0;

bool sameWay(const Glide& glide, i32 x, i32 y)
{
    return glide.x == x && glide.y == y;
}

Glide startGlide(i32 x, i32 y, i32 period)
{
    Glide made;
    made.x = x;
    made.y = y;
    made.period = period;
    made.last = GameTime::Get();
    return made;
}

// The pixels that are due, for each square of a step.
i32 pixelsDue(Glide& glide)
{
    const i32 elapsed = GameTime::ElapsedSince(glide.last);
    if (elapsed < kMapPeriod)
        return 0;
    glide.last = GameTime::Get();
    glide.part += ADV_TILE_SIZE * static_cast<i32>(std::min<i32>(elapsed, kLongestStep));
    return wholeSteps(glide.part, glide.period);
}

// The scroll that goes on now, for the way to a square when it ends.
void headFor(Settle& settle, const Glide& glide)
{
    settle.headingX = glide.x;
    settle.headingY = glide.y;
    settle.period = glide.period / std::max(1, std::max(std::abs(glide.x), std::abs(glide.y)));
    settle.glide = Glide();
}

// The way to the square along one axis. offset is how far the view stands
// before (> 0) or behind (< 0) its nearest square.
i32 wayToSquare(i32 offset, i32 square, i32 heading)
{
    if (heading > 0 && offset < 0)
        return offset + square;
    if (heading < 0 && offset > 0)
        return offset - square;
    return offset;
}

// The pixels to go now; none while a hand moves the map or its way waits.
Way settleStep(Settle& settle, i32 offsetX, i32 offsetY, i32 square)
{
    if (StaysBetweenSquares() || g_scroll.going || g_scroll.dx || g_scroll.dy)
        return { 0, 0 };
    if (!offsetX && !offsetY) {
        settle = Settle();
        return { 0, 0 };
    }
    if (settle.glide.period == 0)
        settle.glide = startGlide(0, 0, settle.period ? settle.period : kSettlePeriod);
    const i32 due = pixelsDue(settle.glide);
    return { std::clamp(wayToSquare(offsetX, square, settle.headingX), -due, due),
             std::clamp(wayToSquare(offsetY, square, settle.headingY), -due, due) };
}

void settleMap()
{
    const Way way = settleStep(g_mapSettle, gpAdvManager->scrollX, gpAdvManager->scrollY, ADV_TILE_SIZE);
    if (way.x || way.y)
        moveMap(way.x, way.y);
}

void settleWorld(TViewWorldWindow& world)
{
    const Way way = settleStep(g_worldSettle, world.OffsetX(), world.OffsetY(), world.TileSize());
    if (way.x || way.y) {
        g_mapMoved = GameTime::Get();
        world.ScrollByPixels(way.x, way.y);
    }
}

void glideMap()
{
    if (g_keyWay > 0) {
        const i32 way = std::min(pixelsDue(g_key), g_keyWay);
        if (way) {
            g_keyWay -= way;
            headFor(g_mapSettle, g_key);
            if (!moveMap(g_key.x * way, g_key.y * way))
                g_keyWay = 0;
        }
        return;
    }
    if (!g_atEdge) {
        g_edge = Glide();
        settleMap();
        return;
    }
    g_atEdge = false;
    if (const i32 way = pixelsDue(g_edge)) {
        headFor(g_mapSettle, g_edge);
        g_edgeEnds = !moveMap(g_edge.x * way, g_edge.y * way);
    }
}

bool isScrollKey(const message& msg)
{
    if (msg.id != MESSAGE_KEY_DOWN || !(msg.qualifier & MESSAGE_MODIFIER_CONTROL_KEYS))
        return false;
    switch (msg.codeX) {
    case KEYCODE_UP:
    case KEYCODE_KP_9:
    case KEYCODE_RIGHT:
    case KEYCODE_KP_3:
    case KEYCODE_DOWN:
    case KEYCODE_KP_1:
    case KEYCODE_LEFT:
    case KEYCODE_KP_7:
        return true;
    }
    return false;
}

// The world view scrolls at the edge of the screen like the adventure map, and
// also only once the pointer was there for a moment.
Glide g_worldEdge;
u32 g_awayFromEdge = 0;

void showScrollPointer(EMapDirection direction)
{
    if (direction != MAP_DIRECTION_NONE)
        gpMouseManager->SetPointer(direction + ADV_SCROLL_POINTER, mouseManager::ADVENTURE_SET);
    else if (gpMouseManager->GetFrame() >= ADV_SCROLL_POINTER
             && gpMouseManager->GetFrame() <= ADV_SCROLL_NORTHWEST)
        gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
}

void glideWorld(TViewWorldWindow& world)
{
    const i32 next = gpInputManager->PeekEvent().id;
    const EMapDirection direction = gpAdvManager->PointerEdge();
    const bool worldStays = next == MESSAGE_NONE || next == MESSAGE_MOUSE_MOVE;
    if (direction == MAP_DIRECTION_NONE || !worldStays
        || g_zoom.steps || g_scroll.going || g_scroll.dx || g_scroll.dy) {
        g_worldEdge = Glide();
        g_awayFromEdge = GameTime::Get();
        showScrollPointer(MAP_DIRECTION_NONE);
        if (worldStays && !g_zoom.steps)
            settleWorld(world);
        return;
    }
    if (GameTime::ElapsedSince(g_awayFromEdge) < kEdgePeriod)
        return;
    const i32 squares = std::clamp<i32>(gConfig.WindowScrollSpeed, SCROLL_SPEED_SLOW, SCROLL_SPEED_FAST) + 1;
    const i32 x = normalDirTable[direction].m_x * squares;
    const i32 y = normalDirTable[direction].m_y * squares;
    if (g_worldEdge.period == 0 || !sameWay(g_worldEdge, x, y))
        g_worldEdge = startGlide(x, y, kEdgePeriod);
    if (const i32 way = pixelsDue(g_worldEdge)) {
        g_mapMoved = GameTime::Get();
        headFor(g_worldSettle, g_worldEdge);
        const bool moved = world.ScrollByPixels(x * way, y * way);
        showScrollPointer(moved ? direction : MAP_DIRECTION_NONE);
    }
}

// Moves the adventure map on. What the keys still ask for is dropped when the
// game answers something else or opens a window.
void moveMapOn()
{
    if (!gpAdvManager || !ScrollsByPixel())
        return;
    const message next = gpInputManager->PeekEvent();
    const bool mapStays = next.id == MESSAGE_NONE || next.id == MESSAGE_MOUSE_MOVE
        || (g_keyWay > 0 && (next.id == MESSAGE_KEY_UP || isScrollKey(next)));
    if (g_zoom.steps || !isMap(topWindow()) || !mapStays) {
        g_keyWay = 0;
        g_atEdge = false;
        g_edge = Glide();
        return;
    }
    glideMap();
}

bool carryOutZoom(message& msg)
{
    const Zoom asked = g_zoom;
    g_zoom = Zoom();
    heroWindow* top = topWindow();
    if (!top || top != asked.window)
        return false;
    if (isMap(top)) {
        if (asked.by == ZoomBy::Button || asked.steps > 0 || gpAdvManager->advWindow->chatEdit->focus)
            return false;
        msg = keyMessage(MESSAGE_KEY_DOWN, KEYCODE_V);
        return true;
    }
    TViewWorldWindow* world = dynamic_cast<TViewWorldWindow*>(top);
    if (!world || world->Zoom(asked.steps, asked.x, asked.y) || asked.steps < 0
        || asked.by == ZoomBy::Button)
        return false;
    // Closer than the world view shows is the map itself.
    gpAdvManager->PlaceMap(world->PointAt(asked.x, asked.y), asked.x, asked.y);
    // The window's button closes it once the key is up again.
    msg = keyMessage(MESSAGE_KEY_DOWN, KEYCODE_ESCAPE);
    g_releaseEscape = true;
    return true;
}

// The finger is read while the map is drawn, too. What it goes then adds to
// the next way, so this one is taken before:
//
//     finger    ---5---|---4---|---6---
//     map         draw 5 | draw 4 | draw 6
Way takeWay()
{
    const Way way = { g_scroll.dx, g_scroll.dy };
    g_scroll.dx = g_scroll.dy = 0;
    return way;
}

// The whole squares of the way; the rest of it waits for the next.
//
//     finger     ------------>            40 pixels
//     map        |-------|                one square, 32
//     waits              |--->            8
Way takeSquares(i32 square)
{
    const i32 columns = wholeSteps(g_scroll.dx, square);
    const i32 rows = wholeSteps(g_scroll.dy, square);
    return { columns, rows };
}

bool carryOutScroll(message& msg)
{
    heroWindow* top = topWindow();
    if (!top || top != g_scroll.window) {
        g_scroll = Scroll();
        return false;
    }
    // What a finger pulls to the right shows what is on the left.
    if (isMap(top) && !ScrollsByPixel()) {
        const Way way = takeSquares(ADV_TILE_SIZE);
        if (way.x || way.y) {
            gpAdvManager->MoveMapOrigin(gpAdvManager->map_origin.x - way.x, gpAdvManager->map_origin.y - way.y);
            gpAdvManager->ForceNewHover();
        }
    } else if (isMap(top)) {
        if (GameTime::ElapsedSince(g_mapMoved) < kMapPeriod)
            return false;
        const Way way = takeWay();
        moveMap(-way.x, -way.y);
    } else if (TViewWorldWindow* world = dynamic_cast<TViewWorldWindow*>(top)) {
        if (GameTime::ElapsedSince(g_mapMoved) < kMapPeriod)
            return false;
        g_mapMoved = GameTime::Get();
        const i32 square = world->TileSize();
        const Way way = ScrollsByPixel() ? takeWay() : takeSquares(square);
        const i32 size = ScrollsByPixel() ? 1 : square;
        world->ScrollByPixels(-way.x * size, -way.y * size);
    } else if (dynamic_cast<TSpellbookWindow*>(top)) {
        if (g_scroll.pageTurned || std::abs(g_scroll.dx) < kPageWay
            || std::abs(g_scroll.dx) < std::abs(g_scroll.dy))
            return false;
        g_scroll.pageTurned = true;
        msg = keyMessage(MESSAGE_KEY_DOWN, g_scroll.dx < 0 ? KEYCODE_RIGHT : KEYCODE_LEFT);
        return true;
    } else if (slider* bar = sliderFor(*top, g_scroll.startX, g_scroll.startY)) {
        const i32 row = bar->pageSize > 0 ? bar->height / bar->pageSize : kPlainRow;
        if (const i32 rows = wholeSteps(g_scroll.dy, row > 0 ? row : kPlainRow))
            bar->ScrollBy(-rows);
    }
    return false;
}

}

void OfferGestures(bool offer)
{
    platform::scrollsAt = offer ? scrollsAt : nullptr;
    platform::listPlace = offer ? listPlace : nullptr;
    platform::startScroll = offer ? startScroll : nullptr;
    platform::scroll = offer ? scroll : nullptr;
    platform::endScroll = offer ? endScroll : nullptr;
    platform::zoom = offer ? zoom : nullptr;
    platform::scale = offer ? scale : nullptr;
}

bool ScrollsByHand()
{
    return g_scroll.going;
}

bool ScrollMapAtEdge(const tilePoint& direction, i32 squares)
{
    const i32 x = direction.m_x * squares;
    const i32 y = direction.m_y * squares;
    if (g_edge.period == 0 || !sameWay(g_edge, x, y)) {
        g_edge = startGlide(x, y, kEdgePeriod);
        g_edgeEnds = false;
    }
    g_atEdge = true;
    return !g_edgeEnds;
}

void ScrollMapByKey(const tilePoint& direction, i32 squares)
{
    const i32 x = direction.m_x * squares;
    const i32 y = direction.m_y * squares;
    if (g_keyWay == 0 || !sameWay(g_key, x, y)) {
        g_key = startGlide(x, y, kKeyPeriod);
        g_keyWay = 0;
    }
    // Two steps at most wait, so that the map stops soon after the key. Only
    // whole ones are added, so that it stops on a square.
    if (g_keyWay <= ADV_TILE_SIZE)
        g_keyWay += ADV_TILE_SIZE;
}

bool CarryOutGesture(message& msg)
{
    g_asked = GameTime::Get();
    if (g_releaseEscape) {
        g_releaseEscape = false;
        msg = keyMessage(MESSAGE_KEY_UP, KEYCODE_ESCAPE);
        return true;
    }
    moveMapOn();
    if (ScrollsByPixel()) {
        if (TViewWorldWindow* world = dynamic_cast<TViewWorldWindow*>(topWindow()))
            glideWorld(*world);
    }
    if (g_zoom.steps)
        return carryOutZoom(msg);
    if (g_scroll.dx || g_scroll.dy)
        return carryOutScroll(msg);
    return false;
}

bool PointerIsFinger()
{
    return platform::pointerIsFinger;
}

bool PointerDrawnApart(i32& x, i32& y)
{
    if (!platform::drawnPointer.held)
        return false;
    x = platform::drawnPointer.x & ~1;
    y = platform::drawnPointer.y;
    return true;
}
