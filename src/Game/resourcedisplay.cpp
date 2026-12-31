#include <stdio.h>

#include "resourcedisplay.h"

#include "bitmap816.h"
#include "border.h"
#include "canvas.h"
#include "era_language.h"
#include "era_repairs.h"
#include "exec.h"
#include "game.h"
#include "includes.h"
#include "advmgr.h"
#include "iconwdgt.h"
#include "kb.h"
#include "resourcemanager.h"
#include "screengeometry.h"
#include "terrain.h"
#include "textwdgt.h"
#include "town.h"
#include "window.h"
#include "wingraph.h"
#include "winmgr.h"

namespace {

const i32 BAR_HEIGHT = 22;

// The high-resolution layout's bar with a date, as wide as the screen on
// the adventure map. The interface has it in three pictures, the middle
// one repeated:
//
//     +---------- left -----------+- middle -+- middle -+-- right --+
//     | wood  mercury  ...  gold  |          |          |   date    |
//     +---------------------------+----------+----------+-----------+
//
// On most larger screens (TScreenGeometry::roomForLobbyButton) HD leaves
// the right part, the date's box, out:
//
//     | wood  mercury  ...  gold  |     Month: 1, Week: 1, Day: 1  <50> |
//
// The 50 columns are for the button of HD's online lobby, which this game
// does not have, so they stay empty.
//
// Without the pictures the parts are cut from the game's own bar, inside
// the date's box, so the box gets longer.
class TWideBar : public bitmapBorder {
public:
    TWideBar(i32 barWidth, i32 id);
    virtual ~TWideBar();
    virtual void Draw() const;
    virtual void SetPlayerPaletteColors(i32 whichPlayer);
    static bool HasDateBox()
    {
        return !gScreen.roomForLobbyButton || !HasOwnPictures();
    }

private:
    enum EPart { PART_LEFT, PART_MIDDLE, PART_RIGHT, PART_COUNT };
    // Some columns of a picture. The left part's picture is the
    // widget's own.
    struct TPart {
        Bitmap816* bitmap;
        i32 x;
        i32 width;
    };

    static bool HasOwnPictures()
    {
        return HasInterfaceArt("aresbar2_l.pcx")
            && HasInterfaceArt("aresbar2_m.pcx")
            && HasInterfaceArt("aresbar2_r.pcx");
    }
    void SetPart(EPart part, Bitmap816* bitmap, i32 partX, i32 partWidth);
    // The first partWidth columns of a part at column barX of the bar.
    void DrawPart(EPart part, i32 barX, i32 partWidth) const;

    TPart m_part[PART_COUNT];
    bool m_hasDateBox;
};

TWideBar::TWideBar(i32 barWidth, i32 id)
    : bitmapBorder(0, 0, barWidth, BAR_HEIGHT, id,
                   HasOwnPictures() ? "aresbar2_l.pcx" : "aresbar.pcx",
                   widget::BITMAP_BORDER),
      m_hasDateBox(HasDateBox())
{
    if (HasOwnPictures()) {
        Bitmap816* middle = ResourceManager::GetBitmap816("aresbar2_m.pcx");
        Bitmap816* right = ResourceManager::GetBitmap816("aresbar2_r.pcx");
        SetPart(PART_LEFT, borderBitmap, 0, GetRealWidth());
        SetPart(PART_MIDDLE, middle, 0, middle ? middle->GetWidth() : 0);
        SetPart(PART_RIGHT, right, 0, right ? right->GetWidth() : 0);
    } else {
        // Two columns of the game's bar inside the date's box.
        const i32 middleX = 640;
        const i32 rightX = 768;
        SetPart(PART_LEFT, borderBitmap, 0, middleX);
        SetPart(PART_MIDDLE, borderBitmap, middleX, rightX - middleX);
        SetPart(PART_RIGHT, borderBitmap, rightX, GetRealWidth() - rightX);
    }
}

TWideBar::~TWideBar()
{
    for (i32 i = 0; i < PART_COUNT; ++i) {
        if (m_part[i].bitmap != borderBitmap)
            ResourceManager::Dispose(m_part[i].bitmap);
    }
}

void TWideBar::SetPart(EPart part, Bitmap816* bitmap, i32 partX,
                       i32 partWidth)
{
    m_part[part].bitmap = bitmap;
    m_part[part].x = partX;
    m_part[part].width = partWidth;
}

void TWideBar::DrawPart(EPart part, i32 barX, i32 partWidth) const
{
    const TPart& p = m_part[part];
    if (!p.bitmap)
        return;
    p.bitmap->Draw(p.x, 0, partWidth,
                   min(i32(height), p.bitmap->GetHeight()),
                   gpWindowManager->screenBitmap, parentWindow->x + x + barX,
                   parentWindow->y + y, true);
}

// The middle part also lies under the right one, whose corners are
// transparent.
void TWideBar::Draw() const
{
    const i32 step = m_part[PART_MIDDLE].width;
    DrawPart(PART_LEFT, 0, m_part[PART_LEFT].width);
    for (i32 barX = m_part[PART_LEFT].width; step > 0 && barX < width;
         barX += step)
        DrawPart(PART_MIDDLE, barX, min(step, width - barX));
    if (m_hasDateBox)
        DrawPart(PART_RIGHT, width - m_part[PART_RIGHT].width,
                 m_part[PART_RIGHT].width);
}

void TWideBar::SetPlayerPaletteColors(i32 whichPlayer)
{
    for (i32 i = 0; i < PART_COUNT; ++i) {
        Bitmap816* bitmap = m_part[i].bitmap;
        if (!bitmap)
            continue;
        ::SetPlayerPaletteColors(bitmap->GetPalette(), whichPlayer);
        ::SetPlayerPaletteColors(bitmap->GetPalette24(), whichPlayer);
    }
}

// Where a bar stands in its window and what it holds. The seven amounts
// follow each other in even steps, each right of its icon.
struct TBarLayout {
    i32 x;
    i32 y;
    i32 width;
    const char* background;
    i32 backgroundY;
    i32 textX;
    i32 spacing;
    // The first icon.
    i32 iconX;
    i32 iconWidth;
    // The date, none when the width is 0.
    i32 dayX;
    i32 dayWidth;
};

// By TResourceDisplay::ELayout; the map's bar starts as the wide one.
const TBarLayout kBarLayouts[] = {
    //  bar             background           text       icons       date
    //  x    y  width   name            y    x  step    x  width     x  width
    {   3, 575,   794, "aresbar.pcx",   0,  37,   84,   7,    30,  607,   180 },
    {   7, 575,   738, "kresbar.pcx",   0,  29,   76,   3,    26,  555,   178 },
    {   3, 575,   794, "aresbar.pcx",   0,  37,   84,   7,    30,  607,   180 },
    {   5, 554,   738, "HD_kRes4.pcx",  2,  45,  101,  16,    29,    0,     0 },
    {   5, 554,   738, "HD_kResB.pcx",  2,  45,   80,  16,    29,    0,     0 }
};

} // namespace

