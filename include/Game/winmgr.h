#ifndef HOMM3_WINMGR_H
#define HOMM3_WINMGR_H

#include "fixed_ints.h"
#include "basemgr.h"
#include "message.h"
#include "screen.h"
#include "struct.h"

class Bitmap16Bit;
class Bitmap816;
class heroWindow;

// The campaign and scenario lists open the selection on a second click.
#define LIST_DOUBLE_CLICK_MS 400

// Each modal loop starts without a reply, even if a previous dialog
// just returned a button ID.
#define DIALOG_RETURN_NONE (-1)

// Modal dialogs return a button ID or a timeout.
enum EDialogReturnType {
    DIALOG_RETURN_TIMEOUT = 9999,
    // Recruiting temporarily dims this button in windows below the dialog.
    DIALOG_RETURN_CLOSE = 0x7800,
    DIALOG_RETURN_CANCEL = 0x7801,
    DIALOG_RETURN_OK = 0x7802,
    DIALOG_RETURN_ACCEPT = 0x7805,
    // Yes/no dialogs use ACCEPT and DECLINE.
    DIALOG_RETURN_DECLINE = 0x7806,
    // Picture choices return the selected image or CANCEL.
    DIALOG_RETURN_CHOICE_1 = 0x7809,
    DIALOG_RETURN_CHOICE_2 = 0x780a
};

enum EScreenFadeDirection {
    FADE_FROM_BLACK = 0,
    FADE_TO_BLACK = 1
};

// All callers pass the same speed. Both fades use fixed frame timing.
const i32 DEFAULT_FADE_SPEED = 4;

// FizzleForwardX and Flash each supply their own duration.
const i32 USE_DEFAULT_FADE_TIME = -1;

class heroWindowManager HOMM3_FINAL : public baseManager {
public:
    heroWindowManager();
    virtual i32 Open(i32 newPriority);
    virtual void Close();
    virtual i32 Main(message& msg);
    void AddWindow(heroWindow* newWindow, i32 newPriority,
                   bool update);
    void RemoveWindow(heroWindow* killWindow);
    i32 BroadcastMessage(i32 msgId, i32 msgCodeX, i32 msgCodeY, intptr_t msgExtra);

    // A handler returns an EMessageDispatchResult for each message.
    typedef i32 (*TDialogHandler)(message& msg);

    i32 DoDialog(heroWindow* dialogWindow, TDialogHandler dialogFunction,
                 i32 bFadeIn = 0);
    i32 DoDialogDraw(heroWindow* dialogWindow, TDialogHandler dialogFunction,
                     TDialogHandler dialogDrawFunction, i32 bFadeIn);
    void DoQuickView(heroWindow* window);
    i32 dialogReturn;
    i32 lastHover;
    Bitmap16Bit* screenBitmap;
    static const SLimitData ScreenLimits;
    static const SLimitData NullLimits;
    i32 colorCyclingOn;
    bool isWaitingForFadeIn;

private:
    // Snapshot of the old image for a fizzle transition.
    Bitmap16Bit* bmpFizzleSource;

private:
    void SleepAllWindows(bool sleep);

public:
    // With no rectangle, update the entire client area.
    void UpdateScreen(i32 x = 0, i32 y = 0, i32 width = SCREEN_WIDTH,
                      i32 height = SCREEN_HEIGHT);
    void UpdateScreen(const SLimitData& limits)
    {
        UpdateScreen(limits.iMinX, limits.iMinY, limits.Width(), limits.Height());
    }
    // The pointer's x for a window. Beside a window that fills the game's
    // screen the pointer holds to the edge.
    i32 PointerX(i32 x) const;
    bool IsTopWindow(const heroWindow* window) const;
    // Takes the width of a display that changed its shape, when it may.
    void FitScreen();
    void FadeScreen(i32 inOut, i32 speed, bool expect_fadein);
    void ScreenShot();
    void SaveFizzleSource(i32 startX, i32 startY, i32 width, i32 height);

    void SaveFizzleSource(const SLimitData& limits)
    {
        SaveFizzleSource(limits.iMinX, limits.iMinY,
                         limits.Width(), limits.Height());
    }
    void SaveFizzleSourceX(i32 startX, i32 startY, i32 width, i32 height);

    void SaveFizzleSourceX(const SLimitData& limits);
    void FizzleForwardX(i32 startX, i32 startY, i32 width, i32 height,
                        i32 iFadeTime);

    void FizzleForwardX(const SLimitData& limits, i32 fadeTime);
    void ReleaseFizzleSource();
    void FizzleForward(i32 startX, i32 startY, i32 width, i32 height, i32 iFadeTime);

    void FizzleForward(const SLimitData& limits, i32 fadeTime)
    {
        FizzleForward(limits.iMinX, limits.iMinY,
                      limits.Width(), limits.Height(), fadeTime);
    }
    void Flash(i32 startX, i32 startY, i32 width, i32 height, i32 iFadeTime);
    void NextFlashFrame(i32 startX, i32 startY, i32 width, i32 height, i32 iFadeTime);
    void FadeBlit(i32 sx, i32 sy, i32 sw, i32 sh, const Bitmap816* src_bmp,
                  i32 dx, i32 dy, bool tblit, i32 nframes, i32 period);
    void DissolveBlit(i32, i32, i32, i32, const Bitmap816*, i32, i32, bool,
                      u32);
    i32 ConvertToHover(message& msg);
    void FadeToBlack(i32 speed, bool expect_fadein);
    void FadeFromBlack(i32 speed);

private:
    bool MarginsAreOpenWithout(const heroWindow* leaving, bool& mapInStack) const;
    void OpenOrCloseMargins();
    void FrameMargins();
    Bitmap16Bit* CopyMargins() const;
    void DrawMargins(const Bitmap16Bit& margins);
    void SaveMargins();
    void RestoreMargins();
    void ForgetShownMargins();
    void BlitToScreenWithPointer(i32 x, i32 y, i32 w, i32 h);
    void BlitToScreen(i32 x, i32 y, i32 w, i32 h);

public:
    // For a full-screen window that is drawn and shown before it opens.
    void CloseMargins();
    // Shows a picture of the game's own screen. The frame that the display
    // still shows beside it stays, though the buffer has the map's margins.
    void UpdatePicture();
    heroWindow* GetTopWindow() const { return tailWindow; }

private:
    // The map beside a full-screen window that was opened on it.
    Bitmap16Bit* m_savedMargins;
    // The frame beside such a window while the display still shows it and the
    // map is back in the drawing buffer. NULL when both have the same.
    Bitmap16Bit* m_shownMargins;

    heroWindow* headWindow;
    heroWindow* tailWindow;

public:
    heroWindow* lastActive;
    heroWindow* activeWindow;
};

inline void heroWindowManager::SaveFizzleSourceX(const SLimitData& limits)
{
    SaveFizzleSourceX(limits.iMinX, limits.iMinY,
                      limits.Width(), limits.Height());
}

inline void heroWindowManager::FizzleForwardX(const SLimitData& limits, i32 fadeTime)
{
    FizzleForwardX(limits.iMinX, limits.iMinY,
                   limits.Width(), limits.Height(), fadeTime);
}

extern heroWindowManager* gpWindowManager;

// Nested dialogs share the menu lock. Opening the first and closing
// the last dialog change the system menu state.
extern i32 gbInDialog;
extern i32 gbSendMouseMoveMessages;
extern i32 iDialogNestCount;

// Shared absolute deadline consumed by modal-dialog handlers, defined in
// levelupwindow.cpp.
extern u32 giDialogTimeout;

#endif
