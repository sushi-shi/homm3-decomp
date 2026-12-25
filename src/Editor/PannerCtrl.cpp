// The map window's middle-button panner: a small window shown under the
// cursor that scrolls its client while the cursor stays outside it.
//
// Evidence: h3maped 0x49381d..0x4942aa; GOG only. /OPT:ICF folded the
// three handlers that end a sticky pan onto one body; the message map
// names it three times.
#include "Editor/stdafx.h"
#include "Editor/common.h"

#include "va.h"
#include "Editor/Clamp.h"
#include "Editor/GDIObjectSelector.h"
#include "Editor/MemoryDC.h"
#include "Editor/PannerCtrl.h"
#include "Editor/resource.h"

// The pan timer's id and its tick in milliseconds.
//
// Evidence: External linkage: relayEvent loads both timer settings into
// registers ahead of SetTimer, which VC6 does only for globals outside its
// file-static analysis; file-static settings are pushed from memory.
DATA(0x0058d2f0) UINT g_panTimerId = 1;
DATA(0x0058d2f4) UINT g_panTimerInterval = 50;

// The panner's cursors, loaded once: one for each mode and one for each of
// the eight directions it can scroll in.
//
// Evidence: Initialized explicitly: .bss lists the twelve after the walk,
// in definition order, as it does explicit zeros (docs/vc6/data-layout.md).
DATA(0x005a2439) static bool g_panCursorsLoaded = false;
DATA(0x005a243c) static HCURSOR g_panBothCursor = NULL;
DATA(0x005a2440) static HCURSOR g_panHorizontalCursor = NULL;
DATA(0x005a2444) static HCURSOR g_panVerticalCursor = NULL;
DATA(0x005a2448) static HCURSOR g_panNorthCursor = NULL;
DATA(0x005a244c) static HCURSOR g_panSouthCursor = NULL;
DATA(0x005a2450) static HCURSOR g_panEastCursor = NULL;
DATA(0x005a2454) static HCURSOR g_panWestCursor = NULL;
DATA(0x005a2458) static HCURSOR g_panNortheastCursor = NULL;
DATA(0x005a245c) static HCURSOR g_panNorthwestCursor = NULL;
DATA(0x005a2460) static HCURSOR g_panSoutheastCursor = NULL;
DATA(0x005a2464) static HCURSOR g_panSouthwestCursor = NULL;

VA(0x00493839, 0x109)
static void loadCursors()
{
    if (g_panCursorsLoaded)
        return;
    CWinApp* pApp = AfxGetApp();
    g_panBothCursor = pApp->LoadCursor(IDC_PAN_BOTH);
    g_panHorizontalCursor = pApp->LoadCursor(IDC_PAN_HORZ);
    g_panVerticalCursor = pApp->LoadCursor(IDC_PAN_VERT);
    g_panNorthCursor = pApp->LoadCursor(IDC_PAN_NORTH);
    g_panSouthCursor = pApp->LoadCursor(IDC_PAN_SOUTH);
    g_panEastCursor = pApp->LoadCursor(IDC_PAN_EAST);
    g_panWestCursor = pApp->LoadCursor(IDC_PAN_WEST);
    g_panNortheastCursor = pApp->LoadCursor(IDC_PAN_NORTHEAST);
    g_panNorthwestCursor = pApp->LoadCursor(IDC_PAN_NORTHWEST);
    g_panSoutheastCursor = pApp->LoadCursor(IDC_PAN_SOUTHEAST);
    g_panSouthwestCursor = pApp->LoadCursor(IDC_PAN_SOUTHWEST);
    g_panCursorsLoaded = true;
}

// Register the panner's window class once and create it hidden.
VA(0x00493942, 0xdc)
TPannerCtrl::TPannerCtrl(CWnd* pParent, TPannerCtrlClient* pClient)
    : _m_pClient(pClient),
      _m_mode(eNone)
{
    loadCursors();
    DATA_COMPGEN_GUARD(0x005a2438, pannerClassNameGuard, className)
    VA_COMPGEN(0x00493a1e, 0xa, STATIC_DTOR, className)
    DATA(0x005a2434) static CString className;
    if (className.IsEmpty())
        className = AfxRegisterWndClass(CS_SAVEBITS);
    if (!CreateEx(0, className, NULL, WS_CHILD | WS_CLIPSIBLINGS, CRect(0, 0, 0, 0), pParent, 0))
        throw TRuntimeError();
}

VA_COMPGEN(0x00493a28, 0x1c, SCALAR_DELETING_DTOR, TPannerCtrl)

VA(0x00493a44, 0x49)
TPannerCtrl::~TPannerCtrl()
{
}

