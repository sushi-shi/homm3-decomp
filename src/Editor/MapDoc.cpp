// The map document: an MFC document that serializes the map through
// CArchive's file, keeps a revision number with each map in its undo
// queue, generates random maps and autosaves.
//
// The terrain, river and road operations are the random map generator's
// (terrainplacement.h, lineplacement.h); the document adapts its map to
// their map interfaces and reports what they change. The Tools menu's
// repaint runs the terrain operation's editor-only repaint.
//
// Evidence: h3maped 0x45d627..0x462881; Loki h3maped object 57. Loki's
// document asserts its operations' preconditions and saves through POSIX
// files.
#include "Editor/stdafx.h"
#include "Editor/common.h"
#include "Editor/MapDoc.h"
#include "terrain.h"

#include <assert.h>
#include <algorithm>
#include <functional>
#include <istream>
#include <ostream>
#include <set>
#include <sstream>
#include <string>

#include "va.h"
#include "abstractfile.h"
#include "gzinflatebuf.h"
#include "progress_bar.h"
#include "terrainplacement.h"
#include "lineplacement.h"
#include "Editor/Clamp.h"
#include "Editor/FormattedString.h"
#include "Editor/GUIGameObject.h"
#include "Editor/MapEditorText.h"
#include "Editor/MFCFileBuf.h"
#include "Editor/NewMapDlg.h"
#include "Editor/Options.h"
#include "Editor/RawStream.h"
#include "mapformat.h"
#include "Editor/StringUtil.h"
#include "Editor/resource.h"

namespace {

DATA(0x0059fe70) std::set<TMapDoc*> allMapDocs;
VA_COMPGEN(0x0045d7fb, 0x23, STATIC_CTOR, allMapDocs)
VA_COMPGEN(0x0045d81e, 0xa, STATIC_DTOR, allMapDocs)
VA_COMPGEN(0x004610a5, 0x23, CLASS_CTOR, set)
VA_COMPGEN(0x0045d828, 0x5, IMPLICIT_DTOR, TMapDoc_set)

// Ask for a file name with the common file dialog, filtering by the file
// type the filter text names ("description\n.ext") and by all files. The
// name offered is the given one with the type's extension: an extension of
// up to three letters is replaced, otherwise the extension is appended.
//
//     filter text    "description\n.ext"
//     dialog filter  "description|*.ext|All Files (*.*)|*.*||"
//     "Map.h3m"   -> "Map.ext"
//     "My.Maps"   -> "My.Maps.ext"
VA(0x0045d82d, 0x231)
bool promptForFileName(LPCTSTR pszName, BOOL bOpenFileDialog, DWORD flags, CString& fileName)
{
    CString filter;
    CString defExt;
    CString filterText(kTextFileFilterStr);
    int i = filterText.ReverseFind('\n');
    defExt = filterText.Right(filterText.GetLength() - i - 2);
    filter = filterText.Left(i);
    filter += "|*";
    filter += filterText.Right(filterText.GetLength() - i - 1);
    filter += "|";
    TFormattedString allFilter(AFX_IDS_ALLFILTER);
    filter += allFilter;
    filter += "|*.*||";
    CFileDialog dlg(bOpenFileDialog, defExt, NULL, flags, filter, NULL);
    CString name(pszName);
    int dot = name.ReverseFind('.');
    if (dot != -1 && name.GetLength() - dot <= 4)
        name.Delete(dot + 1, name.GetLength() - dot - 1);
    else
        name += '.';
    name += defExt;
    fileName = name;
    TStringBuffer buffer(fileName, _MAX_PATH);
    dlg.m_ofn.lpstrFile = buffer;
    int response = dlg.DoModal();
    return response == IDOK;
}

// The maps' object factory: the editor's GUI objects. Its one instance
// installs itself as the factory every map creates its objects with.
//
// Evidence: The instance is defined ahead of the constructor: its
// initializer (0x45da96, which calls the constructor) and destructor
// registration precede the constructor's body (0x45dae4). It is a static
// member: its destructor is registered behind a once-only guard
// (0x45daac, guard 0x59fe64), as VC6 registers the destructors of static
// members (TMapDoc's defaults at 0x45ed5b, TGameObject's type map at
// 0x43d2d6), not a plain global's.
class TTheObjectFactory : public TGUIGameObjectFactory {
public:
    TTheObjectFactory();

private:
    static TTheObjectFactory s_theObjectFactory;
};

DATA(0x0059fe68) TTheObjectFactory TTheObjectFactory::s_theObjectFactory;

VA(0x0045dae4, 0x31)
TTheObjectFactory::TTheObjectFactory()
{
    TGameMap::setObjectFactory(this);
}

// The terrain of a map layer as the terrain operations' map, for the
// repaint: it is pointed at a layer for each repaint and changes only the
// tiles' frames.
//
// Evidence: The RTTI lists the abstract map as a private base
// (attributes 9).
class TRepaintMapOp : private TTerrainPlacementOp::TAbstractMap {
public:
    void operator()(TGameMap* pMap, bool bSecondLayer, unsigned int specialTileFrequency)
    {
        _m_pMap = pMap;
        _m_bSecondLayer = bSecondLayer;
        TTerrainPlacementOp::repaintMap(this, specialTileFrequency);
        _m_pMap = NULL;
    }

    virtual void setTileInfo(const TTilePoint& loc, const TTileInfo& tile);
    virtual void setTileNum(const TTilePoint& loc, unsigned int frame);
    virtual TTilePoint getDimensions() const;
    virtual TTileInfo getTileInfo(const TTilePoint& loc) const;
    virtual TTerrainType getTileTerrainType(const TTilePoint& loc) const;
    virtual unsigned int getTileNum(const TTilePoint& loc) const;

private:
    TGameMap* _m_pMap;
    bool _m_bSecondLayer;
};

// The repaint sets only frames; it never sets a whole tile.
//
// Evidence: /OPT:ICF folds this empty body onto the map view's.
void TRepaintMapOp::setTileInfo(const TTilePoint& loc, const TTileInfo& tile)
{
}

// Evidence: This body and getTileTerrainType and getTileNum fold onto the
// map specifications page's adapter (/OPT:ICF).
void TRepaintMapOp::setTileNum(const TTilePoint& loc, unsigned int frame)
{
    TGameMap* pMap = _m_pMap;
    TGameMap::TLayer* pLayer = pMap->getPLayer(_m_bSecondLayer);
    pLayer->getPCell(loc.x(), loc.y())->setTileNum(frame);
}

// Evidence: The river and road maps' identical bodies fold onto this one
// (/OPT:ICF).
VA(0x0045db38, 0x26)
TTilePoint TRepaintMapOp::getDimensions() const
{
    return TTilePoint(_m_pMap->getWidth(), _m_pMap->getHeight());
}

VA(0x0045db5e, 0x67)
TTerrainPlacementOp::TAbstractMap::TTileInfo TRepaintMapOp::getTileInfo(const TTilePoint& loc) const
{
    const TGameMap* pMap = _m_pMap;
    const TGameMap::TLayer& layer = pMap->getLayer(_m_bSecondLayer);
    const TGameMap::TLayer::TCell& cell = layer.getCell(loc.x(), loc.y());
    return TTileInfo(cell.getTerrainType(), cell.getTileNum(),
                     cell.getBHFlipped(), cell.getBVFlipped());
}

TTerrainType TRepaintMapOp::getTileTerrainType(const TTilePoint& loc) const
{
    const TGameMap* pMap = _m_pMap;
    const TGameMap::TLayer& layer = pMap->getLayer(_m_bSecondLayer);
    return layer.getCell(loc.x(), loc.y()).getTerrainType();
}

unsigned int TRepaintMapOp::getTileNum(const TTilePoint& loc) const
{
    const TGameMap* pMap = _m_pMap;
    const TGameMap::TLayer& layer = pMap->getLayer(_m_bSecondLayer);
    return layer.getCell(loc.x(), loc.y()).getTileNum();
}

// The rivers of a map layer as the river operations' map. It keeps the
// extent of the cells it changes for the document's update: the box grows
// over each changed cell, its bottom right corner one past the last cell,
// and reset empties it.
//
//     reset:      top left = (width, height), bottom right = (0, 0)
//     touch 2,1:  top left = (2, 1),          bottom right = (3, 2)
//     touch 4,3:  top left = (2, 1),          bottom right = (5, 4)
//
//         0 1 2 3 4 5
//       0 . . . . . .
//       1 . . # # # .     # the update extent, 3 by 3 at (2, 1)
//       2 . . # # # .
//       3 . . # # # .
//       4 . . . . . .
class TRiverMap : public TRiverOp::TAbstractMap {
public:
    TRiverMap(TGameMap* pMap, bool bSecondLayer) : _m_pMap(pMap), _m_bSecondLayer(bSecondLayer)
    {
        assert(_m_pMap != NULL);
        assert(!_m_bSecondLayer || _m_pMap->isTwoLayer());
        reset();
    }

    virtual void setTileRiverInfo(const TTilePoint& loc, const TTileInfo& tile);
    virtual void setTileRiverType(const TTilePoint& loc, TRiverType type);
    virtual TTilePoint getDimensions() const;
    virtual TTileInfo getTileRiverInfo(const TTilePoint& loc) const;
    virtual TRiverType getTileRiverType(const TTilePoint& loc) const;
    virtual TTerrainType getTileTerrainType(const TTilePoint& loc) const;

    bool getUpdateExtent(TTileExtent* pExtent) const;
    void reset();

protected:
    void _touch(const TTilePoint& loc);

    TGameMap* _m_pMap;
    bool _m_bSecondLayer;
    TTilePoint _m_topLeft;
    TTilePoint _m_bottomRight;
};

// The roads of a map layer as the road operations' map.
class TRoadMap : public TRoadOp::TAbstractMap {
public:
    TRoadMap(TGameMap* pMap, bool bSecondLayer) : _m_pMap(pMap), _m_bSecondLayer(bSecondLayer)
    {
        assert(_m_pMap != NULL);
        assert(!_m_bSecondLayer || _m_pMap->isTwoLayer());
        reset();
    }

