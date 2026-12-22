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
#include "kbwin.h"
#include "mousemgr.h"
#include "remote.h"
#include "resourcemanager.h"
#include "scalers.h"
#include "screengeometry.h"
#include "smackmgr.h"
#include "wingraph.h"
#include "winmgr.h"

// The game draws RGB565 pixels whatever the desktop uses.
static const unsigned long RED_MASK_565 = 0xf800;
static const unsigned long GREEN_MASK_565 = 0x07e0;
static const unsigned long BLUE_MASK_565 = 0x001f;

// A 565 pixel widened to 8 bits a channel by shifting: the low bits
// stay zero, so white becomes 0xf8fcf8.
static inline unsigned long Widen565(unsigned short pixel)
{
    return ((pixel & RED_MASK_565) << 8) | ((pixel & GREEN_MASK_565) << 5)
           | ((pixel & BLUE_MASK_565) << 3);
}

// The filters of the resizable windows, by Graphics.DD.Scaling at 16 bits
// and Graphics.GDI.Scaling at 32 bits.
enum EWindowFilter {
    FILTER_NONE,
    FILTER_BILINEAR,
    FILTER_BILINEAR_SHARPER,
    FILTER_BILINEAR_2X_SHARPER,
    FILTER_BILINEAR_3X_SHARPER,
    FILTER_LINEAR_SHARPER,
    FILTER_LINEAR_2X_SHARPER,
    FILTER_LINEAR_AND_SHARPEN,
    // The picture enlarged twice with 2xSaI, then scaled as the two
    // before.
    FILTER_BSA_2X_SHARPER,
    FILTER_BSA_AND_SHARPEN
};

static const EWindowFilter g_16BitFilters[] = {
    FILTER_BILINEAR, FILTER_BILINEAR_SHARPER, FILTER_BILINEAR_2X_SHARPER,
    FILTER_BILINEAR_3X_SHARPER
};

// Graphics.GDI.Scaling 4 and 5 sharpen a 2xSaI enlargement ("BSA"); a
// build without 2xSaI sharpens the plain bilinear one instead. 6 is
// "Custom", not made in HD either, and shows nearest pixels.
static const EWindowFilter g_32BitFilters[] = {
    FILTER_NONE, FILTER_LINEAR_SHARPER, FILTER_LINEAR_2X_SHARPER,
    FILTER_LINEAR_AND_SHARPEN, FILTER_BSA_2X_SHARPER,
    FILTER_BSA_AND_SHARPEN, FILTER_NONE
};
static const char* const g_32BitFilterNames[] = {
    "None", "Linear Sharper", "Linear 2xSharper", "Linear + Sharpen",
    "BSA 2xSharper", "BSA + Sharpen", "Custom"
};
static const int FILTER_SETTINGS_16 = sizeof(g_16BitFilters) / sizeof(g_16BitFilters[0]);
static const int FILTER_SETTINGS_32 = sizeof(g_32BitFilters) / sizeof(g_32BitFilters[0]);

// A top-down 32-bit DIB section selected into its own memory DC, so GDI
// can copy it to the window.
struct TDibPicture {
    HDC dc;
    HBITMAP bitmap;
    HGDIOBJ oldBitmap;
    unsigned long* bits;
    int width;
    int height;

    TDibPicture() : dc(NULL), bitmap(NULL), oldBitmap(NULL), bits(NULL),
                    width(0), height(0) {}

    bool Create(int w, int h)
    {
        Release();
        BITMAPINFO info;
        memset(&info, 0, sizeof(info));
        info.bmiHeader.biSize = sizeof(info.bmiHeader);
        info.bmiHeader.biWidth = w;
        info.bmiHeader.biHeight = -h;
        info.bmiHeader.biPlanes = 1;
        info.bmiHeader.biBitCount = 32;
        info.bmiHeader.biCompression = BI_RGB;
        void* memory = NULL;
        bitmap = CreateDIBSection(NULL, &info, DIB_RGB_COLORS, &memory, NULL, 0);
        if (!bitmap)
            return false;
        dc = CreateCompatibleDC(NULL);
        oldBitmap = SelectObject(dc, bitmap);
        bits = static_cast<unsigned long*>(memory);
        width = w;
        height = h;
        memset(bits, 0, static_cast<size_t>(w) * h * 4);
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

    unsigned long* Row(int y) const { return bits + static_cast<size_t>(y) * width; }
};

// The game in a window shown through GDI. The presenter keeps the screen
// as last presented, without the pointer, so the software pointer can be
// drawn over it and taken away again without touching the screen buffer
// the game is drawing into:
//
//   back (game draws) --Present--> front --+pointer--> shown
//        shown --widen to 32 bits (if 16)--> picture --scale--> scaled --BitBlt--> window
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

