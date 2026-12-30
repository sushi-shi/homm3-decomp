#include "prefs.h"

#include "platform.h"
#include <ddraw.h>
#include <stdlib.h>
#include <string.h>

#include "presenter.h"

#include "advmgr.h"
#include "bink.h"
#include "bitmap16.h"
#include "hdwindow.h"
#include "hdoptions.h"
#include "inputmgr.h"
#include "kbwin.h"
#include "mousemgr.h"
#include "remote.h"
#include "scalers.h"
#include "screenbuffers.h"
#include "screengeometry.h"
#include "truecolor.h"
#include "wingraph.h"

// The filters of the resizable windows, by Graphics.DD.Scaling at 16 bits
// and Graphics.GDI.Scaling at 32 bits.
enum EWindowFilter {
    FILTER_NONE,
    FILTER_BILINEAR,
    FILTER_BILINEAR_SHARPER,
    FILTER_BILINEAR_2X_SHARPER,
    FILTER_BILINEAR_3X_SHARPER,
    FILTER_LINEAR_AND_SHARPEN,
    // The picture enlarged twice with 2xSaI, then scaled as the two
    // before.
    FILTER_BSA_2X_SHARPER,
    FILTER_BSA_AND_SHARPEN
};

static const EWindowFilter g_16BitFilters[WINDOW_SCALING_COUNT] = {
    FILTER_BILINEAR, FILTER_BILINEAR_SHARPER, FILTER_BILINEAR_2X_SHARPER,
    FILTER_BILINEAR_3X_SHARPER
};

// The "BSA" settings sharpen a 2xSaI enlargement; a build without 2xSaI
// sharpens the plain bilinear one instead. "Custom", not made in HD either,
// shows nearest pixels.
static const EWindowFilter g_32BitFilters[GDI_SCALING_COUNT] = {
    FILTER_NONE, FILTER_BILINEAR_SHARPER, FILTER_BILINEAR_2X_SHARPER,
    FILTER_LINEAR_AND_SHARPEN, FILTER_BSA_2X_SHARPER,
    FILTER_BSA_AND_SHARPEN, FILTER_NONE
};
static const char* const g_32BitFilterNames[GDI_SCALING_COUNT] = {
    "None", "Linear Sharper", "Linear 2xSharper", "Linear + Sharpen",
    "BSA 2xSharper", "BSA + Sharpen", "Custom"
};


// A top-down 32-bit DIB section selected into its own memory DC, so GDI
// can copy it to the window.
struct TDibPicture {
    HDC dc;
    HBITMAP bitmap;
    HGDIOBJ oldBitmap;
    u32* bits;
    i32 width;
    i32 height;

    TDibPicture() : dc(NULL), bitmap(NULL), oldBitmap(NULL), bits(NULL),
                    width(0), height(0) {}

    bool Create(i32 w, i32 h)
    {
        Release();
        BITMAPINFO info;
        memset(&info, 0, sizeof(info));
        info.bmiHeader.biSize = sizeof(info.bmiHeader);
        info.bmiHeader.biWidth = w;
        info.bmiHeader.biHeight = -h;
        info.bmiHeader.biPlanes = 1;
        info.bmiHeader.biBitCount = kPixel32Bits;
        info.bmiHeader.biCompression = BI_RGB;
        void* memory = NULL;
        bitmap = CreateDIBSection(NULL, &info, DIB_RGB_COLORS, &memory, NULL, 0);
        if (!bitmap)
            return false;
        dc = CreateCompatibleDC(NULL);
        oldBitmap = SelectObject(dc, bitmap);
        bits = static_cast<u32*>(memory);
        width = w;
        height = h;
        memset(bits, 0, static_cast<size_t>(w) * h * sizeof(u32));
        return true;
    }

    void Release()
    {
        if (dc) {
            SelectObject(dc, oldBitmap);
            DeleteDC(dc);
            dc = NULL;
        }
        if (bitmap) {
            DeleteObject(bitmap);
            bitmap = NULL;
        }
        bits = NULL;
        width = height = 0;
    }

    u32* Row(i32 y) const { return bits + static_cast<size_t>(y) * width; }
};