// Each icon is part of the background. A transparent border beside the
// amount receives clicks for that resource. The date follows all seven.
TResourceDisplay::TResourceDisplay(heroWindow* parent, ELayout layout)
    : BackgroundWidget(NULL), DayWidget(NULL), MithrilWidget(NULL),
      MithrilIconWidget(NULL), MithrilTextX(0), MithrilIconX(0), DateX(0)
{
    const i32 textY = 3;
    const i32 textHeight = 18;
    const i32 amountWidth = 50;
    // The gold in the town's framed bar has a longer place.
    const i32 townGoldWidth = amountWidth + 24;
    i32 i;
    for (i = 0; i < NUM_RESOURCES; ++i) {
        ResourceWidgets[i] = NULL;
        ResourceIconWidgets[i] = NULL;
    }
    if (layout == BAR_HIDDEN) {
        initialize(0, 0, 0, 0, parent);
        return;
    }

    TBarLayout bar = kBarLayouts[layout];
    u32 dayJustification = font::CENTER_JUSTIFIED;
    if (layout == BAR_MAP) {
        bar.y += gScreen.stretchY;
        bar.width += gScreen.stretchX;
        bar.dayX += gScreen.stretchX;
        if (!TWideBar::HasDateBox()) {
            const i32 amountsEnd = 596;
            const i32 dayRightEdge = 60;
            bar.dayX = amountsEnd;
            bar.dayWidth = gScreen.width - dayRightEdge - amountsEnd;
            dayJustification = font::RIGHT_JUSTIFIED;
        }
    }
    initialize(bar.x, bar.y, bar.width, BAR_HEIGHT, parent);

    if (gScreen.highResolutionLayout
        && (layout == BAR_WIDE || layout == BAR_MAP))
        BackgroundWidget = new TWideBar(bar.width, BACKGROUND_ID);
    else
        BackgroundWidget = new bitmapBorder(
            0, bar.backgroundY, bar.width, BAR_HEIGHT, BACKGROUND_ID,
            bar.background, widget::BITMAP_BORDER);
    // The interface's own bars reach two pixels past the bar's width.
    if (layout == BAR_FRAMED_TOWN || layout == BAR_FRAMED_OVERVIEW)
        BackgroundWidget->width =
            static_cast<i16>(BackgroundWidget->GetRealWidth());

    BackgroundWidget->SetPlayerPaletteColors(
        gpGame->GetLocalPlayerGamePos());
    AddWidget(BackgroundWidget, APPEND_PRIORITY);

    for (i = 0; i < NUM_RESOURCES; ++i) {
        const i32 textWidth = layout == BAR_FRAMED_TOWN && i == NUM_RESOURCES - 1
            ? townGoldWidth : amountWidth;
        ResourceWidgets[i] = new textWidget(
            bar.textX + i * bar.spacing, textY, textWidth, textHeight, NULL,
            "smalfont.fnt", font::WHITE,
            WOOD_ID + i, font::LEFT_JUSTIFIED);
        AddWidget(ResourceWidgets[i], APPEND_PRIORITY);
        ResourceIconWidgets[i] = new border(
            bar.iconX + i * bar.spacing, textY, bar.iconWidth, textHeight,
            WOOD_ICON_ID + i, widget::BORDER);
        AddWidget(ResourceIconWidgets[i], APPEND_PRIORITY);
    }

    MithrilTextX = bar.textX + NUM_RESOURCES * bar.spacing;
    MithrilIconX = bar.iconX + NUM_RESOURCES * bar.spacing;
    const i32 dateWidth = 180;
    DateX = bar.dayWidth > 0 ? bar.dayX + max(bar.dayWidth - dateWidth, 0) : bar.width;
    if (bar.dayWidth > 0) {
        DayWidget = new textWidget(
            bar.dayX, textY, bar.dayWidth, textHeight, NULL, "smalfont.fnt",
            font::WHITE, DAY_ID, dayJustification);
        AddWidget(DayWidget, APPEND_PRIORITY);
    }
}

