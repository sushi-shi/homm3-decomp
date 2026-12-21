#ifndef HOMM3_GAMETYPEWINDOW_H
#define HOMM3_GAMETYPEWINDOW_H

#include "window.h"

struct message;

// Screen coordinates and dimensions in pixels.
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
    using heroWindow::DoModal;
    void DoModal();

private:
    void Update(bool loadGameMode);

    // Unused by the Windows menu.
    widget* RolloverWidget;
};

// SetupCDRom sets this flag when the disc is unavailable. The game
// type menu then offers only Multiplayer and Back.
extern int gbNoCDRom;

#endif