    virtual void setTileRoadInfo(const TTilePoint& loc, const TTileInfo& tile);
    virtual void setTileRoadType(const TTilePoint& loc, TRoadType type);
    virtual TTilePoint getDimensions() const;
    virtual TTileInfo getTileRoadInfo(const TTilePoint& loc) const;
    virtual TRoadType getTileRoadType(const TTilePoint& loc) const;
    virtual TTerrainType getTileTerrainType(const TTilePoint& loc) const;

    bool getUpdateExtent(TTileExtent* pExtent) const;
    void reset();

protected:
    void _touch(const TTilePoint& loc);

    TGameMap* _m_pMap;
    bool _m_bSecondLayer;
    TTilePoint _m_topLeft;
    TTilePoint _m_bottomRight;
};

// Evidence: Folds onto the repaint operation's body (/OPT:ICF).
TTilePoint TRiverMap::getDimensions() const
{
    return TTilePoint(_m_pMap->getWidth(), _m_pMap->getHeight());
}

// The cells changed since the last reset, false when none were.
//
// Evidence: The road map's identical body folds onto this one (/OPT:ICF).
VA(0x0045dbe2, 0x41)
bool TRiverMap::getUpdateExtent(TTileExtent* pExtent) const
{
    if (_m_bottomRight.x() > _m_topLeft.x()) {
        assert(_m_bottomRight.y() > _m_topLeft.y());
        *pExtent = TTileExtent(_m_topLeft, _m_bottomRight - _m_topLeft);
        return true;
    }
    return false;
}

VA(0x0045dc23, 0x86)
void TRiverMap::setTileRiverInfo(const TTilePoint& loc, const TTileInfo& tile)
{
    TGameMap::TLayer* pLayer = _m_pMap->getPLayer(_m_bSecondLayer);
    TGameMap::TLayer::TCell* pCell = pLayer->getPCell(loc.x(), loc.y());
    pCell->setRiverType(tile.m_type);
    pCell->setRiverTileNum(tile.m_frame);
    pCell->setBRiverHFlipped(tile.m_flipX);
    pCell->setBRiverVFlipped(tile.m_flipY);
    _touch(loc);
}

VA(0x0045dca9, 0x4b)
void TRiverMap::setTileRiverType(const TTilePoint& loc, TRiverType type)
{
    TGameMap::TLayer* pLayer = _m_pMap->getPLayer(_m_bSecondLayer);
    pLayer->getPCell(loc.x(), loc.y())->setRiverType(type);
    _touch(loc);
}

VA(0x0045dcf4, 0x6a)
TRiverOp::TAbstractMap::TTileInfo TRiverMap::getTileRiverInfo(const TTilePoint& loc) const
{
    const TGameMap* pMap = _m_pMap;
    const TGameMap::TLayer& layer = pMap->getLayer(_m_bSecondLayer);
    const TGameMap::TLayer::TCell& cell = layer.getCell(loc.x(), loc.y());
    TTileInfo tile;
    tile.m_type = static_cast<TRiverType>(cell.getRiverType());
    tile.m_frame = cell.getRiverTileNum();
    tile.m_flipX = cell.getBRiverHFlipped();
    tile.m_flipY = cell.getBRiverVFlipped();
    return tile;
}

VA(0x0045dd5e, 0x34)
TRiverType TRiverMap::getTileRiverType(const TTilePoint& loc) const
{
    const TGameMap* pMap = _m_pMap;
    const TGameMap::TLayer& layer = pMap->getLayer(_m_bSecondLayer);
    return static_cast<TRiverType>(layer.getCell(loc.x(), loc.y()).getRiverType());
}

TTerrainType TRiverMap::getTileTerrainType(const TTilePoint& loc) const
{
    const TGameMap* pMap = _m_pMap;
    const TGameMap::TLayer& layer = pMap->getLayer(_m_bSecondLayer);
    return layer.getCell(loc.x(), loc.y()).getTerrainType();
}

void TRiverMap::reset()
{
    _m_topLeft = TTilePoint(_m_pMap->getWidth(), _m_pMap->getHeight());
    _m_bottomRight = TTilePoint(0, 0);
}

void TRiverMap::_touch(const TTilePoint& loc)
{
    if (loc.x() < _m_topLeft.x())
        _m_topLeft.x(loc.x());
    if (loc.y() < _m_topLeft.y())
        _m_topLeft.y(loc.y());
    if (loc.x() >= _m_bottomRight.x())
        _m_bottomRight.x(loc.x() + 1);
    if (loc.y() >= _m_bottomRight.y())
        _m_bottomRight.y(loc.y() + 1);
}

TTilePoint TRoadMap::getDimensions() const
{
    return TTilePoint(_m_pMap->getWidth(), _m_pMap->getHeight());
}

bool TRoadMap::getUpdateExtent(TTileExtent* pExtent) const
{
    if (_m_bottomRight.x() > _m_topLeft.x()) {
        assert(_m_bottomRight.y() > _m_topLeft.y());
        *pExtent = TTileExtent(_m_topLeft, _m_bottomRight - _m_topLeft);
        return true;
    }
    return false;
}

// Evidence: The river map's identical body folds onto this one (/OPT:ICF).
VA(0x0045ddaf, 0x29)
void TRoadMap::reset()
{
    _m_topLeft = TTilePoint(_m_pMap->getWidth(), _m_pMap->getHeight());
    _m_bottomRight = TTilePoint(0, 0);
}

VA(0x0045ddd8, 0x86)
void TRoadMap::setTileRoadInfo(const TTilePoint& loc, const TTileInfo& tile)
{
    TGameMap::TLayer* pLayer = _m_pMap->getPLayer(_m_bSecondLayer);
    TGameMap::TLayer::TCell* pCell = pLayer->getPCell(loc.x(), loc.y());
    pCell->setRoadType(tile.m_type);
    pCell->setRoadTileNum(tile.m_frame);
    pCell->setBRoadHFlipped(tile.m_flipX);
    pCell->setBRoadVFlipped(tile.m_flipY);
    _touch(loc);
}

VA(0x0045de5e, 0x4d)
void TRoadMap::setTileRoadType(const TTilePoint& loc, TRoadType type)
{
    TGameMap::TLayer* pLayer = _m_pMap->getPLayer(_m_bSecondLayer);
    pLayer->getPCell(loc.x(), loc.y())->setRoadType(type);
    _touch(loc);
}

VA(0x0045deab, 0x6a)
TRoadOp::TAbstractMap::TTileInfo TRoadMap::getTileRoadInfo(const TTilePoint& loc) const
{
    const TGameMap* pMap = _m_pMap;
    const TGameMap::TLayer& layer = pMap->getLayer(_m_bSecondLayer);
    const TGameMap::TLayer::TCell& cell = layer.getCell(loc.x(), loc.y());
    TTileInfo tile;
    tile.m_type = static_cast<TRoadType>(cell.getRoadType());
    tile.m_frame = cell.getRoadTileNum();
    tile.m_flipX = cell.getBRoadHFlipped();
    tile.m_flipY = cell.getBRoadVFlipped();
    return tile;
}

VA(0x0045df15, 0x34)
TRoadType TRoadMap::getTileRoadType(const TTilePoint& loc) const
{
    const TGameMap* pMap = _m_pMap;
    const TGameMap::TLayer& layer = pMap->getLayer(_m_bSecondLayer);
    return static_cast<TRoadType>(layer.getCell(loc.x(), loc.y()).getRoadType());
}

TTerrainType TRoadMap::getTileTerrainType(const TTilePoint& loc) const
{
    const TGameMap* pMap = _m_pMap;
    const TGameMap::TLayer& layer = pMap->getLayer(_m_bSecondLayer);
    return layer.getCell(loc.x(), loc.y()).getTerrainType();
}

// Evidence: The river map's identical body folds onto this one (/OPT:ICF).
VA(0x0045df49, 0x33)
void TRoadMap::_touch(const TTilePoint& loc)
{
    if (loc.x() < _m_topLeft.x())
        _m_topLeft.x(loc.x());
    if (loc.y() < _m_topLeft.y())
        _m_topLeft.y(loc.y());
    if (loc.x() >= _m_bottomRight.x())
        _m_bottomRight.x(loc.x() + 1);
    if (loc.y() >= _m_bottomRight.y())
        _m_bottomRight.y(loc.y() + 1);
}

// A stream buffer as the random map generator's output file.
//
// Evidence: The game's customcampaign.cpp has the same class and the same
// two bodies (0x483f10/0x483f30), but this one stays here: the editor's
// RTTI names it in MapDoc.cpp's anonymous namespace
// (TStreamBufFile@?%...MapDoc.cpp, vtable 0x539918).
class TStreamBufFile : public TAbstractFile {
public:
    TStreamBufFile(std::streambuf* pStreamBuf) : _m_pStreamBuf(pStreamBuf) {}

    virtual unsigned int read(void* data, unsigned int size);
    virtual unsigned int write(const void* data, unsigned int size);

private:
    std::streambuf* _m_pStreamBuf;
};

VA(0x0045df7c, 0x13)
unsigned int TStreamBufFile::read(void* data, unsigned int size)
{
    return _m_pStreamBuf->sgetn(static_cast<char*>(data), size);
}

VA(0x0045df8f, 0x13)
unsigned int TStreamBufFile::write(const void* data, unsigned int size)
{
    return _m_pStreamBuf->sputn(static_cast<const char*>(data), size);
}

// The modeless dialog that shows the random map generator's progress.
//
// Evidence: RTTI names it with the generator's progress sink as its second
// base.
class TMapGenerationProgressDlg : public CDialog, public type_progress_bar {
public:
    enum { IDD = IDD_MAP_GENERATION_PROGRESS };

    TMapGenerationProgressDlg(CWnd* pParent);

