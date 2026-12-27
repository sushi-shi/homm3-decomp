// The map edit window. The layer is drawn into a 16-bit picture of the
// window's size, whole each time something of it has changed. Over it come the
// selection, brush and fill frames, the floating object and the panner.
//
// Cells and pixels, with tile the zoom's tile size (32, 16 or 8):
//
//     pixel = (cell - view position) * tile
//
//     view position
//     +-----+-----+-----+--      an object's location is its bottom
//     |     |     |     |        right cell; it covers the cells from
//     +-----+-----+-----+--      location - size + 1 to its location
//     |     | ### | ### |
//     +-----+-----+-----+--      it is drawn from that cell's bottom
//     |     | ### | ##@ |        right pixel:
//     +-----+-----+-----+--      (location + 1 - view position) * tile - 1
//                       @ = location
#include "Editor/MapEditWnd.h"
#include "terrain.h"

#include <assert.h>
#include <sstream>

#include "Platform/Clock.h"
#include "Editor/Clamp.h"
#include "Editor/GameMapMask.h"
#include "Editor/GUIGameObject.h"
#include "Editor/MapEditorText.h"
#include "Editor/ProgramPictures.h"
#include "Editor/T16bppPalette.h"
#include "Editor/WindowsMetrics.h"
#include "Editor/resource.h"

using dialogs::MouseButton;

namespace {
const dialogs::Cursor kArrowCursor;
const dialogs::Cursor kNoCursor = { dialogs::Cursor::Shape::NoEntry, {}, {} };

const u16 kBlackPixel = 0;
const u16 kWhitePixel = 0x7fff;
const u16 kBluePixel = 0x001f;
const u16 kRedPixel = 0x7c00;
const u16 kYellowPixel = 0x7fe0;

// The quotient towards the smaller number, so that a pixel left of the window
// is in a cell left of it.
i32 divideDown(i32 value, i32 by)
{
    return value >= 0 ? value / by : -((by - 1 - value) / by);
}

i32 divideUp(i32 value, i32 by)
{
    return (value + by - 1) / by;
}

const TGUIGameObject& getGUIObject(const TGameMap::TLayer& layer, TMapLayerObjectID objID)
{
    return dynamic_cast<const TGUIGameObject&>(layer.getObject(objID));
}

// An object on the clipboard is one line: a heading with the object format's
// version, so that only an editor of the same version pastes the object, and
// the object as the map file has it, two digits a byte.
//
//     Heroes III map object 28: 07AA0104...
std::string getObjectHeading(i32 fileVersion)
{
    return "Heroes III map object " + std::to_string(fileVersion) + ": ";
}

const char kDigits[] = "0123456789ABCDEF";

std::string toDigits(const std::string& bytes)
{
    std::string text;
    for (const char byte : bytes) {
        text += kDigits[static_cast<u8>(byte) >> 4];
        text += kDigits[static_cast<u8>(byte) & 15];
    }
    return text;
}

// Empty for a text that is no such object.
std::string fromDigits(const std::string& text)
{
    const std::string digits(kDigits);
    if (text.size() % 2 != 0 || text.find_first_not_of(digits) != std::string::npos)
        return "";
    std::string bytes;
    for (std::string::size_type i = 0; i < text.size(); i += 2)
        bytes += static_cast<char>(digits.find(text[i]) << 4 | digits.find(text[i + 1]));
    return bytes;
}

std::string getClipboardObject(i32 fileVersion)
{
    const std::string heading = getObjectHeading(fileVersion);
    const std::string text = dialogs::Desktop::current().painter().clipboard();
    return text.compare(0, heading.size(), heading) == 0 ? fromDigits(text.substr(heading.size())) : "";
}

// The context menu's item texts from editor.txt, in menu order.
void setContextMenuText(dialogs::Menu* pMenu)
{
    pMenu->setTexts({ SContextMenuText::kWhatsThisStr, SContextMenuText::kUndoStr, SContextMenuText::kRedoStr,
                      SContextMenuText::kCutStr, SContextMenuText::kCopyStr, SContextMenuText::kPasteStr,
                      SContextMenuText::kDeleteStr, SContextMenuText::kFindStr, SContextMenuText::kFindNextStr,
                      SContextMenuText::kFindPrevStr, SContextMenuText::kPlaceObstaclesStr,
                      SContextMenuText::kPropertiesStr });
}
}  // namespace

TMapEditWnd::TMapEditWnd(TMapEditingWnd::TController* pController, i32 fileVersion, const TGameMap* pMap,
                         const TGameMapMask* pObstacleMask, bool bSecondLayer, TZoom zoom, bool bShowGrid,
                         bool bShowPassability)
    : Canvas(dialogs::kFrame | dialogs::kScrollsAcross | dialogs::kScrollsDown),
      _m_pController(pController),
      _m_fileVersion(fileVersion),
      _m_pMap(pMap),
      _m_pObstacleMask(pObstacleMask),
      _m_bSecondLayer(bSecondLayer),
      _m_panner(this),
      _m_viewPos(0, 0),
      _m_bChanged(true),
      _m_version(0),
      _m_frameNum(0),
      _m_bDragging(false),
      _m_cursorTilePos(pMap->getWidth(), pMap->getHeight()),
      _m_bAutoScrollOn(false),
      _m_autoScrollTime(0),
      _m_mode(_eModeSel),
      _m_zoom(zoom),
      _m_bShowGrid(bShowGrid),
      _m_bShowPassability(bShowPassability),
      _m_selectedObjID(TGameMap::TLayer::s_kInvalidObjID),
      _m_toolTipObjID(TGameMap::TLayer::s_kInvalidObjID),
      _m_pFloatingObj(NULL),
      _m_floatingObjPos(-1, -1),
      _m_potentialGrabID(TGameMap::TLayer::s_kInvalidObjID),
      _m_bPotentialCopy(false),
      _m_potentialGrabTime(0),
      _m_bBrushOn(false),
      _m_brushPos(-1, -1),
      _m_brushSize(1, 1),
      _m_fillRectAnchor(-1, -1),
      _m_fillRectDragPos(-1, -1)
{
    assert(!_m_bSecondLayer || _m_pMap->isTwoLayer());
    onCommand(ID_EDIT_PROPERTIES, &TMapEditWnd::OnEditProperties);
    onCommand(ID_EDIT_DELETE, &TMapEditWnd::OnEditDelete);
    onCommand(ID_LEFT, &TMapEditWnd::OnLeft);
    onCommand(ID_RIGHT, &TMapEditWnd::OnRight);
    onCommand(ID_UP, &TMapEditWnd::OnUp);
    onCommand(ID_DOWN, &TMapEditWnd::OnDown);
    onCommand(ID_EDIT_CUT, &TMapEditWnd::OnEditCut);
    onCommand(ID_EDIT_COPY, &TMapEditWnd::OnEditCopy);
    onCommand(ID_EDIT_PASTE, &TMapEditWnd::OnEditPaste);
    onState(ID_EDIT_PASTE, &TMapEditWnd::OnUpdateEditPaste);
    onState(ID_EDIT_CUT, &TMapEditWnd::OnUpdateSelectionCommand);
    onState(ID_EDIT_COPY, &TMapEditWnd::OnUpdateSelectionCommand);
    onState(ID_EDIT_DELETE, &TMapEditWnd::OnUpdateSelectionCommand);
    onState(ID_EDIT_PROPERTIES, &TMapEditWnd::OnUpdateSelectionCommand);
}

