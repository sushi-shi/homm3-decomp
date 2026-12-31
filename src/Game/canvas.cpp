#include "platform.h"

#include <string>

#include "canvas.h"

#include "bitmap816.h"
#include "includes.h"
#include "resourcemanager.h"
#include "screengeometry.h"
#include "singleselectionwindow.h"
#include "window.h"
#include "winmgr.h"

TScreenView::TScreenView()
    : Bitmap16Bit(0, 0)
{
    Place(gScreen.originX, gScreen.originY, LAYOUT_WIDTH, LAYOUT_HEIGHT);
}

TScreenView::TScreenView(const heroWindow& window)
    : Bitmap16Bit(0, 0)
{
    Place(window.x, window.y, window.width, window.height);
}

TScreenView::TScreenView(i32 x, i32 y, i32 width, i32 height)
    : Bitmap16Bit(0, 0)
{
    Place(x, y, width, height);
}

// A view never reaches outside the screen bitmap: one that starts off
// the screen is empty, one that runs past its right or bottom edge is
// cut there.
void TScreenView::Place(i32 x, i32 y, i32 width, i32 height)
{
    m_screenX = x;
    m_screenY = y;
    Bitmap16Bit* screen = gpWindowManager->screenBitmap;
    if (x < 0 || y < 0 || x >= screen->GetWidth() || y >= screen->GetHeight()) {
        x = 0;
        y = 0;
        width = 0;
        height = 0;
    }
    if (width > screen->GetWidth() - x)
        width = screen->GetWidth() - x;
    if (height > screen->GetHeight() - y)
        height = screen->GetHeight() - y;
    if (width < 0)
        width = 0;
    if (height < 0)
        height = 0;
    reference(width, height, screen->GetPitch(), screen->GetMap(x, y));
}

void TScreenView::Update(i32 x, i32 y, i32 width, i32 height) const
{
    gpWindowManager->UpdateScreen(m_screenX + x, m_screenY + y, width, height);
}

void UpdateMenuColumn()
{
    const i32 columnX = 480;
    UpdateCanvas(columnX, 0, LAYOUT_WIDTH - columnX, LAYOUT_HEIGHT);
}

void UpdateCanvas(i32 x, i32 y, i32 width, i32 height)
{
    gpWindowManager->UpdateScreen(gScreen.originX + x, gScreen.originY + y,
                                  width, height);
}

TBattleView::TBattleView()
    : TScreenView(gScreen.battleX, gScreen.battleY, LAYOUT_WIDTH,
                  gScreen.battleHeight)
{
}

SLimitData OnBattleScreen(const SLimitData& limits)
{
    return SLimitData(limits.iMinX + gScreen.battleX,
                      limits.iMinY + gScreen.battleY,
                      limits.iMaxX + gScreen.battleX,
                      limits.iMaxY + gScreen.battleY);
}

SLimitData OnBattleScreen(i32 x, i32 y, i32 width, i32 height)
{
    return SLimitData(gScreen.battleX + x, gScreen.battleY + y,
                      gScreen.battleX + x + width - 1,
                      gScreen.battleY + y + height - 1);
}

void UpdateBattle(i32 x, i32 y, i32 width, i32 height)
{
    gpWindowManager->UpdateScreen(gScreen.battleX + x, gScreen.battleY + y,
                                  width, height);
}

void UpdateBattle(const SLimitData& limits)
{
    gpWindowManager->UpdateScreen(OnBattleScreen(limits));
}

Bitmap816* GetInterfaceArt(const char* name)
{
    return ResourceManager::LoadOverrideBitmap816(name);
}

bool HasInterfaceArt(const char* name)
{
    if (ResourceManager::FindOverrideFile(name))
        return true;
    std::string bmpName = name;
    const std::string::size_type dot = bmpName.rfind('.');
    if (dot != std::string::npos)
        bmpName.replace(dot, bmpName.size() - dot, ".bmp");
    return ResourceManager::FindOverrideFile(bmpName.c_str()) != NULL;
}

bool HasFramedScreenArt(const char* background, const char* resourceBar)
{
    return gScreen.highResolutionLayout && gScreen.HasRoomForFrames()
        && HasInterfaceArt(background) && HasInterfaceArt("HD_TStat.pcx")
        && (!resourceBar || HasInterfaceArt(resourceBar));
}

