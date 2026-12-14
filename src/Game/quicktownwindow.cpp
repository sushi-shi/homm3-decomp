#include "text.h"
#include "va.h"
#include "includes.h"

#include <stdio.h>
#include <string>
#include <strstream>

#include "quicktownwindow.h"

#include "armygrp.h"
#include "border.h"
#include "game.h"
#include "iconwdgt.h"
#include "kb.h"
#include "terrain.h"
#include "textwdgt.h"
#include "widget.h"
#include "winmgr.h"

// The shared includes.h limit wrapper passes copies to t_limit before
// center selects an operand address and loads the coordinate.

// DC 0x117fda loads HasBuilding into r11 for all seven hall, silo and fort
// tests. The capitol test is represented by IsCapitol's nested call.
VA(0x00530120, 0x67D)
DC_ADDRESS(0x117e48, 0x570)
MAC_ADDRESS(0x14be1c, 0xa90)  // townqvbk/itpt literals + town helpers
DC_LOC(39, 101)
TQuickTownWindow::TQuickTownWindow(const town* thisTown, TQuickTownWindow::TViewLevel view_level)
    : heroWindow(200, 200, 194, 186,
                 SAVEBACK | DROP_SHADOW)
{
    Widgets.reserve(NWIDGETS);

    bitmapBorder* backgroundBorder = new bitmapBorder(
        0, 0, 194, 186, BACKGROUND_ID, "townqvbk.pcx", 0x800);
    backgroundBorder->SetPlayerPaletteColors(
        thisTown->playerOwner != -1
            ? thisTown->playerOwner
            : gpGame->GetLocalPlayerGamePos());
    Widgets.push_back(backgroundBorder);

    Widgets.push_back(new iconWidget(
        12, 13, 58, 64, PORTRAIT_ID, "itpt.def",
        thisTown->GetPortraitFrame(false), 0, false, 0,
        iconWidget::ICON_STYLE_PLAIN));

    Widgets.push_back(new textWidget(
        75, 12, 107, 16, thisTown->cName.c_str(), "smalfont.fnt",
        font::WHITE, NAME_ID, font::LEFT_JUSTIFIED, 0, 8));

    int level;
    std::string town_size_name;
    if (thisTown->HasBuilding(HALL_TOWN_ID, false))
        level = 1;
    else if (thisTown->HasBuilding(HALL_CITY_ID, false))
        level = 2;
    else if (thisTown->HasBuilding(HALL_CAPITOL_ID, false))
        level = 3;
    else
        level = 0;
    town_size_name = gTownSizeNames[level];

    if (view_level >= ViewAll) {
        Widgets.push_back(new iconWidget(
            76, 42, 34, 34, HALL_LEVEL_ID, "itmtls.def", level,
            0, false, 0, iconWidget::ICON_STYLE_PLAIN));

        if (thisTown->garrisonHero != -1) {
            Widgets.push_back(new bitmapBorder(
                158, 86, 22, 30, GARRISON_HERO_ID, "townqkgh.pcx",
                0x800));
        }

        if (thisTown->HasBuilding(MARKETPLACE_SILO_ID, true)) {
            int* siloIncome = thisTown->get_silo_income();
            // DC resource is sp+0x5c, the loop counter slot: DC85
            // increments count, DC86 stores through resource[count] and
            // DC88 reloads resource[0], so the loop counter is part of the
            // declared array, not a separate local below it. Its enum
            // ordinal advance needs the explicit standard-C++ cast.
            EGameResource resource[3];
            int resourceCount = 0;
            for (resource[0] = WOOD; resource[0] <= GOLD;
                 resource[0] = static_cast<EGameResource>(resource[0] + 1) /* HOMM3_ENUM_CAST_REVISION_BOUNDARY */) {
                if (siloIncome[resource[0]]) {
                    ++resourceCount;
                    resource[resourceCount] = resource[0];
                }
            }

            // DC94/95, 97/98 and 104/105 separate each allocation from its
            // push_back.
            if (resourceCount == DOUBLE_RESOURCE_BONUS) {
                iconWidget* bonus = new iconWidget(
                    15, 86, 20, 18, RESOURCE_BONUS_ID, "smalres.def",
                    resource[1], 0, false, 0, iconWidget::ICON_STYLE_PLAIN);
                Widgets.push_back(bonus);
                bonus = new iconWidget(
                    15, 98, 20, 18, RESOURCE_BONUS_ID, "smalres.def",
                    resource[2], 0, false, 0, iconWidget::ICON_STYLE_PLAIN);
                Widgets.push_back(bonus);
            } else if (resourceCount == SINGLE_RESOURCE_BONUS) {
                iconWidget* singleBonus = new iconWidget(
                    15, 92, 22, 18, RESOURCE_BONUS_ID, "smalres.def",
                    resource[1], 0, false, 0, iconWidget::ICON_STYLE_PLAIN);
                Widgets.push_back(singleBonus);
            }
        }

        sprintf(gText, "%d", thisTown->get_gold_income(true));
        Widgets.push_back(new textWidget(
            153, 65, 27, 11, gText, "tiny.fnt", font::WHITE,
            GOLD_PER_DAY_ID, font::CENTER_JUSTIFIED, 0, 8));
    }

    // DC116/118/120 reuses HasBuilding through r11 with ids 7/8/9 and
    // check_included=0.
    if (thisTown->HasBuilding(CASTLE_FORT_ID, false))
        level = 0;
    else if (thisTown->HasBuilding(CASTLE_CITADEL_ID, false))
        level = 1;
    else if (thisTown->HasBuilding(CASTLE_CASTLE_ID, false))
        level = 2;
    else
        level = 3;
    Widgets.push_back(new iconWidget(
        114, 42, 34, 34, CASTLE_LEVEL_ID, "itmcls.def", level,
        0, false, 0, iconWidget::ICON_STYLE_PLAIN));

    initialize_army_display(thisTown->get_army(), view_level);
    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, -1);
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
    Widgets.push_back(new bitmapBorder(
        0, 0, 194, 186, BACKGROUND_ID, "townqvbk.pcx", 0x800));
    Widgets.push_back(new textWidget(
        77, 13, 110, 24, gQuickViewText[GARRISON], "smalfont.fnt",
        font::WHITE, NAME_ID, font::LEFT_JUSTIFIED, 0, 8));

    initialize_army_display(this_garrison->garrisonArmy, view_level);
    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, -1);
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

