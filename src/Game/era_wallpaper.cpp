#include "platform.h"
#include "includes.h"
#include "bitmap16.h"
#include "canvas.h"
#include "era.h"
#include "era_frame.h"
#include "era_wallpaper.h"
#include "era_window.h"
#include "expansion.h"
#include "font.h"
#include "kb.h"
#include "modpicture.h"
#include "resourcemanager.h"
#include "textwdgt.h"
#include "widget.h"
#include "window.h"
#include "winmgr.h"
#include "text_compare.h"
#include "Platform/Clock.h"

#include <stdio.h>
#include <string.h>
#include <string>

// randomskin.era of the mod "Random wallpaper" (its lists Data\RandomSkin\*.txt), the logos of
// Interface_MainMenuAPI.era and the texts of Assembly_MainPlugin.era.
//
//   (0,0)                                               800 x 600
//     +-----------------------------------------------------+
//     |  +--------------+                      [ New Game ] |   logo 364 x 165 from (23,23),
//     |  |     logo     |                      [ ...      ] |   below the list of buttons
//     |  +--------------+                                   |
//     |                                                     |
//     |  | port 160 |       | "Based on" 80 | 70 |          |   texts at the lower edge
//     +-----------------------------------------------------+
namespace Era {
namespace {
const char Logo[] = "rw_hmm3logo.pcx";
const char Module[] = "random_wallpaper";
enum { LogoX = 23, LogoY = 23, LogoWidth = 364, LogoHeight = 165, VersionId = 4700, LogoId = 4701 };
enum { GreenColor = 34 };   // in game.pal

// The names behind "rw_" are those of the mod, see ResourceManager::TPictureOwner.
struct Series {
    const char* form;
    int first, count;
};
struct Wallpaper {
    const char* game;
    const char* wog;        // WoG's own picture, or NULL
    const char* first;      // the mod's first picture. The others follow with the same chance
    Series others[2];
    char chosen[16];
};
// RandomSkin.era 0x412AC8 redirects the groups in Random skin.txt order.
Wallpaper g_wallpapers[] = {
    { "gamselb0.pcx", NULL, "rw_zpic1000.pcx", { { "rw_lobby_%d.pcx", 1, 24 } } },
    { "gamselb1.pcx", NULL, "rw_zpic1001.pcx", { { "rw_lobby_%d.pcx", 1, 24 }, { "rw_l_m_%d.pcx", 1, 3 } } },
    { "loadbar.pcx", NULL, "rw_zpic106.pcx", { { "rw_map_d_%d.pcx", 1, 40 } } },
    { "GamSelBk.pcx", "zpic1005.pcx", "rw_zpic1005.pcx", { { "rw_mm_bg_%d.pcx", 1, 16 } } },
    { "mumap.pcx", NULL, "rw_mumap.pcx", { { "rw_mumap%d.pcx", 2, 3 } } }
};
enum { WallpaperCount = sizeof(g_wallpapers) / sizeof(g_wallpapers[0]) };

// The plugin seeds once at 0x4132FC (0x402E4C), then keeps the state
// through OnAfterWoG, OnBeforeErmInstructions and OnAfterLoadGame.
unsigned wallpaperSeed()
{
    return platform::milliseconds();
}

// The menu that shows ERA's pictures now, and its background if it is not the wallpaper.
heroWindow* g_menu;
const Bitmap16Bit* g_background;

bool wallpapersOn() { return ResourceManager::ModsOpen() && chosenModule(Module) >= 0; }

class LogoPicture : public widget {
public:
    LogoPicture() : widget(LogoX, LogoY, LogoWidth, LogoHeight, LogoId, widget::BORDER) {}
    virtual int Main(message& msg) { return widget::Main(msg); }
    virtual void zBufferDraw(unsigned short*, int) const {}
    virtual void Draw() const
    {
        restoreMenu(*this, Logo);
        if (const ModPicture* logo = ResourceManager::GetModPicture(Logo))
            logo->Draw(gpWindowManager->screenBitmap, parentWindow->x + x, parentWindow->y + y);
    }
};

// Neither the logo nor a text answers the mouse.
void add(heroWindow* window, widget* item)
{
    window->Widgets.push_back(item);
    window->AddWidget(item, APPEND_PRIORITY);
    item->send_message(widget::WIDGET_CLEAR_STATUS, widget::WIDGET_ACTIVE);
}

// The original writes "ERA Engine v3.9.31" on the left, and on the right "Assembly" with the
// version that is installed and the newest one, which it asks from a server. The port has a
// version of its own, names the one it follows, and asks nobody.
void addVersions(heroWindow* window)
{
    static const struct {
        int x, w;
        const char* text;
        int color;
    } parts[] = {
        { 0, 160, "ERA port v0.1.0", font::HEADING },   // the version in era/launcher/Cargo.toml
        { 582, 80, "Based on", font::HEADING },
        { 661, 70, "ERA 2.306", font::CUSTOM_COLOR | GreenColor }
    };
    font* letters = ResourceManager::GetFont("smalfont.fnt");
    const int h = letters->fs.height + 6;
    ResourceManager::Dispose(letters);
    for (unsigned i = 0; i < sizeof(parts) / sizeof(parts[0]); ++i)
        add(window, new textWidget(parts[i].x, LAYOUT_HEIGHT - h, parts[i].w, h, parts[i].text, "medfont.fnt",
                                   static_cast<font::TColor>(parts[i].color), VersionId,
                                   font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED));
}
}

void chooseWallpapers()
{
    static unsigned state = wallpaperSeed();
    for (int i = 0; i < WallpaperCount; ++i) {
        Wallpaper& paper = g_wallpapers[i];
        int place = wallpaperIndex(state, 1 + paper.others[0].count + paper.others[1].count);
        strcpy(paper.chosen, paper.first);
        for (int k = 0; k < 2 && place; ++k) {
            const Series& series = paper.others[k];
            if (place <= series.count) {
                sprintf(paper.chosen, series.form, series.first + place - 1);
                break;
            }
            place -= series.count;
        }
    }
}

const char* menuPicture(const char* name)
{
    if (!ResourceManager::ModsOpen())
        return name;
    for (int i = 0; i < WallpaperCount; ++i) {
        Wallpaper& paper = g_wallpapers[i];
        if (compareIgnoringCase(name, paper.game))
            continue;
        if (chosenModule(Module) >= 0) {
            if (!*paper.chosen)
                chooseWallpapers();
            if (havePicture("of the menus", paper.chosen, false))
                return paper.chosen;
        }
        return paper.wog && havePicture("of the menus", paper.wog, false) ? paper.wog : name;
    }
    return name;
}

void addMenuPictures(heroWindow* window, MenuPlace place)
{
    if (!ResourceManager::ModsOpen())
        return;
    g_menu = window;
    g_background = NULL;
    if (widget* logo = scenarioLogo())
        add(window, logo);
    if (place == MainMenuPlace)
        addVersions(window);
}

void showMenuPictures(heroWindow* window, const Bitmap16Bit* background)
{
    if (!ResourceManager::ModsOpen())
        return;
    g_menu = window;
    g_background = background;
}

void dropMenuPictures(heroWindow* window)
{
    if (g_menu == window)
        g_menu = NULL;
}

widget* scenarioLogo()
{
    return wallpapersOn() && havePicture("of the menus", Logo, false) ? new LogoPicture : NULL;
}

// Interface_MainMenuAPI.era 0x10008870 clears WIDGET_DRAWN on opening
// any one of the three left panels and restores it when that panel closes.
// The random map panel leaves transparent gaps along its left edge.
void showScenarioLogo(heroWindow* window, bool visible)
{
    if (widget* logo = window->GetWidget(LogoId))
        logo->set_visible(visible);
}

void restoreMenu(const widget& part, const char* picture, int frame)
{
    if (!g_menu || part.parentWindow != g_menu)
        return;
    const ModPicture* shown = frame < 0 ? ResourceManager::GetModPicture(picture)
                                        : ResourceManager::GetModPicture(picture, 0, frame);
    if (!shown || shown->blend == ModPicture::Solid)
        return;
    // Interface_MainMenuAPI.era 0x1000D6DF uses the requested sprite
    // rectangle. The Multiplayer DEF is 120 pixels high, even though
    // the replacement PNG is 113. Its last rows cover the campaign button.
    const int width = frame < 0 ? shown->width : part.GetRealWidth();
    const int height = frame < 0 ? shown->height : part.GetRealHeight();
    // The windows of the menus are the 800 by 600 canvas.
    if (g_background) {
        TScreenView canvas;
        g_background->Draw(part.x, part.y, width, height, &canvas, part.x, part.y, false);
    } else
        drawMenuBack(part.x, part.y, width, height);
}
}
