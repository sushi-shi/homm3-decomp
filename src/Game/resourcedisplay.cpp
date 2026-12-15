#include "va.h"

#include <stdio.h>

#include "resourcedisplay.h"

#include "border.h"
#include "exec.h"
#include "game.h"
#include "advmgr.h"
#include "kb.h"
#include "terrain.h"
#include "textwdgt.h"
#include "town.h"
#include "window.h"

// `IsSmall(is_small)` is a real member initializer.
VA(0x00558ba0, 0x2A1)
DC_ADDRESS(0x120c54, 0x294)
MAC_ADDRESS(0x151684, 0x328)  // anchor-global
DC_LOC(40, 62)
TResourceDisplay::TResourceDisplay(heroWindow* parent, bool is_small)
    : IsSmall(is_small)
{
    if (is_small) {
        initialize(7, 575, 738, 22, parent);
    } else {
        initialize(3, 575, 794, 22, parent);
    }
    if (is_small) {
        BackgroundWidget = new bitmapBorder(
            0, 0, 738, 22, BACKGROUND_ID, "kresbar.pcx", 0x800);
    } else {
        BackgroundWidget = new bitmapBorder(
            0, 0, 794, 22, BACKGROUND_ID, "aresbar.pcx", 0x800);
    }

    BackgroundWidget->SetPlayerPaletteColors(
        gpGame->GetLocalPlayerGamePos());
    AddWidget(BackgroundWidget, -1);

    int textX;
    int textY;
    int spacing;
    int textWidth;
    int textHeight;
    int borderWidth;
    if (is_small) {
        textX = 29;
        textY = 3;
        textWidth = 50;
        textHeight = 18;
        spacing = 76;
        borderWidth = 26;
    } else {
        textX = 37;
        textY = 3;
        textWidth = 50;
        textHeight = 18;
        spacing = 84;
        borderWidth = 30;
    }

    int textId = WOOD_ID;
    int borderId = WOOD_ICON_ID;
    for (int i = 0; i < NUM_RESOURCES; ++i) {
        ResourceWidgets[i] = new textWidget(
            textX, textY, textWidth, textHeight, NULL, "smalfont.fnt", font::WHITE,
            textId, font::LEFT_JUSTIFIED, 0, 8);
        AddWidget(ResourceWidgets[i], -1);
        ResourceIconWidgets[i] = new border(
            textX - borderWidth, textY, borderWidth, textHeight,
            borderId, 1);
        AddWidget(ResourceIconWidgets[i], -1);
        textX += spacing;
        ++textId;
        ++borderId;
    }

    if (is_small) {
        DayWidget = new textWidget(
            555, 3, 178, 18, NULL, "smalfont.fnt", font::WHITE,
            DAY_ID, font::CENTER_JUSTIFIED, 0, 8);
    } else {
        DayWidget = new textWidget(
            607, 3, 180, 18, NULL, "smalfont.fnt", font::WHITE,
            DAY_ID, font::CENTER_JUSTIFIED, 0, 8);
    }
    AddWidget(DayWidget, -1);
}

VA_COMPGEN(0x00558e50, 0x21, SCALAR_DELETING_DTOR, TResourceDisplay)

VA(0x00558e80, 0x95)
DC_ADDRESS(0x120ee8, 0xb8)
MAC_ADDRESS(0x1519ac, 0x120)
OD_ADDRESS(0x63e960, 0x164)
DC_LOC(112, 25)
TResourceDisplay::~TResourceDisplay()
{
    if (BackgroundWidget)
        delete BackgroundWidget;
    for (int i = 0; i < NUM_RESOURCES; ++i) {
        if (ResourceWidgets[i])
            delete ResourceWidgets[i];
        if (ResourceIconWidgets[i])
            delete ResourceIconWidgets[i];
    }
    if (DayWidget) {
        delete DayWidget;
        DayWidget = NULL;
    }
}

// Dreamcast has three parameters (draw, update, inMap); Complete takes two,
// as recruitUnit::Close's two-argument call shows. DC's third parameter
// guards `hide()` calls for each resource widget and the status widget;
// Complete deletes both guard and calls. DC156 proves playerData&; DC168/201
// prove operator[] for the three date labels in Update/Clear.
VA(0x00558f20, 0xF3)
DC_ADDRESS(0x120fa0, 0x112)
MAC_ADDRESS(0x151acc, 0x158)  // anchor-global
DC_LOC(150, 30)
void TResourceDisplay::Update(bool drawRequested, bool update)
{
    // Dreamcast's local static (retail .rdata 0x641008): maps display
    // slots onto playerData::resources.
    DATA(0x00641008) static const int slot_order[NUM_RESOURCES] = {
        WOOD, MERCURY, ORE, SULFUR, CRYSTAL, GEMS, GOLD
    };
    playerData& player = gpGame->player[giCurWatchPlayer];
    BackgroundWidget->SetPlayerPaletteColors(giCurWatchPlayer);
    for (int i = 0; i < NUM_RESOURCES; ++i) {
        sprintf(gText, "%d", player.resources[slot_order[i]]);
        ResourceWidgets[i]->SetText(gText);
    }

    sprintf(gText, "%s: %d, %s: %d, %s: %d",
        (*GameText)[GENERAL_TEXT_CALENDAR_MONTH],
        static_cast<unsigned short>(gpGame->month),
        (*GameText)[GENERAL_TEXT_CALENDAR_WEEK],
        static_cast<unsigned short>(gpGame->week),
        (*GameText)[GENERAL_TEXT_CALENDAR_DAY],
        static_cast<unsigned short>(gpGame->day));
    DayWidget->SetText(gText);
    if (drawRequested)
        Draw(update, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
}

VA(0x00559020, 0xA4)
DC_ADDRESS(0x1210b4, 0x138)
MAC_ADDRESS(0x151c24, 0x110)
OD_ADDRESS(0x63ecc0, 0x10c)
DC_LOC(183, 23)
void TResourceDisplay::Clear()
{
    // Dead in retail (never read; SoD 3.1 /Od 0x7c966c, unconfirmed in Complete):
    // Clear keeps its own copy of Update's resource order even though
    // it blanks the fields. Dreamcast also names both local arrays.
    static const int slot_order[NUM_RESOURCES] = {
        WOOD, MERCURY, ORE, SULFUR, CRYSTAL, GEMS, GOLD
    };
    // Dead in retail (never read; SoD 3.1 /Od 0x63ecc0, unconfirmed in
    // Complete): the watched player's record taken into a local nothing reads
    // (name ours).
    playerData* player = &gpGame->player[giCurWatchPlayer];
    BackgroundWidget->SetPlayerPaletteColors(giCurWatchPlayer);
    for (int i = 0; i < NUM_RESOURCES; ++i)
        ResourceWidgets[i]->SetText("");

    sprintf(gText, "%s: %d, %s: %d, %s: %d",
        (*GameText)[GENERAL_TEXT_CALENDAR_MONTH],
        static_cast<unsigned short>(gpGame->month),
        (*GameText)[GENERAL_TEXT_CALENDAR_WEEK],
        static_cast<unsigned short>(gpGame->week),
        (*GameText)[GENERAL_TEXT_CALENDAR_DAY],
        static_cast<unsigned short>(gpGame->day));
    DayWidget->SetText(gText);
    Draw(true, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
}
