#include <assert.h>

#include "platform.h"
#include <ddraw.h>
#include <string>
#include <string.h>

#include "mousemgr.h"

#include "bitmap16.h"
#include "hdoptions.h"
#include "kbwin.h"
#include "presenter.h"
#include "resourcemanager.h"
#include "screen.h"
#include "screengeometry.h"
#include "systemcursors.h"
#include "wingraph.h"

#include "testdriver.h"

// One sprite per pointer set, indexed by EPointerSet.
static const char* const PointerSetResourceNames[mouseManager::MAX_POINTER_SETS] = {
    "crdeflt.DEF",
    "cradvntr.DEF",
    "crcombat.DEF",
    "crspell.DEF",
    "artifact.DEF",
    "def.SpScrArt"
};

// The hot spot within each frame tracks the pointer position.
POINT mouseManager::iHotSpot[mouseManager::MAX_POINTER_SETS][mouseManager::MAX_POINTERS] = {
    {
        { 0, 0 }, { 0, 0 }, { 10, 12 }
    },
    {
        { 0, 0 }, { 10, 12 }, { 12, 10 }, { 12, 12 }, { 14, 13 }, { 12, 13 },
        { 20, 22 }, { 12, 16 }, { 8, 9 }, { 14, 14 }, { 14, 13 }, { 12, 13 },
        { 20, 22 }, { 12, 16 }, { 8, 9 }, { 14, 14 }, { 14, 13 }, { 12, 13 },
        { 20, 22 }, { 12, 16 }, { 8, 9 }, { 14, 14 }, { 14, 13 }, { 12, 13 },
        { 20, 22 }, { 12, 16 }, { 8, 9 }, { 14, 14 }, { 20, 22 }, { 20, 22 },
        { 20, 22 }, { 20, 22 }, { 6, 0 }, { 16, 1 }, { 22, 6 }, { 16, 17 },
        { 6, 22 }, { 0, 17 }, { 0, 5 }, { 0, 1 }, { 0, 0 }, { 12, 14 },
        { 20, 26 }
    },
    {
        { 8, 9 }, { 10, 11 }, { 12, 10 }, { 12, 12 }, { 12, 10 }, { 6, 9 },
        { 0, 0 }, { 22, 0 }, { 30, 6 }, { 20, 21 }, { 0, 21 }, { 0, 6 },
        { 0, 0 }, { 6, 0 }, { 6, 31 }, { 14, 0 }, { 12, 12 }, { 12, 10 },
        { 12, 12 }, { 12, 12 }
    },
    {
        { 18, 27 }, { 18, 27 }, { 18, 27 }, { 18, 27 }, { 18, 27 }, { 18, 27 },
        { 18, 27 }, { 18, 27 }, { 18, 27 }, { 18, 27 }, { 18, 27 }, { 18, 27 },
        { 18, 27 }, { 18, 27 }, { 18, 27 }, { 18, 27 }, { 18, 27 }, { 18, 27 },
        { 18, 27 }, { 18, 27 }
    },
    {
        { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 },
        { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 },
        { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 },
        { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 },
        { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 },
        { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 },
        { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 },
        { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 },
        { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 },
        { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 },
        { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 },
        { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 },
        { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 },
        { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 },
        { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 },
        { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 },
        { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 },
        { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 },
        { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 },
        { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 },
        { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 },
        { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 },
        { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 },
        { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 }
    },
    {
        { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 },
        { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 },
        { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 },
        { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 },
        { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 },
        { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 },
        { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 },
        { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 },
        { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 },
        { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 },
        { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 },
        { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 }, { 22, 22 }
    }
};

// Pointer updates can call other mouse functions while holding the lock.
class TCSLock {
public:

    TCSLock(CRITICAL_SECTION* lpCriticalSection) {
        assert(lpCriticalSection != NULL);
        m_lpCriticalSection = lpCriticalSection;
        EnterCriticalSection(m_lpCriticalSection);
    }

    ~TCSLock() { LeaveCriticalSection(m_lpCriticalSection); }

private:
    CRITICAL_SECTION* m_lpCriticalSection;
};

mouseManager::mouseManager()
{
    Busy = 0;
    Set = INVALID_SET;
    status = STATUS_INACTIVE;
    strcpy(cMgrName, "mouseManager");
    Frame = -1;
    Sprite = NULL;
    DisableCount = 0;
    iHideCount = 1;
    m_systemCursors = false;
    m_quickViewOpen = false;
    m_cursors = NULL;
    m_cursor = NULL;
    InitializeCriticalSection(&CriticalSection);
}

mouseManager::~mouseManager()
{
    delete m_cursors;
    DeleteCriticalSection(&CriticalSection);
}

