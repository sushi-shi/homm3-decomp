// The map viewing window interface: a viewing window (the mini map)
// reports view-rectangle moves to its controller. It is an MFC window with
// an empty message map of its own.
//
// Evidence: MapViewingWnd.cpp. The message map is at 0x53ef08, with CWnd's
// for a base; the vtable (0x53f0e8) differs from CWnd's in that slot alone.
// The controller's slot order is the vtables' (TMapView's thunks name them).
#ifndef HOMM3_EDITOR_MAPVIEWINGWND_H
#define HOMM3_EDITOR_MAPVIEWINGWND_H

// The header brings the MFC window classes itself: MapViewingWnd.cpp
// includes nothing else.
//
// Evidence: the object runs no initializer at all (no guard), so it does
// without stdafx.h.
#include <afxwin.h>

class TMapViewingWnd : public CWnd {
public:
    class TController;

protected:
    DECLARE_MESSAGE_MAP()
};

// The controller hears the view's new top left cell and its new size in
// cells.
class TMapViewingWnd::TController {
public:
    virtual void onMoveMapViewRect(TMapViewingWnd* pWnd, const CPoint& pos) = 0;
    virtual void onSizeMapViewRect(TMapViewingWnd* pWnd, const CSize& size) = 0;
};

#endif  /* HOMM3_EDITOR_MAPVIEWINGWND_H */
