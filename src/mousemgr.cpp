#include "va.h"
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

// SetPointer's re-entrancy latch - the byte immediately after the
// timer latches, tested and set around the whole swap (name
// provisional, no DC row for it).
DATA(0x0069ca21) unsigned char g_mouseSetPointerBusy;
// Dreamcast original: InUpdate, a file-static unsigned char of mousemgr.obj.
DATA(0x0069ca22) static unsigned char g_mouseInUpdate;

// LoadFrame's DirectDraw targets. Its channel masks belong to wingraph's
// complete DDPIXELFORMAT object, shared through the RGBto16 helper.
// DC's MouseSurface family uses Surface4/DDSURFACEDESC2. Complete instead
// creates all three through IDirectDraw::CreateSurface in ddInitGraphics
// (0x6014f0 +0x21d/+0x2bd/+0x310), without QueryInterface. They are v1
// surfaces, matching loadFrame's retail 108-byte DDSURFACEDESC. A v4 cast
// was an incorrect cross-platform type bridge, not an SDK size exception.
DATA(0x006aacc4) IDirectDrawSurface* g_ddsMouseSurface;
DATA(0x006aacc8) IDirectDrawSurface* g_ddsMouseSaveSurface;
DATA(0x006aaccc) IDirectDrawSurface* g_ddsMouseScratchSurface;

// The pointer-set sprite table SetPointer indexes with field_4c: five
// .DEF names in EPointerSet order (.data 0x67ff38). Dreamcast original:
// PointerSetResourceNames, a file-static char*[5] of mousemgr.obj.
DATA(0x0067ff38) static const char* g_pointerSetSprites[mouseManager::MAX_POINTER_SETS] = {
    DATA_COMPGEN(0x0068160c, pointerSpriteDefault, "crdeflt.DEF"),
    DATA_COMPGEN(0x006815fc, pointerSpriteAdventure, "cradvntr.DEF"),
    DATA_COMPGEN(0x006815ec, pointerSpriteCombat, "crcombat.DEF"),
    DATA_COMPGEN(0x006815e0, pointerSpriteSpell, "crspell.DEF"),
    DATA_COMPGEN(0x006815d0, pointerSpriteArtifact, "artifact.DEF")
};

// Five pointer sets, 144 frames per set, one POINT per frame. The extent
// closes exactly at the first pointer-name string at 0x6815d0.
DATA(0x0067ff50) POINT g_mouseHotSpots[mouseManager::MAX_POINTER_SETS][144] = {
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
    // checkUpdate's nested hidePointer expansion; its text is not recovered.
    VA(0x0050d890, 0x19)  // byte-identified out-of-line copy
    DC_ADDRESS(0x0ff7e0, 0x20)
    TCSLock(CRITICAL_SECTION* criticalSection) {
        assert(criticalSection != 0);
        m_lpCriticalSection = criticalSection;
        EnterCriticalSection(m_lpCriticalSection);
    }

    VA(0x0050cd80, 0xA)  // anchor-import (__imp__LeaveCriticalSection@4)
    DC_ADDRESS(0x0ff800, 0x18)
    ~TCSLock() { LeaveCriticalSection(m_lpCriticalSection); }

    CRITICAL_SECTION* m_lpCriticalSection;
};

VA(0x0050cb50, 0x6F)
DC_ADDRESS(0x0fe9d4, 0x7c)
MAC_ADDRESS(0x216dc8, 0x7c)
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

// E:\gamedcs\mousemgr.cpp:344
// The written ordinary destructor precedes Open; inlined into the scalar
// deleting destructor.
DC_ADDRESS(0x0fea50, 0x2e)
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
int mouseManager::open(int newPriority)
{
    m_noChangePointer = 0;
    reset();
    ShowCursor(0);
    SystemPointerIsOn = 0;
    id = 0x40;
    priority = newPriority;
    status = STATUS_ACTIVE;
    return 0;
}

VA(0x0050cc40, 0x38)
DC_ADDRESS(0x0feab4, 0x46)
MAC_ADDRESS(0x216f14, 0x7c)
void mouseManager::close()
{
    if (status != STATUS_ACTIVE)
        return;
    unsigned char wasHidden = SystemPointerIsOn;
    status = 0;
    if (!wasHidden) {
        ShowCursor(1);
        SystemPointerIsOn = 1;
    }
    if (Sprite)
        ResourceManager::Dispose(Sprite);
    Sprite = NULL;
}

