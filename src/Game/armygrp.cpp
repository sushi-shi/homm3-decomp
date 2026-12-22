#include "text.h"
#include "includes.h"

#include <algorithm>
#include <bitset>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "abstractfile.h"
#include "armygrp.h"

#include "armygrp_split.h"
#include "border.h"
#include "button.h"
#include "castle.h"
#include "creaturetype.h"
#include "exec.h"
#include "game.h"
#include "hero.h"
#include "iconwdgt.h"
#include "kb.h"
#include "message.h"
#include "misc.h"
#include "screengeometry.h"
#include "spelldefs.h"
#include "terrain.h"
#include "textntry.h"
#include "textwdgt.h"
#include "town.h"
#include "townmgr.h"
#include "widget.h"
#include "winmgr.h"

static TSplitWindow* g_armySplitWindow;

bool armyGroup::HasCreatures() const
{
    for (int i = 0; i < ARMY_GROUP_SLOT_COUNT; ++i) {
        if (armies[i] != eCreatureNone)
            return true;
    }
    return false;
}

void TSplitWindow::UpdateSplitArmy(bool bUpdate)
{
    message msg;
    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_SET_TEXT;

    sprintf(gText, "%d", m_sourceTroops);
    msg.codeY = SPLIT_WIDGET_SOURCE_ENTRY;
    msg.extra = reinterpret_cast<int>(gText);
    BroadcastMessage(msg);

    sprintf(gText, "%d", m_destinationTroops);
    msg.codeY = SPLIT_WIDGET_DESTINATION_ENTRY;
    msg.extra = reinterpret_cast<int>(gText);
    BroadcastMessage(msg);

    if (bUpdate)
        DrawWindow(true);
}

void SplitSliderCallback(int state, heroWindow* parent_window)
{
    g_armySplitWindow->m_destinationTroops =
        state + g_armySplitWindow->m_minimumTransfer;
    g_armySplitWindow->m_sourceTroops =
        g_armySplitWindow->m_totalTroops - g_armySplitWindow->m_destinationTroops;
    g_armySplitWindow->UpdateSplitArmy(true);
}

TSplitWindow::TSplitWindow(int x2, int y2, TCreatureType thisArmy)
    : CAdvPopup(gScreen.originX + x2, gScreen.originY + y2, 0x12a, 0x151,
                SAVEBACK | DROP_SHADOW)
{
    m_creature = thisArmy;
    Widgets.reserve(13);

    Widgets.push_back(new bitmapBorder(
        0, 0, width, height, SPLIT_WIDGET_BACKGROUND, "GPuCrDiv.pcx",
        widget::BITMAP_BORDER));

    sprintf(gText,
            (*GameText)[GENERAL_TEXT_SPLIT_CREATURE_ROLLOVER_FORMAT],
            akCreatureTypeTraits[m_creature].m_plural_name);
    Widgets.push_back(new textWidget(
        0, 20, width, 30, gText, "bigfont.fnt", font::HEADING,
        SPLIT_WIDGET_TITLE, font::CENTER_JUSTIFIED));

    strcpy(gText, CreatureBackgroundNames[
        gpGame->get_creature_alignment(m_creature) + 1]);

    Widgets.push_back(new bitmapBorder(
        20, 54, 100, 130, NO_WIDGET_ID, gText, widget::BITMAP_BORDER));
    Widgets.push_back(new bitmapBorder(
        177, 54, 100, 130, NO_WIDGET_ID, gText, widget::BITMAP_BORDER));

    strcpy(gText, akCreatureTypeTraits[m_creature].m_sprite_name);
    Widgets.push_back(new iconWidget(
        20, 54, 100, 130, SPLIT_WIDGET_SOURCE_CREATURE, gText, 0, cs_wait, false, 0,
        widget::ICON_WIDGET_CREATURE));
    Widgets.push_back(new iconWidget(
        177, 54, 100, 130, SPLIT_WIDGET_DESTINATION_CREATURE, gText, 0, cs_wait, false, 0,
        widget::ICON_WIDGET_CREATURE));

    m_sourceEntry = new textEntryWidget(
        20, 218, 101, 37, 10, "99999", "bigfont.fnt", font::WHITE,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED,
        NULL, 0, SPLIT_WIDGET_SOURCE_ENTRY, 0, textEntryWidget::READ_TYPE_INSET, 0, 0);
    Widgets.push_back(m_sourceEntry);
    m_destinationEntry = new textEntryWidget(
        177, 218, 101, 37, 10, "99999", "bigfont.fnt", font::WHITE,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED,
        NULL, 0, SPLIT_WIDGET_DESTINATION_ENTRY, 0, textEntryWidget::READ_TYPE_INSET, 0, 0);
    Widgets.push_back(m_destinationEntry);

    m_splitSlider = new slider(
        21, 194, 257, SLIDER_FRAME_SIZE, SPLIT_WIDGET_SLIDER, 10, SplitSliderCallback,
        slider::BROWN);
    Widgets.push_back(m_splitSlider);

    Widgets.push_back(new bitmapBorder(
        8, 312, 282, 17, SPLIT_WIDGET_ROLLOVER_BACK, "StatBar.pcx", widget::BITMAP_BORDER));
    Widgets.push_back(new textWidget(
        8, 312, 282, 17, NULL, "smalfont.fnt", font::PRIMARY,
        SPLIT_WIDGET_ROLLOVER_TEXT, font::CENTER_JUSTIFIED));

    Widgets.push_back(new button(
        20, 263, DIALOG_BUTTON_WIDTH, TALL_BUTTON_HEIGHT, DIALOG_RETURN_OK,
        "iOk6432.def", button::eButtonNormal, button::eButtonSelected, true, KEYCODE_ENTER));
    Widgets.push_back(new button(
        214, 263, DIALOG_BUTTON_WIDTH, DIALOG_BUTTON_HEIGHT, DIALOG_RETURN_CANCEL,
        "iCancel.def", button::eButtonNormal, button::eButtonSelected, true, KEYCODE_ESCAPE));

    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, APPEND_PRIORITY);
        else
            MemError();
    }
}

TSplitWindow::~TSplitWindow()
{
    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it)
        delete *it;
}

