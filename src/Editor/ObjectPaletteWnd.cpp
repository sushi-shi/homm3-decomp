// The object palette. Three columns of object frames for the current
// slot's object types, scrolled by the window's vertical scroll bar. Each
// frame shows the object's shadow and sprite (with the player's flag for
// heroes) drawn into a DIB section and shrunk into the frame; frames of
// objects the client cannot place are drawn on the button face. Each
// visible frame is a tool tip tool that names its object, and the context
// menu shows the object's help. Unless the installation is Complete, the
// palette leaves out the Conflux hero classes and town.
//
// The frames are 66 pixels square, three to a row; the scroll position is
// in pixels:
//
//     +------+------+------+   y = -scrollPos
//     |  0   |  1   |  2   |
//   --+------+------+------+-- client top
//     |  3   |  4   |  5   |   object index =
//     +------+------+------+     (y + scrollPos) / 66 * 3 + x / 66
//     |  6   |      |      |   frames past the last object are empty
//     +------+------+------+
//
// Evidence: h3maped 0x48bbbe..0x48d4da; Loki h3maped object 67.
#include "Editor/stdafx.h"
#include "Editor/common.h"
#include "terrain.h"

#include <assert.h>
#include <stdio.h>
#include <algorithm>
#include <functional>
#include <string>

#include "va.h"
#include "artifact.h"
#include "armygrp.h"
#include "csprite.h"
#include "gamecontext.h"
#include "objnames.h"
#include "retailobjecttype.h"
#include "videogamestate.h"
#include "Editor/AfxPrivMessages.h"
#include "Editor/Colors.h"
#include "Editor/DCAttributeSelector.h"
#include "Editor/GameResource.h"
#include "Editor/GDIObjectSelector.h"
#include "Editor/Generator.h"
#include "Editor/Hero.h"
#include "Editor/MemoryDC.h"
#include "Editor/ObjectHelp.h"
#include "Editor/ObjectPaletteWnd.h"
#include "Editor/ObjectSpecializations.h"
#include "Editor/ObjectSprites.h"
#include "Editor/ObjectTypeTable.h"
#include "Editor/Town.h"
#include "Editor/resource.h"

namespace {

DATA(0x005a20e0) HCURSOR khArrowCursor = ::LoadCursor(NULL, IDC_ARROW);
DATA(0x005a210c) HCURSOR hOpenHandCursor = NULL;

} // namespace

VA(0x0048bda5, 0x6)
BEGIN_MESSAGE_MAP(TObjectPaletteWndToolTip, CToolTipCtrl)
    ON_MESSAGE(WM_DISABLEMODAL, OnDisableModal)
END_MESSAGE_MAP()

LRESULT TObjectPaletteWndToolTip::OnDisableModal(WPARAM wParam, LPARAM lParam)
{
    return 0;
}

// The size of an object's frame.
DATA(0x005a20d8) const CSize TObjectPaletteWnd::s_kObjFrameSize(66, 66);

