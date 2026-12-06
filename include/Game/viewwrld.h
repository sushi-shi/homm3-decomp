#ifndef HOMM3_VIEWWRLD_H
#define HOMM3_VIEWWRLD_H

#include "advmgr_popup.h"
#include "struct.h"

class type_func_button;

class TViewWorldWindow : public CAdvPopup {
public:
    // The constructor's own append order fixes every id below: the three
    // magnification buttons carry VWMag1/VWMag2/VWMag4.def at 16, 17 and
    // 18, the puzzle button VWPuz.def at 19, and the 144x144 mini-map
    // border at 20. WindowHandler cases on all five plus the house
    // 0x7802 accept id.
    enum EOtherWidgetIDs {
        MAP_ID = 0,
        MAGNIFY_FAR_ID = 16,
        MAGNIFY_MID_ID = 17,
        MAGNIFY_FULL_ID = 18,
        PUZZLE_ID = 19,
        RADAR_ID = 20,
        ACCEPT_ID = 0x7802
    };
    enum { NWIDGETS = 40 };

private:
    // Like the dimension-door twin, this inherited source member is not
    // initialized by the constructor.
    const widget* RolloverWidget;
    type_func_button* m_surfaceButton;
    type_func_button* m_undergroundButton;
    type_point origin;
    int viewable_width;
    int viewable_height;
    // Complete's two level callbacks are free functions the constructor
    // hands to the level buttons; they read and write origin and the
    // extents directly.
    friend int viewWorldSurfaceHandler(message& msg);
    friend int viewWorldUndergroundHandler(message& msg);
    // advManager::ViewWorld reads origin and both extents straight out of
    // its stack-constructed window to feed VWCompleteDraw's five
    // arguments, so the owner of that entry sees the same private tail the
    // two callbacks above do.
    friend class advManager;

public:
    TViewWorldWindow();
    virtual ~TViewWorldWindow();
    void init(type_point new_center, bool updateFlag);
    using CAdvPopup::DrawWindow;
    void draw_window();
    virtual int WindowHandler(message& msg);

private:
    int convertID2HelpID(int id) const;
    void update_radar(int mrx, int mry, float fRadarDivisor);
    void update_view_world(message& msg);
};

int viewWorldSurfaceHandler(message& msg);
int viewWorldUndergroundHandler(message& msg);

// The "adventure repaint suppressed" latch, defined in advmgr.cpp.
// advManager::ViewWorld raises it on entry and drops it just before the
// closing UpdateRadar.
extern int gbInViewWorld;

#endif