void armyGroup::SplitArmy(int srcIndex, armyGroup* ag, int destIndex, bool inSrcRestricted, bool inDestRestricted)
{
    g_armySplitWindow = new TSplitWindow(177, 20, armies[srcIndex]);
    if (!g_armySplitWindow)
        MemError();

    g_armySplitWindow->m_sourceTroops = numTroops[srcIndex];
    g_armySplitWindow->m_destinationTroops = ag->numTroops[destIndex];
    g_armySplitWindow->m_totalTroops =
        g_armySplitWindow->m_sourceTroops + g_armySplitWindow->m_destinationTroops;

    message msg;
    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_SET_PLAYER_PALETTE_COLORS;
    msg.codeY = SPLIT_WIDGET_BACKGROUND;
    msg.extra = gpGame->GetLocalPlayerGamePos();
    g_armySplitWindow->BroadcastMessage(msg);

    msg.codeX = widget::WIDGET_SET_SLIDER_RESOLUTION;
    msg.codeY = SPLIT_WIDGET_SLIDER;
    if ((inSrcRestricted && GetNumArmies() == 1)
        || (inDestRestricted && ag->GetNumArmies() == 1)) {
        g_armySplitWindow->m_sourceMustKeep = 1;
        msg.extra = g_armySplitWindow->m_totalTroops;
    } else {
        g_armySplitWindow->m_sourceMustKeep = 0;
        msg.extra = g_armySplitWindow->m_totalTroops + 1;
    }
    g_armySplitWindow->BroadcastMessage(msg);

    if (inDestRestricted && ag->GetNumArmies() == 1)
        g_armySplitWindow->m_minimumTransfer = 1;
    else
        g_armySplitWindow->m_minimumTransfer = 0;

    msg.codeX = widget::WIDGET_SET_SLIDER_STATE;
    msg.extra = g_armySplitWindow->m_destinationTroops
        - g_armySplitWindow->m_minimumTransfer;
    g_armySplitWindow->BroadcastMessage(msg);

    g_armySplitWindow->m_destinationEntry->SetFocus(true);
    g_armySplitWindow->UpdateSplitArmy(false);
    g_armySplitWindow->DoModal(false);

    if (gpWindowManager->dialogReturn == DIALOG_RETURN_OK) {
        g_armySplitWindow->m_destinationTroops = limit(
            g_armySplitWindow->m_minimumTransfer,
            g_armySplitWindow->m_destinationTroops,
            g_armySplitWindow->m_totalTroops
                - g_armySplitWindow->m_sourceMustKeep);

        ag->armies[destIndex] = armies[srcIndex];
        ag->numTroops[destIndex] = g_armySplitWindow->m_destinationTroops;
        if (!ag->numTroops[destIndex])
            ag->armies[destIndex] = eCreatureNone;

        numTroops[srcIndex] = g_armySplitWindow->m_totalTroops
            - g_armySplitWindow->m_destinationTroops;
        if (!numTroops[srcIndex])
            armies[srcIndex] = eCreatureNone;
    }

    delete g_armySplitWindow;
}

void TSplitWindow::SetRolloverText(int codeY)
{
    switch (codeY) {
    case DIALOG_RETURN_OK:
        sprintf(gText,
                (*GameText)[GENERAL_TEXT_SPLIT_CREATURE_ROLLOVER_FORMAT],
                akCreatureTypeTraits[m_creature].m_plural_name);
        break;
    case DIALOG_RETURN_CANCEL:
        sprintf(gText, "%s",
                (*GameText)[GENERAL_TEXT_SPLIT_CANCEL_ROLLOVER]);
        break;
    default:
        strcpy(gText, "");
        break;
    }

    BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_TEXT,
                     SPLIT_WIDGET_ROLLOVER_TEXT, int(gText));
    DrawWindow(false, SPLIT_WIDGET_ROLLOVER_BACK, SPLIT_WIDGET_ROLLOVER_TEXT);
    gpWindowManager->UpdateScreen(x + 8, y + 312, 282, 17);
}

int TSplitWindow::WindowHandler(message& msg)
{
    int updateArmy = 0;
    int closeDialog = 0;
    int result = CAdvPopup::WindowHandler(msg);
    if (result)
        return result;

    switch (msg.id) {
    case MESSAGE_WIDGET:
        switch (msg.codeX) {
        case widget::WIDGET_SELECT:
            msg.codeX = widget::WIDGET_GET_TEXT;
            BroadcastMessage(msg);

            switch (msg.codeY) {
            case SPLIT_WIDGET_SOURCE_ENTRY:
                m_sourceTroops = atoi(reinterpret_cast<const char*>(msg.extra));
                m_sourceTroops = limit(0, m_sourceTroops, m_totalTroops);
                m_destinationTroops = m_totalTroops - m_sourceTroops;
                m_destinationEntry->SetFocus(false);
                break;

            case SPLIT_WIDGET_DESTINATION_ENTRY:
                m_destinationTroops = atoi(reinterpret_cast<const char*>(msg.extra));
                m_destinationTroops = limit(
                    0, m_destinationTroops, m_totalTroops);
                m_sourceTroops = m_totalTroops - m_destinationTroops;
                m_sourceEntry->SetFocus(false);
                break;
            }

            m_splitSlider->SetState(m_destinationTroops);
            updateArmy = 1;
            break;

        case widget::WIDGET_DESELECT:
            switch (msg.codeY) {
            case DIALOG_RETURN_CLOSE:
            case DIALOG_RETURN_CANCEL:
                gpWindowManager->dialogReturn = msg.codeY;
                closeDialog = 1;
                break;
            case DIALOG_RETURN_OK:
                gpWindowManager->dialogReturn = DIALOG_RETURN_OK;
                closeDialog = 1;
                break;
            }
        }
        break;

    case MESSAGE_MOUSE_MOVE:
        gpWindowManager->ConvertToHover(msg);
        if (msg.codeY != gpWindowManager->lastHover) {
            gpWindowManager->lastHover = msg.codeY;
            SetRolloverText(msg.codeY);
        }
        return MESSAGE_DISPATCH_CONSUME;
    }

    if (closeDialog == 1) {
        msg.codeY = widget::WIDGET_END_DIALOG;
        msg.codeX = widget::WIDGET_END_DIALOG;
        return MESSAGE_DISPATCH_FORWARD;
    }
    if (updateArmy)
        UpdateSplitArmy(true);
    return MESSAGE_DISPATCH_CONSUME;
}

const std::bitset<kNumTownTypes>& get_angelic_alliance_alignment_mask()
{
    // With Angelic Alliance, troops from these towns count as one alignment.
    static std::bitset<kNumTownTypes> result;
    static bool initialized = false;
    if (!initialized) {
        result[eTownCastle] = true;
        result[eTownRampart] = true;
        result[eTownTower] = true;
        result[eTownFortress] = true;
        result[eTownStronghold] = true;
        initialized = true;
    }
    return result;
}