    virtual void set_max_value(int totalSteps);
    virtual void increment(int amount);

protected:
    virtual void DoDataExchange(CDataExchange* pDX);
    virtual BOOL OnInitDialog();
    afx_msg void OnDestroy();
    DECLARE_MESSAGE_MAP()

private:
    bool _m_bInitialized;
    CProgressCtrl _m_progressCtrl;
};

VA(0x0045dfa2, 0x6)
BEGIN_MESSAGE_MAP(TMapGenerationProgressDlg, CDialog)
    ON_WM_DESTROY()
END_MESSAGE_MAP()

// Create the dialog, centre it over its parent's client area (or the
// screen) and show it at once.
VA(0x0045dfa8, 0x16c)
TMapGenerationProgressDlg::TMapGenerationProgressDlg(CWnd* pParent)
    : type_progress_bar(1),
      _m_bInitialized(false)
{
    if (!Create(IDD, pParent))
        throw TRuntimeError();
    SetWindowText(kMapGenerationProgressCaptionStr);
    CRect rect;
    if (pParent != NULL) {
        pParent->GetClientRect(&rect);
        pParent->ClientToScreen(&rect);
    } else {
        CSize screenSize(GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN));
        rect = CRect(CPoint(0, 0), screenSize);
    }
    CSize size = rect.Size();
    CRect dlgRect;
    GetWindowRect(&dlgRect);
    CSize dlgSize = dlgRect.Size();
    dlgRect = CRect(CPoint(rect.left + (size.cx - dlgSize.cx) / 2, rect.top + (size.cy - dlgSize.cy) / 2), dlgSize);
    MoveWindow(&dlgRect);
    ShowWindow(SW_SHOW);
    UpdateWindow();
}

VA_COMPGEN(0x0045e114, 0x1c, SCALAR_DELETING_DTOR, TMapGenerationProgressDlg)
VA_COMPGEN(0x0045e130, 0x4c, IMPLICIT_DTOR, TMapGenerationProgressDlg)

VA(0x0045e17c, 0x2a)
void TMapGenerationProgressDlg::set_max_value(int totalSteps)
{
    type_progress_bar::set_max_value(totalSteps);
    if (_m_bInitialized)
        _m_progressCtrl.SetRange32(0, totalSteps);
}

// Advance the bar, kept between 0 and the step count.
VA(0x0045e1a6, 0x4c)
void TMapGenerationProgressDlg::increment(int amount)
{
    m_done = clamp<long>(0, m_done + amount, m_steps);
    if (_m_bInitialized)
        _m_progressCtrl.SetPos(m_done);
}

VA(0x0045e1f2, 0x15)
void TMapGenerationProgressDlg::DoDataExchange(CDataExchange* pDX)
{
    DDX_Control(pDX, IDC_GENERATION_PROGRESS, _m_progressCtrl);
}

VA(0x0045e207, 0x56)
BOOL TMapGenerationProgressDlg::OnInitDialog()
{
    GetDlgItem(IDC_GENERATING_MAP_STATIC)->SetWindowText(kGeneratingMapStr);
    CDialog::OnInitDialog();
    _m_progressCtrl.SetRange32(0, m_steps);
    _m_progressCtrl.SetPos(m_done);
    _m_bInitialized = true;
    return TRUE;
}

VA(0x0045e25d, 0x9)
void TMapGenerationProgressDlg::OnDestroy()
{
    _m_bInitialized = false;
    CDialog::OnDestroy();
}

}  // namespace

VA(0x0045e266, 0xb4)
TMapDoc::TNewMapParams::TNewMapParams(const TNewMapParams& other)
    : m_version(other.m_version),
      m_size(other.m_size),
      m_bTwoLayer(other.m_bTwoLayer)
{
    if (other.m_pRandomMapParams.get() != NULL) {
        m_pRandomMapParams = std::auto_ptr<TRandomMapParams>(new TRandomMapParams(*other.m_pRandomMapParams));
        if (m_pRandomMapParams.get() == NULL)
            throw TAllocationFailure();
    }
}

DATA(0x00539280)
IMPLEMENT_DYNAMIC(TMapDocLoadFailure, CException)
VA_COMPGEN(0x0045e31a, 0x6, RUNTIME_CLASS_GETTER, TMapDocLoadFailure)

class TMapDocInvalidFileVersion : public TMapDocLoadFailure {
    DECLARE_DYNAMIC(TMapDocInvalidFileVersion)

public:
    TMapDocInvalidFileVersion(int version, int expectedVersion)
        : _m_version(version),
          _m_expectedVersion(expectedVersion)
    {
    }

    int getVersion() const { return _m_version; }
    int getExpectedVersion() const { return _m_expectedVersion; }

private:
    int _m_version;
    int _m_expectedVersion;
};

DATA(0x00539298)
IMPLEMENT_DYNAMIC(TMapDocInvalidFileVersion, TMapDocLoadFailure)
VA_COMPGEN(0x0045e320, 0x6, RUNTIME_CLASS_GETTER, TMapDocInvalidFileVersion)

// The terrain placement operation on one map layer: the operation paints
// through the document's map and reports the changed cells in an update.
//
// Evidence: The RTTI lists the abstract map as a private base
// (attributes 9).
class TMapDoc::_TTerrainPlacementOp : private TTerrainPlacementOp::TAbstractMap {
public:
    _TTerrainPlacementOp(TMapDoc* pDoc, bool bSecondLayer, TTerrainType terrainType,
                         unsigned int specialTileFrequency);
    virtual ~_TTerrainPlacementOp();

    void operator()(unsigned int left, unsigned int top, unsigned int width, unsigned int height);

    virtual void setTileInfo(const TTilePoint& loc, const TTileInfo& tile);
    virtual void setTileNum(const TTilePoint& loc, unsigned int frame);
    virtual TTilePoint getDimensions() const;
    virtual TTileInfo getTileInfo(const TTilePoint& loc) const;
    virtual TTerrainType getTileTerrainType(const TTilePoint& loc) const;
    virtual unsigned int getTileNum(const TTilePoint& loc) const;

private:
    void _reset();
    void _touch(const TTilePoint& loc);

    TMapDoc* _m_pDoc;
    TGameMap* _m_pMap;
    bool _m_bSecondLayer;
    std::auto_ptr<TTerrainPlacementOp> _m_pOp;
    TTilePoint _m_topLeft;
    TTilePoint _m_bottomRight;
};

VA(0x0045e326, 0xcc)
TMapDoc::_TTerrainPlacementOp::_TTerrainPlacementOp(TMapDoc* pDoc, bool bSecondLayer,
                                                    TTerrainType terrainType,
                                                    unsigned int specialTileFrequency)
    : _m_pDoc(pDoc),
      _m_pMap(pDoc->_m_pMap),
      _m_bSecondLayer(bSecondLayer)
{
    assert(_m_pMap != NULL);
    assert(!_m_bSecondLayer || _m_pMap->isTwoLayer());
    _m_pOp = std::auto_ptr<TTerrainPlacementOp>(
        new TTerrainPlacementOp(this, terrainType, specialTileFrequency));
    if (_m_pOp.get() == NULL)
        throw TAllocationFailure();
    _reset();
}

VA(0x0045e416, 0x29)
void TMapDoc::_TTerrainPlacementOp::_reset()
{
    _m_topLeft = TTilePoint(_m_pMap->getWidth(), _m_pMap->getHeight());
    _m_bottomRight = TTilePoint(0, 0);
}

// Destroying the operation finishes the painting (it repairs the edges of
// the last terrain), so the views get one last update.
VA(0x0045e45b, 0x90)
TMapDoc::_TTerrainPlacementOp::~_TTerrainPlacementOp()
{
    delete _m_pOp.release();
    if (_m_bottomRight.x() > _m_topLeft.x()) {
        assert(_m_bottomRight.y() > _m_topLeft.y());
        _m_pDoc->onTerrainUpdated(_m_bSecondLayer, _m_topLeft.x(), _m_topLeft.y(),
                                   _m_bottomRight.x() - _m_topLeft.x(),
                                   _m_bottomRight.y() - _m_topLeft.y());
    }
}

// Paint a rectangle and send the views the cells that changed.
VA(0x0045e4eb, 0x57)
void TMapDoc::_TTerrainPlacementOp::operator()(unsigned int left, unsigned int top,
                                               unsigned int width, unsigned int height)
{
    (*_m_pOp)(left, top, width, height);
    if (_m_bottomRight.x() > _m_topLeft.x()) {
        _m_pDoc->onTerrainUpdated(_m_bSecondLayer, _m_topLeft.x(), _m_topLeft.y(),
                                   _m_bottomRight.x() - _m_topLeft.x(),
                                   _m_bottomRight.y() - _m_topLeft.y());
        _reset();
    }
}

// A cell whose terrain type changes is reported to the document, which
// drops what the new terrain does not allow.
VA(0x0045e542, 0xa1)
void TMapDoc::_TTerrainPlacementOp::setTileInfo(const TTilePoint& loc, const TTileInfo& tile)
{
    _touch(loc);
    TGameMap::TLayer* pLayer = _m_pMap->getPLayer(_m_bSecondLayer);
    TGameMap::TLayer::TCell* pCell = pLayer->getPCell(loc.x(), loc.y());
    TTerrainType oldType = pCell->getTerrainType();
    pCell->setTerrainType(tile.m_terrain);
    pCell->setTileNum(tile.m_frame);
    pCell->setBHFlipped(tile.m_flipX);
    pCell->setBVFlipped(tile.m_flipY);
    if (tile.m_terrain != oldType)
        _m_pDoc->onTerrainTypeChanged(_m_bSecondLayer, loc.x(), loc.y(), oldType);
}

VA(0x0045e5e3, 0x33)
void TMapDoc::_TTerrainPlacementOp::_touch(const TTilePoint& loc)
{
    if (loc.x() < _m_topLeft.x())
        _m_topLeft.x(loc.x());
    if (loc.y() < _m_topLeft.y())
        _m_topLeft.y(loc.y());
    if (loc.x() >= _m_bottomRight.x())
        _m_bottomRight.x(loc.x() + 1);
    if (loc.y() >= _m_bottomRight.y())
        _m_bottomRight.y(loc.y() + 1);
}