void TMapEditWnd::_forgetSelection()
{
    if (_m_selectedObjID != TGameMap::TLayer::s_kInvalidObjID) {
        _m_selectedObjID = TGameMap::TLayer::s_kInvalidObjID;
        _m_pController->onEditObjectSelected(this, _m_selectedObjID);
    }
    _clearToolTipObj();
}

// Let go of the map: drop the selection and the tool tip.
void TMapEditWnd::clearMap()
{
    _forgetSelection();
    _m_pMap = NULL;
    _m_pObstacleMask = NULL;
}

// Show another map or layer: drop the selection and the tool tip, scroll
// back to the top left cell and forget the pointer's cell.
void TMapEditWnd::setMapLayer(const TGameMap* pNewMap, const TGameMapMask* pNewObstacleMask, bool bNewSecondLayer)
{
    _forgetSelection();
    _m_pMap = pNewMap;
    _m_pObstacleMask = pNewObstacleMask;
    _m_bSecondLayer = bNewSecondLayer;
    assert(!_m_bDragging);
    _m_viewPos = TCell(0, 0);
    _m_cursorTilePos = _noCell();
    _updateScrollBars();
    update();
}

// Move the view's top left cell. The pointer's cell is cleared on each axis
// that moved, and the brush or fill frame and the tool tip go.
void TMapEditWnd::moveViewRect(const TCell& pos)
{
    if (pos == _m_viewPos)
        return;
    TCell newCursorTilePos = _m_cursorTilePos;
    if (pos.x() != _m_viewPos.x())
        newCursorTilePos.x(_m_pMap->getWidth());
    if (pos.y() != _m_viewPos.y())
        newCursorTilePos.y(_m_pMap->getHeight());
    if (newCursorTilePos != _m_cursorTilePos) {
        _m_cursorTilePos = newCursorTilePos;
        _m_pController->onEditCursorTilePosChanged(this, _m_cursorTilePos);
    }
    _setBrushOn(false);
    _clearToolTipObj();
    _m_viewPos = pos;
    _updateScrollBars();
    update();
}

// Change the zoom and keep the view centred where it was: the top left
// cell moves by half the change in view size, within the map. The
// controller gets the new view rectangle.
void TMapEditWnd::setZoom(TZoom newZoom)
{
    assert(newZoom >= 0 && newZoom < kNumZooms);
    if (newZoom == _m_zoom)
        return;
    const TCellSize oldViewRectSize = _computeViewRectSize();
    _m_zoom = newZoom;
    const TCellSize viewRectSize = _computeViewRectSize();
    const TCell maxPos = _noCell() - viewRectSize;
    const TCell newPos(::clamp(0, _m_viewPos.x() + (oldViewRectSize.x() - viewRectSize.x()) / 2, maxPos.x()),
                       ::clamp(0, _m_viewPos.y() + (oldViewRectSize.y() - viewRectSize.y()) / 2, maxPos.y()));
    if (newPos != _m_viewPos)
        _m_pController->onMoveMapViewRect(this, newPos);
    _m_pController->onSizeMapViewRect(this, viewRectSize);
    _updateScrollBars();
    update();
    _generateMouseMove();
}

void TMapEditWnd::showGrid(bool bShow)
{
    _m_bShowGrid = bShow;
    update();
}

void TMapEditWnd::showPassability(bool bShow)
{
    _m_bShowPassability = bShow;
    update();
}

// Select an object (s_kInvalidObjID for none) in selection mode and tell the
// controller.
void TMapEditWnd::selectObject(u32 objID)
{
    if (_m_mode == _eModeSel && objID != _m_selectedObjID) {
        _m_selectedObjID = objID;
        update();
        _m_pController->onEditObjectSelected(this, _m_selectedObjID);
    }
}

// Float an object under the pointer (a grab, a copy or a new object): capture
// the pointer, centre the object on it and show the closed hand or the
// no-entry cursor.
void TMapEditWnd::grabObject(const TGUIGameObject& obj)
{
    _clearToolTipObj();
    _m_pFloatingObj = &obj;
    capture();
    _m_floatingObjPos = _computeFloatingObjPos(pointer());
    _updateGrabCursor();
    update();
}

// The no-entry cursor while the object is in view where it cannot be placed.
void TMapEditWnd::_updateGrabCursor()
{
    const bool bRefused = intersect(_computeFloatingObjRect(), _computeViewRect())
                          && !_m_pMap->isValidPlacement(*_m_pFloatingObj, _m_bSecondLayer, _m_floatingObjPos.x(),
                                                        _m_floatingObjPos.y());
    setCursor(bRefused ? kNoCursor : getProgramCursor(IDC_CLOSED_HAND));
}

// After an undo: drop the selection and the tool tip.
void TMapEditWnd::onUndo()
{
    _forgetSelection();
    update();
}

// An object left the layer: forget it as the selection or the tool tip's.
void TMapEditWnd::onObjectRemoved(u32 removedObjID)
{
    if (_m_selectedObjID == removedObjID) {
        _m_selectedObjID = TGameMap::TLayer::s_kInvalidObjID;
        _m_pController->onEditObjectSelected(this, _m_selectedObjID);
    }
    if (_m_toolTipObjID == removedObjID)
        _clearToolTipObj();
    update();
}

// Advance the animations by frameNum frames. The tool tip follows the object
// under the pointer, which may have moved.
void TMapEditWnd::animate(u32 frameNum)
{
    _m_frameNum += frameNum;
    update();
    if (isPointerOver())
        _trackToolTipObj(pointer());
}

const TGameMap::TLayer& TMapEditWnd::_getMapLayer() const
{
    return _m_pMap->getLayer(_m_bSecondLayer);
}

// Restart every animation at its first frame.
void TMapEditWnd::resetAnimation()
{
    _m_frameNum = 0;
    update();
}

