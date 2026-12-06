#ifndef HOMM3_QUICKHEROWINDOW_H
#define HOMM3_QUICKHEROWINDOW_H

#include "herospec.h"
#include "window.h"

class hero;

// No derived storage is touched.
class TQuickHeroWindow : public heroWindow {
public:
    enum TViewLevel {
        ViewNone = 0,
        ViewSome = 1,
        ViewAll = 2
    };

    enum EOtherWidgetIDs {
        BACKGROUND_ID = 2000,
        PORTRAIT_ID = 2001,
        NAME_ID = 2002,
        ATTACK_ID = 2003,
        MORALE_ID = 2008,
        LUCK_ID = 2009,
        SPELL_POINTS_ID = 2010,
        ARMY_1_SPRITE_ID = 2011
    };

    enum { NWIDGETS = 25 };

    TQuickHeroWindow(hero* thisHero, TViewLevel view_level);
    virtual ~TQuickHeroWindow();
    void QuickWindowWait();
};

#endif
