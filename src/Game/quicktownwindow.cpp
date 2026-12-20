#include "text.h"
#include "va.h"
#include "includes.h"

#include <stdio.h>
#include <string>
#include <strstream>

#include "quicktownwindow.h"

#include "adventuremapwindow.h"
#include "armygrp.h"
#include "border.h"
#include "game.h"
#include "iconwdgt.h"
#include "kb.h"
#include "terrain.h"
#include "textwdgt.h"
#include "widget.h"
#include "winmgr.h"

VA(0x00530120, 0x67D)
DC_ADDRESS(0x117e48, 0x570)
MAC_ADDRESS(0x14be1c, 0xa90)
DC_LOC(39, 101)
TQuickTownWindow::TQuickTownWindow(const town* thisTown, TQuickTownWindow::TViewLevel view_level)
    : heroWindow(200, 200, QUICK_VIEW_WIDTH, QUICK_VIEW_HEIGHT,
                 SAVEBACK | DROP_SHADOW)
{
    Widgets.reserve(NWIDGETS);

    bitmapBorder* backgroundBorder = new bitmapBorder(
        0, 0, QUICK_VIEW_WIDTH, QUICK_VIEW_HEIGHT, BACKGROUND_ID,
        "townqvbk.pcx", widget::BITMAP_BORDER);
    backgroundBorder->SetPlayerPaletteColors(
        thisTown->playerOwner != NO_PLAYER
            ? thisTown->playerOwner
            : gpGame->GetLocalPlayerGamePos());
    Widgets.push_back(backgroundBorder);

    Widgets.push_back(new iconWidget(
        12, 13, TOWN_PORTRAIT_WIDTH, TOWN_PORTRAIT_HEIGHT, PORTRAIT_ID, "itpt.def",
        thisTown->GetPortraitFrame(false)));

    Widgets.push_back(new textWidget(
        75, 12, 107, 16, thisTown->cName.c_str(), "smalfont.fnt",
        font::WHITE, NAME_ID, font::LEFT_JUSTIFIED));

    int level;
    // Dead in retail (never read; SoD 3.1 /Od 0x5f5270, confirmed in Complete):
    // The hall icon shows the level. The size name is never displayed.
    std::string town_size_name;
    if (thisTown->HasBuilding(HALL_TOWN_ID, false))
        level = HALL_FRAME_TOWN;
    else if (thisTown->HasBuilding(HALL_CITY_ID, false))
        level = HALL_FRAME_CITY;
    else if (thisTown->HasBuilding(HALL_CAPITOL_ID, false))
        level = HALL_FRAME_CAPITOL;
    else
        level = HALL_FRAME_VILLAGE;
    town_size_name = gTownSizeNames[level];

    if (view_level >= ViewAll) {
        Widgets.push_back(new iconWidget(
            76, 42, 34, 34, HALL_LEVEL_ID, "itmtls.def", level));

        if (thisTown->garrisonHero != eHeroNone) {
            Widgets.push_back(new bitmapBorder(
                158, 86, 22, 30, GARRISON_HERO_ID, "townqkgh.pcx",
                widget::BITMAP_BORDER));
        }

        if (thisTown->HasBuilding(MARKETPLACE_SILO_ID, true)) {
            int* siloIncome = thisTown->get_silo_income();
            // Use resource[0] to scan the income table and keep up to two
            // resources for the silo icons.
            EGameResource resource[1 + SILO_TWO_RESOURCES];
            int resourceCount = 0;
            for (resource[0] = WOOD; resource[0] <= GOLD;
                 resource[0] = static_cast<EGameResource>(resource[0] + 1) /* HOMM3_ENUM_CAST_REVISION_BOUNDARY */) {
                if (siloIncome[resource[0]]) {
                    ++resourceCount;
                    resource[resourceCount] = resource[0];
                }
            }

            if (resourceCount == SILO_TWO_RESOURCES) {
                iconWidget* bonus = new iconWidget(
                    15, 86, 20, 18, RESOURCE_BONUS_ID, "smalres.def",
                    resource[1]);
                Widgets.push_back(bonus);
                bonus = new iconWidget(
                    15, 98, 20, 18, RESOURCE_BONUS_ID, "smalres.def",
                    resource[2]);
                Widgets.push_back(bonus);
            } else if (resourceCount == SILO_ONE_RESOURCE) {
                iconWidget* singleBonus = new iconWidget(
                    15, 92, 22, 18, RESOURCE_BONUS_ID, "smalres.def",
                    resource[1]);
                Widgets.push_back(singleBonus);
            }
        }

        sprintf(gText, "%d", thisTown->get_gold_income(true));
        Widgets.push_back(new textWidget(
            153, 65, 27, 11, gText, "tiny.fnt", font::WHITE,
            GOLD_PER_DAY_ID, font::CENTER_JUSTIFIED));
    }

    if (thisTown->HasBuilding(CASTLE_FORT_ID, false))
        level = FORT_FRAME_FORT;
    else if (thisTown->HasBuilding(CASTLE_CITADEL_ID, false))
        level = FORT_FRAME_CITADEL;
    else if (thisTown->HasBuilding(CASTLE_CASTLE_ID, false))
        level = FORT_FRAME_CASTLE;
    else
        level = FORT_FRAME_NONE;
    Widgets.push_back(new iconWidget(
        114, 42, 34, 34, CASTLE_LEVEL_ID, "itmcls.def", level));

    initialize_army_display(thisTown->get_army(), view_level);
    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, APPEND_PRIORITY);
    }
}

