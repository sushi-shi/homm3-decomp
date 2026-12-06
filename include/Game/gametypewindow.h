#ifndef HOMM3_GAMETYPEWINDOW_H
#define HOMM3_GAMETYPEWINDOW_H

#include "window.h"

class message;

// Packed source table row used by the game-type menu's five button layouts.
struct TGameTypeButtonRect {
    short m_x;
    short m_y;
    short m_width;
    short m_height;
};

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
    widget* RolloverWidget;
};

extern int gbNoCDRom;

#endif
