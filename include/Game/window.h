#ifndef HOMM3_WINDOW_H
#define HOMM3_WINDOW_H

#include <vector>

#include "fixed_ints.h"
#include "screen.h"

class widget;
class textWidget;
struct message;
class Bitmap16Bit;

// AddWidget, AddWindow and AddManager choose the next priority after
// the tail of the list, starting at zero for an empty list.
const i32 APPEND_PRIORITY = -1;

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
    u8 m_windowId;
    u16 m_widgetId;
    const char* m_text;
};

// SetHelpText assigns both messages to the same widget.
struct THelpText {
    const char* Rollover;
    const char* RightClick;
};

// A window links its widgets in drawing order and can save the part
// of the screen it covers.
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
        DROP_SHADOW = 0x10,
        // On a wide display: the window has the margins beside the game's
        // screen. Every other full-screen window stands between leather.
        WIDE_MAP = 0x10000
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
    heroWindow(i32 winX, i32 winY, i32 winWidth, i32 winHeight, u32 winType);
    void MoveWindow(i32 deltaX, i32 deltaY);
    void CenterWindow(i32 centerX = DIALOG_CENTER, i32 centerY = DIALOG_CENTER);
    i32 BroadcastMessage(message& msg);
    i32 BroadcastMessage(i32 id, i32 codeX, i32 codeY, intptr_t extra);
    i32 WidgetSetStatus(i32 id, i32 status);
    i32 WidgetClearStatus(i32 id, i32 status);
    widget* findWidgetPtr(i32 mx, i32 my) const;
    i32 findWidget(i32 mx, i32 my) const;
    void AddWidget(widget* newWidget, i32 newPriority);
    void RemoveWidget(widget* killWidget);
    void ExpungeWidgets();
    void RemoveAndDeleteWidget(i32 inID);
    void EnableAllWidgets(bool enable);
    widget* GetWidget(i32 id);
    void SetFocus(i32 id);
    i32 GetFocus();
    void ReplaceBackground();

protected:
    static i32 HeroWindowHandler(message& msg);

private:
    enum { DropShadowXOffset = 8, DropShadowYOffset = 8 };
    void DarkenShadow() const;
    i32 SaveBackground();
    void RestoreBackground(bool update);

public:
    void Sleep(bool sleep);
    // The window manager skips sleeping windows.
    bool IsAsleep() const { return m_sleepCount > 0; }
    bool IsFullScreen() const { return width >= SCREEN_WIDTH && height >= SCREEN_HEIGHT; }

    virtual ~heroWindow();
    virtual i32 Open(i32 newPriority, bool update);
    virtual void Close(bool update);
    virtual i32 handle_message(message& msg);
    virtual void handle_widget_hover(widget* current);
    // With no ID range the window draws every widget.
    virtual void DrawWindow(bool update, i32 iLowID = MIN_WIDGET_ID,
                            i32 iHighID = MAX_WIDGET_ID);
    virtual void DoModal(bool fadeIn);
    // Bring the area of these widgets from memory to the screen.
    void ShowWidgets(i32 lowId, i32 highId) const;
    void DrawReference();

protected:
    void delete_widgets();
    virtual void AddWidgetsToMessageStream();

    virtual void OnSleep(bool goToSleep);

public:
    i32 priority;
    heroWindow* nextWindow;
    heroWindow* prevWindow;
    u32 type;
    TStatus status;
    i32 x;
    i32 y;
    i32 width;
    i32 height;
    widget* headWidget;
    widget* tailWidget;
    typedef std::vector<widget*> TWidgetVector;
    TWidgetVector Widgets;

protected:
    i32 focusId;

private:
    Bitmap16Bit* background;

public:
    i32 m_sleepCount;
};

// Tracks the last widget under the pointer for rollover and help messages.
class CHeroWindowEx : public heroWindow {
public:
    CHeroWindowEx(i32 winX, i32 winY, i32 winWidth, i32 winHeight, u32 winType);

    virtual i32 handle_message(message& msg)
    {
        return WindowHandler(msg);
    }
    virtual i32 WindowHandler(message& msg);
    virtual bool ProcessHover(i32 mouseX, i32 mouseY);
    virtual bool ProcessRightSelect(i32 id);
    void SetHelpText(THelpText* pHelpText, i32 start, i32 stop, bool copyText);

protected:
    i32 m_lastIMHoverID;

    virtual i32 OnWidgetDeselect(i32 id, bool& bExitFlag);
    virtual textWidget* GetRolloverWidget();
};

bool InitializeWinSetupText();
void SetWinText(heroWindow* win, i32 winId);

#endif
