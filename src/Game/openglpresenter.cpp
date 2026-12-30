#include "prefs.h"

#include "platform.h"
#include <string.h>

#include "presenter.h"

#include "advmgr.h"
#include "bink.h"
#include "bitmap16.h"
#include "hdoptions.h"
#include "hdwindow.h"
#include "inputmgr.h"
#include "kbwin.h"
#include "mousemgr.h"
#include "openglmenu.h"
#include "openglrenderer.h"
#include "remote.h"
#include "screenbuffers.h"
#include "screengeometry.h"
#include "truecolor.h"
#include "wingraph.h"

// The window class of the child window that OpenGL draws into.
static const char g_surfaceClass[] = "Heroes III OpenGL";

// The game in a window drawn with OpenGL, modes 3 and 6. The presenter
// lives on the game's thread: it keeps the screen buffers, the window and
// the menus. The renderer draws the picture on a thread of its own.
//
//     +-- game window --------------------------+
//     | File Display Image Help                 |
//     | +-- child window (or none) -----------+ |
//     | |###|                             |###| |  the child covers the
//     | |###|  the picture                |###| |  client area; made as
//     | |###|                             |###| |  large as the monitor it
//     | +-------------------------------------+ |  need not grow with it
//     +-----------------------------------------+
//
// The child gives all its input to the game window.
class TOpenGlPresenter : public TPresenter, private TOpenGlColorView {
public:
    TOpenGlPresenter();
    virtual ~TOpenGlPresenter();

    virtual bool Open();
    virtual void Close();
    virtual void Present(const RECT& rect);
    virtual void Paint(const RECT& rect);
    virtual bool SetFullScreen(i32 fullScreen);
    virtual bool DesktopShowsWindow();
    virtual bool ChangesDisplayMode() const { return false; }
    virtual bool Resizable() const { return true; }
    virtual i32 FullScreenExtraRows() const { return EXTRA_ROWS; }
    virtual void Resize();
    virtual bool WindowMessage(UINT msg, WPARAM wParam, LPARAM lParam, LRESULT& result);
    virtual void PrepareMenu(HMENU menu);
    virtual bool AddsMenus() const { return true; }
    virtual POINT DesktopToGame(POINT desktop, bool evenX) const;
    virtual POINT ClientToGame(POINT client) const;
    virtual RECT PictureRect() const { return m_pictureRect; }
    virtual bool DrawsPointer() const { return true; }
    virtual bool PointerKeepsOddColumns() const { return true; }
    virtual void RedrawPointer(const RECT& oldRect, const RECT& newRect);
    virtual i32 BinkSurfaceType() const
    {
        return TrueColorScreen() ? BINKSURFACE32 : BINKSURFACE565;
    }
    virtual void RequestFrame() { m_renderer.RequestFrame(); }
    virtual bool FrameShown() { return m_renderer.FrameShown(); }
    virtual std::string Description() const { return m_renderer.Description(); }

private:
    // A full screen has a row more than the monitor, so that Windows does
    // not take the window for a display mode of its own and the menus and
    // messages of other programs can still lie over it.
    enum { EXTRA_ROWS = 1 };

    virtual void ShowColors(const TOpenGlColors& colors);

    // The window OpenGL draws into, and the renderer for it.
    bool OpenSurface();
    void CloseSurface();
    // Start the renderer again for another version of OpenGL.
    void ChangeRenderer(i32 renderer);
    // Fit the picture into the client area.
    void Fit();
    void FitSurface(i32 clientWidth, i32 clientHeight);
    // Draw a rectangle of the screen, in screen pixels, into the window.
    void Show(const RECT& rect);
    // The options changed: show them, and in the menus.
    void OptionsChanged();
    void SetFilter(i32 filter);
    // Ctrl+NumPad+ and Ctrl+NumPad-.
    void StepFilter(i32 step);
    // A command of the menus of openglmenu.h.
    bool Command(i32 command);
    void AdjustColors();
    bool OverPicture() const;

