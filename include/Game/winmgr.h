#ifndef HOMM3_WINMGR_H
#define HOMM3_WINMGR_H

#include "va.h"

#include "basemgr.h"
#include "message.h"
#include "struct.h"

class Bitmap16Bit;
class Bitmap816;
class heroWindow;

// The dialog pump's per-message handler: retail calls it through
// `lea ecx,[msg]; call [ebp+0xc]` - one argument, no stack, i.e. the
// /Gr default fastcall applied to a function pointer. Returns an
// EMessageDispatchResult.
typedef int (*TDialogHandler)(message& msg);

// heroWindowManager::dialogReturn's domain: only the byte-proven
// value is listed (AppWndProc's WM_CLOSE confirm test at 0x4f7cb9);
// NH3API window_manager.hpp DialogReturnType spelling - the roster
// grows as consumers prove values.
enum EDialogReturnType {
    DIALOG_RETURN_TIMEOUT = 9999,
    // The exit button's id and reply in the windows that close without a
    // choice. recruitUnit::Open and close broadcast a dim and its undo to
    // this id in every window beneath the recruit dialog.
    DIALOG_RETURN_CLOSE = 0x7800,
    DIALOG_RETURN_CANCEL = 0x7801,
    DIALOG_RETURN_OK = 0x7802,
    DIALOG_RETURN_ACCEPT = 0x7805,
    // ACCEPT's partner in the iMBType-2 yes/no pair, byte-proven by the
    // two wandering-stack refusals: advManager::monsters_join (0x4a7000)
    // and monsters_sell_out (0x4a7250) both ask with iMBType 2 and take
    // the DECLINE arm on 0x7806, where monsters_flee (0x4a6df0) tests the
    // same dialog's reply against 0x7805 to take the ACCEPT arm.
    // StartLocalPlayerTurn takes the DECLINE arm of the gosolo hand-back
    // dialog on the same value.
    DIALOG_RETURN_DECLINE = 0x7806,
    // The two picture-choice replies of the iMBType-10 dialog, byte-proven
    // by advManager::DoEventWarSchool (0x4a7a40): it offers the two
    // primary-skill pictures 0x1f and 0x20 as iResType1/iResType2 and then
    // switches the reply over 0x7801 / 0x7809 / 0x780a, taking the FIRST
    // picture on 0x7809 and the second on 0x780a. Ordinal spellings - the
    // pairing is proven, the words are not attested.
    DIALOG_RETURN_CHOICE_1 = 0x7809,
    DIALOG_RETURN_CHOICE_2 = 0x780a
};

// heroWindowManager (Dreamcast size 104). DC puts dialogReturn@56,
// lastHover@60, lastHoverAK@64, screenBitmap@68; retail
// widget::Dim reads the screen at [gpWindowManager+0x40], so retail
// dropped one of the two hover ints.
class heroWindowManager : public baseManager {
public:
    // +0x38: NormalDialog's result slot (AppWndProc's WM_CLOSE tests
    // it against 0x7805, the confirm-OK command).
    int dialogReturn;
    // +0x3c: DC's lastHover (members.csv heroWindowManager@60), the
    // first of DC's lastHover/lastHoverAK pair - retail dropped the
    // second, which is why screenBitmap lands at 0x40 here and 68
    // there. Byte-proven: DoDialog stores -1 into it right before
    // AddWindow, exactly where the buka twin writes m_lastHoverId.
    // Native heroWindowManager field list 0x1893 proves lastHover public.
    int lastHover;
    Bitmap16Bit* screenBitmap;
    // Original public const statics: ScreenLimits and NullLimits.
    static const SLimitData ScreenLimits;
    static const SLimitData NullLimits;
    int colorCyclingOn;
    unsigned char isWaitingForFadeIn;
    // +0x4c: the manager's SECOND owned bitmap. Byte-proven by Close
    // (0x6022d0), which deletes it through the same virtual slot-0 +
    // flag-1 tail it uses on screenBitmap, and it is the only member
    // besides screenBitmap the destructor path touches - the fizzle
    // source the Save/Release pair works on. Dreamcast supplies the
    // bmpFizzleSource member name.
    Bitmap16Bit* bmpFizzleSource;
    heroWindowManager();
    virtual int Open(int newPriority);
    virtual void Close();
    virtual int Main(message& msg);
    void AddWindow(heroWindow* newWindow, int newPriority,
                   bool update);
    void RemoveWindow(heroWindow* killWindow);
    int BroadcastMessage(int msgId, int msgCodeX, int msgCodeY, int msgExtra);
    int DoDialog(heroWindow* dialogWindow, TDialogHandler dialogFunction,
                 int fadeIn);
    int DoDialogDraw(heroWindow* dialogWindow, TDialogHandler dialogFunction,
                     TDialogHandler dialogDrawFunction, int fadeIn);
    void DoQuickView(heroWindow* window);
    void sleepAllWindows(unsigned char sleep);
    // Original: heroWindowManager::UpdateScreen; DC winmgr.cpp:844 and :856.
    // Dreamcast has a separate no-argument body (dc 0x19b1f0, 0x3e bytes)
    // that translates its combat viewport. Complete has one 800x600 client
    // surface and no such body: every `UpdateScreen()` caller, in every TU,
    // passes 0, 0, 800, 600 to this function (Mac 0x0186d8 and 0x1a61c0 load
    // the same four arguments ahead of the call to 0x20df2c). The full-screen
    // form is the default arguments, not an in-class forwarding overload:
    // - a forwarding overload is one more inline candidate at each call and
    //   leaves its four argument tuples out of the caller's cost. VC6 then
    //   charges swapManager::DrawSwapWin 47 where retail's expansions in
    //   OnWidgetDeselect need 52..64 (55 with the defaults), so IsLeftHero
    //   was expanded inside GetOtherHero and CNetMsg's constructor called;
    // - with the defaults OnWidgetDeselect (88.95%), IsLeftHero (0%, no
    //   body emitted) and advManager::SetHeroContext (96.65%) are exact, and
    //   the other 35 no-argument callers in 16 units keep their bytes.
    void UpdateScreen(int x = 0, int y = 0, int width = 800, int height = 600);
    // Dreamcast's heroWindowManager declares UpdateScreen(const SLimitData&)
    // with the rectangle overloads of the fizzle functions below (WinMgr.h)
    // and emits no body for it. combatManager::UpdateCombatArea's extent
    // overload is its caller here; every function of the 84 units that
    // include this header keeps its bytes with it.
    // The DC declaration survives, but no body source location does.
    // Header ownership is provisional; no source order is claimed.
    // @dc-declaration-only: 0x1889
    void UpdateScreen(const SLimitData& limits)
    {
        UpdateScreen(limits.iMinX, limits.iMinY, limits.Width(), limits.Height());
    }
    void ScreenShot();
    void SaveFizzleSource(int startX, int startY, int width, int height);
    void FizzleForward(int startX, int startY, int width, int height, int iFadeTime);
    void NextFlashFrame(int startX, int startY, int width, int height, int iFadeTime);
    void Flash(int startX, int startY, int width, int height, int iFadeTime);
    void FadeBlit(int sx, int sy, int sw, int sh, const Bitmap816* src_bmp,
                  int dx, int dy, unsigned char tblit, int nframes, int period);
    // Dreamcast declares DissolveBlit here and never calls it; no native image has
    // a body.
    void DissolveBlit(int, int, int, int, const Bitmap816*, int, int, bool,
                      unsigned long);
    void FadeScreen(int inOut, int speed, unsigned char expect_fadein);
    void SaveFizzleSourceX(int startX, int startY, int width, int height);
    void FizzleForwardX(int startX, int startY, int width, int height,
                        int iFadeTime);

