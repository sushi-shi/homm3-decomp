#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "advmgr.h"
#include "adventuremapwindow.h"
#include "era.h"
#include "era_map_drag.h"
#include "era_settings.h"
#include "message.h"
#include "mousemgr.h"
#include "struct.h"
#include "widget.h"
#include "window.h"
#include "winmgr.h"

#include <limits.h>
#include <stdlib.h>

namespace Era {

// Keep the remainder signed. At a border the center of the view must be on the map.
// +------|------|------|    first drawn tile shifts with the pointer
//      <-|  -5  |           shift by -37 = one more tile plus -5 pixels
ScrollOffset::ScrollOffset(int start, int offset, int center, int side)
    : tile(start - offset / ADV_TILE_SIZE), pixels(offset % ADV_TILE_SIZE)
{
    const int low = -center, high = side - 1 - center;
    const int at = tile * ADV_TILE_SIZE - pixels;
    if (at < low * ADV_TILE_SIZE || at > high * ADV_TILE_SIZE) {
        tile = at < low * ADV_TILE_SIZE ? low : high;
        pixels = 0;
    }
}

bool draggedFar(int dx, int dy) { return abs(dx) >= 26 || abs(dy) >= 26; }

namespace {
enum { FrameTime = 8 };

bool enabled() { return plugins() && settings().smoothMapScroll; }

struct Place {
    int x, y;
    bool operator!=(const Place& other) const { return x != other.x || y != other.y; }
};

// What the map shows.
struct View {
    type_point origin;
    int scrollX, scrollY;
    bool operator==(const View& other) const
    {
        return origin == other.origin && scrollX == other.scrollX && scrollY == other.scrollY;
    }
};

View shownView()
{
    View view;
    view.origin = gpAdvManager->map_origin;
    view.scrollX = gpAdvManager->scrollX;
    view.scrollY = gpAdvManager->scrollY;
    return view;
}

// Released -> Held (the button is down) -> Dragged (the mouse has gone 26 points) -> Released
enum State { Released, Held, Dragged };
State s_state = Released;
Place s_start, s_last;          // of the mouse
Place s_pointer;                // where the pointer is drawn while the map is dragged
int s_frame;
mouseManager::EPointerSet s_set;
View s_from, s_shown;           // at the start, and as this code has left it
bool s_moved;
u32 s_drawn;
heroWindow* s_view;             // a window for the right button that may turn into a drag
bool s_hovered;                 // s_under holds what the last hover saw
View s_under;

void forgetHover()
{
    gpAdvManager->lastHoverX = gpAdvManager->lastHoverY = INT_MIN;
}

void release()
{
    const bool held = s_state == Dragged;
    s_state = Released;
    s_moved = s_hovered = false;
    s_view = NULL;
    if (held && gpMouseManager)
        gpMouseManager->Update(false);
}

bool farEnough(int x, int y) { return draggedFar(x - s_start.x, y - s_start.y); }

void begin()
{
    s_state = Dragged;
    gpMouseManager->SetPointer(s_frame, s_set);
    gpMouseManager->Update(true);
}

void follow(int x, int y, bool atOnce)
{
    if (s_state == Released)
        return;
    if (gpAdvManager->bCurHeroMobile || !(shownView() == s_shown) ||
            gpWindowManager->TopWindow() != gpAdvManager->advWindow) {
        release();
        return;
    }
    const Place now = { x, y };
    s_moved = s_moved || now != s_last;
    s_last = now;
    if (s_state == Held) {
        if (!farEnough(x, y))
            return;
        begin();
    }
    const u32 time = GameTime::Get();
    if (!s_moved || (!atOnce && time - s_drawn < FrameTime))
        return;
    s_moved = false;
    const ScrollOffset column(s_from.origin.x, s_from.scrollX + x - s_start.x, advManager::HERO_VIEW_TILE_X, MAP_WIDTH);
    const ScrollOffset row(s_from.origin.y, s_from.scrollY + y - s_start.y, advManager::HERO_VIEW_TILE_Y, MAP_HEIGHT);
    View next;
    next.origin = type_point(column.tile, row.tile, s_from.origin.z);
    next.scrollX = column.pixels;
    next.scrollY = row.pixels;
    if (next == s_shown)
        return;
    const bool squares = !(next.origin == s_shown.origin);
    gpAdvManager->map_origin = next.origin;
    gpAdvManager->scrollX = next.scrollX;
    gpAdvManager->scrollY = next.scrollY;
    s_shown = next;
    s_drawn = time;
    forgetHover();
    if (squares)
        gpAdvManager->UpdateRadar(true, true, false, false, false);
    gpAdvManager->CompleteDraw(column.tile, row.tile, next.origin.z, false, false);
    updateDragScreen();
}

void hover(int x, int y)
{
    forgetHover();
    gpAdvManager->ProcessHover(x, y);
}

void hold(int x, int y)
{
    release();
    gpMouseManager->GetPointerState(s_pointer.x, s_pointer.y, s_frame, s_set);
    gpAdvManager->DemobilizeCurrHero(false, false);
    s_start.x = x;
    s_start.y = y;
    s_last = s_start;
    s_from = s_shown = shownView();
    s_drawn = GameTime::Get() - FrameTime;
    s_state = Held;
}
}

bool draggingMap() { return s_state == Dragged; }

int dragButton(bool swapped) { return swapped ? VK_LBUTTON : VK_RBUTTON; }

void cancelMapDrag()
{
    if (s_state != Released)
        release();
}

void dragMap(const message& msg)
{
    if (!enabled()) {
        if (s_state != Released)
            release();
        return;
    }
    const int x = msg.mouseX, y = msg.mouseY;
    const bool pressed = msg.id == MESSAGE_WIDGET && msg.codeX == widget::WIDGET_RIGHT_SELECT;
    if (pressed || msg.id == MESSAGE_LEFT_BUTTON_DOWN || msg.id == MESSAGE_LEFT_BUTTON_UP ||
        (msg.id == MESSAGE_WIDGET && msg.codeX == widget::WIDGET_SELECT))
        release();
    if (msg.id == MESSAGE_WIDGET && gpAdvManager->InMapArea(x, y)) {
        hover(x, y);
        if (pressed)
            hold(x, y);
    }
    if (msg.id == MESSAGE_RIGHT_BUTTON_UP && s_state != Released) {
        follow(x, y, true);
        release();
        hover(x, y);
    } else if (msg.id == MESSAGE_NONE && s_state == Dragged) {
        // The drag begins with a logical right-click. GetAsyncKeyState
        // checks physical mouse buttons even when their functions are swapped.
        const int button = dragButton(GetSystemMetrics(SM_SWAPBUTTON) != 0);
        const bool down = (GetAsyncKeyState(button) & KEY_IS_DOWN) != 0;
        follow(s_last.x, s_last.y, !down);
        if (!down)
            release();
        if (s_state == Released)
            hover(s_last.x, s_last.y);
    }
}

bool dragOver(int x, int y)
{
    if (!enabled())
        return false;
    follow(x, y, false);
    if (s_state == Dragged)
        return true;
    // The same square of the view can show another one of the map.
    const View now = shownView();
    if (!s_hovered || !(now == s_under)) {
        forgetHover();
        s_under = now;
        s_hovered = true;
    }
    return false;
}

static int square(int at) { return (at < 0 ? at - (ADV_TILE_SIZE - 1) : at) / ADV_TILE_SIZE; }
int hoverColumn(int x) { return enabled() ? square(x - gpAdvManager->scrollX) : x / ADV_TILE_SIZE; }
int hoverRow(int y) { return enabled() ? square(y - gpAdvManager->scrollY) : y / ADV_TILE_SIZE; }

void dragViewOpens(heroWindow* view)
{
    if (view && s_state == Held && gpWindowManager->TopWindow() == gpAdvManager->advWindow)
        s_view = view;
    else if (s_state != Released)
        release();
}

bool dragView(const message& msg)
{
    if (s_state != Held || !s_view)
        return false;
    switch (msg.id) {
    case MESSAGE_RIGHT_BUTTON_UP:
    case MESSAGE_LEFT_BUTTON_DOWN:
    case MESSAGE_LEFT_BUTTON_UP:
        release();
        break;
    case MESSAGE_MOUSE_MOVE:
        if (!farEnough(msg.mouseX, msg.mouseY))
            break;
        s_last.x = msg.mouseX;
        s_last.y = msg.mouseY;
        s_moved = true;
        begin();
        return true;
    }
    return false;
}

void dragViewCloses(heroWindow* view)
{
    if (!view || view != s_view)
        return;
    s_view = NULL;
    if (s_state != Dragged) {
        release();
        return;
    }
    follow(s_last.x, s_last.y, true);
    if (s_state == Released)
        hover(s_last.x, s_last.y);
}

void dragWindowOpens(heroWindow* window)
{
    if (s_state != Released && window != s_view)
        release();
}

static void alignMap()
{
    forgetHover();
    gpAdvManager->scrollX = gpAdvManager->scrollY = 0;
}

void straightenMap()
{
    if (enabled()) {
        release();
        alignMap();
    }
}

void mapScrollingChanged()
{
    // ERA_SystemOptionsExtension, 0x1000C160: stop even when enabling the option.
    release();
    if (!settings().smoothMapScroll && gpAdvManager && gpAdvManager->advWindow)
        alignMap();
}

void holdPointer(int& x, int& y)
{
    if (s_state == Dragged) {
        x = s_pointer.x;
        y = s_pointer.y;
    }
}
}
