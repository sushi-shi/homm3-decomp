#ifndef HOMM3_WINDOW_H
#define HOMM3_WINDOW_H

#include "va.h"

#include <vector>

class widget;
class textWidget;
class message;
class Bitmap16Bit;

// The retail table at 0x68c710 has 37 eight-byte rows.  SetWinText proves
// the byte/word/pointer field offsets (+0/+2/+4), while
// InitializeWinSetupText writes the final pointer column in seven source
// groups.  The names of the table and row type are Dreamcast publics/source
// evidence; the field spellings remain role names because no fieldlist was
// retained in the dump.
struct SWinSetup {
    unsigned char m_windowId;
    unsigned short m_widgetId;
    const char* m_text;
};
SIZE(SWinSetup, 8);

// One pooled empty rollover string shared by window::UpdateRollover and
// hero::initialize_hero's custom-name string reset.

// The rollover/right-click text pair CHeroWindowEx::SetHelpText hands
// to widget::set_help_text. Stride 8 is byte-proven by 0x5ff8e0's
// `lea edi,[8*eax]` row arithmetic and the +0/+4 field loads.
struct THelpText {
    const char* Rollover;
    const char* RightClick;
};

// The 800x600 desktop (homm2's WindowConstant idiom at 640x480);
// names provisional.
enum EWindowMetrics {
    WINDOW_SCREEN_WIDTH = 800,
    WINDOW_SCREEN_HEIGHT = 600
};

// PROVEN layout (retail ctor 0x5fe9f0 stores every member; the DC
// fieldlist names them, offsets shifted only by the STLport->VC6
// vector width): priority@4, nextWindow@8, prevWindow@0xc, type@0x10,
// status@0x14, x@0x18, y@0x1c, width@0x20, height@0x24,
// headWidget@0x28, tailWidget@0x2c, Widgets@0x30 (VC6 vector, 16 B),
// focusId@0x40, background@0x44, sleepCount@0x48 - a retail-only sleep
// nesting counter (SleepAllWidgets increments/decrements it around
// virtual slot 8). Total 0x4c.

// Virtual roster BYTE-PROVEN by the retail heroWindow vtable 0x243cc4
// (config/retail/vtables.tsv: 9 slots; every slot's target is in
// config/retail/reloc-evidence.tsv 0x243cc4..0x243ce4):
//   0  sdd 0x5fea50 (~heroWindow 0x5fea80)   1  Open 0x5feae0
//   2  Close 0x5fec60                        3  handle_message 0x4ec560
//   4  handle_widget_hover 0x485d80 - the ICF-folded `ret 4`, so it
//      takes exactly one stack argument
//   5  DrawWindow 0x5ff020
//   6  0x5ff460 - masks ONE uchar argument and tail-calls
//      heroWindowManager::DoDialog(this, 0x5ff500, arg). DC's
//      DrawWindowX takes THREE arguments and has no retail row, so
//      slot 6 is DC's DoModal(unsigned char fadeIn) - the only
//      one-argument roster entry left in that bracket.
//   7  AddWidgetsToMessageStream 0x5ff570
//   8  0x5ff5f0 - retail-only, unsigned char arg, the per-widget twin
//      of SleepAllWidgets; reached only through SleepAllWidgets.
class heroWindow {
public:
    // The m_type flag bits: Dreamcast CodeView's heroWindow::TAttribute
    // (NORMAL 0, BACKDROP 1, SAVEBACK 2, DIALOG 4, NOSAVEBACK 8,
    // DROP_SHADOW 16); the members retail uses are declared. BACKDROP and
    // SAVEBACK are byte-proven in Open/Close (homm2's WindowFlag values);
    // DROP_SHADOW pads SaveBackground's grab by 8 pixels and makes Open
    // draw the two-pass edge shadow.
    enum TAttribute {
        BACKDROP = 1,
        SAVEBACK = 2,
        DROP_SHADOW = 0x10
    };
    // The m_status bits: Dreamcast CodeView's heroWindow::TStatus; the
    // constructor and the widget teardown reset to NO_STATUS, Open/Close
    // test and assign VISIBLE.
    enum TStatus {
        NO_STATUS = 0,
        VISIBLE = 1,
        CORRUPT = 2
    };

    // The widget-id range a whole-window draw or broadcast covers:
    // Dreamcast CodeView heroWindow::__unnamed (0x1a55) MIN_WIDGET_ID and
    // MAX_WIDGET_ID (homm2's WindowDrawId lineage, same values).
    enum {
        MIN_WIDGET_ID = -0xffff,
        MAX_WIDGET_ID = 0xffff
    };
    heroWindow(int winX, int winY, int winWidth, int winHeight, unsigned winType);
    void MoveWindow(int deltaX, int deltaY);
    void CenterWindow(int centerX, int centerY);
    int BroadcastMessage(message& msg);
    int BroadcastMessage(int id, int codeX, int codeY, int extra);
    int WidgetSetStatus(int id, int status);
    int WidgetClearStatus(int id, int status);
    widget* findWidgetPtr(int mx, int my) const;
    int findWidget(int mx, int my) const;
    void AddWidget(widget* newWidget, int newPriority);
    void RemoveWidget(widget* killWidget);
    // Dreamcast declares ExpungeWidgets here and never calls it; no native image has
    // a body.
    void ExpungeWidgets();
    void RemoveAndDeleteWidget(int inID);
    void EnableAllWidgets(unsigned char enable);
    widget* GetWidget(int id);
    void SetFocus(int id);
    // Dreamcast declares GetFocus here and never calls it; no native image has
    // a body.
    int GetFocus();

protected:
    // DC: protected STATIC (no vfptr slot). /Gr makes it fastcall, which
    // is exactly the TDialogHandler shape DoModal hands to DoDialog.
    static int HeroWindowHandler(message& msg);

private:
    int SaveBackground();
    void RestoreBackground(unsigned char update);

public:
    void sleepAllWidgets(unsigned char sleep);