i32 mouseManager::Open(i32 newPriority)
{
    bNoChangePointer = 0;
    Reset();
    m_systemCursors = SystemCursorsWanted();
    if (m_systemCursors) {
        // Windows shows the pointer from now on.
        if (!m_cursors)
            m_cursors = new TSystemCursors;
        SystemPointerIsOn = true;
    } else {
        ShowCursor(FALSE);
        SystemPointerIsOn = false;
    }
    id = 0x40;
    priority = newPriority;
    status = STATUS_ACTIVE;
    return 0;
}

void mouseManager::Close()
{
    if (status != STATUS_ACTIVE)
        return;
    status = STATUS_INACTIVE;
    if (!SystemPointerIsOn) {
        ShowCursor(1);
        SystemPointerIsOn = true;
    }
    if (Sprite)
        ResourceManager::Dispose(Sprite);
    Sprite = NULL;
    if (m_cursors)
        m_cursors->Clear();
    m_cursor = NULL;
}

void mouseManager::Reset()
{
    LastDraw.left = 0;
    LastDraw.top = 0;
    LastDraw.right = 0;
    LastDraw.bottom = 0;
    ImageX = 0;
    ImageY = 0;
    CurrentX = 0;
    CurrentY = 0;
}

i32 mouseManager::Main(message& msg)
{
    return 0;
}

void mouseManager::SetPointer(i32 new_frame, mouseManager::EPointerSet new_set)
{
    // Ignore a second pointer change while replacing the first sprite.
    static bool __inside__ = false;
    TCSLock lock(&CriticalSection);
    if (status != STATUS_ACTIVE)
        return;
    if (bNoChangePointer != 0)
        return;
    if (__inside__)
        return;
    __inside__ = true;
    Busy++;
    Disable();
    if (new_set != SAME_SET && new_set != Set) {
        Set = new_set;
        if (Sprite)
            ResourceManager::Dispose(Sprite);
        Sprite = ResourceManager::GetSprite(PointerSetResourceNames[Set]);
        Frame = -1;
    }
    if (new_frame < 0) {
        Busy--;
        Enable();
        __inside__ = false;
        return;
    }
    if (new_frame == Frame) {
        Busy--;
        Enable();
        __inside__ = false;
        return;
    }
    // A spell cursor always starts its animation on the first frame.
    LoadFrame(Set == SPELL_SET ? 0 : new_frame);
    Enable();
    Update(true);
    Busy--;
    __inside__ = false;
}

static bool InUpdate = false;