    // The game window itself is drawn into.
    const bool m_singleWindow;
    // The child window has the monitor's size.
    const bool m_monitorSize;
    TScreenBuffers m_buffers;
    TOpenGlRenderer m_renderer;
    HWND m_surface;
    i32 m_surfaceWidth;
    i32 m_surfaceHeight;
    // Where the picture lies in the client area, and its scale.
    RECT m_pictureRect;
    float m_scaleX;
    float m_scaleY;
    // Present runs on the game's thread, RedrawPointer also on the
    // thread that animates the pointer while a game loads.
    CRITICAL_SECTION m_lock;
};

TPresenter* NewOpenGlPresenter()
{
    return new TOpenGlPresenter;
}

static bool WantsSingleWindow(i32 setting)
{
    if (setting == OPENGL_WINDOW_CHILD_ALWAYS)
        return false;
    if (setting == OPENGL_WINDOW_GAME_ALWAYS)
        return true;
    if (UnderWine())
        return !UnderWineOnMac();
    return setting != OPENGL_WINDOW_CHILD;
}

static bool WantsMonitorSize(i32 setting)
{
    if (setting == OPENGL_CHILD_SIZE_AUTO)
        return WindowsVistaOrLater();
    return setting > OPENGL_CHILD_SIZE_CLIENT;
}

TOpenGlPresenter::TOpenGlPresenter()
    : m_singleWindow(WantsSingleWindow(gHDOptions.openGl.useSingleWindow)),
      m_monitorSize(WantsMonitorSize(gHDOptions.openGl.childResizeMode)), m_surface(NULL),
      m_surfaceWidth(0), m_surfaceHeight(0), m_scaleX(1.0f), m_scaleY(1.0f)
{
    SetRect(&m_pictureRect, 0, 0, gScreen.width, gScreen.height);
    InitializeCriticalSection(&m_lock);
}

TOpenGlPresenter::~TOpenGlPresenter()
{
    Close();
    DeleteCriticalSection(&m_lock);
}

// The messages of the child window that belong to the game window: the
// keyboard, the mouse and the cursor.
static LRESULT CALLBACK SurfaceWndProc(HWND window, UINT msg, WPARAM wParam, LPARAM lParam)
{
    RECT client;
    switch (msg) {
    case WM_KEYDOWN:
    case WM_KEYUP:
    case WM_CHAR:
    case WM_SYSKEYDOWN:
    case WM_SYSKEYUP:
    case WM_SYSCOMMAND:
    case WM_SETCURSOR:
        return SendMessageA(GetParent(window), msg, wParam, lParam);
    case WM_ERASEBKGND:
        return TRUE;
    case WM_PAINT:
        ValidateRect(window, NULL);
        GetClientRect(window, &client);
        gpPresenter->Paint(client);
        return 0;
    }
    // Up to the last mouse message before Windows Vista.
    if (msg >= WM_MOUSEFIRST && msg <= WM_XBUTTONDBLCLK)
        return SendMessageA(GetParent(window), msg, wParam, lParam);
    return DefWindowProcA(window, msg, wParam, lParam);
}

bool TOpenGlPresenter::OpenSurface()
{
    RECT client;
    GetClientRect(hwndApp, &client);
    if (m_singleWindow) {
        m_surface = hwndApp;
    } else {
        static bool registered = false;
        if (!registered) {
            WNDCLASSA surfaceClass;
            memset(&surfaceClass, 0, sizeof(surfaceClass));
            surfaceClass.style = CS_OWNDC | CS_DBLCLKS;
            surfaceClass.lpfnWndProc = SurfaceWndProc;
            surfaceClass.hInstance = hInstApp;
            surfaceClass.hbrBackground = static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH));
            surfaceClass.lpszClassName = g_surfaceClass;
            registered = RegisterClassA(&surfaceClass) != 0;
        }
        m_surfaceWidth = client.right > 0 ? client.right : gScreen.width;
        m_surfaceHeight = client.bottom > 0 ? client.bottom : gScreen.height;
        m_surface = CreateWindowExA(0, g_surfaceClass, NULL, WS_CHILD | WS_VISIBLE, 0, 0,
                                    m_surfaceWidth, m_surfaceHeight, hwndApp, NULL, hInstApp,
                                    NULL);
        if (!m_surface)
            return false;
    }
    if (m_renderer.Open(m_surface, gScreen.width, gScreen.height, gHDOptions.openGl))
        return true;
    CloseSurface();
    return false;
}