VA(0x0045e616, 0x4a)
void TMapDoc::_TTerrainPlacementOp::setTileNum(const TTilePoint& loc, unsigned int frame)
{
    _touch(loc);
    TGameMap::TLayer* pLayer = _m_pMap->getPLayer(_m_bSecondLayer);
    pLayer->getPCell(loc.x(), loc.y())->setTileNum(frame);
}

VA(0x0045e660, 0x26)
TTilePoint TMapDoc::_TTerrainPlacementOp::getDimensions() const
{
    return TTilePoint(_m_pMap->getWidth(), _m_pMap->getHeight());
}

VA(0x0045e686, 0x67)
TTerrainPlacementOp::TAbstractMap::TTileInfo TMapDoc::_TTerrainPlacementOp::getTileInfo(const TTilePoint& loc) const
{
    const TGameMap* pMap = _m_pMap;
    const TGameMap::TLayer& layer = pMap->getLayer(_m_bSecondLayer);
    const TGameMap::TLayer::TCell& cell = layer.getCell(loc.x(), loc.y());
    return TTileInfo(cell.getTerrainType(), cell.getTileNum(),
                     cell.getBHFlipped(), cell.getBVFlipped());
}

VA(0x0045e6ed, 0x31)
TTerrainType TMapDoc::_TTerrainPlacementOp::getTileTerrainType(const TTilePoint& loc) const
{
    const TGameMap* pMap = _m_pMap;
    const TGameMap::TLayer& layer = pMap->getLayer(_m_bSecondLayer);
    return layer.getCell(loc.x(), loc.y()).getTerrainType();
}

VA(0x0045e71e, 0x34)
unsigned int TMapDoc::_TTerrainPlacementOp::getTileNum(const TTilePoint& loc) const
{
    const TGameMap* pMap = _m_pMap;
    const TGameMap::TLayer& layer = pMap->getLayer(_m_bSecondLayer);
    return layer.getCell(loc.x(), loc.y()).getTileNum();
}

// A river placement operation on one map layer, drawing from a starting
// cell to each next one. Starting it can already change cells, so the
// constructor sends an update too.
//
// Evidence: The RTTI lists TRiverMap as a private base (attributes 9).
class TMapDoc::_TRiverPlacementOp : private TRiverMap {
public:
    _TRiverPlacementOp(TMapDoc* pDoc, bool bSecondLayer, TRiverType riverType, const TTilePoint& start);

    void operator()(const TTilePoint& loc);

private:
    TMapDoc* _m_pDoc;
    std::auto_ptr<TRiverPlacementOp> _m_pOp;
};

VA(0x0045e752, 0xe7)
TMapDoc::_TRiverPlacementOp::_TRiverPlacementOp(TMapDoc* pDoc, bool bSecondLayer, TRiverType riverType,
                                                const TTilePoint& start)
    : TRiverMap(pDoc->_m_pMap, bSecondLayer),
      _m_pDoc(pDoc),
      _m_pOp(new TRiverPlacementOp(this, riverType, start))
{
    if (_m_pOp.get() == NULL)
        throw TAllocationFailure();
    TTileExtent extent;
    if (getUpdateExtent(&extent)) {
        _m_pDoc->onRiversUpdated(_m_bSecondLayer, extent.left(), extent.top(), extent.width(),
                                  extent.height());
        reset();
    }
}

VA(0x0045e885, 0x53)
void TMapDoc::_TRiverPlacementOp::operator()(const TTilePoint& loc)
{
    (*_m_pOp)(loc);
    TTileExtent extent;
    if (getUpdateExtent(&extent)) {
        _m_pDoc->onRiversUpdated(_m_bSecondLayer, extent.left(), extent.top(), extent.width(),
                                  extent.height());
        reset();
    }
}

// A river erase operation on one map layer.
//
// Evidence: The RTTI lists TRiverMap as a private base (attributes 9).
class TMapDoc::_TRiverEraseOp : private TRiverMap {
public:
    _TRiverEraseOp(TMapDoc* pDoc, bool bSecondLayer);

    void operator()(unsigned int left, unsigned int top, unsigned int width, unsigned int height);

private:
    TMapDoc* _m_pDoc;
    std::auto_ptr<TRiverEraseOp> _m_pOp;
};

VA(0x0045e8d8, 0xaa)
TMapDoc::_TRiverEraseOp::_TRiverEraseOp(TMapDoc* pDoc, bool bSecondLayer)
    : TRiverMap(pDoc->_m_pMap, bSecondLayer),
      _m_pDoc(pDoc),
      _m_pOp(new TRiverEraseOp(this))
{
    if (_m_pOp.get() == NULL)
        throw TAllocationFailure();
}

VA(0x0045e9ce, 0x5c)
void TMapDoc::_TRiverEraseOp::operator()(unsigned int left, unsigned int top, unsigned int width,
                                         unsigned int height)
{
    (*_m_pOp)(left, top, width, height);
    TTileExtent extent;
    if (getUpdateExtent(&extent)) {
        _m_pDoc->onRiversUpdated(_m_bSecondLayer, extent.left(), extent.top(), extent.width(),
                                  extent.height());
        reset();
    }
}

// A road placement operation on one map layer, as the river one.
//
// Evidence: The RTTI lists TRoadMap as a private base (attributes 9).
class TMapDoc::_TRoadPlacementOp : private TRoadMap {
public:
    _TRoadPlacementOp(TMapDoc* pDoc, bool bSecondLayer, TRoadType roadType, const TTilePoint& start);

    void operator()(const TTilePoint& loc);

private:
    TMapDoc* _m_pDoc;
    std::auto_ptr<TRoadPlacementOp> _m_pOp;
};

VA(0x0045ea2a, 0xe7)
TMapDoc::_TRoadPlacementOp::_TRoadPlacementOp(TMapDoc* pDoc, bool bSecondLayer, TRoadType roadType,
                                              const TTilePoint& start)
    : TRoadMap(pDoc->_m_pMap, bSecondLayer),
      _m_pDoc(pDoc),
      _m_pOp(new TRoadPlacementOp(this, roadType, start))
{
    if (_m_pOp.get() == NULL)
        throw TAllocationFailure();
    TTileExtent extent;
    if (getUpdateExtent(&extent)) {
        _m_pDoc->onRoadsUpdated(_m_bSecondLayer, extent.left(), extent.top(), extent.width(),
                                 extent.height());
        reset();
    }
}

VA(0x0045eb5d, 0x53)
void TMapDoc::_TRoadPlacementOp::operator()(const TTilePoint& loc)
{
    (*_m_pOp)(loc);
    TTileExtent extent;
    if (getUpdateExtent(&extent)) {
        _m_pDoc->onRoadsUpdated(_m_bSecondLayer, extent.left(), extent.top(), extent.width(),
                                 extent.height());
        reset();
    }
}

// A road erase operation on one map layer.
//
// Evidence: The RTTI lists TRoadMap as a private base (attributes 9).
class TMapDoc::_TRoadEraseOp : private TRoadMap {
public:
    _TRoadEraseOp(TMapDoc* pDoc, bool bSecondLayer);

    void operator()(unsigned int left, unsigned int top, unsigned int width, unsigned int height);

private:
    TMapDoc* _m_pDoc;
    std::auto_ptr<TRoadEraseOp> _m_pOp;
};

VA(0x0045ebb0, 0xaa)
TMapDoc::_TRoadEraseOp::_TRoadEraseOp(TMapDoc* pDoc, bool bSecondLayer)
    : TRoadMap(pDoc->_m_pMap, bSecondLayer),
      _m_pDoc(pDoc),
      _m_pOp(new TRoadEraseOp(this))
{
    if (_m_pOp.get() == NULL)
        throw TAllocationFailure();
}

VA(0x0045eca6, 0x5c)
void TMapDoc::_TRoadEraseOp::operator()(unsigned int left, unsigned int top, unsigned int width,
                                        unsigned int height)
{
    (*_m_pOp)(left, top, width, height);
    TTileExtent extent;
    if (getUpdateExtent(&extent)) {
        _m_pDoc->onRoadsUpdated(_m_bSecondLayer, extent.left(), extent.top(), extent.width(),
                                 extent.height());
        reset();
    }
}

// By default a new map is a Shadow of Death map, medium (72 by 72), with
// an underground level, and not random.
DATA(0x0059fe50) const TMapDoc::TNewMapParams TMapDoc::s_kDefaultNewMapParams(
    GAME_VERSION_SOD, TGameMap::TSize(MAP_SIZE_MEDIUM), true, std::auto_ptr<TMapDoc::TRandomMapParams>());
VA_COMPGEN(0x0045ed13, 0x22, STATIC_CTOR, TMapDoc::s_kDefaultNewMapParams)

// Evidence: VC6 guards the const static's destructor registration.
DATA_COMPGEN_GUARD(0x0059fe48, defaultNewMapParamsGuard, TMapDoc::s_kDefaultNewMapParams)
VA_COMPGEN(0x0045ed5b, 0x1b, STATIC_DTOR, TMapDoc::s_kDefaultNewMapParams)

VA(0x0045ed86, 0x35)
IMPLEMENT_DYNCREATE(TMapDoc, CDocument)
VA_COMPGEN(0x0045edbb, 0x6, RUNTIME_CLASS_GETTER, TMapDoc)

VA(0x0045edc1, 0x6)
BEGIN_MESSAGE_MAP(TMapDoc, CDocument)
    ON_COMMAND(ID_FILE_EXPORT_TEXT, OnFileExportText)
    ON_COMMAND(ID_FILE_IMPORT_TEXT, OnFileImportText)
    ON_COMMAND(ID_FILE_BATCH_CONVERT, OnFileBatchConvert)
    ON_COMMAND(ID_TOOLS_REPAINT_MAP, OnToolsRepaintMap)
