#include "va.h"
#include "includes.h"

#include <stdio.h>
#include <string>
#include <strstream>
#include "platform.h"

#include "quickherowindow.h"

#include "armygrp.h"
#include "border.h"
#include "game.h"
#include "hero.h"
#include "iconwdgt.h"
#include "kb.h"
#include "misc.h"
#include "terrain.h"
#include "textwdgt.h"
#include "widget.h"
#include "winmgr.h"

// DC includes.h:134 supplies the shared limit wrapper called at both
// morale/luck sites; homm3_limit.h owns the integer reference selector.

// DC static skill_loc (type 0x1ae5): const POINT[4].
DATA(0x00640688) static const POINT g_skillLoc[kNumPrimarySkills] = {
    {74, 62}, {101, 62}, {129, 62}, {157, 62}
};

// DC static army_pos (type 0x3fa2): int[7][2].
DATA(0x00682378) static int g_armyPos[armyGroup::ARMY_GROUP_SLOT_COUNT][2] = {
    {45, 84}, {81, 84}, {117, 84}, {27, 132},
    {63, 132}, {99, 132}, {135, 132}
};

// Dreamcast locates the disguise scans in this constructor at
// lines 94..129 and proves the separate primary-skill widget id, limit/tLimit
// calls, and widget push_back operations. Complete replaces quantity_text's
// 100-byte sprintf buffer with an owning ostrstream; the per-arm textWidget
// constructions and freeze(false) follow retail's EH lifetimes.
// Mac also uses a stack buffer: decimal formatting at 0x14b1c8/0x14b1e8,
// suffix append at 0x14b1f4 and size-name copy at 0x14b2e4. Complete's
// retained stream insertions at 0x52f1db/0x52f1ff/0x52f205/0x52f295
// establish the different Windows implementation.

