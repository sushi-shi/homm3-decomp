// The map edit window: the editing window over one map layer that the map
// frame embeds. It draws the layer into a 16-bit picture, tracks the
// selection, the floating (grabbed) object, the terrain brush and the fill
// rectangle, scrolls through its own scroll bars and the middle-button
// panner, names the object under the pointer and reports every edit to its
// controller. A copied object is a text on the system's clipboard.
//
// The window works in one of three modes: selection (pick, grab, copy and
// paste objects), brush (drag a brush of a fixed size in cells) and fill
// (drag a rectangle between two cells). The selection and brush frames invert
// the pixels below them.
#ifndef HOMM3_EDITOR_MAPEDITWND_H
#define HOMM3_EDITOR_MAPEDITWND_H

#include <string>

#include "fixed_ints.h"
#include "Dialogs/Canvas.h"
#include "Dialogs/MainWindow.h"
#include "Editor/GameMap.h"
#include "Editor/MapEditingWnd.h"
#include "Editor/PannerCtrl.h"
#include "Editor/T16bppBitmap.h"
#include "Editor/Tile.h"

class TGUIGameObject;
class TGameMapMask;

class TMapEditWnd : public dialogs::Canvas,
                    public dialogs::CommandTarget,
                    public TMapEditingWnd,
                    private TPannerCtrlClient {
public:
    enum _TMode {
        _eModeSel,
        _eModeBrush,
        _eModeFill
    };

    TMapEditWnd(TMapEditingWnd::TController* pController, i32 fileVersion, const TGameMap* pMap,
                const TGameMapMask* pObstacleMask, bool bSecondLayer, TZoom zoom, bool bShowGrid,
                bool bShowPassability);

    void clearMap();
    void setMapLayer(const TGameMap* pNewMap, const TGameMapMask* pNewObstacleMask, bool bNewSecondLayer);
    void moveViewRect(const TCell& pos);
    // The map or what is shown over it has changed.
    void update() { _m_bChanged = true; }
    void setZoom(TZoom newZoom);
    void showGrid(bool bShow);
    void showPassability(bool bShow);
    void selectObject(u32 objID);
    // Float an object under the pointer until the capture of it ends.
    void grabObject(const TGUIGameObject& obj);
    void onUndo();
    void onObjectRemoved(u32 removedObjID);
    void animate(u32 frameNum);
    void resetAnimation();
    void makeVisible(u32 objID);
    void selectionMode();
    void brushMode(const TCellSize& size);
    void fillMode();
    TMapLayerObjectID getSelectedObjectID() const { return _m_selectedObjID; }
    // The canvas has another size.
    void OnSize();
    // The program's idle loop: a grab that waits, a drag beyond the edge and
    // the panner. Whether it wants to be called again soon.
    bool OnTimer(u32 time);

    // The picture as it is on the screen.
    const T16bppBitmap& getPicture();
    void onPaint(dialogs::Drawing& drawing) override;

protected:
    void onPointerMoved(dialogs::Point point) override;
    void onPointerLeft() override;
    void onButtonDown(dialogs::MouseButton button, u32 modifiers) override;
    void onButtonUp(dialogs::MouseButton button) override;
    void onDoubleClick() override;
    void onWheel(i32 notches, u32 modifiers) override;
    void onScroll(dialogs::Axis axis, dialogs::ScrollStep step, i32 position) override;
    void onCaptureLost() override;
    void onKey(dialogs::KeyPress press) override;

private:
    bool canPanHorizontally() override { return scrollBar(dialogs::Axis::Across).canScroll(); }
    bool canPanVertically() override { return scrollBar(dialogs::Axis::Down).canScroll(); }
    void pan(i32 dx, i32 dy) override;
    void onPannerCursor(const dialogs::Cursor& cursor) override { setCursor(cursor); }
    void onPanEnd() override { releaseCapture(); }

    void OnMouseMove(dialogs::Point point);
    void OnLButtonDown(dialogs::Point point, u32 modifiers);
    void OnEditProperties();
    void OnEditDelete();
    void OnLeft();
    void OnRight();
    void OnUp();
    void OnDown();
    void OnEditCut();
    void OnEditCopy();
    void OnEditPaste();
    void OnUpdateEditPaste(dialogs::CommandState& state);
    void OnContextMenu();
    void OnUpdateSelectionCommand(dialogs::CommandState& state);

    void _grab();
    void _turnAutoScrollOn();
    void _turnAutoScrollOff() { _m_bAutoScrollOn = false; }
    void _handleAutoScroll(dialogs::Point point, u32 time);
    void _setMode(_TMode newMode);
    void _setToolTipObj(u32 objID);
    void _clearToolTipObj();
    void _trackToolTipObj(dialogs::Point point);
    void _setBrushOn(bool bBrushOn);
    void _setBrushPos(const TCell& pos);
    void _setFillRectAnchor(const TCell& pos);
    void _setFillRectDragPos(const TCell& pos);
    void _forgetSelection();
    void _updateScrollBars();
    void _updateGrabCursor();
    void _drawFrame(const TCellExtent& cells);
    void _drawFloatingObject();
    void _drawMap();
    void _drawTiles(const TCellExtent& cells);
    void _drawObjects(const TCellExtent& cells);
    void _drawObstacleArea(const TCellExtent& cells);
    void _drawGrid(const TCellExtent& cells);
    void _drawPassability(const TCellExtent& cells);
    void _generateMouseMove();
    void _copySelectedObject();
    TMapLayerObjectID _pickObject(dialogs::Point point) const;
    TCell _computeCell(dialogs::Point point) const;
    TCell _computeFloatingObjPos(dialogs::Point point) const;
    TCellExtent _computeFloatingObjRect() const;
    TCellSize _computeViewRectSize() const;
    TCellExtent _computeViewRect() const { return TCellExtent(_m_viewPos, _computeViewRectSize()); }
    TCellExtent _computeCellsInSight() const;
    TCell _computeBrushPos(dialogs::Point point) const;
    TCellExtent _computeFillRect() const;
    TCell _computeFillRectDragPos(dialogs::Point point) const;
    TCell _noCell() const { return TCell(_m_pMap->getWidth(), _m_pMap->getHeight()); }
    i32 _getTileSize() const { return akZoomTraits[_m_zoom].m_tileSize; }
    const TGameMap::TLayer& _getMapLayer() const;

    TMapEditingWnd::TController* _m_pController;
    // The object format version the map view passes (28, the Shadow of
    // Death map version).
    i32 _m_fileVersion;
    const TGameMap* _m_pMap;
    const TGameMapMask* _m_pObstacleMask;
    bool _m_bSecondLayer;
    TPannerCtrl _m_panner;
    // The top left cell in view.
    TCell _m_viewPos;
    T16bppBitmap _m_backBuffer;
    // Whether the picture is to be drawn anew, and how often it was.
    bool _m_bChanged;
    u32 _m_version;
    u32 _m_frameNum;
    bool _m_bDragging;
    // The cell under the pointer; the map's width and height for none.
    TCell _m_cursorTilePos;
    bool _m_bAutoScrollOn;
    dialogs::Point _m_autoScrollPoint;
    u32 _m_autoScrollTime;
    TScrollRate _m_hAutoScroll;
    TScrollRate _m_vAutoScroll;
    _TMode _m_mode;
    TZoom _m_zoom;
    bool _m_bShowGrid;
    bool _m_bShowPassability;
    TMapLayerObjectID _m_selectedObjID;
    TMapLayerObjectID _m_toolTipObjID;
    // The object following the pointer and its location (bottom right cell).
    const TGUIGameObject* _m_pFloatingObj;
    TCell _m_floatingObjPos;
    // A press on an object that turns into a grab (or a copy, with Ctrl)
    // after the double-click time or once the pointer moves away.
    TMapLayerObjectID _m_potentialGrabID;
    bool _m_bPotentialCopy;
    dialogs::Point _m_potentialGrabPoint;
    u32 _m_potentialGrabTime;
    // Whether the brush frame, or in fill mode the fill rectangle, is shown.
    bool _m_bBrushOn;
    // The brush's top left cell.
    TCell _m_brushPos;
    TCellSize _m_brushSize;
    // Opposite corner cells of the fill rectangle, both inside it.
    TCell _m_fillRectAnchor;
    TCell _m_fillRectDragPos;
};

#endif
