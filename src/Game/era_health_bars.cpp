#include "platform.h"
#include "includes.h"
#include "advmgr.h"
#include "army.h"
#include "bitmap816.h"
#include "cmbtmgr.h"
#include "combatcontrolsubwindow.h"
#include "combatwindow.h"
#include "csprite.h"
#include "winmgr.h"
#include "era.h"
#include "era_health_bars.h"
#include "era_input.h"
#include "era_pixels.h"
#include "era_settings.h"

#include <stdlib.h>

namespace Era {

// "ERA_SystemOptionsExtension.era", CombatHints (0x10007a10).
//
//             +----------------------------+   y - shift: the number box, drawn a second time
//   3 rows    |################............|   # what the creature has left, . what it has lost
//             +----------------------------+   y: the number box in its place
//             |             12             |
//             +----------------------------+

const int NOTHING_HIDDEN = -1;

// For each stack the health that its first creature had lost before a blow nobody has seen yet.
static int s_shownLoss[combatManager::NUM_SIDES][combatManager::MAX_COMBAT_ARMIES + 1];

static int& shownLoss(const army& stack)
{
    return s_shownLoss[stack.group][stack.index];
}

static bool barsVisible()
{
    return plugins() && gpCombatManager && gpCombatManager->mainWindow &&
           !gbGoSolo && !gpCombatManager->IsQuickCombat();
}

static bool s_focused = true;
static bool s_held = false;

void healthBarFocus(bool focused)
{
    s_focused = focused;
}

bool updateHealthKey(bool down)
{
    const bool held = s_focused && down && settings().healthBar && settings().barHeld;
    if (held == s_held)
        return false;
    s_held = held;
    return true;
}

void refreshHealthBars()
{
    if (!barsVisible())
        return;
    const Settings& now = settings();
    if (updateHealthKey(now.barHeld && heldKey(now.barKey)))
        gpCombatManager->DrawFrame();
}

void woundsSeen()
{
    for (int side = 0; side < combatManager::NUM_SIDES; ++side)
        for (int i = 0; i <= combatManager::MAX_COMBAT_ARMIES; ++i)
            s_shownLoss[side][i] = NOTHING_HIDDEN;
}

void woundTaken(const army& stack, bool first, int lostBefore)
{
    if (!barsVisible() || !settings().healthBar)
        return;
    if (first)
        shownLoss(stack) = NOTHING_HIDDEN;
    if (stack.residualDamage != lostBefore)
        shownLoss(stack) = lostBefore;
}

void woundSeen(const army& stack)
{
    if (!barsVisible())
        return;
    if (!stack.bSomeUnitsDamaged || stack.currFrameType == cs_wince || stack.currFrameType == cs_defend
            || stack.currFrameType == cs_death)
        shownLoss(stack) = NOTHING_HIDDEN;
}

// A color of the plugin: 5, 6 and 5 bits.
static Rgb shade(unsigned color)
{
    Rgb parts = { widen(color, 0xF800), widen(color, 0x07E0), widen(color, 0x001F) };
    return parts;
}

static void drawGradient(Bitmap16Bit& picture, int x, int y, int width, int height, const Rgb& first, const Rgb& last)
{
    const int steps = max(1, height - 1);
    for (int row = 0; row < height; ++row) {
        const Rgb line = { first.red + row * (last.red - first.red) / steps,
                           first.green + row * (last.green - first.green) / steps,
                           first.blue + row * (last.blue - first.blue) / steps };
        picture.FillRect(x, y + row, width, 1, joinColor(line));
    }
}

static void drawLeft(Bitmap16Bit& picture, int x, int y, int width, int height, float part)
{
    const Settings& now = settings();
    if (!now.barProgressive)
        picture.Colorize(x, y, width, height, now.barFill, now.barSaturation);
    else if (part >= 1.0f)
        drawGradient(picture, x, y, width, height, shade(0x2527), shade(0x1345));
    else if (part > 0.25f)
        drawGradient(picture, x, y, width, height, shade(0xFDC0), shade(0xCCA0));
    else
        drawGradient(picture, x, y, width, height, shade(0xD9E7), shade(0x8144));
}

static void drawLost(Bitmap16Bit& picture, int x, int y, int width, int height)
{
    const Settings& now = settings();
    if (!now.barProgressive)
        picture.Colorize(x, y, width, height, now.barLoss, now.barSaturation);
    else
        drawGradient(picture, x, y, width, height, shade(0x2104), shade(0x1082));
}

void drawHealth(Bitmap16Bit& picture, int left, int top, int height, int width, float part)
{
    if (width > 0)
        drawLeft(picture, left, top, width, height, part);
    if (width < HEALTH_BAR_WIDTH)
        drawLost(picture, left + width, top, HEALTH_BAR_WIDTH - width, height);
}

HealthStrip::HealthStrip(int y, int boxHeight, int shift)
{
    const int distance = abs(shift);
    height = max(0, min(distance - (distance >= boxHeight ? 2 : 1), boxHeight - 2));
    const bool below = shift < 0 && distance <= boxHeight - 2;
    top = below ? y + boxHeight : y - shift + 1;
}

void healthBar(const army& stack, int x, int y)
{
    if (!barsVisible())
        return;
    const Settings& now = settings();
    const int count = stack.numTroopsToShowOverride != army::NO_TROOP_COUNT_OVERRIDE
        ? stack.numTroopsToShowOverride : stack.numTroops;
    if (count <= 0 || !now.healthBar)
        return;
    if (now.barHeld && (!s_focused || !s_held))
        return;
    const int shift = static_cast<int>(now.barShift);
    if (!shift)
        return;
    const Bitmap816* box = gpCombatManager->NumberWindow;
    if (!gpCombatManager->DrawObject(box, x, y - shift))
        return;
    const int health = stack.sMonInfo.hitPoints;
    if (!health)
        return;

    const HealthStrip strip(y, box->GetHeight(), shift);
    const int top = gpCombatManager->mainWindow->y + strip.top;
    int height = strip.height;
    const TSubWindow* controls = gpCombatManager->mainWindow->m_controlSubWindow;
    if (controls && top + height - 1 > gpCombatManager->mainWindow->y + controls->Y)
        height = gpCombatManager->mainWindow->y + controls->Y - top;
    const int left = gpCombatManager->mainWindow->x + x + 1;
    if (height <= 0 || left < 0 || top < 0)
        return;

    const int hidden = shownLoss(stack);
    const float part = static_cast<float>(health - (hidden < 0 ? stack.residualDamage : hidden)) / health;
    const float pixels = part * HEALTH_BAR_WIDTH;
    // In a bitmap of its own, as the number box: coloring does not clip itself.
    static Bitmap16Bit bar(HEALTH_BAR_WIDTH, box->GetHeight());
    i32 canvasX = left;
    i32 canvasY = top;
    Bitmap16Bit* const canvas = gpCombatManager->GetCanvas(canvasX, canvasY);
    bar.Grab(canvas, canvasX, canvasY);
    drawHealth(bar, 0, 0, height,
               max(0, min(static_cast<int>(pixels + (pixels > 0.4f ? 1 : 0)), int(HEALTH_BAR_WIDTH))), part);
    bar.Draw(0, 0, HEALTH_BAR_WIDTH, height, canvas, canvasX, canvasY, false);
}

}