// Bring an object into view: unless its whole extent is in view already,
// centre the view on it, within the map.
void TMapEditWnd::makeVisible(u32 objID)
{
    const TCellExtent viewRect = _computeViewRect();
    const TGameMap::TLayer& layer = _getMapLayer();
    const TTileExtent tiles = layer.getObjectExtent(objID);
    const TCellExtent extent(TCell(tiles.left(), tiles.top()), TCellSize(tiles.width(), tiles.height()));
    if (extent.left() >= viewRect.left() && extent.top() >= viewRect.top() && extent.right() <= viewRect.right()
        && extent.bottom() <= viewRect.bottom())
        return;
    const TCell newPos(::clamp<i32>(0, extent.left() + (extent.width() - viewRect.width()) / 2,
                                    layer.getWidth() - viewRect.width()),
                       ::clamp<i32>(0, extent.top() + (extent.height() - viewRect.height()) / 2,
                                    layer.getHeight() - viewRect.height()));
    if (newPos != _m_viewPos)
        _m_pController->onMoveMapViewRect(this, newPos);
}

void TMapEditWnd::selectionMode()
{
    _setMode(_eModeSel);
}

void TMapEditWnd::brushMode(const TCellSize& size)
{
    _setMode(_eModeBrush);
    _m_brushSize = size;
    if (isPointerOver())
        _setBrushPos(_computeBrushPos(pointer()));
}

void TMapEditWnd::fillMode()
{
    _setMode(_eModeFill);
}

void TMapEditWnd::_turnAutoScrollOn()
{
    _m_autoScrollPoint = pointer();
    _m_autoScrollTime = platform::milliseconds();
    _m_hAutoScroll.stop();
    _m_vAutoScroll.stop();
    _m_bAutoScrollOn = true;
}

// Set the auto-scroll speeds from the pointer. Within 16 pixels of the
// client's edge, or outside it (the window has the capture), the view
// scrolls toward that side. The first scrolling pixels are left - 1
// and right, since the right and bottom edges are exclusive. Both start
// at distance 33 on the scroll rate's curve (1200 ms per cell). At
// the client's edge the distance is 48 (625 ms per cell).
//
//     +----------------------------------+  client
//     |  16 pixel band                   |
//     |  +----------------------------+  |
//     |  |                            |  |
//     |  |  no auto-scroll            |  |
//     |  |                            |  |
//     |  +----------------------------+  |
//     |                                  |
//     +----------------------------------+
void TMapEditWnd::_handleAutoScroll(dialogs::Point point, u32 time)
{
    if (point == _m_autoScrollPoint)
        return;
    _m_autoScrollPoint = point;
    const auto distance = [](i32 pos, i32 size) {
        const i32 kBand = 16;
        return pos < kBand ? pos - kBand - 32 : pos >= size - kBand ? pos - (size - kBand) + 33 : 0;
    };
    const u32 sinceTick = time - _m_autoScrollTime;
    const i32 dx = _m_hAutoScroll.setOffset(distance(point.x, client().width), sinceTick);
    const i32 dy = _m_vAutoScroll.setOffset(distance(point.y, client().height), sinceTick);
    pan(dx, dy);
    _generateMouseMove();
}

// Leave the old mode (the selection and the tool tip, or the brush or the
// fill rectangle go) and enter the new one; the brush shows at once when
// the pointer is over the window.
void TMapEditWnd::_setMode(_TMode newMode)
{
    if (newMode == _m_mode)
        return;
    assert(!_m_bDragging);
    if (_m_mode == _eModeSel) {
        selectObject(TGameMap::TLayer::s_kInvalidObjID);
        _clearToolTipObj();
    }
    _setBrushOn(false);
    _m_mode = newMode;
    _setBrushOn(_m_mode == _eModeBrush && isPointerOver());
}

// Make an object the tool tip's, which shows its type's name, and the cursor
// the pointing hand.
void TMapEditWnd::_setToolTipObj(u32 objID)
{
    setTip(_getMapLayer().getObject(objID).getTypeName());
    _m_toolTipObjID = objID;
    setCursor(getProgramCursor(IDC_POINTING_HAND));
}

void TMapEditWnd::_clearToolTipObj()
{
    if (_m_toolTipObjID == TGameMap::TLayer::s_kInvalidObjID)
        return;
    setCursor(kArrowCursor);
    setTip("");
    _m_toolTipObjID = TGameMap::TLayer::s_kInvalidObjID;
}

// In selection mode, without a floating object, the tool tip's object is the
// one under the pointer.
void TMapEditWnd::_trackToolTipObj(dialogs::Point point)
{
    if (_m_mode != _eModeSel || _m_pFloatingObj != NULL)
        return;
    const TMapLayerObjectID objID = _pickObject(point);
    if (objID == _m_toolTipObjID)
        return;
    _clearToolTipObj();
    if (objID != TGameMap::TLayer::s_kInvalidObjID)
        _setToolTipObj(objID);
}

// Show or hide the brush's frame, or the fill rectangle's.
void TMapEditWnd::_setBrushOn(bool bBrushOn)
{
    if (bBrushOn == _m_bBrushOn)
        return;
    _m_bBrushOn = bBrushOn;
    update();
}

void TMapEditWnd::_setBrushPos(const TCell& pos)
{
    _m_brushPos = pos;
    update();
}

void TMapEditWnd::_setFillRectAnchor(const TCell& pos)
{
    _m_fillRectAnchor = pos;
    _setFillRectDragPos(pos);
}

void TMapEditWnd::_setFillRectDragPos(const TCell& pos)
{
    _m_bBrushOn = true;
    _m_fillRectDragPos = pos;
    update();
}

// The picture on the screen: the layer, then the selection or brush frame,
// the floating object and the panner.
const T16bppBitmap& TMapEditWnd::getPicture()
{
    const u32 width = client().width;
    const u32 height = client().height;
    if (_m_backBuffer.getWidth() != width || _m_backBuffer.getHeight() != height) {
        _m_backBuffer.create(width, height);
        _m_bChanged = true;
    }
    if (!_m_bChanged)
        return _m_backBuffer;
    _m_bChanged = false;
    ++_m_version;
    _drawMap();
    if (_m_mode == _eModeSel) {
        const TGameMap::TLayer& layer = _getMapLayer();
        if (_m_selectedObjID != TGameMap::TLayer::s_kInvalidObjID && layer.getFloatingObjID() != _m_selectedObjID) {
            const TGameObject& obj = layer.getObject(_m_selectedObjID);
            const TTilePoint loc = layer.getObjectLoc(_m_selectedObjID);
            _drawFrame(TCellExtent(TCell(loc.x() + 1 - obj.getWidth(), loc.y() + 1 - obj.getHeight()),
                                   TCellSize(obj.getWidth(), obj.getHeight())));
        }
        if (_m_pFloatingObj != NULL)
            _drawFloatingObject();
    } else if (_m_bBrushOn) {
        _drawFrame(_m_mode == _eModeBrush ? TCellExtent(_m_brushPos, _m_brushSize) : _computeFillRect());
    }
    _m_panner.draw(&_m_backBuffer, TPixelExtent(TPixelExtent::TPosition(0, 0), TPixelExtent::TSize(width, height)));
    return _m_backBuffer;
}

