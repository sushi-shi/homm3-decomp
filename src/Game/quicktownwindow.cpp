#include "text.h"
#include "includes.h"

#include <stdio.h>
#include <sstream>
#include <string>

#include "quicktownwindow.h"

#include "adventuremapwindow.h"
#include "armygrp.h"
#include "border.h"
#include "game.h"
#include "iconwdgt.h"
#include "kb.h"
#include "hdoptions.h"
#include "resourcemanager.h"
#include "screengeometry.h"
#include "terrain.h"
#include "textwdgt.h"
#include "widget.h"
#include "winmgr.h"
#include "era.h"
#include "era_help.h"
#include "era_repairs.h"
#include "era_town_marks.h"

TQuickTownWindow::TQuickTownWindow(const town* thisTown, TQuickTownWindow::TViewLevel view_level)
    : heroWindow(200, 200, QUICK_VIEW_WIDTH, QUICK_VIEW_HEIGHT,
                 SAVEBACK | DROP_SHADOW)
{
    Era::helpAboutTown(this, thisTown->townType);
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
        75, 12, 107, 16, thisTown->get_name(), "smalfont.fnt",
        font::WHITE, NAME_ID, font::LEFT_JUSTIFIED));

    i32 level;
    // Never read.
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
            i32* siloIncome = thisTown->get_silo_income();
            // Use resource[0] to scan the income table and keep up to two
            // resources for the silo icons.
            EGameResource resource[1 + SILO_TWO_RESOURCES];
            i32 resourceCount = 0;
            for (resource[0] = WOOD; resource[0] <= GOLD;
                 resource[0] = static_cast<EGameResource>(resource[0] + 1)) {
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
    if (view_level >= ViewAll)
        Era::markPicture(Widgets, NAME_ID, 12, 13, thisTown->id);
    FrameQuickView(*this, Widgets, thisTown->playerOwner != NO_PLAYER
        ? thisTown->playerOwner : gpGame->GetLocalPlayerGamePos());
    for (std::vector<widget*>::iterator it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, APPEND_PRIORITY);
    }
}

TQuickTownWindow::TQuickTownWindow(const garrison* this_garrison,
                                   TQuickTownWindow::TViewLevel view_level)
    : heroWindow(200, 200, 188, 182,
                 SAVEBACK | DROP_SHADOW)
{
    Era::helpAboutTown(this);
    // The HD edition gives the garrison its own wider picture, in the
    // owner's colours, with the stacks in one row under a centred title.
    const bool oneRow = gHDOptions.active && kHDFixCosmetic
        && ResourceManager::FindOverrideFile("GARRIPOP.bmp");
    if (oneRow) {
        const i32 owner = this_garrison->playerOwner;
        width = GARRISON_VIEW_WIDTH;
        height = GARRISON_VIEW_HEIGHT;
        bitmapBorder* background = new bitmapBorder(
            0, 0, width, height, BACKGROUND_ID, "garripop.pcx",
            widget::BITMAP_BORDER);
        background->SetPlayerPaletteColors(owner >= 0 && owner < kNumPlayers
            ? owner : gpGame->GetLocalPlayerGamePos());
        Widgets.push_back(background);
        Widgets.push_back(new textWidget(
            94, 24, 110, 24, gQuickViewText[GARRISON], "smalfont.fnt",
            font::WHITE, NAME_ID,
            font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED));
    } else {
        // The smaller garrison window still uses the full town background.
        Widgets.push_back(new bitmapBorder(
            0, 0, QUICK_VIEW_WIDTH, QUICK_VIEW_HEIGHT, BACKGROUND_ID,
            "townqvbk.pcx", widget::BITMAP_BORDER));
        Widgets.push_back(new textWidget(
            77, 13, 110, 24, gQuickViewText[GARRISON], "smalfont.fnt",
            font::WHITE, NAME_ID, font::LEFT_JUSTIFIED));
    }

    initialize_army_display(this_garrison->garrisonArmy, view_level, oneRow);
    for (std::vector<widget*>::iterator it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, APPEND_PRIORITY);
    }
}

