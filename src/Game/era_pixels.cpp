#include "platform.h"
#include "includes.h"
#include "bitmap816.h"
#include "csprite.h"
#include "resourceptr.h"
#include "era_pixels.h"

namespace Era {

// These are 8-bit bitmaps from WoG's era_InterfaceAssets.pac. The file names
// end in .bmp even though they have the game's PCX layout.
void drawPanelEdge(Bitmap16Bit& image)
{
    if (image.GetWidth() < 8 || image.GetHeight() < 8)
        return;
    enum { Corners = 4, LeftEdge = Corners, RightEdge, TopEdge, BottomEdge, Pieces };
    static const char* names[] = {
        "hd_fr_lu.bmp", "hd_fr_ru.bmp", "hd_fr_ld.bmp", "hd_fr_rd.bmp",
        "hd_fr_l.bmp", "hd_fr_r.bmp", "hd_fr_u.bmp", "hd_fr_d.bmp"
    };
    TResourcePtr<Bitmap816> parts[Pieces];
    int i;
    for (i = 0; i < Pieces; ++i) {
        if (!ResourceManager::PointToBitmapResource(names[i]))
            return;
        parts[i] = ResourceManager::GetBitmap816(names[i]);
        if (!parts[i].get() || parts[i]->GetWidth() < 4 || parts[i]->GetHeight() < 4)
            return;
    }
    // MainMenuAPI 0x100043E0, language export 0x1000AB30 and BattleQueue
    // 0x10003F93 tile from the lower right. Corners cover the ends even
    // when an edge is not a multiple of four pixels.
    const int right = image.GetWidth() - 4, bottom = image.GetHeight() - 4;
    for (i = bottom; i >= 0; i -= 4) {
        parts[LeftEdge]->Draw(0, 0, 4, 4, &image, 0, i, false);
        parts[RightEdge]->Draw(0, 0, 4, 4, &image, right, i, false);
    }
    for (i = right; i >= 0; i -= 4) {
        parts[TopEdge]->Draw(0, 0, 4, 4, &image, i, 0, false);
        parts[BottomEdge]->Draw(0, 0, 4, 4, &image, i, bottom, false);
    }
    for (i = 0; i < Corners; ++i)
        parts[i]->Draw(0, 0, 4, 4, &image, (i & 1) ? right : 0, (i & 2) ? bottom : 0, false);
}

static double cube(double x)
{
    return x > 0 ? x * x * x : 0;
}

// The cubic B-spline.
static double weight(double distance)
{
    if (distance > 2)
        return 0;
    return (cube(distance + 2) - 4 * cube(distance + 1) + 6 * cube(distance) - 4 * cube(distance - 1)) / 6;
}

// DrawPcx16ResizedBicubic (0x10001BA0) of "Interface_EnhancedCreatureInformation.era". Each summand
// loses its fraction, so the small pictures are a little darker.
static unsigned short blend(const Bitmap16Bit& from, double x, double y)
{
    const int left = static_cast<int>(x);
    const int top = static_cast<int>(y);
    Rgb sum = { 0, 0, 0 };
    for (int row = -1; row <= 2; ++row) {
        const double share = weight(y - top - row);
        const int fromY = max(0, min(top + row, from.GetHeight() - 1));
        for (int column = -1; column <= 2; ++column) {
            const double part = weight(column - (x - left)) * share;
            const Rgb color = splitColor(*from.GetMap(max(0, min(left + column, from.GetWidth() - 1)), fromY));
            sum.red += static_cast<int>(color.red * part);
            sum.green += static_cast<int>(color.green * part);
            sum.blue += static_cast<int>(color.blue * part);
        }
    }
    return joinColor(sum);
}

Bitmap16Bit* smallFrame(CSprite& sprite, int frame, int width, int height, int border)
{
    Bitmap16Bit full(sprite.GetWidth(), sprite.GetHeight());
    full.FillRect(0, 0, full.GetWidth(), full.GetHeight(), 0);
    // Resolve replacements and player colors just as the full-sized button does.
    sprite.DrawInterface(frame, 0, 0, full.GetWidth(), full.GetHeight(), &full, 0, 0, false);
    Bitmap16Bit* picture = new Bitmap16Bit(width, height);
    picture->FillRect(0, 0, width, height, 0);
    const int innerWidth = width - 2 * border;
    const int innerHeight = height - 2 * border;
    const double stepX = static_cast<double>(full.GetWidth()) / innerWidth;
    const double stepY = static_cast<double>(full.GetHeight()) / innerHeight;
    for (int y = 0; y < innerHeight; ++y)
        for (int x = 0; x < innerWidth; ++x)
            *picture->GetMap(x + border, y + border) = blend(full, x * stepX - 0.5, y * stepY - 0.5);
    return picture;
}

}