// Create the window and its tool tip, and collect each slot's object types
// from the object type table; the hero slot lists the hero classes first.
VA(0x0048bdb9, 0x23a)
TObjectPaletteWnd::TObjectPaletteWnd(CWnd* pParent, TObjectPaletteWndClient* pClient)
    : _m_pClient(pClient),
      _m_firstTool(0),
      _m_endTool(0),
      _m_slot(eSlotDirt),
      _m_player(ePlayerNone)
{
    assert(_m_vAdjust != NULL);
    if (hOpenHandCursor == NULL)
        hOpenHandCursor = AfxGetApp()->LoadCursor(IDC_OPEN_HAND);
    DATA_COMPGEN_GUARD(0x005a20d4, objectPaletteWndClassNameGuard, className)
    VA_COMPGEN(0x0048bff3, 0xa, STATIC_DTOR, className)
    DATA(0x005a20d0) static CString className;
    if (className.IsEmpty())
        className = AfxRegisterWndClass(CS_DBLCLKS, khArrowCursor);
    if (!CreateEx(WS_EX_CLIENTEDGE, className, NULL, WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | WS_VSCROLL,
                  CRect(0, 0, 0, 0), pParent, 0))
        throw TRuntimeError();
    if (!_m_toolTip.Create(this))
        throw TRuntimeError();

    // The class table's last row (kNumHeroClasses) is the random hero's.
    for (int heroClass = 0; heroClass <= kNumHeroClasses; heroClass++) {
        if (g_installedGameContext == GAME_CONTEXT_COMPLETE
            || THero::s_akClassTraits[heroClass].m_objType.getExtra() < eClassPlaneswalker)
            _m_aSlotInfo[eSlotHeroes].m_objTypes.push_back(&THero::s_akClassTraits[heroClass].m_objType);
    }
    for (unsigned int slot = 0; slot < kNumObjectSlots; slot++) {
        binder2nd<TObjectTypeInSlotPred> pred = bind2nd(TObjectTypeInSlotPred(), (TObjectSlot)slot);
        vector<TObjectType>::const_iterator it = kObjectTypeTable.m_objectTypes.begin();
        for (;;) {
            it = find_if(it, kObjectTypeTable.m_objectTypes.end(), pred);
            if (it == kObjectTypeTable.m_objectTypes.end())
                break;
            if (g_installedGameContext == GAME_CONTEXT_COMPLETE || it->getType() != TOWN
                || it->getExtra() < eTownConflux)
                _m_aSlotInfo[slot].m_objTypes.push_back(&*it);
            it++;
        }
    }
}

VA_COMPGEN(0x0048bffd, 0x1c, SCALAR_DELETING_DTOR, TObjectPaletteWnd)
VA_COMPGEN(0x0048c019, 0x5, IMPLICIT_DTOR, TObjectPaletteWndToolTip)
VA_COMPGEN(0x0048c01e, 0x1c, SCALAR_DELETING_DTOR, TObjectPaletteWndToolTip)

VA(0x0048c03a, 0x6b)
TObjectPaletteWnd::~TObjectPaletteWnd()
{
}

// Show another slot at its saved scroll position, kept within its rows.
VA(0x0048c0a5, 0xdf)
void TObjectPaletteWnd::setSlot(TObjectSlot newSlot)
{
    assert(newSlot >= 0 && newSlot < kNumObjectSlots);
    if (newSlot == _m_slot)
        return;
    _removeAllTools();
    _m_slot = newSlot;
    CRect clientRect;
    GetClientRect(&clientRect);
    SCROLLINFO info;
    info.cbSize = sizeof(info);
    info.fMask = SIF_ALL | SIF_DISABLENOSCROLL;
    info.nMin = 0;
    info.nMax = max(_computeRows() * s_kObjFrameSize.cy - 1, 0);
    info.nPage = clientRect.Height();
    info.nPos = min(_m_aSlotInfo[_m_slot].m_scrollPos, info.nMax - info.nPage + 1);
    SetScrollInfo(SB_VERT, &info);
    _m_aSlotInfo[_m_slot].m_scrollPos = info.nPos;
    _setupTools(clientRect.Height());
    Invalidate(FALSE);
    UpdateWindow();
}

// Heroes carry the player's flag, and the client may allow other objects:
// ask again for every visible frame and repaint.
VA(0x0048c1b2, 0x73)
void TObjectPaletteWnd::setPlayer(TPlayer newPlayer)
{
    assert(newPlayer >= ePlayerNone && newPlayer < kNumPlayers);
    if (_m_player == newPlayer)
        return;
    _m_player = newPlayer;
    for (unsigned int tool = _m_firstTool; tool < _m_endTool; tool++) {
        bool bEnabled = _m_pClient->onPaletteCanCreateObject(this, *_m_aSlotInfo[_m_slot].m_objTypes[tool]);
        if (bEnabled != _m_abToolEnabled[tool - _m_firstTool])
            _m_abToolEnabled[tool - _m_firstTool] = bEnabled;
    }
    Invalidate(FALSE);
    UpdateWindow();
}

