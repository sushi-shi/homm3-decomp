// The checker of partial redraws; POSIX build only (redrawcheck.h).
#include "redrawcheck.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include "army.h"
#include "bitmap16.h"
#include "cmbtmgr.h"
#include "kbwin.h"
#include "mousemgr.h"
#include "screen.h"
#include "winmgr.h"

#include "../Platform/Host.h"
#include "../Platform/Window.h"

namespace {

// Pictures are written for this many faults of a run.
const int kPictures = 40;

bool g_drawing = false;

const std::string& folder()
{
    static const std::string path = [] {
        const char* value = std::getenv("HOMM3_REDRAW_CHECK");
        return std::string(value ? value : "");
    }();
    return path;
}

// The rows of both pictures, the screen left and the reference right.
void writePicture(const std::string& path, const unsigned short* screen, int screenPitch,
                  const Bitmap16Bit& reference)
{
    std::FILE* file = std::fopen(path.c_str(), "wb");
    if (!file)
        return;
    std::fprintf(file, "P6\n%d %d\n255\n", 2 * SCREEN_WIDTH, SCREEN_HEIGHT);
    for (int y = 0; y < SCREEN_HEIGHT; ++y) {
        unsigned char row[2 * SCREEN_WIDTH * 3];
        unsigned char* out = row;
        const unsigned short* lines[2] = { screen + y * screenPitch, reference.GetMap(0, y) };
        for (const unsigned short* line : lines) {
            for (int x = 0; x < SCREEN_WIDTH; ++x) {
                *out++ = static_cast<unsigned char>((line[x] >> 11) << 3);
                *out++ = static_cast<unsigned char>(((line[x] >> 5) & 0x3f) << 2);
                *out++ = static_cast<unsigned char>((line[x] & 0x1f) << 3);
            }
        }
        std::fwrite(row, 1, sizeof(row), file);
    }
    std::fclose(file);
}

// Compares the area on the player's screen with the reference, leaving
// out the pointer, which lies over both.
void compare(const char* where, const SLimitData& area, const Bitmap16Bit& reference)
{
    static std::FILE* report = std::fopen((folder() + "/redraw.txt").c_str(), "w");
    static int checks = 0;
    static int faults = 0;
    if (!report) {
        platform::host::report("redraw check", "cannot write in %s", folder().c_str());
        return;
    }

    const RECT pointer = gpMouseManager->GetDrawnRect();
    const unsigned short* screen = platform::window::screen();
    const int pitch = platform::window::screenPitch() / 2;
    SLimitData bounds = heroWindowManager::NullLimits;
    int wrong = 0;
    for (int y = area.iMinY; y <= area.iMaxY; ++y) {
        const unsigned short* shown = screen + y * pitch;
        const unsigned short* wanted = reference.GetMap(0, y);
        for (int x = area.iMinX; x <= area.iMaxX; ++x) {
            if (shown[x] == wanted[x])
                continue;
            if (x >= pointer.left && x < pointer.right && y >= pointer.top && y < pointer.bottom)
                continue;
            ++wrong;
            bounds.Include(SLimitData(x, y, x, y));
        }
    }
    ++checks;
    if (wrong) {
        ++faults;
        std::fprintf(report, "%s: %d pixels in %d,%d..%d,%d (fault %d, check %d)\n",
                     where, wrong, bounds.iMinX, bounds.iMinY,
                     bounds.iMaxX, bounds.iMaxY, faults, checks);
        if (faults <= kPictures) {
            char name[32];
            std::snprintf(name, sizeof(name), "/fault-%03d.ppm", faults);
            writePicture(folder() + name, screen, pitch, reference);
        }
        platform::host::report("redraw check", "%s: %d pixels differ from a complete redraw",
                               where, wrong);
    } else if (checks % 100 == 0) {
        std::fprintf(report, "%d checks, %d faults\n", checks, faults);
    }
    std::fflush(report);
}

}

namespace redraw_check {

bool drawingReference()
{
    return g_drawing;
}

void combatScreen(const char* where, army* flier, int x, int y)
{
    if (folder().empty())
        return;
    if (gpCombatManager->bBattleOver || gpCombatManager->IsQuickCombat() || !gpCombatManager->bCombatShowIt
        || gpWindowManager->isWaitingForFadeIn)
        return;
    static Bitmap16Bit reference(SCREEN_WIDTH, SCREEN_HEIGHT);
    g_drawing = true;
    gpCombatManager->DrawReference(&reference, flier, x, y);
    g_drawing = false;
    compare(where, combatManager::CombatAreaLimits, reference);
}

}
