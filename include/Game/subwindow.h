#ifndef HOMM3_SUBWINDOW_H
#define HOMM3_SUBWINDOW_H

#include <vector>

#include "fixed_ints.h"

class Bitmap16Bit;
class heroWindow;
class widget;

// A subwindow manages a group of widgets in its parent's coordinate space.
class TSubWindow {
public:
    TSubWindow();
    TSubWindow(i32 x, i32 y, i32 w, i32 h, heroWindow* parent_window);
    virtual ~TSubWindow();

    void initialize(i32 x, i32 y, i32 w, i32 h, heroWindow* parent_window);
    void AddWidget(widget* newWidget, i32 newPriority);
    void RemoveWidget(widget* killWidget);
    void Draw(bool update, i32 iLowID, i32 iHighID);
    void SaveBackground();
    void RestoreBackground();
    // To another column of the parent, with what is on the screen.
    void MoveTo(i32 x);
    // What the window covers, from a new picture of the screen.
    void ReplaceBackground(const Bitmap16Bit& screen);

public:
    i32 X;
    i32 Y;
    i32 Width;
    i32 Height;

protected:
    // Show the window's area, with one more column at its right edge if asked.
    void updateScreen(i32 extraColumn);
    typedef std::vector<widget*> TWidgetVector;
    TWidgetVector Widgets;
    heroWindow* ParentWindow;

private:
    i32 FirstWidgetID;
    i32 LastWidgetID;
    Bitmap16Bit* Background;
};

#endif
