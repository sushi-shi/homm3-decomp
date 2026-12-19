#ifndef HOMM3_SUBWINDOW_H
#define HOMM3_SUBWINDOW_H

#include "va.h"

#include <vector>

class Bitmap16Bit;
class heroWindow;
class widget;

// A subwindow manages a group of widgets in its parent's coordinate space.
class TSubWindow {
public:
    TSubWindow();
    TSubWindow(int x, int y, int w, int h, heroWindow* parent_window);
    virtual ~TSubWindow();

    void initialize(int x, int y, int w, int h, heroWindow* parent_window);
    void AddWidget(widget* newWidget, int newPriority);
    void RemoveWidget(widget* killWidget);
    void Draw(bool update, int iLowID, int iHighID);
    void SaveBackground();
    void RestoreBackground();

public:
    int X;
    int Y;
    int Width;
    int Height;

protected:
    typedef std::vector<widget*> TWidgetVector;
    TWidgetVector Widgets;
    heroWindow* ParentWindow;

private:
    int FirstWidgetID;
    int LastWidgetID;
    Bitmap16Bit* Background;
};
SIZE(TSubWindow, 0x34);

#endif  /* HOMM3_SUBWINDOW_H */