TQuickTownWindow::~TQuickTownWindow()
{
    Era::helpAboutTown(NULL);
    for (std::vector<widget*>::iterator it = Widgets.begin(); it != Widgets.end(); ++it)
        delete *it;
}

void TQuickTownWindow::initialize_army_display(
    const armyGroup& army_group, TQuickTownWindow::TViewLevel view_level,
    bool oneRow)
{
    static i32 two_rows[armyGroup::ARMY_GROUP_SLOT_COUNT][2] = {
        {45, 84}, {81, 84}, {117, 84}, {27, 132},
        {63, 132}, {99, 132}, {135, 132}
    };
    static i32 one_row[armyGroup::ARMY_GROUP_SLOT_COUNT][2] = {
        {22, 58}, {58, 58}, {94, 58}, {130, 58},
        {166, 58}, {202, 58}, {238, 58}
    };
    i32 (*army_pos)[2] = oneRow ? one_row : two_rows;
    i32 numArmies = army_group.GetNumArmies();
    if (numArmies > 0 && view_level >= ViewArmyTypes) {
        i32 slot;
        i32 displaySlot = 0;
        i32 widgetId = ARMY_1_SPRITE_ID;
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
                i32 count = army_group.numTroops[slot];
                std::ostringstream quantity_text;
                if (view_level >= ViewAll) {
                    if (count < STACK_COUNT_ABBREVIATION_THRESHOLD)
                        quantity_text << count;
                    else if (Era::plugins())
                        quantity_text << Era::shortCount(count).c_str();
                    else
                        quantity_text << count / 1000 << "k";

                    Widgets.push_back(new textWidget(
                        army_pos[displaySlot][0],
                        army_pos[displaySlot][1] + SMALL_STACK_COUNT_OFFSET,
                        SMALL_STACK_ICON_SIZE, 13,
                        quantity_text.str().c_str(), "tiny.fnt", font::WHITE,
                        NO_WIDGET_ID, font::CENTER_JUSTIFIED));
                } else {
                    quantity_text << armyGroup::GetArmySizeName(
                                      count, ARMY_SIZE_STACK);
                    Widgets.push_back(new textWidget(
                        army_pos[displaySlot][0],
                        army_pos[displaySlot][1] + SMALL_STACK_COUNT_OFFSET,
                        Era::plugins() ? 34 : SMALL_STACK_ICON_SIZE, 13,
                        quantity_text.str().c_str(), "tiny.fnt", font::WHITE,
                        widgetId++, font::CENTER_JUSTIFIED));
                }
            }
            ++displaySlot;
        }
    }
}

void TQuickTownWindow::center(i32 new_x, i32 new_y)
{
    x = limit(width / 2, new_x,
              gScreen.width - width / 2 - 1) - width / 2;
    y = limit(height / 2, new_y,
              gScreen.height - height / 2 - 1) - height / 2;
}

void TQuickTownWindow::QuickWindowWait()
{
    gpWindowManager->DoQuickView(this);
}

bool FrameQuickView(heroWindow& window, std::vector<widget*>& widgets,
                    i32 player)
{
    if (!gHDOptions.active || !kHDFixCosmetic
        || !ResourceManager::FindOverrideFile("HD_QVBK.bmp"))
        return false;
    const i32 frameWidth = 204;
    const i32 frameHeight = 198;
    for (std::vector<widget*>::iterator it = widgets.begin(); it != widgets.end(); ++it) {
        (*it)->x += QUICK_VIEW_FRAME_OFFSET;
        (*it)->y += QUICK_VIEW_FRAME_OFFSET;
    }
    bitmapBorder* frame = new bitmapBorder(0, 0, frameWidth, frameHeight,
        QUICK_VIEW_FRAME_ID, "HD_QVBK.pcx", widget::BITMAP_BORDER);
    frame->SetPlayerPaletteColors(player);
    widgets.insert(widgets.begin(), frame);
    window.width = frameWidth;
    window.height = frameHeight;
    return true;
}