void TOpenGlPresenter::CloseSurface()
{
    m_renderer.Close();
    if (m_surface && !m_singleWindow)
        DestroyWindow(m_surface);
    m_surface = NULL;
}

bool TOpenGlPresenter::Open()
{
    if (m_buffers.IsOpen())
        return true;
    if (!OpenSurface())
        return false;
    m_buffers.Open();
    Fit();
    return true;
}

void TOpenGlPresenter::Close()
{
    EnterCriticalSection(&m_lock);
    CloseSurface();
    m_buffers.Close();
    LeaveCriticalSection(&m_lock);
}

// size * numerator / denominator, rounded to the nearest.
static i32 ScaleRounded(i32 size, i32 numerator, i32 denominator)
{
    return (2 * size * numerator + denominator) / (2 * denominator);
}

// The child window follows the client area, or only grows with it.
void TOpenGlPresenter::FitSurface(i32 clientWidth, i32 clientHeight)
{
    i32 width = clientWidth;
    i32 height = clientHeight;
    if (!m_singleWindow && m_monitorSize) {
        const RECT monitor = WindowMonitorArea();
        const i32 monitorWidth = monitor.right - monitor.left;
        const i32 monitorHeight = monitor.bottom - monitor.top + EXTRA_ROWS;
        width = max(max(width, m_surfaceWidth), monitorWidth);
        height = max(max(height, m_surfaceHeight), monitorHeight);
    }
    if (width == m_surfaceWidth && height == m_surfaceHeight)
        return;
    m_surfaceWidth = width;
    m_surfaceHeight = height;
    if (!m_singleWindow)
        SetWindowPos(m_surface, NULL, 0, 0, width, height,
                     SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOOWNERZORDER);
}

void TOpenGlPresenter::Fit()
{
    RECT client;
    if (!GetClientRect(hwndApp, &client) || client.right <= 0 || client.bottom <= 0) {
        m_renderer.SetVisible(false);
        return;
    }
    FitSurface(client.right, client.bottom);

    m_scaleX = static_cast<float>(client.right) / gScreen.width;
    m_scaleY = static_cast<float>(client.bottom) / gScreen.height;
    SetRect(&m_pictureRect, 0, 0, client.right, client.bottom);
    if (gHDOptions.openGl.keepAspect) {
        // Black bars above and below, or on both sides.
        if (m_scaleX <= m_scaleY) {
            m_scaleY = m_scaleX;
            const i32 height
                = max(1, ScaleRounded(gScreen.height, client.right, gScreen.width));
            m_pictureRect.top = (client.bottom - height + 1) / 2;
            m_pictureRect.bottom = m_pictureRect.top + height;
        } else {
            m_scaleX = m_scaleY;
            const i32 width
                = max(1, ScaleRounded(gScreen.width, client.bottom, gScreen.height));
            m_pictureRect.left = (client.right - width + 1) / 2;
            m_pictureRect.right = m_pictureRect.left + width;
        }
    }
    m_renderer.SetView(m_surfaceWidth, m_surfaceHeight, m_pictureRect);
    m_renderer.SetVisible(true);
}

void TOpenGlPresenter::Show(const RECT& requested)
{
    RECT rect;
    if (m_buffers.IsOpen() && ClipToScreen(requested, rect))
        m_renderer.Update(m_buffers.Compose(rect), rect);
}