// Check spell-specific exclusions before the Orb of Vulnerability.
// The Orb bypasses creature and hero resistance, but the exclusions
// still apply. Beneficial spells ignore the final resistance roll.
float get_spell_work_chance(SpellID spell, TCreatureType target_army_type, const hero* const casting_hero, const hero* const target_hero)
{
    const TCreatureTypeTraits* creatureRec = &akCreatureTypeTraits[target_army_type];
    unsigned int attrs = creatureRec->attributes;
    const TSpellTraits* spellRec = &akSpellTraits[spell];
    float chance;
    if (target_hero && spellRec->m_level <= 4
        && target_hero->IsWieldingArtifact(eArtifactPowerOfTheDragonFather))
        return 0.0f;
    if (spell == eSpellDispel) {
        if (target_hero
            && target_hero->IsWieldingArtifact(eArtifactSphereOfPermanence))
            return 0.0f;
        return 1.0f;
    }
    if (attrs & creatureSiegeWeapon) {
        if (spellRec->m_flags & SPELL_FLAG_NOT_ON_SIEGE_WEAPON)
            return 0.0f;
    }
    if (target_army_type == eCreatureArrowTower)
        return 0.0f;
    switch (spell) {
    case eSpellBlind:
        if ((target_hero
                && target_hero->IsWieldingArtifact(eArtifactPendantOfSecondSight))
            || target_army_type == eCreatureTroglodyte
            || target_army_type == eCreatureInfernalTroglodyte
            || (attrs & creatureUndead))
            return 0.0f;
        break;
    case eSpellBerserk:
        if (target_hero
            && target_hero->IsWieldingArtifact(eArtifactPendantOfDispassion))
            return 0.0f;
        break;
    case eSpellLightningBolt:
    case eSpellChainLightning:
        if (target_hero
            && target_hero->IsWieldingArtifact(eArtifactPendantOfAgitation))
            return 0.0f;
        break;
    case eSpellHypnotize:
        if (target_hero
            && target_hero->IsWieldingArtifact(eArtifactPendantOfFreeWill))
            return 0.0f;
        break;
    case eSpellForgetfulness:
        if (target_hero
            && target_hero->IsWieldingArtifact(eArtifactPendantOfTotalRecall))
            return 0.0f;
        if (!(attrs & creatureShootingArmy))
            return 0.0f;
        break;
    case eSpellPrecision:
        if (!(attrs & creatureShootingArmy))
            return 0.0f;
        break;
    case eSpellCurse:
        if (attrs & creatureUndead)
            return 0.0f;
        if (creatureRec->damageHighBound == 0)
            return 0.0f;
        if (target_hero
            && target_hero->IsWieldingArtifact(eArtifactPendantOfHoliness))
            return 0.0f;
        break;
    case eSpellFortune:
    case eSpellMisfortune:
    case eSpellSlayer:
        if (creatureRec->damageHighBound == 0)
            return 0.0f;
        break;
    case eSpellBless:
        if (attrs & creatureUndead)
            return 0.0f;
        if (creatureRec->damageHighBound == 0)
            return 0.0f;
        break;
    case eSpellResurrection:
        if (attrs & creatureUndead)
            return 0.0f;
        break;
    case eSpellAnimateDead:
        if (!(attrs & creatureUndead))
            return 0.0f;
        break;
    case eSpellDeathRipple:
        if ((attrs & creatureUndead)
            || (target_hero
                && target_hero->IsWieldingArtifact(eArtifactPendantOfLife)))
            return 0.0f;
        break;
    case eSpellSacredBreath:
        if ((!(attrs & creatureUndead))
            || (target_hero
                && target_hero->IsWieldingArtifact(eArtifactPendantOfDeath)))
            return 0.0f;
        break;
    case eSpellMirth:
    case eSpellSorrow:
        if (attrs & creatureNoMorale)
            return 0.0f;
        break;
    case eSpellStoneGaze:
        if (target_army_type == eCreatureTroglodyte || target_army_type == eCreatureInfernalTroglodyte)
            return 0.0f;
        break;
    case eSpellPoison:
        if (!(attrs & creatureAlive))
            return 0.0f;
        if (target_army_type == eCreatureStoneGargoyle || target_army_type == eCreatureObsidianGargoyle)
            return 0.0f;
        break;
    default:
        // Continue with creature and hero resistance.
        break;
    }
    chance = 1.0f;
    if (!(casting_hero
            && casting_hero->IsWieldingArtifact(eArtifactOrbOfVulnerability))
        && !(target_hero
            && target_hero->IsWieldingArtifact(eArtifactOrbOfVulnerability))) {
        if (IsMindSpell(spell)) {
            if ((attrs & creatureImmuneToMindSpells)
                || (target_hero
                    && target_hero->IsWieldingArtifact(eArtifactBadgeOfCourage)))
                return 0.0f;
        }
        if ((attrs & creatureImmuneToFireSpells)
            && (spellRec->m_school & eSchoolFire))
            return 0.0f;
        switch (target_army_type) {
        case eCreatureDwarf:
            chance = 0.8f;
            break;
        case eCreatureBattleDwarf:
            chance = 0.6f;
            break;
        case eCreatureCrystalDragon:
            chance = 0.8f;
            break;
        case eCreatureAirElemental:
        case eCreatureStormElemental:
            if (spell == eSpellMeteorShower || spell == eSpellBlind)
                return 0.0f;
            break;
        case eCreatureEarthElemental:
        case eCreatureMagmaElemental:
            if (spell == eSpellFirestorm || spell == eSpellLightningBolt
                || spell == eSpellChainLightning
                || spell == eSpellTitansLightningBolt)
                return 0.0f;
            break;
        case eCreatureWaterElemental:
        case eCreatureIceElemental:
            if (spell == eSpellIceRay || spell == eSpellFrostRing)
                return 0.0f;
            break;
        case eCreatureGreenDragon:
        case eCreatureRedDragon:
        case eCreatureAzureDragon:
            if (spellRec->m_level <= 3)
                return 0.0f;
            break;
        case eCreatureGoldDragon:
            if (spellRec->m_level <= 4)
                return 0.0f;
            break;
        case eCreatureBlackDragon:
        case eCreatureMagicElemental:
            return 0.0f;
        default:
            // Other creatures use the standard resistance chance.
            break;
        }
        if (target_hero)
            chance -= 1.0f - target_hero->GetMagicResistanceFactor();
    }
    if (spellRec->m_karma > 0) {
        return 1.0f;
    }
    if (chance < 0.0f)
        chance = 0.0f;
    return chance;
}

int armyGroup::save(TAbstractFile* outfile)
{
    unsigned int count = outfile->write(armies, sizeof(armies));
    if (count < sizeof(armies))
        return -1;
    count = outfile->write(numTroops, sizeof(numTroops));
    if (count < sizeof(numTroops))
        return -1;
    return 0;
}

int armyGroup::load(TAbstractFile* infile)
{
    unsigned int count = infile->read(armies, sizeof(armies));
    if (count < sizeof(armies))
        return -1;
    count = infile->read(numTroops, sizeof(numTroops));
    if (count < sizeof(numTroops))
        return -1;
    return 0;
}

armyGroup::armyGroup()
{
    Initialize();
}

armyGroup::armyGroup(TCreatureType type, int amount)
{
    Initialize();
    for (short i = 0;
            i < ARMY_GROUP_SLOT_COUNT && amount > 0; ++i) {
        armies[i] = type;
        numTroops[i] = amount / (ARMY_GROUP_SLOT_COUNT - i);
        amount -= numTroops[i];
    }
}

void armyGroup::Initialize()
{
    memset(armies, eCreatureNone, sizeof(armies));
    memset(numTroops, 0, sizeof(numTroops));
}

