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
SIZE(TGameTypeButtonRect, 0x8);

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
    // Dreamcast gives Update and the bool constructor the same function
    // type (0x4703). Only the constructor has a decorated name.
    void Update(bool loadGameMode);

    // Unused by the Windows menu. The larger heroWindow base moves
    // the field from +0x44 on Dreamcast to +0x4c on Windows.
    widget* RolloverWidget;
};
SIZE(TGameTypeWindow, 0x50);

// SetupCDRom sets this flag when the disc is unavailable. The game
// type menu then offers only Multiplayer and Back.
extern int gbNoCDRom;

#endif  /* HOMM3_GAMETYPEWINDOW_H */