void TOpenGlPresenter::Present(const RECT& rect)
{
    RECT changed;
    EnterCriticalSection(&m_lock);
    if (m_buffers.Take(rect, changed))
        Show(changed);
    LeaveCriticalSection(&m_lock);
}

void TOpenGlPresenter::Paint(const RECT&)
{
    m_renderer.Redraw();
}

void TOpenGlPresenter::RedrawPointer(const RECT& oldRect, const RECT& newRect)
{
    EnterCriticalSection(&m_lock);
    RECT both;
    UnionRect(&both, &oldRect, &newRect);
    Show(both);
    LeaveCriticalSection(&m_lock);
}

void TOpenGlPresenter::Resize()
{
    if (!m_buffers.IsOpen())
        return;
    if (IsIconic(hwndApp)) {
        m_renderer.SetVisible(false);
        return;
    }
    EnterCriticalSection(&m_lock);
    Fit();
    LeaveCriticalSection(&m_lock);
    UpdatePointerConfinement();
    // System cursors follow the picture's scale.
    if (gpMouseManager)
        gpMouseManager->RescaleSystemCursors();
}

bool TOpenGlPresenter::SetFullScreen(i32 fullScreen)
{
    if (gConfig.wc.bFullScreen == fullScreen)
        return true;
    // Nothing is drawn while the window changes; Resize shows it again.
    m_renderer.SetVisible(false);
    gConfig.wc.bFullScreen = fullScreen;
    SwitchGameWindow(fullScreen != 0);
    Resize();
    return true;
}

bool TOpenGlPresenter::DesktopShowsWindow()
{
    GetDesktopInfo();
    return true;
}

// The position is not held to the picture: over the bars it lies outside
// the screen, where the game shows the desktop's cursor.
POINT TOpenGlPresenter::ClientToGame(POINT client) const
{
    POINT pixel;
    pixel.x = static_cast<i32>((client.x - m_pictureRect.left) / m_scaleX);
    pixel.y = static_cast<i32>((client.y - m_pictureRect.top) / m_scaleY);
    return pixel;
}

POINT TOpenGlPresenter::DesktopToGame(POINT desktop, bool evenX) const
{
    ScreenToClient(hwndApp, &desktop);
    POINT pixel = ClientToGame(desktop);
    if (evenX)
        pixel.x &= ~1;
    return pixel;
}

bool TOpenGlPresenter::OverPicture() const
{
    POINT pointer;
    GetCursorPos(&pointer);
    ScreenToClient(hwndApp, &pointer);
    return PtInRect(&m_pictureRect, pointer) != FALSE;
}

void TOpenGlPresenter::PrepareMenu(HMENU menu)
{
    AddOpenGlMenus(menu);
    MarkOpenGlMenus(menu, gHDOptions.openGl, m_renderer);
}

