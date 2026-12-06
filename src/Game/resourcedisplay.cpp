#include <stdio.h>

#include "resourcedisplay.h"

#include "border.h"
#include "exec.h"
#include "game.h"
#include "kb.h"
#include "terrain.h"
#include "textwdgt.h"
#include "town.h"
#include "window.h"

// `isSmall(is_small)` is a real member initializer.
TResourceDisplay::TResourceDisplay(heroWindow* parent, bool is_small)
    : IsSmall(is_small)
{
    if (IsSmall) {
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
    int spacing;
    int borderWidth;
    if (is_small) {
        textX = 29;
        spacing = 76;
        borderWidth = 26;
    } else {
        textX = 37;
        spacing = 84;
        borderWidth = 30;
    }

    int textId = WOOD_ID;
    int borderId = WOOD_ICON_ID;
    for (int i = 0; i < NUM_RESOURCES; ++i) {
        ResourceWidgets[i] = new textWidget(
            textX, 3, 50, 18, NULL, "smalfont.fnt", font::WHITE,
            textId, font::LEFT_JUSTIFIED, 0, 8);
        AddWidget(ResourceWidgets[i], -1);
        ResourceIconWidgets[i] = new border(
            textX - borderWidth, 3, borderWidth, 18,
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

void TResourceDisplay::Update(bool drawRequested, bool update)
{
    // Maps display slots onto playerData::resources.
    static const int slot_order[NUM_RESOURCES] = {
        WOOD, MERCURY, ORE, SULFUR, CRYSTAL, GEMS, GOLD
    };
    int playerPos = giCurWatchPlayer;
    playerData& player = gpGame->player[playerPos];
    BackgroundWidget->SetPlayerPaletteColors(playerPos);
    for (int i = 0; i < NUM_RESOURCES; ++i) {
        sprintf(gText, "%d", player.resources[slot_order[i]]);
        ResourceWidgets[i]->SetText(gText);
    }

    const TTextResource* labels = GameText;
    sprintf(gText, "%s: %d, %s: %d, %s: %d",
        (*labels)[GENERAL_TEXT_CALENDAR_MONTH],
        static_cast<unsigned short>(gpGame->month),
        (*labels)[GENERAL_TEXT_CALENDAR_WEEK],
        static_cast<unsigned short>(gpGame->week),
        (*labels)[GENERAL_TEXT_CALENDAR_DAY],
        static_cast<unsigned short>(gpGame->day));
    DayWidget->SetText(gText);
    if (drawRequested)
        Draw(update, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
}

void TResourceDisplay::Clear()
{
    BackgroundWidget->SetPlayerPaletteColors(giCurWatchPlayer);
    for (int i = 0; i < NUM_RESOURCES; ++i)
        ResourceWidgets[i]->SetText("");

    const TTextResource* labels = GameText;
    sprintf(gText, "%s: %d, %s: %d, %s: %d",
        (*labels)[GENERAL_TEXT_CALENDAR_MONTH],
        static_cast<unsigned short>(gpGame->month),
        (*labels)[GENERAL_TEXT_CALENDAR_WEEK],
        static_cast<unsigned short>(gpGame->week),
        (*labels)[GENERAL_TEXT_CALENDAR_DAY],
        static_cast<unsigned short>(gpGame->day));
    DayWidget->SetText(gText);
    Draw(true, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
}
