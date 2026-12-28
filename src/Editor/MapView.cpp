// The map view. It fills the middle of the main window with the map frame,
// the mini map and the toolkit window, and keeps the current tool with its
// brush, terrain, river or road type and object palette. The editing window's
// events become document operations, or strokes on the obstacle tool's own
// mask, whose undo history follows the document's revisions.
#include "Editor/MapView.h"
#include "terrain.h"

#include <assert.h>
#include <algorithm>
#include <set>

#include "gamecontext.h"
#include "objnames.h"
#include "retailobjecttype.h"
#include "Dialogs/Desktop.h"
#include "Editor/FindDlg.h"
#include "Editor/FormattedStdString.h"
#include "Editor/Hero.h"
#include "Editor/MapEditorText.h"
#include "Editor/MapValidation.h"
#include "Editor/Town.h"
#include "Editor/resource.h"

namespace {
// Shows the validation's notes in an edit box. The notes end in CR LF, as an
// edit takes it, and the line breaks inside them get the CR here.
class TMapValidationDlg : public dialogs::Dialog {
public:
    explicit TMapValidationDlg(const std::string& problems);

protected:
    void onInit() override;

private:
    std::string _m_problems;
};

TMapValidationDlg::TMapValidationDlg(const std::string& problems) : Dialog(IDD_MAP_VALIDATION)
{
    for (const char letter : problems) {
        if (letter == '\n' && (_m_problems.empty() || _m_problems.back() != '\r'))
            _m_problems += '\r';
        _m_problems += letter;
    }
}

void TMapValidationDlg::onInit()
{
    setText(kMapValidationCaptionStr);
    control(IDOK).setText(kOKStr);
    control(IDC_PROBLEMS_STATIC).setText(kProblemsStaticStr);
    Dialog::onInit();
    control(IDC_PROBLEMS_EDIT).setText(_m_problems);
    control(IDC_PROBLEMS_EDIT).focus();
}

void showMessage(const std::string& text)
{
    dialogs::messageBox(text, kAppTitleStr, dialogs::Buttons::OK, dialogs::Sign::Warning);
}

TTileExtent toTileExtent(const TCellExtent& rect)
{
    return TTileExtent(TTilePoint(rect.left(), rect.top()), TTilePoint(rect.width(), rect.height()));
}

// Every open map view, for the settings and the animation all views share.
std::set<TMapView*> allMapViews;
}  // namespace

// The settings all views share: the zoom, the grid and the passability
// overlay. Their setters apply them to every open view and keep them for
// the views opened later.
TZoom TMapView::_s_zoom = eZoom100;
bool TMapView::_s_bViewGrid = false;
bool TMapView::_s_bViewPassability = false;

// A new view shows the surface with no player chosen. The terrain and
// erase brushes are 2 x 2, the terrain is dirt, rivers are clear, roads
// are dirt, the object palette shows dirt and the obstacle brush is the
// bordered 2 x 2 area. No tool is active until OnInitialUpdate selects
// the terrain tool.
TMapView::TMapView(TMapDoc* pDocument, TStatusUI* pStatusUI)
    : Dialog(dialogs::kEmptyPanel),
      _m_pDocument(pDocument),
      _m_pStatusUI(pStatusUI),
      _m_pObstacleMask(new TGameMapMask(_getPMap()->getWidth(), _getPMap()->getHeight(), _getPMap()->isTwoLayer())),
      _m_toolkitWnd(this),
      _m_revision(0),
      _m_obstacleMaskHistoryPos(0),
      _m_viewPos(0, 0),
      _m_bViewUnderground(false),
      _m_mode(_eModeStartup),
      _m_objectSlot(eSlotDirt),
      _m_brush(_eBrush2x2),
      _m_terrainType(eTerrainDirt),
      _m_riverType(eRiverClear),
      _m_roadType(eRoadDirt),
      _m_eraseBrush(_eBrush2x2),
      _m_obstacleBrush(_eObstacleBrushBorderedArea2x2),
      _m_currentPlayer(ePlayerNone),
      _m_pFloatingObj(NULL),
      _m_floatingObjX(0),
      _m_floatingObjY(0),
      _m_lastFindType(TFindDlg::s_kNoFindType)
{
    show();
    _m_pMapFrameWnd = static_cast<TMapFrameWnd*>(&adopt(std::make_unique<TMapFrameWnd>(
        static_cast<TMapEditingWnd::TController*>(this), 28, _getPMap(), _m_pObstacleMask.get(), false, _s_zoom, _s_bViewGrid, _s_bViewPassability)));
    _m_pMiniMapWnd = static_cast<TMiniMapWnd*>(
        &adopt(std::make_unique<TMiniMapWnd>(
            static_cast<TMapViewingWnd::TController*>(this), _getPMap(), _m_pObstacleMask.get(), false)));
    _m_toolkitWnd.create(*this);
    _addToolCommands();
    onCommand(ID_TOOLS_MAP_SPECIFICATIONS, &TMapView::OnToolsMapSpecifications);
    onCommand(ID_TOOLS_VALIDATE_MAP, &TMapView::OnToolsValidateMap);
    onCommand(ID_TOOLS_OBSTACLES_PLACE, &TMapView::OnToolsObstaclesPlace);
    onState(ID_TOOLS_OBSTACLES_PLACE, &TMapView::OnUpdateToolsObstaclesPlace);
    onCommand(ID_VIEW_UNDERGROUND, &TMapView::OnViewUnderground);
    onState(ID_VIEW_UNDERGROUND, &TMapView::OnUpdateViewUnderground);
    onCommand(ID_EDIT_UNDO, &TMapView::OnEditUndo);
    onState(ID_EDIT_UNDO, &TMapView::OnUpdateEditUndo);
    onCommand(ID_EDIT_REDO, &TMapView::OnEditRedo);
    onState(ID_EDIT_REDO, &TMapView::OnUpdateEditRedo);
    onCommand(ID_EDIT_FIND, &TMapView::OnEditFind);
    onState(ID_EDIT_FIND, &TMapView::OnUpdateEditFind);
    onCommand(ID_EDIT_FIND_NEXT, &TMapView::OnEditFindNext);
    onState(ID_EDIT_FIND_NEXT, &TMapView::OnUpdateEditFindNext);
    onCommand(ID_EDIT_FIND_PREV, &TMapView::OnEditFindPrev);
    onState(ID_EDIT_FIND_PREV, &TMapView::OnUpdateEditFindNext);
    allMapViews.insert(this);
    OnInitialUpdate();
    _setMode(_eModeTerrain);
    _m_pDocument->setView(this);
}

