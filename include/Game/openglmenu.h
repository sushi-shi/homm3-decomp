#ifndef HOMM3_OPENGLMENU_H
#define HOMM3_OPENGLMENU_H

#include "fixed_ints.h"
#include "openglsettings.h"
#include "platform.h"

class TOpenGlRenderer;

// The menu bar of the game window in the OpenGL modes. The menus File,
// Display and Help of the game become
//
//     File     Quit
//     Display  Renderer >, Full Screen, Enable VSync, Benchmark, Show FPS
//     Image    Scaling >, Color Adjustment..., Keep Aspect Ratio
//     Help     Manual, About, About OpenGL...
//
// A Cheat menu before them stays.
enum EOpenGlCommand {
    // OPENGL_COMMAND_FILTER + an EOpenGlFilter.
    OPENGL_COMMAND_FILTER = 20000,
    OPENGL_COMMAND_FILTER_LAST = OPENGL_COMMAND_FILTER + OPENGL_FILTER_COUNT - 1,
    OPENGL_COMMAND_ASPECT = 20030,
    OPENGL_COMMAND_VSYNC = 20031,
    OPENGL_COMMAND_ABOUT = 20053,
    OPENGL_COMMAND_BENCHMARK = 20070,
    OPENGL_COMMAND_SHOW_FPS = 20071,
    OPENGL_COMMAND_COLORS = 20090,
    // OPENGL_COMMAND_RENDERER + an EOpenGlRenderer.
    OPENGL_COMMAND_RENDERER = 20100,
    OPENGL_COMMAND_RENDERER_LAST = OPENGL_COMMAND_RENDERER + OPENGL_RENDERER_3
};

// The name of a filter in the menu and in the chat lines.
const char* OpenGlFilterName(i32 filter);

// Give one of the game's menu bars these menus. A bar that has them stays
// as it is.
void AddOpenGlMenus(HMENU menu);
// Mark what is chosen, and grey what the graphics card cannot do.
void MarkOpenGlMenus(HMENU menu, const TOpenGlOptions& options, const TOpenGlRenderer& renderer);

// How often each value, 0 to 255, occurs in each channel of the picture.
struct TColorCounts {
    enum EColor { RED, GREEN, BLUE, COLOR_COUNT };
    enum { VALUES = 256 };
    u32 count[COLOR_COUNT][VALUES];
    u32 pixels;
};

// Who shows the colours while the dialog is open.
class TOpenGlColorView {
public:
    virtual ~TOpenGlColorView() {}
    virtual void ShowColors(const TOpenGlColors& colors) = 0;
};

// The dialog of Color Adjustment. It shows each change in the window at
// once; true when the player keeps them, which are then in colors.
bool AdjustOpenGlColors(HWND owner, const TColorCounts& counts, TOpenGlColorView& view,
                        TOpenGlColors& colors);

#endif
