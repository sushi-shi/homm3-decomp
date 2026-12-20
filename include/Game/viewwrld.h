#ifndef HOMM3_VIEWWRLD_H
#define HOMM3_VIEWWRLD_H

#include "advmgr_popup.h"
#include "struct.h"

class type_func_button;

class TViewWorldWindow : public CAdvPopup {
public:
    TViewWorldWindow();
    virtual ~TViewWorldWindow();
    void init(type_point new_center, bool updateFlag);
    void draw_window();
    virtual int WindowHandler(message& msg);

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
    int viewable_width;
    int viewable_height;
    static int show_surface(message& msg);
    static int show_underground(message& msg);

    int convertID2HelpID(int id) const;
    void update_radar(int mrx, int mry, float fRadarDivisor);
    void update_view_world(message& msg);
};
SIZE(TViewWorldWindow, 0x78);

// Suppress adventure map updates while the world view is open.
extern int gbInViewWorld;

#endif  /* HOMM3_VIEWWRLD_H */