bool armyGroup::HasAllUndead() const
{
    for (int i = 0; i < ARMY_GROUP_SLOT_COUNT; ++i) {
        if (armies[i] != eCreatureNone
                && !(akCreatureTypeTraits[armies[i]].attributes & creatureUndead))
            return false;
    }
    return true;
}

bool armyGroup::HasSomeUndead() const
{
    for (int i = 0; i < ARMY_GROUP_SLOT_COUNT; ++i) {
        if (armies[i] != eCreatureNone) {
            if (akCreatureTypeTraits[armies[i]].attributes & creatureUndead)
                return true;
        }
    }
    return false;
}

void armyGroup::Dismiss(int whichIndex)
{
    armies[whichIndex] = eCreatureNone;
    numTroops[whichIndex] = 0;
}

bool armyGroup::IsMember(TCreatureType monType) const
{
    for (int i = 0; i < ARMY_GROUP_SLOT_COUNT; ++i) {
        if (armies[i] == monType)
            return true;
    }
    return false;
}

// The neutral creatures occupy the first bucket. Count only occupied
// alignments and ignore siege weapons.
int armyGroup::GetAlignments(unsigned char (*alignments)[kNumTownTypes + 1]) const
{
    int i;
    unsigned char stack_count[kNumTownTypes + 1];
    if (!alignments)
        alignments = &stack_count;
    unsigned char* counts = *alignments;
    std::fill_n(counts, sizeof(stack_count), 0);
    for (i = 0; i < ARMY_GROUP_SLOT_COUNT; ++i) {
        TCreatureType creature = armies[i];
        if (creature != eCreatureNone
            && !(akCreatureTypeTraits[creature].attributes
                 & creatureSiegeWeapon)) {
            TTownType alignment = gpGame->get_creature_alignment(creature);
            counts[alignment + 1]++;
        }
    }
    int count = 0;
    for (i = 0; i < kNumTownTypes + 1; ++i) {
        if (counts[i] > 0)
            ++count;
    }
    return count;
}

// Never called.
// GetMorale groups towns for the Angelic Alliance before applying this bonus.
int armyGroup::GetHomogeneityMoraleAdjust() const
{
    int alignments = GetAlignments(NULL);
    return 2 - alignments;
}

int armyGroup::CanJoin(TCreatureType monType) const
{
    for (int i = 0; i < ARMY_GROUP_SLOT_COUNT; ++i) {
        if (armies[i] == monType || armies[i] == eCreatureNone)
            return 1;
    }
    return 0;
}

long armyGroup::get_AI_value() const
{
    long value = 0;
    for (short i = 0; i < ARMY_GROUP_SLOT_COUNT; ++i) {
        if (armies[i] != eCreatureNone)
            value += akCreatureTypeTraits[armies[i]].AI_value * numTroops[i];
    }
    return value;
}

int armyGroup::GetNumArmies() const
{
    int numArmies = 0;
    for (int i = 0; i < ARMY_GROUP_SLOT_COUNT; ++i) {
        if (armies[i] != eCreatureNone)
            ++numArmies;
    }
    return numArmies;
}

int armyGroup::Add(TCreatureType armyType, int newNumTroops, int newIndex)
{
    int i;
    if (newIndex == -1) {
        for (i = 0; i < ARMY_GROUP_SLOT_COUNT; ++i) {
            if (armies[i] == armyType) {
                newIndex = i;
                break;
            }
        }
        if (newIndex == -1) {
            for (i = 0; i < ARMY_GROUP_SLOT_COUNT; ++i) {
                if (armies[i] == eCreatureNone) {
                    newIndex = i;
                    break;
                }
            }
        }
        if (newIndex == -1)
            return 0;
    }
    armies[newIndex] = armyType;
    if (numTroops[newIndex] < 0)
        numTroops[newIndex] = 0;
    numTroops[newIndex] += newNumTroops;
    return 1;
}

void armyGroup::Swap(int srcIndex, armyGroup* destGroup, int destIndex)
{
    TCreatureType army = armies[srcIndex];
    armies[srcIndex] = destGroup->armies[destIndex];
    destGroup->armies[destIndex] = army;
    // Retail bug: only the source count passes through a signed short.
    // Counts above 32767 can become negative in the destination.
    short troops = numTroops[srcIndex];
    numTroops[srcIndex] = destGroup->numTroops[destIndex];
    destGroup->numTroops[destIndex] = troops;
}

// Never called.
// Roll for each troop and spare the first stack's last unit below a 99.9% rate.
void armyGroup::DamageGroup(float casualtyRate)
{
    int limit = static_cast<int>(casualtyRate * 100.0);
    int first = 1;
    for (int slot = 0; slot < ARMY_GROUP_SLOT_COUNT; ++slot) {
        if (armies[slot] != eCreatureNone) {
            int casualties = 0;
            for (int troop = 0; troop < numTroops[slot]; ++troop) {
                if (SRandom(0, 100) < limit)
                    ++casualties;
            }
            if (first && casualties == numTroops[slot]
                && casualtyRate < 0.999)
                --casualties;
            numTroops[slot] -= casualties;
            if (numTroops[slot] <= 0 || casualtyRate >= 1.0) {
                numTroops[slot] = 0;
                armies[slot] = eCreatureNone;
            }
            first = 0;
        } else {
            numTroops[slot] = 0;
        }
    }
}

int armyGroup::get_creature_total() const
{
    int i;
    int total = 0;
    for (i = 0; i < ARMY_GROUP_SLOT_COUNT; i++) {
        if (armies[i] != eCreatureNone)
            total += numTroops[i];
    }
    return total;
}

int armyGroup::get_creature_total(TCreatureType monType) const
{
    int i;
    int total = 0;
    for (i = 0; i < ARMY_GROUP_SLOT_COUNT; i++) {
        if (armies[i] == monType)
            total += numTroops[i];
    }
    return total;
}

const char* armyGroup::GetArmySizeName(int howMany, int iNameSet)
{
    if (howMany < 5)
        return gArmySizeNames[0][iNameSet];
    if (howMany < 10)
        return gArmySizeNames[1][iNameSet];
    if (howMany < 20)
        return gArmySizeNames[2][iNameSet];
    if (howMany < 50)
        return gArmySizeNames[3][iNameSet];
    if (howMany < 100)
        return gArmySizeNames[4][iNameSet];
    if (howMany < 250)
        return gArmySizeNames[5][iNameSet];
    if (howMany < 500)
        return gArmySizeNames[6][iNameSet];
    if (howMany < 1000)
        return gArmySizeNames[7][iNameSet];
    return gArmySizeNames[8][iNameSet];
}