TResourceDisplay::~TResourceDisplay()
{
    if (BackgroundWidget)
        delete BackgroundWidget;
    for (i32 i = 0; i < NUM_RESOURCES; ++i) {
        if (ResourceWidgets[i])
            delete ResourceWidgets[i];
        if (ResourceIconWidgets[i])
            delete ResourceIconWidgets[i];
    }
    if (DayWidget) {
        delete DayWidget;
        DayWidget = NULL;
    }
    delete MithrilWidget;
    delete MithrilIconWidget;
}

// "Gameplay_GameplayEnhancementPlugin.era" 0x1000C730: an eighth resource behind the gold,
// a little further right than the even steps of the others. The picture covers the number,
// too, and takes its clicks.
//
//     | wood  mercury  ...  gold | mithril |   date
static const i32 MITHRIL_GAP = 9;
static const i32 MITHRIL_WIDTH = 76;

// The bars of a screen 800 pixels wide have the date right behind the gold.
bool TResourceDisplay::HasRoomForMithril() const
{
    return MithrilIconX + MITHRIL_GAP + MITHRIL_WIDTH <= DateX;
}

void TResourceDisplay::AddMithril()
{
    MithrilWidget = new textWidget(MithrilTextX + MITHRIL_GAP, 3, 50, 18, NULL, "smalfont.fnt",
                                   font::WHITE, MITHRIL_ID, font::LEFT_JUSTIFIED);
    AddWidget(MithrilWidget, APPEND_PRIORITY);
    MithrilIconWidget = new iconWidget(MithrilIconX + MITHRIL_GAP, 4, MITHRIL_WIDTH, 18,
                                       MITHRIL_ICON_ID, "SMALmith.def", 0);
    AddWidget(MithrilIconWidget, APPEND_PRIORITY);
}

const char* TResourceDisplay::MithrilHelp()
{
    const char* help = Era::findModText("gem_plugin.mithril_display.popup_hint");
    return help ? help : "Your total available mithril";
}

// Show the watched player's resources, even when the local player differs.
void TResourceDisplay::Update(bool draw, bool update)
{
    // Map display positions to the player's resource indices.
    static const i32 slot_order[NUM_RESOURCES] = {
        WOOD, MERCURY, ORE, SULFUR, CRYSTAL, GEMS, GOLD
    };
    if (!BackgroundWidget)
        return;
    playerData& player = gpGame->player[giCurWatchPlayer];
    BackgroundWidget->SetPlayerPaletteColors(giCurWatchPlayer);
    for (i32 i = 0; i < NUM_RESOURCES; ++i) {
        Era::bankText(gText, player.resources[slot_order[i]]);
        ResourceWidgets[i]->SetText(gText);
    }
    if (MithrilWidget) {
        Era::mithrilText(gText, giCurWatchPlayer);
        MithrilWidget->SetText(gText);
    }

    sprintf(gText, "%s: %d, %s: %d, %s: %d",
        (*GameText)[GENERAL_TEXT_CALENDAR_MONTH],
        static_cast<u16>(gpGame->month),
        (*GameText)[GENERAL_TEXT_CALENDAR_WEEK],
        static_cast<u16>(gpGame->week),
        (*GameText)[GENERAL_TEXT_CALENDAR_DAY],
        static_cast<u16>(gpGame->day));
    if (DayWidget)
        DayWidget->SetText(gText);
    if (draw)
        Draw(update, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
}

void TResourceDisplay::Clear()
{
    if (!BackgroundWidget)
        return;
    BackgroundWidget->SetPlayerPaletteColors(giCurWatchPlayer);
    for (i32 i = 0; i < NUM_RESOURCES; ++i)
        ResourceWidgets[i]->SetText("");
    if (MithrilWidget)
        MithrilWidget->SetText("");

    sprintf(gText, "%s: %d, %s: %d, %s: %d",
        (*GameText)[GENERAL_TEXT_CALENDAR_MONTH],
        static_cast<u16>(gpGame->month),
        (*GameText)[GENERAL_TEXT_CALENDAR_WEEK],
        static_cast<u16>(gpGame->week),
        (*GameText)[GENERAL_TEXT_CALENDAR_DAY],
        static_cast<u16>(gpGame->day));
    if (DayWidget)
        DayWidget->SetText(gText);
    Draw(true, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
}
