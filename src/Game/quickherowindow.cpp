#include "va.h"
#include "includes.h"

#include <stdio.h>
#include <string>
#include <strstream>
#include "platform.h"

#include "quickherowindow.h"

#include "adventuremapwindow.h"
#include "armygrp.h"
#include "border.h"
#include "game.h"
#include "hero.h"
#include "iconwdgt.h"
#include "kb.h"
#include "misc.h"
#include "terrain.h"
#include "text.h"
#include "textwdgt.h"
#include "widget.h"
#include "winmgr.h"

// Windows formats each army count with a stream. The text widget takes
// a copy before the stream buffer is released.
VA(0x0052ead0, 0x8C8)
DC_ADDRESS(0x1170bc, 0x6f8)
MAC_ADDRESS(0x14a820, 0xc04)
DC_LOC(37, 173)
TQuickHeroWindow::TQuickHeroWindow(hero* thisHero, TViewLevel view_level)
    : heroWindow(200, 200, QUICK_VIEW_WIDTH, QUICK_VIEW_HEIGHT,
                 SAVEBACK | DROP_SHADOW)
{
    DATA(0x00640688) static const POINT skill_loc[kNumPrimarySkills] = {
        {74, 62}, {101, 62}, {129, 62}, {157, 62}
    };
    DATA(0x00682378) static int army_pos[armyGroup::ARMY_GROUP_SLOT_COUNT][2] = {
        {45, 84}, {81, 84}, {117, 84}, {27, 132},
        {63, 132}, {99, 132}, {135, 132}
    };
    Widgets.reserve(NWIDGETS);

    bitmapBorder* backgroundBorder = new bitmapBorder(
        0, 0, QUICK_VIEW_WIDTH, QUICK_VIEW_HEIGHT, BACKGROUND_ID,
        "heroqvbk.pcx", widget::BITMAP_BORDER);
    if (thisHero->playerOwner >= 0)
        backgroundBorder->SetPlayerPaletteColors(thisHero->playerOwner);
    else
        backgroundBorder->SetPlayerPaletteColors(gpGame->GetLocalPlayerGamePos());
    Widgets.push_back(backgroundBorder);

    Widgets.push_back(new bitmapBorder(
        12, 13, HERO_PORTRAIT_WIDTH, HERO_PORTRAIT_HEIGHT, PORTRAIT_ID,
        akHeroTraits[thisHero->portrait].m_large_portrait_name, widget::BITMAP_BORDER));

    Widgets.push_back(new textWidget(
        75, 13, 107, 17, thisHero->name, "smalfont.fnt", font::WHITE,
        NAME_ID, font::LEFT_JUSTIFIED));

    if (view_level >= ViewAll) {
        int widgetId = ATTACK_ID;
        for (int stat = 0; stat < kNumPrimarySkills; ++stat) {
            sprintf(gText, "%d", thisHero->GetPrimarySkill(stat));
            Widgets.push_back(new textWidget(
                skill_loc[stat].x,
                skill_loc[stat].y,
                23, 16, gText, "smalfont.fnt", font::WHITE,
                widgetId, font::CENTER_JUSTIFIED));
            ++widgetId;
        }

        Widgets.push_back(new textWidget(
            154, 104, 27, 13,
            format_string("%d", thisHero->mana).c_str(), "tiny.fnt",
            font::WHITE, SPELL_POINTS_ID, font::CENTER_JUSTIFIED));

        int morale = limit(
            -MORALE_LUCK_LIMIT, thisHero->GetMorale(NULL, false, true),
            MORALE_LUCK_LIMIT);
        Widgets.push_back(new iconWidget(
            14, 86, 22, 12, MORALE_ID, "imrl22.def",
            morale + MORALE_LUCK_NEUTRAL_FRAME));

        int luck = limit(
            -MORALE_LUCK_LIMIT, thisHero->GetLuck(NULL, false, true),
            MORALE_LUCK_LIMIT);
        Widgets.push_back(new iconWidget(
            14, 103, 22, 12, LUCK_ID, "ilck22.def",
            luck + MORALE_LUCK_NEUTRAL_FRAME));
    }

    if (view_level >= ViewSome) {
        int numArmies = thisHero->heroArmy.GetNumArmies();
        if (numArmies > 0) {
            TCreatureType disguiseCreature = eCreatureNone;
            if (thisHero->disguiseLevel != eMasteryInvalid &&
                thisHero->disguiseLevel <= eMasteryAdvanced) {
                for (int slot = 0; slot < armyGroup::ARMY_GROUP_SLOT_COUNT; ++slot) {
                    TCreatureType creature = thisHero->heroArmy.armies[slot];
                    // Retail bug: Testing the slot instead of the creature lets
                    // empty slots read akCreatureTypeTraits[-1].
                    if (slot != eCreatureNone &&
                        (disguiseCreature == eCreatureNone ||
                         akCreatureTypeTraits[creature].AI_value >
                             akCreatureTypeTraits[disguiseCreature].AI_value))
                        disguiseCreature = creature;
                }
            } else if (thisHero->disguiseLevel == eMasteryExpert) {
                int creature;
                if (gpGame->iGameType == GAME_TYPE_ROE)
                    creature = kNumRoECreatureTypes;
                else
                    creature = kNumCreatureTypes;
                while (creature--) {
                    if (gpGame->get_creature_alignment(TCreatureType(creature)) ==
                            gpGame->get_alignment(thisHero->playerOwner) &&
                        (disguiseCreature == eCreatureNone ||
                         akCreatureTypeTraits[creature].AI_value >
                             akCreatureTypeTraits[disguiseCreature].AI_value))
                        disguiseCreature = static_cast<TCreatureType>(creature); /* HOMM3_ENUM_CAST_REVISION_BOUNDARY */
                }
            }

            // Pack the icons together, skipping empty army slots.
            int displaySlot = 0;
            int widgetId = ARMY_1_SPRITE_ID;
            for (int slot = 0; slot < armyGroup::ARMY_GROUP_SLOT_COUNT; ++slot) {
                TCreatureType creature = thisHero->heroArmy.armies[slot];
                if (creature == eCreatureNone)
                    continue;
                if (disguiseCreature != eCreatureNone)
                    creature = disguiseCreature;

                Widgets.push_back(new iconWidget(
                    army_pos[displaySlot][0],
                    army_pos[displaySlot][1],
                    SMALL_STACK_ICON_SIZE, SMALL_STACK_ICON_SIZE, widgetId++,
                    "cprsmall.def",
                    creature + CREATURE_PORTRAIT_FIRST_FRAME));

                int count = thisHero->disguiseLevel >= eMasteryAdvanced
                    ? 0 : thisHero->heroArmy.numTroops[slot];
                std::ostrstream quantity_text;
                if (view_level >= ViewAll) {
                    if (count < STACK_COUNT_ABBREVIATION_THRESHOLD)
                        quantity_text << count << std::ends;
                    else
                        quantity_text << count / 1000 << "k" << std::ends;

                    Widgets.push_back(new textWidget(
                        army_pos[displaySlot][0],
                        army_pos[displaySlot][1] + SMALL_STACK_COUNT_OFFSET,
                        SMALL_STACK_ICON_SIZE, 11,
                        quantity_text.str(), "tiny.fnt", font::WHITE,
                        widgetId++, font::CENTER_JUSTIFIED));
                } else {
                    quantity_text << armyGroup::GetArmySizeName(
                                      count, ARMY_SIZE_STACK)
                                  << std::ends;
                    Widgets.push_back(new textWidget(
                        army_pos[displaySlot][0],
                        army_pos[displaySlot][1] + SMALL_STACK_COUNT_OFFSET,
                        SMALL_STACK_ICON_SIZE, 11,
                        quantity_text.str(), "tiny.fnt", font::WHITE,
                        widgetId++, font::CENTER_JUSTIFIED));
                }
                quantity_text.freeze(false);
                ++displaySlot;
            }
        }
    }

    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, APPEND_PRIORITY);
    }
}

VA_COMPGEN(0x0052f3a0, 0x21, SCALAR_DELETING_DTOR, TQuickHeroWindow)

VA(0x0052f3d0, 0x6B)
DC_ADDRESS(0x1177b4, 0x62)
MAC_ADDRESS(0x14b424, 0xac)
DC_LOC(214, 3)
TQuickHeroWindow::~TQuickHeroWindow()
{
    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it)
        delete *it;
}

VA_COMPGEN(0x0052f440, 0x47, BASIC_IOS_INIT, char)

DC_ADDRESS(0x117818, 0x30)
MAC_ADDRESS(0x14b4d0, 0x2c)
DC_LOC(221, 3)
void TQuickHeroWindow::QuickWindowWait()
{
    gpWindowManager->DoQuickView(this);
}
