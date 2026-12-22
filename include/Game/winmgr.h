#ifndef HOMM3_WINMGR_H
#define HOMM3_WINMGR_H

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

// Where a fade runs in the HD edition. Without its data folder every fade
// runs. With it, a screen of at least 808 x 608 keeps its frames and
// backdrop, so windows change without a fade; on a smaller screen the
// fades run when UI.DarkTransitions is on.
enum EScreenFadeScope {
    // Small screens with UI.DarkTransitions on.
    FADE_ON_SMALL_SCREENS,
    // Every screen: the adventure map's fades from and to its loading
    // screen.
    FADE_ON_ANY_SCREEN,
    // Never in the HD edition: the fade to black that closes a battle.
    FADE_ONLY_WITHOUT_HD
};

// All callers pass the same speed. Both fades use fixed frame timing.
const int DEFAULT_FADE_SPEED = 4;

// FizzleForwardX and Flash each supply their own duration.
const int USE_DEFAULT_FADE_TIME = -1;

class heroWindowManager HOMM3_FINAL : public baseManager {
public:
#if HOMM3_TEST_DRIVER
    // The test driver names the windows from the bottom up.
    friend class TTestDriver;
#endif
    heroWindowManager();
    virtual int Open(int newPriority);
    virtual void Close();
    virtual int Main(message& msg);
    void AddWindow(heroWindow* newWindow, int newPriority,
                   bool update);
    void RemoveWindow(heroWindow* killWindow);
    int BroadcastMessage(int msgId, int msgCodeX, int msgCodeY, int msgExtra);

    // A handler returns an EMessageDispatchResult for each message.
    typedef int (*TDialogHandler)(message& msg);

    int DoDialog(heroWindow* dialogWindow, TDialogHandler dialogFunction,
                 int bFadeIn = 0);
    int DoDialogDraw(heroWindow* dialogWindow, TDialogHandler dialogFunction,
                     TDialogHandler dialogDrawFunction, int bFadeIn);
    void DoQuickView(heroWindow* window);
    int dialogReturn;
    int lastHover;
    Bitmap16Bit* screenBitmap;
    static const SLimitData ScreenLimits;
    static const SLimitData NullLimits;
    int colorCyclingOn;
    bool isWaitingForFadeIn;

private:
    // Snapshot of the old image for a fizzle transition.
    Bitmap16Bit* bmpFizzleSource;

private:
    void SleepAllWindows(bool sleep);

public:
    // With no rectangle, update the whole screen.
    void UpdateScreen();
    void UpdateScreen(int x, int y, int width, int height);
    void UpdateScreen(const SLimitData& limits)
    {
        UpdateScreen(limits.iMinX, limits.iMinY, limits.Width(), limits.Height());
    }
    void FadeScreen(int inOut, int speed, bool expect_fadein,
                    EScreenFadeScope scope = FADE_ON_SMALL_SCREENS);
    void ScreenShot();
    void SaveFizzleSource(int startX, int startY, int width, int height);

    void SaveFizzleSource(const SLimitData& limits)
    {
        SaveFizzleSource(limits.iMinX, limits.iMinY,
                         limits.Width(), limits.Height());
    }
    void SaveFizzleSourceX(int startX, int startY, int width, int height);

    void SaveFizzleSourceX(const SLimitData& limits);
    void FizzleForwardX(int startX, int startY, int width, int height,
                        int iFadeTime);

    void FizzleForwardX(const SLimitData& limits, int fadeTime);
    void ReleaseFizzleSource();
    void FizzleForward(int startX, int startY, int width, int height, int iFadeTime);

    void FizzleForward(const SLimitData& limits, int fadeTime)
    {
        FizzleForward(limits.iMinX, limits.iMinY,
                      limits.Width(), limits.Height(), fadeTime);
    }
    void Flash(int startX, int startY, int width, int height, int iFadeTime);
    void NextFlashFrame(int startX, int startY, int width, int height, int iFadeTime);
    void FadeBlit(int sx, int sy, int sw, int sh, const Bitmap816* src_bmp,
                  int dx, int dy, bool tblit, int nframes, int period);
    void DissolveBlit(int, int, int, int, const Bitmap816*, int, int, bool,
                      unsigned long);
    int ConvertToHover(message& msg);
    void FadeToBlack(int speed, bool expect_fadein);
    void FadeFromBlack(int speed);

private:
    void BlitToScreenWithPointer(int x, int y, int w, int h);
    // FadeToBlack and FadeFromBlack with 32-bit screen pixels.
    void FadeScreen32(bool toBlack, bool expect_fadein);
    void BlitToScreen(int x, int y, int w, int h);

    heroWindow* headWindow;
    heroWindow* tailWindow;

public:
    // The window drawn last, above all others.
    heroWindow* TopWindow() const { return tailWindow; }
    heroWindow* lastActive;
    heroWindow* activeWindow;
};

inline void heroWindowManager::SaveFizzleSourceX(const SLimitData& limits)
{
    SaveFizzleSourceX(limits.iMinX, limits.iMinY,
                      limits.Width(), limits.Height());
}

inline void heroWindowManager::FizzleForwardX(const SLimitData& limits, int fadeTime)
{
    FizzleForwardX(limits.iMinX, limits.iMinY,
                   limits.Width(), limits.Height(), fadeTime);
}

extern heroWindowManager* gpWindowManager;

// Nested dialogs share the menu lock. Opening the first and closing
// the last dialog change the system menu state.
extern int gbInDialog;
extern int gbSendMouseMoveMessages;
extern int g_dialogNestCount;

// Shared absolute deadline consumed by modal-dialog handlers, defined in
// levelupwindow.cpp.
extern unsigned long giDialogTimeout;

#endif
