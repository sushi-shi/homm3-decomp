// MapViewingWnd.h - the map viewing window interface (MapViewingWnd.cpp):
// a viewing window (the mini map) reports view-rectangle moves to its
// controller. The Windows class is an MFC window with an empty message map
// of its own. The controller's slot order is the vtables'.
#ifndef HOMM3_EDITOR_MAPVIEWINGWND_H
#define HOMM3_EDITOR_MAPVIEWINGWND_H

// The header brings the MFC window classes itself: MapViewingWnd.cpp reads
// nothing else, and its object runs no initializer at all (no guard, so no
// stdafx.h).
#include <afxwin.h>

class TMapViewingWnd : public CWnd {
public:
    class TController;

protected:
    DECLARE_MESSAGE_MAP()
};

class TMapViewingWnd::TController {
public:
    virtual void onMoveMapViewRect(TMapViewingWnd* pWnd, const CPoint& pos) = 0;
    virtual void onSizeMapViewRect(TMapViewingWnd* pWnd, const CSize& size) = 0;
};

#endif