TMapView::~TMapView()
{
    _m_pDocument->setView(NULL);
    allMapViews.erase(this);
}

// Advance every open view's animations by some frames.
void TMapView::animate(u32 frameNum)
{
    for (TMapView* pView : allMapViews)
        pView->_m_pMapFrameWnd->animate(frameNum);
}

void TMapView::resetAnimation()
{
    for (TMapView* pView : allMapViews)
        pView->_m_pMapFrameWnd->resetAnimation();
}

void TMapView::setZoom(TZoom zoom)
{
    for (TMapView* pView : allMapViews)
        pView->_m_pMapFrameWnd->setZoom(zoom);
    _s_zoom = zoom;
}

void TMapView::setViewGrid(bool bViewGrid)
{
    for (TMapView* pView : allMapViews)
        pView->_m_pMapFrameWnd->showGrid(bViewGrid);
    _s_bViewGrid = bViewGrid;
}

void TMapView::setViewPassability(bool bViewPassability)
{
    for (TMapView* pView : allMapViews)
        pView->_m_pMapFrameWnd->showPassability(bViewPassability);
    _s_bViewPassability = bViewPassability;
}

bool TMapView::OnIdle(u32 time)
{
    if (_getPMap() == NULL)
        return false;
    _m_toolkitWnd.updatePalette();
    return _m_pMapFrameWnd->getEditWnd().OnTimer(time);
}

// Conflux heroes and towns need Armageddon's Blade installed.
static bool isUnavailableConfluxObject(const TObjectType& objType)
{
    if (g_gameContextFeatures[g_installedGameContext].test(GAME_VERSION_AB))
        return false;
    if (objType.getType() == HERO)
        return THero::s_akClassTraits[objType.getExtra()].m_townType == eTownConflux;
    return objType.getType() == TOWN && objType.getExtra() == eTownConflux;
}

// Whether the object palette may offer a type to the current player.
bool TMapView::onToolkitCanCreateObject(TToolkitWnd*, const TObjectType& objType)
{
    return !isUnavailableConfluxObject(objType) && _getPMap()->canCreate(objType, _m_currentPlayer);
}

// Create an object of the type picked in the palette, owned by the current
// player, and float it under the pointer. When the map refuses to create
// one, say why: the map's limit for the type, no hero left in
// the class, no player chosen for a hero, a player who already has eight
// heroes, a Grail already placed, or a type the map's version does not
// have.
void TMapView::onToolkitGrabObject(TToolkitWnd*, const TObjectType& objType)
{
    if (isUnavailableConfluxObject(objType)) {
        showMessage(kObjectNeedsABInstalledStr);
        return;
    }
    try {
        _m_pNewFloatingObj = _getPMap()->createObject(objType, _m_currentPlayer);
    } catch (const TCreateObjFailureTooManyInstancesOfTypeOnMap& e) {
        showMessage(TFormattedStdString(kMaxObjectsOfTypeFmtStr, e.getCap(), akAdvObjectTypeTraits[e.getType()].m_name));
        return;
    } catch (const TCreateObjFailureNoAvailableHeroesInClass&) {
        showMessage(kNoMoreClassHeroesStr);
        return;
    } catch (const TCreateObjFailureNoOwnerForHero&) {
        showMessage(kSelectPlayerBeforePlacingHeroStr);
        return;
    } catch (const TCreateObjFailureTooManyHeroesForPlayer&) {
        showMessage(TFormattedStdString(kMaxHeroesPerPlayerFmtStr, kMaxHeroesPerPlayer));
        return;
    } catch (const TCreateObjFailureHolyGrailAlreadyPlaced&) {
        showMessage(kGrailAlreadyPlacedStr);
        return;
    } catch (const TCreateObjFailureNotSupportedByReleaseVersion& e) {
        showMessage(e.getRequiredVersion() == GAME_VERSION_AB ? kObjectNeedsABOrSoDStr : kObjectNeedsSoDStr);
        return;
    }
    _m_pFloatingObj = dynamic_cast<const TGUIGameObject*>(_m_pNewFloatingObj.get());
    _m_pMapFrameWnd->grabObject(*_m_pFloatingObj);
}

// The map frame or the mini map moved the visible part of the map: keep
// its top-left tile and move it in both windows.
void TMapView::onMoveMapViewRect(TMapViewingWnd*, const TCell& pos)
{
    _m_viewPos = pos;
    _m_pMapFrameWnd->moveViewRect(pos);
    _m_pMiniMapWnd->moveViewRect(pos);
}

// The map frame's visible part changed size: show the new size on the
// mini map.
void TMapView::onSizeMapViewRect(TMapViewingWnd*, const TCellSize& size)
{
    _m_pMiniMapWnd->sizeViewRect(size);
}

// The view ignores the pointer's moves over the map.
void TMapView::onEditCursorTilePosChanged(TMapEditingWnd*, const TCell&)
{
}

// Show the selected object's name in the status bar, or clear it.
void TMapView::onEditObjectSelected(TMapEditingWnd*, u32 objID)
{
    const TGameMap* pMap = _getPMap();
    _m_pStatusUI->setObjectName(objID != TGameMap::TLayer::s_kInvalidObjID
                                    ? pMap->getLayer(_m_bViewUnderground).getObject(objID).getTypeName()
                                    : std::string());
}

// Open an object's properties on a copy of the map. When the dialog
// changed something, back the map up for undo, commit the copy and tell
// the document which object changed.
void TMapView::onEditEditObject(TMapEditingWnd*, u32 objID)
{
    TGameMap map(*_getPMap());
    TGUIGameObject* pObject = dynamic_cast<TGUIGameObject*>(map.getPLayer(_m_bViewUnderground)->getPObject(objID));
    if (pObject->edit(this, &map, _m_bViewUnderground, objID)) {
        _m_pDocument->backupMap();
        *_getPMap() = map;
        _m_pDocument->onObjectPropertiesChanged(_m_bViewUnderground, objID);
    }
}

// Delete an object, after a backup for undo.
void TMapView::onEditDeleteObject(TMapEditingWnd*, u32 objID)
{
    _m_pDocument->backupMap();
    _m_pDocument->removeObject(_m_bViewUnderground, objID);
}

