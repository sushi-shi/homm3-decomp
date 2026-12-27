// What needs no installed game: the obstacle mask, pictures with a
// transparent colour, blank texts and the replacement of a file.
#include "map_test.h"

#include "Platform/Folder.h"
#include "Editor/FormattedStdString.h"
#include "Editor/GameMapMask.h"
#include "Editor/MapFile.h"
#include "Editor/StringUtil.h"
#include "Editor/T16bppBitmap.h"

namespace {

using map_test::check;

TTileExtent rect(u32 left, u32 top, u32 width, u32 height)
{
    return TTileExtent(TTilePoint(left, top), TTilePoint(width, height));
}

// The mask's corner as text: # obstacle area, . clear margin, _ nothing.
std::string corner(const TGameMapMask& mask, u32 size)
{
    std::string text;
    for (u32 y = 0; y < size; ++y) {
        for (u32 x = 0; x < size; ++x)
            text += "_.#"[mask.getTileState(x, y, false)];
        text += '\n';
    }
    return text;
}

void obstacleMask()
{
    TGameMapMask mask(36, 36, true);
    mask.paintBorderedObstacleArea(rect(1, 0, 3, 2), false);
    check(corner(mask, 6) == ".###._\n"
                             ".###._\n"
                             "....._\n"
                             "______\n"
                             "______\n"
                             "______\n",
          "a bordered area at the edge");
    mask.paintObstacleArea(rect(4, 1, 2, 5), false);
    mask.eraseBorderedObstacleArea(rect(3, 1, 2, 2), false);
    check(corner(mask, 6) == ".#..._\n"
                             ".#.__.\n"
                             "...__.\n"
                             "____..\n"
                             "____##\n"
                             "____##\n",
          "a bordered hole");
    check(mask.hasTiles(false) && !mask.hasTiles(true), "only the surface is painted");
    const TGameMapMask copy(mask);
    mask.eraseObstacleArea(rect(0, 0, 36, 36), false);
    check(!mask.hasTiles(false) && copy.hasTiles(false), "a copy keeps its tiles");
}

void pictures()
{
    // A frame of the transparent colour around one pixel.
    T16bppBitmap mark(3, 3);
    mark.fillRect(0, 0, 3, 3, 1);
    mark.fillRect(1, 1, 1, 1, 2);
    T16bppBitmap picture(8, 8);
    picture.fillRect(0, 0, 8, 8, 9);
    const TPixelExtent all(TPixelExtent::TPosition(0, 0), TPixelExtent::TSize(8, 8));
    drawTransparentBitmap(&picture, all, mark, -1, 6);
    drawTransparentBitmap(&picture, all, mark, 20, 20);
    check(picture.getLine(7)[0] == 2 && picture.getLine(6)[0] == 9 && picture.getLine(7)[1] == 9,
          "a picture across the corner");
    const T16bppBitmap copy(picture);
    picture.fillRect(0, 0, 8, 8, 0);
    check(copy.getLine(7)[0] == 2, "a copy has pixels of its own");
}

void strings()
{
    check(_isspace("") && _isspace(" \t\r\n") && !_isspace(" a "), "blank texts");
    // An e with a circumflex in code page 1252.
    check(!_isspace("\xea"), "a letter above 127 is not blank");
    const std::string text(10000, 'x');
    check(TFormattedStdString("<%s %d>", text.c_str(), 7) == "<" + text + " 7>", "a long formatted text");
}

void files()
{
    writeFile("saved\\file.txt", "first");
    writeFile("SAVED\\File.txt", std::string("second\0", 7));
    check(readFile("saved\\file.txt") == std::string("second\0", 7), "the new file has the old one's place");
    check(!platform::fileExists("saved\\file.txt.new"), "nothing is left beside it");
    try {
        readFile("saved\\missing.txt");
        map_test::fail("a missing file is read");
    } catch (const TFileFailure& failure) {
        check(std::string(failure.what()).compare(0, 19, "saved\\missing.txt: ") == 0, "the failure names the file");
    }
}

}

void map_test::basics()
{
    obstacleMask();
    pictures();
    strings();
    files();
}
