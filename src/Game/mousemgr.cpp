#include "va.h"
#include <assert.h>

#include "platform.h"
#include <ddraw.h>
// Evidence: SoD 3.1 retains both stream initializers from the string header.
#include <string>
#include <string.h>

#include "mousemgr.h"

#include "bitmap16.h"
#include "kbwin.h"
#include "resourcemanager.h"
#include "screen.h"
#include "wingraph.h"

// One sprite per pointer set, indexed by EPointerSet.
DATA(0x0067ff38) static char* PointerSetResourceNames[mouseManager::MAX_POINTER_SETS] = {
    DATA_COMPGEN(0x0068160c, pointerSpriteDefault, "crdeflt.DEF"),
    DATA_COMPGEN(0x006815fc, pointerSpriteAdventure, "cradvntr.DEF"),
    DATA_COMPGEN(0x006815ec, pointerSpriteCombat, "crcombat.DEF"),
    DATA_COMPGEN(0x006815e0, pointerSpriteSpell, "crspell.DEF"),
    DATA_COMPGEN(0x006815d0, pointerSpriteArtifact, "artifact.DEF")
};

// The hot spot within each frame tracks the pointer position.
DATA(0x0067ff50) POINT mouseManager::iHotSpot[mouseManager::MAX_POINTER_SETS][mouseManager::MAX_POINTERS] = {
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
    }
};

// Pointer updates can call other mouse functions while holding the lock.
class TCSLock {
public:

    // FLAGGED FOR CLEANUP (accepted for 100%): the assert is fitted: without
    // it VC6 expands this constructor in CheckUpdate, where Complete calls
    // it. DC's unrecorded lines 292..293 do not prove a non-null check.
    VA(0x0050d890, 0x19)  // byte-identified out-of-line copy
    DC_ADDRESS(0x0ff7e0, 0x20)
    OD_ADDRESS(0x5bca50, 0x2c)
    DC_LOC(291, 4)
    TCSLock(CRITICAL_SECTION* lpCriticalSection) {
        assert(lpCriticalSection != NULL);
        m_lpCriticalSection = lpCriticalSection;
        EnterCriticalSection(m_lpCriticalSection);
    }

    VA(0x0050cd80, 0xA)  // anchor-import (__imp__LeaveCriticalSection@4)
    DC_ADDRESS(0x0ff800, 0x18)
    OD_ADDRESS(0x5bca90, 0x1f)
    DC_LOC(298, 3)
    ~TCSLock() { LeaveCriticalSection(m_lpCriticalSection); }

private:
    CRITICAL_SECTION* m_lpCriticalSection;
};

VA(0x0050cb50, 0x6F)
DC_ADDRESS(0x0fe9d4, 0x7c)
MAC_ADDRESS(0x216dc8, 0x7c)
OD_ADDRESS(0x5bc510, 0x8e)
DC_LOC(315, 18)
mouseManager::mouseManager()
{
    Busy = 0;
    Set = INVALID_SET;
    status = STATUS_INACTIVE;
    strcpy(cMgrName, DATA_COMPGEN(0x00681618, mouseManagerName, "mouseManager"));
    Frame = -1;
    Sprite = NULL;
    DisableCount = 0;
    iHideCount = 1;
    InitializeCriticalSection(&CriticalSection);
}

DC_ADDRESS(0x0fea50, 0x2e)
DC_LOC(344, 3)
mouseManager::~mouseManager()
{
    DeleteCriticalSection(&CriticalSection);
}

VA_COMPGEN(0x0050cbc0, 0x2C, SCALAR_DELETING_DTOR, mouseManager)

VA(0x0050cbf0, 0x4A)
DC_ADDRESS(0x0fea80, 0x34)
MAC_ADDRESS(0x216e8c, 0x88)
OD_ADDRESS(0x5bc660, 0x55)
DC_LOC(357, 15)
int mouseManager::Open(int newPriority)
{
    bNoChangePointer = 0;
    Reset();
    ShowCursor(0);
    SystemPointerIsOn = false;
    id = 0x40;
    priority = newPriority;
    status = STATUS_ACTIVE;
    return 0;
}

