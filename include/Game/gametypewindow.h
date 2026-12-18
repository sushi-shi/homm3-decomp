#ifndef HOMM3_GAMETYPEWINDOW_H
#define HOMM3_GAMETYPEWINDOW_H

#include "window.h"

struct message;

// Each game-type button has a fixed origin and extent. Complete reads
// four consecutive signed shorts from each eight-byte rectangle.
struct TGameTypeButtonRect {
    short m_x;
    short m_y;
    short m_width;
    short m_height;
};
SIZE(TGameTypeButtonRect, 0x8);

// Dreamcast places RolloverWidget at +68 after the heroWindow base.
// The VC6 vector is eight bytes larger, moving the field to +0x4c.
// The Windows constructor and handler leave this field unused.
class TGameTypeWindow : public heroWindow {
public:
    enum EWidgetIDs {
        SINGLE_ID = 100,
        CAMPAIGN_ID,
        MULTIPLAYER_ID,
        TUTORIAL_ID,
        QUIT_ID,
        NEW_LOAD_ID
    };

    enum { NWIDGETS = 9 };

    TGameTypeWindow(bool loadGameMode);
    virtual ~TGameTypeWindow();
    void DoModal();

private:
    void Update(unsigned char loadGameMode);
    widget* RolloverWidget;  // +0x4c retail (+68 DC widget* RolloverWidget)
};
SIZE(TGameTypeWindow, 0x50);

// Cross-TU menu-mode latch; oldmain owns the setup and both front-end menus
// consume it.
extern int gbNoCDRom;

#endif  /* HOMM3_GAMETYPEWINDOW_H */
