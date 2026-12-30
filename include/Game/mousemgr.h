#ifndef HOMM3_MOUSEMGR_H
#define HOMM3_MOUSEMGR_H

#include "fixed_ints.h"
#include "platform.h"

#include "basemgr.h"
#include "csprite.h"

struct IDirectDrawSurface;
class Bitmap16Bit;
class TDirectDrawPresenter;
class TSystemCursors;

// The manager draws a sprite at the mouse position minus its hotspot.
class mouseManager : public baseManager {
public:
    // SAME_SET changes the frame without changing the pointer family.
    // Only the spell cursors cycle through frames automatically.
    enum EPointerSet {
        SAME_SET = -1,
        INVALID_SET = -1,
        DEFAULT_SET = 0x0,
        ADVENTURE_SET = 0x1,
        COMBAT_SET = 0x2,
        SPELL_SET = 0x3,
        ARTIFACT_SET = 0x4,
        // The spells of carried scrolls (HD edition). SetArtifactPointer
        // (artifactpicture.h) makes the sprite and chooses the set.
        SCROLL_SET = 0x5,
        MAX_POINTER_SETS = 0x6
    };

    // crdeflt.DEF uses the same arrow for an idle pointer and a widget
    // rollover. The wait frame is 2 here and 1 in the adventure set.
    enum EDefaultPointer {
        DEFAULT_ARROW_POINTER = 0,
        DEFAULT_HOVER_POINTER = 1,
        DEFAULT_WAIT_POINTER = 2
    };

    mouseManager();
    virtual i32 Open(i32 newPriority);
    virtual void Close();
    virtual i32 Main(message& msg);
    virtual ~mouseManager();
    void HidePointer();
    void ShowPointer(bool force);
    void SetPointer(i32 new_frame, EPointerSet new_set);
    void MouseCoords(i32& x, i32& y);
    void Update(bool bForceIt);
    void CheckUpdate();

    // Both calls report the current count without changing it.
    i32 Enable() { return DisableCount; }

    i32 Disable() { return DisableCount; }

    bool IsVis() const;
    i32 GetFrame() const;
    EPointerSet GetSet() const;
    i32 bNoChangePointer;

    // Draw the pointer where it was last drawn onto a picture of the
    // screen, inside clip only. Nothing while the pointer is hidden.
    void DrawOver(Bitmap16Bit& picture, const RECT& clip) const;

    // With system cursors (systemcursors.h, chosen when the manager
    // opens) the pointer is a Windows cursor made from the current frame
    // and the game draws no pointer: hiding the pointer hides nothing
    // then, and the pointer's position keeps odd columns. When a cursor
    // cannot be made the game draws its pointer again.
    bool UsesSystemCursors() const { return m_systemCursors; }
    // The window got WM_SETCURSOR: the frame's cursor again.
    void RestoreSystemCursor();
    // No cursor while a right-click quick view is open.
    void SetQuickViewOpen(bool open);
    // The picture's scale changed: every cursor is made again for it.
    void RescaleSystemCursors();

private:
    enum { MAX_POINTERS = 144, MAX_POINTER_WIDTH = 64, MAX_POINTER_HEIGHT = 64 };

    // One click point per cursor frame, relative to the image origin.
    static POINT iHotSpot[MAX_POINTER_SETS][MAX_POINTERS];

    bool isBusy() const { return Busy != 0; }

    void SaveAndDraw(IDirectDrawSurface* dst_surface,
                     IDirectDrawSurface* save_surface,
                     const RECT& dst_rect, i32 x, i32 y);
    void RestoreUnderlying(IDirectDrawSurface* surface,
                           const RECT& dst_rect);

    RECT LastDraw;
    EPointerSet Set;
    i32 Frame;
    CSprite* Sprite;
    i32 ImageX;
    i32 ImageY;
    i32 DisableCount;

    bool SystemPointerIsOn;

    i32 iHideCount;

public:
    // Client coordinates of the click point.
    i32 CurrentX;
    i32 CurrentY;

private:
    void GetPointerPosition();
    // Show the cursor of Set and Frame, or go back to the drawn pointer.
    void SelectSystemCursor();

    i32 Busy;
    CRITICAL_SECTION CriticalSection;

    bool m_systemCursors;
    bool m_quickViewOpen;
    TSystemCursors* m_cursors;
    HCURSOR m_cursor;

public:
    // Wait for the cursor before copying the screen.
    friend class TDirectDrawPresenter;
    void ShowSystemCursor(bool show_it);
    void Reset();
    // A display mode change recreates the cursor surfaces.
    void ReloadFrame() { LoadFrame(GetFrame()); }

private:
    void LoadFrame(i32 new_frame);
};

inline i32 mouseManager::GetFrame() const
{
    return Frame;
}

inline mouseManager::EPointerSet mouseManager::GetSet() const
{
    return Set;
}

inline bool mouseManager::IsVis() const
{
    return iHideCount == 0;
}

extern mouseManager* gpMouseManager;

// Graphics shutdown releases these three cursor surfaces.
extern IDirectDrawSurface* MouseSurface;
extern IDirectDrawSurface* SaveMouseSurface;
extern IDirectDrawSurface* MouseWorkSurface;

#endif