void TMapEditWnd::onPaint(dialogs::Drawing& drawing)
{
    if (_m_pMap == NULL)
        return;
    const T16bppBitmap& picture = getPicture();
    drawing.picture({ 0, 0 }, picture.getLine(0), picture.getWidth(), picture.getHeight(),
                    picture.getPitch() / sizeof(u16), _m_version);
}

// Invert the outermost pixels of some cells: those of the selected object, the
// brush or the fill rectangle.
//
//     location - size + 1
//     +-----------+
//     |           |
//     |         @ |    @ = an object's location
//     +-----------+
void TMapEditWnd::_drawFrame(const TCellExtent& cells)
{
    const i32 tileSize = _getTileSize();
    const i32 left = (cells.left() - _m_viewPos.x()) * tileSize;
    const i32 top = (cells.top() - _m_viewPos.y()) * tileSize;
    const i32 right = (cells.right() - _m_viewPos.x()) * tileSize - 1;
    const i32 bottom = (cells.bottom() - _m_viewPos.y()) * tileSize - 1;
    const auto invert = [this](i32 x, i32 y) {
        if (x >= 0 && y >= 0 && x < static_cast<i32>(_m_backBuffer.getWidth())
            && y < static_cast<i32>(_m_backBuffer.getHeight()))
            _m_backBuffer.getLine(y)[x] ^= kWhitePixel;
    };
    for (i32 x = left; x <= right; ++x) {
        invert(x, top);
        invert(x, bottom);
    }
    for (i32 y = top + 1; y < bottom; ++y) {
        invert(left, y);
        invert(right, y);
    }
}

void TMapEditWnd::_drawFloatingObject()
{
    const i32 tileSize = _getTileSize();
    const TPixelExtent clip(TPixelExtent::TPosition(0, 0),
                            TPixelExtent::TSize(_m_backBuffer.getWidth(), _m_backBuffer.getHeight()));
    _m_pFloatingObj->draw(0, clip, &_m_backBuffer, (_m_floatingObjPos.x() + 1 - _m_viewPos.x()) * tileSize - 1,
                          (_m_floatingObjPos.y() + 1 - _m_viewPos.y()) * tileSize - 1, _m_zoom);
}

// The cells in the window, those included that its right and bottom edges cut.
TCellExtent TMapEditWnd::_computeCellsInSight() const
{
    const i32 tileSize = _getTileSize();
    const i32 right = _m_viewPos.x() + divideUp(client().width, tileSize);
    const i32 bottom = _m_viewPos.y() + divideUp(client().height, tileSize);
    const i32 width = _m_pMap->getWidth();
    const i32 height = _m_pMap->getHeight();
    return TCellExtent(_m_viewPos, TCell(right < width ? right : width, bottom < height ? bottom : height) - _m_viewPos);
}

// Draw the cells in the window, in passes: ground, rivers, roads, the
// underlay objects, the shadows, the other objects, then the obstacle tool's
// area, the grid and the passability overlay; whatever lies beyond the map is
// filled with the window colour.
void TMapEditWnd::_drawMap()
{
    const TCellExtent cells = _computeCellsInSight();
    _drawTiles(cells);
    _drawObjects(cells);
    if (_m_pObstacleMask->hasTiles(_m_bSecondLayer))
        _drawObstacleArea(cells);
    if (_m_bShowGrid)
        _drawGrid(cells);
    if (_m_bShowPassability)
        _drawPassability(cells);
    const i32 tileSize = _getTileSize();
    const i32 width = client().width;
    const i32 height = client().height;
    const i32 mapWidth = cells.width() * tileSize;
    const i32 mapHeight = cells.height() * tileSize;
    if (mapWidth < width)
        _m_backBuffer.fillRect(mapWidth, 0, width - mapWidth, height, kWindowPixel);
    if (mapHeight < height)
        _m_backBuffer.fillRect(0, mapHeight, width, height - mapHeight, kWindowPixel);
}

// Tiles are drawn from their cell's top left pixel. Roads are drawn half a
// tile lower than their cells, so their pass starts a row higher:
//
//              ground, river     road
//     row y    [  tile y   ]
//                                [  tile y   ]
//     row y+1  [  tile y+1 ]
//                                [  tile y+1 ]
void TMapEditWnd::_drawTiles(const TCellExtent& cells)
{
    typedef TGameMap::TLayer::TCell TMapCell;
    const TGameMap::TLayer& layer = _getMapLayer();
    const i32 tileSize = _getTileSize();
    const auto draw = [&](const CSprite* pSprite, u32 tileNum, i32 x, i32 y, i32 lower, bool bHFlipped, bool bVFlipped) {
        akZoomTraits[_m_zoom].m_pDrawTile(pSprite, tileNum, (x - _m_viewPos.x()) * tileSize,
                                          (y - _m_viewPos.y()) * tileSize + lower, _m_backBuffer.getPixels(),
                                          _m_backBuffer.getWidth(), _m_backBuffer.getHeight(), _m_backBuffer.getPitch(),
                                          bHFlipped, bVFlipped);
    };
    for (i32 y = cells.top(); y < cells.bottom(); ++y)
        for (i32 x = cells.left(); x < cells.right(); ++x) {
            const TMapCell& cell = layer.getCell(x, y);
            draw(akGroundTilesetTraits[cell.getTerrainType()].m_pSprite, cell.getTileNum(), x, y, 0,
                 cell.getBHFlipped(), cell.getBVFlipped());
        }
    for (i32 y = cells.top(); y < cells.bottom(); ++y)
        for (i32 x = cells.left(); x < cells.right(); ++x) {
            const TMapCell& cell = layer.getCell(x, y);
            if (cell.getRiverType() != eRiverNone)
                draw(akRiverTilesetTraits[cell.getRiverType() - 1].m_pSprite, cell.getRiverTileNum(), x, y, 0,
                     cell.getBRiverHFlipped(), cell.getBRiverVFlipped());
        }
    for (i32 y = cells.top() > 0 ? cells.top() - 1 : 0; y < cells.bottom(); ++y)
        for (i32 x = cells.left(); x < cells.right(); ++x) {
            const TMapCell& cell = layer.getCell(x, y);
            if (cell.getRoadType() != eRoadNone)
                draw(akRoadTilesetTraits[cell.getRoadType() - 1].m_pSprite, cell.getRoadTileNum(), x, y, tileSize / 2,
                     cell.getBRoadHFlipped(), cell.getBRoadVFlipped());
        }
}

