#ifndef HOMM3_OPENGLRENDERER_H
#define HOMM3_OPENGLRENDERER_H

#include <string>

#include "opengl.h"
#include "openglsettings.h"
#include "openglshaders.h"
#include "scalers.h"

class Bitmap16Bit;
class TOpenGlDrawing;

// Shows a picture of 32-bit pixels in a window with OpenGL, on a thread of
// its own. The game never waits for the display: it copies the pixels that
// changed and wakes the thread, which draws the picture as it is then.
//
//     game's thread                       drawing thread
//     Update --> picture --copy changed rows--> frame --> texture --+
//        |                                                          |
//        +------------------- wakes ----------------> draw, SwapBuffers
//
// The thread sleeps until something changes, except for Benchmark. After a
// change of the view or the options it draws twice, so that both buffers
// of the window have it.
class TOpenGlRenderer {
public:
    TOpenGlRenderer();
    ~TOpenGlRenderer();

    // Make an OpenGL context for the window and start the thread; the
    // picture has width x height pixels and is black. False when the window
    // cannot have a context: then nothing is left open.
    bool Open(HWND window, i32 width, i32 height, const TOpenGlOptions& options);
    void Close();
    bool IsOpen() const { return m_thread != NULL; }

    // Copy a rectangle of the picture, which lies inside it, and show it.
    void Update(const Bitmap16Bit& picture, const RECT& rect);
    // Where the picture lies in the window from now on.
    void SetView(i32 surfaceWidth, i32 surfaceHeight, const RECT& place);
    // Nothing is drawn while the window is minimised.
    void SetVisible(bool visible);
    void SetOptions(const TOpenGlOptions& options);
    // Show the picture again.
    void Redraw();
    // Show it again, and whether that frame is in the window: it has every
    // change made before the request (TPresenter::RequestFrame).
    void RequestFrame();
    bool FrameShown();

    // The version of OpenGL that draws, 0x0302 for 3.2: the driver's, or
    // less when Graphics.OpenGL.Renderer asks for less.
    i32 Version() const { return m_version; }
    i32 DriverVersion() const { return m_driverVersion; }
    // The last filter that version can do; those after it are shown as
    // others (UsableFilter).
    EOpenGlFilter LastFilter() const;
    // The filter the window gets for a setting: with an older OpenGL, or
    // without the program's text, a simpler one.
    EOpenGlFilter UsableFilter(i32 setting) const;
    bool HasVSync() const { return m_gl.SwapInterval != NULL; }
    // The versions in words, for the About box and the test driver's log.
    const std::string& Description() const { return m_description; }

private:
    TOpenGlRenderer(const TOpenGlRenderer&);
    TOpenGlRenderer& operator=(const TOpenGlRenderer&);

    bool MakeContext(HDC dc, i32 renderer);
    void ReadVersions(i32 renderer);
    void LoadFunctions();
    static unsigned __stdcall ThreadMain(void* renderer);
    void Run();
    void DrawFrames(HDC dc);
    TOpenGlDrawing* OpenDrawing();
    // Wake the thread for a change of the view or the options.
    void Changed();

    HWND m_window;
    i32 m_width;
    i32 m_height;
    HGLRC m_context;
    TOpenGlFunctions m_gl;
    TOpenGlShaderTexts m_texts;
    i32 m_driverVersion;
    i32 m_version;
    // The context has no functions of OpenGL 1 and 2 that OpenGL 3 dropped.
    bool m_coreProfile;
    // The line that begins every shader.
    std::string m_shaderVersion;
    std::string m_description;

    HANDLE m_thread;
    // Set for each change; the thread waits for it.
    HANDLE m_wake;

    // Everything below belongs to the lock.
    CRITICAL_SECTION m_lock;
    TPixelPlane m_picture;
    i32 m_firstRow;
    i32 m_endRow;
    i32 m_surfaceWidth;
    i32 m_surfaceHeight;
    RECT m_place;
    bool m_visible;
    bool m_changed;
    bool m_stopping;
    TOpenGlOptions m_options;
    // The frames the thread has begun, with the picture as it was then,
    // those it has shown, and the one RequestFrame waits for.
    u32 m_framesBegun;
    u32 m_framesShown;
    u32 m_frameRequested;
};

#endif
