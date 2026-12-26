// The checker of partial redraws, in builds that set HOMM3_REDRAW_CHECKS
// (redrawcheck.h).
#include "redrawcheck.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <typeinfo>
#include <vector>

#include "advmgr.h"
#include "adventuremapwindow.h"
#include "army.h"
#include "bitmap16.h"
#include "cmbtmgr.h"
#include "drawprobe.h"
#include "exec.h"
#include "game.h"
#include "global.h"
#include "kb.h"
#include "kbwin.h"
#include "mousemgr.h"
#include "remote.h"
#include "screen.h"
#include "smackmgr.h"
#include "townmgr.h"
#include "viewwrld.h"
#include "window.h"
#include "winmgr.h"

#include "../Platform/Hosted/Host.h"
#include "../Platform/Hosted/System.h"
#include "../Platform/Hosted/Window.h"

extern i32 gbInPollSound;

namespace {

// Pictures are written for this many faults of a run.
const i32 kPictures = 8;  // of each kind of check

const std::string& folder()
{
    static const std::string path = [] {
        const char* value = std::getenv("HOMM3_REDRAW_CHECK");
        return std::string(value ? value : "");
    }();
    return path;
}

// The rows of a 16-bit picture of the whole screen.
struct Picture {
    const u16* pixels;
    i32 pitch;  // in pixels
    const u16* row(i32 y) const { return pixels + y * pitch; }
};

// The rows of both pictures, the screen left and the reference right.
void writePicture(const std::string& path, const Picture& picture, const Picture& reference)
{
    std::FILE* file = std::fopen(path.c_str(), "wb");
    if (!file)
        return;
    std::fprintf(file, "P6\n%d %d\n255\n", 2 * SCREEN_WIDTH, SCREEN_HEIGHT);
    for (i32 y = 0; y < SCREEN_HEIGHT; ++y) {
        u8 row[2 * SCREEN_WIDTH * 3];
        u8* out = row;
        const u16* lines[2] = { picture.row(y), reference.row(y) };
        for (const u16* line : lines) {
            for (i32 x = 0; x < SCREEN_WIDTH; ++x) {
                *out++ = static_cast<u8>((line[x] >> 11) << 3);
                *out++ = static_cast<u8>(((line[x] >> 5) & 0x3f) << 2);
                *out++ = static_cast<u8>((line[x] & 0x1f) << 3);
            }
        }
        std::fwrite(row, 1, sizeof(row), file);
    }
    std::fclose(file);
}

Picture playersScreen()
{
    return { platform::window::screen() + platform::windowMargin(),
             platform::window::screenPitch() / 2 };
}

Picture gamesBuffer()
{
    Bitmap16Bit* buffer = gpWindowManager->screenBitmap;
    return { buffer->GetMap(), buffer->GetPitch() / 2 };
}

typedef std::vector<u16> Saved;

Saved save(const Picture& picture)
{
    Saved copy;
    copy.reserve(SCREEN_WIDTH * SCREEN_HEIGHT);
    for (i32 y = 0; y < SCREEN_HEIGHT; ++y)
        copy.insert(copy.end(), picture.row(y), picture.row(y) + SCREEN_WIDTH);
    return copy;
}

void putBack(const Saved& copy)
{
    Bitmap16Bit* buffer = gpWindowManager->screenBitmap;
    for (i32 y = 0; y < SCREEN_HEIGHT; ++y)
        std::memcpy(buffer->GetMap(0, y), &copy[y * SCREEN_WIDTH], SCREEN_WIDTH * 2);
}

Picture view(const Saved& copy) { return { copy.data(), SCREEN_WIDTH }; }

std::FILE* reportFile()
{
    static std::FILE* report = std::fopen((folder() + "/redraw.txt").c_str(), "w");
    if (!report)
        platform::host::report("redraw check", "cannot write in %s", folder().c_str());
    return report;
}

// The checks made of each kind, for the summary of a run.
std::map<std::string, i32>& counts()
{
    static std::map<std::string, i32> checks;
    return checks;
}

void writeSummary()
{
    std::FILE* file = std::fopen((folder() + "/checks.txt").c_str(), "w");
    if (!file)
        return;
    for (const auto& [name, count] : counts())
        std::fprintf(file, "%7d %s\n", count, name.c_str());
    std::fclose(file);
}

// Compares the area of a picture with the reference. The pointer lies
// over the player's screen only.
void compare(const char* where, const SLimitData& area, const Picture& picture,
             const Picture& reference, bool leaveOutPointer)
{
    static i32 checks = 0;
    static i32 faults = 0;
    std::FILE* report = reportFile();
    if (!report)
        return;

    RECT pointer = { 0, 0, 0, 0 };
    if (leaveOutPointer)
        pointer = gpMouseManager->GetDrawnRect();
    SLimitData bounds = heroWindowManager::NullLimits;
    i32 wrong = 0;
    for (i32 y = area.iMinY; y <= area.iMaxY; ++y) {
        const u16* shown = picture.row(y);
        const u16* wanted = reference.row(y);
        for (i32 x = area.iMinX; x <= area.iMaxX; ++x) {
            if (shown[x] == wanted[x])
                continue;
            if (x >= pointer.left && x < pointer.right && y >= pointer.top && y < pointer.bottom)
                continue;
            ++wrong;
            bounds.Include(SLimitData(x, y, x, y));
        }
    }
    ++checks;
    if (!counts()[where]++)
        writeSummary();
    if (wrong) {
        ++faults;
        std::fprintf(report, "%s: %d pixels in %d,%d..%d,%d at %u (fault %d, check %d)\n",
                     where, wrong, bounds.iMinX, bounds.iMinY, bounds.iMaxX, bounds.iMaxY,
                     static_cast<u32>(GameTime::Get()), faults, checks);
        // One picture for each place that goes wrong.
        static std::map<std::string, i32> pictures;
        static std::map<std::string, i32> kinds;
        const std::string place = std::string(where) + std::to_string(bounds.iMinX) + ","
            + std::to_string(bounds.iMinY);
        if (kinds[where] < kPictures && !pictures[place]++) {
            ++kinds[where];
            char name[32];
            std::snprintf(name, sizeof(name), "/fault-%03d.ppm", faults);
            writePicture(folder() + name, picture, reference);
        }
        platform::host::report("redraw check", "%s: %d pixels differ from a complete redraw",
                               where, wrong);
    } else if (checks % 100 == 0) {
        std::fprintf(report, "%d checks, %d faults\n", checks, faults);
        writeSummary();
    }
    std::fflush(report);
}

// The name of a window's class, without the length in front.
std::string className(const heroWindow& window)
{
    std::string name = typeid(window).name();
    return name.substr(name.find_first_not_of("0123456789"));
}

void seeThroughTwice(const char* operation, i32 pixels, i32 left, i32 top, i32 right, i32 bottom)
{
    std::FILE* report = reportFile();
    if (!report)
        return;
    const heroWindow* window = gpWindowManager->GetTopWindow();
    std::fprintf(report, "%s drawn again over itself: %d pixels in %d,%d..%d,%d under %s\n",
                 operation, pixels, left, top, right, bottom,
                 window ? className(*window).c_str() : "no window");
    platform::system::writeBacktrace(report);
    platform::host::report("redraw check", "%s drawn again over itself: %d pixels", operation,
                           pixels);
}

// Old lines of the chat do not run out while a reference is drawn.
class KeepChat {
public:
    KeepChat() : m_paused(chatMan.IsPaused())
    {
        if (!m_paused)
            chatMan.PauseTimeOuts();
    }
    ~KeepChat()
    {
        if (!m_paused)
            chatMan.ResumeTimeOuts();
    }

private:
    bool m_paused;
};

// While a reference is drawn, the game shows nothing, moves nothing and
// plays nothing.
class Aside {
public:
    Aside() : m_screen(save(gamesBuffer())), m_fade(gpWindowManager->isWaitingForFadeIn),
              m_poll(gbInPollSound)
    {
        gpWindowManager->isWaitingForFadeIn = true;
        gbInPollSound = 1;
        draw_probe::pause(true);
    }
    ~Aside()
    {
        putBack(m_screen);
        gpWindowManager->isWaitingForFadeIn = m_fade;
        gbInPollSound = m_poll;
        draw_probe::pause(false);
    }
    const Saved& screen() const { return m_screen; }

private:
    Saved m_screen;
    bool m_fade;
    i32 m_poll;
    KeepChat m_chat;
};

// The map inside its frame.
const SLimitData kMapArea(8, 8, 599, 551);
const SLimitData kMapResources(0, 575, SCREEN_WIDTH - 1, SCREEN_HEIGHT - 1);
const SLimitData kTownArea(0, 0, SCREEN_WIDTH - 1, 373);

// A colour that neither the map nor a town uses for much.
const u16 kUnpainted = 0xf81f;

// The animation of the map as it was last drawn.
struct MapPhase {
    i32 animation = -1;
    i32 walk = 0;
    bool moving = false;
    u32 colours = 0;
    i32 x = 0, y = 0, z = 0;
};
MapPhase g_map;
bool g_shown = false;

// Windows that draw more than their widgets: a complete redraw of the
// window is not what the player sees.
bool drawsBeyondWidgets(const std::string& name)
{
    return name == "TSingleSelectionWindow";
}

bool isMapWindow(const heroWindow* window)
{
    return gpAdvManager && window == gpAdvManager->advWindow;
}

bool isTownWindow(const heroWindow* window)
{
    return gpTownManager && gpTownManager->currTown && window == gpTownManager->townWindow;
}

// The map as it was last drawn, unless its colours or its hero moved on.
void checkMap()
{
    // In solo mode the computer explores for the person's side, and the map
    // follows with the next drawing.
    if (gbGoSolo)
        return;
    advManager* map = gpAdvManager;
    if (map->bHeroMoving || g_map.moving || g_map.animation < 0
        || g_map.colours != glTimers[GLOBAL_COLOR_CYCLE_TIMER_SLOT]
        || g_map.x != map->map_origin.x || g_map.y != map->map_origin.y
        || g_map.z != map->map_origin.z)
        return;
    Aside aside;
    const i32 animation = map->animCtr;
    const i32 walk = map->cursorFrameCount;
    const MapPhase phase = g_map;
    map->animCtr = g_map.animation;
    map->cursorFrameCount = g_map.walk;
    gpWindowManager->screenBitmap->FillRect(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, kUnpainted);
    map->CompleteDraw(g_map.x, g_map.y, g_map.z, true, false);
    map->animCtr = animation;
    map->cursorFrameCount = walk;
    g_map = phase;
    compare("adventure map", kMapArea, view(aside.screen()), gamesBuffer(), false);
}

// Each new place of a map: its name, the pixel of the map at the view's left
// and top, the pixels of a square, and the game's time.
void notePosition(const char* map, i32 left, i32 top, i32 square)
{
    static std::string last;
    const std::string place = std::string(map) + " " + std::to_string(left) + " "
        + std::to_string(top) + " " + std::to_string(square);
    if (place == last)
        return;
    last = place;
    static std::FILE* file = std::fopen((folder() + "/positions.txt").c_str(), "w");
    if (!file)
        return;
    std::fprintf(file, "%s %u\n", place.c_str(), static_cast<u32>(GameTime::Get()));
    std::fflush(file);
}

// The world view as the player sees it against one drawn as a whole.
void checkWorld(TViewWorldWindow& world)
{
    const i32 square = world.TileSize();
    notePosition("world", world.Origin().x * square - world.OffsetX(),
                 world.Origin().y * square - world.OffsetY(), square);
    Aside aside;
    gpWindowManager->screenBitmap->FillRect(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, kUnpainted);
    world.draw_reference();
    compare("world view", kMapArea, view(aside.screen()), gamesBuffer(), false);
}

// The town over nothing against the town over itself.
void checkTown()
{
    Aside aside;
    gpTownManager->DrawTown(0, 0, false);
    const Saved over = save(gamesBuffer());
    gpWindowManager->screenBitmap->FillRect(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, kUnpainted);
    gpTownManager->DrawTown(0, 0, false);
    compare("town", kTownArea, view(over), gamesBuffer(), false);
}

}

