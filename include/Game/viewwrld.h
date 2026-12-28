#ifndef HOMM3_VIEWWRLD_H
#define HOMM3_VIEWWRLD_H

#include "fixed_ints.h"
#include "advmgr_popup.h"
#include "struct.h"

class type_func_button;

extern i32 giViewWorldScale;

// When several tiles share a pixel, sample the middle tile. Clicking
// that pixel in either view should center on the same tile.
inline i32 radarTile(i32 pixel, i32 pixels, i32 tiles)
{
    if (tiles > pixels)
        return (2 * pixel + 1) * tiles / (2 * pixels);
    return pixel * tiles / pixels;
}

class TViewWorldWindow : public CAdvPopup {
public:
    TViewWorldWindow();
    virtual ~TViewWorldWindow();
    void init(type_point new_center, bool updateFlag);
    void draw_window();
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

private:
    const widget* RolloverWidget;
    type_func_button* m_surfaceButton;
    type_func_button* m_undergroundButton;
    type_point origin;
    i32 viewable_width;
    i32 viewable_height;
    static i32 show_surface(message& msg);
    static i32 show_underground(message& msg);

    i32 convertID2HelpID(i32 id) const;
    void update_radar(i32 mrx, i32 mry);
    void update_view_world(message& msg);
};

// Suppress adventure map updates while the world view is open.
extern i32 gbInViewWorld;

#endif