// Three frames and the scroll bar wide, one frame high, inside the client
// edge.
VA(0x0048c225, 0x3c)
CSize TObjectPaletteWnd::getMinSize() const
{
    return CSize(s_kObjFrameSize.cx * _s_kNumColumns + ::GetSystemMetrics(SM_CXEDGE) * 2 + ::GetSystemMetrics(SM_CXVSCROLL),
                 s_kObjFrameSize.cy + ::GetSystemMetrics(SM_CYEDGE) * 2);
}

// Add a tool tip tool for each visible frame, its id the object's index
// plus one, and ask the client which of them can be placed. The tools are
// clipped to the client area:
//
//     client top    +------+------+------+  first visible row: from the
//                   |      |      |      |  client top to the row's end
//                   +------+------+------+
//                   |      |      |      |  middle rows: whole frames
//                   +------+------+------+
//                   |      |      |      |  last visible row: down to the
//     client bottom +------+------+------+  client bottom
VA(0x0048c261, 0x226)
void TObjectPaletteWnd::_setupTools(int height)
{
    assert(height > 0);
    unsigned int scrollPos = _m_aSlotInfo[_m_slot].m_scrollPos;
    unsigned int firstRow = scrollPos / s_kObjFrameSize.cy;
    unsigned int numRows = _computeRows();
    unsigned int lastRow = (scrollPos + height + s_kObjFrameSize.cy - 1) / s_kObjFrameSize.cy;
    if (firstRow >= numRows)
        return;
    CRect toolRect;
    // Evidence: Loki's -O0 reader (0x081cfcd8) stores _m_firstTool and then
    // tool from one register, the code g++ -O0 emits for this chain.
    unsigned int tool = _m_firstTool = firstRow * _s_kNumColumns;
    toolRect.left = toolRect.top = 0;
    toolRect.bottom = s_kObjFrameSize.cy - scrollPos % s_kObjFrameSize.cy;
    unsigned int col;
    for (col = 0; col < _s_kNumColumns && tool < _m_aSlotInfo[_m_slot].m_objTypes.size(); col++) {
        toolRect.right = toolRect.left + s_kObjFrameSize.cx;
        _m_toolTip.AddTool(this, LPSTR_TEXTCALLBACK, &toolRect, tool + 1);
        tool++;
        toolRect.left += s_kObjFrameSize.cx;
    }
    unsigned int row;
    for (row = firstRow + 1; row < lastRow - 1 && row < numRows - 1; row++) {
        toolRect.top = toolRect.bottom;
        toolRect.bottom += s_kObjFrameSize.cy;
        toolRect.left = 0;
        for (col = 0; col < _s_kNumColumns; col++) {
            toolRect.right = toolRect.left + s_kObjFrameSize.cx;
            _m_toolTip.AddTool(this, LPSTR_TEXTCALLBACK, &toolRect, tool + 1);
            tool++;
            toolRect.left += s_kObjFrameSize.cx;
        }
    }
    toolRect.top = toolRect.bottom;
    toolRect.left = 0;
    if (row == lastRow - 1)
        toolRect.bottom = height;
    else
        toolRect.bottom += s_kObjFrameSize.cy;
    for (col = 0; col < _s_kNumColumns && tool < _m_aSlotInfo[_m_slot].m_objTypes.size(); col++) {
        toolRect.right = toolRect.left + s_kObjFrameSize.cx;
        _m_toolTip.AddTool(this, LPSTR_TEXTCALLBACK, &toolRect, tool + 1);
        tool++;
        toolRect.left += s_kObjFrameSize.cx;
    }
    _m_endTool = tool;
    _m_abToolEnabled.resize(_m_endTool - _m_firstTool, false);
    for (tool = _m_firstTool; tool < _m_endTool; tool++)
        _m_abToolEnabled[tool - _m_firstTool] =
            _m_pClient->onPaletteCanCreateObject(this, *_m_aSlotInfo[_m_slot].m_objTypes[tool]);
}