namespace redraw_check {

void combatScreen(const char* where, army* flier, i32 x, i32 y)
{
    if (folder().empty())
        return;
    if (gpCombatManager->bBattleOver || gpCombatManager->IsQuickCombat() || !gpCombatManager->bCombatShowIt
        || gpWindowManager->isWaitingForFadeIn)
        return;
    // A new line of the chat waits for the next frame.
    if (chatMan.ChatChanged())
        return;
    static Bitmap16Bit reference(SCREEN_WIDTH, SCREEN_HEIGHT);
    KeepChat chat;
    gpCombatManager->DrawReference(&reference, flier, x, y);
    compare(where, combatManager::CombatAreaLimits, playersScreen(),
            { reference.GetMap(), reference.GetPitch() / 2 }, true);
}

void buffer(const char* where, bool battlefield)
{
    if (folder().empty() || gpWindowManager->isWaitingForFadeIn)
        return;
    compare((std::string("buffer: ") + where).c_str(),
            battlefield ? combatManager::CombatAreaLimits : heroWindowManager::ScreenLimits,
            playersScreen(), gamesBuffer(), true);
}

void shown()
{
    if (folder().empty())
        return;
    g_shown = true;
    draw_probe::watch(gpWindowManager->screenBitmap->GetMap(), SCREEN_WIDTH, SCREEN_HEIGHT,
                      seeThroughTwice);
    draw_probe::shown();
}

void mapDrawn()
{
    if (folder().empty() || gbDrawingPuzzle || gbAllBlack)
        return;
    g_map.animation = gpAdvManager->animCtr;
    g_map.walk = gpAdvManager->cursorFrameCount;
    g_map.moving = gpAdvManager->bHeroMoving;
    g_map.colours = glTimers[GLOBAL_COLOR_CYCLE_TIMER_SLOT];
    g_map.x = gpAdvManager->map_origin.x;
    g_map.y = gpAdvManager->map_origin.y;
    g_map.z = gpAdvManager->map_origin.z;
    notePosition("map", g_map.x * ADV_TILE_SIZE - gpAdvManager->scrollX,
                 g_map.y * ADV_TILE_SIZE - gpAdvManager->scrollY, ADV_TILE_SIZE);
}

void idle()
{
    if (!folder().empty() && combatsWanted() && gpWindowManager->GetTopWindow()) {
        if (isMapWindow(gpWindowManager->GetTopWindow()))
            playCombats();
        else if (className(*gpWindowManager->GetTopWindow()) == "TCombatWindow")
            chooseSpell();
    }
    // The last picture of a clip stays until the window is drawn again.
    static bool clip = false;
    const bool clipShown = clip;
    clip = VideoPlaying();
    if (folder().empty() || !g_shown || gpWindowManager->isWaitingForFadeIn)
        return;
    heroWindow* window = gpWindowManager->GetTopWindow();
    // The menus stand on a clip that never ends. Between two of its
    // pictures the screen holds the last one, with the buttons. The first
    // picture of a clip waits in memory for the second.
    if (clip && !clipShown)
        g_shown = false;
    else if (clip && window && !VideoNeedsUpdate()) {
        g_shown = false;
        compare(("clip: " + className(*window)).c_str(), heroWindowManager::ScreenLimits,
                playersScreen(), gamesBuffer(), true);
    }
    if (clip || clipShown)
        return;
    g_shown = false;
    if (!window)
        return;
    const std::string name = className(*window);
    // Three windows show the chat. A new line of it waits for a frame.
    if (chatMan.ChatChanged()
        && (isMapWindow(window) || name == "TCombatWindow" || name == "TSwapWindow"))
        return;
    SLimitData area = heroWindowManager::ScreenLimits;
    // The hint in the map's status line is written over the finished
    // window, and stays on the screen when the window is drawn again.
    const bool overMap = gpAdvManager && gpExec->currentManager == gpAdvManager;
    if (isMapWindow(window) || overMap) {
        compare("screen: resources", kMapResources, playersScreen(), gamesBuffer(), true);
        area.iMaxY = kMapArea.iMaxY;
    }
    compare(("screen: " + name).c_str(), area, playersScreen(), gamesBuffer(), true);
    if (!isMapWindow(window))
        area = heroWindowManager::ScreenLimits;

    if (name == "TCombatWindow")
        combatScreen("battlefield");
    if (isMapWindow(window))
        checkMap();
    else if (isTownWindow(window))
        checkTown();
    else if (TViewWorldWindow* world = dynamic_cast<TViewWorldWindow*>(window))
        checkWorld(*world);

    if (drawsBeyondWidgets(name))
        return;
    Aside aside;
    window->DrawReference();
    compare(("window: " + name).c_str(), area, view(aside.screen()),
            gamesBuffer(), false);
}

}
