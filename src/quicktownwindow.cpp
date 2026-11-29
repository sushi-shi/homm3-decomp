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

// The shared includes.h limit wrapper passes copies to tLimit before
// center selects an operand address and loads the coordinate.

// Seven compact army slots, consumed only by initialize_army_display.
// Retail's sole reference is 0x5309df and the 56-byte extent closes at the
// next initialized datum (0x6823f0).
DATA(0x006823b8) static int g_quickTownArmyPositions[armyGroup::ARMY_GROUP_SLOT_COUNT][2] = {
    {45, 84}, {81, 84}, {117, 84}, {27, 132},
    {63, 132}, {99, 132}, {135, 132}
};

// E:\gamedcs\quicktownwindow.cpp:39
// DC 0x117fda loads HasBuilding into r11 for all seven hall, silo and fort
// tests. The capitol test is represented by isCapitol's nested call.
VA(0x00530120, 0x67D)
DC_ADDRESS(0x117e48, 0x570)
MAC_ADDRESS(0x14be1c, 0xa90)  // townqvbk/itpt literals + town helpers
TQuickTownWindow::TQuickTownWindow(const town* thisTown, TQuickTownWindow::TViewLevel viewLevel)
    : heroWindow(200, 200, 194, 186,
                 WINDOW_FLAG_SAVE_BACKGROUND | WINDOW_FLAG_SHADOWED)
{
    m_widgets.reserve(NWIDGETS);

    bitmapBorder* background = new bitmapBorder(
        0, 0, 194, 186, BACKGROUND_ID, "townqvbk.pcx", 0x800);
    background->setPlayerPaletteColors(
        thisTown->m_owner != -1
            ? thisTown->m_owner
            : g_game->getLocalPlayerGamePos());
    m_widgets.push_back(background);

    m_widgets.push_back(new iconWidget(
        12, 13, 58, 64, PORTRAIT_ID, "itpt.def",
        thisTown->getPortraitFrame(false), 0, false, 0,
        iconWidget::ICON_STYLE_PLAIN));

    m_widgets.push_back(new textWidget(
        75, 12, 107, 16, thisTown->m_name.c_str(), "smalfont.fnt",
        font::WHITE, NAME_ID, font::LEFT_JUSTIFIED, 0, 8));

    std::string townSizeName;
    int hallLevel;
    if (thisTown->hasBuilding(HALL_TOWN_ID, false))
        hallLevel = 1;
    else if (thisTown->hasBuilding(HALL_CITY_ID, false))
        hallLevel = 2;
    else if (thisTown->isCapitol())
        hallLevel = 3;
    else
        hallLevel = 0;
    townSizeName = g_townSizeNames[hallLevel];

    if (viewLevel >= ViewAll) {
        m_widgets.push_back(new iconWidget(
            76, 42, 34, 34, HALL_LEVEL_ID, "itmtls.def", hallLevel,
            0, false, 0, iconWidget::ICON_STYLE_PLAIN));

        if (thisTown->m_garrisonHeroId != -1) {
            m_widgets.push_back(new bitmapBorder(
                158, 86, 22, 30, GARRISON_HERO_ID, "townqkgh.pcx",
                0x800));
        }

        if (thisTown->hasBuilding(MARKETPLACE_SILO_ID, true)) {
            int* siloIncome = thisTown->getSiloIncome();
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
                iconWidget* firstBonus = new iconWidget(
                    15, 86, 20, 18, RESOURCE_BONUS_ID, "smalres.def",
                    resource[1], 0, false, 0, iconWidget::ICON_STYLE_PLAIN);
                m_widgets.push_back(firstBonus);
                iconWidget* secondBonus = new iconWidget(
                    15, 98, 20, 18, RESOURCE_BONUS_ID, "smalres.def",
                    resource[2], 0, false, 0, iconWidget::ICON_STYLE_PLAIN);
                m_widgets.push_back(secondBonus);
            } else if (resourceCount == SINGLE_RESOURCE_BONUS) {
                iconWidget* singleBonus = new iconWidget(
                    15, 92, 22, 18, RESOURCE_BONUS_ID, "smalres.def",
                    resource[1], 0, false, 0, iconWidget::ICON_STYLE_PLAIN);
                m_widgets.push_back(singleBonus);
            }
        }

        sprintf(g_text, "%d", thisTown->getGoldIncome(true));
        m_widgets.push_back(new textWidget(
            153, 65, 27, 11, g_text, "tiny.fnt", font::WHITE,
            GOLD_PER_DAY_ID, font::CENTER_JUSTIFIED, 0, 8));
    }

    // DC116/118/120 reuses HasBuilding through r11 with ids 7/8/9 and
    // checkIncluded=0.
    int castleLevel;
    if (thisTown->hasBuilding(CASTLE_FORT_ID, false))
        castleLevel = 0;
    else if (thisTown->hasBuilding(CASTLE_CITADEL_ID, false))
        castleLevel = 1;
    else if (thisTown->hasBuilding(CASTLE_CASTLE_ID, false))
        castleLevel = 2;
    else
        castleLevel = 3;
    m_widgets.push_back(new iconWidget(
        114, 42, 34, 34, CASTLE_LEVEL_ID, "itmcls.def", castleLevel,
        0, false, 0, iconWidget::ICON_STYLE_PLAIN));

    initializeArmyDisplay(thisTown->getArmy(), viewLevel);
    for (widget** it = m_widgets.begin(); it != m_widgets.end(); ++it) {
        if (*it)
            addWidget(*it, -1);
    }
}