VA(0x0048c487, 0x5e)
void TObjectPaletteWnd::_removeAllTools()
{
    for (; _m_firstTool < _m_endTool; _m_firstTool++)
        _m_toolTip.DelTool(this, _m_firstTool + 1);
    _m_endTool = 0;
    _m_firstTool = 0;
    _m_abToolEnabled.clear();
}

VA(0x0048c4e5, 0x6)
BEGIN_MESSAGE_MAP(TObjectPaletteWnd, CWnd)
    ON_WM_SIZE()
    ON_WM_WINDOWPOSCHANGING()
    ON_WM_PAINT()
    ON_WM_VSCROLL()
    ON_WM_LBUTTONDOWN()
    ON_WM_CONTEXTMENU()
    ON_WM_MOUSEMOVE()
    ON_WM_SETCURSOR()
    ON_NOTIFY_EX(TTN_NEEDTEXT, 0, OnToolTipNeedText)
    ON_MESSAGE(WM_IDLEUPDATECMDUI, OnIdleUpdateCmdUI)
END_MESSAGE_MAP()

// A new size needs a new back buffer, scroll range and tools.
VA(0x0048c4eb, 0xb0)
void TObjectPaletteWnd::OnSize(UINT nType, int cx, int cy)
{
    CWnd::OnSize(nType, cx, cy);
    if (cx == 0 || cy == 0)
        return;
    _removeAllTools();
    _m_backBuffer.create(cx, cy);
    SCROLLINFO info;
    info.cbSize = sizeof(info);
    info.fMask = SIF_ALL | SIF_DISABLENOSCROLL;
    info.nMin = 0;
    info.nMax = _computeRows() * s_kObjFrameSize.cy - 1;
    info.nPage = cy;
    info.nPos = min(_m_aSlotInfo[_m_slot].m_scrollPos, info.nMax - info.nPage + 1);
    SetScrollInfo(SB_VERT, &info);
    _m_aSlotInfo[_m_slot].m_scrollPos = info.nPos;
    _setupTools(cy);
}

// The palette is exactly three frames wide and at least one frame high.
VA(0x0048c59b, 0x4f)
void TObjectPaletteWnd::OnWindowPosChanging(WINDOWPOS* lpwndpos)
{
    lpwndpos->cx = s_kObjFrameSize.cx * _s_kNumColumns + ::GetSystemMetrics(SM_CXEDGE) * 2 + ::GetSystemMetrics(SM_CXVSCROLL);
    int minHeight = s_kObjFrameSize.cy + ::GetSystemMetrics(SM_CYEDGE) * 2;
    lpwndpos->cy = max(lpwndpos->cy, minHeight);
    CWnd::OnWindowPosChanging(lpwndpos);
}