bool TOpenGlPresenter::WindowMessage(UINT msg, WPARAM wParam, LPARAM lParam, LRESULT& result)
{
    if (!m_buffers.IsOpen())
        return false;
    result = 0;
    switch (msg) {
    case WM_KEYDOWN:
    case WM_SYSKEYDOWN:
        // Older versions of OpenGL have only the menu.
        if (KeyHeld(VK_CONTROL) && m_renderer.Version() >= OPENGL_VERSION_3_0
            && (wParam == VK_ADD || wParam == VK_SUBTRACT)) {
            StepFilter(wParam == VK_ADD ? 1 : -1);
            return true;
        }
        break;
    case WM_COMMAND:
        return Command(LOWORD(wParam));
    case WM_SETCURSOR:
        // The game draws its pointer over the picture; the black bars of a
        // window have the arrow.
        if (LOWORD(lParam) != HTCLIENT || !gpMouseManager || gpMouseManager->UsesSystemCursors())
            break;
        SetCursor(!gConfig.wc.bFullScreen && !OverPicture() ? LoadCursorA(NULL, IDC_ARROW)
                                                            : NULL);
        result = TRUE;
        return true;
    case WM_GETMINMAXINFO:
        if (!gConfig.wc.bFullScreen) {
            // The picture's smallest size, and the largest window there is.
            const i32 smallestWidth = 240;
            const i32 smallestHeight = 180;
            const i32 largestSize = 0x7fff;
            RECT smallest = {0, 0, smallestWidth, smallestHeight};
            AdjustWindowRect(&smallest, GetWindowLongA(hwndApp, GWL_STYLE), TRUE);
            MINMAXINFO* sizes = reinterpret_cast<MINMAXINFO*>(lParam);
            sizes->ptMinTrackSize.x = smallest.right - smallest.left;
            sizes->ptMinTrackSize.y = smallest.bottom - smallest.top;
            sizes->ptMaxTrackSize.x = largestSize;
            sizes->ptMaxTrackSize.y = largestSize;
            return true;
        }
        break;
    case WM_ACTIVATE:
        // A full-screen window that loses the focus minimises with
        // Graphics.Fullscreen.Minimize, and comes back to the front when it
        // gets the focus again.
        if (!gConfig.wc.bFullScreen)
            break;
        if (LOWORD(wParam) == WA_INACTIVE) {
            if (gHDOptions.fullscreenMinimize)
                ShowWindow(hwndApp, SW_MINIMIZE);
        } else if (gHDOptions.fullscreenMinimize) {
            ShowWindow(hwndApp, SW_RESTORE);
        } else {
            SetWindowPos(hwndApp, HWND_TOP, 0, 0, 0, 0,
                         SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        }
        break;
    case WM_MOVE:
        m_renderer.Redraw();
        break;
    }
    return false;
}

void TOpenGlPresenter::OptionsChanged()
{
    m_renderer.SetOptions(gHDOptions.openGl);
    if (hmnuApp)
        MarkOpenGlMenus(hmnuApp, gHDOptions.openGl, m_renderer);
}

void TOpenGlPresenter::SetFilter(i32 filter)
{
    gHDOptions.openGl.filter = filter;
    gHDOptions.SaveOpenGlOption("Scaling", filter);
    OptionsChanged();
}

// The next or previous filter, named in the chat lines of the adventure
// screen.
void TOpenGlPresenter::StepFilter(i32 step)
{
    SetFilter((gHDOptions.openGl.filter + step + OPENGL_FILTER_COUNT) % OPENGL_FILTER_COUNT);
    if (gpAdvManager)
        chatMan.AddChat("\x17%s}", OpenGlFilterName(gHDOptions.openGl.filter));
}

void TOpenGlPresenter::ChangeRenderer(i32 renderer)
{
    const i32 before = gHDOptions.openGl.renderer;
    if (renderer == before)
        return;
    gHDOptions.openGl.renderer = renderer;
    EnterCriticalSection(&m_lock);
    CloseSurface();
    m_surfaceWidth = m_surfaceHeight = 0;
    bool open = OpenSurface();
    if (!open) {
        gHDOptions.openGl.renderer = before;
        open = OpenSurface();
    }
    if (open) {
        Fit();
        // The new renderer has no picture yet.
        const RECT screen = {0, 0, gScreen.width, gScreen.height};
        Show(screen);
    }
    LeaveCriticalSection(&m_lock);
    gHDOptions.SaveOpenGlOption("Renderer", gHDOptions.openGl.renderer);
    // A filter that is too much for this version is given up for good.
    const i32 usable = m_renderer.UsableFilter(gHDOptions.openGl.filter);
    if (gHDOptions.openGl.filter > m_renderer.LastFilter())
        SetFilter(usable);
    OptionsChanged();
}

bool TOpenGlPresenter::Command(i32 command)
{
    TOpenGlOptions& options = gHDOptions.openGl;
    if (command >= OPENGL_COMMAND_FILTER && command <= OPENGL_COMMAND_FILTER_LAST) {
        SetFilter(command - OPENGL_COMMAND_FILTER);
        return true;
    }
    if (command >= OPENGL_COMMAND_RENDERER && command <= OPENGL_COMMAND_RENDERER_LAST) {
        ChangeRenderer(command - OPENGL_COMMAND_RENDERER);
        return true;
    }
    switch (command) {
    case OPENGL_COMMAND_ASPECT:
        options.keepAspect = !options.keepAspect;
        gHDOptions.SaveOpenGlOption("Aspect", options.keepAspect ? 1 : 0);
        OptionsChanged();
        Resize();
        return true;
    case OPENGL_COMMAND_VSYNC:
        options.vSync = options.vSync ? OPENGL_VSYNC_OFF : OPENGL_VSYNC_ON;
        gHDOptions.SaveOpenGlOption("VSync", options.vSync);
        OptionsChanged();
        return true;
    case OPENGL_COMMAND_BENCHMARK:
        // The benchmark and its counter go together.
        options.benchmark = !options.benchmark;
        options.showFps = options.benchmark;
        gHDOptions.SaveOpenGlOption("Benchmark", options.benchmark ? 1 : 0);
        gHDOptions.SaveOpenGlOption("ShowFPS", options.showFps ? 1 : 0);
        OptionsChanged();
        return true;
    case OPENGL_COMMAND_SHOW_FPS:
        options.showFps = !options.showFps;
        gHDOptions.SaveOpenGlOption("ShowFPS", options.showFps ? 1 : 0);
        if (!options.showFps && options.benchmark) {
            options.benchmark = false;
            gHDOptions.SaveOpenGlOption("Benchmark", 0);
        }
        OptionsChanged();
        return true;
    case OPENGL_COMMAND_COLORS:
        AdjustColors();
        return true;
    case OPENGL_COMMAND_ABOUT:
        gpMouseManager->ShowSystemCursor(true);
        MessageBoxA(hwndApp, m_renderer.Description().c_str(), "OpenGL",
                    MB_OK | MB_ICONINFORMATION);
        gpMouseManager->ShowSystemCursor(false);
        return true;
    }
    return false;
}

void TOpenGlPresenter::ShowColors(const TOpenGlColors& colors)
{
    TOpenGlOptions shown = gHDOptions.openGl;
    shown.colors = colors;
    m_renderer.SetOptions(shown);
}

// The colours of the picture as the game draws it, counted for the
// dialog's diagram.
static void CountColors(const Bitmap16Bit& picture, TColorCounts& counts)
{
    memset(&counts, 0, sizeof(counts));
    counts.pixels = picture.GetWidth() * picture.GetHeight();
    for (i32 y = 0; y < picture.GetHeight(); ++y) {
        const TPixel32* row32 = picture.GetMap32(0, y);
        const u16* row16 = picture.GetMap(0, y);
        for (i32 x = 0; x < picture.GetWidth(); ++x) {
            const TPixel32 pixel
                = TrueColorScreen() ? row32[x] : Pixel32FromRGB565(row16[x]);
            ++counts.count[TColorCounts::RED][RedOfPixel32(pixel)];
            ++counts.count[TColorCounts::GREEN][GreenOfPixel32(pixel)];
            ++counts.count[TColorCounts::BLUE][BlueOfPixel32(pixel)];
        }
    }
}

void TOpenGlPresenter::AdjustColors()
{
    TColorCounts counts;
    EnterCriticalSection(&m_lock);
    CountColors(m_buffers.Shown(), counts);
    LeaveCriticalSection(&m_lock);
    TOpenGlColors colors = gHDOptions.openGl.colors;
    gpMouseManager->ShowSystemCursor(true);
    if (AdjustOpenGlColors(hwndApp, counts, *this, colors)) {
        gHDOptions.openGl.colors = colors;
        gHDOptions.SaveOpenGlColors();
    }
    gpMouseManager->ShowSystemCursor(false);
    m_renderer.SetOptions(gHDOptions.openGl);
}