END_MESSAGE_MAP()

// The autosave interval in minutes (0: no autosave), and how often painted
// terrain uses its special tiles (0 to 8).
//
// Evidence: The interval is initialized explicitly: .bss holds it behind
// the object's other uninitialized data, where explicit zeros go
// (docs/vc6/data-layout.md).
DATA(0x0059fea8) unsigned int TMapDoc::_s_autosaveInterval = 0;
DATA(0x0058b910) unsigned int TMapDoc::_s_specialTileFrequency = SOptions::kDefaultSpecialTileFrequency;

// Let every open document autosave if its time has come.
VA(0x0045edc7, 0x2f)
void TMapDoc::autosaveAll()
{
    std::for_each(allMapDocs.begin(), allMapDocs.end(), std::mem_fun(&TMapDoc::_autosave));
}

VA(0x0045edf6, 0xa)
void TMapDoc::setAutosaveInterval(unsigned int interval)
{
    _s_autosaveInterval = interval;
}

VA(0x0045ee00, 0xa)
void TMapDoc::setSpecialTileFrequency(unsigned int newFrequency)
{
    assert(newFrequency <= TTerrainPlacementOp::s_kMaxSpecialTileFrequency);
    _s_specialTileFrequency = newFrequency;
}

namespace {

// The autosave file: "autosave" with the document type's extension, in
// the temporary directory (the current directory when there is none).
VA(0x0045ee0a, 0xf9)
CString getAutosavePathName(CDocTemplate* pTemplate)
{
    CString ext;
    pTemplate->GetDocString(ext, CDocTemplate::filterExt);
    CString systemTempDirectory;
    DWORD length = GetTempPath(_MAX_PATH, systemTempDirectory.GetBuffer(_MAX_PATH));
    systemTempDirectory.ReleaseBuffer();
    if (length == 0)
        return CString("autosave") + ext;
    return systemTempDirectory + CString("autosave") + ext;
}

// The name of the mutex an editor holds while it owns the autosave file:
// the file's path in lower case, with forward slashes, and " mutex".
VA(0x0045ef03, 0x66)
CString getAutosaveMutexName(const CString& pathName)
{
    CString name = pathName + " mutex";
    name.Replace('\\', '/');
    name.MakeLower();
    return name;
}

}  // namespace

// Wait for the autosave mutex or for the document to close; the document
// owns the autosave file while the thread holds the mutex, which it does
// until the document closes. Only one document at a time, in any editor,
// owns the autosave file.
VA(0x0045ef69, 0x7b)
UINT TMapDoc::_autosaveThreadProc(LPVOID pParam)
{
    TMapDoc* pDoc = static_cast<TMapDoc*>(pParam);
    CSyncObject* apObjects[2] = { &pDoc->_m_autosaveMutex, &pDoc->_m_closeEvent };
    CMultiLock lock(apObjects, 2, FALSE);
    DWORD result = lock.Lock(INFINITE, FALSE, 0);
    if (result != WAIT_OBJECT_0 + 1) {
        pDoc->_m_bOwnsAutosave = true;
        pDoc->_m_closeEvent.Lock(INFINITE);
        pDoc->_m_bOwnsAutosave = false;
    }
    return 0;
}

// Only for MFC's dynamic creation.
VA(0x0045efe4, 0x98)
TMapDoc::TMapDoc()
{
}

VA_COMPGEN(0x0045f08a, 0x1c, SCALAR_DELETING_DTOR, TMapDoc)

// Start the autosave thread and list the document for autosaveAll. The
// document starts with no map and nothing saved in the undo queue.
VA(0x0045f0a6, 0x176)
TMapDoc::TMapDoc(CDocTemplate* pTemplate)
    : _m_pMap(NULL),
      _m_revision(0),
      _m_lastRevision(0),
      _m_currentIndex(0),
      _m_savedIndex(s_kMaxUndoQueueSize),
      _m_bPromptForNewMapParams(false),
      _m_newMapParams(s_kDefaultNewMapParams),
      _m_bOfferAutosave(true),
      _m_bCreatingMap(false),
      _m_pTerrainPlacementOp(NULL),
      _m_pRiverPlacementOp(NULL),
      _m_pRiverEraseOp(NULL),
      _m_pRoadPlacementOp(NULL),
      _m_pRoadEraseOp(NULL),
      _m_bEraseUnderground(false),
      _m_bOwnsAutosave(false),
      _m_autosavePathName(getAutosavePathName(pTemplate)),
      _m_autosaveMutex(FALSE, getAutosaveMutexName(_m_autosavePathName)),
      _m_autosaveThread(_autosaveThreadProc, this),
      _m_closeEvent(FALSE, TRUE),
      _m_lastSaveTime(GetTickCount())
{
    _m_autosaveThread.m_bAutoDelete = FALSE;
    if (!_m_autosaveThread.CreateThread())
        throw TRuntimeError();
    allMapDocs.insert(this);
}

// Delete the autosave file if this document owns it, then end the
// autosave thread, which lets the mutex go.
VA(0x0045f21c, 0x10d)
TMapDoc::~TMapDoc()
{
    assert(_m_pMap == NULL);
    assert(_m_pTerrainPlacementOp == NULL);
    assert(_m_pRiverPlacementOp == NULL);
    assert(_m_pRiverEraseOp == NULL);
    assert(_m_pRoadPlacementOp == NULL);
    assert(_m_pRoadEraseOp == NULL);
    allMapDocs.erase(this);
    if (_m_bOwnsAutosave) {
        try {
            CFile::Remove(_m_autosavePathName);
        } catch (CFileException* e) {
            e->Delete();
        }
    }
    _m_closeEvent.SetEvent();
    WaitForSingleObject(_m_autosaveThread.m_hThread, INFINITE);
}

// A document offers once, on its first new map, to recover the autosaved
// map, when it owns the autosave file and one exists. Otherwise the new
// map is a random map when one was asked for and could be made, else an
// empty map of all water, with all rock underground. The painting
// operations' updates are held back while the map is made.
//
// Retail bug: the recovered map does not count as modified. Closing it asks
// nothing and deletes the autosave file, the only one that has the map.
VA(0x0045f329, 0x204)
BOOL TMapDoc::OnNewDocument()
{
    if (_m_bOfferAutosave) {
        _m_bOfferAutosave = false;
        if (_m_bOwnsAutosave) {
            WIN32_FIND_DATA findData;
            HANDLE hFind = FindFirstFile(_m_autosavePathName, &findData);
            if (hFind != INVALID_HANDLE_VALUE) {
                FindClose(hFind);
                if (AfxMessageBox(kRecoverAutosavedMapStr, MB_YESNO | MB_ICONQUESTION) == IDYES)
                    return OnOpenDocument(_m_autosavePathName);
            }
        }
    }
    CWaitCursor waitCursor;
    if (!CDocument::OnNewDocument())
        return FALSE;
    _m_bCreatingMap = true;
    _m_lastSaveTime = GetTickCount();
    if (_m_newMapParams.m_pRandomMapParams.get() == NULL || !_generateRandomMap()) {
        _m_pMap = new TGameMap(this, _m_newMapParams.m_version, _m_newMapParams.m_size, _m_newMapParams.m_bTwoLayer);
        if (_m_pMap == NULL)
            throw TAllocationFailure();
        _m_revision = 0;
        _m_lastRevision = 1;
        {
            _TTerrainPlacementOp op(this, false, eTerrainWater, _s_specialTileFrequency);
            op(0, 0, _m_pMap->getWidth(), _m_pMap->getHeight());
        }
        if (_m_pMap->isTwoLayer()) {
            _TTerrainPlacementOp op(this, true, eTerrainRock, _s_specialTileFrequency);
            op(0, 0, _m_pMap->getWidth(), _m_pMap->getHeight());
        }
    }
    _m_newMapParams = s_kDefaultNewMapParams;
    _m_bCreatingMap = false;
    return TRUE;
}

// The new-map parameters' implicit assignment, which setNewMapParams uses.
VA_COMPGEN(0x0045f52d, 0x29, IMPLICIT_COPY_ASSIGN, TNewMapParams)

// A map file is one gzip stream:
//
//     long   format version: 14 Restoration of Erathia, 21 Armageddon's
//            Blade, 28 Shadow of Death (akMapFileVersion)
//     ...    the map
//
// A file that cannot be read throws TMapDocLoadFailure, one of an unknown
// version TMapDocInvalidFileVersion.
VA(0x0045f556, 0x168)
void TMapDoc::Serialize(CArchive& ar)
{
    assert(_m_pTerrainPlacementOp == NULL);
    assert(_m_pRiverPlacementOp == NULL);
    assert(_m_pRiverEraseOp == NULL);
    assert(_m_pRoadPlacementOp == NULL);
    assert(_m_pRoadEraseOp == NULL);
    TMFCFileBuf buf(ar.GetFile());
    if (ar.IsStoring()) {
        TGzDeflateBuf deflateBuf(&buf);
        TRawOStream stream(&deflateBuf);
        long version = akMapFileVersion[_m_pMap->getVersion()];
        stream << version;
        _m_pMap->save(&deflateBuf);
    } else {
        assert(_m_pMap == NULL);
        try {
            TGzInflateBuf inflateBuf(&buf);
            _m_pMap = _readMap(&inflateBuf).release();
        } catch (const exception&) {
            throw new TMapDocLoadFailure;
        }
        if (_m_pMap == NULL)
            throw TAllocationFailure();
        _m_revision = 0;
        _m_lastRevision = 1;
    }
}

// Tell the views the map is going, delete it and empty the undo queue.
VA(0x0045f6db, 0x7d)
void TMapDoc::DeleteContents()
{
    assert(_m_pTerrainPlacementOp == NULL);
    assert(_m_pRiverPlacementOp == NULL);
    assert(_m_pRiverEraseOp == NULL);
    assert(_m_pRoadPlacementOp == NULL);
    assert(_m_pRoadEraseOp == NULL);
    if (_m_pMap != NULL) {
        TNotification notification;
        notification.m_type = TNotification::eClear;
        UpdateAllViews(NULL, (LPARAM)&notification);
        delete _m_pMap;
        _m_pMap = NULL;
    }
    _m_undoQueue.clear();
    _m_currentIndex = 0;
    _m_savedIndex = s_kMaxUndoQueueSize;
    CDocument::DeleteContents();
}

