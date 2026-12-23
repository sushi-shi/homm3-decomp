#ifndef HOMM3_GAMETYPEWINDOW_H
#define HOMM3_GAMETYPEWINDOW_H

#include "fixed_ints.h"
#include "window.h"

struct message;

// Screen coordinates and dimensions in pixels.
struct TGameTypeButtonRect {
    i16 m_x;
    i16 m_y;
    i16 m_width;
    i16 m_height;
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
extern i32 gbNoCDRom;

#endif