int armyGroup::GetMorale(const hero* ownerHero, const town* ownerTown,
                         const hero* otherHero, const armyGroup* otherGroup,
                         bool on_cursed_ground,
                         bool hasAngelicAlliance,
                         bool apply_limits) const
{
    if (on_cursed_ground)
        return 0;
    int morale = 0;
    if (ownerHero)
        morale += ownerHero->GetMorale(otherHero, on_cursed_ground, false);
    unsigned char alignments[kNumTownTypes + 1];
    int numAlignments = GetAlignments(&alignments);
    if (hasAngelicAlliance) {
        int grouped = 0;
        for (int a = eTownNeutral; a < kNumTownTypes; ++a) {
            if (alignments[a + 1] > 0 && a != eTownNeutral) {
                if (get_angelic_alliance_alignment_mask()[a])
                    ++grouped;
            }
        }
        if (grouped > 1)
            numAlignments -= grouped - 1;
    }
    morale += 2 - numAlignments;
    if (HasSomeUndead())
        morale--;
    if (IsMember(eCreatureAngel) || IsMember(eCreatureArchangel))
        morale++;
    if (otherGroup
        && (otherGroup->IsMember(eCreatureBoneDragon)
            || otherGroup->IsMember(eCreatureGhostDragon)))
        morale--;
    if (ownerTown) {
        if (ownerTown->HasBuilding(TAVERN_ID, false))
            morale++;
        if (ownerTown->townType == eTownCastle
            && ownerTown->HasBuilding(const_brotherhood_of_the_sword, true))
            morale += 2;
    }
    return apply_limits
        ? limit(-MORALE_LUCK_LIMIT, morale, MORALE_LUCK_LIMIT) : morale;
}

int armyGroup::GetArmyMorale(int index, const hero* ownerHero,
                             const town* ownerTown,
                             TSpecialTerrainType magicTerrain,
                             bool hasAngelicAlliance,
                             bool apply_limits) const
{
    if (magicTerrain == MAGIC_TERRAIN_CURSED_GROUND)
        return 0;
    if (akCreatureTypeTraits[armies[index]].attributes & creatureNoMorale)
        return 0;
    int morale = GetMorale(ownerHero, ownerTown, NULL, NULL, false,
                           hasAngelicAlliance, false);
    if (magicTerrain == MAGIC_TERRAIN_HOLY_GROUND) {
        int alignment =
            classifyTownAlignment(gpGame->get_creature_alignment(armies[index]));
        if (alignment == moralAlignmentGood)
            morale++;
        else if (alignment == moralAlignmentEvil)
            morale--;
    } else if (magicTerrain == MAGIC_TERRAIN_EVIL_FOG) {
        int alignment =
            classifyTownAlignment(gpGame->get_creature_alignment(armies[index]));
        if (alignment == moralAlignmentGood)
            morale--;
        else if (alignment == moralAlignmentEvil)
            morale++;
    }

    if ((armies[index] == eCreatureMinotaur
         || armies[index] == eCreatureMinotaurKing)
        && morale < 1)
        morale = 1;
    if (ownerHero
        && ownerHero->IsWieldingArtifact(eArtifactSpiritOfOppression)
        && morale > 0)
        morale = 0;
    return apply_limits
        ? limit(-MORALE_LUCK_LIMIT, morale, MORALE_LUCK_LIMIT) : morale;
}

int armyGroup::GetLuck(const hero* ownerHero, const town* ownerTown, const hero* otherHero, const armyGroup* otherGroup, bool on_cursed_ground, bool apply_limits) const
{
    if (on_cursed_ground)
        return 0;
    if ((ownerHero && ownerHero->IsWieldingArtifact(eArtifactHourglassOfTheEvilHour))
        || (otherHero && otherHero->IsWieldingArtifact(eArtifactHourglassOfTheEvilHour)))
        return 0;
    int luck = 0;
    if (ownerHero)
        luck += ownerHero->GetLuck(otherHero, on_cursed_ground, false);
    if (otherGroup
        && (otherGroup->IsMember(eCreatureDevil)
            || otherGroup->IsMember(eCreatureArchDevil)))
        luck--;
    if (ownerTown && ownerTown->townType == eTownRampart
        && ownerTown->HasBuilding(const_rainbow, true))
        luck += 2;
    return apply_limits
        ? limit(-MORALE_LUCK_LIMIT, luck, MORALE_LUCK_LIMIT) : luck;
}

int armyGroup::GetArmyLuck(int index, const hero* ownerHero, const town* ownerTown, TSpecialTerrainType magicTerrain, bool apply_limits) const
{
    if (magicTerrain == MAGIC_TERRAIN_CURSED_GROUND)
        return 0;
    int luck = GetLuck(ownerHero, ownerTown, NULL, NULL, false, false);
    if (magicTerrain == MAGIC_TERRAIN_CLOVER_FIELD) {
        if (classifyTownAlignment(gpGame->get_creature_alignment(armies[index]))
            == moralAlignmentNeutral)
            luck += 2;
    }
    if (armies[index] == eCreatureHalfling && luck < 1)
        luck = 1;
    return apply_limits
        ? limit(-MORALE_LUCK_LIMIT, luck, MORALE_LUCK_LIMIT) : luck;
}

long modify_spell_damage(long damage, SpellID spell, TCreatureType creature)
{
    switch (creature) {
    case eCreatureAirElemental:
    case eCreatureStormElemental:
        if (spell == eSpellFirestorm || spell == eSpellLightningBolt
            || spell == eSpellChainLightning
            || spell == eSpellTitansLightningBolt) {
            damage *= 2;
        }
        break;
    case eCreatureFireElemental:
    case eCreatureEnergyElemental:
        if (spell == eSpellIceRay || spell == eSpellFrostRing) {
            damage *= 2;
        }
        break;
    case eCreatureEarthElemental:
    case eCreatureMagmaElemental:
        if (spell == eSpellMeteorShower) {
            damage *= 2;
        }
        break;
    case eCreatureWaterElemental:
    case eCreatureIceElemental:
        if (spell == eSpellSpontaneousCombustion || spell == eSpellFireblast
            || spell == eSpellFirestorm) {
            damage *= 2;
        }
        break;
    case eCreatureIronGolem:
        damage /= 4;
        break;
    case eCreatureStoneGolem:
        damage /= 2;
        break;
    case eCreatureGoldGolem:
        damage = damage * 15 / 100;
        break;
    case eCreatureDiamondGolem:
        damage /= 20;
        break;
    default:
        // Other targets have no creature-specific damage modifier.
        break;
    }
    return damage;
}

