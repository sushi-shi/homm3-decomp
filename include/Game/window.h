#ifndef HOMM3_WINDOW_H
#define HOMM3_WINDOW_H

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
    heroWindow(int winX, int winY, int winWidth, int winHeight, unsigned winType);
    void MoveWindow(int deltaX, int deltaY);
    void CenterWindow(int centerX = DIALOG_CENTER, int centerY = DIALOG_CENTER);
    // Whether a screen point lies in the window.
    bool Contains(int pointX, int pointY) const
    {
        return pointX >= x && pointX < x + width && pointY >= y
            && pointY < y + height;
    }
    int BroadcastMessage(message& msg);
    int BroadcastMessage(int id, int codeX, int codeY, int extra);
    int WidgetSetStatus(int id, int status);
    int WidgetClearStatus(int id, int status);
    widget* findWidgetPtr(int mx, int my) const;
    int findWidget(int mx, int my) const;
    void AddWidget(widget* newWidget, int newPriority);
    void RemoveWidget(widget* killWidget);
    void ExpungeWidgets();
    void RemoveAndDeleteWidget(int inID);
    void EnableAllWidgets(bool enable);
    widget* GetWidget(int id);
    void SetFocus(int id);
    int GetFocus();

protected:
    static int HeroWindowHandler(message& msg);

private:
    enum { DropShadowXOffset = 8, DropShadowYOffset = 8 };
    int SaveBackground();
    void RestoreBackground(bool update);

    // The decorations of a screen larger than the canvas.
    bool IsDecorated() const;
    bool CoversScreen() const;
    void GetOuterRect(int& outerX, int& outerY, int& outerWidth,
                      int& outerHeight) const;
    void DrawDecorations();
    void DrawDropShadow();
    void UpdateWindowArea();

public:
    void Sleep(bool sleep);
    // The window manager skips sleeping windows.
    bool IsAsleep() const { return m_sleepCount > 0; }

    virtual ~heroWindow();
    virtual int Open(int newPriority, bool update);
    virtual void Close(bool update);
    virtual int handle_message(message& msg);
    virtual void handle_widget_hover(widget* current);
    // With no ID range the window draws every widget.
    virtual void DrawWindow(bool update, int iLowID = MIN_WIDGET_ID,
                            int iHighID = MAX_WIDGET_ID);
    virtual void DoModal(bool fadeIn);
    // Make the open window taller or shorter where it stands: the screen it
    // covered comes back from the saved background, then its decorations
    // and its widgets are drawn at the new height. The caller redraws
    // anything else it painted into the window.
    void SetHeight(int newHeight);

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

    virtual int handle_message(message& msg)
    {
        return WindowHandler(msg);
    }
    virtual int WindowHandler(message& msg);
    virtual bool ProcessHover(int mouseX, int mouseY);
    virtual bool ProcessRightSelect(int id);
    void SetHelpText(THelpText* pHelpText, int start, int stop, bool copyText);

protected:
    int m_lastIMHoverID;

    virtual int OnWidgetDeselect(int id, bool& bExitFlag);
    virtual textWidget* GetRolloverWidget();
};

bool InitializeWinSetupText();
void SetWinText(heroWindow* win, int winId);

#endif
