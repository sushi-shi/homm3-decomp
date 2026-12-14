#include "va.h"
#include <assert.h>

#include "platform.h"
#include <ddraw.h>
// Evidence for <string>: SoD 3.1's mousemgr object carries the guarded
// initializer pair of the library's stream headers; ours has it only with a
// header that includes them (see border.cpp).
#include <string>
#include <string.h>

#include "mousemgr.h"

#include "bitmap16.h"
#include "kbwin.h"
#include "resourcemanager.h"
#include "wingraph.h"

// The pointer-set sprite table SetPointer indexes with field_4c: five
// .DEF names in EPointerSet order (.data 0x67ff38). Dreamcast original:
// PointerSetResourceNames, a file-static char*[5] of mousemgr.obj.
DATA(0x0067ff38) static char* PointerSetResourceNames[mouseManager::MAX_POINTER_SETS] = {
    DATA_COMPGEN(0x0068160c, pointerSpriteDefault, "crdeflt.DEF"),
    DATA_COMPGEN(0x006815fc, pointerSpriteAdventure, "cradvntr.DEF"),
    DATA_COMPGEN(0x006815ec, pointerSpriteCombat, "crcombat.DEF"),
    DATA_COMPGEN(0x006815e0, pointerSpriteSpell, "crspell.DEF"),
    DATA_COMPGEN(0x006815d0, pointerSpriteArtifact, "artifact.DEF")
};

// Five pointer sets, 144 frames per set, one POINT per frame. The extent
// closes exactly at the first pointer-name string at 0x6815d0.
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

// E:\gamedcs\mousemgr.cpp:291
// mousemgr.cpp's critical-section RAII guard (DC CodeView TCSLock; the
// original source owns both in-class bodies here at lines 291/298. Retail
// expands or calls each retained body per site; the fs:[0] frame in users
// is the unwind scaffolding).
class TCSLock {
public:

    // DC records only frame line 291 and closing line 294; the unrecorded
    // 292..293 hold the non-null invariant and the member store. The
    // release-build assert is what keeps this constructor a call inside
    // CheckUpdate's nested HidePointer expansion; its text is not recovered.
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
    status = 0;
    strcpy(cMgrName, DATA_COMPGEN(0x00681618, mouseManagerName, "mouseManager"));
    Frame = -1;
    Sprite = NULL;
    DisableCount = 0;
    iHideCount = 1;
    InitializeCriticalSection(&CriticalSection);
}

// The written ordinary destructor precedes Open; inlined into the scalar
// deleting destructor.
DC_ADDRESS(0x0fea50, 0x2e)
DC_LOC(344, 3)
mouseManager::~mouseManager()
{
    DeleteCriticalSection(&CriticalSection);
}

// Vtable slot 3: own-vptr store, DeleteCriticalSection at +0x78, then the
// flags&1 operator-delete tail.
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
    status = 0;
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

// Shares inputManager::Main's return-zero body.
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
    // The re-entrancy latch tested and set around the whole swap:
    // Dreamcast's local static.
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
    LoadFrame(Set == SPELL_SET ? 0 : new_frame);
    Enable();
    Update(true);
    Busy--;
    __inside__ = false;
}

// Dreamcast original: InUpdate, a file-static unsigned char of mousemgr.obj.
// Defined with a zero after SetPointer: retail lays it out behind
// mousemgr's walk-ordered .bss, after SetPointer's latch (definition order,
// docs/vc6/data-layout.md); Dreamcast's mousemgr.cpp keeps both in .data
// in that order.
DATA(0x0069ca22) static bool InUpdate = false;

// E:\gamedcs\mousemgr.cpp:526
// SaveAndDraw and RestoreUnderlying are ordinary members, inlined with
// their own argument homes and private RECTs.

// DC mousemgr.cpp:639/700 and 648/708 prove separate branch-local
// window_origin POINTs and ddsd descriptors; Complete uses the Windows v1
// descriptor in place of DC's Surface4 one.
VA(0x0050cd90, 0x770)
DC_ADDRESS(0x0fec54, 0x5d8)
MAC_ADDRESS(0x217120, 0x62c)  // anchor-global
OD_ADDRESS(0x5bcac0, 0x7d2)
DC_LOC(526, 236)
void mouseManager::Update(bool bForceIt)
{
    TCSLock lock(&CriticalSection);
    // The new rectangle belongs to the outer procedure scope.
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
    // DC 587/588 records these CSprite dimension accessors.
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

        // Complete uses the v1 descriptor.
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

        // Complete uses the v1 descriptor.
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

// The signature proves const RECT&, and lines
// 805/809 construct save_rect then copy it into src_rect; inlined.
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

// ordinary helper, const RECT&, one
// block-local src_rect; inlined at both call sites in Update.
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

// DC proves the TCSLock, x/y locals, MouseCoords call and member stores in
// this order; inlined in Update and ShowPointer.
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
    // Dead in retail (never read; SoD 3.1 /Od 0x5bd8e0, unconfirmed in
    // Complete): 33 and 100 stored into two locals behind the lock and never
    // read, the two periods as named constants (names ours).
    const int kUpdatePeriod = 33;
    const int kAnimatePeriod = 100;
    // DC procedure 0xff484 owns update_time and animate_time as unsigned
    // long function statics (NB11 owner record 5144).
    DATA_COMPGEN_GUARD(0x0069ca20, mouseTimersGuard, update_time)
    DATA(0x0069ca18)
    static unsigned long update_time = GameTime::Get() + kUpdatePeriod;
    DATA(0x0069ca1c)
    static unsigned long animate_time = GameTime::Get() + kAnimatePeriod;
    // DC 986..999 tests the off-screen case first (ShowSystemCursor(1)) and
    // keeps the on-screen reset in a separate else block.
    if (IsIconic(hwndApp))
        return;
    if (GameTime::IsPast(update_time) && !isBusy()) {
        update_time = GameTime::NextFrameTime(update_time, kUpdatePeriod);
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
        animate_time = GameTime::NextFrameTime(animate_time, kAnimatePeriod);
        if (Set == SPELL_SET) {
            LoadFrame((Frame + 1) % Sprite->GetNumFrames(0));
            Update(true);
        }
    }
}

// E:\gamedcs\mousemgr.cpp:298 - TCSLock::~TCSLock's canonical in-class body
// and VA stay above in CodeView source order.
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

    DDSURFACEDESC surfaceDesc;
    memset(&surfaceDesc, 0, sizeof(surfaceDesc));
    surfaceDesc.dwSize = sizeof(surfaceDesc);
    HRESULT result = MouseSurface->Lock(NULL, &surfaceDesc, DDLOCK_WAIT, NULL);
    if (result != DD_OK)
        return;

    Bitmap16Bit mouse_bitmap(0, 0);
    mouse_bitmap.reference(surfaceDesc.dwWidth, surfaceDesc.dwHeight,
        surfaceDesc.lPitch,
        static_cast<unsigned short*>(surfaceDesc.lpSurface));
    Sprite->DrawPointer(new_frame, &mouse_bitmap, 0, 0, false);
    MouseSurface->Unlock(NULL);
    Frame = new_frame;
}

// DC1123/1124 and 1128/1129 keep the separate helper calls.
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