// A full army can make room for a new type by combining two
// matching stacks. Retry the same incoming stack in the free slot.
//
//    bringing in G     A B C A D E F  ->  A B C . D E F  ->  A B C G D E F
//
// Both armies keep their original slots until every stack fits.
bool armyGroup::Merge(armyGroup* ag)
{
    int i;
    int j;
    int k;
    armyGroup ag1;
    armyGroup ag2;
    for (i = 0; i < ARMY_GROUP_SLOT_COUNT; ++i) {
        ag1.armies[i] = armies[i];
        ag1.numTroops[i] = numTroops[i];
        ag2.armies[i] = ag->armies[i];
        ag2.numTroops[i] = ag->numTroops[i];
    }
    i = 0;
    while (i < ARMY_GROUP_SLOT_COUNT) {
        if (ag2.armies[i] != eCreatureNone && ag2.numTroops[i] > 0) {
            j = 0;
            while (j < ARMY_GROUP_SLOT_COUNT && ag2.armies[i] != ag1.armies[j])
                ++j;
            if (j < ARMY_GROUP_SLOT_COUNT) {
                ag1.numTroops[j] += ag2.numTroops[i];
                ag2.numTroops[i] = 0;
                ag2.armies[i] = eCreatureNone;
                ++i;
            } else {
                j = 0;
                while (j < ARMY_GROUP_SLOT_COUNT && ag1.numTroops[j] != 0)
                    ++j;
                if (j < ARMY_GROUP_SLOT_COUNT) {
                    ag1.numTroops[j] = ag2.numTroops[i];
                    ag1.armies[j] = ag2.armies[i];
                    ag2.numTroops[i] = 0;
                    ag2.armies[i] = eCreatureNone;
                    ++i;
                } else {
                    bool progress = false;
                    j = 0;
                    while (j < ARMY_GROUP_SLOT_COUNT - 1 && !progress) {
                        k = j + 1;
                        while (k < ARMY_GROUP_SLOT_COUNT
                               && ag1.armies[j] != ag1.armies[k])
                            ++k;
                        if (k < ARMY_GROUP_SLOT_COUNT) {
                            ag1.numTroops[j] += ag1.numTroops[k];
                            ag1.numTroops[k] = 0;
                            ag1.armies[k] = eCreatureNone;
                            progress = true;
                        } else {
                            ++j;
                        }
                    }
                    if (!progress)
                        return false;
                }
            }
        } else {
            ++i;
        }
    }
    for (i = 0; i < ARMY_GROUP_SLOT_COUNT; ++i) {
        armies[i] = ag1.armies[i];
        numTroops[i] = ag1.numTroops[i];
        ag->armies[i] = ag2.armies[i];
        ag->numTroops[i] = ag2.numTroops[i];
    }
    return true;
}

// Each pass picks the largest gain in army value. If the army is
// full and its weakest stack is worth 60, adding 50 to an existing
// stack beats swapping in a new type worth 100 (a gain of 40).
void armyGroup::merge_armies(armyGroup& source)
{
    int i;
    long value;
    long best_army;
    long best_value;
    long worst_army;
    long worst_value;
    do {
        best_army = -1;
        worst_army = -1;
        best_value = 0;
        worst_value = 0;
        for (i = 0; i < ARMY_GROUP_SLOT_COUNT; ++i) {
            if (armies[i] == eCreatureNone)
                break;
            value = numTroops[i] * akCreatureTypeTraits[armies[i]].AI_value;
            if (worst_army >= 0 && worst_value < value)
                continue;
            worst_value = value;
            worst_army = i;
        }
        for (i = 0; i < ARMY_GROUP_SLOT_COUNT; ++i) {
            if (source.armies[i] == eCreatureNone)
                continue;
            value = source.numTroops[i]
                    * akCreatureTypeTraits[source.armies[i]].AI_value;
            if (!CanJoin(source.armies[i]))
                value -= worst_value;
            if (value <= best_value)
                continue;
            best_value = value;
            best_army = i;
        }
        if (best_army >= 0) {
            if (CanJoin(source.armies[best_army])) {
                Add(source.armies[best_army], source.numTroops[best_army]);
                source.Dismiss(best_army);
            } else {
                std::swap(source.armies[best_army], armies[worst_army]);
                std::swap(source.numTroops[best_army], numTroops[worst_army]);
            }
        }
    } while (best_army >= 0);
}

std::string armyGroup::get_morale_description(
    TCreatureType creature, int morale, const hero* ownerHero,
    const town* ownerTown, const hero* other_hero,
    const armyGroup* other_group, TSpecialTerrainType magicTerrain,
    bool hasAngelicAlliance) const
{
    if (magicTerrain == MAGIC_TERRAIN_CURSED_GROUND)
        return cMoraleInfo[27];

    if (akCreatureTypeTraits[creature].attributes & creatureNoMorale)
        return cMoraleInfo[28];

    int currentMorale = GetMorale(
        ownerHero, ownerTown, other_hero, other_group, false,
        hasAngelicAlliance, false);
    std::string result;

    if (ownerHero)
        result = ownerHero->get_morale_description();

    // Subtract terrain bonuses already explained here so they do not
    // count again in the remaining modifier.
    if (magicTerrain == MAGIC_TERRAIN_HOLY_GROUND) {
        int alignment = classifyTownAlignment(gpGame->get_creature_alignment(creature));
        if (alignment == moralAlignmentGood) {
            --morale;
            result += cMoraleInfo[38];
        } else if (alignment == moralAlignmentEvil) {
            ++morale;
            result += cMoraleInfo[39];
        }
    } else if (magicTerrain == MAGIC_TERRAIN_EVIL_FOG) {
        int alignment = classifyTownAlignment(gpGame->get_creature_alignment(creature));
        if (alignment == moralAlignmentGood) {
            ++morale;
            result += cMoraleInfo[41];
        } else if (alignment == moralAlignmentEvil) {
            --morale;
            result += cMoraleInfo[40];
        }
    }

    int numAlignments;
    unsigned char alignments[kNumTownTypes + 1];
    numAlignments = GetAlignments(&alignments);
    if (hasAngelicAlliance) {
        int grouped = 0;
        for (int alignment = eTownNeutral; alignment < kNumTownTypes; ++alignment) {
            if (alignments[alignment + 1] > 0 && alignment != eTownNeutral) {
                if (get_angelic_alliance_alignment_mask()[alignment])
                    ++grouped;
            }
        }
        if (grouped > 1)
            numAlignments -= grouped - 1;
    }

    if (numAlignments >= 3) {
        int penalty;
        if (numAlignments >= 5)
            penalty = -3;
        else
            penalty = 2 - numAlignments;
        result += format_string(cMoraleInfo[29],
                                numAlignments, penalty);
    } else if (numAlignments == 1) {
        result += cMoraleInfo[30];
    }

    if (HasSomeUndead())
        result += cMoraleInfo[31];

    TCreatureType angel_type;
    if (IsMember(eCreatureAngel) || IsMember(eCreatureArchangel)) {
        angel_type = eCreatureAngel;
        if (IsMember(eCreatureArchangel))
            angel_type = eCreatureArchangel;
        result += format_string(cMoraleInfo[32],
                                GetArmyName(angel_type));
    }

    if (other_group) {
        TCreatureType dragonType = eCreatureNone;
        if (other_group->IsMember(eCreatureBoneDragon))
            dragonType = eCreatureBoneDragon;
        if (other_group->IsMember(eCreatureGhostDragon))
            dragonType = eCreatureGhostDragon;
        if (dragonType != eCreatureNone)
            result += format_string(
                cMoraleInfo[33],
                GetArmyName(dragonType));
    }

    if (ownerTown) {
        if (ownerTown->HasBuilding(TAVERN_ID, false))
            result += format_string(
                "\n%s +1", GetBuildingName(ownerTown->GetTownType(), TAVERN_ID));
        if (ownerTown->townType == eTownCastle
            && ownerTown->HasBuilding(const_brotherhood_of_the_sword, true))
            result += format_string(
                "\n%s +2", GetBuildingName(ownerTown->GetTownType(),
                                         const_brotherhood_of_the_sword));
    }

    if (creature == eCreatureMinotaur
        || creature == eCreatureMinotaurKing) {
        if (currentMorale < 1) {
            result += format_string(cMoraleInfo[35],
                                    GetArmyName(creature));
            currentMorale = 1;
        }
    }

    if ((ownerHero && ownerHero->IsWieldingArtifact(
                         eArtifactSpiritOfOppression))
        || (other_hero && other_hero->IsWieldingArtifact(
                            eArtifactSpiritOfOppression))) {
        if (currentMorale > 0) {
            result = format_string(
                cMoraleInfo[34],
                akArtifactTraits[eArtifactSpiritOfOppression].m_name);
            currentMorale = 0;
        }
    }

    morale -= currentMorale;
    if (morale)
        result += format_string(cMoraleInfo[36], morale);

    return result;
}