// Draw the frames under the clip box into the back buffer. Each frame is a
// rectangle on the window colour, or on the button face when the client
// cannot place the object. The object's shadow, then its sprite (translucent
// when it cannot be placed), each with the player's flag for a hero, are
// drawn into a 256 x 192 image, which is shrunk to fit inside the frame's
// border, keeping its proportions, and centred:
//
//     +----------------+   frame, 66 x 66
//     |+--------------+|   1-pixel border
//     ||   +------+   ||
//     ||   |sprite|   ||   at most 64 x 64, never enlarged
//     ||   +------+   ||
//     |+--------------+|
//     +----------------+
VA(0x0048c5ea, 0x6d3)
void TObjectPaletteWnd::OnPaint()
{
    assert(_m_vAdjust != NULL);
    assert(_m_hWnd != NULL);
    assert(_m_hWnd->window != NULL);
    CPaintDC dc(this);
    TMemoryDC memDC(&dc);
    TGDIObjectSelector<CBitmap> bitmapSelector(&memDC, &_m_backBuffer);
    CRect rect;
    dc.GetClipBox(&rect);
    memDC.SelectClipRgn(NULL);
    memDC.IntersectClipRect(&rect);
    CPen pen(PS_SOLID, 1, ::GetSysColor(COLOR_WINDOWFRAME));
    TGDIObjectSelector<CPen> penSelector(&memDC, &pen);
    TDCAttributeSelector<int, &CDC::SetStretchBltMode> stretchBltModeSelector(&memDC, COLORONCOLOR);
    unsigned int scrollPos = GetScrollPos(SB_VERT);
    unsigned int firstRow = (rect.top + scrollPos) / s_kObjFrameSize.cy;
    unsigned int lastRow = (rect.bottom + scrollPos + s_kObjFrameSize.cy - 1) / s_kObjFrameSize.cy;
    CDC imageDC;
    imageDC.CreateCompatibleDC(&dc);
    T16bppDIBSection image(256, 192);
    TGDIObjectSelector<CBitmap> imageSelector(&imageDC, &image);
    CBrush enabledBrush(::GetSysColor(COLOR_WINDOW));
    CBrush disabledBrush(::GetSysColor(COLOR_BTNFACE));
    TColor flagColor = akPlayerColor[_m_player + 1];

    for (unsigned int row = firstRow; row < lastRow; row++) {
        // The row's first object and the column count: three columns.
        //
        // Evidence: The row start and column bound stay 3: spelled
        // _s_kNumColumns, either lowers this function to 99.96%.
        unsigned int tool = row * 3;
        CRect toolRect;
        toolRect.top = row * s_kObjFrameSize.cy - scrollPos;
        toolRect.bottom = toolRect.top + s_kObjFrameSize.cy;
        for (unsigned int col = 0; col < 3; tool++, col++) {
            toolRect.left = col * s_kObjFrameSize.cx;
            toolRect.right = toolRect.left + s_kObjFrameSize.cx;
            if (tool < _m_aSlotInfo[_m_slot].m_objTypes.size()) {
                {
                    TGDIObjectSelector<CBrush> brushSelector(
                        &memDC, _m_abToolEnabled[tool - _m_firstTool] ? &enabledBrush : &disabledBrush);
                    memDC.Rectangle(toolRect);
                }
                void (CSprite::*pfnDraw)(int, int, int, int, int, unsigned short*, int, int, int, int, int,
                                         unsigned short, bool) const;
                if (_m_abToolEnabled[tool - _m_firstTool])
                    pfnDraw = &CSprite::DrawAdvObjWithFlag;
                else
                    pfnDraw = &CSprite::DrawAdvObjWithFlagAlpha;
                const TObjectType& objType = *_m_aSlotInfo[_m_slot].m_objTypes[tool];
                bool bHero = _m_player != ePlayerNone
                             && (objType.getType() == HERO || objType.getType() == RANDOM_HERO
                                 || objType.getType() == HERO_PLACEHOLDER);
                int srcWidth;
                int srcHeight;
                {
                    TObjectSpritePtr pObjSprite(objType);
                    srcWidth = pObjSprite->GetWidth();
                    srcHeight = pObjSprite->GetHeight();
                    assert(srcWidth > 0);
                    assert(srcHeight > 0);
                    {
                        TGDIObjectSelector<CBrush> brushSelector(
                            &imageDC, _m_abToolEnabled[tool - _m_firstTool] ? &enabledBrush : &disabledBrush);
                        imageDC.PatBlt(0, 0, srcWidth, srcHeight, PATCOPY);
                    }
                    pObjSprite->DrawAdvObjShadow(0, 0, 0, srcWidth, srcHeight, image.getPixels(), 0, 0,
                                                 image.getWidth(), image.getHeight(), image.getPitch(), false);
                }
                if (bHero) {
                    THeroFlagSpritePtr pFlagSprite(_m_player);
                    pFlagSprite->DrawAdvObjShadow(0, 0, 0, srcWidth, srcHeight, image.getPixels(), 0, 0,
                                                  image.getWidth(), image.getHeight(), image.getPitch(), false);
                }
                {
                    TObjectSpritePtr pObjSprite(objType);
                    (pObjSprite.get()->*pfnDraw)(0, 0, 0, srcWidth, srcHeight, image.getPixels(), 0, 0,
                                                 image.getWidth(), image.getHeight(), image.getPitch(),
                                                 flagColor, false);
                }
                if (bHero) {
                    THeroFlagSpritePtr pFlagSprite(_m_player);
                    (pFlagSprite.get()->*pfnDraw)(0, 0, 0, srcWidth, srcHeight, image.getPixels(), 0, 0,
                                                  image.getWidth(), image.getHeight(), image.getPitch(), 0,
                                                  false);
                }

                CRect frameRect = toolRect;
                frameRect.DeflateRect(1, 1);
                int dstWidth = min(srcWidth, frameRect.Width());
                int dstHeight = min(srcHeight, frameRect.Height());
                if (srcWidth >= srcHeight)
                    dstHeight = srcHeight * dstWidth / srcWidth;
                else
                    dstWidth = srcWidth * dstHeight / srcHeight;
                memDC.StretchBlt(frameRect.left + (frameRect.Width() - dstWidth) / 2,
                                 frameRect.top + (frameRect.Height() - dstHeight) / 2, dstWidth, dstHeight,
                                 &imageDC, 0, 0, srcWidth, srcHeight, SRCCOPY);
            } else {
                TGDIObjectSelector<CBrush> brushSelector(&memDC, &disabledBrush);
                memDC.PatBlt(toolRect.left, toolRect.top, toolRect.Width(), toolRect.Height(), PATCOPY);
            }
        }
    }

    dc.BitBlt(rect.left, rect.top, rect.Width(), rect.Height(), &memDC, rect.left, rect.top, SRCCOPY);
}