// How many more source pixels count on each side of a changed rectangle
// for the filters, and for 2xSaI, whose blocks also read that far.
static const i32 FILTER_REACH = 2;
static const i32 ENLARGING_REACH = 2;
// How many bilinear pixels the five-tap sharpening reads on each side of
// its own.
static const i32 SHARPENING_REACH = 1;
// How many times wider and higher 2xSaI makes the picture.
static const i32 ENLARGEMENT = 2;

// The game in a window shown through GDI, from the picture of the screen
// buffers (screenbuffers.h):
//
//   shown --widen to 32 bits (if 16)--> picture --scale--> scaled --BitBlt--> window
//
// In mode 1 the window shows the picture pixel for pixel and full screen
// is a display mode of the screen's size at the desktop's depth. In the
// resizable modes the picture fills the client area at its own
// proportions, black bars beside or under it, and full screen is a
// window without a frame covering its monitor. A picture scaled to
// exactly the screen's size is copied pixel for pixel too.
class TGdiPresenter : public TPresenter {
public:
    explicit TGdiPresenter(EGraphicsMode mode);
    virtual ~TGdiPresenter();

    virtual bool Open();
    virtual void Close();
    virtual void Present(const RECT& rect);
    virtual void Paint(const RECT& rect);
    virtual bool SetFullScreen(i32 fullScreen);
    virtual bool DesktopShowsWindow();
    virtual bool ChangesDisplayMode() const { return !m_resizable; }
    virtual bool Resizable() const { return m_resizable; }
    virtual void Resize();
    virtual bool WindowMessage(UINT msg, WPARAM wParam, LPARAM lParam, LRESULT& result);
    virtual POINT DesktopToGame(POINT desktop, bool evenX) const;
    virtual POINT ClientToGame(POINT client) const;
    virtual RECT PictureRect() const;
    virtual bool DrawsPointer() const { return true; }
    virtual void RedrawPointer(const RECT& oldRect, const RECT& newRect);
    virtual i32 BinkSurfaceType() const
    {
        return TrueColorScreen() ? BINKSURFACE32 : BINKSURFACE565;
    }
    virtual std::string Description() const { return "GDI"; }

private:
    // Fit the picture into the client area.
    void Fit();
    bool OneToOne() const
    {
        return m_pictureRect.right - m_pictureRect.left == gScreen.width
               && m_pictureRect.bottom - m_pictureRect.top == gScreen.height;
    }
    // Draw a rectangle of the screen, in screen pixels, into the window.
    // painting: the whole window is painted, not only what the game changed.
    void Show(HDC window, const RECT& rect, bool painting);
    void PaintBars(HDC window);
    void ShowEverything(HDC window);
    // Scale the part out of the picture into the window-sized one.
    void Scale(const RECT& out);
    // Enlarge the part of the picture around a changed rectangle with
    // 2xSaI, or all of it when the enlargement is not current.
    void Enlarge(const RECT& changed);
    EWindowFilter Filter() const;
    bool Enlarges() const
    {
        return Filter() == FILTER_BSA_2X_SHARPER || Filter() == FILTER_BSA_AND_SHARPEN;
    }
    // Make what the filter setting needs; a 2xSaI filter that cannot have
    // its memory becomes Linear + Sharpen.
    void PrepareFilter();
    // Ctrl+NumPad+ and Ctrl+NumPad- in the 32-bit window.
    enum { PREVIOUS_FILTER = -1, NEXT_FILTER = 1 };
    void ChangeFilter(i32 step);
    bool SetDisplayMode(bool fullScreen);

    const bool m_resizable;
    const bool m_32BitFilters;
    // The filter setting, an index into the mode's table.
    i32 m_filter;
    TScreenBuffers m_buffers;
    TDibPicture m_picture;
    TDibPicture m_scaled;
    // The bilinear picture before the five-tap sharpening: a column and a
    // row more than m_scaled has.
    u32* m_unsharpened;
    // The picture enlarged twice with 2xSaI, and whether it shows the
    // picture as it is now.
    u32* m_enlarged;
    bool m_enlargedCurrent;
    // Graphics.Threads share the scaling of the 32-bit window.
    TScalerThreads m_threads;
    // Where the picture lies in the client area.
    RECT m_pictureRect;
    // Show everything again at the first mouse move after the game
    // comes back to the front.
    bool m_redrawOnMouseMove;
    // Present runs on the game's thread, RedrawPointer also on the
    // thread that animates the pointer while a game loads.
    CRITICAL_SECTION m_lock;
};