// Pick up a placed object to move it: back the map up, remember where it
// stood so that a failed drop can put it back, and float it.
void TMapView::onEditGrabObject(TMapEditingWnd*, u32 objID)
{
    _m_pDocument->backupMap();
    const TGameMap::TLayer* pLayer = _getPMap()->getPLayer(_m_bViewUnderground);
    _m_pFloatingObj = dynamic_cast<const TGUIGameObject*>(pLayer->getPObject(objID));
    const TTilePoint loc = pLayer->getObjectLoc(objID);
    _m_floatingObjX = loc.x();
    _m_floatingObjY = loc.y();
    _m_pDocument->floatObject(_m_bViewUnderground, objID);
    _m_pMapFrameWnd->grabObject(*_m_pFloatingObj);
}

// Float a copy of a placed object; the view owns the copy until it is
// dropped.
void TMapView::onEditCopyObject(TMapEditingWnd*, u32 objID)
{
    const TGameMap* pMap = _getPMap();
    _m_pNewFloatingObj = pMap->getLayer(_m_bViewUnderground).getObject(objID).clone();
    _m_pFloatingObj = dynamic_cast<const TGUIGameObject*>(_m_pNewFloatingObj.get());
    _m_pMapFrameWnd->grabObject(*_m_pFloatingObj);
}

// Drop the floating object with its location, the bottom-right cell, at
// (x, y). A moved object that does not fit there goes back where it
// stood; dropped off the map, or when it cannot go back, it is deleted. A
// new object is placed after a backup for undo and is thrown away when it
// does not fit. A Grail within nine cells of the edge says so.
void TMapView::onEditPlaceObject(TMapEditingWnd*, const TGUIGameObject&, u32 x, u32 y)
{
    const TFormattedStdString grailTooCloseToEdge(kGrailPlacedTooCloseToEdgeFmtStr, TGameMap::s_kGrailMargin);
    _m_pFloatingObj = NULL;
    if (_m_pNewFloatingObj.get() == NULL) {
        try {
            _m_pDocument->unfloatObject(_m_bViewUnderground, x, y);
        } catch (const TPlaceObjFailurePlacementNotOnMap&) {
            _getPMap()->removeFloatingObject(_m_bViewUnderground);
        } catch (const TPlaceObjectFailure& e) {
            if (dynamic_cast<const TPlaceObjFailureHolyGrailTooCloseToEdge*>(&e) != NULL)
                showMessage(grailTooCloseToEdge);
            try {
                _m_pDocument->unfloatObject(_m_bViewUnderground, _m_floatingObjX, _m_floatingObjY);
            } catch (const TPlaceObjectFailure&) {
                _getPMap()->removeFloatingObject(_m_bViewUnderground);
            }
        }
        _updateWindows();
    } else {
        _m_pDocument->backupMap();
        try {
            _placeObjectWithExceptionHandlingImpl(_m_pNewFloatingObj, x, y);
        } catch (const TPlaceObjFailureHolyGrailTooCloseToEdge&) {
            showMessage(grailTooCloseToEdge);
        } catch (const TPlaceObjFailureInvalidPlacement&) {
        }
    }
}

// Throw the floating object away: a moved object leaves the map, a new
// one is deleted.
void TMapView::onEditDiscardObject(TMapEditingWnd*, const TGUIGameObject&)
{
    if (_m_pNewFloatingObj.get() == NULL)
        _getPMap()->removeFloatingObject(_m_bViewUnderground);
    else
        _m_pNewFloatingObj = std::auto_ptr<TGameObject>();
    _m_pFloatingObj = NULL;
}

// Paste a copy of an object into the visible part of the map (rect, in
// tiles). The first try puts the copy's top-left cell on the view's
// top-left tile; the later ones walk the diagonals from there until the
// copy fits. The search moves the object's location, its bottom-right
// cell, so that the copy's top-left cell covers the view but for the
// view's last column and row.
//
//     the copy's top-left cell, by try:
//
//       1  2  4  7  .
//       3  5  8  .
//       6  9  .
//       .  .
//
// The first try reports any failure but a bad place in a message box and
// stops; the later ones only skip bad places. When no place fits,
// say so. The map is backed up for undo first in every case.
void TMapView::onEditPasteObject(TMapEditingWnd*, const TGameObject& obj, const TCellExtent& rect)
{
    _m_pDocument->backupMap();
    const u32 minX = rect.left() + obj.getWidth() - 1;
    const u32 minY = rect.top() + obj.getHeight() - 1;
    const u32 maxX = minX + rect.width() - 1;
    const u32 maxY = minY + rect.height() - 1;
    u32 x = minX;
    u32 y = minY;
    try {
        _placeObjectWithExceptionHandlingImpl(obj.clone(), x, y);
        return;
    } catch (const TPlaceObjFailureInvalidPlacement&) {
    }
    for (;;) {
        if (y + 1 < maxY && x > minX) {
            ++y;
            --x;
        } else {
            x = x + y - minY + 1;
            if (x < maxX)
                y = minY;
            else {
                y = minY + x - (maxX - 1);
                if (y >= maxY)
                    break;
                x = maxX - 1;
            }
        }
        try {
            _placeObjectImpl(obj.clone(), x, y);
            return;
        } catch (const TPlaceObjFailureInvalidPlacement&) {
        }
    }
    showMessage(kNowhereToPasteStr);
}

// A brush stroke starts on the brush's footprint (rect, in tiles): open the
// current tool's document operation and apply it there. Rivers and roads
// use the footprint's top-left tile (their brush is 1 x 1) and erase when
// no type is chosen. The obstacle tool backs its mask up once per stroke
// and paints the mask itself.
void TMapView::onEditBrushBeginDrag(TMapEditingWnd* pWnd, const TCellExtent& rect)
{
    switch (_m_mode) {
    case _eModeTerrain:
        _m_pDocument->startTerrainPlacementOp(_m_bViewUnderground, _m_terrainType);
        onEditBrushDrag(pWnd, rect);
        break;
    case _eModeRiver:
        if (_m_riverType != eRiverNone)
            _m_pDocument->startRiverPlacementOp(_m_bViewUnderground, _m_riverType, rect.left(), rect.top());
        else {
            _m_pDocument->startRiverEraseOp(_m_bViewUnderground);
            onEditBrushDrag(pWnd, rect);
        }
        break;
    case _eModeRoad:
        if (_m_roadType != eRoadNone)
            _m_pDocument->startRoadPlacementOp(_m_bViewUnderground, _m_roadType, rect.left(), rect.top());
        else {
            _m_pDocument->startRoadEraseOp(_m_bViewUnderground);
            onEditBrushDrag(pWnd, rect);
        }
        break;
    case _eModeErase:
        _m_pDocument->startEraseOp(_m_bViewUnderground);
        onEditBrushDrag(pWnd, rect);
        break;
    case _eModeObstacles:
        _backupObstacleMask();
        onEditBrushDrag(pWnd, rect);
        break;
    case _eModeStartup:
    case _eModeObjects:
        break;
    }
}

