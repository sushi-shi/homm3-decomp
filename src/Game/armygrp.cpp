#include "text.h"
#include "va.h"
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
#include "spelldefs.h"
#include "terrain.h"
#include "textntry.h"
#include "textwdgt.h"
#include "town.h"
#include "townmgr.h"
#include "widget.h"
#include "winmgr.h"

// Name fits retail's .bss order; no native spelling.
DATA(0x00693878)
static TSplitWindow* g_armySplitWindow;

VA(0x004496a0, 0x16)
DC_ADDRESS(0x04dae4, 0x22)
MAC_ADDRESS(0x056454, 0x94)
OD_ADDRESS(0x488b30, 0x3f)
DC_LOC(54, 4)
bool armyGroup::HasCreatures() const
{
    for (int i = 0; i < ARMY_GROUP_SLOT_COUNT; ++i) {
        if (armies[i] != eCreatureNone)
            return true;
    }
    return false;
}

DC_ADDRESS(0x04db08, 0x80)
MAC_ADDRESS(0x0564e8, 0xf4)
DC_LOC(62, 18)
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

VA(0x004496c0, 0xC3)
DC_ADDRESS(0x04db88, 0x2e)
MAC_ADDRESS(0x0565dc, 0x50)
OD_ADDRESS(0x488c70, 0x4e)
DC_LOC(82, 5)
void SplitSliderCallback(int state, heroWindow* parent_window)
{
    g_armySplitWindow->m_destinationTroops =
        state + g_armySplitWindow->m_minimumTransfer;
    g_armySplitWindow->m_sourceTroops =
        g_armySplitWindow->m_totalTroops - g_armySplitWindow->m_destinationTroops;
    g_armySplitWindow->UpdateSplitArmy(true);
}

VA(0x00449790, 0x65B)
DC_ADDRESS(0x04dbb8, 0x564)
MAC_ADDRESS(0x05662c, 0xb2c)
OD_ADDRESS(0x488ce0, 0x78d)
DC_LOC(90, 42)
TSplitWindow::TSplitWindow(int x2, int y2, TCreatureType thisArmy)
    : CAdvPopup(x2, y2, 0x12a, 0x151,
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

VA_COMPGEN(0x00449df0, 0x21, SCALAR_DELETING_DTOR, TSplitWindow)

VA_COMPGEN(0x0044c680, 0x60, BITSET_SET, Bitset9)

VA(0x00449e20, 0x6B)
DC_ADDRESS(0x04e11c, 0x62)
MAC_ADDRESS(0x057158, 0xac)
OD_ADDRESS(0x4896a0, 0xa8)
DC_LOC(135, 5)
TSplitWindow::~TSplitWindow()
{
    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it)
        delete *it;
}

VA(0x00449e90, 0x2EF)
DC_ADDRESS(0x04e180, 0x206)
MAC_ADDRESS(0x057204, 0x318)
DC_LOC(143, 63)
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