TPresenter* NewGdiPresenter(EGraphicsMode mode)
{
    return new TGdiPresenter(mode);
}

TGdiPresenter::TGdiPresenter(EGraphicsMode mode)
    : m_resizable(mode != GRAPHICS_MODE_GDI),
      m_32BitFilters(mode == GRAPHICS_MODE_GDI_32_RESIZABLE), m_filter(0),
      m_unsharpened(NULL), m_enlarged(NULL), m_enlargedCurrent(false),
      m_redrawOnMouseMove(false)
{
    const i32 settings = m_32BitFilters ? i32(GDI_SCALING_COUNT) : i32(WINDOW_SCALING_COUNT);
    m_filter = m_32BitFilters ? gHDOptions.gdiScalingFilter : gHDOptions.windowScalingFilter;
    if (m_filter < 0)
        m_filter = 0;
    if (m_filter >= settings)
        m_filter = settings - 1;
    SetRect(&m_pictureRect, 0, 0, LAYOUT_WIDTH, LAYOUT_HEIGHT);
    InitializeCriticalSection(&m_lock);
}

TGdiPresenter::~TGdiPresenter()
{
    Close();
    DeleteCriticalSection(&m_lock);
}

bool TGdiPresenter::Open()
{
    if (m_buffers.IsOpen())
        return true;
    m_buffers.Open();
    m_picture.Create(gScreen.width, gScreen.height);
    if (m_32BitFilters)
        m_threads.Start(gHDOptions.scalingThreads);
    PrepareFilter();

    if (!m_resizable && gConfig.wc.bFullScreen && !SetDisplayMode(true))
        gConfig.wc.bFullScreen = false;
    Fit();
    return true;
}

void TGdiPresenter::Close()
{
    if (!m_buffers.IsOpen())
        return;
    if (!m_resizable && gConfig.wc.bFullScreen)
        SetDisplayMode(false);
    m_threads.Stop();
    m_picture.Release();
    m_scaled.Release();
    delete[] m_unsharpened;
    m_unsharpened = NULL;
    free(m_enlarged);
    m_enlarged = NULL;
    m_enlargedCurrent = false;
    m_buffers.Close();
}

// A display mode of the screen's size at the desktop's depth, or the
// desktop's own mode again.
bool TGdiPresenter::SetDisplayMode(bool fullScreen)
{
    if (!fullScreen)
        return ChangeDisplaySettingsA(NULL, 0) == DISP_CHANGE_SUCCESSFUL;
    DEVMODEA mode;
    memset(&mode, 0, sizeof(mode));
    mode.dmSize = sizeof(mode);
    mode.dmPelsWidth = gScreen.width;
    mode.dmPelsHeight = gScreen.height;
    mode.dmFields = DM_PELSWIDTH | DM_PELSHEIGHT;
    return ChangeDisplaySettingsA(&mode, CDS_FULLSCREEN) == DISP_CHANGE_SUCCESSFUL;
}

void TGdiPresenter::Fit()
{
    RECT client;
    if (!hwndApp || !GetClientRect(hwndApp, &client) || client.right <= 0
        || client.bottom <= 0 || !m_resizable) {
        SetRect(&m_pictureRect, 0, 0, gScreen.width, gScreen.height);
        return;
    }
    // Full width when the client area is relatively taller than the
    // screen, else full height.
    i32 width;
    i32 height;
    if (client.right * gScreen.height <= client.bottom * gScreen.width) {
        width = client.right;
        height = client.right * gScreen.height / gScreen.width;
    } else {
        height = client.bottom;
        width = client.bottom * gScreen.width / gScreen.height;
    }
    if (width < 1)
        width = 1;
    if (height < 1)
        height = 1;
    m_pictureRect.left = (client.right - width) / 2;
    m_pictureRect.top = (client.bottom - height) / 2;
    m_pictureRect.right = m_pictureRect.left + width;
    m_pictureRect.bottom = m_pictureRect.top + height;
    if (!OneToOne() && (m_scaled.width < width || m_scaled.height < height)) {
        // Room for the largest picture seen so far.
        m_scaled.Create(max(width, m_scaled.width), max(height, m_scaled.height));
        delete[] m_unsharpened;
        m_unsharpened = new u32[(m_scaled.width + SHARPENING_REACH)
                                * (m_scaled.height + SHARPENING_REACH)];
    }
}

