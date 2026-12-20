// The map viewing window interface: a viewing window (the mini map)
// reports view-rectangle moves to its controller. It is an MFC window with
// an empty message map of its own.
#ifndef HOMM3_EDITOR_MAPVIEWINGWND_H
#define HOMM3_EDITOR_MAPVIEWINGWND_H

// The header brings the MFC window classes itself: MapViewingWnd.cpp
// includes nothing else.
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

#endif
