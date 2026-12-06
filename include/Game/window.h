#ifndef HOMM3_WINDOW_H
#define HOMM3_WINDOW_H

#include <vector>

class widget;
class textWidget;
class message;
class Bitmap16Bit;

// The table has 37 eight-byte rows.
struct SWinSetup {
    unsigned char m_windowId;
    unsigned short m_widgetId;
    const char* m_text;
};

// One pooled empty rollover string shared by window::UpdateRollover and
// hero::initialize_hero's custom-name string reset.

// The rollover/right-click text pair CHeroWindowEx::SetHelpText hands
// to widget::set_help_text.
struct THelpText {
    const char* Rollover;
    const char* RightClick;
};

// The 800x600 desktop (homm2's WindowConstant idiom at 640x480).
enum EWindowMetrics {
    WINDOW_SCREEN_WIDTH = 800,
    WINDOW_SCREEN_HEIGHT = 600
};

// Total 0x4c.

class heroWindow {
public:
    enum TAttribute {
        BACKDROP = 1,
        SAVEBACK = 2,
        DROP_SHADOW = 0x10
    };
    enum TStatus {
        NO_STATUS = 0,
        VISIBLE = 1,
        CORRUPT = 2
    };

    // The widget-id range a whole-window draw or broadcast covers.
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
    void ExpungeWidgets();
    void RemoveAndDeleteWidget(int inID);
    void EnableAllWidgets(bool enable);
    widget* GetWidget(int id);
    void SetFocus(int id);
    int GetFocus();

protected:
    static int HeroWindowHandler(message& msg);

private:
    int SaveBackground();
    void RestoreBackground(bool update);

public:
    void sleepAllWidgets(bool sleep);

    virtual ~heroWindow();
    virtual int Open(int newPriority, bool update);
    virtual void Close(bool update);
    virtual int handle_message(message& msg);
    virtual void handle_widget_hover(widget* current);
    virtual void DrawWindow(bool update, int iLowID, int iHighID);
    // The virtual slot remains unchanged.
    virtual void DoModal(bool fadeIn);

protected:
    void delete_widgets();
    virtual void AddWidgetsToMessageStream();

public:
    // Slot 8 is NOT pure. It runs widget::sleep over the whole Widgets
    // vector, i.e. it is the window-wide half of the same
    // nest-counter/edge-hook pair SleepAllWidgets runs on m_sleepCount.
    virtual void onSleepChange(bool on);

    // The data follows the methods, as in widget.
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

// CHeroWindowEx - heroWindow plus a rollover latch. Total 0x50.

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
    int m_lastIMHoverID;   // -1 in the ctor, latched by ProcessHover

    virtual int OnWidgetDeselect(int id, bool& bExitFlag);
    virtual textWidget* GetRolloverWidget();
};

bool InitializeWinSetupText();
void SetWinText(heroWindow* win, int winId);

#endif
