#ifndef HOMM3_WINMGR_H
#define HOMM3_WINMGR_H

#include "basemgr.h"
#include "message.h"
#include "struct.h"

class Bitmap16Bit;
class Bitmap816;
class heroWindow;

// The dialog pump's per-message handler. Returns an
// EMessageDispatchResult.
typedef int (*TDialogHandler)(message& msg);

enum EDialogReturnType {
    DIALOG_RETURN_TIMEOUT = 9999,
    // The exit button's id and reply in the windows that close without a
    // choice. recruitUnit::Open and close broadcast a dim and its undo to
    // this id in every window beneath the recruit dialog.
    DIALOG_RETURN_CLOSE = 0x7800,
    DIALOG_RETURN_CANCEL = 0x7801,
    DIALOG_RETURN_OK = 0x7802,
    DIALOG_RETURN_ACCEPT = 0x7805,
    // StartLocalPlayerTurn takes the DECLINE arm of the gosolo hand-back
    // dialog on the same value.
    DIALOG_RETURN_DECLINE = 0x7806,
    DIALOG_RETURN_CHOICE_1 = 0x7809,
    DIALOG_RETURN_CHOICE_2 = 0x780a
};

class heroWindowManager : public baseManager {
public:
    heroWindowManager();
    virtual int Open(int newPriority);
    virtual void Close();
    virtual int Main(message& msg);
    void AddWindow(heroWindow* newWindow, int newPriority,
                   bool update);
    void RemoveWindow(heroWindow* killWindow);
    int BroadcastMessage(int msgId, int msgCodeX, int msgCodeY, int msgExtra);
    int DoDialog(heroWindow* dialogWindow, TDialogHandler dialogFunction,
                 int bFadeIn);
    int DoDialogDraw(heroWindow* dialogWindow, TDialogHandler dialogFunction,
                     TDialogHandler dialogDrawFunction, int bFadeIn);
    void DoQuickView(heroWindow* window);
    // NormalDialog's result slot (AppWndProc's WM_CLOSE tests it
    // against 0x7805, the confirm-OK command).
    int dialogReturn;
    int lastHover;
    Bitmap16Bit* screenBitmap;
    static const SLimitData ScreenLimits;
    static const SLimitData NullLimits;
    int colorCyclingOn;
    bool isWaitingForFadeIn;

private:
    // The manager's SECOND owned bitmap.

    Bitmap16Bit* bmpFizzleSource;

public:
    void sleepAllWindows(bool sleep);
    void UpdateScreen(int x = 0, int y = 0, int width = 800, int height = 600);
    void UpdateScreen(const SLimitData& limits)
    {
        UpdateScreen(limits.iMinX, limits.iMinY, limits.Width(), limits.Height());
    }
    void FadeScreen(int inOut, int speed, bool expect_fadein);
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
    void BlitToScreen(int x, int y, int w, int h);

    heroWindow* headWindow;
    heroWindow* tailWindow;

public:
    heroWindow* lastActive;
    heroWindow* activeWindow;
};

inline void heroWindowManager::FizzleForwardX(const SLimitData& limits, int fadeTime)
{
    FizzleForwardX(limits.iMinX, limits.iMinY,
                   limits.Width(), limits.Height(), fadeTime);
}

inline void heroWindowManager::SaveFizzleSourceX(const SLimitData& limits)
{
    SaveFizzleSourceX(limits.iMinX, limits.iMinY,
                      limits.Width(), limits.Height());
}

extern heroWindowManager* gpWindowManager;

extern int gbInDialog;
extern int gbSendMouseMoveMessages;
extern int g_dialogNestCount;

// Shared absolute deadline consumed by modal-dialog handlers, defined in
// levelupwindow.cpp.
extern unsigned long giDialogTimeout;

#endif