VA(0x0050cc80, 0x1B)
DC_ADDRESS(0x0feafc, 0x1a)
MAC_ADDRESS(0x216f90, 0x28)
void mouseManager::reset()
{
    m_savedRect.left = 0;
    m_savedRect.top = 0;
    m_savedRect.right = 0;
    m_savedRect.bottom = 0;
    ImageX = 0;
    ImageY = 0;
    CurrentX = 0;
    CurrentY = 0;
}

// Original: mouseManager::Main; mousemgr.cpp:431
// Shares inputManager::Main's return-zero body.
DC_ADDRESS(0x0feb18, 0x4)
MAC_ADDRESS(0x216fb8, 0x8)
int mouseManager::main(message& msg)
{
    return 0;
}

VA(0x0050cca0, 0xE0)
DC_ADDRESS(0x0feb1c, 0x136)
MAC_ADDRESS(0x216fc0, 0x160)
void mouseManager::setPointer(int newFrame, mouseManager::EPointerSet newSet)
{
    TCSLock lock(&CriticalSection);
    if (status != STATUS_ACTIVE)
        return;
    if (m_noChangePointer != 0)
        return;
    if (g_mouseSetPointerBusy)
        return;
    g_mouseSetPointerBusy = 1;
    Busy++;
    disable();
    if (newSet != SAME_SET && newSet != Set) {
        Set = newSet;
        if (Sprite)
            Sprite->dispose();
        Sprite = ResourceManager::GetSprite(g_pointerSetSprites[Set]);
        Frame = -1;
    }
    if (newFrame < 0) {
        Busy--;
        enable();
        g_mouseSetPointerBusy = 0;
        return;
    }
    if (newFrame == Frame) {
        Busy--;
        enable();
        g_mouseSetPointerBusy = 0;
        return;
    }
    loadFrame(Set == SPELL_SET ? 0 : newFrame);
    enable();
    update(true);
    Busy--;
    g_mouseSetPointerBusy = 0;
}

// E:\gamedcs\mousemgr.cpp:526
// SaveAndDraw and RestoreUnderlying are ordinary members, inlined with
// their own argument homes and private RECTs.