VA(0x0050cc40, 0x38)
DC_ADDRESS(0x0feab4, 0x46)
MAC_ADDRESS(0x216f14, 0x7c)
OD_ADDRESS(0x5bc6d0, 0x65)
DC_LOC(386, 24)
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
}

VA(0x0050cc80, 0x1B)
DC_ADDRESS(0x0feafc, 0x1a)
MAC_ADDRESS(0x216f90, 0x28)
OD_ADDRESS(0x5bc750, 0x63)
DC_LOC(412, 9)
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

DC_ADDRESS(0x0feb18, 0x4)
MAC_ADDRESS(0x216fb8, 0x8)
DC_LOC(431, 2)  // DC stub
int mouseManager::Main(message& msg)
{
    return 0;
}

VA(0x0050cca0, 0xE0)
DC_ADDRESS(0x0feb1c, 0x136)
MAC_ADDRESS(0x216fc0, 0x160)
OD_ADDRESS(0x5bc7f0, 0x1db)
DC_LOC(445, 66)
void mouseManager::SetPointer(int new_frame, mouseManager::EPointerSet new_set)
{
    // Ignore a second pointer change while replacing the first sprite.
    DATA(0x0069ca21) static bool __inside__ = false;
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

DATA(0x0069ca22) static bool InUpdate = false;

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
VA(0x0050cd90, 0x770)
DC_ADDRESS(0x0fec54, 0x5d8)
MAC_ADDRESS(0x217120, 0x62c)  // anchor-global
OD_ADDRESS(0x5bcac0, 0x7d2)
DC_LOC(526, 236)
void mouseManager::Update(bool bForceIt)
{
    TCSLock lock(&CriticalSection);
    RECT new_rect;

    if (InUpdate)
        return;
    InUpdate = true;

    if (!bForceIt)
        GetPointerPosition();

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
    if (new_rect.right > SCREEN_WIDTH)
        new_rect.right = SCREEN_WIDTH;
    if (new_rect.bottom > SCREEN_HEIGHT)
        new_rect.bottom = SCREEN_HEIGHT;

    if (new_rect.left >= LastDraw.right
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
        if (front_rect.right > static_cast<long>(ddsd.dwWidth))
            front_rect.right = ddsd.dwWidth;
        if (front_rect.top < 0)
            front_rect.top = 0;
        if (front_rect.bottom > static_cast<long>(ddsd.dwHeight))
            front_rect.bottom = ddsd.dwHeight;

        new_rect = front_rect;
        OffsetRect(&new_rect, -window_origin.x, -window_origin.y);
        SaveAndDraw(lpFrontBuffer,
            MouseWorkSurface, front_rect,
            ImageX + window_origin.x, ImageY + window_origin.y);

        OffsetRect(&LastDraw, window_origin.x, window_origin.y);
        if (LastDraw.left < 0)
            LastDraw.left = 0;
        if (LastDraw.right > static_cast<long>(ddsd.dwWidth))
            LastDraw.right = ddsd.dwWidth;
        if (LastDraw.top < 0)
            LastDraw.top = 0;
        if (LastDraw.bottom > static_cast<long>(ddsd.dwHeight))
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
        if (front_work_rect.right > static_cast<long>(ddsd.dwWidth))
            front_work_rect.right = ddsd.dwWidth;
        if (front_work_rect.top < 0)
            front_work_rect.top = 0;
        if (front_work_rect.bottom > static_cast<long>(ddsd.dwHeight))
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
                > static_cast<long>(ddsd.dwWidth) - window_origin.x)
            new_rect.right = ddsd.dwWidth - window_origin.x;
        if (new_rect.top < -window_origin.y)
            new_rect.top = -window_origin.y;
        if (new_rect.bottom
                > static_cast<long>(ddsd.dwHeight) - window_origin.y)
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

VA(0x0050d500, 0x3F)
DC_ADDRESS(0x0ff22c, 0x3a)
MAC_ADDRESS(0x21774c, 0xa8)
OD_ADDRESS(0x5bd490, 0x48)
DC_LOC(774, 10)
void mouseManager::MouseCoords(int& x, int& y)
{
    POINT Point;
    GetCursorPos(&Point);
    Point.x &= ~1;
    ScreenToClient(hwndApp, &Point);
    x = Point.x;
    y = Point.y;
}

// Save the exposed background at (0,0). Clipping the pointer at the
// left or top edge advances the source within its sprite.
DC_ADDRESS(0x0ff268, 0xbe)
MAC_ADDRESS(0x2177f4, 0x150)
DC_LOC(798, 36)
void mouseManager::SaveAndDraw(
    IDirectDrawSurface* dst_surface,
    IDirectDrawSurface* save_surface,
    const RECT& dst_rect, int x, int y)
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

DC_ADDRESS(0x0ff328, 0x80)
MAC_ADDRESS(0x217944, 0x9c)
DC_LOC(844, 9)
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

VA(0x0050d540, 0x6F)
DC_ADDRESS(0x0ff3a8, 0x38)
MAC_ADDRESS(0x2179e0, 0x54)
OD_ADDRESS(0x5bd680, 0x8a)
DC_LOC(865, 13)
void mouseManager::HidePointer()
{
    TCSLock lock(&CriticalSection);
    if (++iHideCount == 1 && !IsIconic(hwndApp))
        Update(true);
}

VA(0x0050d5b0, 0xD0)
DC_ADDRESS(0x0ff3e0, 0x68)
MAC_ADDRESS(0x217a34, 0x88)
OD_ADDRESS(0x5bd730, 0xd2)
DC_LOC(889, 34)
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

DC_ADDRESS(0x0ff448, 0x3a)
MAC_ADDRESS(0x217abc, 0x44)
DC_LOC(934, 12)
void mouseManager::GetPointerPosition()
{
    TCSLock lock(&CriticalSection);
    int x, y;
    MouseCoords(x, y);
    CurrentX = x;
    CurrentY = y;
}

VA(0x0050d680, 0x210)
DC_ADDRESS(0x0ff484, 0x18c)
MAC_ADDRESS(0x217b00, 0x168)  // anchor-global
OD_ADDRESS(0x5bd8e0, 0x228)
DC_LOC(955, 63)
void mouseManager::CheckUpdate()
{
    TCSLock lock(&CriticalSection);
    // Poll movement every 33 ms and animate spell pointers every 100 ms.
    const int kUpdatePeriod = 33;
    const int kAnimatePeriod = 100;
    DATA_COMPGEN_GUARD(0x0069ca20, mouseTimersGuard, update_time)
    DATA(0x0069ca18)
    static unsigned long update_time = GameTime::Get() + kUpdatePeriod;
    DATA(0x0069ca1c)
    static unsigned long animate_time = GameTime::Get() + kAnimatePeriod;
    if (IsIconic(hwndApp))
        return;
    if (GameTime::IsPast(update_time) && !isBusy()) {
        update_time = GameTime::NextFrameTime(update_time, kUpdatePeriod);
        Update(false);
        if (GetWindowThreadProcessId(hwndApp, NULL) == GetCurrentThreadId()) {
            if (CurrentX < 0 || CurrentX >= SCREEN_WIDTH
                || CurrentY < 0 || CurrentY >= SCREEN_HEIGHT) {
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
VA(0x0050d8b0, 0x16B)
DC_ADDRESS(0x0ff610, 0xf6)
MAC_ADDRESS(0x217c68, 0x150)
OD_ADDRESS(0x5bdbd0, 0x18d)
DC_LOC(1026, 36)
void mouseManager::LoadFrame(int new_frame)
{
    TCSLock lock(&CriticalSection);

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
        static_cast<unsigned short*>(ddsd.lpSurface));
    Sprite->DrawPointer(new_frame, &mouse_bitmap, 0, 0, false);
    MouseSurface->Unlock(NULL);
    Frame = new_frame;
}

VA(0x0050da20, 0x37)
DC_ADDRESS(0x0ff708, 0x64)
MAC_ADDRESS(0x217db8, 0x58)  // anchor-global
OD_ADDRESS(0x5bde50, 0x45)
DC_LOC(1120, 12)
void mouseManager::ShowSystemCursor(bool show_it)
{
    if (show_it) {
        ShowCursor(1);
        HidePointer();
    } else {
        ShowPointer(false);
        ShowCursor(0);
    }
}