// Separate rectangles let us save and draw the new pointer on the front
// buffer before restoring the old background. Where the rectangles
// overlap, erase and redraw in a work surface and post their union once.
//
//   separate                         overlapping
//   +-----+       +-----+            +-----+---+
//   | old |       | new |            |old  |   |
//   +-----+       +-----+            |  +--+---+
//                                    +--+--+new|
//                                    +--+------+
//
// LastDraw stays in client coordinates between updates. The front buffer
// uses screen coordinates, including when part of the window is offscreen.
void mouseManager::Update(bool bForceIt)
{
    TCSLock lock(&CriticalSection);
    RECT new_rect;

    if (InUpdate)
        return;
    InUpdate = true;

    if (!bForceIt)
        GetPointerPosition();

    // Windows draws the system cursor.
    if (m_systemCursors) {
        InUpdate = false;
        return;
    }

    if (iHideCount > 0 && !bForceIt) {
        InUpdate = false;
        return;
    }
    if (DisableCount > 0) {
        InUpdate = false;
        return;
    }

    Busy++;
    if (!bForceIt
            && ImageX
                == CurrentX - iHotSpot[Set][Frame].x
            && ImageY
                == CurrentY - iHotSpot[Set][Frame].y) {
        InUpdate = false;
        Busy--;
        return;
    }

    ImageX = CurrentX - iHotSpot[Set][Frame].x;
    ImageY = CurrentY - iHotSpot[Set][Frame].y;

    new_rect.left = ImageX;
    new_rect.top = ImageY;
    new_rect.right = ImageX + Sprite->GetWidth();
    new_rect.bottom = ImageY + Sprite->GetHeight();
    if (new_rect.left < 0)
        new_rect.left = 0;
    if (new_rect.top < 0)
        new_rect.top = 0;
    if (new_rect.right > gScreen.width)
        new_rect.right = gScreen.width;
    if (new_rect.bottom > gScreen.height)
        new_rect.bottom = gScreen.height;

    if (gpPresenter->DrawsPointer()) {
        // The presenter keeps the picture without the pointer and draws
        // the pointer over it whenever it shows that part again.
        RECT old_rect = LastDraw;
        LastDraw = new_rect;
        gpPresenter->RedrawPointer(old_rect, new_rect);
    } else if (new_rect.left >= LastDraw.right
            || new_rect.right <= LastDraw.left
            || new_rect.top >= LastDraw.bottom
            || new_rect.bottom <= LastDraw.top) {
        RECT front_rect;
        front_rect = new_rect;
        POINT window_origin;
        window_origin.x = 0;
        window_origin.y = 0;
        ClientToScreen(hwndApp, &window_origin);
        OffsetRect(&front_rect, window_origin.x, window_origin.y);

        DDSURFACEDESC ddsd;
        memset(&ddsd, 0, sizeof(ddsd));
        ddsd.dwSize = sizeof(ddsd);
        lpFrontBuffer->GetSurfaceDesc(&ddsd);
        if (front_rect.left < 0)
            front_rect.left = 0;
        if (front_rect.right > static_cast<i32>(ddsd.dwWidth))
            front_rect.right = ddsd.dwWidth;
        if (front_rect.top < 0)
            front_rect.top = 0;
        if (front_rect.bottom > static_cast<i32>(ddsd.dwHeight))
            front_rect.bottom = ddsd.dwHeight;

        new_rect = front_rect;
        OffsetRect(&new_rect, -window_origin.x, -window_origin.y);
        SaveAndDraw(lpFrontBuffer,
            MouseWorkSurface, front_rect,
            ImageX + window_origin.x, ImageY + window_origin.y);

        OffsetRect(&LastDraw, window_origin.x, window_origin.y);
        if (LastDraw.left < 0)
            LastDraw.left = 0;
        if (LastDraw.right > static_cast<i32>(ddsd.dwWidth))
            LastDraw.right = ddsd.dwWidth;
        if (LastDraw.top < 0)
            LastDraw.top = 0;
        if (LastDraw.bottom > static_cast<i32>(ddsd.dwHeight))
            LastDraw.bottom = ddsd.dwHeight;
        RestoreUnderlying(lpFrontBuffer,
            LastDraw);

        RECT copy_rect;
        copy_rect.left = 0;
        copy_rect.top = 0;
        copy_rect.right = new_rect.right - new_rect.left;
        copy_rect.bottom = new_rect.bottom - new_rect.top;
        DDBlit(SaveMouseSurface, copy_rect,
            MouseWorkSurface, copy_rect, DDBLT_WAIT);
        LastDraw = new_rect;
    } else {
        RECT front_work_rect;
        UnionRect(&front_work_rect, &new_rect, &LastDraw);

        POINT window_origin;
        window_origin.x = 0;
        window_origin.y = 0;
        ClientToScreen(hwndApp, &window_origin);
        OffsetRect(&front_work_rect, window_origin.x, window_origin.y);

        DDSURFACEDESC ddsd;
        memset(&ddsd, 0, sizeof(ddsd));
        ddsd.dwSize = sizeof(ddsd);
        lpFrontBuffer->GetSurfaceDesc(&ddsd);
        if (front_work_rect.left < 0)
            front_work_rect.left = 0;
        if (front_work_rect.right > static_cast<i32>(ddsd.dwWidth))
            front_work_rect.right = ddsd.dwWidth;
        if (front_work_rect.top < 0)
            front_work_rect.top = 0;
        if (front_work_rect.bottom > static_cast<i32>(ddsd.dwHeight))
            front_work_rect.bottom = ddsd.dwHeight;

        RECT work_rect;
        work_rect = front_work_rect;
        OffsetRect(&work_rect, -window_origin.x, -window_origin.y);

        RECT dst_rect;
        dst_rect.left = 0;
        dst_rect.top = 0;
        dst_rect.right = front_work_rect.right - front_work_rect.left;
        dst_rect.bottom = front_work_rect.bottom - front_work_rect.top;
        DDBlit(MouseWorkSurface, dst_rect,
            lpFrontBuffer,
            front_work_rect, DDBLT_WAIT);

        RECT old_rect;
        old_rect = LastDraw;
        OffsetRect(&old_rect, -work_rect.left, -work_rect.top);
        RestoreUnderlying(MouseWorkSurface, old_rect);

        if (new_rect.left < -window_origin.x)
            new_rect.left = -window_origin.x;
        if (new_rect.right
                > static_cast<i32>(ddsd.dwWidth) - window_origin.x)
            new_rect.right = ddsd.dwWidth - window_origin.x;
        if (new_rect.top < -window_origin.y)
            new_rect.top = -window_origin.y;
        if (new_rect.bottom
                > static_cast<i32>(ddsd.dwHeight) - window_origin.y)
            new_rect.bottom = ddsd.dwHeight - window_origin.y;

        LastDraw = new_rect;
        OffsetRect(&new_rect, -work_rect.left, -work_rect.top);
        SaveAndDraw(MouseWorkSurface, SaveMouseSurface,
            new_rect, ImageX - work_rect.left,
            ImageY - work_rect.top);

        RECT src_rect;
        src_rect.left = 0;
        src_rect.top = 0;
        src_rect.right = front_work_rect.right - front_work_rect.left;
        src_rect.bottom = front_work_rect.bottom - front_work_rect.top;
        DDBlit(
            lpFrontBuffer,
            front_work_rect, MouseWorkSurface, src_rect, DDBLT_WAIT);
    }

    InUpdate = false;
    Busy--;
}