    // Original: heroWindowManager::SaveFizzleSource; WinMgr.h:181
    DC_ADDRESS(0x0230bc, 0x48)
    void SaveFizzleSource(const SLimitData& limits)
    {
        SaveFizzleSource(limits.iMinX, limits.iMinY,
                         limits.Width(), limits.Height());
    }

    // Original: heroWindowManager::FizzleForward; WinMgr.h:187
    DC_ADDRESS(0x023104, 0x50)
    void FizzleForward(const SLimitData& limits, int fadeTime)
    {
        FizzleForward(limits.iMinX, limits.iMinY,
                      limits.Width(), limits.Height(), fadeTime);
    }

    // DC WinMgr.h:193..200 proves the const-reference
    // rectangle overloads and their Width/Height calls. Complete uses the X
    // pixel path at the adventure-spell sites as well as in combat drawing.
    DC_ADDRESS(0x070af0, 0x50)
    void FizzleForwardX(const SLimitData& limits, int fadeTime)
    {
        FizzleForwardX(limits.iMinX, limits.iMinY,
                       limits.Width(), limits.Height(), fadeTime);
    }

    DC_ADDRESS(0x070b40, 0x48)
    void SaveFizzleSourceX(const SLimitData& limits)
    {
        SaveFizzleSourceX(limits.iMinX, limits.iMinY,
                          limits.Width(), limits.Height());
    }
    // 0x6030c0, the fizzle buffer's release. Order-mapped between
    // FizzleForwardX and FadeToBlack and byte-shaped: it deletes
    // bmpFizzleSource through the virtual slot-0 tail and nulls it.
    void ReleaseFizzleSource();
    int ConvertToHover(message& msg);
    void FadeToBlack(int speed, unsigned char expect_fadein);
    void FadeFromBlack(int speed);

private:
    void BlitToScreenWithPointer(int x, int y, int w, int h);
    // Dreamcast declares BlitToScreen here and never calls it; no native image has
    // a body.
    void BlitToScreen(int x, int y, int w, int h);

    // The window list, byte-proven by RemoveWindow: headWindow@0x50,
    // tailWindow@0x54, lastActive@0x58, activeWindow@0x5c.
    heroWindow* headWindow;
    heroWindow* tailWindow;

public:
    heroWindow* lastActive;
    heroWindow* activeWindow;
};

// Retail .bss 0x699280 (DC ?gpWindowManager@@3PAVheroWindowManager@@A),
// defined in kb.cpp.
DATA(0x00699280) extern heroWindowManager* gpWindowManager;

// Three cross-TU dialog globals DoDialog drives, defined in winmgr.cpp.
//   0x6989cc  DC public ?gbInDialog@@3HA (int) - set 1 on entry, 0 on
//             the level-1 cleanup, both normal and unwind paths.
//   0x698a1c  DC public ?gbSendMouseMoveMessages@@3HA (int) - gates
//             whether MESSAGE_MOUSE_MOVE reaches the dialog window.
//   0x6aad20  the dialog nest counter: 0->1 arms SetNoDialogMenus(0),
//             1->0 fires SetNoDialogMenus(1). No DC public; the name is
//             homm2(buka) BASE lineage (iDialogNestCount), PROVISIONAL.
extern int gbInDialog;
extern int gbSendMouseMoveMessages;
extern int g_dialogNestCount;

// Shared absolute deadline consumed by modal-dialog handlers, defined in
// levelupwindow.cpp.
extern unsigned long giDialogTimeout;

#endif  /* HOMM3_WINMGR_H */