// Objects are drawn cell by cell from the cell's bottom right pixel, each
// told which of its cells it is (counted left and up from its location). The
// underlay pass stops at a cell's first other object (a cell lists its
// underlays first).
void TMapEditWnd::_drawObjects(const TCellExtent& cells)
{
    const TGameMap::TLayer& layer = _getMapLayer();
    const i32 tileSize = _getTileSize();
    const TPixelExtent clip(TPixelExtent::TPosition(0, 0),
                            TPixelExtent::TSize(_m_backBuffer.getWidth(), _m_backBuffer.getHeight()));
    const auto right = [&](i32 x) { return (x - _m_viewPos.x() + 1) * tileSize - 1; };
    const auto bottom = [&](i32 y) { return (y - _m_viewPos.y() + 1) * tileSize - 1; };
    const auto draw = [&](const TGUIGameObject& obj, TMapLayerObjectID objID, i32 x, i32 y) {
        const TTilePoint loc = layer.getObjectLoc(objID);
        obj.drawCell(_m_frameNum, loc.x() - x, loc.y() - y, clip, &_m_backBuffer, right(x), bottom(y), _m_zoom);
    };
    for (i32 y = cells.top(); y < cells.bottom(); ++y)
        for (i32 x = cells.left(); x < cells.right(); ++x) {
            const u32 numIDs = layer.getNumObjectIDsAtCell(x, y);
            for (u32 i = 0; i < numIDs; ++i) {
                const TMapLayerObjectID objID = layer.getObjectIDAtCell(x, y, i);
                const TGUIGameObject& obj = getGUIObject(layer, objID);
                if (!obj.getBUnderlay())
                    break;
                draw(obj, objID, x, y);
            }
        }
    for (i32 y = cells.top(); y < cells.bottom(); ++y)
        for (i32 x = cells.left(); x < cells.right(); ++x) {
            const u32 numIDs = layer.getNumShadowIDsAtCell(x, y);
            for (u32 i = 0; i < numIDs; ++i) {
                const TMapLayerObjectID objID = layer.getShadowIDAtCell(x, y, i);
                const TTilePoint loc = layer.getObjectLoc(objID);
                getGUIObject(layer, objID).drawCellShadow(_m_frameNum, loc.x() - x, loc.y() - y, clip, &_m_backBuffer,
                                                          right(x), bottom(y), _m_zoom);
            }
        }
    for (i32 y = cells.top(); y < cells.bottom(); ++y)
        for (i32 x = cells.left(); x < cells.right(); ++x) {
            const u32 numIDs = layer.getNumObjectIDsAtCell(x, y);
            for (u32 i = 0; i < numIDs; ++i) {
                const TMapLayerObjectID objID = layer.getObjectIDAtCell(x, y, i);
                const TGUIGameObject& obj = getGUIObject(layer, objID);
                if (!obj.getBUnderlay())
                    draw(obj, objID, x, y);
            }
        }
}

// The obstacle area mixes blue into its tiles, half for an obstacle tile and a
// quarter for a clear one.
void TMapEditWnd::_drawObstacleArea(const TCellExtent& cells)
{
    const i32 tileSize = _getTileSize();
    for (i32 y = cells.top(); y < cells.bottom(); ++y)
        for (i32 x = cells.left(); x < cells.right(); ++x) {
            const i32 left = (x - _m_viewPos.x()) * tileSize;
            const i32 top = (y - _m_viewPos.y()) * tileSize;
            const i32 state = _m_pObstacleMask->getTileState(x, y, _m_bSecondLayer);
            if (state == TGameMapMask::eTileObstacle)
                _m_backBuffer.blendRect(left, top, tileSize, tileSize, kBluePixel);
            else if (state == TGameMapMask::eTileClear)
                _m_backBuffer.tintRect(left, top, tileSize, tileSize, kBluePixel);
        }
}

// The grid draws each cell's first and last pixel column and row in black.
//
//     #######
//     #     #
//     #     #
//     #######
void TMapEditWnd::_drawGrid(const TCellExtent& cells)
{
    const i32 tileSize = _getTileSize();
    const i32 width = client().width;
    const i32 height = client().height;
    for (i32 x = 0; x < cells.width(); ++x) {
        _m_backBuffer.fillRect(x * tileSize, 0, 1, height, kBlackPixel);
        _m_backBuffer.fillRect((x + 1) * tileSize - 1, 0, 1, height, kBlackPixel);
    }
    for (i32 y = 0; y < cells.height(); ++y) {
        _m_backBuffer.fillRect(0, y * tileSize, width, 1, kBlackPixel);
        _m_backBuffer.fillRect(0, (y + 1) * tileSize - 1, width, 1, kBlackPixel);
    }
}

// The passability overlay tints and frames a cell yellow where it is an
// object's trigger cell (its entrance), or else red where an object blocks it;
// the first object at the cell that is either decides.
void TMapEditWnd::_drawPassability(const TCellExtent& cells)
{
    const TGameMap::TLayer& layer = _getMapLayer();
    const i32 tileSize = _getTileSize();
    const auto mark = [&](i32 x, i32 y, u16 color) {
        const i32 left = (x - _m_viewPos.x()) * tileSize;
        const i32 top = (y - _m_viewPos.y()) * tileSize;
        _m_backBuffer.tintRect(left, top, tileSize, tileSize, color);
        _m_backBuffer.fillRect(left, top, tileSize, 1, color);
        _m_backBuffer.fillRect(left, top + tileSize - 1, tileSize, 1, color);
        _m_backBuffer.fillRect(left, top, 1, tileSize, color);
        _m_backBuffer.fillRect(left + tileSize - 1, top, 1, tileSize, color);
    };
    for (i32 y = cells.top(); y < cells.bottom(); ++y)
        for (i32 x = cells.left(); x < cells.right(); ++x) {
            const u32 numIDs = layer.getNumObjectIDsAtCell(x, y);
            for (u32 i = 0; i < numIDs; ++i) {
                const TMapLayerObjectID objID = layer.getObjectIDAtCell(x, y, i);
                const TGameObject& obj = layer.getObject(objID);
                const TTilePoint loc = layer.getObjectLoc(objID);
                if (obj.getBCellTrigger(loc.x() - x, loc.y() - y)) {
                    mark(x, y, kYellowPixel);
                    break;
                }
                if (!obj.getBCellPassable(loc.x() - x, loc.y() - y)) {
                    mark(x, y, kRedPixel);
                    break;
                }
            }
        }
}

// After a scroll the brush, the floating object and the pointer's cell follow
// the pointer, which has not moved itself.
void TMapEditWnd::_generateMouseMove()
{
    if (hasCapture() || isPointerOver())
        OnMouseMove(pointer());
}

void TMapEditWnd::_copySelectedObject()
{
    std::stringbuf buf(std::ios_base::out);
    TGameMap::streamObject(&buf, _getMapLayer().getObject(_m_selectedObjID));
    dialogs::Desktop::current().painter().setClipboard(getObjectHeading(_m_fileVersion) + toDigits(buf.str()));
}

TCell TMapEditWnd::_computeCell(dialogs::Point point) const
{
    return TCell(divideDown(point.x, _getTileSize()), divideDown(point.y, _getTileSize())) + _m_viewPos;
}