// Scroll by a frame for a line and by the client height for a page,
// within the slot's rows, and set the tools up for the new position.
VA(0x0048ccbd, 0x141)
void TObjectPaletteWnd::OnVScroll(UINT nSBCode, UINT nPos, CScrollBar* pScrollBar)
{
    assert(_m_vAdjust != NULL);
    SCROLLINFO info;
    info.cbSize = sizeof(info);
    GetScrollInfo(SB_VERT, &info, SIF_PAGE | SIF_POS);
    int delta = 0;
    switch (nSBCode) {
    case SB_LINEUP:
        delta = info.nPos > s_kObjFrameSize.cy ? s_kObjFrameSize.cy : info.nPos;
        break;
    case SB_LINEDOWN: {
        int maxPos = _computeRows() * s_kObjFrameSize.cy - info.nPage;
        delta = maxPos - info.nPos > s_kObjFrameSize.cy ? -s_kObjFrameSize.cy : info.nPos - maxPos;
        break;
    }
    case SB_PAGEUP:
        delta = info.nPos > info.nPage ? info.nPage : info.nPos;
        break;
    case SB_PAGEDOWN: {
        int maxPos = _computeRows() * s_kObjFrameSize.cy - info.nPage;
        delta = maxPos - info.nPos > info.nPage ? -info.nPage : info.nPos - maxPos;
        break;
    }
    case SB_TOP:
        delta = info.nPos;
        break;
    case SB_BOTTOM:
        delta = info.nPos - (_computeRows() * s_kObjFrameSize.cy - info.nPage);
        break;
    case SB_THUMBTRACK:
    case SB_THUMBPOSITION:
        delta = info.nPos - nPos;
        break;
    }
    if (delta != 0) {
        _removeAllTools();
        info.nPos -= delta;
        SetScrollInfo(SB_VERT, &info);
        _m_aSlotInfo[_m_slot].m_scrollPos = info.nPos;
        ScrollWindow(0, delta);
        _setupTools(info.nPage);
        UpdateWindow();
    }
    CWnd::OnVScroll(nSBCode, nPos, pScrollBar);
}

