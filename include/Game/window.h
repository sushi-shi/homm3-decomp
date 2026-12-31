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
    //
    // The decorations from FRAMED on are drawn only on a screen larger
    // than the 800 x 600 canvas (TScreenGeometry::HasRoomForBackdrop).
    // FRAMED puts a 4-pixel frame round the window, with the shadow
    // round the frame. SCREEN_BACKDROP fills the screen round the canvas
    // with the backdrop first, DIM_SCREEN darkens the whole screen once
    // first; with either, SAVEBACK saves the whole screen and updates
    // cover it. NO_OPEN_UPDATE and NO_CLOSE_UPDATE leave the screen
    // update to the caller.
    enum TAttribute {
        NORMAL = 0,
        BACKDROP = 1,
        SAVEBACK = 2,
        DIALOG = 4,
        NOSAVEBACK = 8,
        DROP_SHADOW = 0x10,
        FRAMED = 0x20,
        SCREEN_BACKDROP = 0x40,
        DIM_SCREEN = 0x80,
        NO_OPEN_UPDATE = 0x100,
        NO_CLOSE_UPDATE = 0x200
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
    // Whether a screen point lies in the window.
    bool Contains(i32 pointX, i32 pointY) const
    {
        return pointX >= x && pointX < x + width && pointY >= y
            && pointY < y + height;
    }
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
    // Darken the screen under the window's shadow.
    void DrawDropShadow();

private:
    i32 SaveBackground();
    void RestoreBackground(bool update);

    // The decorations of a screen larger than the canvas.
    bool IsDecorated() const;
    bool CoversScreen() const;
    void GetOuterRect(i32& outerX, i32& outerY, i32& outerWidth,
                      i32& outerHeight) const;
    void DrawDecorations();
    void UpdateWindowArea();

public:
    // The drop shadow's width beside the window and height below it.
    enum { DropShadowXOffset = 8, DropShadowYOffset = 8 };

    void Sleep(bool sleep);
    // The window manager skips sleeping windows.
    bool IsAsleep() const { return m_sleepCount > 0; }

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
    // Make the open window taller or shorter where it stands: the screen it
    // covered comes back from the saved background, then its decorations
    // and its widgets are drawn at the new height. The caller redraws
    // anything else it painted into the window.
    void SetHeight(i32 newHeight);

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
