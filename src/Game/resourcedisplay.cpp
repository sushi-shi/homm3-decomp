#include "messages.h"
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

// Each icon is part of the background. A transparent border beside the
// amount receives clicks for that resource. The date follows all seven.
TResourceDisplay::TResourceDisplay(heroWindow* parent, bool is_small)
    : IsSmall(is_small)
{
    if (IsSmall) {
        initialize(7, 575, 738, 22, parent);
    } else {
        initialize(3, 575, 794, 22, parent);
    }
    if (IsSmall) {
        BackgroundWidget = new bitmapBorder(
            0, 0, 738, 22, BACKGROUND_ID, "kresbar.pcx", widget::BITMAP_BORDER);
    } else {
        BackgroundWidget = new bitmapBorder(
            0, 0, 794, 22, BACKGROUND_ID, "aresbar.pcx", widget::BITMAP_BORDER);
    }

    BackgroundWidget->SetPlayerPaletteColors(
        gpGame->GetLocalPlayerGamePos());
    AddWidget(BackgroundWidget, APPEND_PRIORITY);

    i32 textX;
    i32 textY;
    i32 spacing;
    i32 textWidth;
    i32 textHeight;
    i32 borderWidth;
    if (IsSmall) {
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

    i32 textId = WOOD_ID;
    i32 borderId = WOOD_ICON_ID;
    for (i32 i = 0; i < NUM_RESOURCES; ++i) {
        ResourceWidgets[i] = new textWidget(
            textX, textY, textWidth, textHeight, NULL, "smalfont.fnt", font::WHITE,
            textId, font::LEFT_JUSTIFIED);
        AddWidget(ResourceWidgets[i], APPEND_PRIORITY);
        ResourceIconWidgets[i] = new border(
            textX - borderWidth, textY, borderWidth, textHeight,
            borderId, widget::BORDER);
        AddWidget(ResourceIconWidgets[i], APPEND_PRIORITY);
        textX += spacing;
        ++textId;
        ++borderId;
    }

    if (IsSmall) {
        DayWidget = new textWidget(
            555, 3, 178, 18, NULL, "smalfont.fnt", font::WHITE,
            DAY_ID, font::CENTER_JUSTIFIED);
    } else {
        DayWidget = new textWidget(
            607, 3, 180, 18, NULL, "smalfont.fnt", font::WHITE,
            DAY_ID, font::CENTER_JUSTIFIED);
    }
    AddWidget(DayWidget, APPEND_PRIORITY);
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
}

// Show the watched player's resources, even when the local player differs.
void TResourceDisplay::Update(bool draw, bool update)
{
    utf8::Text text;
    // Map display positions to the player's resource indices.
    static const i32 slot_order[NUM_RESOURCES] = {
        WOOD, MERCURY, ORE, SULFUR, CRYSTAL, GEMS, GOLD
    };
    playerData& player = gpGame->player[giCurWatchPlayer];
    BackgroundWidget->SetPlayerPaletteColors(giCurWatchPlayer);
    for (i32 i = 0; i < NUM_RESOURCES; ++i) {
        text = utf8::Text::number(player.resources[slot_order[i]]);
        ResourceWidgets[i]->SetText(text);
    }

    text = language::FormatText("%s: %d, %s: %d, %s: %d",
        (*GameText)[GENERAL_TEXT_CALENDAR_MONTH],
        static_cast<u16>(gpGame->month),
        (*GameText)[GENERAL_TEXT_CALENDAR_WEEK],
        static_cast<u16>(gpGame->week),
        (*GameText)[GENERAL_TEXT_CALENDAR_DAY],
        static_cast<u16>(gpGame->day));
    DayWidget->SetText(text);
    if (draw)
        Draw(update, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
}

void TResourceDisplay::Clear()
{
    BackgroundWidget->SetPlayerPaletteColors(giCurWatchPlayer);
    for (i32 i = 0; i < NUM_RESOURCES; ++i)
        ResourceWidgets[i]->SetText("");

    utf8::Text text = language::FormatText("%s: %d, %s: %d, %s: %d",
        (*GameText)[GENERAL_TEXT_CALENDAR_MONTH],
        static_cast<u16>(gpGame->month),
        (*GameText)[GENERAL_TEXT_CALENDAR_WEEK],
        static_cast<u16>(gpGame->week),
        (*GameText)[GENERAL_TEXT_CALENDAR_DAY],
        static_cast<u16>(gpGame->day));
    DayWidget->SetText(text);
    Draw(true, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
}
