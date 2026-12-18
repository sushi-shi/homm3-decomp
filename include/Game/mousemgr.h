#ifndef HOMM3_MOUSEMGR_H
#define HOMM3_MOUSEMGR_H

#include "va.h"

#include "platform.h"

#include "basemgr.h"
#include "csprite.h"

struct IDirectDrawSurface;

// DC DDSetFullScreenStatus is a (static) wingraph.cpp procedure; declare it
// static before mouseManager befriends it so the friend names that function.
static bool DDSetFullScreenStatus(int iNewStatus);

// button::Main pumps messages through the inherited baseManager::Main
// slot. Byte-proven by the retail ctor 0x50cb50: the baseManager base ends
// at 0x38 but the ctor strcpy's "mouseManager" into cMgrName at 0x14
// (baseManager's own field) and then fills its own tail - +0x34,
// +0x4c/+0x50 = -1, +0x54/+0x60 = 0, +0x68 = 1, +0x74 = 0,
// and a CRITICAL_SECTION at 0x78.
// The animated-pointer sprite is a plain CSprite: the three fields
// CheckUpdate walks (+0x1c, +0x28, +0x2c) are csprite.h's s,
// numSequences and validSeqMask at exactly those offsets, and
// SetPointer (0x50cca0) both releases the old one through virtual
// slot 1 (CSprite::Dispose) and refills the field from
// ResourceManager::GetSprite - which returns CSprite*.

class mouseManager : public baseManager {
public:
    // DC CodeView enum mouseManager::EPointerSet, verbatim (the kb.cpp
    // roster attests GetSet() returning it). Set holds the
    // current set - the ctor's -1 store is INVALID_SET/SAME_SET, and
    // CheckUpdate's frame-cycling gate fires on SPELL_SET, the one
    // animated pointer family.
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

    mouseManager();
    //   3 ??_GmouseManager 0x50cbc0, with ~mouseManager inlined into it.
    // The written destructor belongs in mousemgr.cpp (CodeView line 344);
    // its expansion inside a generated wrapper does not imply header ownership.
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

    // E:\gamedcs\MouseMgr.h:210/215. Dreamcast emits these header helpers in
    // kb.obj/adventuremapwindow.obj; Complete inlines both.
    // DC MouseMgr.h:189-200 (Enable/Disable) returns DisableCount without
    // mutating it in this build. SetPointer discards both results.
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

    // Five pointer sets, 144 frames per set, one POINT per frame
    // (?iHotSpot@mouseManager@@0PAY0IB@UtagPOINT@@A in Dreamcast, 129 frames).
    static POINT iHotSpot[MAX_POINTER_SETS][MAX_POINTERS];

    // DC MouseMgr.h:204/205: header-inline busy test.
    DC_ADDRESS(0x0ff774, 0xc)
    DC_LOC(204, 2)
    bool isBusy() const { return Busy != 0; }

    void SaveAndDraw(IDirectDrawSurface* dst_surface,
                     IDirectDrawSurface* save_surface,
                     const RECT& dst_rect, int x, int y);
    void RestoreUnderlying(IDirectDrawSurface* surface,
                           const RECT& dst_rect);

public:
    // Dreamcast makes these private. Complete's Windows-only blit in
    // wingraph.cpp reads LastDraw, Sprite and ImageX/ImageY directly, and
    // the natives show no public accessor for them.
    RECT LastDraw;

private:
    EPointerSet Set;
    int Frame;

public:
    CSprite* Sprite;
    int ImageX;
    int ImageY;

private:
    int DisableCount;

    // Byte, not int: CheckUpdate (0x50d680) reads it with `mov al,
    // byte ptr [esi+0x64]; test al,al` and stores 0/1 as byte writes.
    bool SystemPointerIsOn;

    int iHideCount;

public:
    // Original DC CurrentX/CurrentY were at +0x3c/+0x40; PC update stores
    // GetCursorPos/ScreenToClient results here, then subtracts the hotspot
    // to produce ImageX/ImageY. The members moved within the PC layout.
    int CurrentX;
    int CurrentY;

private:
    // DC mousemgr.cpp:934; ordinary helper used by Update and ShowPointer.
    void GetPointerPosition();

    int Busy;
    CRITICAL_SECTION CriticalSection;

public:
    // DC wingraph.cpp:1789 directly calls LoadFrame after GetFrame;
    // retail 0x601a00 retains that call. Preserve this specific friend.
    friend bool DDSetFullScreenStatus(int iNewStatus);
    // RobAppBlit waits on the private busy test: SoD 3.1 /Od 0x72bf10
    // calls ?isBusy@mouseManager@@ABE_NXZ (0x5bdba0, private const).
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

// Dreamcast mousemgr.h:221. MoveHero and RestoreMouse retain this source
// helper (the iHideCount test).
DC_ADDRESS(0x038064, 0xa)
DC_LOC(221, 2)
inline bool mouseManager::IsVis() const
{
    return iHideCount == 0;
}

DATA(0x00699260) extern mouseManager* gpMouseManager;

// The three DirectDraw surfaces owned and loaded by mousemgr.cpp. The
// wingraph lifecycle releases the same cells during graphics shutdown.
extern IDirectDrawSurface* MouseSurface;         // 0x6aacc4
extern IDirectDrawSurface* SaveMouseSurface;     // 0x6aacc8
extern IDirectDrawSurface* MouseWorkSurface;  // 0x6aaccc

#endif  /* HOMM3_MOUSEMGR_H */