VA(0x0045f758, 0x23)
BOOL TMapDoc::OnOpenDocument(LPCTSTR lpszPathName)
{
    assert(_m_pTerrainPlacementOp == NULL);
    assert(_m_pRiverPlacementOp == NULL);
    assert(_m_pRiverEraseOp == NULL);
    assert(_m_pRoadPlacementOp == NULL);
    assert(_m_pRoadEraseOp == NULL);
    if (!CDocument::OnOpenDocument(lpszPathName))
        return FALSE;
    _m_lastSaveTime = GetTickCount();
    return TRUE;
}

VA(0x0045f77b, 0x23)
BOOL TMapDoc::OnSaveDocument(LPCTSTR lpszPathName)
{
    if (!CDocument::OnSaveDocument(lpszPathName))
        return FALSE;
    _m_lastSaveTime = GetTickCount();
    return TRUE;
}

// Swap the map with the newest one undo can restore. The document is
// unmodified again when the map swapped in is the saved one; when the
// saved map is swapped out, the saved index records where it went.
VA(0x0045f79e, 0xc0)
void TMapDoc::undo()
{
    assert(canUndo());
    assert(_m_pMap != NULL);
    assert(_m_undoQueue.size() <= kMaxUndoQueueSize);
    assert(_m_currentIndex <= _m_undoQueue.size());
    assert(_m_pTerrainPlacementOp == NULL);
    assert(_m_pRiverPlacementOp == NULL);
    assert(_m_pRiverEraseOp == NULL);
    assert(_m_pRoadPlacementOp == NULL);
    assert(_m_pRoadEraseOp == NULL);
    --_m_currentIndex;
    std::swap(*_m_pMap, _m_undoQueue[_m_currentIndex].second);
    std::swap(_m_revision, _m_undoQueue[_m_currentIndex].first);
    if (!IsModified()) {
        _m_savedIndex = _m_currentIndex;
        SetModifiedFlag(TRUE);
    } else if (_m_savedIndex == _m_currentIndex) {
        _m_savedIndex = s_kMaxUndoQueueSize;
        SetModifiedFlag(FALSE);
    }
    TNotification notification;
    notification.m_type = TNotification::eUndo;
    notification.m_revision = _m_revision;
    UpdateAllViews(NULL, (LPARAM)&notification);
}

// Swap the map with the oldest one redo can restore, as undo does.
VA(0x0045f85e, 0xbf)
void TMapDoc::redo()
{
    assert(canRedo());
    assert(_m_pMap != NULL);
    assert(_m_undoQueue.size() <= kMaxUndoQueueSize);
    assert(_m_pTerrainPlacementOp == NULL);
    assert(_m_pRiverPlacementOp == NULL);
    assert(_m_pRiverEraseOp == NULL);
    assert(_m_pRoadPlacementOp == NULL);
    assert(_m_pRoadEraseOp == NULL);
    std::swap(*_m_pMap, _m_undoQueue[_m_currentIndex].second);
    std::swap(_m_revision, _m_undoQueue[_m_currentIndex].first);
    if (!IsModified()) {
        _m_savedIndex = _m_currentIndex;
        SetModifiedFlag(TRUE);
    } else if (_m_savedIndex == _m_currentIndex) {
        _m_savedIndex = s_kMaxUndoQueueSize;
        SetModifiedFlag(FALSE);
    }
    ++_m_currentIndex;
    TNotification notification;
    notification.m_type = TNotification::eRedo;
    notification.m_revision = _m_revision;
    UpdateAllViews(NULL, (LPARAM)&notification);
}

// Keep a copy of the map, with its revision, where undo finds it, and give
// the map a new revision. The maps redo could have restored are dropped
// first, then the oldest map when the queue is full; the views hear of
// each map dropped.
//
//     the undo queue, oldest first, at most 32 maps
//
//        [0]   [1]   [2] | [3]   [4]
//         undo maps      |  redo maps
//                        ^ current index 3
//
//     backup: drop [3] and [4], append the map as [3], current 4
//     undo:   current 2, swap the map with [2]
//     redo:   swap the map with [3], current 4
//
// The saved index is where the saved map is in the queue, 32 when it is
// in none.
VA(0x0045f91d, 0x14b)
void TMapDoc::backupMap()
{
    assert(_m_pMap != NULL);
    assert(_m_undoQueue.size() <= kMaxUndoQueueSize);
    assert(_m_currentIndex <= _m_undoQueue.size());
    assert(_m_pTerrainPlacementOp == NULL);
    assert(_m_pRiverPlacementOp == NULL);
    assert(_m_pRiverEraseOp == NULL);
    assert(_m_pRoadPlacementOp == NULL);
    assert(_m_pRoadEraseOp == NULL);
    while (_m_undoQueue.size() > _m_currentIndex) {
        TNotification notification;
        notification.m_type = TNotification::eDiscardBackup;
        notification.m_revision = (_m_undoQueue.end() - 1)->first;
        UpdateAllViews(NULL, (LPARAM)&notification);
        _m_undoQueue.pop_back();
        if (_m_savedIndex >= _m_undoQueue.size())
            _m_savedIndex = s_kMaxUndoQueueSize;
    }
    if (_m_undoQueue.size() == s_kMaxUndoQueueSize) {
        TNotification notification;
        notification.m_type = TNotification::eDiscardBackup;
        notification.m_revision = _m_undoQueue.begin()->first;
        UpdateAllViews(NULL, (LPARAM)&notification);
        _m_undoQueue.pop_front();
        --_m_currentIndex;
        if (_m_savedIndex == 0)
            _m_savedIndex = s_kMaxUndoQueueSize;
        else if (_m_savedIndex < s_kMaxUndoQueueSize)
            --_m_savedIndex;
    }
    if (!IsModified())
        _m_savedIndex = _m_currentIndex;
    _m_undoQueue.push_back(std::make_pair(_m_revision, *_m_pMap));
    ++_m_currentIndex;
    _m_revision = ++_m_lastRevision;
    TNotification notification;
    notification.m_type = TNotification::eBackup;
    notification.m_revision = _m_revision;
    UpdateAllViews(NULL, (LPARAM)&notification);
}

// The object operations change the map and send the views the cells the
// object covers.
VA(0x0045fa70, 0x75)
TMapLayerObjectID TMapDoc::placeObject(bool bSecondLayer, std::auto_ptr<TGameObject> pObj, const TTilePoint& loc)
{
    assert(_m_pMap != NULL);
    assert(!bSecondLayer || _m_pMap->isTwoLayer());
    TTileExtent extent;
    TMapLayerObjectID objID = _m_pMap->placeObject(bSecondLayer, pObj, loc, &extent);
    if (objID != TGameMap::TLayer::s_kInvalidObjID)
        _sendUpdate(bSecondLayer, extent.left(), extent.top(), extent.width(), extent.height());
    return objID;
}

VA(0x0045fae5, 0x36)
void TMapDoc::removeObject(bool bSecondLayer, unsigned int objID)
{
    assert(_m_pMap != NULL);
    assert(!bSecondLayer || _m_pMap->isTwoLayer());
    TTileExtent extent;
    _m_pMap->removeObject(bSecondLayer, objID, &extent);
    _sendUpdate(bSecondLayer, extent.left(), extent.top(), extent.width(), extent.height());
}

VA(0x0045fb1b, 0x36)
void TMapDoc::floatObject(bool bSecondLayer, unsigned int objID)
{
    assert(_m_pMap != NULL);
    assert(!bSecondLayer || _m_pMap->isTwoLayer());
    TTileExtent extent;
    _m_pMap->floatObject(bSecondLayer, objID, &extent);
    _sendUpdate(bSecondLayer, extent.left(), extent.top(), extent.width(), extent.height());
}

VA(0x0045fb51, 0x39)
void TMapDoc::unfloatObject(bool bSecondLayer, unsigned int x, unsigned int y)
{
    assert(_m_pMap != NULL);
    assert(!bSecondLayer || _m_pMap->isTwoLayer());
    TTileExtent extent;
    _m_pMap->unfloatObject(bSecondLayer, x, y, &extent);
    _sendUpdate(bSecondLayer, extent.left(), extent.top(), extent.width(), extent.height());
}

VA(0x0045fb8a, 0x50)
void TMapDoc::onObjectPropertiesChanged(bool bSecondLayer, unsigned int objID)
{
    assert(_m_pMap != NULL);
    assert(!bSecondLayer || _m_pMap->isTwoLayer());
    TGameMap::TLayer* pLayer = _m_pMap->getPLayer(bSecondLayer);
    TTileExtent extent = pLayer->getObjectExtent(objID);
    _sendUpdate(bSecondLayer, extent.left(), extent.top(), extent.width(), extent.height());
}

// Each operation backs up the map for undo when it starts. Its brush then
// calls the operation for each rectangle or cell until it ends.
VA(0x0045fbda, 0x7f)
void TMapDoc::startTerrainPlacementOp(bool bSecondLayer, TTerrainType terrainType)
{
    assert(_m_pMap != NULL);
    assert(_m_pTerrainPlacementOp == NULL);
    assert(!bSecondLayer || _m_pMap->isTwoLayer());
    backupMap();
    _m_pTerrainPlacementOp = new _TTerrainPlacementOp(this, bSecondLayer, terrainType,
                                                      _s_specialTileFrequency);
    if (_m_pTerrainPlacementOp == NULL)
        throw TAllocationFailure();
}

VA(0x0045fc59, 0x1c)
void TMapDoc::endTerrainPlacementOp()
{
    assert(_m_pMap != NULL);
    assert(_m_pTerrainPlacementOp != NULL);
    delete _m_pTerrainPlacementOp;
    _m_pTerrainPlacementOp = NULL;
}

