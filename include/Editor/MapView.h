// The map view: the editor's controller over the document, the map frame,
// the mini map, the toolkit window and the status bar, and the Tools,
// Players, View and Edit menu handlers. It fills the middle of the main window
// and serves as the document's view, the editing window's controller, the
// toolkit window's client and the objects' edit context. The settings all
// views share (zoom, grid, passability) are static and reach every view
// through the file-static allMapViews set.
//
// The obstacle tool keeps a mask of the tiles to fill with obstacles,
// painted with sixteen brushes and filled by the random object placer. The
// view keeps the mask's own undo history, one list of masks per map
// revision of the document's undo queue, and follows the document's
// backups, undos and redos to switch between them. Erasing rivers and roads
// is the river and road type eRiverNone and eRoadNone (the toolkits' erase
// buttons); the eraser keeps a brush of its own.
#ifndef HOMM3_EDITOR_MAPVIEW_H
#define HOMM3_EDITOR_MAPVIEW_H

#include <map>
#include <memory>
#include <string>
#include <vector>

#include "fixed_ints.h"
#include "terrain_type.h"
#include "Dialogs/MainWindow.h"
#include "Editor/GameMapMask.h"
#include "Editor/GUIGameObject.h"
#include "Editor/MapDoc.h"
#include "Editor/MapEditingWnd.h"
#include "Editor/MapFrameWnd.h"
#include "Editor/MiniMapWnd.h"
#include "Editor/ObjectTypeTable.h"
#include "Editor/Player.h"
#include "Editor/Tile.h"
#include "Editor/ToolkitWnd.h"