    virtual void Open();
    virtual void Close();
    virtual void Present(const RECT& rect);
    virtual void Paint(const RECT& rect);
    virtual bool SetFullScreen(int fullScreen);
    virtual bool DesktopShowsWindow();
    virtual bool ChangesDisplayMode() const { return !m_resizable; }
    virtual bool Resizable() const { return m_resizable; }
    virtual void Resize();
    virtual void WindowMessage(UINT msg, WPARAM wParam);
    virtual POINT DesktopToGame(POINT desktop, bool evenX) const;
    virtual POINT ClientToGame(POINT client) const;
    virtual RECT PictureRect() const;
    virtual bool DrawsPointer() const { return true; }
    virtual void RedrawPointer(const RECT& oldRect, const RECT& newRect);
    virtual int BinkSurfaceType() const
    {
        return TrueColorScreen() ? BINKSURFACE32 : BINKSURFACE565;
    }

private:
    // Fit the picture into the client area.
    void Fit();
    bool OneToOne() const
    {
        return m_pictureRect.right - m_pictureRect.left == gScreen.width
               && m_pictureRect.bottom - m_pictureRect.top == gScreen.height;
    }
    // Draw a rectangle of the screen, in screen pixels, into the window.
    void Show(HDC window, const RECT& rect);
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
    void ChangeFilter(int step);
    bool SetDisplayMode(bool fullScreen);