// The stroke ends: close the document operation. The obstacle tool has
// nothing to close.
void TMapView::onEditBrushEndDrag(TMapEditingWnd*)
{
    switch (_m_mode) {
    case _eModeTerrain:
        _m_pDocument->endTerrainPlacementOp();
        break;
    case _eModeRiver:
        if (_m_riverType != eRiverNone)
            _m_pDocument->endRiverPlacementOp();
        else
            _m_pDocument->endRiverEraseOp();
        break;
    case _eModeRoad:
        if (_m_roadType != eRoadNone)
            _m_pDocument->endRoadPlacementOp();
        else
            _m_pDocument->endRoadEraseOp();
        break;
    case _eModeErase:
        _m_pDocument->endEraseOp();
        break;
    case _eModeStartup:
    case _eModeObjects:
    case _eModeObstacles:
        break;
    }
}

// Each further footprint of the stroke.
void TMapView::onEditBrushDrag(TMapEditingWnd*, const TCellExtent& rect)
{
    switch (_m_mode) {
    case _eModeTerrain:
        _m_pDocument->terrainFill(rect.left(), rect.top(), rect.width(), rect.height());
        break;
    case _eModeRiver:
        if (_m_riverType != eRiverNone)
            _m_pDocument->placeRiver(rect.left(), rect.top());
        else
            _m_pDocument->eraseRiver(rect.left(), rect.top());
        break;
    case _eModeRoad:
        if (_m_roadType != eRoadNone)
            _m_pDocument->placeRoad(rect.left(), rect.top());
        else
            _m_pDocument->eraseRoad(rect.left(), rect.top());
        break;
    case _eModeErase:
        _m_pDocument->erase(rect.left(), rect.top(), rect.width(), rect.height());
        break;
    case _eModeObstacles:
        _paintObstacles(rect);
        break;
    case _eModeStartup:
    case _eModeObjects:
        break;
    }
}

// The fill tool acts only when its rectangle is released.
void TMapView::onEditFillRectAnchor(TMapEditingWnd*, const TCellExtent&)
{
}

void TMapView::onEditFillRectDrag(TMapEditingWnd*, const TCellExtent&)
{
}

// The fill rectangle is released: one whole stroke over it. Rivers and roads
// have no fill.
void TMapView::onEditFillRectEndDrag(TMapEditingWnd* pWnd, const TCellExtent& rect)
{
    onEditBrushBeginDrag(pWnd, rect);
    onEditBrushEndDrag(pWnd);
}

// Place an object on the visible layer and select it.
void TMapView::_placeObjectImpl(std::auto_ptr<TGameObject> pObj, u32 x, u32 y)
{
    TMapLayerObjectID objID = _m_pDocument->placeObject(_m_bViewUnderground, pObj, TTilePoint(x, y));
    _m_pMapFrameWnd->selectObject(objID);
}

// Place an object and explain, in a message box, the failures that do
// not depend on the place: the map's limit for the type, no hero left in
// the class, a player who already has eight heroes, a Grail already
// placed, or a type the map's version does not have. Bad places are left
// to the caller.
void TMapView::_placeObjectWithExceptionHandlingImpl(std::auto_ptr<TGameObject> pObj, u32 x,
                                                     u32 y)
{
    try {
        _placeObjectImpl(pObj, x, y);
    } catch (const TPlaceObjFailureTooManyInstancesOfTypeOnMap& e) {
        showMessage(TFormattedStdString(kMaxObjectsOfTypeFmtStr, e.getCap(), akAdvObjectTypeTraits[e.getType()].m_name));
    } catch (const TPlaceObjFailureNoAvailableHeroesInClass&) {
        showMessage(kNoMoreClassHeroesStr);
    } catch (const TPlaceObjFailureTooManyHeroesForPlayer&) {
        showMessage(TFormattedStdString(kMaxHeroesPerPlayerFmtStr, kMaxHeroesPerPlayer));
    } catch (const TPlaceObjFailureHolyGrailAlreadyPlaced&) {
        showMessage(kGrailAlreadyPlacedStr);
    } catch (const TPlaceObjFailureNotSupportedByReleaseVersion&) {
        showMessage(kObjectNeedsABOrSoDStr);
    }
}

// Lay out the view's area: the map frame on the left, the mini map
// (which keeps its own size) at the top right and the toolkit window
// under it, with one-pixel gaps between them.
//
//     0                     width - pane        width
//     +-------------------+ +---------------------+  0
//     |                   | | mini map            |
//     |                   | |                     |
//     |  map frame        | +---------------------+  mini map height
//     |                   | +---------------------+  + 1
//     |                   | | toolkit window      |
//     |                   | |                     |
//     +-------------------+ +---------------------+  height
//
//     pane = the width of the object palette, the widest
void TMapView::onSize()
{
    const i32 width = rect().width;
    const i32 height = rect().height;
    const i32 pane = TObjectPaletteWnd::getWidth();
    const dialogs::Rect miniMap = _m_pMiniMapWnd->rect();
    _m_pMiniMapWnd->setRect({ width - pane, 0, miniMap.width, miniMap.height });
    _m_pMapFrameWnd->setRect({ 0, 0, width - pane - 1, height });
    _m_pMapFrameWnd->onSize();
    _m_toolkitWnd.setRect({ width - pane, miniMap.height + 1, pane, height - miniMap.height - 1 });
    _m_toolkitWnd.onSize();
}

// Give the obstacle mask as many levels as the map has, and leave the
// underground if the map lost it. The original did not do the first after an
// undo or a redo: with the underground back in the map, the mask's was read
// from memory that was freed.
void TMapView::_followMapLevels()
{
    const bool bTwoLayer = _getPMap()->isTwoLayer();
    if (bTwoLayer && !_m_pObstacleMask->isTwoLayer())
        _m_pObstacleMask->addSecondLayer();
    if (!bTwoLayer && _m_pObstacleMask->isTwoLayer())
        _m_pObstacleMask->removeSecondLayer();
    if (_m_bViewUnderground && !bTwoLayer)
        _setViewUnderground(false);
}

