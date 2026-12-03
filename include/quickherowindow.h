#ifndef HOMM3_QUICKHEROWINDOW_H
#define HOMM3_QUICKHEROWINDOW_H

#include "herospec.h"
#include "window.h"

class hero;

// Retail's constructor initializes heroWindow directly and the deleting
// destructor passes the same allocation head back to operator delete. No
// derived storage is touched; the DC 0x44 size differs only by its 12-byte
// vector/base layout, while retail inherits the byte-proven 0x4c base.
class TQuickHeroWindow : public heroWindow {
public:
    enum TViewLevel {
        ViewNone = 0,
        ViewSome = 1,
        ViewAll = 2
    };

    // Dreamcast CodeView names this id set TQuickHeroWindow::EOtherWidgetIDs.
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
SIZE(TQuickHeroWindow, 0x4c);

#endif  /* HOMM3_QUICKHEROWINDOW_H */
