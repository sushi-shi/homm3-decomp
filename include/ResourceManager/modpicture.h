#ifndef HOMM3_MODPICTURE_H
#define HOMM3_MODPICTURE_H

#include <vector>

#include "fixed_ints.h"
#include "truecolor.h"

class Bitmap16Bit;

// The 32 colours of a player in both formats of the screen.
struct TPlayerColors {
    const u16* pixels;
    const TPixel32* pixels32;
};

// A picture from the .zip files of the mods. ERA shows it in place of a .pcx or
// of one frame of a .def, in true colour and with soft edges.
struct ModPicture {
    i32 width;
    i32 height;
    // The main menu blends its PNGs itself, with a different scale from ERA.
    enum TBlend { Solid, EraAlpha, MenuAlpha } blend;
    std::vector<u8> pixels;     // red, green, blue, opacity
    const u16* colors;          // of the player who has it, NULL for nobody yet
    std::vector<u32> colored;   // 32 * pixel + number of the colour

    ModPicture() : blend(Solid), colors(NULL) {}

    // The colours of the pictures that carry a flag or an outline: pure yellow
    // takes the colour of the flag, four kinds of pink are shadows.
    enum { NoFlags = -1, NoOutline = -2 };

    // The part of w by h pixels at the upper left. Zero is all of it.
    void Draw(Bitmap16Bit* target, i32 x, i32 y, i32 w = 0, i32 h = 0) const;
    // The same arguments as for a frame of a .def.
    void Draw(i32 sx, i32 sy, i32 sw, i32 sh, TScreenPixels dst, i32 dx, i32 dy, i32 dw, i32 dh, i32 dpitch,
              bool hflip, i32 flag = NoFlags) const;
};

namespace ResourceManager {
// Whose pictures a .zip has. Those of Advanced Classes are kept apart. 10SSkills has the
// window of a hero under the names of the game, and the port calls them tenscr3.pcx and
// tenscr4.pcx, so that both windows can be drawn. WoG has pictures for the menus under
// names of its own, and the port shows them in place of the game's. "Random wallpaper" has
// pictures under these names too, so all of its names begin with "rw_" here.
enum TPictureOwner { PicturesOfMods, PicturesOfClasses, PicturesOfTenSkills, PicturesOfMenus, PicturesOfWallpapers };
// Lists the pictures of one .zip. A name that is listed already stays.
bool OpenModPictures(const char* path, TPictureOwner owner);
void CloseModPictures();
// Shows the pictures of Advanced Classes before all others, or not at all.
void ShowClassPictures(bool on);
// NULL if no mod has one. They stay in memory until the game ends. The sprites
// and bitmaps of the game ask here each time they are drawn.
const ModPicture* GetModPicture(const char* pcx);
const ModPicture* GetModPicture(const char* def, i32 group, i32 frame);
// Whether a mod has a picture for that name. Does not unpack it.
bool HasModPicture(const char* pcx);
// The picture of the game with that name has got the 32 colours of a player. The pictures
// that the mods have for it get them too, where they have "blues", those of the second player.
void ColorModPicture(const char* name, const u8* blues, const TPlayerColors& colors);
// Shows a picture in place of a frame of a .def, or the frame again with NULL.
void RedirectFrame(const char* def, i32 frame, const char* pcx);
// A .jpg or .bmp file the mods keep outside of their archives, made smaller to
// fit into w by h pixels. NULL without it.
const ModPicture* GetFilePicture(const char* name, i32 w, i32 h);
void CloseFilePictures();
}

#endif