// The quantities use "tiny.fnt". Mac formats decimal quantities into a
// stack buffer and appends "k"; Complete instead uses ostrstream
// integer/string insertion, including its owning lifetime.
VA(0x00530990, 0x303)
DC_ADDRESS(0x118564, 0x22e)
MAC_ADDRESS(0x14cb8c, 0x340)
DC_LOC(177, 73)
void TQuickTownWindow::initialize_army_display(
    const armyGroup& army_group, TQuickTownWindow::TViewLevel view_level)
{
    // Seven compact army slots (Dreamcast's local static army_pos).
    // Retail's sole reference is 0x5309df and the 56-byte extent closes at the
    // next initialized datum (0x6823f0).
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
                army_pos[displaySlot][1], 32, 32, widgetId++,
                "cprsmall.def", creature + 2, 0, false, 0,
                iconWidget::ICON_STYLE_PLAIN));

            if (view_level >= ViewArmySizes) {
                int count = army_group.numTroops[slot];
                std::ostrstream quantity_text;
                if (view_level >= ViewAll) {
                    if (count < 10000)
                        quantity_text << count << std::ends;
                    else
                        quantity_text << count / 1000 << "k" << std::ends;

                    Widgets.push_back(new textWidget(
                        army_pos[displaySlot][0],
                        army_pos[displaySlot][1] + 34, 32, 13,
                        quantity_text.str(), "tiny.fnt", font::WHITE, -1,
                        font::CENTER_JUSTIFIED, 0, 8));
                } else {
                    quantity_text << armyGroup::GetArmySizeName(count, 0)
                                  << std::ends;
                    Widgets.push_back(new textWidget(
                        army_pos[displaySlot][0],
                        army_pos[displaySlot][1] + 34, 32, 13,
                        quantity_text.str(), "tiny.fnt", font::WHITE,
                        widgetId++, font::CENTER_JUSTIFIED, 0, 8));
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
              WINDOW_SCREEN_WIDTH - width / 2 - 1) - width / 2;
    y = limit(height / 2, new_y,
              WINDOW_SCREEN_HEIGHT - height / 2 - 1) - height / 2;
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

// E:\gamedcs\quicktownwindow.cpp:139
