// The map viewing window interface: a viewing window (the mini map)
// reports view-rectangle moves to its controller.
#ifndef HOMM3_EDITOR_MAPVIEWINGWND_H
#define HOMM3_EDITOR_MAPVIEWINGWND_H

#include "Point.h"

// The cells of the map as its windows count them. A window, a brush or an
// object that floats can reach beyond the map's edges, so they have signs.
typedef TPoint<i32> TCell;
typedef TPoint<i32> TCellSize;
typedef TExtent<i32, i32> TCellExtent;

class TMapViewingWnd {
public:
    class TController;

protected:
    ~TMapViewingWnd() {}
};

// The controller hears the view's new top left cell and its new size in
// cells.
class TMapViewingWnd::TController {
public:
    virtual void onMoveMapViewRect(TMapViewingWnd* pWnd, const TCell& pos) = 0;
    virtual void onSizeMapViewRect(TMapViewingWnd* pWnd, const TCellSize& size) = 0;

protected:
    ~TController() {}
};

#endif