// Show the surface or the underground. Both windows keep the visible part
// where it was.
void TMapView::_setViewUnderground(bool bViewUnderground)
{
    const TCell viewPos = _m_viewPos;
    _m_bViewUnderground = bViewUnderground;
    _m_pMapFrameWnd->setMapLayer(_getPMap(), _m_pObstacleMask.get(), bViewUnderground);
    _m_pMiniMapWnd->setMapLayer(_getPMap(), _m_pObstacleMask.get(), bViewUnderground);
    onMoveMapViewRect(_m_pMapFrameWnd, viewPos);
    _m_pMapFrameWnd->getEditWnd().OnSize();
}

// Both windows show the map anew.
void TMapView::_updateWindows()
{
    _m_pMapFrameWnd->update();
    _m_pMiniMapWnd->update();
}

// Switch tools. Leaving the object tool hides the object name in the status
// bar; leaving the obstacle tool throws its mask and undo history away. The
// new tool shows its toolkit and sets the edit window's brush: rivers and roads
// draw 1 x 1, the object tool selects.
void TMapView::_setMode(_TMode newMode)
{
    if (newMode == _m_mode)
        return;
    if (_m_mode == _eModeObjects)
        _m_pStatusUI->hideObjectName();
    if (_m_mode == _eModeObstacles) {
        _m_obstacleMaskHistory.clear();
        _m_obstacleMaskHistoryPos = 0;
        _m_obstacleMaskHistories.clear();
        _m_pObstacleMask->clear();
        _updateWindows();
    }
    _m_mode = newMode;
    if (_m_mode == _eModeObjects)
        _m_pStatusUI->showObjectName();
    _realizeTool();
}

void TMapView::_realizeTool()
{
    switch (_m_mode) {
    case _eModeTerrain:
        _m_toolkitWnd.showTerrainToolkit();
        _realizeBrush(_m_brush);
        break;
    case _eModeRiver:
        _m_toolkitWnd.showRiverToolkit();
        _realizeBrush(_eBrush1x1);
        break;
    case _eModeRoad:
        _m_toolkitWnd.showRoadToolkit();
        _realizeBrush(_eBrush1x1);
        break;
    case _eModeErase:
        _m_toolkitWnd.showEraseToolkit();
        _realizeBrush(_m_eraseBrush);
        break;
    case _eModeObjects:
        _m_toolkitWnd.showObjectPalette(_m_objectSlot);
        _m_pMapFrameWnd->selectionMode();
        break;
    case _eModeObstacles:
        _m_toolkitWnd.showObstacleToolkit();
        // Each kind of obstacle brush has the four shapes.
        _realizeBrush(static_cast<_TBrush>(_m_obstacleBrush % 4));
        break;
    case _eModeStartup:
        break;
    }
}

void TMapView::_setCurrentPlayer(TPlayer player)
{
    _m_currentPlayer = player;
    _m_toolkitWnd.setPlayer(_m_currentPlayer);
    _m_pStatusUI->setCurPlayer(_m_currentPlayer);
}

// Give the edit window the brush's square footprint, or the fill
// rectangle.
void TMapView::_realizeBrush(_TBrush brush)
{
    switch (brush) {
    case _eBrush1x1:
        _m_pMapFrameWnd->brushMode(TCellSize(1, 1));
        break;
    case _eBrush2x2:
        _m_pMapFrameWnd->brushMode(TCellSize(2, 2));
        break;
    case _eBrush4x4:
        _m_pMapFrameWnd->brushMode(TCellSize(4, 4));
        break;
    case _eBrushFill:
        _m_pMapFrameWnd->fillMode();
        break;
    }
}

// Save the mask before a stroke: the redo entries from the history
// position on are dropped and the mask becomes the newest undo entry.
//
//     before:  [m0] [m1] [m2] [r0] [r1]    pos = 3
//     after:   [m0] [m1] [m2] [mask]       pos = 4
void TMapView::_backupObstacleMask()
{
    _m_obstacleMaskHistory.erase(_m_obstacleMaskHistory.begin() + _m_obstacleMaskHistoryPos,
                                 _m_obstacleMaskHistory.end());
    _m_obstacleMaskHistory.push_back(*_m_pObstacleMask);
    ++_m_obstacleMaskHistoryPos;
}

// One footprint of the obstacle tool on the visible layer, by the brush's kind
// (GameMapMask.cpp).
void TMapView::_paintObstacles(const TCellExtent& rect)
{
    const TTileExtent extent = toTileExtent(rect);
    if (_m_obstacleBrush <= _eObstacleBrushAreaFill)
        _m_pObstacleMask->paintObstacleArea(extent, _m_bViewUnderground);
    else if (_m_obstacleBrush <= _eObstacleBrushBorderedAreaFill)
        _m_pObstacleMask->paintBorderedObstacleArea(extent, _m_bViewUnderground);
    else if (_m_obstacleBrush <= _eObstacleBrushEraseFill)
        _m_pObstacleMask->eraseObstacleArea(extent, _m_bViewUnderground);
    else
        _m_pObstacleMask->eraseBorderedObstacleArea(extent, _m_bViewUnderground);
    _updateWindows();
}

// A new or opened map: show the current player and the map's size in the
// status bar, start an empty obstacle mask and take the document's
// revision. The view starts on the surface at the map's top-left corner.
void TMapView::OnInitialUpdate()
{
    const TGameMap* pMap = _getPMap();
    _m_pStatusUI->setCurPlayer(_m_currentPlayer);
    _m_pStatusUI->setMapSize(pMap->getWidth(), pMap->getHeight(), pMap->isTwoLayer());
    _m_pObstacleMask.reset(new TGameMapMask(pMap->getWidth(), pMap->getHeight(), pMap->isTwoLayer()));
    _m_revision = _m_pDocument->getRevision();
    _m_viewPos = TCell(0, 0);
    _setViewUnderground(false);
}

// Put the current mask between the masks to undo and the masks to redo and
// file them all under the revision that the view leaves.
void TMapView::_fileObstacleMaskHistory()
{
    _m_obstacleMaskHistory.insert(_m_obstacleMaskHistory.begin() + _m_obstacleMaskHistoryPos, *_m_pObstacleMask);
    _m_obstacleMaskHistories.insert(_TObstacleMaskHistoryMap::value_type(_m_revision, _m_obstacleMaskHistory));
    _m_obstacleMaskHistory.clear();
    _m_obstacleMaskHistoryPos = 0;
}