void TGdiPresenter::Show(HDC window, const RECT& requested, bool painting)
{
    RECT rect;
    if (!m_buffers.IsOpen() || !ClipToScreen(requested, rect))
        return;
    const i32 width = rect.right - rect.left;
    const i32 height = rect.bottom - rect.top;
    const Bitmap16Bit& shown = m_buffers.Compose(rect);

    GdiFlush();
    for (i32 y = rect.top; y < rect.bottom; ++y) {
        u32* target = m_picture.Row(y) + rect.left;
        if (TrueColorScreen()) {
            // The unused byte of a 32-bit pixel is cleared.
            const TPixel32* source = shown.GetMap32(rect.left, y);
            for (i32 x = 0; x < width; ++x)
                target[x] = source[x] & kPixel32ColorMask;
        } else {
            // The window that never scales shows 16-bit pixels as Windows
            // would; the scalers start from zeros in the low bits.
            const u16* source = shown.GetMap(rect.left, y);
            i32 x;
            if (m_resizable) {
                for (x = 0; x < width; ++x)
                    target[x] = Pixel32FromRGB565(source[x]);
            } else {
                for (x = 0; x < width; ++x)
                    target[x] = ShownPixel32FromRGB565(source[x]);
            }
        }
    }

    if (OneToOne()) {
        BitBlt(window, m_pictureRect.left + rect.left,
               m_pictureRect.top + rect.top, width, height, m_picture.dc,
               rect.left, rect.top, SRCCOPY);
        m_enlargedCurrent = false;
        return;
    }

    // The scaled pixels whose source lies in rect, left and top rounded
    // down, right and bottom up. A filter also reads the neighbours of
    // its source pixels and sharpens against the neighbours of its own,
    // so more source pixels count on every side, and 2xSaI reads further
    // again.
    const i32 scaledWidth = m_pictureRect.right - m_pictureRect.left;
    const i32 scaledHeight = m_pictureRect.bottom - m_pictureRect.top;
    RECT source = rect;
    if (Enlarges()) {
        Enlarge(rect);
        const i32 reach = FILTER_REACH + ENLARGING_REACH;
        InflateRect(&source, reach, reach);
    } else if (Filter() != FILTER_NONE) {
        InflateRect(&source, FILTER_REACH, FILTER_REACH);
    }
    RECT out;
    out.left = max(0, source.left) * scaledWidth / gScreen.width;
    out.top = max(0, source.top) * scaledHeight / gScreen.height;
    out.right = (source.right * scaledWidth + gScreen.width - 1) / gScreen.width;
    out.bottom = (source.bottom * scaledHeight + gScreen.height - 1) / gScreen.height;
    if (out.right > scaledWidth)
        out.right = scaledWidth;
    if (out.bottom > scaledHeight)
        out.bottom = scaledHeight;

    Scale(out);
    // As in the HD edition, the 2xSaI filters leave the window's last column
    // and row as they are until the window is painted.
    if (Enlarges() && !painting) {
        out.right = min(out.right, scaledWidth - 1);
        out.bottom = min(out.bottom, scaledHeight - 1);
    }
    BitBlt(window, m_pictureRect.left + out.left, m_pictureRect.top + out.top,
           out.right - out.left, out.bottom - out.top, m_scaled.dc, out.left,
           out.top, SRCCOPY);
}

// Black round the picture.
void TGdiPresenter::PaintBars(HDC window)
{
    RECT client;
    GetClientRect(hwndApp, &client);
    const RECT& p = m_pictureRect;
    PatBlt(window, 0, 0, client.right, p.top, BLACKNESS);
    PatBlt(window, 0, p.bottom, client.right, client.bottom - p.bottom, BLACKNESS);
    PatBlt(window, 0, p.top, p.left, p.bottom - p.top, BLACKNESS);
    PatBlt(window, p.right, p.top, client.right - p.right, p.bottom - p.top,
           BLACKNESS);
}