VA(0x005307d0, 0x145)
DC_ADDRESS(0x1183b8, 0x10c)
MAC_ADDRESS(0x14c8ac, 0x234)
TQuickTownWindow::TQuickTownWindow(const garrison* thisGarrison,
                                   TQuickTownWindow::TViewLevel viewLevel)
    : heroWindow(200, 200, 188, 182,
                 WINDOW_FLAG_SAVE_BACKGROUND | WINDOW_FLAG_SHADOWED)
{
    m_widgets.push_back(new bitmapBorder(
        0, 0, 194, 186, BACKGROUND_ID, "townqvbk.pcx", 0x800));
    m_widgets.push_back(new textWidget(
        77, 13, 110, 24, g_quickViewText[GARRISON], "smalfont.fnt",
        font::WHITE, NAME_ID, font::LEFT_JUSTIFIED, 0, 8));

    initializeArmyDisplay(thisGarrison->m_garrisonArmy, viewLevel);
    for (widget** it = m_widgets.begin(); it != m_widgets.end(); ++it) {
        if (*it)
            addWidget(*it, -1);
    }
}

VA_COMPGEN(0x005307a0, 0x21, SCALAR_DELETING_DTOR, TQuickTownWindow)

VA(0x00530920, 0x6B)
DC_ADDRESS(0x1184c4, 0xa0)
MAC_ADDRESS(0x14cae0, 0xac)
TQuickTownWindow::~TQuickTownWindow()
{
    for (widget** it = m_widgets.begin(); it != m_widgets.end(); ++it) {
        if (*it)
            delete *it;
    }
}

// The quantities use "tiny.fnt". Mac formats decimal quantities into a
// stack buffer and appends "k"; Complete instead uses ostrstream
// integer/string insertion, including its owning lifetime.
VA(0x00530990, 0x303)
DC_ADDRESS(0x118564, 0x22e)
MAC_ADDRESS(0x14cb8c, 0x340)
void TQuickTownWindow::initializeArmyDisplay(
    const armyGroup& currentArmyGroup, TQuickTownWindow::TViewLevel viewLevel)
{
    int numArmies = currentArmyGroup.getNumArmies();
    if (numArmies <= 0 || viewLevel < ViewArmyTypes)
        return;

    int widgetId = ARMY_1_SPRITE_ID;
    int displaySlot = 0;
    for (int slot = 0; slot < armyGroup::ARMY_GROUP_SLOT_COUNT; ++slot) {
        int creature = currentArmyGroup.m_armies[slot];
        if (creature == CREATURE_NONE)
            continue;

        m_widgets.push_back(new iconWidget(
            g_quickTownArmyPositions[displaySlot][0],
            g_quickTownArmyPositions[displaySlot][1], 32, 32, widgetId++,
            "cprsmall.def", creature + 2, 0, false, 0,
            iconWidget::ICON_STYLE_PLAIN));

        if (viewLevel >= ViewArmySizes) {
            int count = currentArmyGroup.m_numTroops[slot];
            std::ostrstream quantityText;
            if (viewLevel >= ViewAll) {
                if (count < 10000)
                    quantityText << count << std::ends;
                else
                    quantityText << count / 1000 << "k" << std::ends;

                m_widgets.push_back(new textWidget(
                    g_quickTownArmyPositions[displaySlot][0],
                    g_quickTownArmyPositions[displaySlot][1] + 34, 32, 13,
                    quantityText.str(), "tiny.fnt", font::WHITE, -1,
                    font::CENTER_JUSTIFIED, 0, 8));
            } else {
                quantityText << armyGroup::getArmySizeName(count, 0)
                              << std::ends;
                m_widgets.push_back(new textWidget(
                    g_quickTownArmyPositions[displaySlot][0],
                    g_quickTownArmyPositions[displaySlot][1] + 34, 32, 13,
                    quantityText.str(), "tiny.fnt", font::WHITE,
                    widgetId++, font::CENTER_JUSTIFIED, 0, 8));
            }
            quantityText.freeze(false);
        }
        ++displaySlot;
    }
}

VA(0x00530ca0, 0x84)
DC_ADDRESS(0x118794, 0x64)
MAC_ADDRESS(0x14cecc, 0xe4)
void TQuickTownWindow::center(long newX, long newY)
{
    m_x = limit(m_width / 2, newX,
              WINDOW_SCREEN_WIDTH - m_width / 2 - 1) - m_width / 2;
    m_y = limit(m_height / 2, newY,
              WINDOW_SCREEN_HEIGHT - m_height / 2 - 1) - m_height / 2;
}

VA(0x00530d30, 0xD)
DC_ADDRESS(0x1187f8, 0x50)
MAC_ADDRESS(0x14cfb0, 0x2c)
void TQuickTownWindow::quickWindowWait()
{
    g_windowManager->doQuickView(this);
}

// E:\gamedcs\quicktownwindow.cpp:139