VA(0x0045fc75, 0x1e)
void TMapDoc::terrainFill(unsigned int left, unsigned int top, unsigned int width, unsigned int height)
{
    assert(_m_pMap != NULL);
    assert(_m_pTerrainPlacementOp != NULL);
    (*_m_pTerrainPlacementOp)(left, top, width, height);
}

VA(0x0045fc93, 0x89)
void TMapDoc::startRiverPlacementOp(bool bSecondLayer, TRiverType riverType, unsigned int x, unsigned int y)
{
    assert(_m_pMap != NULL);
    assert(_m_pRiverPlacementOp == NULL);
    assert(!bSecondLayer || _m_pMap->isTwoLayer());
    backupMap();
    _m_pRiverPlacementOp = new _TRiverPlacementOp(this, bSecondLayer, riverType, TTilePoint(x, y));
    if (_m_pRiverPlacementOp == NULL)
        throw TAllocationFailure();
}

VA(0x0045fd1c, 0x1c)
void TMapDoc::endRiverPlacementOp()
{
    assert(_m_pMap != NULL);
    assert(_m_pRiverPlacementOp != NULL);
    delete _m_pRiverPlacementOp;
    _m_pRiverPlacementOp = NULL;
}

VA(0x0045fd38, 0x24)
void TMapDoc::placeRiver(unsigned int x, unsigned int y)
{
    assert(_m_pMap != NULL);
    assert(_m_pRiverPlacementOp != NULL);
    (*_m_pRiverPlacementOp)(TTilePoint(x, y));
}

VA(0x0045fd5c, 0x89)
void TMapDoc::startRoadPlacementOp(bool bSecondLayer, TRoadType roadType, unsigned int x, unsigned int y)
{
    assert(_m_pMap != NULL);
    assert(_m_pRoadPlacementOp == NULL);
    assert(!bSecondLayer || _m_pMap->isTwoLayer());
    backupMap();
    _m_pRoadPlacementOp = new _TRoadPlacementOp(this, bSecondLayer, roadType, TTilePoint(x, y));
    if (_m_pRoadPlacementOp == NULL)
        throw TAllocationFailure();
}

VA(0x0045fde5, 0x1c)
void TMapDoc::endRoadPlacementOp()
{
    assert(_m_pMap != NULL);
    assert(_m_pRoadPlacementOp != NULL);
    delete _m_pRoadPlacementOp;
    _m_pRoadPlacementOp = NULL;
}

VA(0x0045fe01, 0x24)
void TMapDoc::placeRoad(unsigned int x, unsigned int y)
{
    assert(_m_pMap != NULL);
    assert(_m_pRoadPlacementOp != NULL);
    (*_m_pRoadPlacementOp)(TTilePoint(x, y));
}

// Erasing clears the rivers, the roads and the objects of a rectangle. If
// the road operation cannot be made, the river one is dropped again.
VA(0x0045fe25, 0x103)
void TMapDoc::startEraseOp(bool bSecondLayer)
{
    assert(_m_pMap != NULL);
    assert(_m_pRiverEraseOp == NULL);
    assert(_m_pRoadEraseOp == NULL);
    assert(!bSecondLayer || _m_pMap->isTwoLayer());
    backupMap();
    _m_bEraseUnderground = bSecondLayer;
    _m_pRiverEraseOp = new _TRiverEraseOp(this, bSecondLayer);
    if (_m_pRiverEraseOp == NULL)
        throw TAllocationFailure();
    try {
        _m_pRoadEraseOp = new _TRoadEraseOp(this, bSecondLayer);
        if (_m_pRoadEraseOp == NULL)
            throw TAllocationFailure();
    } catch (...) {
        delete _m_pRiverEraseOp;
        _m_pRiverEraseOp = NULL;
        throw;
    }
}

VA(0x0045ff28, 0x39)
void TMapDoc::endEraseOp()
{
    assert(_m_pMap != NULL);
    assert(_m_pRiverEraseOp != NULL);
    assert(_m_pRoadEraseOp != NULL);
    delete _m_pRoadEraseOp;
    _m_pRoadEraseOp = NULL;
    delete _m_pRiverEraseOp;
    _m_pRiverEraseOp = NULL;
}

// Erase the rivers and roads of the rectangle, then every object at one
// of its cells.
VA(0x0045ff61, 0xae)
void TMapDoc::erase(unsigned int left, unsigned int top, unsigned int width, unsigned int height)
{
    assert(_m_pMap != NULL);
    assert(_m_pRiverEraseOp != NULL);
    assert(_m_pRoadEraseOp != NULL);
    (*_m_pRiverEraseOp)(left, top, width, height);
    (*_m_pRoadEraseOp)(left, top, width, height);
    TGameMap::TLayer* pLayer = _m_pMap->getPLayer(_m_bEraseUnderground);
    for (unsigned int y = top; y < top + height; y++) {
        for (unsigned int x = left; x < left + width; x++) {
            while (pLayer->getNumObjectIDsAtCell(x, y) > 0)
                removeObject(_m_bEraseUnderground, pLayer->getObjectIDAtCell(x, y, 0));
        }
    }
}

// The river and road erasers take one cell at a time.
VA(0x0046000f, 0x76)
void TMapDoc::startRiverEraseOp(bool bSecondLayer)
{
    backupMap();
    _m_pRiverEraseOp = new _TRiverEraseOp(this, bSecondLayer);
    if (_m_pRiverEraseOp == NULL)
        throw TAllocationFailure();
}

VA(0x00460085, 0x1c)
void TMapDoc::endRiverEraseOp()
{
    delete _m_pRiverEraseOp;
    _m_pRiverEraseOp = NULL;
}

VA(0x004600a1, 0x1a)
void TMapDoc::eraseRiver(unsigned int x, unsigned int y)
{
    (*_m_pRiverEraseOp)(x, y, 1, 1);
}

VA(0x004600bb, 0x76)
void TMapDoc::startRoadEraseOp(bool bSecondLayer)
{
    backupMap();
    _m_pRoadEraseOp = new _TRoadEraseOp(this, bSecondLayer);
    if (_m_pRoadEraseOp == NULL)
        throw TAllocationFailure();
}

VA(0x00460131, 0x1c)
void TMapDoc::endRoadEraseOp()
{
    delete _m_pRoadEraseOp;
    _m_pRoadEraseOp = NULL;
}

VA(0x0046014d, 0x1a)
void TMapDoc::eraseRoad(unsigned int x, unsigned int y)
{
    (*_m_pRoadEraseOp)(x, y, 1, 1);
}

// The map reports each object it removes; the views hear of it.
VA(0x00460167, 0x33)
void TMapDoc::onMapObjectRemoved(bool bSecondLayer, TMapLayerObjectID objID)
{
    assert(!bSecondLayer || _m_pMap->isTwoLayer());
    TObjectRemovedParams params;
    params.m_bSecondLayer = bSecondLayer;
    params.m_objID = objID;
    TNotification notification;
    notification.m_type = TNotification::eObjectRemoved;
    notification.m_pObjectRemovedParams = &params;
    UpdateAllViews(NULL, (LPARAM)&notification);
}

// Read the file's format version, find the game version it belongs to and
// load the map; a version the editor does not know throws
// TMapDocInvalidFileVersion.
//
// Evidence: A separate search result gives the distinct match and
// exhaustion edges. Inferring success from the final version index adds a
// test; checked advances and returns inside the scan do not give this
// shape.
VA(0x0046019a, 0x127)
std::auto_ptr<TGameMap> TMapDoc::_readMap(std::streambuf* pStreamBuf)
{
    TRawIStream stream(pStreamBuf);
    long fileVersion;
    stream >> fileVersion;
    unsigned int version;
    bool found = false;
    for (version = GAME_VERSION_ROE; version < kNumGameVersions; version++) {
        if (fileVersion == akMapFileVersion[version]) {
            found = true;
            break;
        }
    }
    // The error message names the newest supported map format.
    if (!found)
        throw new TMapDocInvalidFileVersion(fileVersion, MAP_FORMAT_SHADOW_OF_DEATH);
    std::auto_ptr<TGameMap> pMap(new TGameMap(this, EGameVersion(version), pStreamBuf, fileVersion));
    if (pMap.get() == NULL)
        throw TAllocationFailure();
    return pMap;
}

// Generate a random map of the new map's version, size and levels into a
// gzip stream in memory, with the progress dialog up, then read it back
// as a map file. The deflater and the dialog close before the data is
// read. When the generator fails the editor says so and the caller makes
// an empty map instead.
//
// Evidence: In the editor's 0x1e8 frame, the inflater at ebp-0x1d0 reuses
// storage from the progress dialog at ebp-0x1f4. Pair setters keep each
// side's counts in registers but store both before reading the next pair;
// delaying only the human or only the computer count does not match. The
// original expression boundaries are unknown.
//
// FLAGGED FOR CLEANUP (accepted for 100%): the six settings are staged
// in the observed load order.
VA(0x004602c1, 0x29c)
bool TMapDoc::_generateRandomMap()
{
    const TRandomMapParams* pParams = _m_newMapParams.m_pRandomMapParams.get();
    std::string mapData;
    type_map_generator request(TGameMap::getDimension(_m_newMapParams.m_size),
                               TGameMap::getDimension(_m_newMapParams.m_size),
                               _m_newMapParams.m_bTwoLayer ? 2 : 1);
    switch (_m_newMapParams.m_version) {
    case GAME_VERSION_ROE:
        request.m_mapVersion = RMG_MAP_RESTORATION_OF_ERATHIA;
        break;
    case GAME_VERSION_AB:
        request.m_mapVersion = RMG_MAP_ARMAGEDDONS_BLADE;
        break;
    case GAME_VERSION_SOD:
        request.m_mapVersion = RMG_MAP_SHADOW_OF_DEATH;
        break;
    }
    int humanTeamCount = pParams->m_humanTeamCount;
    int humanPlayerCount = pParams->m_humanPlayerCount;
    request.m_humanTeamCount = humanTeamCount;
    int computerTeamCount = pParams->m_computerTeamCount;
    request.m_humanPlayerCount = humanPlayerCount;
    int computerPlayerCount = pParams->m_computerPlayerCount;
    request.m_computerTeamCount = computerTeamCount;
    type_map_water waterContent = pParams->m_waterContent;
    int monsterStrength = pParams->m_monsterStrength;
    request.m_computerPlayerCount = computerPlayerCount;
    request.m_waterContent = waterContent;
    request.m_monsterStrength = monsterStrength;
    {
        std::stringbuf buf(std::ios_base::out);
        type_map_generator_error result;
        {
            TGzDeflateBuf deflateBuf(&buf);
            TStreamBufFile file(&deflateBuf);
            TMapGenerationProgressDlg dlg(AfxGetMainWnd());
            result = request.make_map(&file, &dlg);
        }
        if (result != RANDOM_MAP_OK) {
            AfxMessageBox(kUnableToGenerateRandomMapStr);
            return false;
        }
        mapData = buf.str();
    }
    {
        std::stringbuf buf(mapData, std::ios_base::in);
        TGzInflateBuf inflateBuf(&buf);
        _m_pMap = _readMap(&inflateBuf).release();
        _m_revision = 0;
        _m_lastRevision = 1;
        SetModifiedFlag(TRUE);
    }
    return true;
}