class TMapView : public dialogs::Dialog,
                 public dialogs::CommandTarget,
                 public TMapDoc::TView,
                 private TMapEditingWnd::TController,
                 private TToolkitWndClient,
                 private TGUIGameObject::TEditContext {
public:
    // The status bar, which the main frame implements: the selected
    // object's name, the current player and the map's size.
    class TStatusUI {
    public:
        virtual void showObjectName() = 0;
        virtual void hideObjectName() = 0;
        virtual void setObjectName(const std::string& name) = 0;
        virtual void setCurPlayer(TPlayer player) = 0;
        virtual void setMapSize(u32 width, u32 height, bool bTwoLayer) = 0;

    protected:
        ~TStatusUI() {}
    };

    // The document must have a map.
    TMapView(TMapDoc* pDocument, TStatusUI* pStatusUI);
    ~TMapView();

    // A new or opened map.
    void OnInitialUpdate();
    void OnUpdate(const TMapDoc::TNotification* pNotification) override;
    // The program's idle loop. Whether it wants to be called again soon.
    bool OnIdle(u32 time);
    void onSize() override;

    static void animate(u32 frameNum);
    static void resetAnimation();
    static void setZoom(TZoom zoom);
    static void setViewGrid(bool bViewGrid);
    static void setViewPassability(bool bViewPassability);

    TMapDoc* getPDocument() { return _m_pDocument; }
    TMapFrameWnd& getMapFrameWnd() { return *_m_pMapFrameWnd; }
    TMiniMapWnd& getMiniMapWnd() { return *_m_pMiniMapWnd; }
    TToolkitWnd& getToolkitWnd() { return _m_toolkitWnd; }
    // Whose handlers come before the view's own.
    dialogs::CommandTarget& getEditTarget() { return _m_pMapFrameWnd->getEditWnd(); }

private:
    // The tools; startup until the first OnInitialUpdate.
    enum _TMode {
        _eModeStartup,
        _eModeTerrain,
        _eModeRiver,
        _eModeRoad,
        _eModeErase,
        _eModeObjects,
        _eModeObstacles
    };

    // The terrain and erase brushes: square footprints of one, two or four
    // tiles, or a rectangle dragged out and filled.
    enum _TBrush {
        _eBrush1x1,
        _eBrush2x2,
        _eBrush4x4,
        _eBrushFill
    };

    // The obstacle brushes, each in the four brush shapes (the obstacle
    // brush tool bar's order): obstacles, obstacles with a clear border,
    // erasing, and erasing that leaves the obstacles around it a clear
    // border. A clear border is a margin that an obstacle's footprint may
    // reach into but where none is asked for.
    enum _TObstacleBrush {
        _eObstacleBrushArea1x1,
        _eObstacleBrushArea2x2,
        _eObstacleBrushArea4x4,
        _eObstacleBrushAreaFill,
        _eObstacleBrushBorderedArea1x1,
        _eObstacleBrushBorderedArea2x2,
        _eObstacleBrushBorderedArea4x4,
        _eObstacleBrushBorderedAreaFill,
        _eObstacleBrushErase1x1,
        _eObstacleBrushErase2x2,
        _eObstacleBrushErase4x4,
        _eObstacleBrushEraseFill,
        _eObstacleBrushBorderedErase1x1,
        _eObstacleBrushBorderedErase2x2,
        _eObstacleBrushBorderedErase4x4,
        _eObstacleBrushBorderedEraseFill
    };

    // The obstacle mask's undo history of one map revision, and the
    // histories of the other revisions by revision.
    typedef std::vector<TGameMapMask> _TObstacleMaskHistory;
    typedef std::map<u32, _TObstacleMaskHistory> _TObstacleMaskHistoryMap;

    bool onToolkitCanCreateObject(TToolkitWnd* pToolkitWnd, const TObjectType& objType) override;
    void onToolkitGrabObject(TToolkitWnd* pToolkitWnd, const TObjectType& objType) override;

    void onMoveMapViewRect(TMapViewingWnd* pWnd, const TCell& pos) override;
    void onSizeMapViewRect(TMapViewingWnd* pWnd, const TCellSize& size) override;
    void onEditCursorTilePosChanged(TMapEditingWnd* pWnd, const TCell& pos) override;
    void onEditObjectSelected(TMapEditingWnd* pWnd, u32 objID) override;
    void onEditEditObject(TMapEditingWnd* pWnd, u32 objID) override;
    void onEditDeleteObject(TMapEditingWnd* pWnd, u32 objID) override;
    void onEditGrabObject(TMapEditingWnd* pWnd, u32 objID) override;
    void onEditCopyObject(TMapEditingWnd* pWnd, u32 objID) override;
    void onEditPlaceObject(TMapEditingWnd* pWnd, const TGUIGameObject& obj, u32 x, u32 y) override;
    void onEditDiscardObject(TMapEditingWnd* pWnd, const TGUIGameObject& obj) override;
    void onEditPasteObject(TMapEditingWnd* pWnd, const TGameObject& obj, const TCellExtent& rect) override;
    void onEditBrushBeginDrag(TMapEditingWnd* pWnd, const TCellExtent& rect) override;
    void onEditBrushEndDrag(TMapEditingWnd* pWnd) override;
    void onEditBrushDrag(TMapEditingWnd* pWnd, const TCellExtent& rect) override;
    void onEditFillRectAnchor(TMapEditingWnd* pWnd, const TCellExtent& rect) override;
    void onEditFillRectDrag(TMapEditingWnd* pWnd, const TCellExtent& rect) override;
    void onEditFillRectEndDrag(TMapEditingWnd* pWnd, const TCellExtent& rect) override;

    // The objects' properties (MapViewProperties.cpp).
    bool onEditProperties(TGameObject* pObj, TGameMap* pMap, bool bSecondLayer, u32 objID) override;
    bool onEditProperties(THeroPlaceholder* pObj, TGameMap* pMap, bool bSecondLayer, u32 objID) override;
    bool onEditProperties(TNonRandomHero* pObj, TGameMap* pMap, bool bSecondLayer, u32 objID) override;
    bool onEditProperties(TRandomHero* pObj, TGameMap* pMap, bool bSecondLayer, u32 objID) override;
    bool onEditProperties(TPrison* pObj, TGameMap* pMap, bool bSecondLayer, u32 objID) override;
    bool onEditProperties(TTown* pObj, TGameMap* pMap, bool bSecondLayer, u32 objID) override;
    bool onEditProperties(TEvent* pObj, TGameMap* pMap, bool bSecondLayer, u32 objID) override;
    bool onEditProperties(TMonster* pObj, TGameMap* pMap, bool bSecondLayer, u32 objID) override;
    bool onEditProperties(TFlaggableObject* pObj, TGameMap* pMap, bool bSecondLayer, u32 objID) override;
    bool onEditProperties(TAbandonedMine* pObj, TGameMap* pMap, bool bSecondLayer, u32 objID) override;
    bool onEditProperties(TGarrison* pObj, TGameMap* pMap, bool bSecondLayer, u32 objID) override;
    bool onEditProperties(TSign* pObj, TGameMap* pMap, bool bSecondLayer, u32 objID) override;
    bool onEditProperties(TGameArtifact* pObj, TGameMap* pMap, bool bSecondLayer, u32 objID) override;
    bool onEditProperties(TSpellScroll* pObj, TGameMap* pMap, bool bSecondLayer, u32 objID) override;
    bool onEditProperties(TGameResource* pObj, TGameMap* pMap, bool bSecondLayer, u32 objID) override;
    bool onEditProperties(TBlackBox* pObj, TGameMap* pMap, bool bSecondLayer, u32 objID) override;
    bool onEditProperties(TScholar* pObj, TGameMap* pMap, bool bSecondLayer, u32 objID) override;
    bool onEditProperties(TSeersHut* pObj, TGameMap* pMap, bool bSecondLayer, u32 objID) override;
    bool onEditProperties(THolyGrail* pObj, TGameMap* pMap, bool bSecondLayer, u32 objID) override;
    bool onEditProperties(TShrine* pObj, TGameMap* pMap, bool bSecondLayer, u32 objID) override;
    bool onEditProperties(TRandomGenerator* pObj, TGameMap* pMap, bool bSecondLayer, u32 objID) override;
    bool onEditProperties(TRandomlyAlignedGenerator* pObj, TGameMap* pMap, bool bSecondLayer, u32 objID) override;
    bool onEditProperties(TRandomlyLeveledGenerator* pObj, TGameMap* pMap, bool bSecondLayer, u32 objID) override;
    bool onEditProperties(TQuestGuard* pObj, TGameMap* pMap, bool bSecondLayer, u32 objID) override;
    bool onEditProperties(TWitchHut* pObj, TGameMap* pMap, bool bSecondLayer, u32 objID) override;

    void OnToolsMapSpecifications();
    void OnToolsValidateMap();
    void OnToolsObstaclesPlace();
    void OnUpdateToolsObstaclesPlace(dialogs::CommandState& state);
    void OnViewUnderground();
    void OnUpdateViewUnderground(dialogs::CommandState& state);
    void OnEditUndo();
    void OnUpdateEditUndo(dialogs::CommandState& state);
    void OnEditRedo();
    void OnUpdateEditRedo(dialogs::CommandState& state);
    void OnEditFind();
    void OnUpdateEditFind(dialogs::CommandState& state);
    void OnEditFindNext();
    void OnEditFindPrev();
    void OnUpdateEditFindNext(dialogs::CommandState& state);

    void _addToolCommands();
    // Commands that select a tool, that also select one of its kinds, brushes
    // or slots, and that set the brush of the active tool.
    void _onTool(i32 command, _TMode mode);
    template <class T>
    void _onToolChoice(i32 command, _TMode mode, T TMapView::*pChosen, T choice);
    void _onBrush(i32 command, _TBrush brush);
    // The brush of the terrain or the erase tool if one of them is active.
    _TBrush* _getActiveBrush();
    // Give the edit window the active tool's brush, and show its toolkit.
    void _realizeTool();

    TGameMap* _getPMap() const { return _m_pDocument->getPMap(); }
    void _placeObjectImpl(std::auto_ptr<TGameObject> pObj, u32 x, u32 y);
    void _placeObjectWithExceptionHandlingImpl(std::auto_ptr<TGameObject> pObj, u32 x, u32 y);
    void _setViewUnderground(bool bViewUnderground);
    // The map may have got or lost its underground.
    void _followMapLevels();
    void _setMode(_TMode newMode);
    void _setCurrentPlayer(TPlayer player);
    void _realizeBrush(_TBrush brush);
    void _backupObstacleMask();
    void _paintObstacles(const TCellExtent& rect);
    void _fileObstacleMaskHistory();
    void _updateWindows();
    void _findNext(bool bBackwards);

    static TZoom _s_zoom;
    static bool _s_bViewGrid;
    static bool _s_bViewPassability;

    TMapDoc* _m_pDocument;
    TStatusUI* _m_pStatusUI;
    std::unique_ptr<TGameMapMask> _m_pObstacleMask;
    TMapFrameWnd* _m_pMapFrameWnd;
    TMiniMapWnd* _m_pMiniMapWnd;
    TToolkitWnd _m_toolkitWnd;
    // The document revision the obstacle mask history belongs to.
    u32 _m_revision;
    // The masks to undo, before the position, and to redo, from it on.
    _TObstacleMaskHistory _m_obstacleMaskHistory;
    u32 _m_obstacleMaskHistoryPos;
    _TObstacleMaskHistoryMap _m_obstacleMaskHistories;
    // The top-left tile of the visible part of the map.
    TCell _m_viewPos;
    bool _m_bViewUnderground;
    _TMode _m_mode;
    TObjectSlot _m_objectSlot;
    _TBrush _m_brush;
    TTerrainType _m_terrainType;
    TRiverType _m_riverType;
    TRoadType _m_roadType;
    _TBrush _m_eraseBrush;
    _TObstacleBrush _m_obstacleBrush;
    TPlayer _m_currentPlayer;
    // The object that follows the pointer: one of the map's, with the place it
    // came from, or a new one, which the view owns.
    const TGUIGameObject* _m_pFloatingObj;
    std::auto_ptr<TGameObject> _m_pNewFloatingObj;
    u32 _m_floatingObjX;
    u32 _m_floatingObjY;
    i32 _m_lastFindType;
};

#endif