// A click on an object's frame hands the object to the client.
VA(0x0048cdfe, 0x75)
void TObjectPaletteWnd::OnLButtonDown(UINT nFlags, CPoint point)
{
    assert(_m_pClient != NULL);
    assert(_m_vAdjust != NULL);
    CPoint pos = point;
    pos.y += GetScrollPos(SB_VERT);
    unsigned int tool = pos.y / s_kObjFrameSize.cy * _s_kNumColumns + pos.x / s_kObjFrameSize.cx;
    if (tool < _m_aSlotInfo[_m_slot].m_objTypes.size())
        _m_pClient->onPaletteGrabObject(this, *_m_aSlotInfo[_m_slot].m_objTypes[tool]);
    CWnd::OnLButtonDown(nFlags, point);
}

// The tool tip sees the mouse messages.
VA(0x0048ce73, 0x53)
BOOL TObjectPaletteWnd::PreTranslateMessage(MSG* pMsg)
{
    switch (pMsg->message) {
    case WM_MOUSEMOVE:
    case WM_LBUTTONDOWN:
    case WM_LBUTTONUP:
    case WM_RBUTTONDOWN:
    case WM_RBUTTONUP:
    case WM_MBUTTONDOWN:
    case WM_MBUTTONUP:
        _m_toolTip.RelayEvent(pMsg);
        break;
    }
    return CWnd::PreTranslateMessage(pMsg);
}

// A tool's text is its object's name: the artifact, hero class, town,
// creature, mine, bank, dwelling, resource or garrison type's for those,
// the object type's for the rest.
VA(0x0048cec6, 0x193)
BOOL TObjectPaletteWnd::OnToolTipNeedText(UINT id, NMHDR* pNMHDR, LRESULT* pResult)
{
    TOOLTIPTEXT* pTTT = (TOOLTIPTEXT*)pNMHDR;
    unsigned int tool = pNMHDR->idFrom - 1;
    const TObjectType* pObjType = _m_aSlotInfo[_m_slot].m_objTypes[tool];
    assert(pObjType->getType() >= 0 && pObjType->getType() < ELEMENTS(akAdvObjectTypeTraits));
    string text;
    switch (pObjType->getType()) {
    case ARTIFACT:
        assert(pObjType->getExtra() >= 0 && pObjType->getExtra() < kNumArtifacts);
        text = akArtifactTraits[pObjType->getExtra()].m_name;
        break;
    case HERO:
        assert(pObjType->getExtra() >= 0 && pObjType->getExtra() < kNumHeroClasses);
        text = THero::s_akClassTraits[pObjType->getExtra()].m_name;
        break;
    case TOWN:
        assert(pObjType->getExtra() >= 0 && pObjType->getExtra() < kNumTownTypes);
        text = TTown::s_akTypeTraits[pObjType->getExtra()].m_pName;
        break;
    case MONSTER:
        assert(pObjType->getExtra() >= 0 && pObjType->getExtra() < kNumCreatureTypes);
        text = akCreatureTypeTraits[pObjType->getExtra()].m_name;
        break;
    case MINE:
    case ABANDONED_MINE:
        assert(pObjType->getExtra() >= 0 && pObjType->getExtra() < TMine::s_kNumMineTypes);
        text = TMine::s_akMineTypeTraits[pObjType->getExtra()].m_name;
        break;
    case CREATURE_BANK:
        assert(pObjType->getExtra() >= 0 && pObjType->getExtra() < kNumCreatureBankTypes);
        text = akCreatureBankTypeTraits[pObjType->getExtra()].m_name;
        break;
    case CREATURE_GENERATOR_1:
        assert(pObjType->getExtra() >= 0 && pObjType->getExtra() < TGenerator::s_kNumGenerator1Types);
        text = TGenerator::s_akGenerator1TypeTraits[pObjType->getExtra()].m_name;
        break;
    case CREATURE_GENERATOR_4:
        assert(pObjType->getExtra() >= 0 && pObjType->getExtra() < TGenerator::s_kNumGenerator4Types);
        text = TGenerator::s_akGenerator4TypeTraits[pObjType->getExtra()].m_name;
        break;
    case RANDOM_DWELLING_LVL:
        text = TRandomlyAlignedGenerator::s_akTypeTraits[pObjType->getExtra()].m_name;
        break;
    case RANDOM_DWELLING_FACTION:
        text = TRandomlyLeveledGenerator::s_akTypeTraits[pObjType->getExtra()].m_name;
        break;
    case RESOURCE:
        assert(pObjType->getExtra() >= 0 && pObjType->getExtra() < kNumGameResourceTypes);
        text = akGameResourceTypeTraits[pObjType->getExtra()].m_name;
        break;
    case GARRISON:
    case GARRISON2:
        assert(pObjType->getExtra() >= 0 && pObjType->getExtra() < TGarrison::s_kNumTypes);
        text = TGarrison::s_akTypeTraits[pObjType->getExtra()].m_name;
        break;
    default:
        text = akAdvObjectTypeTraits[pObjType->getType()].m_name;
    }
    DATA(0x005a2008) static char szText[200];
    sprintf(szText, "%s", text.c_str());
    pTTT->hinst = NULL;
    pTTT->lpszText = szText;
    return TRUE;
}