void TGdiPresenter::ShowEverything(HDC window)
{
    PaintBars(window);
    RECT screen = {0, 0, gScreen.width, gScreen.height};
    Show(window, screen, true);
}

void TGdiPresenter::Present(const RECT& rect)
{
    RECT dirty;
    EnterCriticalSection(&m_lock);
    if (m_buffers.Take(rect, dirty)) {
        HDC window = GetDC(hwndApp);
        Show(window, dirty, false);
        ReleaseDC(hwndApp, window);
    }
    LeaveCriticalSection(&m_lock);
}

void TGdiPresenter::Paint(const RECT&)
{
    if (!m_buffers.IsOpen())
        return;
    EnterCriticalSection(&m_lock);
    HDC window = GetDC(hwndApp);
    ShowEverything(window);
    ReleaseDC(hwndApp, window);
    LeaveCriticalSection(&m_lock);
}

void TGdiPresenter::RedrawPointer(const RECT& oldRect, const RECT& newRect)
{
    if (!m_buffers.IsOpen() || IsIconic(hwndApp))
        return;
    EnterCriticalSection(&m_lock);
    HDC window = GetDC(hwndApp);
    RECT both;
    UnionRect(&both, &oldRect, &newRect);
    Show(window, both, false);
    ReleaseDC(hwndApp, window);
    LeaveCriticalSection(&m_lock);
}

void TGdiPresenter::Resize()
{
    if (!m_buffers.IsOpen() || IsIconic(hwndApp))
        return;
    EnterCriticalSection(&m_lock);
    Fit();
    HDC window = GetDC(hwndApp);
    ShowEverything(window);
    ReleaseDC(hwndApp, window);
    LeaveCriticalSection(&m_lock);
    UpdatePointerConfinement();
    // System cursors follow the picture's scale.
    if (gpMouseManager)
        gpMouseManager->RescaleSystemCursors();
}

bool TGdiPresenter::SetFullScreen(i32 fullScreen)
{
    if (gConfig.wc.bFullScreen == fullScreen)
        return true;
    if (!m_resizable) {
        if (!SetDisplayMode(fullScreen != 0))
            return true;
    }
    gConfig.wc.bFullScreen = fullScreen;
    SwitchGameWindow(fullScreen != 0);
    Resize();
    return true;
}

// Every desktop depth can show the window; the desktop is measured for
// the window's position checks.
bool TGdiPresenter::DesktopShowsWindow()
{
    GetDesktopInfo();
    return true;
}

POINT TGdiPresenter::ClientToGame(POINT client) const
{
    const i32 scaledWidth = m_pictureRect.right - m_pictureRect.left;
    const i32 scaledHeight = m_pictureRect.bottom - m_pictureRect.top;
    POINT pixel;
    pixel.x = (client.x - m_pictureRect.left) * gScreen.width / scaledWidth;
    pixel.y = (client.y - m_pictureRect.top) * gScreen.height / scaledHeight;
    // In full screen the pointer cannot leave the picture.
    if (gConfig.wc.bFullScreen) {
        if (pixel.x < 0)
            pixel.x = 0;
        if (pixel.x >= gScreen.width)
            pixel.x = gScreen.width - 1;
        if (pixel.y < 0)
            pixel.y = 0;
        if (pixel.y >= gScreen.height)
            pixel.y = gScreen.height - 1;
    }
    return pixel;
}

POINT TGdiPresenter::DesktopToGame(POINT desktop, bool evenX) const
{
    ScreenToClient(hwndApp, &desktop);
    POINT pixel = ClientToGame(desktop);
    if (evenX)
        pixel.x &= ~1;
    return pixel;
}

RECT TGdiPresenter::PictureRect() const
{
    return m_pictureRect;
}