// DC mousemgr.cpp:639/700 and 648/708 prove separate branch-local
// window_origin POINTs and ddsd descriptors; Complete uses the Windows v1
// descriptor in place of DC's Surface4 one.
VA(0x0050cd90, 0x770)
DC_ADDRESS(0x0fec54, 0x5d8)
MAC_ADDRESS(0x217120, 0x62c)  // anchor-global
void mouseManager::update(bool forceIt)
{
    TCSLock lock(&CriticalSection);
    // The new rectangle belongs to the outer procedure scope.
    RECT newRect;

    if (g_mouseInUpdate)
        return;
    g_mouseInUpdate = 1;

    if (!forceIt)
        getPointerPosition();

    if (iHideCount > 0 && !forceIt) {
        g_mouseInUpdate = 0;
        return;
    }
    if (DisableCount > 0) {
        g_mouseInUpdate = 0;
        return;
    }

    Busy++;
    if (!forceIt
            && ImageX
                == CurrentX - g_mouseHotSpots[Set][Frame].x
            && ImageY
                == CurrentY - g_mouseHotSpots[Set][Frame].y) {
        g_mouseInUpdate = 0;
        Busy--;
        return;
    }

    ImageX = CurrentX - g_mouseHotSpots[Set][Frame].x;
    ImageY = CurrentY - g_mouseHotSpots[Set][Frame].y;

    newRect.left = ImageX;
    newRect.top = ImageY;
    // DC 587/588 records these CSprite dimension accessors.
    newRect.right = ImageX + Sprite->GetWidth();
    newRect.bottom = ImageY + Sprite->GetHeight();
    if (newRect.left < 0)
        newRect.left = 0;
    if (newRect.top < 0)
        newRect.top = 0;
    if (newRect.right > 800)
        newRect.right = 800;
    if (newRect.bottom > 600)
        newRect.bottom = 600;

    if (newRect.left >= m_savedRect.right
            || newRect.right <= m_savedRect.left
            || newRect.top >= m_savedRect.bottom
            || newRect.bottom <= m_savedRect.top) {
        RECT frontRect;
        frontRect = newRect;
        POINT windowOrigin;
        windowOrigin.x = 0;
        windowOrigin.y = 0;
        ClientToScreen(g_hwndApp, &windowOrigin);
        OffsetRect(&frontRect, windowOrigin.x, windowOrigin.y);

        // Complete uses the v1 descriptor.
        DDSURFACEDESC surfaceDesc;
        memset(&surfaceDesc, 0, sizeof(surfaceDesc));
        surfaceDesc.dwSize = sizeof(surfaceDesc);
        g_ddsPrimary->GetSurfaceDesc(&surfaceDesc);
        if (frontRect.left < 0)
            frontRect.left = 0;
        if (frontRect.right > static_cast<long>(surfaceDesc.dwWidth))
            frontRect.right = surfaceDesc.dwWidth;
        if (frontRect.top < 0)
            frontRect.top = 0;
        if (frontRect.bottom > static_cast<long>(surfaceDesc.dwHeight))
            frontRect.bottom = surfaceDesc.dwHeight;

        newRect = frontRect;
        OffsetRect(&newRect, -windowOrigin.x, -windowOrigin.y);
        saveAndDraw(g_ddsPrimary,
            g_ddsMouseScratchSurface, frontRect,
            ImageX + windowOrigin.x, ImageY + windowOrigin.y);

        OffsetRect(&m_savedRect, windowOrigin.x, windowOrigin.y);
        if (m_savedRect.left < 0)
            m_savedRect.left = 0;
        if (m_savedRect.right > static_cast<long>(surfaceDesc.dwWidth))
            m_savedRect.right = surfaceDesc.dwWidth;
        if (m_savedRect.top < 0)
            m_savedRect.top = 0;
        if (m_savedRect.bottom > static_cast<long>(surfaceDesc.dwHeight))
            m_savedRect.bottom = surfaceDesc.dwHeight;
        restoreUnderlying(g_ddsPrimary,
            m_savedRect);

        RECT copyRect;
        copyRect.left = 0;
        copyRect.top = 0;
        copyRect.right = newRect.right - newRect.left;
        copyRect.bottom = newRect.bottom - newRect.top;
        ddBlit(g_ddsMouseSaveSurface, copyRect,
            g_ddsMouseScratchSurface, copyRect, DDBLT_WAIT);
        m_savedRect = newRect;
    } else {
        RECT frontWorkRect;
        UnionRect(&frontWorkRect, &newRect, &m_savedRect);

        POINT windowOrigin;
        windowOrigin.x = 0;
        windowOrigin.y = 0;
        ClientToScreen(g_hwndApp, &windowOrigin);
        OffsetRect(&frontWorkRect, windowOrigin.x, windowOrigin.y);

        // Complete uses the v1 descriptor.
        DDSURFACEDESC surfaceDesc;
        memset(&surfaceDesc, 0, sizeof(surfaceDesc));
        surfaceDesc.dwSize = sizeof(surfaceDesc);
        g_ddsPrimary->GetSurfaceDesc(&surfaceDesc);
        if (frontWorkRect.left < 0)
            frontWorkRect.left = 0;
        if (frontWorkRect.right > static_cast<long>(surfaceDesc.dwWidth))
            frontWorkRect.right = surfaceDesc.dwWidth;
        if (frontWorkRect.top < 0)
            frontWorkRect.top = 0;
        if (frontWorkRect.bottom > static_cast<long>(surfaceDesc.dwHeight))
            frontWorkRect.bottom = surfaceDesc.dwHeight;

        RECT workRect;
        workRect = frontWorkRect;
        OffsetRect(&workRect, -windowOrigin.x, -windowOrigin.y);

        RECT dstRect;
        dstRect.left = 0;
        dstRect.top = 0;
        dstRect.right = frontWorkRect.right - frontWorkRect.left;
        dstRect.bottom = frontWorkRect.bottom - frontWorkRect.top;
        ddBlit(g_ddsMouseScratchSurface, dstRect,
            g_ddsPrimary,
            frontWorkRect, DDBLT_WAIT);

        RECT oldRect;
        oldRect = m_savedRect;
        OffsetRect(&oldRect, -workRect.left, -workRect.top);
        restoreUnderlying(g_ddsMouseScratchSurface, oldRect);

        if (newRect.left < -windowOrigin.x)
            newRect.left = -windowOrigin.x;
        if (newRect.right
                > static_cast<long>(surfaceDesc.dwWidth) - windowOrigin.x)
            newRect.right = surfaceDesc.dwWidth - windowOrigin.x;
        if (newRect.top < -windowOrigin.y)
            newRect.top = -windowOrigin.y;
        if (newRect.bottom
                > static_cast<long>(surfaceDesc.dwHeight) - windowOrigin.y)
            newRect.bottom = surfaceDesc.dwHeight - windowOrigin.y;

        m_savedRect = newRect;
        OffsetRect(&newRect, -workRect.left, -workRect.top);
        saveAndDraw(g_ddsMouseScratchSurface, g_ddsMouseSaveSurface,
            newRect, ImageX - workRect.left,
            ImageY - workRect.top);

        RECT srcRect;
        srcRect.left = 0;
        srcRect.top = 0;
        srcRect.right = frontWorkRect.right - frontWorkRect.left;
        srcRect.bottom = frontWorkRect.bottom - frontWorkRect.top;
        ddBlit(
            g_ddsPrimary,
            frontWorkRect, g_ddsMouseScratchSurface, srcRect, DDBLT_WAIT);
    }

    g_mouseInUpdate = 0;
    Busy--;
}

