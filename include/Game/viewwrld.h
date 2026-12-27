#ifndef HOMM3_VIEWWRLD_H
#define HOMM3_VIEWWRLD_H

#include "fixed_ints.h"
#include "advmgr_popup.h"
#include "struct.h"

class type_func_button;

class TViewWorldWindow : public CAdvPopup {
public:
    TViewWorldWindow();
    virtual ~TViewWorldWindow();
    void init(type_point new_center, bool updateFlag);
    void draw_window();
    virtual i32 WindowHandler(message& msg);
    // The pixels of one square at the scale that is shown.
    i32 TileSize() const;
    // Shows the map so many squares further east and south.
    void ScrollBy(i32 columns, i32 rows);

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
    void update_radar(i32 mrx, i32 mry, float fRadarDivisor);
    void update_view_world(message& msg);
};

// Suppress adventure map updates while the world view is open.
extern i32 gbInViewWorld;

#endif