// Follow the document's notifications:
//
//   update         show the map anew (no notification: anything may have
//                  changed)
//   undo, redo     change revision, see below; then leave the underground
//                  if the map lost it, and drop the selection
//   backup         change revision; the new one starts with no mask history
//   discard backup meant to forget a dropped revision's mask history
//   object removed the map frame forgets the object on the visible layer
//   clear          empty both windows and drop the mask and its histories
//
// In the obstacle tool, a revision change files the mask history under
// the revision it leaves and takes up the one of the revision it enters.
// A history holds the masks to undo, oldest first, then the masks to redo;
// the current mask sits between them:
//
//     [m0] [m1] [m2]  mask  [m3] [m4]
//                    ^ pos
//
// Leaving the revision files [m0 m1 m2 mask m3 m4] under it. Coming back
// by an undo restores m4, the newest, with all the others to undo; coming
// back by a redo restores m0, the oldest, with all the others to redo. A
// revision with no history gets an empty mask. Outside the obstacle tool
// only the revision is kept.
//
// Retail bug: a discarded backup looks up the view's own revision, not the
// dropped one the notification names, and the view's revision never has a
// history filed under it. With the obstacle tool open, every backup the
// document drops (past 32 undo steps, or redo steps cut off by a new edit)
// leaves its mask history in memory until the tool is left or the map is
// closed.
void TMapView::OnUpdate(const TMapDoc::TNotification* pNotification)
{
    typedef TMapDoc::TNotification TNotification;
    if (pNotification == NULL) {
        _updateWindows();
        return;
    }
    switch (pNotification->m_type) {
    case TNotification::eUpdate:
        if (pNotification->m_pUpdateParams->m_bSecondLayer == _m_bViewUnderground)
            _updateWindows();
        break;
    case TNotification::eUndo:
    case TNotification::eRedo:
        if (_m_mode == _eModeObstacles) {
            _fileObstacleMaskHistory();
            const _TObstacleMaskHistoryMap::iterator it = _m_obstacleMaskHistories.find(pNotification->m_revision);
            if (it != _m_obstacleMaskHistories.end()) {
                _m_obstacleMaskHistory = it->second;
                _m_obstacleMaskHistories.erase(it);
                if (pNotification->m_type == TNotification::eUndo) {
                    *_m_pObstacleMask = _m_obstacleMaskHistory.back();
                    _m_obstacleMaskHistory.pop_back();
                    _m_obstacleMaskHistoryPos = _m_obstacleMaskHistory.size();
                } else {
                    *_m_pObstacleMask = _m_obstacleMaskHistory.front();
                    _m_obstacleMaskHistory.erase(_m_obstacleMaskHistory.begin());
                }
            } else
                _m_pObstacleMask->clear();
        }
        _m_revision = pNotification->m_revision;
        _followMapLevels();
        _m_pMapFrameWnd->onUndo();
        _m_pMiniMapWnd->update();
        break;
    case TNotification::eBackup:
        if (_m_mode == _eModeObstacles)
            _fileObstacleMaskHistory();
        _m_revision = pNotification->m_revision;
        break;
    case TNotification::eDiscardBackup:
        if (_m_mode == _eModeObstacles)
            _m_obstacleMaskHistories.erase(_m_revision);
        break;
    case TNotification::eObjectRemoved:
        if (pNotification->m_pObjectRemovedParams->m_bSecondLayer == _m_bViewUnderground) {
            _m_pMapFrameWnd->onObjectRemoved(pNotification->m_pObjectRemovedParams->m_objID);
            _m_pMiniMapWnd->update();
        }
        break;
    case TNotification::eClear:
        _m_pMapFrameWnd->clearMap();
        _m_pMiniMapWnd->clearMap();
        _m_pObstacleMask.reset();
        _m_obstacleMaskHistory.clear();
        _m_obstacleMaskHistoryPos = 0;
        _m_obstacleMaskHistories.clear();
        break;
    }
}

void TMapView::_onTool(i32 command, _TMode mode)
{
    onChoice(command, [this, mode] { _setMode(mode); }, [this, mode] { return _m_mode == mode; });
}

template <class T>
void TMapView::_onToolChoice(i32 command, _TMode mode, T TMapView::*pChosen, T choice)
{
    onChoice(command,
             [this, mode, pChosen, choice] {
                 this->*pChosen = choice;
                 _setMode(mode);
                 _realizeTool();
             },
             [this, mode, pChosen, choice] { return _m_mode == mode && this->*pChosen == choice; });
}

TMapView::_TBrush* TMapView::_getActiveBrush()
{
    return _m_mode == _eModeTerrain ? &_m_brush : _m_mode == _eModeErase ? &_m_eraseBrush : NULL;
}

// The brush sizes of the terrain and the erase toolkit do nothing in the other
// tools.
void TMapView::_onBrush(i32 command, _TBrush brush)
{
    onChoice(command,
             [this, brush] {
                 if (_TBrush* pBrush = _getActiveBrush()) {
                     *pBrush = brush;
                     _realizeTool();
                 }
             },
             [this, brush] {
                 const _TBrush* pBrush = _getActiveBrush();
                 return pBrush != NULL && *pBrush == brush;
             });
}

