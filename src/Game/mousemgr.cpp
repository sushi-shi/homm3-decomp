#include <assert.h>

#include "platform.h"
#include <string>
#include <string.h>

#include "mousemgr.h"

#include "bitmap16.h"
#include "era_map_drag.h"
#include "hdoptions.h"
#include "kbwin.h"
#include "resourcemanager.h"
#include "screen.h"
#include "screengeometry.h"
#include "systemcursors.h"
#include "wingraph.h"
#include "Platform/Input.h"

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

    TCSLock(platform::CriticalSection* lpCriticalSection) {
        assert(lpCriticalSection != NULL);
        m_lpCriticalSection = lpCriticalSection;
        platform::enterCriticalSection(m_lpCriticalSection);
    }

    ~TCSLock() { platform::leaveCriticalSection(m_lpCriticalSection); }

private:
    platform::CriticalSection* m_lpCriticalSection;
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
    platform::initializeCriticalSection(&CriticalSection);
}

mouseManager::~mouseManager()
{
    delete m_cursors;
    platform::deleteCriticalSection(&CriticalSection);
}

i32 mouseManager::Open(i32 newPriority)
{
    bNoChangePointer = 0;
    Reset();
    m_systemCursors = SystemCursorsWanted();
    if (m_systemCursors) {
        // The window system shows the pointer from now on.
        if (!m_cursors)
            m_cursors = new TSystemCursors;
        SystemPointerIsOn = true;
    } else {
        platform::showSystemPointer(false);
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
        platform::showSystemPointer(true);
        SystemPointerIsOn = true;
    }
    if (Sprite)
        ResourceManager::Dispose(Sprite);
    Sprite = NULL;
    if (m_cursors) {
        platform::usePointerPicture(NULL);
        m_cursors->Clear();
    }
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
void mouseManager::Update(bool bForceIt)
{
    TCSLock lock(&CriticalSection);
    RECT new_rect;

    if (InUpdate)
        return;
    InUpdate = true;

    if (!bForceIt)
        GetPointerPosition();

    // The window system draws its pointer.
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

    if (new_rect.left >= LastDraw.right
            || new_rect.right <= LastDraw.left
            || new_rect.top >= LastDraw.bottom
            || new_rect.bottom <= LastDraw.top) {
        SaveAndDraw(lpFrontBuffer, MouseWorkSurface, new_rect, ImageX, ImageY);
        RestoreUnderlying(lpFrontBuffer, LastDraw);

        RECT copy_rect;
        copy_rect.left = 0;
        copy_rect.top = 0;
        copy_rect.right = new_rect.right - new_rect.left;
        copy_rect.bottom = new_rect.bottom - new_rect.top;
        platform::blitSurface(SaveMouseSurface, copy_rect, MouseWorkSurface, copy_rect);
        LastDraw = new_rect;
    } else {
        RECT screen_rect;
        platform::unionRect(&screen_rect, &new_rect, &LastDraw);

        RECT work_rect;
        work_rect.left = 0;
        work_rect.top = 0;
        work_rect.right = screen_rect.right - screen_rect.left;
        work_rect.bottom = screen_rect.bottom - screen_rect.top;
        platform::blitSurface(MouseWorkSurface, work_rect, lpFrontBuffer, screen_rect);

        RECT old_rect;
        old_rect = LastDraw;
        platform::offsetRect(&old_rect, -screen_rect.left, -screen_rect.top);
        RestoreUnderlying(MouseWorkSurface, old_rect);

        LastDraw = new_rect;
        platform::offsetRect(&new_rect, -screen_rect.left, -screen_rect.top);
        SaveAndDraw(MouseWorkSurface, SaveMouseSurface,
            new_rect, ImageX - screen_rect.left,
            ImageY - screen_rect.top);

        platform::blitSurface(lpFrontBuffer, screen_rect, MouseWorkSurface, work_rect);
    }

    InUpdate = false;
    Busy--;
}

void mouseManager::MouseCoords(i32& x, i32& y)
{
    platform::ScreenPoint point = platform::pointerPosition();
    x = point.x & ~1;
    y = point.y;
}

// Save the exposed background at (0,0). Clipping the pointer at the
// left or top edge advances the source within its sprite.
void mouseManager::SaveAndDraw(
    platform::Surface dst_surface,
    platform::Surface save_surface,
    const RECT& dst_rect, i32 x, i32 y)
{
    if (!platform::isRectEmpty(&dst_rect)) {
        RECT save_rect = {0, 0, dst_rect.right - dst_rect.left,
                         dst_rect.bottom - dst_rect.top};
        RECT src_rect = save_rect;
        platform::offsetRect(&src_rect, dst_rect.left - x, dst_rect.top - y);
        platform::blitSurface(save_surface, save_rect, dst_surface, dst_rect);
        if (iHideCount == 0)
            platform::blitSurface(dst_surface, dst_rect, MouseSurface, src_rect, true);
    }
}

void mouseManager::RestoreUnderlying(
    platform::Surface surface, const RECT& dst_rect)
{
    if (!platform::isRectEmpty(&dst_rect)) {
        RECT src_rect;
        src_rect.left = 0;
        src_rect.top = 0;
        src_rect.right = dst_rect.right - dst_rect.left;
        src_rect.bottom = dst_rect.bottom - dst_rect.top;
        platform::blitSurface(surface, dst_rect, SaveMouseSurface, src_rect);
    }
}

void mouseManager::HidePointer()
{
    TCSLock lock(&CriticalSection);
    if (++iHideCount == 1 && !platform::isMinimized())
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
        if (!platform::isMinimized())
            Update(true);
        Busy--;
    }
}

