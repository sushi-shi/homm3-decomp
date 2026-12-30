#ifndef HOMM3_OPENGLSETTINGS_H
#define HOMM3_OPENGLSETTINGS_H

#include "fixed_ints.h"

// The settings of the OpenGL modes, Graphics.v2.Mode 3 and 6. The keys
// Graphics.OpenGL.* of the player's settings file hold them; the menu of
// the game window changes them while the game runs.

// Graphics.OpenGL.Scaling: how the picture is scaled to the window. "BSA"
// is 2xSaI and FSR is AMD's FidelityFX Super Resolution 1.0
// (openglshaders.h).
enum EOpenGlFilter {
    OPENGL_FILTER_NONE = 0,
    OPENGL_FILTER_LINEAR = 1,
    OPENGL_FILTER_LINEAR_SHARPEN = 2,
    OPENGL_FILTER_HERMITE = 3,
    OPENGL_FILTER_CUBIC = 4,
    OPENGL_FILTER_LANCZOS = 5,
    // The filters from here on draw the picture twice and need OpenGL 3.
    OPENGL_FILTER_BSA_SHARPEN = 6,
    OPENGL_FILTER_BSA_RCAS = 7,
    OPENGL_FILTER_FSR = 8,
    OPENGL_FILTER_FSR_HEROIC = 9,
    OPENGL_FILTER_CUSTOM = 10,
    OPENGL_FILTER_COUNT = 11
};

// Graphics.OpenGL.Renderer: which version of OpenGL draws at most.
enum EOpenGlRenderer {
    OPENGL_RENDERER_AUTO = 0,
    OPENGL_RENDERER_1 = 1,
    OPENGL_RENDERER_2 = 2,
    OPENGL_RENDERER_3 = 3
};

// Graphics.OpenGL.UseSingleWindow: draw into the game window itself or into
// a child window that covers it. Under Wine it is always the game window,
// except on a Mac, unless one of the last two insists.
enum EOpenGlWindow {
    OPENGL_WINDOW_CHILD = 0,
    OPENGL_WINDOW_GAME = 1,
    OPENGL_WINDOW_CHILD_ALWAYS = -10,
    OPENGL_WINDOW_GAME_ALWAYS = -11
};

// Graphics.OpenGL.ChildResizeMode: the child window has the size of the
// client area or of the monitor, so that a window that is being resized has
// nothing to make again. AUTO is the monitor's from Windows Vista on.
enum EOpenGlChildSize {
    OPENGL_CHILD_SIZE_AUTO = -1,
    OPENGL_CHILD_SIZE_CLIENT = 0,
    OPENGL_CHILD_SIZE_MONITOR = 1
};

// Graphics.OpenGL.Colors.*: the colours of the scaled picture. Every value
// is a fraction, 0 to 1; the file has thousandths. The hue is turned
// first, then the saturation changes, then each channel goes through its
// levels, and the levels of all channels come last:
//
//     1 |          ____ outputRight
//       |        /                    inputLeft and below becomes
//       |      /   bent by gamma      outputLeft, inputRight and above
//       |    /                        outputRight
//       |___/ outputLeft
//     0 +---|------|---- 1
//        inputLeft inputRight
struct TOpenGlColors {
    enum EChannel {
        CHANNEL_ALL,
        CHANNEL_RED,
        CHANNEL_GREEN,
        CHANNEL_BLUE,
        CHANNEL_COUNT
    };

    // 0.5 leaves the hue and the saturation as they are.
    float hue;
    float saturation;
    float inputLeft[CHANNEL_COUNT];
    float inputRight[CHANNEL_COUNT];
    // 0.5 is a straight line, more is brighter.
    float gamma[CHANNEL_COUNT];
    float outputLeft[CHANNEL_COUNT];
    float outputRight[CHANNEL_COUNT];

    TOpenGlColors() { Reset(); }
    // The colours the game draws.
    void Reset()
    {
        hue = 0.5f;
        saturation = 0.5f;
        for (i32 channel = 0; channel < CHANNEL_COUNT; ++channel) {
            inputLeft[channel] = 0.0f;
            inputRight[channel] = 1.0f;
            gamma[channel] = 0.5f;
            outputLeft[channel] = 0.0f;
            outputRight[channel] = 1.0f;
        }
    }
};

// What a gamma setting does to a channel: 1 for 0.5, 10 for 1. A channel is
// raised to the power of 1 over it.
double OpenGlGammaCurve(float gamma);

struct TOpenGlOptions {
    // Graphics.OpenGL.Renderer, an EOpenGlRenderer. 0.
    i32 renderer;
    // Graphics.OpenGL.UseSingleWindow, an EOpenGlWindow; any other number
    // counts as 1. 0.
    i32 useSingleWindow;
    // Graphics.OpenGL.ChildResizeMode, an EOpenGlChildSize. -1.
    i32 childResizeMode;
    // Graphics.OpenGL.Scaling, an EOpenGlFilter. -1: 3, or 8 in a Steam
    // copy.
    i32 filter;
    // Graphics.OpenGL.Aspect: keep the picture's proportions, with black
    // bars, or stretch it to the window. On.
    bool keepAspect;
    // Graphics.OpenGL.VSync: how many of the monitor's frames each picture
    // stays at least. 1.
    i32 vSync;
    // Graphics.OpenGL.Benchmark: show the same picture again as fast as
    // possible; with it the counter of ShowFPS. Off.
    bool benchmark;
    // Graphics.OpenGL.ShowFPS: the pictures shown a second. Off.
    bool showFps;
    TOpenGlColors colors;

    TOpenGlOptions()
        : renderer(OPENGL_RENDERER_AUTO), useSingleWindow(OPENGL_WINDOW_CHILD),
          childResizeMode(OPENGL_CHILD_SIZE_AUTO), filter(OPENGL_FILTER_HERMITE),
          keepAspect(true), vSync(1), benchmark(false), showFps(false)
    {
    }
};

#endif
