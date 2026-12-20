#ifndef HOMM3_WINDOW_H
#define HOMM3_WINDOW_H

#include "va.h"

#include <vector>

#include "screen.h"

class widget;
class textWidget;
struct message;
class Bitmap16Bit;

// AddWidget, AddWindow and AddManager choose the next priority after
// the tail of the list, starting at zero for an empty list.
const int APPEND_PRIORITY = -1;

// SetWinText uses these IDs to select a section of jktext.txt.
enum EWindowTextId {
    WIN_TEXT_HERO = 6,
    WIN_TEXT_OVERVIEW = 9,
    WIN_TEXT_SHIPYARD = 12,
    WIN_TEXT_THIEVES_GUILD = 14,
    WIN_TEXT_TAVERN = 22,
    WIN_TEXT_GATE = 24,
    WIN_TEXT_BLACKSMITH = 25
};

// Each setup row assigns a text resource to a widget in one window.
struct SWinSetup {
    unsigned char m_windowId;
    unsigned short m_widgetId;
    const char* m_text;
};
SIZE(SWinSetup, 8);

// SetHelpText assigns both messages to the same widget.
struct THelpText {
    const char* Rollover;
    const char* RightClick;
};

// A window links its widgets in drawing order and can save the part
// of the screen it covers.
//
// Evidence: Windows has nine slots. The single argument at 0x5ff460
// identifies DoModal, where DrawWindowX on DC would take three.
class heroWindow {
public:
    // DROP_SHADOW extends the saved background by eight pixels to the
    // right and below the window.
    enum TAttribute {
        NORMAL = 0,
        BACKDROP = 1,
        SAVEBACK = 2,
        DIALOG = 4,
        NOSAVEBACK = 8,
        DROP_SHADOW = 0x10
    };
    enum TStatus {
        NO_STATUS = 0,
        VISIBLE = 1,
        CORRUPT = 2
    };

    // An inclusive range for drawing or messaging every widget.
    enum {
        MIN_WIDGET_ID = -0xffff,
        MAX_WIDGET_ID = 0xffff
    };
    heroWindow(int winX, int winY, int winWidth, int winHeight, unsigned winType);
    void MoveWindow(int deltaX, int deltaY);
    void CenterWindow(int centerX = -1, int centerY = -1);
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
    void EnableAllWidgets(bool enable);
    widget* GetWidget(int id);
    void SetFocus(int id);
    // Dreamcast declares GetFocus here and never calls it; no native image has
    // a body.
    int GetFocus();

protected:
    static int HeroWindowHandler(message& msg);

private:
    enum { DropShadowXOffset = 8, DropShadowYOffset = 8 };
    int SaveBackground();
    void RestoreBackground(bool update);

public:
    void Sleep(bool sleep);
    // The window manager skips sleeping windows.
    bool IsAsleep() const { return m_sleepCount > 0; }

    virtual ~heroWindow();
    virtual int Open(int newPriority, bool update);
    virtual void Close(bool update);         // slot 2, retail 0x5fec60
    virtual int handle_message(message& msg);         // slot 3, folded onto 0x4ec560
    virtual void handle_widget_hover(widget* current);      // slot 4, folded onto 0x485d80
    // With no ID range the window draws every widget.
    virtual void DrawWindow(bool update, int iLowID = MIN_WIDGET_ID,
                            int iHighID = MAX_WIDGET_ID);
    virtual void DoModal(bool fadeIn);

protected:
    void delete_widgets();
    virtual void AddWidgetsToMessageStream();

    virtual void OnSleep(bool goToSleep);

public:
    int priority;
    heroWindow* nextWindow;
    heroWindow* prevWindow;
    unsigned int type;
    TStatus status;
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

// Tracks the last widget under the pointer for rollover and help messages.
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
    void SetHelpText(THelpText* pHelpText, int start, int stop, bool copyText);

protected:
    int m_lastIMHoverID; // -1 when no widget is under the pointer

    virtual int OnWidgetDeselect(int id, bool& bExitFlag);  // slot 12
    virtual textWidget* GetRolloverWidget();                            // slot 13
};

bool InitializeWinSetupText();
void SetWinText(heroWindow* win, int winId);

#endif  /* HOMM3_WINDOW_H */