void mouseManager::MouseCoords(i32& x, i32& y)
{
#if HOMM3_TEST_DRIVER
    if (TestDriverPointer(x, y))
        return;
#endif
    POINT Point;
    GetCursorPos(&Point);
    Point = gpPresenter->DesktopToGame(Point, true);
    x = Point.x;
    y = Point.y;
}

void mouseManager::DrawOver(Bitmap16Bit& picture, const RECT& clip) const
{
    if (m_systemCursors || !IsVis() || !Sprite || Frame < 0)
        return;
    RECT pointerRect;
    if (!IntersectRect(&pointerRect, &clip, &LastDraw))
        return;
    Sprite->Draw(CSprite::FIRST_SEQUENCE, Frame,
                 pointerRect.left - ImageX, pointerRect.top - ImageY,
                 pointerRect.right - pointerRect.left,
                 pointerRect.bottom - pointerRect.top,
                 picture.GetMap(), pointerRect.left, pointerRect.top,
                 picture.GetWidth(), picture.GetHeight(), picture.GetPitch(),
                 false, true);
}

// Save the exposed background at (0,0). Clipping the pointer at the
// left or top edge advances the source within its sprite.
void mouseManager::SaveAndDraw(
    IDirectDrawSurface* dst_surface,
    IDirectDrawSurface* save_surface,
    const RECT& dst_rect, i32 x, i32 y)
{
    if (!IsRectEmpty(&dst_rect)) {
        RECT save_rect = {0, 0, dst_rect.right - dst_rect.left,
                         dst_rect.bottom - dst_rect.top};
        RECT src_rect = save_rect;
        OffsetRect(&src_rect, dst_rect.left - x, dst_rect.top - y);
        DDBlit(save_surface, save_rect, dst_surface, dst_rect, DDBLT_WAIT);
        if (iHideCount == 0)
            DDBlit(dst_surface, dst_rect, MouseSurface, src_rect,
                DDBLT_WAIT | DDBLT_KEYSRC);
    }
}

void mouseManager::RestoreUnderlying(
    IDirectDrawSurface* surface, const RECT& dst_rect)
{
    if (!IsRectEmpty(&dst_rect)) {
        RECT src_rect;
        src_rect.left = 0;
        src_rect.top = 0;
        src_rect.right = dst_rect.right - dst_rect.left;
        src_rect.bottom = dst_rect.bottom - dst_rect.top;
        DDBlit(surface, dst_rect, SaveMouseSurface, src_rect,
            DDBLT_WAIT);
    }
}

void mouseManager::HidePointer()
{
    TCSLock lock(&CriticalSection);
    if (++iHideCount == 1 && !IsIconic(hwndApp))
        Update(true);
}

void mouseManager::ShowPointer(bool force)
{
    TCSLock lock(&CriticalSection);
    if (force)
        iHideCount = 1;
    if (iHideCount > 0 && --iHideCount == 0) {
        Busy++;
        GetPointerPosition();
        if (!IsIconic(hwndApp))
            Update(true);
        Busy--;
    }
}

// The drawn pointer moves two pixels at a time across, a system cursor
// and the one of the OpenGL window one.
void mouseManager::GetPointerPosition()
{
    TCSLock lock(&CriticalSection);
    POINT point;
    GetCursorPos(&point);
    point = gpPresenter->DesktopToGame(
        point, !m_systemCursors && !gpPresenter->PointerKeepsOddColumns());
    CurrentX = point.x;
    CurrentY = point.y;
}