// Start panning on a middle button press without Ctrl or another button,
// when the client can scroll at least one way. The mode picks the bitmap
// and cursor; the panner window takes the bitmap's size, centred on the
// click, takes the focus and the mouse, and starts its timer. A pan that
// cannot get its bitmap or timer does not start.
VA(0x00493a8d, 0x1df)
void TPannerCtrl::relayEvent(const MSG* pMsg)
{
    if (pMsg->message != WM_MBUTTONDOWN || _m_mode != eNone)
        return;
    UINT flags = pMsg->wParam;
    DWORD time = pMsg->time;
    if ((GetKeyState(VK_CONTROL) & ~1) || flags != MK_MBUTTON)
        return;
    CWnd* pParent = GetParent();
    bool bHorz = _m_pClient->canPanHorizontally();
    bool bVert = _m_pClient->canPanVertically();
    if (!bHorz && !bVert)
        return;
    HCURSOR hCursor;
    if (!bVert) {
        _m_mode = eHorizontal;
        m_panBitmap.LoadBitmap(IDB_PANNER_HORZ);
        hCursor = g_panHorizontalCursor;
    } else if (!bHorz) {
        _m_mode = eVertical;
        m_panBitmap.LoadBitmap(IDB_PANNER_VERT);
        hCursor = g_panVerticalCursor;
    } else {
        _m_mode = eBoth;
        m_panBitmap.LoadBitmap(IDB_PANNER_BOTH);
        hCursor = g_panBothCursor;
    }
    if (m_panBitmap.m_hObject != NULL) {
        try {
            if (!SetTimer(g_panTimerId, g_panTimerInterval, NULL))
                throw false;
            _m_bSticky = false;
            _m_lastTime = time;
            _m_clickTime = time;
            BITMAP bitmap;
            m_panBitmap.GetBitmap(&bitmap);
            _m_size = CSize(bitmap.bmWidth, bitmap.bmHeight);
            _m_point = CPoint(_m_size.cx / 2, _m_size.cy / 2);
            CPoint position = CPoint(LOWORD(pMsg->lParam), HIWORD(pMsg->lParam)) - _m_point;
            MoveWindow(position.x, position.y, _m_size.cx, _m_size.cy);
            ShowWindow(SW_SHOW);
            _m_hPrevFocus = SetFocus()->GetSafeHwnd();
            SetCapture();
            ::SetCursor(hCursor);
            _m_horz.m_offset = 0;
            _m_vert.m_offset = 0;
        } catch (bool) {
            m_panBitmap.DeleteObject();
            _m_mode = eNone;
        }
    } else {
        _m_mode = eNone;
    }
}

// A white circle with a black outline filling the window, and the mode's
// bitmap over it.
VA(0x00493c6c, 0xe4)
void TPannerCtrl::_draw(CDC* pDC)
{
    if (_m_mode == eNone)
        return;
    CBrush brush;
    brush.CreateStockObject(WHITE_BRUSH);
    TGDIObjectSelector<CBrush> brushSelector(pDC, &brush);
    CPen pen;
    pen.CreateStockObject(BLACK_PEN);
    TGDIObjectSelector<CPen> penSelector(pDC, &pen);
    pDC->Ellipse(0, 0, _m_size.cx, _m_size.cy);
    drawTransparentBitmap(pDC, &m_panBitmap, 0, 0);
}