    const bool m_resizable;
    const bool m_32BitFilters;
    // The filter setting, an index into the mode's table.
    int m_filter;
    Bitmap16Bit* m_back;
    Bitmap16Bit* m_front;
    Bitmap16Bit* m_shown;
    TDibPicture m_picture;
    TDibPicture m_scaled;
    // The bilinear picture before the five-tap sharpening.
    unsigned long* m_unsharpened;
    // The picture enlarged twice with 2xSaI, and whether it shows the
    // picture as it is now.
    unsigned long* m_enlarged;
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
      m_back(NULL), m_front(NULL), m_shown(NULL), m_unsharpened(NULL),
      m_enlarged(NULL), m_enlargedCurrent(false), m_redrawOnMouseMove(false)
{
    const int settings = m_32BitFilters ? FILTER_SETTINGS_32 : FILTER_SETTINGS_16;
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

void TGdiPresenter::Open()
{
    if (m_back)
        return;
    PixelFormat.dwRGBBitCount = 16;
    PixelFormat.dwRBitMask = RED_MASK_565;
    PixelFormat.dwGBitMask = GREEN_MASK_565;
    PixelFormat.dwBBitMask = BLUE_MASK_565;
    ResourceManager::SetPixelFormat(RED_MASK_565, GREEN_MASK_565, BLUE_MASK_565);
    SmackManager::SetPixelFormat(RED_MASK_565, GREEN_MASK_565, BLUE_MASK_565);

    m_back = new Bitmap16Bit(gScreen.width, gScreen.height);
    m_front = new Bitmap16Bit(gScreen.width, gScreen.height);
    m_shown = new Bitmap16Bit(gScreen.width, gScreen.height);
    m_back->FillRect(0, 0, gScreen.width, gScreen.height, 0);
    m_front->FillRect(0, 0, gScreen.width, gScreen.height, 0);
    m_picture.Create(gScreen.width, gScreen.height);
    if (m_32BitFilters)
        m_threads.Start(gHDOptions.scalingThreads);
    PrepareFilter();

    InitWin.reference(m_back->GetWidth(), m_back->GetHeight(),
                      m_back->GetPitch(), m_back->GetMap());
    if (gpWindowManager && gpWindowManager->screenBitmap) {
        gpWindowManager->screenBitmap->reference(
            m_back->GetWidth(), m_back->GetHeight(), m_back->GetPitch(),
            m_back->GetMap());
    }

    if (!m_resizable && gConfig.wc.bFullScreen && !SetDisplayMode(true))
        gConfig.wc.bFullScreen = 0;
    Fit();
}

void TGdiPresenter::Close()
{
    if (!m_back)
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
    delete m_shown;
    delete m_front;
    delete m_back;
    m_shown = m_front = m_back = NULL;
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
    int width;
    int height;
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
        m_unsharpened = new unsigned long[m_scaled.width * m_scaled.height];
    }
}

void TGdiPresenter::Show(HDC window, const RECT& requested)
{
    RECT rect;
    RECT screen = {0, 0, gScreen.width, gScreen.height};
    if (!m_back || !IntersectRect(&rect, &requested, &screen))
        return;
    const int width = rect.right - rect.left;
    const int height = rect.bottom - rect.top;
    m_front->Draw(rect.left, rect.top, width, height, m_shown, rect.left,
                  rect.top, false);
    if (gpMouseManager)
        gpMouseManager->DrawOver(*m_shown, rect);

    GdiFlush();
    for (int y = rect.top; y < rect.bottom; ++y) {
        unsigned long* target = m_picture.Row(y) + rect.left;
        if (TrueColorScreen()) {
            // The unused byte of a 32-bit pixel is cleared.
            const TPixel32* source = m_shown->GetMap32(rect.left, y);
            for (int x = 0; x < width; ++x)
                target[x] = source[x] & 0xffffff;
        } else {
            const unsigned short* source = m_shown->GetMap(rect.left, y);
            for (int x = 0; x < width; ++x)
                target[x] = Widen565(source[x]);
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
    // so two more source pixels count on every side, and 2xSaI reads two
    // more again.
    const int scaledWidth = m_pictureRect.right - m_pictureRect.left;
    const int scaledHeight = m_pictureRect.bottom - m_pictureRect.top;
    RECT source = rect;
    if (Enlarges()) {
        Enlarge(rect);
        InflateRect(&source, 4, 4);
    } else if (Filter() != FILTER_NONE) {
        InflateRect(&source, 2, 2);
    }
    RECT out;
    out.left = max(0L, source.left) * scaledWidth / gScreen.width;
    out.top = max(0L, source.top) * scaledHeight / gScreen.height;
    out.right = (source.right * scaledWidth + gScreen.width - 1) / gScreen.width;
    out.bottom = (source.bottom * scaledHeight + gScreen.height - 1) / gScreen.height;
    if (out.right > scaledWidth)
        out.right = scaledWidth;
    if (out.bottom > scaledHeight)
        out.bottom = scaledHeight;

    Scale(out);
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
    Show(window, screen);
}

void TGdiPresenter::Present(const RECT& rect)
{
    RECT dirty;
    RECT screen = {0, 0, gScreen.width, gScreen.height};
    if (!m_back || !IntersectRect(&dirty, &rect, &screen))
        return;
    EnterCriticalSection(&m_lock);
    m_back->Draw(dirty.left, dirty.top, dirty.right - dirty.left,
                 dirty.bottom - dirty.top, m_front, dirty.left, dirty.top, false);
    HDC window = GetDC(hwndApp);
    Show(window, dirty);
    ReleaseDC(hwndApp, window);
    LeaveCriticalSection(&m_lock);
}

void TGdiPresenter::Paint(const RECT&)
{
    if (!m_back)
        return;
    EnterCriticalSection(&m_lock);
    HDC window = GetDC(hwndApp);
    ShowEverything(window);
    ReleaseDC(hwndApp, window);
    LeaveCriticalSection(&m_lock);
}

void TGdiPresenter::RedrawPointer(const RECT& oldRect, const RECT& newRect)
{
    if (!m_back || IsIconic(hwndApp))
        return;
    EnterCriticalSection(&m_lock);
    HDC window = GetDC(hwndApp);
    RECT both;
    UnionRect(&both, &oldRect, &newRect);
    Show(window, both);
    ReleaseDC(hwndApp, window);
    LeaveCriticalSection(&m_lock);
}

void TGdiPresenter::Resize()
{
    if (!m_back || IsIconic(hwndApp))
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

bool TGdiPresenter::SetFullScreen(int fullScreen)
{
    if (gConfig.wc.bFullScreen == fullScreen)
        return true;
    if (!m_resizable) {
        if (!SetDisplayMode(fullScreen != 0))
            return true;
    }
    gConfig.wc.bFullScreen = fullScreen;
    DWORD style;
    DWORD exStyle;
    RECT window;
    GameWindowShape(fullScreen != 0, style, exStyle, window);
    if (fullScreen)
        ShowWindow(hwndApp, SW_SHOWNORMAL);
    SetWindowLongA(hwndApp, GWL_STYLE, style);
    SetWindowLongA(hwndApp, GWL_EXSTYLE, exStyle);
    KBChangeMenu(NULL);
    SetWindowPos(hwndApp, fullScreen && !m_resizable ? HWND_TOPMOST : HWND_NOTOPMOST,
                 window.left, window.top, window.right - window.left,
                 window.bottom - window.top, SWP_FRAMECHANGED | SWP_SHOWWINDOW);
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
    const int scaledWidth = m_pictureRect.right - m_pictureRect.left;
    const int scaledHeight = m_pictureRect.bottom - m_pictureRect.top;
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
void TGdiPresenter::WindowMessage(UINT msg, WPARAM wParam)
{
    switch (msg) {
    case WM_KEYDOWN:
    case WM_SYSKEYDOWN:
        if (m_32BitFilters && (GetKeyState(VK_CONTROL) & 0x8000)) {
            if (wParam == VK_ADD)
                ChangeFilter(1);
            else if (wParam == VK_SUBTRACT)
                ChangeFilter(-1);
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
}

EWindowFilter TGdiPresenter::Filter() const
{
    if (!m_32BitFilters)
        return g_16BitFilters[m_filter];
    const EWindowFilter filter = g_32BitFilters[m_filter];
    if (!Have2xSaI() && filter == FILTER_BSA_2X_SHARPER)
        return FILTER_LINEAR_2X_SHARPER;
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
        m_filter = 3;
        return;
    }
    if (!m_enlarged) {
        m_enlarged = static_cast<unsigned long*>(
            malloc(static_cast<size_t>(gScreen.width) * 2 * gScreen.height * 2 * sizeof(unsigned long)));
        m_enlargedCurrent = false;
        if (!m_enlarged)
            m_filter = 3;
    }
}

// 2xSaI gives each thread at least this many source rows.
static const int ENLARGED_ROWS_PER_THREAD = 3;

void TGdiPresenter::Enlarge(const RECT& changed)
{
    // A changed pixel is read by the blocks of the pixels up to two away.
    RECT blocks = changed;
    InflateRect(&blocks, 2, 2);
    RECT screen = {0, 0, gScreen.width, gScreen.height};
    if (!m_enlargedCurrent)
        blocks = screen;
    IntersectRect(&blocks, &blocks, &screen);
    TScalePass pass;
    pass.kernel = TScalePass::KERNEL_2XSAI;
    pass.sharpening = SHARPEN_NONE;
    pass.source.bits = m_picture.bits;
    pass.source.width = m_picture.width;
    pass.source.height = m_picture.height;
    pass.source.pitch = m_picture.width;
    pass.target.bits = m_enlarged;
    pass.target.width = gScreen.width * 2;
    pass.target.height = gScreen.height * 2;
    pass.target.pitch = gScreen.width * 2;
    m_threads.Run(pass, blocks, ENLARGED_ROWS_PER_THREAD);
    m_enlargedCurrent = true;
}

// Single-pass filters give each thread at least this many rows, the
// passes after 2xSaI at least this many.
static const int ROWS_PER_THREAD = 32;
static const int ROWS_PER_THREAD_AFTER_2XSAI = 4;

void TGdiPresenter::Scale(const RECT& out)
{
    const int scaledWidth = m_pictureRect.right - m_pictureRect.left;
    const int scaledHeight = m_pictureRect.bottom - m_pictureRect.top;
    TScalePass pass;
    pass.kernel = TScalePass::KERNEL_BILINEAR;
    pass.sharpening = SHARPEN_NONE;
    pass.source.bits = m_picture.bits;
    pass.source.width = m_picture.width;
    pass.source.height = m_picture.height;
    pass.source.pitch = m_picture.width;
    pass.target.bits = m_scaled.bits;
    pass.target.width = scaledWidth;
    pass.target.height = scaledHeight;
    pass.target.pitch = m_scaled.width;
    int rows = ROWS_PER_THREAD;
    if (Enlarges()) {
        // The window shows the enlarged picture.
        pass.source.bits = m_enlarged;
        pass.source.width = gScreen.width * 2;
        pass.source.height = gScreen.height * 2;
        pass.source.pitch = gScreen.width * 2;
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
        pass.sharpening = SHARPEN_TERMS_HALF;
        break;
    case FILTER_LINEAR_SHARPER:
        pass.sharpening = SHARPEN_SIXTEENTH_OF_128;
        break;
    case FILTER_LINEAR_2X_SHARPER:
    case FILTER_BSA_2X_SHARPER:
        pass.sharpening = SHARPEN_THIRTYSECOND_OF_128;
        break;
    case FILTER_LINEAR_AND_SHARPEN:
    case FILTER_BSA_AND_SHARPEN: {
        // The sharpening reads one bilinear pixel round each of its own.
        RECT around = out;
        InflateRect(&around, 1, 1);
        RECT whole = {0, 0, scaledWidth, scaledHeight};
        IntersectRect(&around, &around, &whole);
        TPixelPlane scaled = pass.target;
        pass.target.bits = m_unsharpened;
        m_threads.Run(pass, around, rows);
        pass.kernel = TScalePass::KERNEL_FIVE_TAP;
        pass.source = pass.target;
        pass.target = scaled;
        break;
    }
    }
    m_threads.Run(pass, out, rows);
}

// The next or previous filter, named in the chat lines of the adventure
// screen; the window shows the picture again with it.
void TGdiPresenter::ChangeFilter(int step)
{
    m_filter = (m_filter + step + FILTER_SETTINGS_32) % FILTER_SETTINGS_32;
    PrepareFilter();
    m_enlargedCurrent = false;
    if (gpAdvManager)
        chatMan.AddChat("\x17%s}", g_32BitFilterNames[m_filter]);
    InvalidateRect(hwndApp, NULL, FALSE);
}