// The tool commands. Each selects its tool; a command for a tool's brush,
// terrain, river or road type, or object palette selects the tool too. Erasing
// rivers and roads is the river or road tool with no type. The Players menu
// chooses the owner of new objects.
void TMapView::_addToolCommands()
{
    _onTool(ID_TOOLS_TERRAIN, _eModeTerrain);
    _onTool(ID_TOOLS_RIVERS, _eModeRiver);
    _onTool(ID_TOOLS_ROADS, _eModeRoad);
    _onTool(ID_TOOLS_ERASE, _eModeErase);
    _onTool(ID_TOOLS_OBSTACLES, _eModeObstacles);

    const struct {
        _TBrush m_brush;
        i32 m_anyCommand;
        i32 m_terrainCommand;
        i32 m_eraseCommand;
    } aBrushes[] = {
        { _eBrush1x1, ID_TOOLS_BRUSH_1X1, ID_TOOLS_TERRAIN_1X1, ID_TOOLS_ERASE_1X1 },
        { _eBrush2x2, ID_TOOLS_BRUSH_2X2, ID_TOOLS_TERRAIN_2X2, ID_TOOLS_ERASE_2X2 },
        { _eBrush4x4, ID_TOOLS_BRUSH_4X4, ID_TOOLS_TERRAIN_4X4, ID_TOOLS_ERASE_4X4 },
        { _eBrushFill, ID_TOOLS_BRUSH_FILL, ID_TOOLS_TERRAIN_FILL, ID_TOOLS_ERASE_FILL },
    };
    for (const auto& row : aBrushes) {
        _onBrush(row.m_anyCommand, row.m_brush);
        _onToolChoice(row.m_terrainCommand, _eModeTerrain, &TMapView::_m_brush, row.m_brush);
        _onToolChoice(row.m_eraseCommand, _eModeErase, &TMapView::_m_eraseBrush, row.m_brush);
    }

    const std::pair<i32, TTerrainType> aTerrains[] = {
        { ID_TOOLS_TERRAIN_DIRT, eTerrainDirt },   { ID_TOOLS_TERRAIN_SAND, eTerrainSand },
        { ID_TOOLS_TERRAIN_GRASS, eTerrainGrass }, { ID_TOOLS_TERRAIN_SNOW, eTerrainSnow },
        { ID_TOOLS_TERRAIN_SWAMP, eTerrainSwamp }, { ID_TOOLS_TERRAIN_ROUGH, eTerrainRough },
        { ID_TOOLS_TERRAIN_SUBTERRANEAN, eTerrainSubterranean },
        { ID_TOOLS_TERRAIN_LAVA, eTerrainLava },   { ID_TOOLS_TERRAIN_WATER, eTerrainWater },
        { ID_TOOLS_TERRAIN_ROCK, eTerrainRock },
    };
    for (const auto& [command, type] : aTerrains)
        _onToolChoice(command, _eModeTerrain, &TMapView::_m_terrainType, type);

    const std::pair<i32, TRiverType> aRivers[] = {
        { ID_TOOLS_RIVERS_CLEAR, eRiverClear }, { ID_TOOLS_RIVERS_ICY, eRiverIcy },
        { ID_TOOLS_RIVERS_MUDDY, eRiverMuddy }, { ID_TOOLS_RIVERS_LAVA, eRiverLava },
        { ID_TOOLS_RIVERS_ERASE, eRiverNone },
    };
    for (const auto& [command, type] : aRivers)
        _onToolChoice(command, _eModeRiver, &TMapView::_m_riverType, type);

    const std::pair<i32, TRoadType> aRoads[] = {
        { ID_TOOLS_ROADS_DIRT, eRoadDirt },
        { ID_TOOLS_ROADS_GRAVEL, eRoadGravel },
        { ID_TOOLS_ROADS_COBBLESTONE, eRoadCobblestone },
        { ID_TOOLS_ROADS_ERASE, eRoadNone },
    };
    for (const auto& [command, type] : aRoads)
        _onToolChoice(command, _eModeRoad, &TMapView::_m_roadType, type);

    const std::pair<i32, TObjectSlot> aSlots[] = {
        { ID_TOOLS_OBJECTS_DIRT, eSlotDirt },   { ID_TOOLS_OBJECTS_SAND, eSlotSand },
        { ID_TOOLS_OBJECTS_GRASS, eSlotGrass }, { ID_TOOLS_OBJECTS_SNOW, eSlotSnow },
        { ID_TOOLS_OBJECTS_SWAMP, eSlotSwamp }, { ID_TOOLS_OBJECTS_ROUGH, eSlotRough },
        { ID_TOOLS_OBJECTS_SUBTERRANEAN, eSlotSubterranean },
        { ID_TOOLS_OBJECTS_LAVA, eSlotLava },   { ID_TOOLS_OBJECTS_WATER, eSlotWater },
        { ID_TOOLS_OBJECTS_ALL_TERRAIN, eSlotAllTerrain },
        { ID_TOOLS_OBJECTS_TOWNS, eSlotTowns }, { ID_TOOLS_OBJECTS_MONSTERS, eSlotMonsters },
        { ID_TOOLS_OBJECTS_HEROES, eSlotHeroes },
        { ID_TOOLS_OBJECTS_ARTIFACTS, eSlotArtifacts },
        { ID_TOOLS_OBJECTS_TREASURES, eSlotTreasures },
    };
    for (const auto& [command, slot] : aSlots)
        _onToolChoice(command, _eModeObjects, &TMapView::_m_objectSlot, slot);

    // In the order of the brushes.
    const i32 aObstacleBrushes[] = {
        ID_TOOLS_OBSTACLES_AREA_1X1,           ID_TOOLS_OBSTACLES_AREA_2X2,
        ID_TOOLS_OBSTACLES_AREA_4X4,           ID_TOOLS_OBSTACLES_AREA_FILL,
        ID_TOOLS_OBSTACLES_BORDERED_AREA_1X1,  ID_TOOLS_OBSTACLES_BORDERED_AREA_2X2,
        ID_TOOLS_OBSTACLES_BORDERED_AREA_4X4,  ID_TOOLS_OBSTACLES_BORDERED_AREA_FILL,
        ID_TOOLS_OBSTACLES_ERASE_1X1,          ID_TOOLS_OBSTACLES_ERASE_2X2,
        ID_TOOLS_OBSTACLES_ERASE_4X4,          ID_TOOLS_OBSTACLES_ERASE_FILL,
        ID_TOOLS_OBSTACLES_BORDERED_ERASE_1X1, ID_TOOLS_OBSTACLES_BORDERED_ERASE_2X2,
        ID_TOOLS_OBSTACLES_BORDERED_ERASE_4X4, ID_TOOLS_OBSTACLES_BORDERED_ERASE_FILL,
    };
    i32 brush = _eObstacleBrushArea1x1;
    for (const i32 command : aObstacleBrushes)
        _onToolChoice(command, _eModeObstacles, &TMapView::_m_obstacleBrush, static_cast<_TObstacleBrush>(brush++));

    const i32 aPlayers[kNumPlayers] = { ID_PLAYERS_PLAYER1, ID_PLAYERS_PLAYER2, ID_PLAYERS_PLAYER3,
                                        ID_PLAYERS_PLAYER4, ID_PLAYERS_PLAYER5, ID_PLAYERS_PLAYER6,
                                        ID_PLAYERS_PLAYER7, ID_PLAYERS_PLAYER8 };
    const auto addPlayer = [this](i32 command, TPlayer player) {
        onChoice(command, [this, player] { _setCurrentPlayer(player); },
                 [this, player] { return _m_currentPlayer == player; });
    };
    addPlayer(ID_PLAYERS_NONE, ePlayerNone);
    for (i32 player = 0; player < kNumPlayers; ++player)
        addPlayer(aPlayers[player], TPlayer(player));
}

// Toggle between the surface and the underground, on a two-level map only.
void TMapView::OnViewUnderground()
{
    _setViewUnderground(!_m_bViewUnderground);
}