VA(0x0050d500, 0x3F)
DC_ADDRESS(0x0ff22c, 0x3a)
MAC_ADDRESS(0x21774c, 0xa8)
void mouseManager::mouseCoords(int& x, int& y)
{
    POINT cursor;
    GetCursorPos(&cursor);
    cursor.x &= ~1;
    ScreenToClient(g_hwndApp, &cursor);
    x = cursor.x;
    y = cursor.y;
}

// E:\gamedcs\mousemgr.cpp:798. The signature proves const RECT&, and lines
// 805/809 construct save_rect then copy it into src_rect; inlined.
DC_ADDRESS(0x0ff268, 0xbe)
MAC_ADDRESS(0x2177f4, 0x150)
void mouseManager::saveAndDraw(
    IDirectDrawSurface* dstSurface,
    IDirectDrawSurface* saveSurface,
    const RECT& dstRect, int x, int y)
{
    if (!IsRectEmpty(&dstRect)) {
        RECT saveRect = {0, 0, dstRect.right - dstRect.left,
                         dstRect.bottom - dstRect.top};
        RECT sourceRect = saveRect;
        OffsetRect(&sourceRect, dstRect.left - x, dstRect.top - y);
        ddBlit(saveSurface, saveRect, dstSurface, dstRect, DDBLT_WAIT);
        if (iHideCount == 0)
            ddBlit(dstSurface, dstRect, g_ddsMouseSurface, sourceRect,
                DDBLT_WAIT | DDBLT_KEYSRC);
    }
}

// E:\gamedcs\mousemgr.cpp:844: ordinary helper, const RECT&, one
// block-local src_rect; inlined at both call sites in Update.
DC_ADDRESS(0x0ff328, 0x80)
MAC_ADDRESS(0x217944, 0x9c)
void mouseManager::restoreUnderlying(
    IDirectDrawSurface* surface, const RECT& dstRect)
{
    if (!IsRectEmpty(&dstRect)) {
        RECT sourceRect;
        sourceRect.left = 0;
        sourceRect.top = 0;
        sourceRect.right = dstRect.right - dstRect.left;
        sourceRect.bottom = dstRect.bottom - dstRect.top;
        ddBlit(surface, dstRect, g_ddsMouseSaveSurface, sourceRect,
            DDBLT_WAIT);
    }
}

VA(0x0050d540, 0x6F)
DC_ADDRESS(0x0ff3a8, 0x38)
MAC_ADDRESS(0x2179e0, 0x54)
void mouseManager::hidePointer()
{
    TCSLock lock(&CriticalSection);
    if (++iHideCount == 1 && !IsIconic(g_hwndApp))
        update(true);
}

VA(0x0050d5b0, 0xD0)
DC_ADDRESS(0x0ff3e0, 0x68)
MAC_ADDRESS(0x217a34, 0x88)
void mouseManager::showPointer(bool force)
{
    TCSLock lock(&CriticalSection);
    if (force)
        iHideCount = 1;
    if (iHideCount > 0 && --iHideCount == 0) {
        Busy++;
        getPointerPosition();
        if (!IsIconic(g_hwndApp))
            update(true);
        Busy--;
    }
}

