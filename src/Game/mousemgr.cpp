#include <assert.h>

#include "platform.h"
#include <ddraw.h>
#include <bitset>
#include <string.h>

#include "mousemgr.h"

#include "bitmap16.h"
#include "kbwin.h"
#include "resourcemanager.h"
#include "wingraph.h"

static bool InUpdate = false;

// LoadFrame's DirectDraw targets. Its channel masks belong to wingraph's
// complete DDPIXELFORMAT object, shared through the RGBto16 helper.
// Complete instead creates all three through IDirectDraw::CreateSurface
// in DDInitGraphics, without QueryInterface. They are v1 surfaces,
// matching LoadFrame's 108-byte DDSURFACEDESC. A v4 cast was an incorrect
// cross-platform type bridge, not an SDK size exception.
IDirectDrawSurface* MouseSurface;
IDirectDrawSurface* SaveMouseSurface;
IDirectDrawSurface* MouseWorkSurface;

// The pointer-set sprite table SetPointer indexes with field_4c: five
// .DEF names in EPointerSet order.
static const char* PointerSetResourceNames[mouseManager::MAX_POINTER_SETS] = {
    "crdeflt.DEF",
    "cradvntr.DEF",
    "crcombat.DEF",
    "crspell.DEF",
    "artifact.DEF"
};