    virtual ~heroWindow();
    // Original DC public ?Open@heroWindow@@UAAHH_N@Z proves bool update.
    virtual int Open(int newPriority, bool update);
    virtual void Close(unsigned char update);         // slot 2, retail 0x5fec60
    virtual int handle_message(message& msg);         // slot 3, folded onto 0x4ec560
    virtual void handle_widget_hover(widget* current);      // slot 4, folded onto 0x485d80
    // Original DC DrawWindow@@UAAX_NHH@Z proves bool despite lowered 0x20.
    virtual void DrawWindow(bool update, int iLowID, int iHighID);
    // DC DoModal's UAAX_N public and all three overrides prove void(bool).
    // Retail callers discard EAX; the dispatcher's residual value is not
    // a returned dialog result. The virtual slot remains unchanged.
    virtual void DoModal(bool fadeIn);

protected:
    void delete_widgets();
    virtual void AddWidgetsToMessageStream();

public:
    // Slot 8 is NOT pure - 0x5ff5f0 is a real heroWindow body in
    // window.obj's own band. It runs widget::sleep over the whole
    // Widgets vector, i.e. it is the window-wide half of the same
    // nest-counter/edge-hook pair SleepAllWidgets runs on m_sleepCount.
    virtual void onSleepChange(unsigned char on);           // slot 8, retail 0x5ff5f0, unidentified

    // DC field-list order: the data follows the methods, as in widget.
    int priority;
    heroWindow* nextWindow;
    heroWindow* prevWindow;
    unsigned int type;
    int status;
    int x;
    int y;
    int width;
    int height;
    widget* headWidget;
    widget* tailWidget;
    typedef std::vector<widget*> TWidgetVector;
    TWidgetVector Widgets;

protected:
    int focusId;

private:
    Bitmap16Bit* background;

public:
    int m_sleepCount;
};

// CHeroWindowEx - heroWindow plus a rollover latch. Layout PROVEN by
// the ctor 0x5ff640: it inlines heroWindow's ctor store-for-store,
// stores the DERIVED vtable 0x243ce8 at +0, and adds exactly one
// dword, [+0x4c] = -1. Total 0x50.

// Virtual roster BYTE-PROVEN by vtable 0x243ce8 (14 slots,
// config/retail/vtables.tsv; targets in reloc-evidence.tsv
// 0x243ce8..0x243d1c): slots 0-8 are heroWindow's, with slot 0 the
// class's own sdd 0x5ff6b0 and slot 3 overridden at 0x405680; then
//   9   WindowHandler       0x5ff820  (ret 4 - one message*)
//   10  ProcessHover        0x5ff6e0  (ret 8 - findWidgetPtr(x, y))
//   11  ProcessRightSelect  0x5ff790  (ret 4 - one widget id)
//   12  OnWidgetDeselect    0x559140  (`xor eax,eax; ret 8` - the
//       ordinary window.cpp body, ICF-folded with another retail owner)
//   13  GetRolloverWidget   0x5ff8d0  (`xor eax,eax; ret`)
// This CORRECTS the previous 1:1 DC-order mapping of the seven retail
// rows onto the seven DC roster entries: the sdd sits second (the
// widget/heroWindow placement), OnWidgetDeselect has no distinct retail
// row here, and the three claims in between were each one slot low.
class CHeroWindowEx : public heroWindow {
public:
    CHeroWindowEx(int winX, int winY, int winWidth, int winHeight, unsigned winType);

    VA(0x00405680, 0x10)
    DC_ADDRESS(0x002dcc, 0x16)
    MAC_ADDRESS(0x005c18, 0x2c)  // shared slot-3 header forwarder
    DC_LOC(210, 1)
    virtual int handle_message(message& msg)
    {
        return WindowHandler(msg);
    }
    virtual int WindowHandler(message& msg);                            // slot 9
    virtual bool ProcessHover(int mouseX, int mouseY);         // slot 10
    virtual bool ProcessRightSelect(int id);                   // slot 11
    // Original SetHelpText@@QAAXPAUTHelpText@@HH_N forwards a bool.
    void SetHelpText(THelpText* pHelpText, int start, int stop, bool copyText);

protected:
    int m_lastIMHoverID;   // +0x4c, -1 in the ctor, latched by ProcessHover

    virtual int OnWidgetDeselect(int id, bool& bExitFlag);  // slot 12
    virtual textWidget* GetRolloverWidget();                            // slot 13
};

bool InitializeWinSetupText();
void SetWinText(heroWindow* win, int winId);

#endif  /* HOMM3_WINDOW_H */