std::string armyGroup::get_luck_description(
    TCreatureType creature, int luck, const hero* our_hero,
    const town* our_town, const hero* enemy_hero,
    const armyGroup* enemy_group, TSpecialTerrainType magicTerrain) const
{
    if (magicTerrain == MAGIC_TERRAIN_CURSED_GROUND)
        return cLuckInfo[22];

    if ((our_hero && our_hero->IsWieldingArtifact(
                        eArtifactHourglassOfTheEvilHour))
        || (enemy_hero && enemy_hero->IsWieldingArtifact(
                           eArtifactHourglassOfTheEvilHour))) {
        return format_string(cLuckInfo[23],
                             akArtifactTraits[
                                 eArtifactHourglassOfTheEvilHour].m_name);
    }

    int currentLuck = GetLuck(
        our_hero, our_town, enemy_hero, enemy_group, false, false);
    std::string result;
    if (our_hero)
        result = our_hero->get_luck_description();

    if (magicTerrain == MAGIC_TERRAIN_CLOVER_FIELD) {
        if (classifyTownAlignment(gpGame->get_creature_alignment(creature))
            == moralAlignmentNeutral) {
            luck -= 2;
            result += cLuckInfo[24];
        }
    }

    if (enemy_group) {
        TCreatureType devilType = eCreatureNone;
        if (enemy_group->IsMember(eCreatureDevil))
            devilType = eCreatureDevil;
        if (enemy_group->IsMember(eCreatureArchDevil))
            devilType = eCreatureArchDevil;
        if (devilType != eCreatureNone)
            result += format_string(cMoraleInfo[33],
                                    GetArmyName(devilType));
    }

    if (our_town && our_town->townType == eTownRampart
        && our_town->HasBuilding(const_rainbow, true)) {
        result += format_string(
            "\n%s +2", GetBuildingName(eTownRampart, const_rainbow));
    }

    if (creature == eCreatureHalfling && currentLuck < 1) {
        result += format_string("%s are always lucky",
                                GetArmyName(creature));
        currentLuck = 1;
    }

    luck -= currentLuck;
    if (luck)
        result += format_string(cMoraleInfo[36], luck);

    return result;
}

TTerrainType armyGroup::GetNativeTerrain() const
{
    TTerrainType native = eTerrainNone;
    for (int i = 0; i < ARMY_GROUP_SLOT_COUNT; ++i) {
        TCreatureType creature = armies[i];
        if (creature != eCreatureNone) {
            TTerrainType terrain = townManager::GetNativeTerrain(
                gpGame->get_creature_alignment(creature));
            if (native != eTerrainNone) {
                if (terrain != native)
                    return eTerrainNone;
            } else
                native = terrain;
        }
    }
    return native;
}

int armyGroup::GetFirstEmptySlot() const
{
    for (int i = 0; i < ARMY_GROUP_SLOT_COUNT; ++i) {
        if (armies[i] == eCreatureNone)
            return i;
    }
    return -1;
}

void armyGroup::JoinStack(int from, int into)
{
    numTroops[into] += numTroops[from];
    Dismiss(from);
}

bool armyGroup::SplitOffOne(int slot)
{
    if (armies[slot] == eCreatureNone || numTroops[slot] == 1)
        return false;
    int empty = GetFirstEmptySlot();
    if (empty == -1)
        return false;
    armies[empty] = armies[slot];
    numTroops[empty] = 1;
    --numTroops[slot];
    return true;
}

bool armyGroup::SplitInHalf(int slot)
{
    if (armies[slot] == eCreatureNone || numTroops[slot] == 1)
        return false;
    int empty = GetFirstEmptySlot();
    if (empty == -1)
        return false;
    armies[empty] = armies[slot];
    numTroops[empty] = numTroops[slot] / 2;
    numTroops[slot] -= numTroops[empty];
    return true;
}

// Stacks of a single creature stay as they are. The others share the
// total; the first stacks in slot order take the remainder, one each.
// Once they are even, the creature takes the first empty slot too:
//
//     Imp 9, Imp 1, Imp 4, empty   ->  Imp 7, Imp 1, Imp 6, empty
//     Imp 7, Imp 1, Imp 6, empty   ->  Imp 5, Imp 1, Imp 4, Imp 4
bool armyGroup::SplitEvenly(int slot)
{
    TCreatureType creature = armies[slot];
    if (creature == eCreatureNone || numTroops[slot] == 1)
        return false;
    for (;;) {
        bool shared[ARMY_GROUP_SLOT_COUNT];
        int total = 0;
        int stacks = 0;
        int i;
        for (i = 0; i < ARMY_GROUP_SLOT_COUNT; ++i) {
            shared[i] = armies[i] == creature && numTroops[i] != 1;
            if (shared[i]) {
                total += numTroops[i];
                ++stacks;
            }
        }
        int share[ARMY_GROUP_SLOT_COUNT];
        int remainder = total % stacks;
        bool even = true;
        for (i = 0; i < ARMY_GROUP_SLOT_COUNT; ++i) {
            if (!shared[i])
                continue;
            share[i] = total / stacks;
            if (remainder != 0) {
                ++share[i];
                --remainder;
            }
            if (share[i] != numTroops[i])
                even = false;
        }
        if (!even) {
            for (i = 0; i < ARMY_GROUP_SLOT_COUNT; ++i) {
                if (shared[i])
                    numTroops[i] = share[i];
            }
            return true;
        }
        int empty = GetFirstEmptySlot();
        if (empty == -1)
            return false;
        armies[empty] = creature;
        numTroops[empty] = 0;
    }
}

bool armyGroup::Combine(int slot)
{
    if (armies[slot] == eCreatureNone)
        return false;
    bool changed = false;
    for (int i = 0; i < ARMY_GROUP_SLOT_COUNT; ++i) {
        if (i != slot && armies[i] == armies[slot]) {
            JoinStack(i, slot);
            changed = true;
        }
    }
    return changed;
}