// The pointer as it is before a drag of the map. CheckUpdate can run on
// another thread while the map handles the right button.
void mouseManager::GetPointerState(i32& x, i32& y, i32& frame, EPointerSet& set)
{
    TCSLock lock(&CriticalSection);
    x = CurrentX;
    y = CurrentY;
    frame = Frame;
    set = Set;
}

// The drawn pointer moves two pixels at a time across, the system pointer
// and the one of graphics modes 3 and 6 one.
void mouseManager::GetPointerPosition()
{
    TCSLock lock(&CriticalSection);
    const platform::ScreenPoint point = platform::pointerPosition();
    const bool keepsOddColumns = m_systemCursors || gHDOptions.InOpenGlMode();
    i32 x = keepsOddColumns ? point.x : point.x & ~1;
    i32 y = point.y;
    Era::holdPointer(x, y);
    CurrentX = x;
    CurrentY = y;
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
    if (platform::isMinimized())
        return;
    if (m_systemCursors && m_cursors->ScaleChanged())
        RescaleSystemCursors();
    if (GameTime::IsPast(update_time) && !isBusy()) {
        update_time = GameTime::NextFrameTime(update_time, kUpdatePeriod);
        Update(false);
        if (!m_systemCursors && platform::onWindowThread()) {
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

    platform::fillSurface(MouseSurface, RGBto16(0, 255, 255));

    const platform::SurfacePixels surface = platform::surfacePixels(MouseSurface);
    Bitmap16Bit mouse_bitmap(0, 0);
    mouse_bitmap.reference(surface.width, surface.height, surface.pitch,
                           static_cast<u16*>(surface.pixels));
    Sprite->DrawPointer(new_frame, &mouse_bitmap, 0, 0, false);
    Frame = new_frame;
}

// With system cursors the window system shows the pointer all the time, and only
// the drawn pointer's count changes.
void mouseManager::ShowSystemCursor(bool show_it)
{
    if (show_it) {
        if (!m_systemCursors)
            platform::showSystemPointer(true);
        HidePointer();
    } else {
        ShowPointer(false);
        if (!m_systemCursors)
            platform::showSystemPointer(false);
    }
}

void mouseManager::SelectSystemCursor()
{
    TCSLock lock(&CriticalSection);
    if (!m_systemCursors || !Sprite || Set < 0 || Frame < 0)
        return;
    platform::PointerPicture cursor = m_cursors->Get(*Sprite, Set, Frame, iHotSpot[Set][Frame]);
    if (!cursor) {
        // The game draws its pointer from now on. A quick view has hidden
        // the system's already.
        m_systemCursors = false;
        platform::usePointerPicture(NULL);
        m_cursors->Clear();
        if (!m_quickViewOpen)
            platform::showSystemPointer(false);
        SystemPointerIsOn = false;
        return;
    }
    platform::usePointerPicture(cursor);
}

void mouseManager::SetQuickViewOpen(bool open)
{
    if (open == m_quickViewOpen)
        return;
    m_quickViewOpen = open;
    if (m_systemCursors)
        platform::showSystemPointer(!open);
}

void mouseManager::RescaleSystemCursors()
{
    TCSLock lock(&CriticalSection);
    platform::usePointerPicture(NULL);
    m_cursors->Clear();
    SelectSystemCursor();
}
