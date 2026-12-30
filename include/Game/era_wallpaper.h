#ifndef HOMM3_ERA_WALLPAPER_H
#define HOMM3_ERA_WALLPAPER_H
#include "era.h"
#include "era_choices.h"
#include "era_menu_list.h"
class Bitmap16Bit;
class widget;

// The pictures of the menus with ERA: WoG's own and the mod "Random wallpaper", which takes
// other ones by chance. Without ERA all this changes nothing.
namespace Era {
// The picture that a menu shows in place of a picture of the game.
const char* menuPicture(const char* name);
// RandomSkin keeps a Delphi random sequence separate from the scripts.
int wallpaperIndex(unsigned& state, int count);
// Takes others by chance: when the game starts, when a map begins and when one is loaded.
void chooseWallpapers();

// The logo and the texts with the versions. To be called when the window has its own items,
// and before it loses them.
void addMenuPictures(heroWindow* window, MenuPlace place);
// For a menu with a background of its own.
void showMenuPictures(heroWindow* window, const Bitmap16Bit* background);
void dropMenuPictures(heroWindow* window);
// The logo in the window with the scenarios, NULL without the mod.
widget* scenarioLogo();
void showScenarioLogo(heroWindow* window, bool visible);

// ERA's buttons and titles have soft edges. Before one is drawn again, the background of the
// menu comes back below it. A picture without a frame is not from a .def.
void restoreMenu(const widget& part, const char* picture, int frame = CatalogFrameNone);
}
#endif