// The frame is drawn from eight 4 x 4 pieces: four corners, and four
// edge pieces repeated along the sides.
//
//     lu u u u u ru
//     l          r
//     l          r
//     ld d d d d rd
namespace {

enum EFramePiece {
    FRAME_LEFT_UP,
    FRAME_UP,
    FRAME_RIGHT_UP,
    FRAME_LEFT,
    FRAME_RIGHT,
    FRAME_LEFT_DOWN,
    FRAME_DOWN,
    FRAME_RIGHT_DOWN,
    FRAME_PIECE_COUNT
};

struct TFramePiece {
    const Bitmap816* bitmap;
    i32 x;
    i32 y;
};

// The pieces of the high-resolution interface, one picture each.
const char* const kFramePieceNames[FRAME_PIECE_COUNT] = {
    "hd_fr_lu.bmp", "hd_fr_u.bmp", "hd_fr_ru.bmp", "hd_fr_l.bmp",
    "hd_fr_r.bmp", "hd_fr_ld.bmp", "hd_fr_d.bmp", "hd_fr_rd.bmp"
};

// Without them, the gold edge of the scenario information panel: its
// corners and a piece of each side.
const char kFallbackFramePicture[] = "GSelPop1.pcx";
enum {
    FALLBACK_ALONG_SIDE = 100,
    FALLBACK_RIGHT = TSingleSelectionWindow::INFO_PANEL_WIDTH - TScreenGeometry::SCREEN_FRAME_WIDTH,
    FALLBACK_BOTTOM = TSingleSelectionWindow::PICTURE_HEIGHT - TScreenGeometry::SCREEN_FRAME_WIDTH
};
const POINT kFallbackFramePieces[FRAME_PIECE_COUNT] = {
    { 0, 0 }, { FALLBACK_ALONG_SIDE, 0 }, { FALLBACK_RIGHT, 0 },
    { 0, FALLBACK_ALONG_SIDE }, { FALLBACK_RIGHT, FALLBACK_ALONG_SIDE },
    { 0, FALLBACK_BOTTOM }, { FALLBACK_ALONG_SIDE, FALLBACK_BOTTOM },
    { FALLBACK_RIGHT, FALLBACK_BOTTOM }
};

// The frame's pictures, held while a frame is drawn.
class TFrameArt {
public:
    TFrameArt();
    ~TFrameArt();

    // One piece at a point of the screen.
    void Draw(EFramePiece piece, i32 x, i32 y) const;
    // A piece repeated along a band of the screen, the last copy cut.
    void Tile(EFramePiece piece, i32 x, i32 y, i32 width, i32 height) const;

private:
    Bitmap816* m_art[FRAME_PIECE_COUNT];
    Bitmap816* m_fallback;
    TFramePiece m_piece[FRAME_PIECE_COUNT];
};

TFrameArt::TFrameArt()
    : m_fallback(NULL)
{
    bool complete = true;
    i32 i;
    for (i = 0; i < FRAME_PIECE_COUNT; ++i) {
        m_art[i] = GetInterfaceArt(kFramePieceNames[i]);
        complete = complete && m_art[i];
    }
    if (!complete)
        m_fallback = ResourceManager::GetBitmap816(kFallbackFramePicture);
    for (i = 0; i < FRAME_PIECE_COUNT; ++i) {
        if (complete) {
            m_piece[i].bitmap = m_art[i];
            m_piece[i].x = 0;
            m_piece[i].y = 0;
        } else {
            m_piece[i].bitmap = m_fallback;
            m_piece[i].x = kFallbackFramePieces[i].x;
            m_piece[i].y = kFallbackFramePieces[i].y;
        }
    }
}

TFrameArt::~TFrameArt()
{
    for (i32 i = 0; i < FRAME_PIECE_COUNT; ++i)
        delete m_art[i];
    ResourceManager::Dispose(m_fallback);
}

void TFrameArt::Draw(EFramePiece piece, i32 x, i32 y) const
{
    Tile(piece, x, y, TScreenGeometry::SCREEN_FRAME_WIDTH, TScreenGeometry::SCREEN_FRAME_WIDTH);
}

void TFrameArt::Tile(EFramePiece piece, i32 x, i32 y, i32 width,
                     i32 height) const
{
    const TFramePiece& p = m_piece[piece];
    if (!p.bitmap)
        return;
    const i32 size = TScreenGeometry::SCREEN_FRAME_WIDTH;
    for (i32 dy = 0; dy < height; dy += size) {
        for (i32 dx = 0; dx < width; dx += size) {
            p.bitmap->Draw(p.x, p.y, min(size, width - dx),
                           min(size, height - dy),
                           gpWindowManager->screenBitmap, x + dx, y + dy,
                           false);
        }
    }
}

// The frame just outside (x, y, width, height); parts off the screen are
// cut.
void DrawFrame(const TFrameArt& art, i32 x, i32 y, i32 width, i32 height)
{
    const i32 f = TScreenGeometry::SCREEN_FRAME_WIDTH;
    art.Draw(FRAME_LEFT_UP, x - f, y - f);
    art.Tile(FRAME_UP, x, y - f, width, f);
    art.Draw(FRAME_RIGHT_UP, x + width, y - f);
    art.Tile(FRAME_LEFT, x - f, y, f, height);
    art.Tile(FRAME_RIGHT, x + width, y, f, height);
    art.Draw(FRAME_LEFT_DOWN, x - f, y + height);
    art.Tile(FRAME_DOWN, x, y + height, width, f);
    art.Draw(FRAME_RIGHT_DOWN, x + width, y + height);
}

// Repeat the texture over a band of the screen. The copies line up with
// the screen's top-left corner whatever band is filled.
void TileTexture(const Bitmap816* texture, i32 x, i32 y, i32 width,
                 i32 height)
{
    if (width <= 0 || height <= 0)
        return;
    TScreenView band(x, y, width, height);
    const i32 tileWidth = texture->GetWidth();
    const i32 tileHeight = texture->GetHeight();
    for (i32 ty = y - y % tileHeight; ty < y + height; ty += tileHeight) {
        for (i32 tx = x - x % tileWidth; tx < x + width; tx += tileWidth) {
            texture->Draw(0, 0, tileWidth, tileHeight, &band, tx - x, ty - y,
                          false);
        }
    }
}

} // namespace