// Turn the cursor's position in the panner window into the offset to
// scroll by and the cursor showing its direction. Each axis's offset is the
// cursor's distance past the window's edge, and 0 within it:
//
//               x < 0       0 <= x < cx     x >= cx
//     y < 0      NW              N             NE
//                    +--------------------+
//     inside     W   |    panner bitmap   |    E
//                    +--------------------+
//     y >= cy    SW              S             SE
//
//     offset x = x on the left, x - cx + 1 on the right; y the same.
//
// A one-way pan reads only its own axis.
VA(0x00493d50, 0x18d)
void TPannerCtrl::_track(const CPoint& point)
{
    if (point == _m_point)
        return;
    _m_point = point;
    switch (_m_mode) {
    case eHorizontal: {
        int dx;
        if (point.x < 0) {
            dx = point.x;
            ::SetCursor(g_panWestCursor);
        } else if (point.x >= _m_size.cx) {
            // The east offset subtracts the bitmap's height, where the
            // two-way case below subtracts its width. All three panner
            // bitmaps are 28 by 28, so the result is the same.
            dx = point.x - _m_size.cy + 1;
            ::SetCursor(g_panEastCursor);
        } else {
            dx = 0;
            ::SetCursor(g_panHorizontalCursor);
        }
        _setOffset(CSize(dx, 0));
        break;
    }
    case eVertical: {
        int dy;
        if (point.y < 0) {
            dy = point.y;
            ::SetCursor(g_panNorthCursor);
        } else if (point.y >= _m_size.cy) {
            dy = point.y - _m_size.cy + 1;
            ::SetCursor(g_panSouthCursor);
        } else {
            dy = 0;
            ::SetCursor(g_panVerticalCursor);
        }
        _setOffset(CSize(0, dy));
        break;
    }
    case eBoth: {
        CSize offset;
        if (point.x < 0) {
            offset.cx = point.x;
            if (point.y < 0) {
                offset.cy = point.y;
                ::SetCursor(g_panNorthwestCursor);
            } else if (point.y >= _m_size.cy) {
                offset.cy = point.y - _m_size.cy + 1;
                ::SetCursor(g_panSouthwestCursor);
            } else {
                offset.cy = 0;
                ::SetCursor(g_panWestCursor);
            }
        } else if (point.x >= _m_size.cx) {
            offset.cx = point.x - _m_size.cx + 1;
            if (point.y < 0) {
                offset.cy = point.y;
                ::SetCursor(g_panNortheastCursor);
            } else if (point.y >= _m_size.cy) {
                offset.cy = point.y - _m_size.cy + 1;
                ::SetCursor(g_panSoutheastCursor);
            } else {
                offset.cy = 0;
                ::SetCursor(g_panEastCursor);
            }
        } else {
            offset.cx = 0;
            if (point.y < 0) {
                offset.cy = point.y;
                ::SetCursor(g_panNorthCursor);
            } else if (point.y >= _m_size.cy) {
                offset.cy = point.y - _m_size.cy + 1;
                ::SetCursor(g_panSouthCursor);
            } else {
                offset.cy = 0;
                ::SetCursor(g_panBothCursor);
            }
        }
        _setOffset(offset);
        break;
    }
    }
}

// Set both axes' offsets and their step intervals:
//
//     interval = 1440000 / distance^2 milliseconds, within 30..1200
//
// so one pixel out steps every 1.2 s and 216 pixels or more every 30 ms.
// An axis that starts or turns round is due for its first step at the next
// tick. Otherwise the time left to its next step moves by the change of
// interval, and the steps that fall due at once are scrolled now.
VA(0x00493edd, 0x18e)
void TPannerCtrl::_setOffset(const CSize& offset)
{
    DWORD time = GetMessageTime();
    int dx = 0;
    int dy = 0;
    int oldOffset = _m_horz.m_offset;
    _m_horz.m_offset = offset.cx;
    if (_m_horz.m_offset != 0) {
        int distance = offset.cx < 0 ? -offset.cx : offset.cx;
        unsigned int oldInterval = _m_horz.m_interval;
        _m_horz.m_interval = clamp<unsigned int>(s_kMinInterval, s_kIntervalScale / (distance * distance), s_kMaxInterval);
        if (oldOffset == 0 || (oldOffset < 0 && _m_horz.m_offset > 0) || (oldOffset > 0 && _m_horz.m_offset < 0)) {
            _m_horz.m_remaining = time - _m_lastTime;
        } else {
            _m_horz.m_remaining += _m_horz.m_interval;
            if (oldInterval >= _m_horz.m_remaining) {
                dx = (oldInterval - _m_horz.m_remaining) / _m_horz.m_interval + 1;
                _m_horz.m_remaining += _m_horz.m_interval * dx;
            }
            _m_horz.m_remaining -= oldInterval;
        }
    }
    oldOffset = _m_vert.m_offset;
    _m_vert.m_offset = offset.cy;
    if (_m_vert.m_offset != 0) {
        int distance = offset.cy < 0 ? -offset.cy : offset.cy;
        unsigned int oldInterval = _m_vert.m_interval;
        _m_vert.m_interval = clamp<unsigned int>(s_kMinInterval, s_kIntervalScale / (distance * distance), s_kMaxInterval);
        if (oldOffset == 0 || (oldOffset < 0 && _m_vert.m_offset > 0) || (oldOffset > 0 && _m_vert.m_offset < 0)) {
            _m_vert.m_remaining = time - _m_lastTime;
        } else {
            _m_vert.m_remaining += _m_vert.m_interval;
            if (oldInterval >= _m_vert.m_remaining) {
                dy = (oldInterval - _m_vert.m_remaining) / _m_vert.m_interval + 1;
                _m_vert.m_remaining += _m_vert.m_interval * dy;
            }
            _m_vert.m_remaining -= oldInterval;
        }
    }
    _m_pClient->pan(_m_horz.m_offset < 0 ? -dx : dx, _m_vert.m_offset < 0 ? -dy : dy);
}

