#ifndef HOMM3_MOUSEMGR_H
#define HOMM3_MOUSEMGR_H

#include "platform.h"

#include "basemgr.h"
#include "csprite.h"

struct IDirectDrawSurface;

static bool DDSetFullScreenStatus(int newStatus);

// button::Main pumps messages through the inherited baseManager::Main
// slot. The animated-pointer sprite is a plain CSprite: the three fields
// CheckUpdate walks are csprite.h's s, numSequences and validSeqMask at
// exactly those offsets, and SetPointer both releases the old one through
// virtual slot 1 (CSprite::Dispose) and refills the field from
// ResourceManager::GetSprite - which returns CSprite*.

class mouseManager : public baseManager {
public:
    // Set holds the current set - the ctor's -1 store is
    // INVALID_SET/SAME_SET, and CheckUpdate's frame-cycling gate fires
    // on SPELL_SET, the one animated pointer family.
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
    // The written destructor belongs in mousemgr.cpp; its expansion inside a
    // generated wrapper does not imply header ownership.
    virtual int Open(int newPriority);
    virtual void Close();
    virtual int Main(message& msg);
    virtual ~mouseManager();
    void HidePointer();
    void ShowPointer(bool force);
    void SetPointer(int new_frame, EPointerSet new_set);
    void MouseCoords(int& x, int& y);
    void Update(bool bForceIt);
    void CheckUpdate();

    int Enable() { return DisableCount; }

    int Disable() { return DisableCount; }

    bool IsVis() const;
    int GetFrame() const;
    EPointerSet GetSet() const;
    int bNoChangePointer;

private:
    bool isBusy() const { return Busy != 0; }

    void SaveAndDraw(IDirectDrawSurface* dst_surface,
                     IDirectDrawSurface* save_surface,
                     const RECT& dst_rect, int x, int y);
    void RestoreUnderlying(IDirectDrawSurface* surface,
                           const RECT& dst_rect);

public:
    // Complete's Windows-only blit in wingraph.cpp reads LastDraw, Sprite,
    // ImageX/ImageY and Busy directly, and the natives show no public
    // accessor for them.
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

    bool SystemPointerIsOn;

    int iHideCount;

public:
    // The members moved within the PC layout.
    int CurrentX;
    int CurrentY;

private:
    // Ordinary helper used by Update and ShowPointer.
    void GetPointerPosition();

public:
    int Busy;

private:
    CRITICAL_SECTION CriticalSection;

public:
    friend bool DDSetFullScreenStatus(int newStatus);
    void ShowSystemCursor(bool show_it);
    void Reset();

private:
    void LoadFrame(int new_frame);
};

inline int mouseManager::GetFrame() const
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

// The three DirectDraw surfaces owned and loaded by mousemgr.cpp. The
// wingraph lifecycle releases the same cells during graphics shutdown.
extern IDirectDrawSurface* MouseSurface;
extern IDirectDrawSurface* SaveMouseSurface;
extern IDirectDrawSurface* MouseWorkSurface;

#endif