// The context menu over an object's frame shows the object's help.
VA(0x0048d059, 0x74)
void TObjectPaletteWnd::OnContextMenu(CWnd* pWnd, CPoint point)
{
    ScreenToClient(&point);
    CPoint pos = point;
    pos.y += GetScrollPos(SB_VERT);
    unsigned int tool = pos.y / s_kObjFrameSize.cy * _s_kNumColumns + pos.x / s_kObjFrameSize.cx;
    if (tool < _m_aSlotInfo[_m_slot].m_objTypes.size())
        displayObjectHelp(*_m_aSlotInfo[_m_slot].m_objTypes[tool]);
}

// Redraws the frames whose objects the client can or can no longer place.
VA(0x0048d0cd, 0xc1)
LRESULT TObjectPaletteWnd::OnIdleUpdateCmdUI(WPARAM wParam, LPARAM lParam)
{
    if (_m_firstTool >= _m_endTool)
        return 0;
    int scrollPos = GetScrollPos(SB_VERT);
    for (unsigned int tool = _m_firstTool; tool < _m_endTool; tool++) {
        bool bEnabled = _m_pClient->onPaletteCanCreateObject(this, *_m_aSlotInfo[_m_slot].m_objTypes[tool]);
        if (bEnabled != _m_abToolEnabled[tool - _m_firstTool]) {
            _m_abToolEnabled[tool - _m_firstTool] = bEnabled;
            CRect toolRect;
            toolRect.top = tool / _s_kNumColumns * s_kObjFrameSize.cy - scrollPos;
            toolRect.bottom = toolRect.top + s_kObjFrameSize.cy;
            toolRect.left = tool % _s_kNumColumns * s_kObjFrameSize.cx;
            toolRect.right = toolRect.left + s_kObjFrameSize.cx;
            InvalidateRect(&toolRect, FALSE);
        }
    }
    UpdateWindow();
    return 0;
}

// The open hand over an object, the arrow elsewhere.
VA(0x0048d18e, 0x75)
void TObjectPaletteWnd::OnMouseMove(UINT nFlags, CPoint point)
{
    CPoint pos = point;
    pos.y += GetScrollPos(SB_VERT);
    unsigned int tool = pos.y / s_kObjFrameSize.cy * _s_kNumColumns + pos.x / s_kObjFrameSize.cx;
    ::SetCursor(tool < _m_aSlotInfo[_m_slot].m_objTypes.size() ? hOpenHandCursor : khArrowCursor);
    CWnd::OnMouseMove(nFlags, point);
}

// OnMouseMove sets the cursor over the client area.
VA(0x0048d203, 0x19)
BOOL TObjectPaletteWnd::OnSetCursor(CWnd* pWnd, UINT nHitTest, UINT message)
{
    if (pWnd == this && nHitTest == HTCLIENT)
        return FALSE;
    return CWnd::OnSetCursor(pWnd, nHitTest, message);
}