// A cell turned to water or rock loses its river and road; the map then
// removes the objects the cell's new terrain no longer allows.
VA(0x00460594, 0x121)
void TMapDoc::onTerrainTypeChanged(bool bSecondLayer, unsigned int x, unsigned int y,
                                    TTerrainType oldType)
{
    TTileExtent extent;
    {
        TRiverMap riverMap(_m_pMap, bSecondLayer);
        TRiverEraseOp::onTerrainTypeChanged(&riverMap, TTilePoint(x, y));
        if (riverMap.getUpdateExtent(&extent))
            _sendUpdate(bSecondLayer, extent.left(), extent.top(), extent.width(), extent.height());
    }
    {
        TRoadMap roadMap(_m_pMap, bSecondLayer);
        TRoadEraseOp::onTerrainTypeChanged(&roadMap, TTilePoint(x, y));
        if (roadMap.getUpdateExtent(&extent))
            _sendUpdate(bSecondLayer, extent.left(), extent.top(), extent.width(), extent.height());
    }
    if (_m_pMap->onTerrainTypeChanged(bSecondLayer, x, y, oldType, &extent))
        _sendUpdate(bSecondLayer, extent.left(), extent.top(), extent.width(), extent.height());
}

// Mark the document modified and send the views a rectangle of changed
// cells.
VA(0x004606b5, 0x5d)
void TMapDoc::_sendUpdate(bool bSecondLayer, unsigned int left, unsigned int top, unsigned int width,
                          unsigned int height)
{
    assert(!bSecondLayer || _m_pMap->isTwoLayer());
    SetModifiedFlag(TRUE);
    CPoint topLeft(left, top);
    CSize size(width, height);
    TUpdateParams params(CRect(topLeft, size), bSecondLayer);
    TNotification notification;
    notification.m_type = TNotification::eUpdate;
    notification.m_pUpdateParams = &params;
    UpdateAllViews(NULL, (LPARAM)&notification);
}

// Save the document to the autosave file once the autosave interval (in
// minutes) has passed and no terrain, river or road operation is under
// way, keeping its modified flag. The save time moves on by whole
// intervals, also when another document owns the autosave file; a
// missing directory is created first.
VA(0x00460712, 0x11e)
int TMapDoc::_autosave()
{
    if (_s_autosaveInterval > 0 && _m_pTerrainPlacementOp == NULL && _m_pRiverPlacementOp == NULL
        && _m_pRiverEraseOp == NULL && _m_pRoadPlacementOp == NULL && _m_pRoadEraseOp == NULL) {
        DWORD time = GetTickCount();
        DWORD interval = _s_autosaveInterval * 60000;
        DWORD elapsed = time - _m_lastSaveTime;
        if (elapsed >= interval) {
            _m_lastSaveTime += elapsed - elapsed % interval;
            if (_m_bOwnsAutosave) {
                int i = _m_autosavePathName.ReverseFind('\\');
                if (i != -1) {
                    bool bDirectory;
                    {
                        CString directory = _m_autosavePathName.Left(i);
                        WIN32_FIND_DATA findData;
                        HANDLE hFind = FindFirstFile(directory, &findData);
                        if (hFind != INVALID_HANDLE_VALUE) {
                            FindClose(hFind);
                            bDirectory = (findData.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
                        } else {
                            bDirectory = CreateDirectory(directory, NULL) != FALSE;
                        }
                    }
                    if (!bDirectory)
                        return 0;
                }
                BOOL bModified = IsModified();
                CDocument::OnSaveDocument(_m_autosavePathName);
                SetModifiedFlag(bModified);
            }
        }
    }
    return 0;
}

// An unknown file version and an unreadable map get the editor's own
// messages; any other failure MFC's.
VA(0x00460830, 0xa5)
void TMapDoc::ReportSaveLoadException(LPCTSTR lpszPathName, CException* e, BOOL bSaving, UINT nIDPDefault)
{
    CString message;
    if (e->IsKindOf(RUNTIME_CLASS(TMapDocInvalidFileVersion))) {
        TMapDocInvalidFileVersion* pFailure = static_cast<TMapDocInvalidFileVersion*>(e);
        message.Format(kInvalidMapVersionFmtStr, pFailure->getVersion(), pFailure->getExpectedVersion());
    } else if (e->IsKindOf(RUNTIME_CLASS(TMapDocLoadFailure))) {
        message = kInvalidMapFileStr;
    } else {
        CDocument::ReportSaveLoadException(lpszPathName, e, bSaving, nIDPDefault);
        return;
    }
    AfxMessageBox(message, MB_ICONEXCLAMATION);
}

// Write the map's text form to a file the user chooses.
VA(0x004608d5, 0x17f)
void TMapDoc::OnFileExportText()
{
    CString pathName;
    if (!promptForFileName(m_strTitle, FALSE, OFN_HIDEREADONLY | OFN_OVERWRITEPROMPT | OFN_NOCHANGEDIR | OFN_PATHMUSTEXIST,
                           pathName))
        return;
    CFileException fe;
    CStdioFile file;
    if (!file.Open(pathName, CFile::modeCreate | CFile::modeWrite | CFile::typeText, &fe)) {
        CDocument::ReportSaveLoadException(pathName, &fe, TRUE, AFX_IDP_INVALID_FILENAME);
        return;
    }
    TMFCFileBuf buf(&file);
    std::ostream stream(&buf);
    try {
        _m_pMap->exportText(&stream);
    } catch (CException* e) {
        CDocument::ReportSaveLoadException(pathName, e, TRUE, AFX_IDP_FAILED_TO_SAVE_DOC);
        e->Delete();
    }
}

// Read a text form into a copy of the map, so a failed import leaves the
// map as it was; a good one is backed up for undo and replaces the map.
VA(0x00460ab1, 0x2bb)
void TMapDoc::OnFileImportText()
{
    CString pathName;
    if (!promptForFileName(m_strTitle, TRUE, OFN_HIDEREADONLY | OFN_NOCHANGEDIR | OFN_FILEMUSTEXIST, pathName))
        return;
    CFileException fe;
    CStdioFile file;
    if (!file.Open(pathName, CFile::modeRead | CFile::typeText, &fe)) {
        CDocument::ReportSaveLoadException(pathName, &fe, FALSE, AFX_IDP_FAILED_TO_OPEN_DOC);
        return;
    }
    TMFCFileBuf buf(&file);
    std::istream stream(&buf);
    TGameMap map(*_m_pMap);
    try {
        map.importText(&stream);
    } catch (const TGameMap::TImportTextFailure&) {
        CString message;
        message.Format(kUnableToImportTextFmtStr, (LPCTSTR)pathName);
        AfxMessageBox(message, MB_ICONSTOP);
        return;
    } catch (CException* e) {
        CDocument::ReportSaveLoadException(pathName, e, FALSE, AFX_IDP_FAILED_TO_OPEN_DOC);
        e->Delete();
        return;
    }
    backupMap();
    *_m_pMap = map;
    SetModifiedFlag(TRUE);
    CString message;
    message.Format(kTextImportedSuccessfullyFmtStr, (LPCTSTR)pathName);
    AfxMessageBox(message);
}

// Reroll the full tiles of both levels, with undo.
VA(0x00460d81, 0x8a)
void TMapDoc::OnToolsRepaintMap()
{
    backupMap();
    TRepaintMapOp repaintOp;
    repaintOp(_m_pMap, false, _s_specialTileFrequency);
    if (_m_pMap->isTwoLayer())
        repaintOp(_m_pMap, true, _s_specialTileFrequency);
    SetModifiedFlag();
    UpdateAllViews(NULL);
}

// After the usual prompt to save, a new document asks for the new map's
// version, size and levels when the application wants it to (File New);
// cancelling that cancels the new document.
VA(0x00460e0b, 0xb1)
BOOL TMapDoc::SaveModified()
{
    bool bPrompt = _m_bPromptForNewMapParams;
    _m_bPromptForNewMapParams = false;
    if (!CDocument::SaveModified())
        return FALSE;
    if (bPrompt) {
        CWnd* pMainWnd = AfxGetMainWnd();
        TNewMapDlg dlg(pMainWnd, s_kDefaultNewMapParams);
        if (dlg.DoModal() != IDOK)
            return FALSE;
        setNewMapParams(dlg.getParams());
        if (pMainWnd != NULL)
            pMainWnd->UpdateWindow();
    }
    return TRUE;
}

// The Batch Convert command does nothing.
void TMapDoc::OnFileBatchConvert()
{
}