VA(0x0049406b, 0x6)
BEGIN_MESSAGE_MAP(TPannerCtrl, CWnd)
    ON_WM_PAINT()
    ON_WM_MOUSEMOVE()
    ON_WM_MBUTTONUP()
    ON_WM_TIMER()
    ON_WM_LBUTTONUP()
    ON_WM_RBUTTONUP()
    ON_WM_KEYUP()
    ON_WM_MOUSEWHEEL()
    ON_WM_CAPTURECHANGED()
END_MESSAGE_MAP()

VA(0x00494071, 0x41)
void TPannerCtrl::OnPaint()
{
    CPaintDC dc(this);
    _draw(&dc);
}

VA(0x004940b2, 0xd)
void TPannerCtrl::OnMouseMove(UINT nFlags, CPoint point)
{
    _track(point);
}

// A release within the double-click time of the press, inside the
// double-click box around the panner's centre, leaves the pan sticky: it
// goes on without the button until another button, a key or the wheel is
// released. Any other release ends the pan.
VA(0x004940bf, 0x8c)
void TPannerCtrl::OnMButtonUp(UINT nFlags, CPoint point)
{
    if (_m_mode == eNone)
        return;
    if (!_m_bSticky && GetMessageTime() - _m_clickTime <= GetDoubleClickTime()) {
        int width = GetSystemMetrics(SM_CXDOUBLECLK);
        int left = _m_size.cx / 2 - width / 2;
        if (point.x >= left && point.x < left + width) {
            int height = GetSystemMetrics(SM_CYDOUBLECLK);
            int top = _m_size.cy / 2 - height / 2;
            if (point.y >= top && point.y < top + height) {
                _m_bSticky = true;
                return;
            }
        }
    }
    ReleaseCapture();
}

// On each tick, follow the cursor and scroll each moving axis by the steps
// that fell due since the last tick. A pan that is not sticky ends when the
// middle button is up.
VA(0x0049414b, 0xf7)
void TPannerCtrl::OnTimer(UINT nIDEvent)
{
    if (_m_mode == eNone)
        return;
    CPoint point;
    if (GetCursorPos(&point)) {
        ScreenToClient(&point);
        _track(point);
    }
    DWORD time = GetMessageTime();
    if (!_m_bSticky && !(GetKeyState(VK_MBUTTON) & ~1)) {
        ReleaseCapture();
        return;
    }
    DWORD elapsed = time - _m_lastTime;
    int dx = 0;
    int dy = 0;
    _m_lastTime = time;
    if (_m_horz.m_offset != 0) {
        DWORD rest = elapsed;
        if (rest >= _m_horz.m_remaining) {
            rest -= _m_horz.m_remaining;
            _m_horz.m_remaining = _m_horz.m_interval;
            dx = rest / _m_horz.m_interval + 1;
            rest %= _m_horz.m_interval;
        }
        _m_horz.m_remaining -= rest;
    }
    if (_m_vert.m_offset != 0) {
        DWORD rest = elapsed;
        if (rest >= _m_vert.m_remaining) {
            rest -= _m_vert.m_remaining;
            _m_vert.m_remaining = _m_vert.m_interval;
            dy = rest / _m_vert.m_interval + 1;
            rest %= _m_vert.m_interval;
        }
        _m_vert.m_remaining -= rest;
    }
    _m_pClient->pan(_m_horz.m_offset < 0 ? -dx : dx, _m_vert.m_offset < 0 ? -dy : dy);
}

// A sticky pan ends on a button, key or wheel.
VA(0x00494242, 0x15)
void TPannerCtrl::OnLButtonUp(UINT nFlags, CPoint point)
{
    if (_m_mode != eNone && _m_bSticky)
        ReleaseCapture();
}

void TPannerCtrl::OnRButtonUp(UINT nFlags, CPoint point)
{
    if (_m_mode != eNone && _m_bSticky)
        ReleaseCapture();
}

void TPannerCtrl::OnKeyUp(UINT nChar, UINT nRepCnt, UINT nFlags)
{
    if (_m_mode != eNone && _m_bSticky)
        ReleaseCapture();
}

VA(0x00494257, 0x18)
BOOL TPannerCtrl::OnMouseWheel(UINT nFlags, short zDelta, CPoint pt)
{
    if (_m_mode != eNone && _m_bSticky)
        ReleaseCapture();
    return TRUE;
}

// The pan ends when the panner loses the mouse: give the focus back, hide
// the window, stop the timer and free the bitmap.
VA(0x0049426f, 0x3b)
void TPannerCtrl::OnCaptureChanged(CWnd* pWnd)
{
    ::SetFocus(_m_hPrevFocus);
    ShowWindow(SW_HIDE);
    KillTimer(g_panTimerId);
    m_panBitmap.DeleteObject();
    _m_mode = eNone;
    CWnd::OnCaptureChanged(pWnd);
}