DC_ADDRESS(0x04e388, 0xa0)
MAC_ADDRESS(0x05751c, 0x118)
DC_LOC(208, 19)
void TSplitWindow::SetRolloverText(int codeY)
{
    switch (codeY) {
    case DIALOG_RETURN_OK:
        sprintf(gText,
                (*GameText)[GENERAL_TEXT_SPLIT_CREATURE_ROLLOVER_FORMAT],
                akCreatureTypeTraits[m_creature].m_plural_name);
        break;
    case DIALOG_RETURN_CANCEL:
        sprintf(gText,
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

VA(0x0044a180, 0x2DF)
DC_ADDRESS(0x04e428, 0x21a)
MAC_ADDRESS(0x057634, 0x280)
DC_LOC(229, 104)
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

            // Retail bug: a typed number ignores the two limits. Splitting a
            // hero's only stack, you can type all of it away and the window
            // shows 0 left, but OK keeps one. Where the other side must keep
            // one, the slider lands one step too far. The next click on its
            // right arrow moves two creatures, on its left arrow none.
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

VA(0x0044a460, 0x55)
MAC_ADDRESS(0x0578b4, 0x108)
OD_ADDRESS(0x489f60, 0xdd)
const std::bitset<kNumTownTypes>& get_angelic_alliance_alignment_mask()
{
    // With Angelic Alliance, troops from these towns count as one alignment.
    DATA_COMPGEN_GUARD(0x0069385c, resultGuard, result)
    DATA(0x00693884)
    static std::bitset<kNumTownTypes> result;
    DATA(0x00693890)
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
VA(0x0044a4d0, 0x52E)
DC_ADDRESS(0x04e644, 0x3f2)
MAC_ADDRESS(0x0579bc, 0x574)
DC_LOC(341, 238)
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

VA(0x0044aa00, 0x3A)
DC_ADDRESS(0x04ea38, 0x40)
MAC_ADDRESS(0x057f30, 0x90)
DC_LOC(585, 10)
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

VA(0x0044aa40, 0x3A)
DC_ADDRESS(0x04ea78, 0x40)
MAC_ADDRESS(0x057fc0, 0x90)
DC_LOC(601, 10)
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

VA(0x0044aa80, 0x1F)
DC_ADDRESS(0x04eab8, 0x16)
MAC_ADDRESS(0x058050, 0x30)
OD_ADDRESS(0x48aa00, 0x1e)
DC_LOC(616, 3)
armyGroup::armyGroup()
{
    Initialize();
}

VA(0x0044aaa0, 0x5A)
DC_ADDRESS(0x04ead0, 0x5a)
MAC_ADDRESS(0x058080, 0x8c)
OD_ADDRESS(0x48aa30, 0x7f)
DC_LOC(622, 11)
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

VA(0x0044ab00, 0x1D)
DC_ADDRESS(0x04eb2c, 0x24)
MAC_ADDRESS(0x05810c, 0x40)
OD_ADDRESS(0x48aad0, 0x36)
DC_LOC(636, 10)
void armyGroup::Initialize()
{
    memset(armies, eCreatureNone, sizeof(armies));
    memset(numTroops, 0, sizeof(numTroops));
}

VA(0x0044ab20, 0x3A)
DC_ADDRESS(0x04eb50, 0x36)
MAC_ADDRESS(0x05814c, 0x48)
OD_ADDRESS(0x48ab20, 0x5e)
DC_LOC(653, 12)
bool armyGroup::HasAllUndead() const
{
    for (int i = 0; i < ARMY_GROUP_SLOT_COUNT; ++i) {
        if (armies[i] != eCreatureNone
                && !(akCreatureTypeTraits[armies[i]].attributes & creatureUndead))
            return false;
    }
    return true;
}

DC_ADDRESS(0x04eb88, 0x36)
MAC_ADDRESS(0x058194, 0x48)
DC_LOC(668, 10)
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

VA(0x0044ab60, 0x19)
DC_ADDRESS(0x04ebc0, 0x10)
MAC_ADDRESS(0x0581dc, 0x1c)
OD_ADDRESS(0x48ac20, 0x30)
DC_LOC(684, 3)
void armyGroup::Dismiss(int whichIndex)
{
    armies[whichIndex] = eCreatureNone;
    numTroops[whichIndex] = 0;
}

VA(0x0044ab80, 0x21)
DC_ADDRESS(0x04ebd0, 0x20)
MAC_ADDRESS(0x0581f8, 0x94)
OD_ADDRESS(0x48ac60, 0x43)
DC_LOC(691, 8)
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
VA(0x0044abb0, 0x97)
DC_ADDRESS(0x04ebf0, 0xa6)
MAC_ADDRESS(0x05828c, 0x17c)
DC_LOC(706, 33)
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

// Dead in retail (never called; SoD 3.1 /Od 0x48ade0, unconfirmed in Complete):
// GetMorale groups towns for the Angelic Alliance before applying this bonus.
DC_ADDRESS(0x04ec98, 0x16)
OD_ADDRESS(0x48ade0, 0x28)
DC_LOC(748, 11)
int armyGroup::GetHomogeneityMoraleAdjust() const
{
    int alignments = GetAlignments(NULL);
    return 2 - alignments;
}

VA(0x0044ac50, 0x2E)
DC_ADDRESS(0x04ecb0, 0x2a)
MAC_ADDRESS(0x058408, 0xcc)
OD_ADDRESS(0x48ae20, 0x52)
DC_LOC(768, 11)
int armyGroup::CanJoin(int monType) const
{
    for (int i = 0; i < ARMY_GROUP_SLOT_COUNT; ++i) {
        if (armies[i] == monType || armies[i] == eCreatureNone)
            return 1;
    }
    return 0;
}

VA(0x0044ac80, 0x39)
DC_ADDRESS(0x04ecdc, 0x4a)
MAC_ADDRESS(0x0584d4, 0x54)
DC_LOC(785, 13)
long armyGroup::get_AI_value() const
{
    long value = 0;
    for (short i = 0; i < ARMY_GROUP_SLOT_COUNT; ++i) {
        if (armies[i] != eCreatureNone)
            value += akCreatureTypeTraits[armies[i]].AI_value * numTroops[i];
    }
    return value;
}

VA(0x0044acc0, 0x14)
DC_ADDRESS(0x04ed28, 0x24)
MAC_ADDRESS(0x058528, 0x7c)
OD_ADDRESS(0x48af30, 0x4c)
DC_LOC(804, 9)
int armyGroup::GetNumArmies() const
{
    int numArmies = 0;
    for (int i = 0; i < ARMY_GROUP_SLOT_COUNT; ++i) {
        if (armies[i] != eCreatureNone)
            ++numArmies;
    }
    return numArmies;
}

VA(0x0044ace0, 0x76)
DC_ADDRESS(0x04ed4c, 0x80)
MAC_ADDRESS(0x0585a4, 0x16c)
DC_LOC(819, 42)
int armyGroup::Add(int armyType, int newNumTroops, int newIndex)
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
    armies[newIndex] = static_cast<TCreatureType>(armyType);
    if (numTroops[newIndex] < 0)
        numTroops[newIndex] = 0;
    numTroops[newIndex] += newNumTroops;
    return 1;
}

VA(0x0044ad60, 0x36)
DC_ADDRESS(0x04edcc, 0x3a)
MAC_ADDRESS(0x058710, 0x3c)
OD_ADDRESS(0x48b090, 0x70)
DC_LOC(865, 18)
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

// Dead in retail (never called; SoD 3.1 /Od 0x48b120, unconfirmed in Complete):
// roll for each troop and spare the first stack's last unit below a 99.9% rate.
DC_ADDRESS(0x04ee08, 0x180)
OD_ADDRESS(0x48b120, 0x136)
DC_LOC(885, 32)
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

VA(0x0044ada0, 0x16)
DC_ADDRESS(0x04ef88, 0x2e)
MAC_ADDRESS(0x05874c, 0x94)
OD_ADDRESS(0x48b2b0, 0x53)
DC_LOC(921, 10)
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

VA(0x0044adc0, 0x20)
DC_ADDRESS(0x04efb8, 0x32)
MAC_ADDRESS(0x0587e0, 0x94)
OD_ADDRESS(0x48b320, 0x57)
DC_LOC(935, 10)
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

VA(0x0044ade0, 0x79)
DC_ADDRESS(0x04efec, 0x8a)
MAC_ADDRESS(0x058874, 0xd0)
OD_ADDRESS(0x48b390, 0xb6)
DC_LOC(949, 18)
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

VA(0x0044ae60, 0x29A)
DC_ADDRESS(0x04f078, 0xe8)
MAC_ADDRESS(0x058944, 0x21c)  // MAC_ABSTRACTION_FROM(tokens1:d9fa6c33b77e,90.7407): HasBuilding preserves the get_building_mask accessor beneath the restored town-gate call; its expanded 64-bit return changes PPC allocation.
DC_LOC(977, 45)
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

VA(0x0044b100, 0x1C9)
DC_ADDRESS(0x04f160, 0xac)
MAC_ADDRESS(0x058b60, 0x270)
DC_LOC(1030, 33)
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

VA(0x0044b2d0, 0xEB)
DC_ADDRESS(0x04f20c, 0xdc)
MAC_ADDRESS(0x058dd0, 0x178)
DC_LOC(1072, 33)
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

VA(0x0044b3c0, 0xED)
DC_ADDRESS(0x04f2e8, 0x3e)
MAC_ADDRESS(0x058f48, 0x178)
DC_LOC(1113, 2)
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

VA(0x0044b4b0, 0x162)
DC_ADDRESS(0x04f328, 0xa4)
MAC_ADDRESS(0x0590c0, 0x140)
DC_LOC(1124, 54)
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
    // Retail bug: the rest is rounded down, so a weak spell can do no
    // damage at all to Gold and Diamond Golems. An ordinary attack does at
    // least 1.
    case eCreatureGoldGolem:
        damage = damage * 15 / 100;
        break;
    case eCreatureDiamondGolem:
        damage /= 20;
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
VA(0x0044b620, 0x1FE)
DC_ADDRESS(0x04f3cc, 0x21e)
MAC_ADDRESS(0x059200, 0x3c4)
DC_LOC(1182, 88)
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
VA(0x0044b820, 0x140)
DC_ADDRESS(0x04f5ec, 0x11a)
MAC_ADDRESS(0x0595c4, 0x170)
DC_LOC(1276, 60)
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

VA(0x0044b960, 0x859)
DC_ADDRESS(0x04f708, 0x3aa)
MAC_ADDRESS(0x059734, 0x714)
DC_LOC(1347, 105)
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
                "\n%s +1", GetBuildingName(ownerTown->townType, TAVERN_ID));
        if (ownerTown->townType == eTownCastle
            && ownerTown->HasBuilding(const_brotherhood_of_the_sword, true))
            result += format_string(
                "\n%s +2", GetBuildingName(ownerTown->townType,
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

VA(0x0044c1c0, 0x3C5)
DC_ADDRESS(0x04fab4, 0x1e2)
MAC_ADDRESS(0x059e48, 0x3a8)
DC_LOC(1464, 44)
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

VA(0x0044c590, 0x76)
DC_ADDRESS(0x04fc98, 0x9c)
MAC_ADDRESS(0x05a1f0, 0x90)
OD_ADDRESS(0x48cf20, 0x7f)
DC_LOC(1516, 30)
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

VA_COMPGEN(0x0044c610, 0x67, BITSET_REFERENCE_ASSIGN, bitset9)

VA_COMPGEN(0x0044c6e0, 0x17, BITSET_TIDY, bitset9)
