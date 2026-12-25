#ifndef HOMM3_VIEWWRLD_H
#define HOMM3_VIEWWRLD_H

#include "fixed_ints.h"
#include "advmgr_popup.h"
#include "struct.h"

#include <vector>

class type_func_button;

class TViewWorldWindow : public CAdvPopup {
public:
    TViewWorldWindow();
    virtual ~TViewWorldWindow();
    void init(type_point new_center, bool updateFlag);
    void draw_window();
    // The same picture without keeping it, for the redraw check.
    void draw_reference();
    virtual i32 WindowHandler(message& msg);

    enum EOtherWidgetIDs {
        MAP_ID = 0,
        MAGNIFY_FAR_ID = 16,
        MAGNIFY_MID_ID = 17,
        MAGNIFY_FULL_ID = 18,
        PUZZLE_ID = 19,
        RADAR_ID = 20,
        LEGEND_SYMBOL_ID = 21
    };
    enum { NWIDGETS = 40 };

    // For a touch screen (gestures.h). x and y are those of the screen.
    bool ShowsMapAt(i32 x, i32 y) const;
    i32 TileSize() const;
    type_point Origin() const { return origin; }
    type_point PointAt(i32 x, i32 y) const;
    // Shows the map so many pixels further east and south. PointAt counts
    // whole squares, so the map is to come to rest on one. False when it stays.
    bool ScrollByPixels(i32 dx, i32 dy);
    // The way from there to the nearest square; 0 on one.
    i32 OffsetX() const { return m_offsetX; }
    i32 OffsetY() const { return m_offsetY; }
    // One scale larger for each step, or smaller below 0, with the same
    // square at x and y. False when there is no further scale.
    bool Zoom(i32 steps, i32 x, i32 y);

private:
    const widget* RolloverWidget;
    type_func_button* m_surfaceButton;
    type_func_button* m_undergroundButton;
    type_point origin;
    i32 viewable_width;
    i32 viewable_height;
    i32 m_offsetX = 0;
    i32 m_offsetY = 0;
    // The view without signs, as it was drawn last, and its animation step.
    std::vector<u16> m_squares;
    i32 m_squaresAnimation = 0;
    static i32 show_surface(message& msg);
    static i32 show_underground(message& msg);

    void draw_all_squares();
    void draw_signs();
    void draw_squares(i32 left, i32 top, i32 right, i32 bottom);
    void keep_squares();
    // Draws the view after it went so many pixels over the map.
    void move_picture(i32 dx, i32 dy);
    i32 convertID2HelpID(i32 id) const;
    void update_radar(i32 mrx, i32 mry, float fRadarDivisor);
    void update_view_world(message& msg);
};

// Suppress adventure map updates while the world view is open.
extern i32 gbInViewWorld;

// The columns of the map in view, on a wide display or on the original's.
i32 viewWorldColumns(bool wide);

#endif