// Five pointer sets, 144 frames per set, one POINT per frame. The extent closes exactly at the first pointer-name
// string.
POINT iHotSpot[mouseManager::MAX_POINTER_SETS][144] = {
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

class TCSLock {
public:

    // The release-build assert is what keeps this constructor a call inside
    // CheckUpdate's nested HidePointer expansion.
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
    status = 0;
    strcpy(cMgrName, "mouseManager");
    Frame = -1;
    Sprite = NULL;
    DisableCount = 0;
    iHideCount = 1;
    InitializeCriticalSection(&CriticalSection);
}

// The written ordinary destructor precedes Open.
mouseManager::~mouseManager()
{
    DeleteCriticalSection(&CriticalSection);
}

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

void mouseManager::Close()
{
    if (status != STATUS_ACTIVE)
        return;
    bool wasHidden = SystemPointerIsOn;
    status = 0;
    if (!wasHidden) {
        ShowCursor(1);
        SystemPointerIsOn = true;
    }
    if (Sprite)
        ResourceManager::Dispose(Sprite);
    Sprite = NULL;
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

// Shares inputManager::Main's return-zero body.
int mouseManager::Main(message& msg)
{
    return 0;
}

void mouseManager::SetPointer(int new_frame, mouseManager::EPointerSet new_set)
{
    // The re-entrancy latch tested and set around the whole swap.
    static bool __inside__;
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
            Sprite->dispose();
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
    LoadFrame(Set == SPELL_SET ? 0 : new_frame);
    Enable();
    Update(true);
    Busy--;
    __inside__ = false;
}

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
    if (new_rect.right > 800)
        new_rect.right = 800;
    if (new_rect.bottom > 600)
        new_rect.bottom = 600;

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

        DDSURFACEDESC surfaceDesc;
        memset(&surfaceDesc, 0, sizeof(surfaceDesc));
        surfaceDesc.dwSize = sizeof(surfaceDesc);
        lpFrontBuffer->GetSurfaceDesc(&surfaceDesc);
        if (front_rect.left < 0)
            front_rect.left = 0;
        if (front_rect.right > static_cast<long>(surfaceDesc.dwWidth))
            front_rect.right = surfaceDesc.dwWidth;
        if (front_rect.top < 0)
            front_rect.top = 0;
        if (front_rect.bottom > static_cast<long>(surfaceDesc.dwHeight))
            front_rect.bottom = surfaceDesc.dwHeight;

        new_rect = front_rect;
        OffsetRect(&new_rect, -window_origin.x, -window_origin.y);
        SaveAndDraw(lpFrontBuffer,
            MouseWorkSurface, front_rect,
            ImageX + window_origin.x, ImageY + window_origin.y);

        OffsetRect(&LastDraw, window_origin.x, window_origin.y);
        if (LastDraw.left < 0)
            LastDraw.left = 0;
        if (LastDraw.right > static_cast<long>(surfaceDesc.dwWidth))
            LastDraw.right = surfaceDesc.dwWidth;
        if (LastDraw.top < 0)
            LastDraw.top = 0;
        if (LastDraw.bottom > static_cast<long>(surfaceDesc.dwHeight))
            LastDraw.bottom = surfaceDesc.dwHeight;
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

        DDSURFACEDESC surfaceDesc;
        memset(&surfaceDesc, 0, sizeof(surfaceDesc));
        surfaceDesc.dwSize = sizeof(surfaceDesc);
        lpFrontBuffer->GetSurfaceDesc(&surfaceDesc);
        if (front_work_rect.left < 0)
            front_work_rect.left = 0;
        if (front_work_rect.right > static_cast<long>(surfaceDesc.dwWidth))
            front_work_rect.right = surfaceDesc.dwWidth;
        if (front_work_rect.top < 0)
            front_work_rect.top = 0;
        if (front_work_rect.bottom > static_cast<long>(surfaceDesc.dwHeight))
            front_work_rect.bottom = surfaceDesc.dwHeight;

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
                > static_cast<long>(surfaceDesc.dwWidth) - window_origin.x)
            new_rect.right = surfaceDesc.dwWidth - window_origin.x;
        if (new_rect.top < -window_origin.y)
            new_rect.top = -window_origin.y;
        if (new_rect.bottom
                > static_cast<long>(surfaceDesc.dwHeight) - window_origin.y)
            new_rect.bottom = surfaceDesc.dwHeight - window_origin.y;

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

void mouseManager::MouseCoords(int& x, int& y)
{
    POINT Point;
    GetCursorPos(&Point);
    Point.x &= ~1;
    ScreenToClient(hwndApp, &Point);
    x = Point.x;
    y = Point.y;
}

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

// ordinary helper, const RECT&, one block-local src_rect.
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

void mouseManager::GetPointerPosition()
{
    TCSLock lock(&CriticalSection);
    int x, y;
    MouseCoords(x, y);
    CurrentX = x;
    CurrentY = y;
}

void mouseManager::CheckUpdate()
{
    TCSLock lock(&CriticalSection);
    static unsigned long update_time = GameTime::Get() + 33;
    static unsigned long animate_time = GameTime::Get() + 100;
    if (IsIconic(hwndApp))
        return;
    if (GameTime::IsPast(update_time) && !isBusy()) {
        update_time = GameTime::NextFrameTime(update_time, 33);
        Update(false);
        if (GetWindowThreadProcessId(hwndApp, NULL) == GetCurrentThreadId()) {
            if (CurrentX < 0 || CurrentX >= 800
                || CurrentY < 0 || CurrentY >= 600) {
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
        animate_time = GameTime::NextFrameTime(animate_time, 100);
        if (Set == SPELL_SET) {
            LoadFrame((Frame + 1) % Sprite->GetNumFrames(0));
            Update(true);
        }
    }
}

void mouseManager::LoadFrame(int new_frame)
{
    TCSLock lock(&CriticalSection);

    DDBLTFX ddbltfx;
    memset(&ddbltfx, 0, sizeof(ddbltfx));
    ddbltfx.dwSize = sizeof(ddbltfx);
    ddbltfx.dwFillColor = RGBto16(0, 255, 255);
    MouseSurface->Blt(NULL, NULL, NULL, DDBLT_COLORFILL, &ddbltfx);

    DDSURFACEDESC surfaceDesc;
    memset(&surfaceDesc, 0, sizeof(surfaceDesc));
    surfaceDesc.dwSize = sizeof(surfaceDesc);
    if (MouseSurface->Lock(NULL,
            &surfaceDesc,
            DDLOCK_WAIT, NULL) == DD_OK) {
        Bitmap16Bit mouse_bitmap(0, 0);
        mouse_bitmap.reference(surfaceDesc.dwWidth, surfaceDesc.dwHeight,
            surfaceDesc.lPitch,
            static_cast<unsigned short*>(surfaceDesc.lpSurface));
        CSprite* sprite = Sprite;
        sprite->DrawPointer(new_frame, &mouse_bitmap, 0, 0, false);
        MouseSurface->Unlock(NULL);
        Frame = new_frame;
    }
}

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