// The object under a point (s_kInvalidObjID for none): of the
// objects at the point's cell, the last one whose sprite has a pixel at the
// point, which is the one drawn on top. The sprite is tested at the
// point's offset from the object's bottom right pixel.
TMapLayerObjectID TMapEditWnd::_pickObject(dialogs::Point point) const
{
    const TCell cell = _computeCell(point);
    const TCellExtent map(TCell(0, 0), _noCell());
    if (!intersect(TCellExtent(cell, TCellSize(1, 1)), map))
        return TGameMap::TLayer::s_kInvalidObjID;
    const i32 tileSize = _getTileSize();
    const TGameMap::TLayer& layer = _getMapLayer();
    TMapLayerObjectID pickedID = TGameMap::TLayer::s_kInvalidObjID;
    const u32 numIDs = layer.getNumObjectIDsAtCell(cell.x(), cell.y());
    for (u32 i = 0; i < numIDs; ++i) {
        const TMapLayerObjectID objID = layer.getObjectIDAtCell(cell.x(), cell.y(), i);
        const TCell loc = layer.getObjectLoc(objID);
        const i32 right = (loc.x() + 1 - _m_viewPos.x()) * tileSize - 1;
        const i32 bottom = (loc.y() + 1 - _m_viewPos.y()) * tileSize - 1;
        if (getGUIObject(layer, objID).hitTest(_m_frameNum, right - point.x, bottom - point.y, _m_zoom))
            pickedID = objID;
    }
    return pickedID;
}

// The floating object's location (bottom right cell) with the object
// centred on the pointer.
//
//     +---+---+---+
//     |   |   |   |
//     +---+---+---+     x  pointer
//     |   | x |   |     @  location
//     +---+---+---+
//     |   |   | @ |
//     +---+---+---+
TCell TMapEditWnd::_computeFloatingObjPos(dialogs::Point point) const
{
    const i32 tileSize = _getTileSize();
    return _computeCell({ point.x + (static_cast<i32>(_m_pFloatingObj->getWidth()) - 1) * tileSize / 2,
                          point.y + (static_cast<i32>(_m_pFloatingObj->getHeight()) - 1) * tileSize / 2 });
}

// The cells the floating object covers.
TCellExtent TMapEditWnd::_computeFloatingObjRect() const
{
    const TCellSize size(_m_pFloatingObj->getWidth(), _m_pFloatingObj->getHeight());
    return TCellExtent(_m_floatingObjPos + TCell(1, 1) - size, size);
}

// The view's size in whole cells: at least one, at most the map's.
TCellSize TMapEditWnd::_computeViewRectSize() const
{
    const i32 tileSize = _getTileSize();
    return TCellSize(::clamp<i32>(1, client().width / tileSize, _m_pMap->getWidth()),
                     ::clamp<i32>(1, client().height / tileSize, _m_pMap->getHeight()));
}

// The brush's top left cell for a point: the brush is centred on
// the pointer and kept inside the cells in view (a partly visible last
// column or row counts), or inside the map when it is not smaller than the
// view.
TCell TMapEditWnd::_computeBrushPos(dialogs::Point point) const
{
    const i32 tileSize = _getTileSize();
    const TCellExtent inSight = _computeCellsInSight();
    const TCell pos = _computeCell({ point.x - (_m_brushSize.x() - 1) * tileSize / 2,
                                     point.y - (_m_brushSize.y() - 1) * tileSize / 2 });
    const auto within = [](i32 value, i32 brush, i32 from, i32 to, i32 map) {
        return brush < to - from ? ::clamp(from, value, to - brush) : ::clamp(0, value, map - brush);
    };
    return TCell(within(pos.x(), _m_brushSize.x(), inSight.left(), inSight.right(), _m_pMap->getWidth()),
                 within(pos.y(), _m_brushSize.y(), inSight.top(), inSight.bottom(), _m_pMap->getHeight()));
}

// The fill rectangle: the anchor and drag cells are opposite corners, both
// inside it.
TCellExtent TMapEditWnd::_computeFillRect() const
{
    return TCellExtent(_m_fillRectAnchor, TCellSize(1, 1)) | TCellExtent(_m_fillRectDragPos, TCellSize(1, 1));
}

// The cell under a point, kept inside the cells in view.
TCell TMapEditWnd::_computeFillRectDragPos(dialogs::Point point) const
{
    const TCell pos = _computeCell(point);
    const TCellExtent inSight = _computeCellsInSight();
    return TCell(::clamp(inSight.left(), pos.x(), inSight.right() - 1),
                 ::clamp(inSight.top(), pos.y(), inSight.bottom() - 1));
}

// Move the view by a number of cells, within the map.
void TMapEditWnd::pan(i32 dx, i32 dy)
{
    const TCellSize viewRectSize = _computeViewRectSize();
    const TCell newPos(::clamp<i32>(0, _m_viewPos.x() + dx, _m_pMap->getWidth() - viewRectSize.x()),
                       ::clamp<i32>(0, _m_viewPos.y() + dy, _m_pMap->getHeight() - viewRectSize.y()));
    if (newPos != _m_viewPos)
        _m_pController->onMoveMapViewRect(this, newPos);
}

void TMapEditWnd::_updateScrollBars()
{
    const TCellSize viewRectSize = _computeViewRectSize();
    setScrollBar(dialogs::Axis::Across, { static_cast<i32>(_m_pMap->getWidth()), viewRectSize.x(), _m_viewPos.x() });
    setScrollBar(dialogs::Axis::Down, { static_cast<i32>(_m_pMap->getHeight()), viewRectSize.y(), _m_viewPos.y() });
}

// A new size: other scroll bar pages, and the view moved back inside the map
// when the larger view would overhang it.
void TMapEditWnd::OnSize()
{
    pan(0, 0);
    _updateScrollBars();
    _m_pController->onSizeMapViewRect(this, _computeViewRectSize());
    update();
}

// Scroll by a cell or a page, or to where the thumb is; the controller moves
// the view.
void TMapEditWnd::onScroll(dialogs::Axis axis, dialogs::ScrollStep step, i32 position)
{
    const dialogs::Canvas::ScrollBar& bar = scrollBar(axis);
    i32 delta = 0;
    switch (step) {
    case dialogs::ScrollStep::LineBack:
        delta = -1;
        break;
    case dialogs::ScrollStep::LineOn:
        delta = 1;
        break;
    case dialogs::ScrollStep::PageBack:
        delta = -bar.page;
        break;
    case dialogs::ScrollStep::PageOn:
        delta = bar.page;
        break;
    case dialogs::ScrollStep::To:
        delta = position - bar.position;
        break;
    }
    if (axis == dialogs::Axis::Across)
        pan(delta, 0);
    else
        pan(0, delta);
}