// The slot of this army that a stack of creature from slot lands on,
// or -1 when there is no room.
int armyGroup::FindLanding(int slot, TCreatureType creature,
                           EStackLanding landing) const
{
    int sameCreature = -1;
    int i;
    for (i = 0; i < ARMY_GROUP_SLOT_COUNT; ++i) {
        if (armies[i] == creature) {
            sameCreature = i;
            break;
        }
    }
    int freeSlot = armies[slot] == eCreatureNone ? slot : GetFirstEmptySlot();
    if (landing == LAND_IN_SAME_SLOT)
        return freeSlot != -1 ? freeSlot : sameCreature;
    if (sameCreature == -1)
        return freeSlot;
    // A single creature is often a scout: join a larger stack.
    if (numTroops[sameCreature] == 1) {
        for (i = 0; i < ARMY_GROUP_SLOT_COUNT; ++i) {
            if (armies[i] == creature && numTroops[i] > 1)
                return i;
        }
    }
    return sameCreature;
}

bool armyGroup::MoveStack(int slot, armyGroup& destination,
                          EStackLanding landing, bool keepLast)
{
    if (slot < 0 || armies[slot] == eCreatureNone)
        return false;
    int moving = numTroops[slot];
    if (keepLast && GetNumArmies() == 1) {
        if (moving == 1)
            return false;
        --moving;
    }
    int target = destination.FindLanding(slot, armies[slot], landing);
    if (target == -1)
        return false;
    if (destination.armies[target] == eCreatureNone) {
        destination.armies[target] = armies[slot];
        destination.numTroops[target] = moving;
    } else {
        destination.numTroops[target] += moving;
    }
    if (moving == numTroops[slot])
        Dismiss(slot);
    else
        numTroops[slot] -= moving;
    return true;
}

// How far a creature is upgraded, for the order of a whole-army move:
// 1 for the upgraded half of each town and Conflux pair, 3 for the
// four dragons of the Armageddon's Blade, 0 for the rest.
static int GetUpgradeRank(TCreatureType creature)
{
    if ((creature >= eCreaturePikeman && creature <= eCreatureChaosHydra)
        || (creature >= eCreaturePixie && creature <= eCreaturePhoenix))
        return creature & 1;
    if (creature >= eCreatureAzureDragon && creature <= eCreatureRustDragon)
        return 3;
    return 0;
}

// Higher level first, then the higher upgrade, then the faster one.
static bool IsStrongerStack(TCreatureType creature, TCreatureType than)
{
    const TCreatureTypeTraits& a = akCreatureTypeTraits[creature];
    const TCreatureTypeTraits& b = akCreatureTypeTraits[than];
    if (a.level != b.level)
        return a.level > b.level;
    if (GetUpgradeRank(creature) != GetUpgradeRank(than))
        return GetUpgradeRank(creature) > GetUpgradeRank(than);
    return a.speed > b.speed;
}

void armyGroup::MoveArmy(armyGroup& destination, EStackLanding landing,
                         bool keepLast, int keepSlot)
{
    // The slots by strength; equal stacks keep their slot order.
    int order[ARMY_GROUP_SLOT_COUNT];
    int stacks = 0;
    int i;
    for (i = 0; i < ARMY_GROUP_SLOT_COUNT; ++i) {
        if (armies[i] == eCreatureNone)
            continue;
        int at = stacks++;
        while (at > 0 && IsStrongerStack(armies[i], armies[order[at - 1]])) {
            order[at] = order[at - 1];
            --at;
        }
        order[at] = i;
    }
    if (stacks == 0)
        return;
    if (!keepLast) {
        for (i = 0; i < stacks; ++i)
            MoveStack(order[i], destination, landing, false);
        return;
    }
    // The stack that keeps a creature trades places with the last one.
    if (keepSlot >= 0 && armies[keepSlot] != eCreatureNone) {
        for (i = 0; i < stacks; ++i) {
            if (order[i] == keepSlot) {
                order[i] = order[stacks - 1];
                order[stacks - 1] = keepSlot;
                break;
            }
        }
    }
    for (i = 0; i < stacks - 1; ++i)
        MoveStack(order[i], destination, landing, false);
    MoveStack(order[stacks - 1], destination, landing, true);
}

bool armyGroup::MoveOne(int slot, armyGroup& destination)
{
    if (armies[slot] == eCreatureNone || numTroops[slot] == 1)
        return false;
    int empty = destination.GetFirstEmptySlot();
    if (empty == -1)
        return false;
    destination.armies[empty] = armies[slot];
    destination.numTroops[empty] = 1;
    --numTroops[slot];
    return true;
}

bool armyGroup::GiveOne(int slot, armyGroup& destination)
{
    TCreatureType creature = armies[slot];
    if (creature == eCreatureNone || numTroops[slot] == 1)
        return false;
    int target = -1;
    for (int i = 0; i < ARMY_GROUP_SLOT_COUNT; ++i) {
        if (destination.armies[i] == creature
            && (target == -1
                || destination.numTroops[i] > destination.numTroops[target]))
            target = i;
    }
    if (target == -1) {
        target = destination.GetFirstEmptySlot();
        if (target == -1)
            return false;
        destination.armies[target] = creature;
        destination.numTroops[target] = 0;
    }
    ++destination.numTroops[target];
    --numTroops[slot];
    return true;
}

bool armyGroup::MoveAllButOne(int slot, armyGroup& destination,
                              int destinationSlot)
{
    TCreatureType creature = armies[slot];
    if (creature == eCreatureNone || numTroops[slot] < 2)
        return false;
    TCreatureType there = destination.armies[destinationSlot];
    if (there != eCreatureNone && there != creature)
        return false;
    if (there == eCreatureNone) {
        destination.armies[destinationSlot] = creature;
        destination.numTroops[destinationSlot] = 0;
    }
    destination.numTroops[destinationSlot] += numTroops[slot] - 1;
    numTroops[slot] = 1;
    return true;
}

// Unlike Swap, the counts keep all their digits.
void armyGroup::SwapArmies(armyGroup& other)
{
    for (int i = 0; i < ARMY_GROUP_SLOT_COUNT; ++i) {
        std::swap(armies[i], other.armies[i]);
        std::swap(numTroops[i], other.numTroops[i]);
    }
}

bool armyGroup::AddToLargestStack(TCreatureType creature, int count)
{
    int target = -1;
    for (int slot = 0; slot < ARMY_GROUP_SLOT_COUNT; ++slot) {
        if (armies[slot] == creature
            && (target == -1 || numTroops[slot] > numTroops[target]))
            target = slot;
    }
    if (target == -1) {
        target = GetFirstEmptySlot();
        if (target == -1)
            return false;
        armies[target] = creature;
        numTroops[target] = 0;
    }
    numTroops[target] += count;
    return true;
}