void mouseManager::CheckUpdate()
{
    TCSLock lock(&CriticalSection);
    // Poll movement every 33 ms, HD's drawn pointer every 16 ms, and
    // animate spell pointers every 100 ms.
    const i32 kOriginalPeriod = 33;
    const i32 kHDPeriod = 16;
    const i32 kUpdatePeriod = gHDOptions.active && !m_systemCursors ? kHDPeriod : kOriginalPeriod;
    const i32 kAnimatePeriod = 100;
    static u32 update_time = GameTime::Get() + kUpdatePeriod;
    static u32 animate_time = GameTime::Get() + kAnimatePeriod;
    if (IsIconic(hwndApp))
        return;
    if (GameTime::IsPast(update_time) && !isBusy()) {
        update_time = GameTime::NextFrameTime(update_time, kUpdatePeriod);
        Update(false);
        if (!m_systemCursors
            && GetWindowThreadProcessId(hwndApp, NULL) == GetCurrentThreadId()) {
            if (CurrentX < 0 || CurrentX >= gScreen.width
                || CurrentY < 0 || CurrentY >= gScreen.height) {
                if (!SystemPointerIsOn) {
                    ShowSystemCursor(true);
                    SystemPointerIsOn = true;
                }
            } else {
                if (SystemPointerIsOn) {
                    ShowSystemCursor(false);
                    SystemPointerIsOn = false;
                }
            }
        }
    }
    if (GameTime::IsPast(animate_time) && !isBusy()) {
        animate_time = GameTime::NextFrameTime(animate_time, kAnimatePeriod);
        if (Set == SPELL_SET) {
            LoadFrame((Frame + 1) % Sprite->GetNumFrames());
            Update(true);
        }
    }
}

// Fill with the transparency key before drawing the new pointer frame.
void mouseManager::LoadFrame(i32 new_frame)
{
    TCSLock lock(&CriticalSection);

    if (m_systemCursors) {
        Frame = new_frame;
        SelectSystemCursor();
        if (m_systemCursors)
            return;
    }

    // A presenter that draws the pointer takes it straight from the
    // sprite.
    if (gpPresenter->DrawsPointer()) {
        Frame = new_frame;
        return;
    }

    DDBLTFX ddbltfx;
    memset(&ddbltfx, 0, sizeof(ddbltfx));
    ddbltfx.dwSize = sizeof(ddbltfx);
    ddbltfx.dwFillColor = RGBto16(0, 255, 255);
    MouseSurface->Blt(NULL, NULL, NULL, DDBLT_COLORFILL, &ddbltfx);

    DDSURFACEDESC ddsd;
    memset(&ddsd, 0, sizeof(ddsd));
    ddsd.dwSize = sizeof(ddsd);
    HRESULT result = MouseSurface->Lock(NULL, &ddsd, DDLOCK_WAIT, NULL);
    if (result != DD_OK)
        return;

    Bitmap16Bit mouse_bitmap(0, 0);
    mouse_bitmap.reference(ddsd.dwWidth, ddsd.dwHeight,
        ddsd.lPitch,
        static_cast<u16*>(ddsd.lpSurface));
    Sprite->DrawPointer(new_frame, &mouse_bitmap, 0, 0, false);
    MouseSurface->Unlock(NULL);
    Frame = new_frame;
}

// With system cursors Windows shows the pointer all the time, and only
// the drawn pointer's count changes.
void mouseManager::ShowSystemCursor(bool show_it)
{
    if (show_it) {
        if (!m_systemCursors)
            ShowCursor(TRUE);
        HidePointer();
    } else {
        ShowPointer(false);
        if (!m_systemCursors)
            ShowCursor(FALSE);
    }
}

void mouseManager::SelectSystemCursor()
{
    TCSLock lock(&CriticalSection);
    if (!m_systemCursors || !Sprite || Set < 0 || Frame < 0)
        return;
    HCURSOR cursor = m_cursors->Get(*Sprite, Set, Frame, iHotSpot[Set][Frame]);
    if (!cursor) {
        // The game draws its pointer from now on.
        m_systemCursors = false;
        m_cursors->Clear();
        m_cursor = NULL;
        ShowCursor(FALSE);
        SystemPointerIsOn = false;
        return;
    }
    m_cursor = cursor;
    if (!m_quickViewOpen)
        SetCursor(cursor);
}

void mouseManager::RestoreSystemCursor()
{
    if (m_systemCursors && m_cursor && !m_quickViewOpen)
        SetCursor(m_cursor);
}

void mouseManager::SetQuickViewOpen(bool open)
{
    m_quickViewOpen = open;
    if (m_systemCursors)
        SetCursor(open ? NULL : m_cursor);
}

void mouseManager::RescaleSystemCursors()
{
    TCSLock lock(&CriticalSection);
    if (!m_systemCursors)
        return;
    m_cursors->Clear();
    m_cursor = NULL;
    SelectSystemCursor();
}