void TMapEditWnd::onPointerMoved(dialogs::Point point)
{
    if (_m_panner.isPanning()) {
        _m_panner.OnMouseMove(point, platform::milliseconds());
        return;
    }
    if (isPointerOver())
        _trackToolTipObj(point);
    OnMouseMove(point);
}

// Track the cell under the pointer while it is inside, then by mode:
// - selection: move the floating object with the pointer, or turn a press
//   on an object into a grab once the pointer leaves the double-click
//   rectangle around the press;
// - brush: show the brush around the pointer and, while dragging, report
//   each new brush position;
// - fill: while dragging, move the fill rectangle's free corner.
void TMapEditWnd::OnMouseMove(dialogs::Point point)
{
    if (point.x >= 0 && point.y >= 0 && point.x < client().width && point.y < client().height) {
        const TCell cursorTilePos = _computeCell(point);
        if (cursorTilePos != _m_cursorTilePos) {
            _m_cursorTilePos = cursorTilePos;
            _m_pController->onEditCursorTilePosChanged(this, _m_cursorTilePos);
        }
    }
    switch (_m_mode) {
    case _eModeSel:
        if (_m_pFloatingObj != NULL) {
            const TCell newPos = _computeFloatingObjPos(point);
            if (newPos != _m_floatingObjPos) {
                _m_floatingObjPos = newPos;
                _updateGrabCursor();
                update();
            }
        } else if (_m_potentialGrabID != TGameMap::TLayer::s_kInvalidObjID) {
            const i32 left = _m_potentialGrabPoint.x - kDoubleClickSize / 2;
            const i32 top = _m_potentialGrabPoint.y - kDoubleClickSize / 2;
            if (point.x < left || point.x >= left + kDoubleClickSize || point.y < top
                || point.y >= top + kDoubleClickSize)
                _grab();
        }
        break;
    case _eModeBrush: {
        _setBrushOn(true);
        const TCell brushPos = _computeBrushPos(point);
        if (brushPos != _m_brushPos) {
            _setBrushPos(brushPos);
            if (_m_bDragging)
                _m_pController->onEditBrushDrag(this, TCellExtent(_m_brushPos, _m_brushSize));
        }
        break;
    }
    case _eModeFill:
        if (_m_bDragging) {
            const TCell dragPos = _computeFillRectDragPos(point);
            const bool bMoved = dragPos != _m_fillRectDragPos;
            _setFillRectDragPos(dragPos);
            if (bMoved)
                _m_pController->onEditFillRectDrag(this, _computeFillRect());
        }
        break;
    }
}

// The pointer's cell becomes none (the map's size), and the brush goes unless
// a drag holds it.
void TMapEditWnd::onPointerLeft()
{
    if (_m_pMap == NULL)
        return;
    if (_m_cursorTilePos != _noCell()) {
        _m_cursorTilePos = _noCell();
        _m_pController->onEditCursorTilePosChanged(this, _m_cursorTilePos);
    }
    _clearToolTipObj();
    if (_m_mode == _eModeBrush && !_m_bDragging)
        _setBrushOn(false);
}

void TMapEditWnd::onButtonDown(MouseButton button, u32 modifiers)
{
    if (_m_panner.isPanning())
        return;
    switch (button) {
    case MouseButton::Left:
        OnLButtonDown(pointer(), modifiers);
        break;
    case MouseButton::Right:
        // The context menu, which follows, is about the object under it.
        if (_m_mode == _eModeSel && !hasCapture())
            selectObject(_pickObject(pointer()));
        break;
    case MouseButton::Middle:
        // The panner takes the pointer: the pointer's cell and the brush go.
        if (!hasCapture() && !(modifiers & (dialogs::kControl | dialogs::kShift))
            && _m_panner.start(pointer(), platform::milliseconds())) {
            onPointerLeft();
            capture();
            update();
        }
        break;
    }
}

// Selection: select the object under the pointer and wait for a grab, for
// the rest of the double-click time or until the pointer moves away; with
// Ctrl the grab copies. Brush: start a brush drag. Fill: anchor the fill
// rectangle at the pointer's cell. Drags capture the pointer and auto-scroll.
void TMapEditWnd::OnLButtonDown(dialogs::Point point, u32 modifiers)
{
    switch (_m_mode) {
    case _eModeSel: {
        const TMapLayerObjectID objID = _pickObject(point);
        selectObject(objID);
        if (objID != TGameMap::TLayer::s_kInvalidObjID) {
            capture();
            _m_potentialGrabID = objID;
            _m_bPotentialCopy = (modifiers & dialogs::kControl) != 0;
            _m_potentialGrabPoint = point;
            _m_potentialGrabTime = platform::milliseconds() + kDoubleClickTime;
        }
        break;
    }
    case _eModeBrush:
        _setBrushPos(_computeBrushPos(point));
        capture();
        _turnAutoScrollOn();
        _m_bDragging = true;
        _m_pController->onEditBrushBeginDrag(this, TCellExtent(_m_brushPos, _m_brushSize));
        break;
    case _eModeFill: {
        const TCell cell = _computeCell(point);
        if (cell.x() >= _noCell().x() || cell.y() >= _noCell().y())
            break;
        _setFillRectAnchor(cell);
        capture();
        _turnAutoScrollOn();
        _m_bDragging = true;
        _m_pController->onEditFillRectAnchor(this, _computeFillRect());
        break;
    }
    }
}

// The left button's release ends a grab wait, a floating object or a drag
// (onCaptureLost does the work), the right one's opens the context menu.
void TMapEditWnd::onButtonUp(MouseButton button)
{
    if (_m_panner.isPanning()) {
        if (button == MouseButton::Middle)
            _m_panner.OnMButtonUp(platform::milliseconds());
        else
            _m_panner.OnOtherInput();
        return;
    }
    if (button == MouseButton::Left)
        releaseCapture();
    else if (button == MouseButton::Right && !hasCapture())
        OnContextMenu();
}

void TMapEditWnd::onDoubleClick()
{
    if (!hasCapture())
        OnEditProperties();
}

// The wheel scrolls the view (with Shift, sideways) by three cells for each
// notch, or by a page if that is less.
void TMapEditWnd::onWheel(i32 notches, u32 modifiers)
{
    if (_m_panner.isPanning()) {
        _m_panner.OnOtherInput();
        return;
    }
    const bool bAcross = (modifiers & dialogs::kShift) != 0;
    const i32 page = scrollBar(bAcross ? dialogs::Axis::Across : dialogs::Axis::Down).page;
    const i32 delta = -notches * (kWheelScrollLines < page ? i32{ kWheelScrollLines } : page);
    if (bAcross)
        pan(delta, 0);
    else
        pan(0, delta);
    _generateMouseMove();
}