VA(0x005307d0, 0x145)
DC_ADDRESS(0x1183b8, 0x10c)
MAC_ADDRESS(0x14c8ac, 0x234)
OD_ADDRESS(0x5f5c70, 0x194)
DC_LOC(149, 12)
TQuickTownWindow::TQuickTownWindow(const garrison* this_garrison,
                                   TQuickTownWindow::TViewLevel view_level)
    : heroWindow(200, 200, 188, 182,
                 SAVEBACK | DROP_SHADOW)
{
    // The smaller garrison window still uses the full town background.
    Widgets.push_back(new bitmapBorder(
        0, 0, QUICK_VIEW_WIDTH, QUICK_VIEW_HEIGHT, BACKGROUND_ID,
        "townqvbk.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new textWidget(
        77, 13, 110, 24, gQuickViewText[GARRISON], "smalfont.fnt",
        font::WHITE, NAME_ID, font::LEFT_JUSTIFIED));

    initialize_army_display(this_garrison->garrisonArmy, view_level);
    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, APPEND_PRIORITY);
    }
}

VA_COMPGEN(0x005307a0, 0x21, SCALAR_DELETING_DTOR, TQuickTownWindow)

VA(0x00530920, 0x6B)
DC_ADDRESS(0x1184c4, 0xa0)
MAC_ADDRESS(0x14cae0, 0xac)
OD_ADDRESS(0x5f5e70, 0xa8)
DC_LOC(170, 3)
TQuickTownWindow::~TQuickTownWindow()
{
    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it)
        delete *it;
}

VA(0x00530990, 0x303)
DC_ADDRESS(0x118564, 0x22e)
MAC_ADDRESS(0x14cb8c, 0x340)
DC_LOC(177, 73)
void TQuickTownWindow::initialize_army_display(
    const armyGroup& army_group, TQuickTownWindow::TViewLevel view_level)
{
    DATA(0x006823b8) static int army_pos[armyGroup::ARMY_GROUP_SLOT_COUNT][2] = {
        {45, 84}, {81, 84}, {117, 84}, {27, 132},
        {63, 132}, {99, 132}, {135, 132}
    };
    int numArmies = army_group.GetNumArmies();
    if (numArmies > 0 && view_level >= ViewArmyTypes) {
        int slot;
        int displaySlot = 0;
        int widgetId = ARMY_1_SPRITE_ID;
        for (slot = 0; slot < armyGroup::ARMY_GROUP_SLOT_COUNT; ++slot) {
            TCreatureType creature = army_group.armies[slot];
            if (creature == eCreatureNone)
                continue;

            Widgets.push_back(new iconWidget(
                army_pos[displaySlot][0],
                army_pos[displaySlot][1],
                SMALL_STACK_ICON_SIZE, SMALL_STACK_ICON_SIZE, widgetId++,
                "cprsmall.def",
                creature + CREATURE_PORTRAIT_FIRST_FRAME));

            if (view_level >= ViewArmySizes) {
                int count = army_group.numTroops[slot];
                std::ostrstream quantity_text;
                if (view_level >= ViewAll) {
                    if (count < STACK_COUNT_ABBREVIATION_THRESHOLD)
                        quantity_text << count << std::ends;
                    else
                        quantity_text << count / 1000 << "k" << std::ends;

                    Widgets.push_back(new textWidget(
                        army_pos[displaySlot][0],
                        army_pos[displaySlot][1] + SMALL_STACK_COUNT_OFFSET,
                        SMALL_STACK_ICON_SIZE, 13,
                        quantity_text.str(), "tiny.fnt", font::WHITE,
                        NO_WIDGET_ID, font::CENTER_JUSTIFIED));
                } else {
                    quantity_text << armyGroup::GetArmySizeName(
                                      count, ARMY_SIZE_STACK)
                                  << std::ends;
                    Widgets.push_back(new textWidget(
                        army_pos[displaySlot][0],
                        army_pos[displaySlot][1] + SMALL_STACK_COUNT_OFFSET,
                        SMALL_STACK_ICON_SIZE, 13,
                        quantity_text.str(), "tiny.fnt", font::WHITE,
                        widgetId++, font::CENTER_JUSTIFIED));
                }
                quantity_text.freeze(false);
            }
            ++displaySlot;
        }
    }
}

VA(0x00530ca0, 0x84)
DC_ADDRESS(0x118794, 0x64)
MAC_ADDRESS(0x14cecc, 0xe4)
OD_ADDRESS(0x5f63c0, 0x9b)
DC_LOC(254, 4)
void TQuickTownWindow::center(long new_x, long new_y)
{
    x = limit(width / 2, new_x,
              SCREEN_WIDTH - width / 2 - 1) - width / 2;
    y = limit(height / 2, new_y,
              SCREEN_HEIGHT - height / 2 - 1) - height / 2;
}

VA(0x00530d30, 0xD)
DC_ADDRESS(0x1187f8, 0x50)
MAC_ADDRESS(0x14cfb0, 0x2c)
OD_ADDRESS(0x5f6490, 0x22)
DC_LOC(260, 3)
void TQuickTownWindow::QuickWindowWait()
{
    gpWindowManager->DoQuickView(this);
}