// There is no map for a moment while a new one is made.
void TMapView::OnUpdateViewUnderground(dialogs::CommandState& state)
{
    state.enabled = _getPMap() != NULL && _getPMap()->isTwoLayer();
    state.checked = state.enabled && _m_bViewUnderground;
}

// In the obstacle tool, undo and redo step through the mask's strokes
// first; past them, and in the other tools, the document undoes or redoes
// its last map change.
void TMapView::OnEditUndo()
{
    if (_m_mode == _eModeObstacles && _m_obstacleMaskHistoryPos > 0) {
        std::swap(*_m_pObstacleMask, _m_obstacleMaskHistory[--_m_obstacleMaskHistoryPos]);
        _updateWindows();
    } else {
        _m_pDocument->undo();
    }
}

void TMapView::OnUpdateEditUndo(dialogs::CommandState& state)
{
    state.enabled = (_m_mode == _eModeObstacles && _m_obstacleMaskHistoryPos > 0) || _m_pDocument->canUndo();
}

void TMapView::OnEditRedo()
{
    if (_m_mode == _eModeObstacles && _m_obstacleMaskHistoryPos < _m_obstacleMaskHistory.size()) {
        std::swap(*_m_pObstacleMask, _m_obstacleMaskHistory[_m_obstacleMaskHistoryPos++]);
        _updateWindows();
    } else {
        _m_pDocument->redo();
    }
}

void TMapView::OnUpdateEditRedo(dialogs::CommandState& state)
{
    state.enabled = (_m_mode == _eModeObstacles && _m_obstacleMaskHistoryPos < _m_obstacleMaskHistory.size())
                    || _m_pDocument->canRedo();
}

// Check the map and list the problems found.
void TMapView::OnToolsValidateMap()
{
    TMapValidationFunc validate(*_getPMap());
    TMapValidationDlg(validate()).run();
}

// Find objects, in the object tool only. The dialog starts with the kind
// of the selected object, or the last search's without a selection; OK
// searches forward or backward for that kind.
void TMapView::OnEditFind()
{
    i32 findType = _m_lastFindType;
    const TMapLayerObjectID objID = _m_pMapFrameWnd->getSelectedObjectID();
    if (objID != TGameMap::TLayer::s_kInvalidObjID) {
        const TGameMap* pMap = _getPMap();
        findType = TFindDlg::findType(pMap->getLayer(_m_bViewUnderground).getObject(objID));
    }
    TFindDlg dlg(findType);
    if (dlg.run() == IDOK) {
        _m_lastFindType = dlg.getFindType();
        _findNext(dlg.getBSearchBackwards());
    }
}

void TMapView::OnUpdateEditFind(dialogs::CommandState& state)
{
    state.enabled = _m_mode == _eModeObjects;
}

void TMapView::OnEditFindNext()
{
    _findNext(false);
}

void TMapView::OnEditFindPrev()
{
    _findNext(true);
}

void TMapView::OnUpdateEditFindNext(dialogs::CommandState& state)
{
    state.enabled = _m_mode == _eModeObjects && _m_lastFindType != TFindDlg::s_kNoFindType;
}

// Select the next object of the last search's kind and scroll to it,
// showing its layer. The search starts after the selection on the visible
// layer, or at the first object of the first layer with objects. Past a
// layer's last object it goes on at the first object of the other layer
// (or the same one, when the other has no objects); back at its start with
// no match, it says so.
//
//     surface:       o o o o ... o --+
//                                    |
//     underground:   o o o ... o <---+   and from its end back to the
//                                         surface's first object
//
// Backwards it goes the other way: before the selection, or from the last
// object of the last layer with objects.
void TMapView::_findNext(bool bBackwards)
{
    const TMapLayerObjectID kNone = TGameMap::TLayer::s_kInvalidObjID;
    const TGameMap* pMap = _getPMap();
    const bool abLayerHasObjects[2] = { pMap->getLayer(0U).getFirstObjectID() != kNone,
                                        pMap->isTwoLayer() && pMap->getLayer(1U).getFirstObjectID() != kNone };
    if (!abLayerHasObjects[0] && !abLayerHasObjects[1]) {
        showMessage(kObjectNotFoundStr);
        return;
    }
    const auto getStart = [&](u32 layer) {
        return bBackwards ? pMap->getLayer(layer).getLastObjectID() : pMap->getLayer(layer).getFirstObjectID();
    };
    const auto getEnd = [&](u32 layer) {
        return bBackwards ? pMap->getLayer(layer).getFirstObjectID() : pMap->getLayer(layer).getLastObjectID();
    };
    u32 startLayer = _m_bViewUnderground ? 1 : 0;
    TMapLayerObjectID startObjID = _m_pMapFrameWnd->getSelectedObjectID();
    if (startObjID == kNone) {
        if (bBackwards)
            startLayer = abLayerHasObjects[0] ? 0 : 1;
        else
            startLayer = abLayerHasObjects[1] ? 1 : 0;
        startObjID = getEnd(startLayer);
    }
    u32 layer = startLayer;
    TMapLayerObjectID objID = startObjID;
    for (;;) {
        objID = bBackwards ? pMap->getLayer(layer).getPrevObjectID(objID) : pMap->getLayer(layer).getNextObjectID(objID);
        if (objID == kNone) {
            do
                layer = !layer;
            while (!abLayerHasObjects[layer]);
            objID = getStart(layer);
        }
        if (TFindDlg::matches(pMap->getLayer(layer).getObject(objID), _m_lastFindType))
            break;
        if (objID == startObjID && layer == startLayer) {
            showMessage(kObjectNotFoundStr);
            return;
        }
    }
    if ((layer != 0) != _m_bViewUnderground)
        _setViewUnderground(!_m_bViewUnderground);
    _m_pMapFrameWnd->selectObject(objID);
    _m_pMapFrameWnd->makeVisible(objID);
}

// Fill the painted area with obstacles, then clear the mask.
void TMapView::OnToolsObstaclesPlace()
{
    _m_pDocument->placeObstacles(*_m_pObstacleMask);
    _m_pObstacleMask->clear();
    _updateWindows();
}

void TMapView::OnUpdateToolsObstaclesPlace(dialogs::CommandState& state)
{
    state.enabled = _m_mode == _eModeObstacles && _m_pObstacleMask != nullptr
                    && (_m_pObstacleMask->hasTiles(false)
                        || (_getPMap()->isTwoLayer() && _m_pObstacleMask->hasTiles(true)));
}