// During a drag the arrow keys still scroll.
void TMapEditWnd::onKey(dialogs::KeyPress press)
{
    if (_m_panner.isPanning()) {
        _m_panner.OnOtherInput();
        return;
    }
    switch (press.key) {
    case dialogs::Key::Left:
        OnLeft();
        break;
    case dialogs::Key::Right:
        OnRight();
        break;
    case dialogs::Key::Up:
        OnUp();
        break;
    case dialogs::Key::Down:
        OnDown();
        break;
    default:
        break;
    }
}

// The waiting press grabs its object, or copies it with Ctrl. Releasing the
// capture ends the wait, so the press is read first.
void TMapEditWnd::_grab()
{
    const TMapLayerObjectID grabID = _m_potentialGrabID;
    const bool bCopy = _m_bPotentialCopy;
    releaseCapture();
    if (bCopy)
        _m_pController->onEditCopyObject(this, grabID);
    else
        _m_pController->onEditGrabObject(this, grabID);
}

bool TMapEditWnd::OnTimer(u32 time)
{
    if (_m_panner.isPanning()) {
        _m_panner.OnTimer(time);
        return true;
    }
    if (_m_potentialGrabID != TGameMap::TLayer::s_kInvalidObjID
        && static_cast<i32>(time - _m_potentialGrabTime) >= 0)
        _grab();
    if (_m_bAutoScrollOn) {
        _handleAutoScroll(pointer(), time);
        const u32 elapsed = time - _m_autoScrollTime;
        if (elapsed >= TScrollRate::s_kPeriod) {
            _m_autoScrollTime = time;
            const i32 dx = _m_hAutoScroll.advance(elapsed);
            const i32 dy = _m_vAutoScroll.advance(elapsed);
            pan(dx, dy);
            _generateMouseMove();
        }
    }
    return hasCapture();
}

void TMapEditWnd::OnEditProperties()
{
    if (_m_selectedObjID != TGameMap::TLayer::s_kInvalidObjID)
        _m_pController->onEditEditObject(this, _m_selectedObjID);
}

void TMapEditWnd::OnEditDelete()
{
    if (_m_selectedObjID != TGameMap::TLayer::s_kInvalidObjID)
        _m_pController->onEditDeleteObject(this, _m_selectedObjID);
}

// The arrow key commands scroll by one cell; the brush or the floating
// object follows the pointer.
void TMapEditWnd::OnLeft()
{
    pan(-1, 0);
    _generateMouseMove();
}

void TMapEditWnd::OnRight()
{
    pan(1, 0);
    _generateMouseMove();
}

void TMapEditWnd::OnUp()
{
    pan(0, -1);
    _generateMouseMove();
}

void TMapEditWnd::OnDown()
{
    pan(0, 1);
    _generateMouseMove();
}

// Cut: copy the selected object to the clipboard, then delete it.
void TMapEditWnd::OnEditCut()
{
    if (_m_selectedObjID != TGameMap::TLayer::s_kInvalidObjID) {
        _copySelectedObject();
        _m_pController->onEditDeleteObject(this, _m_selectedObjID);
    }
}

void TMapEditWnd::OnEditCopy()
{
    if (_m_selectedObjID != TGameMap::TLayer::s_kInvalidObjID)
        _copySelectedObject();
}

// Paste the clipboard's object into the view: it is read back with the
// window's object version and handed to the controller with the cells in
// view, which places it.
void TMapEditWnd::OnEditPaste()
{
    const std::string bytes = getClipboardObject(_m_fileVersion);
    if (bytes.empty())
        return;
    std::stringbuf buf(bytes, std::ios_base::in);
    const std::auto_ptr<TGameObject> pObject = _m_pMap->reconstructObject(&buf, _m_fileVersion);
    _m_pController->onEditPasteObject(this, *pObject, _computeViewRect());
}

void TMapEditWnd::OnUpdateEditPaste(dialogs::CommandState& state)
{
    state.enabled = !getClipboardObject(_m_fileVersion).empty();
}

// The context menu shows the commands that are enabled now, with separators
// only between shown groups.
void TMapEditWnd::OnContextMenu()
{
    dialogs::Desktop& desktop = dialogs::Desktop::current();
    dialogs::Menu menu(desktop.resources().menu(IDR_CONTEXT_MENU));
    setContextMenuText(&menu);
    std::vector<dialogs::MenuItem>& items = menu.items();
    std::vector<dialogs::MenuItem> shown;
    bool bSeparator = false;
    for (dialogs::MenuItem& item : items) {
        if (item.kind == dialogs::MenuItemKind::Separator) {
            bSeparator = !shown.empty();
        } else if (desktop.mainWindow()->state(item.command).enabled) {
            if (bSeparator) {
                shown.emplace_back();
                shown.back().kind = dialogs::MenuItemKind::Separator;
                bSeparator = false;
            }
            shown.push_back(std::move(item));
        }
    }
    items = std::move(shown);
    if (!items.empty())
        dialogs::runContextMenu(menu);
}

// Losing the capture ends what held it: a pan; a floating object is placed
// where it is when it overlaps the view, else discarded; a grab wait ends; a
// brush drag ends; a fill drag takes the pointer's last cell and reports
// the final rectangle.
void TMapEditWnd::onCaptureLost()
{
    if (_m_panner.isPanning()) {
        _m_panner.stop();
        setCursor(kArrowCursor);
        update();
        return;
    }
    switch (_m_mode) {
    case _eModeSel:
        _m_potentialGrabID = TGameMap::TLayer::s_kInvalidObjID;
        if (_m_pFloatingObj != NULL) {
            const TGUIGameObject& obj = *_m_pFloatingObj;
            const bool bInView = intersect(_computeFloatingObjRect(), _computeViewRect());
            _m_pFloatingObj = NULL;
            setCursor(kArrowCursor);
            update();
            if (bInView)
                _m_pController->onEditPlaceObject(this, obj, _m_floatingObjPos.x(), _m_floatingObjPos.y());
            else
                _m_pController->onEditDiscardObject(this, obj);
        }
        break;
    case _eModeBrush:
        if (_m_bDragging) {
            _turnAutoScrollOff();
            _m_bDragging = false;
            if (!isPointerOver())
                _setBrushOn(false);
            _m_pController->onEditBrushEndDrag(this);
        }
        break;
    case _eModeFill:
        if (_m_bDragging) {
            _turnAutoScrollOff();
            _m_bDragging = false;
            _setFillRectDragPos(_computeFillRectDragPos(pointer()));
            const TCellExtent rect = _computeFillRect();
            _setBrushOn(false);
            _m_pController->onEditFillRectEndDrag(this, rect);
        }
        break;
    }
}

// The selection commands (cut, copy, delete and properties) are enabled
// while an object is selected.
void TMapEditWnd::OnUpdateSelectionCommand(dialogs::CommandState& state)
{
    state.enabled = _m_selectedObjID != TGameMap::TLayer::s_kInvalidObjID;
}