// A full-screen window that loses the focus minimises with
// Graphics.Fullscreen.Minimize, and comes back to the front when it gets
// the focus again.
bool TGdiPresenter::WindowMessage(UINT msg, WPARAM wParam, LPARAM, LRESULT&)
{
    switch (msg) {
    case WM_KEYDOWN:
    case WM_SYSKEYDOWN:
        if (m_32BitFilters && KeyHeld(VK_CONTROL)) {
            if (wParam == VK_ADD)
                ChangeFilter(NEXT_FILTER);
            else if (wParam == VK_SUBTRACT)
                ChangeFilter(PREVIOUS_FILTER);
        }
        break;
    case WM_ACTIVATE:
        if (LOWORD(wParam) == WA_INACTIVE) {
            if (m_resizable && gHDOptions.fullscreenMinimize)
                ShowWindow(hwndApp, SW_MINIMIZE);
            break;
        }
        m_redrawOnMouseMove = true;
        if (m_resizable && gConfig.wc.bFullScreen) {
            if (gHDOptions.fullscreenMinimize)
                ShowWindow(hwndApp, SW_RESTORE);
            else
                SetWindowPos(hwndApp, HWND_TOP, 0, 0, 0, 0,
                             SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        }
        break;
    case WM_MOUSEMOVE:
        if (!m_redrawOnMouseMove)
            break;
        m_redrawOnMouseMove = false;
        InvalidateRect(hwndApp, NULL, FALSE);
        break;
    case WM_MOVE:
    case WM_WINDOWPOSCHANGED:
        InvalidateRect(hwndApp, NULL, FALSE);
        break;
    }
    return false;
}

EWindowFilter TGdiPresenter::Filter() const
{
    if (!m_32BitFilters)
        return g_16BitFilters[m_filter];
    const EWindowFilter filter = g_32BitFilters[m_filter];
    if (!Have2xSaI() && filter == FILTER_BSA_2X_SHARPER)
        return FILTER_BILINEAR_2X_SHARPER;
    if (!Have2xSaI() && filter == FILTER_BSA_AND_SHARPEN)
        return FILTER_LINEAR_AND_SHARPEN;
    return filter;
}

void TGdiPresenter::PrepareFilter()
{
    if (!Enlarges())
        return;
    if (!MakeColorLengths(m_threads)) {
        MessageBoxA(NULL, "Failed to allocate 64 MB of memory required for the graphics filter!",
                    "Error", MB_ICONERROR);
        m_filter = GDI_SCALING_LINEAR_SHARPEN;
        return;
    }
    if (!m_enlarged) {
        m_enlarged = static_cast<u32*>(
            malloc(static_cast<size_t>(gScreen.width) * ENLARGEMENT
                   * gScreen.height * ENLARGEMENT * sizeof(u32)));
        m_enlargedCurrent = false;
        if (!m_enlarged)
            m_filter = GDI_SCALING_LINEAR_SHARPEN;
    }
}

// 2xSaI gives each thread at least this many source rows.
static const i32 ENLARGED_ROWS_PER_THREAD = 3;

void TGdiPresenter::Enlarge(const RECT& changed)
{
    // A changed pixel is read by the blocks of the pixels round it.
    RECT blocks = changed;
    InflateRect(&blocks, ENLARGING_REACH, ENLARGING_REACH);
    RECT screen = {0, 0, gScreen.width, gScreen.height};
    if (!m_enlargedCurrent)
        blocks = screen;
    IntersectRect(&blocks, &blocks, &screen);
    TScalePass pass;
    pass.kernel = TScalePass::KERNEL_2XSAI;
    pass.sharpening = SHARPEN_NONE;
    pass.step = STEP_PLAIN;
    pass.source.bits = m_picture.bits;
    pass.source.width = m_picture.width;
    pass.source.height = m_picture.height;
    pass.source.pitch = m_picture.width;
    pass.target.bits = m_enlarged;
    pass.target.width = gScreen.width * ENLARGEMENT;
    pass.target.height = gScreen.height * ENLARGEMENT;
    pass.target.pitch = gScreen.width * ENLARGEMENT;
    m_threads.Run(pass, blocks, ENLARGED_ROWS_PER_THREAD);
    m_enlargedCurrent = true;
}

// Single-pass filters give each thread at least this many rows, the
// passes after 2xSaI at least this many.
static const i32 ROWS_PER_THREAD = 32;
static const i32 ROWS_PER_THREAD_AFTER_2XSAI = 4;

void TGdiPresenter::Scale(const RECT& out)
{
    const i32 scaledWidth = m_pictureRect.right - m_pictureRect.left;
    const i32 scaledHeight = m_pictureRect.bottom - m_pictureRect.top;
    TScalePass pass;
    pass.kernel = TScalePass::KERNEL_BILINEAR;
    pass.sharpening = SHARPEN_NONE;
    pass.step = m_32BitFilters ? STEP_HALF_PIXEL_MORE : STEP_PLAIN;
    pass.source.bits = m_picture.bits;
    pass.source.width = m_picture.width;
    pass.source.height = m_picture.height;
    pass.source.pitch = m_picture.width;
    pass.target.bits = m_scaled.bits;
    pass.target.width = scaledWidth;
    pass.target.height = scaledHeight;
    pass.target.pitch = m_scaled.width;
    i32 rows = ROWS_PER_THREAD;
    if (Enlarges()) {
        // The window shows the enlarged picture.
        pass.source.bits = m_enlarged;
        pass.source.width = gScreen.width * ENLARGEMENT;
        pass.source.height = gScreen.height * ENLARGEMENT;
        pass.source.pitch = gScreen.width * ENLARGEMENT;
        rows = ROWS_PER_THREAD_AFTER_2XSAI;
    }
    switch (Filter()) {
    case FILTER_NONE:
        pass.kernel = TScalePass::KERNEL_NEAREST;
        break;
    case FILTER_BILINEAR:
        break;
    case FILTER_BILINEAR_SHARPER:
        pass.sharpening = SHARPEN_TERMS_EIGHTH;
        break;
    case FILTER_BILINEAR_2X_SHARPER:
        pass.sharpening = SHARPEN_TERMS_QUARTER;
        break;
    case FILTER_BILINEAR_3X_SHARPER:
    case FILTER_BSA_2X_SHARPER:
        // The enlarged picture is softer, so it is sharpened more.
        pass.sharpening = SHARPEN_TERMS_HALF;
        break;
    case FILTER_LINEAR_AND_SHARPEN:
    case FILTER_BSA_AND_SHARPEN: {
        // The sharpening reads one bilinear pixel round each of its own, on
        // the right and below past the window's last ones too.
        RECT around = out;
        InflateRect(&around, SHARPENING_REACH, SHARPENING_REACH);
        RECT whole = {0, 0, scaledWidth + SHARPENING_REACH, scaledHeight + SHARPENING_REACH};
        IntersectRect(&around, &around, &whole);
        const TPixelPlane scaled = pass.target;
        pass.target.bits = m_unsharpened;
        pass.target.pitch = m_scaled.width + SHARPENING_REACH;
        m_threads.Run(pass, around, rows);
        pass.kernel = TScalePass::KERNEL_FIVE_TAP;
        pass.sharpening = Filter() == FILTER_BSA_AND_SHARPEN
            ? SHARPEN_CROSS_QUARTER : SHARPEN_CROSS_FIFTH;
        pass.source = pass.target;
        pass.source.width = scaledWidth + SHARPENING_REACH;
        pass.source.height = scaledHeight + SHARPENING_REACH;
        pass.target = scaled;
        // The first column and row have no pixel before them. As in the HD
        // edition they are left out: they keep what the filter before this
        // one drew there, or stay black.
        RECT sharpened = out;
        sharpened.left = max(SHARPENING_REACH, sharpened.left);
        sharpened.top = max(SHARPENING_REACH, sharpened.top);
        m_threads.Run(pass, sharpened, rows);
        return;
    }
    }
    m_threads.Run(pass, out, rows);
}

// The next or previous filter, named in the chat lines of the adventure
// screen; the window shows the picture again with it.
void TGdiPresenter::ChangeFilter(i32 step)
{
    m_filter = (m_filter + step + GDI_SCALING_COUNT) % GDI_SCALING_COUNT;
    PrepareFilter();
    m_enlargedCurrent = false;
    if (gpAdvManager)
        chatMan.AddChat("\x17%s}", g_32BitFilterNames[m_filter]);
    EnterCriticalSection(&m_lock);
    HDC window = GetDC(hwndApp);
    const RECT screen = {0, 0, gScreen.width, gScreen.height};
    Show(window, screen, false);
    ReleaseDC(hwndApp, window);
    LeaveCriticalSection(&m_lock);
}
