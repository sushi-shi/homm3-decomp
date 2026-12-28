// Drawing a picture with a transparent colour.
#include "Editor/T16bppBitmap.h"

//     bitmap      clip             drawn
//     ..##..      +------+         . leaves the destination,
//     .####.      |..##..|         # is copied inside the clip
//     ..##..      |.####.|         rectangle only
//                 +------+
void drawTransparentBitmap(T16bppBitmap* pDest, const TPixelExtent& clip, const T16bppBitmap& bitmap, i32 x, i32 y)
{
    const TPixelExtent place(TPixelExtent::TPosition(x, y),
                             TPixelExtent::TSize(bitmap.getWidth(), bitmap.getHeight()));
    const TPixelExtent drawn = clip & place;
    for (i32 destY = drawn.top(); destY < drawn.bottom(); destY++) {
        const u16* pSrc = bitmap.getLine(destY - y);
        u16* pDestLine = pDest->getLine(destY);
        for (i32 destX = drawn.left(); destX < drawn.right(); destX++) {
            if (!isTransparentPixel(bitmap, destX - x, destY - y))
                pDestLine[destX] = pSrc[destX - x];
        }
    }
}

bool isTransparentPixel(const T16bppBitmap& bitmap, i32 x, i32 y)
{
    return bitmap.getLine(y)[x] == bitmap.getLine(0)[0];
}