// The expert owner belongs inside the scan (Mac 0x14b010). The primary-stat
// loop's floor test rides the coordinate cursor through
// hero::getPrimarySkill's branch-form floor.
VA(0x0052ead0, 0x8C8)
DC_ADDRESS(0x1170bc, 0x6f8)
MAC_ADDRESS(0x14a820, 0xc04)  // heroqvbk.pcx + vtable/allocation block
TQuickHeroWindow::TQuickHeroWindow(hero* thisHero, TViewLevel viewLevel)
    : heroWindow(200, 200, 194, 186,
                 WINDOW_FLAG_SAVE_BACKGROUND | WINDOW_FLAG_SHADOWED)
{
    std::vector<widget*>& widgets = Widgets;
    widgets.reserve(NWIDGETS);

    bitmapBorder* backgroundBorder = new bitmapBorder(
        0, 0, 194, 186, BACKGROUND_ID, "heroqvbk.pcx", 0x800);
    // Mac retains a call in each branch at 0:0x14a8d4 and 0:0x14a8ec.
    if (thisHero->playerOwner >= 0)
        backgroundBorder->setPlayerPaletteColors(thisHero->playerOwner);
    else
        backgroundBorder->setPlayerPaletteColors(gpGame->getLocalPlayerGamePos());
    widgets.push_back(backgroundBorder);

    widgets.push_back(new bitmapBorder(
        12, 13, 58, 64, PORTRAIT_ID,
        akHeroTraits[thisHero->portrait].m_large_portrait_name, 0x800));

    widgets.push_back(new textWidget(
        75, 13, 107, 17, thisHero->name, "smalfont.fnt", font::WHITE,
        NAME_ID, font::LEFT_JUSTIFIED, 0, 8));

    if (viewLevel >= ViewAll) {
        int widgetId = PRIMARY_SKILL_1_ID;
        for (int stat = 0; stat < kNumPrimarySkills; ++stat) {
            sprintf(gText, "%d", thisHero->getPrimarySkill(stat));
            widgets.push_back(new textWidget(
                g_skillLoc[stat].x,
                g_skillLoc[stat].y,
                23, 16, gText, "smalfont.fnt", font::WHITE,
                widgetId, font::CENTER_JUSTIFIED, 0, 8));
            ++widgetId;
        }

        widgets.push_back(new textWidget(
            154, 104, 27, 13,
            formatString("%d", thisHero->mana).c_str(), "tiny.fnt",
            font::WHITE, MANA_ID, font::CENTER_JUSTIFIED, 0, 8));

        int morale = limit(
            -3, thisHero->getMorale(NULL, false, true), 3);
        widgets.push_back(new iconWidget(
            14, 86, 22, 12, MORALE_ID, "imrl22.def", morale + 3,
            0, false, 0, iconWidget::ICON_STYLE_PLAIN));

        int luck = limit(
            -3, thisHero->getLuck(NULL, false, true), 3);
        widgets.push_back(new iconWidget(
            14, 103, 22, 12, LUCK_ID, "ilck22.def", luck + 3,
            0, false, 0, iconWidget::ICON_STYLE_PLAIN));
    }

    if (viewLevel >= ViewSome && thisHero->heroArmy.getNumArmies() > 0) {
        TCreatureType disguiseCreature = eCreatureNone;
        if (thisHero->disguiseLevel != TQuickHeroWindow::DisguiseInvalid &&
            thisHero->disguiseLevel <= TQuickHeroWindow::DisguiseAdvanced) {
            // Native armyGroup record 0x1a9d owns TCreatureType[7]
            // (array 0x1bf7); both disguise and display scans read that view.
            const TCreatureType* currentArmy = thisHero->heroArmy.m_armyTypes;
            for (int slot = 0; slot < armyGroup::ARMY_GROUP_SLOT_COUNT;
                 ++slot, ++currentArmy) {
                TCreatureType creature = *currentArmy;
                // Retail compares the slot ordinal, not the creature loaded just
                // above.  Preserve that byte-proven source-level wart.
                if (slot != eCreatureNone &&
                    (disguiseCreature == eCreatureNone ||
                     akCreatureTypeTraits[creature].AI_value >
                         akCreatureTypeTraits[disguiseCreature].AI_value))
                    disguiseCreature = creature;
            }
        } else if (thisHero->disguiseLevel == TQuickHeroWindow::DisguiseExpert) {
            int creature = gpGame->getGameVersion() ? kNumCreatureTypes : 118;
            while (creature--) {
                int owner = thisHero->playerOwner;
                int townType = gpGame->getAlignment(creature);

                int alignment = owner >= 0
                    ? gpGame->m_setup.m_alignment[owner]
                    : -1;
                if (townType == alignment &&
                    (disguiseCreature == eCreatureNone ||
                     akCreatureTypeTraits[creature].AI_value >
                         akCreatureTypeTraits[disguiseCreature].AI_value))
                    disguiseCreature = static_cast<TCreatureType>(creature); /* HOMM3_ENUM_CAST_REVISION_BOUNDARY */
            }
        }

        int widgetId = ARMY_1_SPRITE_ID;
        // DC lines 144/159/163 index the army and its packed army_pos
        // display separately. Do not recover armies by indexing backwards
        // out of the neighboring numTroops member.
        int displaySlot = 0;
        for (int slot = 0; slot < armyGroup::ARMY_GROUP_SLOT_COUNT; ++slot) {
            TCreatureType creature = thisHero->heroArmy.m_armyTypes[slot];
            if (creature == eCreatureNone)
                continue;
            if (disguiseCreature != eCreatureNone)
                creature = disguiseCreature;

            widgets.push_back(new iconWidget(
                g_armyPos[displaySlot][0],
                g_armyPos[displaySlot][1], 32, 32, widgetId++,
                "cprsmall.def", creature + 2, 0, false, 0,
                iconWidget::ICON_STYLE_PLAIN));

            int count;
            if (thisHero->disguiseLevel >= DisguiseAdvanced)
                count = 0;
            else
                count = thisHero->heroArmy.m_numTroops[slot];
            std::ostrstream quantityText;
            if (viewLevel >= ViewAll) {
                if (count < 10000)
                    quantityText << count << std::ends;
                else
                    quantityText << count / 1000 << "k" << std::ends;

                widgets.push_back(new textWidget(
                    g_armyPos[displaySlot][0],
                    g_armyPos[displaySlot][1] + 34, 32, 11,
                    quantityText.str(), "tiny.fnt", font::WHITE,
                    widgetId++, font::CENTER_JUSTIFIED, 0, 8));
            } else {
                quantityText << armyGroup::getArmySizeName(count, 0)
                              << std::ends;
                widgets.push_back(new textWidget(
                    g_armyPos[displaySlot][0],
                    g_armyPos[displaySlot][1] + 34, 32, 11,
                    quantityText.str(), "tiny.fnt", font::WHITE,
                    widgetId++, font::CENTER_JUSTIFIED, 0, 8));
            }
            quantityText.freeze(false);
            ++displaySlot;
        }
    }

    for (widget** it = widgets.begin(); it != widgets.end(); ++it) {
        if (*it)
            addWidget(*it, -1);
    }
}

VA_COMPGEN(0x0052f3a0, 0x21, SCALAR_DELETING_DTOR, TQuickHeroWindow)

VA(0x0052f3d0, 0x6B)
DC_ADDRESS(0x1177b4, 0x62)
MAC_ADDRESS(0x14b424, 0xac)
TQuickHeroWindow::~TQuickHeroWindow()
{
    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            delete *it;
    }
}

VA_COMPGEN(0x0052f440, 0x47, BASIC_IOS_INIT, char)

// Original: TQuickHeroWindow::QuickWindowWait; quickherowindow.cpp:221
// Identical quick-window wrappers share one body. Mac retains this
// ordinary wrapper; hero and townmgr call it.
DC_ADDRESS(0x117818, 0x30)
MAC_ADDRESS(0x14b4d0, 0x2c)
void TQuickHeroWindow::quickWindowWait()
{
    gpWindowManager->doQuickView(this);
}

// E:\gamedcs\quickherowindow.cpp:209