void DrawFrameAround(i32 x, i32 y, i32 width, i32 height)
{
    TFrameArt art;
    DrawFrame(art, x, y, width, height);
}

// The backdrop round the 800 x 600 canvas:
//
//     +=============================================+  frame along the
//     ||  texture                                  ||  screen's edges
//     ||        +=========================+        ||  (808 x 608 and
//     ||        ||                       ||        ||  larger)
//     ||        ||  canvas, not touched  ||        ||
//     ||        ||                       ||        ||
//     ||        +=========================+        ||  frame round the
//     ||                                           ||  canvas
//     +=============================================+
void DrawScreenBackdrop()
{
    if (!gScreen.HasRoomForBackdrop())
        return;
    const i32 left = gScreen.originX;
    const i32 top = gScreen.originY;
    const i32 right = left + LAYOUT_WIDTH;
    const i32 bottom = top + LAYOUT_HEIGHT;
    const i32 f = TScreenGeometry::SCREEN_FRAME_WIDTH;

    // The interface's own texture on screens with room for frames, else
    // the game's dialog texture.
    Bitmap816* ownTexture = gScreen.HasRoomForFrames()
        ? GetInterfaceArt("hd_fr_f.bmp") : NULL;
    Bitmap816* gameTexture = ownTexture
        ? NULL : ResourceManager::GetBitmap816("DiBoxBck.pcx");
    const Bitmap816* texture = ownTexture ? ownTexture : gameTexture;
    if (texture) {
        TileTexture(texture, 0, 0, gScreen.width, top);
        TileTexture(texture, 0, bottom, gScreen.width, gScreen.height - bottom);
        TileTexture(texture, 0, top, left, LAYOUT_HEIGHT);
        TileTexture(texture, right, top, gScreen.width - right, LAYOUT_HEIGHT);
    }
    delete ownTexture;
    ResourceManager::Dispose(gameTexture);

    TFrameArt art;
    if (gScreen.HasRoomForFrames())
        DrawFrame(art, f, f, gScreen.width - 2 * f, gScreen.height - 2 * f);
    DrawFrame(art, left, top, LAYOUT_WIDTH, LAYOUT_HEIGHT);
}

TPressedArea::TPressedArea()
    : m_saved(NULL), m_x(0), m_y(0)
{
}

TPressedArea::~TPressedArea()
{
    delete m_saved;
}

// The pressed picture: the area shifted by one pixel, a black line
// along its top and left edges and the pixels just inside every edge
// darkened.
//
//     ##########
//     #+++++++++
//     #+       +
//     #+++++++++
void TPressedArea::Press(i32 x, i32 y, i32 width, i32 height)
{
    Release();
    if (width < 2 || height < 2)
        return;
    Bitmap16Bit* screen = gpWindowManager->screenBitmap;
    m_saved = new Bitmap16Bit(width, height);
    m_saved->Grab(screen, x, y);
    m_x = x;
    m_y = y;

    Bitmap16Bit pressed(width, height);
    pressed.FillRect(0, 0, width, height, kBlackPixel);
    m_saved->Draw(0, 0, width - 1, height - 1, &pressed, 1, 1, false);
    pressed.Darken(0, 1, width, 1);
    pressed.Darken(1, 0, 1, height);
    pressed.Darken(0, height - 1, width, 1);
    pressed.Darken(width - 1, 0, 1, height);
    pressed.Draw(0, 0, width, height, screen, x, y, false);
    gpWindowManager->UpdateScreen(x, y, width, height);
}

void TPressedArea::Release()
{
    if (!m_saved)
        return;
    m_saved->Draw(0, 0, m_saved->GetWidth(), m_saved->GetHeight(),
                  gpWindowManager->screenBitmap, m_x, m_y, false);
    gpWindowManager->UpdateScreen(m_x, m_y, m_saved->GetWidth(),
                                  m_saved->GetHeight());
    delete m_saved;
    m_saved = NULL;
}
