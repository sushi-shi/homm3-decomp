#ifndef HOMM3_MOUSEMGR_H
#define HOMM3_MOUSEMGR_H

#include "va.h"

#include "platform.h"

#include "basemgr.h"
#include "csprite.h"

struct IDirectDrawSurface;

// Declare the file-local friend before the class.
static bool DDSetFullScreenStatus(int iNewStatus);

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
        MAX_POINTER_SETS = 0x5
    };

    // crdeflt.DEF uses the same arrow for an idle pointer and a widget
    // rollover. The wait frame is 2 here and 1 in the adventure set.
    enum EDefaultPointer {
        DEFAULT_ARROW_POINTER = 0,
        DEFAULT_HOVER_POINTER = 1,
        DEFAULT_WAIT_POINTER = 2
    };

    mouseManager();
    virtual int Open(int newPriority);
    virtual void Close();  // slot 1, retail 0x50cc40
    virtual int Main(message& msg);  // slot 2, folded onto 0x4ec560
    virtual ~mouseManager();
    void HidePointer();
    void ShowPointer(bool force);
    void SetPointer(int new_frame, EPointerSet new_set);
    void MouseCoords(int& x, int& y);
    void Update(bool bForceIt);
    void CheckUpdate();

    // Both calls report the current count without changing it.
    DC_ADDRESS(0x01f0d0, 0xe)
    DC_LOC(189, 6)
    int Enable() { return DisableCount; }

    DC_ADDRESS(0x01f0e0, 0xe)
    DC_LOC(197, 4)
    int Disable() { return DisableCount; }

    bool IsVis() const;
    int GetFrame() const;
    EPointerSet GetSet() const;
    int bNoChangePointer;

private:
    enum { MAX_POINTERS = 144, MAX_POINTER_WIDTH = 64, MAX_POINTER_HEIGHT = 64 };

    // One click point per cursor frame, relative to the image origin.
    static POINT iHotSpot[MAX_POINTER_SETS][MAX_POINTERS];

    DC_ADDRESS(0x0ff774, 0xc)
    DC_LOC(204, 2)
    bool isBusy() const { return Busy != 0; }

    void SaveAndDraw(IDirectDrawSurface* dst_surface,
                     IDirectDrawSurface* save_surface,
                     const RECT& dst_rect, int x, int y);
    void RestoreUnderlying(IDirectDrawSurface* surface,
                           const RECT& dst_rect);

    RECT LastDraw;
    EPointerSet Set;
    int Frame;
    CSprite* Sprite;
    int ImageX;
    int ImageY;
    int DisableCount;

    bool SystemPointerIsOn;

    int iHideCount;

public:
    // Client coordinates of the click point.
    int CurrentX;
    int CurrentY;

private:
    void GetPointerPosition();

    int Busy;
    CRITICAL_SECTION CriticalSection;

public:
    // A display mode change reloads the cursor's current frame.
    friend bool DDSetFullScreenStatus(int iNewStatus);
    // Wait for the cursor before copying the screen.
    friend void RobAppBlit(tagRECT* comb_rect);
    void ShowSystemCursor(bool show_it);
    void Reset();                 // 0x50cc80

private:
    void LoadFrame(int new_frame);
};

DC_ADDRESS(0x01f0f0, 0xe)
DC_LOC(210, 3)
inline int mouseManager::GetFrame() const
{
    return Frame;
}

DC_ADDRESS(0x0e6eb4, 0x6)
DC_LOC(215, 2)
inline mouseManager::EPointerSet mouseManager::GetSet() const
{
    return Set;
}

DC_ADDRESS(0x038064, 0xa)
DC_LOC(221, 2)
inline bool mouseManager::IsVis() const
{
    return iHideCount == 0;
}

DATA(0x00699260) extern mouseManager* gpMouseManager;

// Graphics shutdown releases these three cursor surfaces.
extern IDirectDrawSurface* MouseSurface;         // 0x6aacc4
extern IDirectDrawSurface* SaveMouseSurface;     // 0x6aacc8
extern IDirectDrawSurface* MouseWorkSurface;  // 0x6aaccc

#endif  /* HOMM3_MOUSEMGR_H */