// E:\gamedcs\mousemgr.cpp:934
// DC proves the TCSLock, x/y locals, MouseCoords call and member stores in
// this order; inlined in Update and ShowPointer.
DC_ADDRESS(0x0ff448, 0x3a)
MAC_ADDRESS(0x217abc, 0x44)
void mouseManager::getPointerPosition()
{
    TCSLock lock(&CriticalSection);
    int x, y;
    mouseCoords(x, y);
    CurrentX = x;
    CurrentY = y;
}

VA(0x0050d680, 0x210)
DC_ADDRESS(0x0ff484, 0x18c)
MAC_ADDRESS(0x217b00, 0x168)  // anchor-global
void mouseManager::checkUpdate()
{
    TCSLock lock(&CriticalSection);
    // DC procedure 0xff484 owns update_time and animate_time as unsigned
    // long function statics (NB11 owner record 5144).
    DATA_COMPGEN_GUARD(0x0069ca20, mouseTimersGuard, updateTime)
    DATA(0x0069ca18)
    static unsigned long updateTime = GameTime::get() + 33;
    DATA(0x0069ca1c)
    static unsigned long animateTime = GameTime::get() + 100;
    // DC 986..999 tests the off-screen case first (showSystemCursor(1)) and
    // keeps the on-screen reset in a separate else block.
    if (IsIconic(g_hwndApp))
        return;
    if (GameTime::isPast(updateTime) && !isBusy()) {
        updateTime = GameTime::nextFrameTime(updateTime, 33);
        update(false);
        if (GetWindowThreadProcessId(g_hwndApp, NULL) == GetCurrentThreadId()) {
            if (CurrentX < 0 || CurrentX >= 800
                || CurrentY < 0 || CurrentY >= 600) {
                if (!SystemPointerIsOn) {
                    showSystemCursor(true);
                    SystemPointerIsOn = 1;
                }
            } else {
                if (SystemPointerIsOn) {
                    showSystemCursor(false);
                    SystemPointerIsOn = 0;
                }
            }
        }
    }
    if (GameTime::isPast(animateTime) && !isBusy()) {
        animateTime = GameTime::nextFrameTime(animateTime, 100);
        if (Set == SPELL_SET) {
            loadFrame((Frame + 1) % Sprite->GetNumFrames(0));
            update(true);
        }
    }
}

// E:\gamedcs\mousemgr.cpp:298 - TCSLock::~TCSLock's canonical in-class body
// and VA stay above in CodeView source order.
VA(0x0050d8b0, 0x16B)
DC_ADDRESS(0x0ff610, 0xf6)
MAC_ADDRESS(0x217c68, 0x150)
void mouseManager::loadFrame(int newFrame)
{
    TCSLock lock(&CriticalSection);

    DDBLTFX fx;
    memset(&fx, 0, sizeof(fx));
    fx.dwSize = sizeof(fx);
    fx.dwFillColor = rgBto16(0, 255, 255);
    g_ddsMouseSurface->Blt(NULL, NULL, NULL, DDBLT_COLORFILL, &fx);

    DDSURFACEDESC surfaceDesc;
    memset(&surfaceDesc, 0, sizeof(surfaceDesc));
    surfaceDesc.dwSize = sizeof(surfaceDesc);
    if (g_ddsMouseSurface->Lock(NULL,
            &surfaceDesc,
            DDLOCK_WAIT, NULL) == DD_OK) {
        Bitmap16Bit bitmap(0, 0);
        bitmap.reference(surfaceDesc.dwWidth, surfaceDesc.dwHeight,
            surfaceDesc.lPitch,
            static_cast<unsigned short*>(surfaceDesc.lpSurface));
        CSprite* sprite = Sprite;
        sprite->DrawPointer(newFrame, &bitmap, 0, 0, false);
        g_ddsMouseSurface->Unlock(NULL);
        Frame = newFrame;
    }
}

// E:\gamedcs\mousemgr.cpp:1120
// Public ?ShowSystemCursor@mouseManager@@QAAX_N@Z proves bool; the NB11
// T_UCHAR formal is its lowered storage record. DC1123/1124 and 1128/1129
// keep the separate helper calls.
VA(0x0050da20, 0x37)
DC_ADDRESS(0x0ff708, 0x64)
MAC_ADDRESS(0x217db8, 0x58)  // anchor-global
void mouseManager::showSystemCursor(bool showIt)
{
    if (showIt) {
        ShowCursor(1);
        hidePointer();
    } else {
        showPointer(false);
        ShowCursor(0);
    }
}
