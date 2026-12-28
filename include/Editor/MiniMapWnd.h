// The mini map: the whole map layer scaled to a fixed size with the
// main view's rectangle drawn over it. It draws into a 16-bit picture
// and tints the obstacle area like the map edit window. The view rectangle is
// kept in tiles.
#ifndef HOMM3_EDITOR_MINIMAPWND_H
#define HOMM3_EDITOR_MINIMAPWND_H

#include "Dialogs/Canvas.h"
#include "Editor/Colors.h"
#include "Editor/GameMap.h"
#include "Editor/MapViewingWnd.h"
#include "Editor/T16bppBitmap.h"

class TGameMapMask;

class TMiniMapWnd : public dialogs::Canvas, public TMapViewingWnd {
public:
    // The client's width and height, whatever the map's size.
    enum { s_kClientSize = 144 };

    TMiniMapWnd(TMapViewingWnd::TController* pController, const TGameMap* pMap, const TGameMapMask* pObstacleMask,
                bool bSecondLayer);

    void clearMap();
    void setMapLayer(const TGameMap* pMap, const TGameMapMask* pObstacleMask, bool bSecondLayer);
    void moveViewRect(const TCell& pos);
    void sizeViewRect(const TCellSize& size);
    // The map or the obstacle area has changed.
    void update() { _m_bChanged = true; }

    // The picture as it is on the screen.
    const T16bppBitmap& getPicture();
    void onPaint(dialogs::Drawing& drawing) override;

protected:
    void onPointerMoved(dialogs::Point point) override;
    void onButtonDown(dialogs::MouseButton button, u32 modifiers) override;
    void onButtonUp(dialogs::MouseButton button) override;

private:
    void _processDrag(dialogs::Point point);
    u16 _computeColor(const TGameMap::TLayer& layer, i32 x, i32 y) const;
    void _drawViewRect();

    TMapViewingWnd::TController* _m_pController;
    const TGameMap* _m_pMap;
    const TGameMapMask* _m_pObstacleMask;
    bool _m_bSecondLayer;
    TCell _m_viewPos;
    TCellSize _m_viewSize;
    T16bppBitmap _m_backBuffer;
    bool _m_bChanged;
    u32 _m_version;
};

#endif
