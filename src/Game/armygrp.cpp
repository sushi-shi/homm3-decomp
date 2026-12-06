#include "text.h"
#include "includes.h"

#include <algorithm>
#include <bitset>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "armygrp.h"

#include "advmgr.h"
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

const char* CreatureBackgroundNames[10] = {
    "CrBkgNeu.pcx", "CrBkgCas.pcx", "CrBkgRam.pcx", "CrBkgTow.pcx",
    "CrBkgInf.pcx", "CrBkgNec.pcx", "CrBkgDun.pcx", "CrBkgStr.pcx",
    "CrBkgFor.pcx", "CrBkgEle.pcx"
};

static TSplitWindow* g_splitWindow;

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
        DrawWindow(true, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
}

void SplitSliderCallback(int state, heroWindow* parent_window)
{
    g_splitWindow->m_destinationTroops =
        g_splitWindow->m_minimumTransfer + state;
    g_splitWindow->m_sourceTroops =
        g_splitWindow->m_totalTroops - g_splitWindow->m_destinationTroops;
    g_splitWindow->UpdateSplitArmy(true);
}

TSplitWindow::TSplitWindow(int x2, int y2, TCreatureType thisArmy)
    : CAdvPopup(x2, y2, 0x12a, 0x151,
                SAVEBACK | DROP_SHADOW)
{
    m_creature = thisArmy;
    Widgets.reserve(13);

    Widgets.push_back(new bitmapBorder(
        0, 0, width, height, 0, "GPuCrDiv.pcx", 0x800));

    sprintf(gText,
            (*GameText)[GENERAL_TEXT_SPLIT_CREATURE_ROLLOVER_FORMAT],
            akCreatureTypeTraits[m_creature].m_plural_name);
    Widgets.push_back(new textWidget(
        0, 20, width, 30, gText, "bigfont.fnt", font::HEADING,
        1, font::CENTER_JUSTIFIED, 0, 8));

    strcpy(gText, CreatureBackgroundNames[
        gpGame->getAlignment(m_creature) + 1]);

    Widgets.push_back(new bitmapBorder(
        20, 54, 100, 130, -1, gText, 0x800));
    Widgets.push_back(new bitmapBorder(
        177, 54, 100, 130, -1, gText, 0x800));

    strcpy(gText, akCreatureTypeTraits[m_creature].m_sprite_name);
    Widgets.push_back(new iconWidget(
        20, 54, 100, 130, 2, gText, 0, 2, false, 0,
        iconWidget::ICON_STYLE_CREATURE));
    Widgets.push_back(new iconWidget(
        177, 54, 100, 130, 3, gText, 0, 2, false, 0,
        iconWidget::ICON_STYLE_CREATURE));

    m_sourceEntry = new textEntryWidget(
        20, 218, 101, 37, 10, "99999", "bigfont.fnt", font::WHITE, 5,
        NULL, 0, SPLIT_WIDGET_SOURCE_ENTRY, 0, 4, 0, 0);
    Widgets.push_back(m_sourceEntry);
    m_destinationEntry = new textEntryWidget(
        177, 218, 101, 37, 10, "99999", "bigfont.fnt", font::WHITE, 5,
        NULL, 0, SPLIT_WIDGET_DESTINATION_ENTRY, 0, 4, 0, 0);
    Widgets.push_back(m_destinationEntry);

    m_splitSlider = new slider(
        21, 194, 257, 16, 6, 10, SplitSliderCallback,
        slider::BROWN, 0, false);
    Widgets.push_back(m_splitSlider);

    Widgets.push_back(new bitmapBorder(
        8, 312, 282, 17, 7, "StatBar.pcx", 0x800));
    Widgets.push_back(new textWidget(
        8, 312, 282, 17, NULL, "smalfont.fnt", font::PRIMARY,
        8, font::CENTER_JUSTIFIED, 0, 8));

    Widgets.push_back(new button(
        20, 263, 64, 32, DIALOG_RETURN_OK,
        "iOk6432.def", 0, 1, true, KEYCODE_ENTER, 2));
    Widgets.push_back(new button(
        214, 263, 64, 30, DIALOG_RETURN_CANCEL,
        "iCancel.def", 0, 1, true, KEYCODE_ESCAPE, 2));

    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, -1);
        else
            MemError();
    }
}

TSplitWindow::~TSplitWindow()
{
    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            delete *it;
    }
}

void armyGroup::SplitArmy(int srcIndex, armyGroup* ag, int destIndex, bool inSrcRestricted, bool inDestRestricted)
{
    g_splitWindow = new TSplitWindow(177, 20, armies[srcIndex]);
    if (!g_splitWindow)
        MemError();

    g_splitWindow->m_sourceTroops = numTroops[srcIndex];
    g_splitWindow->m_destinationTroops = ag->numTroops[destIndex];
    g_splitWindow->m_totalTroops =
        g_splitWindow->m_sourceTroops + g_splitWindow->m_destinationTroops;

    message msg;
    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_SET_PLAYER_PALETTE_COLORS;
    msg.codeY = 0;
    msg.extra = gpGame->GetLocalPlayerGamePos();
    g_splitWindow->BroadcastMessage(msg);

    msg.codeX = widget::WIDGET_SET_SLIDER_RESOLUTION;
    msg.codeY = 6;
    if ((inSrcRestricted && GetNumArmies() == 1)
        || (inDestRestricted && ag->GetNumArmies() == 1)) {
        g_splitWindow->m_sourceMustKeep = 1;
        msg.extra = g_splitWindow->m_totalTroops;
    } else {
        g_splitWindow->m_sourceMustKeep = 0;
        msg.extra = g_splitWindow->m_totalTroops + 1;
    }
    g_splitWindow->BroadcastMessage(msg);

    if (inDestRestricted && ag->GetNumArmies() == 1)
        g_splitWindow->m_minimumTransfer = 1;
    else
        g_splitWindow->m_minimumTransfer = 0;

    msg.codeX = widget::WIDGET_SET_SLIDER_STATE;
    msg.extra = g_splitWindow->m_destinationTroops
        - g_splitWindow->m_minimumTransfer;
    g_splitWindow->BroadcastMessage(msg);

    g_splitWindow->m_destinationEntry->SetFocus(true);
    g_splitWindow->UpdateSplitArmy(false);
    g_splitWindow->DoModal(false);

    if (gpWindowManager->dialogReturn == DIALOG_RETURN_OK) {
        int maximumTransfer = g_splitWindow->m_totalTroops
            - g_splitWindow->m_sourceMustKeep;
        g_splitWindow->m_destinationTroops = limit(
            g_splitWindow->m_minimumTransfer,
            g_splitWindow->m_destinationTroops,
            maximumTransfer);

        ag->armies[destIndex] = armies[srcIndex];
        ag->numTroops[destIndex] = g_splitWindow->m_destinationTroops;
        if (!ag->numTroops[destIndex])
            ag->armies[destIndex] = eCreatureNone;

        numTroops[srcIndex] = g_splitWindow->m_totalTroops
            - g_splitWindow->m_destinationTroops;
        if (!numTroops[srcIndex])
            armies[srcIndex] = eCreatureNone;
    }

    delete g_splitWindow;
}

void TSplitWindow::SetRolloverText(int codeY)
{
    switch (codeY) {
    case DIALOG_RETURN_CANCEL:
        sprintf(gText,
                GameText->GetText(GENERAL_TEXT_SPLIT_CANCEL_ROLLOVER));
        break;
    case DIALOG_RETURN_OK:
        sprintf(gText,
                GameText->GetText(GENERAL_TEXT_SPLIT_CREATURE_ROLLOVER_FORMAT),
                akCreatureTypeTraits[m_creature].m_plural_name);
        break;
    default:
        strcpy(gText, "");
        break;
    }

    BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_TEXT, 8, int(gText));
    DrawWindow(false, 7, 8);
    gpWindowManager->UpdateScreen(x + 8, y + 312, 282, 17);
}

int TSplitWindow::WindowHandler(message& msg)
{
    bool closeDialog = false, updateArmy = false;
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
            updateArmy = true;
            break;

        case widget::WIDGET_DESELECT:
            switch (msg.codeY) {
            case DIALOG_RETURN_CLOSE:
            case DIALOG_RETURN_CANCEL:
                gpWindowManager->dialogReturn = msg.codeY;
                break;
            case DIALOG_RETURN_OK:
                gpWindowManager->dialogReturn = DIALOG_RETURN_OK;
                break;
            default:
                return MESSAGE_DISPATCH_CONSUME;
            }
            closeDialog = true;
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

    if (closeDialog == true) {
        msg.codeY = widget::WIDGET_END_DIALOG;
        msg.codeX = widget::WIDGET_END_DIALOG;
        return MESSAGE_DISPATCH_FORWARD;
    }
    if (updateArmy)
        UpdateSplitArmy(true);
    return MESSAGE_DISPATCH_CONSUME;
}

const std::bitset<kNumTownTypes>& getAngelicAllianceAlignments()
{
    static std::bitset<kNumTownTypes> groupedAlignments;
    static bool groupedAlignmentsBuilt = false;
    if (!groupedAlignmentsBuilt) {
        groupedAlignments[TOWN_CASTLE] = true;
        groupedAlignments[TOWN_RAMPART] = true;
        groupedAlignments[TOWN_TOWER] = true;
        groupedAlignments[TOWN_FORTRESS] = true;
        groupedAlignments[TOWN_STRONGHOLD] = true;
        groupedAlignmentsBuilt = true;
    }
    return groupedAlignments;
}

// The two switches share branch destinations: Resurrection only tests
// undead; Bless adds the damage-high test used by Fortune/Misfortune/Slayer;
// Precision shares Forgetfulness's shooter test. Stone tests the Troglodyte
// pair; Poison tests living and the Gargoyle pair. Diamond Golems take the
// normal path, Green/Red/Azure Dragons level <= 3, Gold level <= 4, and
// Black/Magic Elemental the unconditional zero path. The arrow-tower
// rejection is independent of the siege-weapon trait.
float get_spell_work_chance(SpellID spell, TCreatureType target_army_type, const hero* const casting_hero, const hero* const target_hero)
{
    float chance;
    const TCreatureTypeTraits* creatureRec = &akCreatureTypeTraits[target_army_type];
    unsigned int attrs = creatureRec->attributes;
    const TSpellTraits* spellRec = &akSpellTraits[spell];
    if (target_hero && spellRec->m_level <= 4
        && target_hero->IsWieldingArtifact(eArtifactPowerOfTheDragonFather))
        return 0.0f;  // Power of the Dragon Father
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
        // fall through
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
    case eSpellResurrection:
        if (attrs & creatureUndead)
            return 0.0f;
        break;
    case eSpellBless:
        if (attrs & creatureUndead)
            return 0.0f;
        // fall through
    case eSpellFortune:
    case eSpellMisfortune:
    case eSpellSlayer:
        if (creatureRec->damageHighBound == 0)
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
    case eSpellDestroyUndead:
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
    case eSpellStone:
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
        case eCreatureCrystalDragon:
            chance = 0.8f;
            break;
        case eCreatureBattleDwarf:
            chance = 0.6f;
            break;
        case eCreatureAirElemental:
        case eCreatureStormElemental:
            if (spell == eSpellMeteorShower || spell == eSpellBlind)
                return 0.0f;
            break;
        case eCreatureEarthElemental:
        case eCreatureMagmaElemental:
            if (spell == eSpellArmageddon || spell == eSpellLightningBolt
                || spell == eSpellChainLightning
                || spell == eSpellTitansLightningBolt)
                return 0.0f;
            break;
        case eCreatureWaterElemental:
        case eCreatureIceElemental:
            if (spell == eSpellIceBolt || spell == eSpellFrostRing)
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

int armyGroup::save(TAbstractFile* outfile)
{
    if (outfile->write(armies, sizeof(armies)) < sizeof(armies))
        return -1;
    if (outfile->write(numTroops, sizeof(numTroops)) < sizeof(numTroops))
        return -1;
    return 0;
}

int armyGroup::load(TAbstractFile* infile)
{
    if (infile->read(armies, sizeof(armies)) < sizeof(armies))
        return -1;
    if (infile->read(numTroops, sizeof(numTroops)) < sizeof(numTroops))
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
        int share = amount / (ARMY_GROUP_SLOT_COUNT - i);
        numTroops[i] = share;
        amount -= share;
    }
}

void armyGroup::Initialize()
{
    memset(armies, 0xFF, sizeof(armies));
    memset(numTroops, 0, sizeof(numTroops));
}

bool armyGroup::HasAllUndead() const
{
    for (int i = 0; i < ARMY_GROUP_SLOT_COUNT; ++i) {
        if (armies[i] == eCreatureNone)
            continue;
        if (!(akCreatureTypeTraits[armies[i]].attributes & creatureUndead))
            return false;
    }
    return true;
}

bool armyGroup::HasSomeUndead() const
{
    for (int i = 0; i < ARMY_GROUP_SLOT_COUNT; ++i) {
        if (armies[i] == eCreatureNone)
            continue;
        if (akCreatureTypeTraits[armies[i]].attributes & creatureUndead)
            return true;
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

// The creature is named once, through getCreatureAlignment. Its ten byte
// stores use counted std::fill_n.
int armyGroup::GetAlignments(unsigned char* alignments) const
{
    unsigned char local[kNumTownTypes + 1];
    if (!alignments)
        alignments = local;
    std::fill_n(alignments, sizeof(local), 0);
    for (int i = 0; i < ARMY_GROUP_SLOT_COUNT; ++i) {
        TCreatureType creature = armies[i];
        if (creature == eCreatureNone)
            continue;
        const TCreatureTypeTraits& traits = akCreatureTypeTraits[creature];
        if (traits.attributes & creatureSiegeWeapon)
            continue;
        int alignment = gpGame->getAlignment(creature);
        alignments[alignment + 1]++;
    }
    int count = 0;
    for (int j = 0; j < kNumTownTypes + 1; ++j) {
        if (alignments[j] > 0)
            ++count;
    }
    return count;
}

// Complete getMorale additionally groups allied alignments before applying
// this adjustment.
int armyGroup::GetHomogeneityMoraleAdjust() const
{
    return 2 - GetAlignments(NULL);
}

int armyGroup::CanJoin(int monType) const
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
    for (int i = 0; i < ARMY_GROUP_SLOT_COUNT; ++i) {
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

int armyGroup::Add(int armyType, int newNumTroops, int newIndex)
{
    if (newIndex == -1) {
        for (int i = 0; i < ARMY_GROUP_SLOT_COUNT; ++i) {
            if (armies[i] == armyType) {
                newIndex = i;
                break;
            }
        }
    }
    if (newIndex == -1) {
        for (int i = 0; i < ARMY_GROUP_SLOT_COUNT; ++i) {
            if (armies[i] == eCreatureNone) {
                newIndex = i;
                break;
            }
        }
    }
    if (newIndex == -1)
        return 0;
    armies[newIndex] = static_cast<TCreatureType>(armyType);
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
    short troops = numTroops[srcIndex];
    numTroops[srcIndex] = destGroup->numTroops[destIndex];
    destGroup->numTroops[destIndex] = troops;
}

void armyGroup::DamageGroup(float casualtyRate)
{
    int limit = static_cast<int>(casualtyRate * 100.0);
    bool first = true;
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
                Dismiss(slot);
            }
            first = false;
        } else {
            numTroops[slot] = 0;
        }
    }
}

int armyGroup::get_creature_total() const
{
    int total = 0;
    for (int i = 0; i < ARMY_GROUP_SLOT_COUNT; i++) {
        if (armies[i] != eCreatureNone)
            total += numTroops[i];
    }
    return total;
}

int armyGroup::get_creature_total(TCreatureType monType) const
{
    int total = 0;
    for (int i = 0; i < ARMY_GROUP_SLOT_COUNT; i++) {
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
                         unsigned char groupAlignments,
                         bool apply_limits) const
{
    if (on_cursed_ground)
        return 0;
    int morale = 0;
    if (ownerHero)
        morale = ownerHero->GetMorale(otherHero, false, false);
    unsigned char alignments[kNumTownTypes + 1];
    int numAlignments = GetAlignments(alignments);
    if (groupAlignments) {
        int grouped = 0;
        for (int a = -1; a < kNumTownTypes; ++a) {
            if (alignments[a + 1] > 0 && a != -1) {
                if (getAngelicAllianceAlignments().test(a))
                    ++grouped;
            }
        }
        if (grouped > 1)
            numAlignments += 1 - grouped;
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
        if (ownerTown->townType == TOWN_CASTLE
            && ownerTown->HasBuilding(EXTRA_1_ID, true))
            morale += 2;
    }
    return apply_limits ? limit(-3, morale, 3) : morale;
}

int armyGroup::GetArmyMorale(int index, const hero* ownerHero,
                             const town* ownerTown, int mode,
                             unsigned char groupAlignments,
                             bool apply_limits) const
{
    if (mode == MAGIC_TERRAIN_CURSED_GROUND)
        return 0;
    if (akCreatureTypeTraits[armies[index]].attributes & creatureNoMorale)
        return 0;
    int morale = GetMorale(ownerHero, ownerTown, NULL, NULL, false,
                           groupAlignments, false);
    if (mode == MAGIC_TERRAIN_HOLY_GROUND) {
        TCreatureType type = armies[index];
        int alignment = classifyTownAlignment(gpGame->getAlignment(type));
        if (alignment == moralAlignmentGood)
            morale++;
        else if (alignment == moralAlignmentEvil)
            morale--;
    } else if (mode == MAGIC_TERRAIN_EVIL_FOG) {
        TCreatureType type = armies[index];
        int alignment = classifyTownAlignment(gpGame->getAlignment(type));
        if (alignment == moralAlignmentGood)
            morale--;
        else if (alignment == moralAlignmentEvil)
            morale++;
    }

    TCreatureType type = armies[index];
    if ((type == eCreatureMinotaur || type == eCreatureMinotaurKing)
        && morale < 1)
        morale = 1;
    if (ownerHero
        && ownerHero->IsWieldingArtifact(eArtifactSpiritOfOppression)
        && morale > 0)
        morale = 0;
    return apply_limits ? limit(-3, morale, 3) : morale;
}

int armyGroup::GetLuck(const hero* ownerHero, const town* ownerTown, const hero* otherHero, const armyGroup* otherGroup, bool on_cursed_ground, bool apply_limits) const
{
    if (on_cursed_ground)
        return 0;
    if ((ownerHero && const_cast<hero*>(ownerHero)
                          ->IsWieldingArtifact(eArtifactHourglassOfTheEvilHour))
        || (otherHero && const_cast<hero*>(otherHero)
                             ->IsWieldingArtifact(eArtifactHourglassOfTheEvilHour)))
        return 0;
    int luck = 0;
    if (ownerHero)
        luck = ownerHero->GetLuck(otherHero, false, false);
    if (otherGroup
        && (otherGroup->IsMember(eCreatureDevil)
            || otherGroup->IsMember(eCreatureArchDevil)))
        luck--;
    if (ownerTown && ownerTown->townType == TOWN_RAMPART
        && ownerTown->HasBuilding(EXTRA_0_ID, true))
        luck += 2;
    if (apply_limits)
        return limit(-3, luck, 3);
    return luck;
}

int armyGroup::GetArmyLuck(int index, const hero* ownerHero, const town* ownerTown, int mode, bool apply_limits) const
{
    if (mode == MAGIC_TERRAIN_CURSED_GROUND)
        return 0;
    int luck = GetLuck(ownerHero, ownerTown, NULL, NULL, false, false);
    if (mode == MAGIC_TERRAIN_CLOVER_FIELD) {
        TCreatureType creature = armies[index];
        if (classifyTownAlignment(gpGame->getAlignment(creature))
            == moralAlignmentNeutral)
            luck += 2;
    }
    if (armies[index] == eCreatureHalfling && luck < 1)
        luck = 1;
    if (apply_limits)
        return limit(-3, luck, 3);
    return luck;
}

long modify_spell_damage(long damage, SpellID spell, TCreatureType creature)
{
    switch (creature) {
    case eCreatureAirElemental:
    case eCreatureStormElemental:
        if (spell == eSpellArmageddon || spell == eSpellLightningBolt
            || spell == eSpellChainLightning
            || spell == eSpellTitansLightningBolt) {
            damage *= 2;
            break;
        }
        break;
    case eCreatureFireElemental:
    case eCreatureEnergyElemental:
        if (spell == eSpellIceBolt || spell == eSpellFrostRing) {
            damage *= 2;
            break;
        }
        break;
    case eCreatureEarthElemental:
    case eCreatureMagmaElemental:
        if (spell == eSpellMeteorShower) {
            damage *= 2;
            break;
        }
        break;
    case eCreatureWaterElemental:
    case eCreatureIceElemental:
        if (spell == eSpellFireball || spell == eSpellInferno
            || spell == eSpellArmageddon) {
            damage *= 2;
            break;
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
    }
    return damage;
}

bool armyGroup::Merge(armyGroup* ag)
{
    armyGroup ag1;
    armyGroup ag2;
    int i;
    for (i = 0; i < ARMY_GROUP_SLOT_COUNT; ++i) {
        ag1.armies[i] = armies[i];
        ag1.numTroops[i] = numTroops[i];
        ag2.armies[i] = ag->armies[i];
        ag2.numTroops[i] = ag->numTroops[i];
    }
    i = 0;
    while (i < ARMY_GROUP_SLOT_COUNT) {
        if (ag2.armies[i] != eCreatureNone && ag2.numTroops[i] > 0) {
            int j = 0;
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
                    int a = 0;
                    bool progress = false;
                    while (a < ARMY_GROUP_SLOT_COUNT - 1 && !progress) {
                        int b = a;
                        while (++b < ARMY_GROUP_SLOT_COUNT && ag1.armies[a] != ag1.armies[b]) {
                        }
                        if (b < ARMY_GROUP_SLOT_COUNT) {
                            ag1.numTroops[a] += ag1.numTroops[b];
                            ag1.numTroops[b] = 0;
                            ag1.armies[b] = eCreatureNone;
                            progress = true;
                        } else {
                            ++a;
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

void armyGroup::merge_armies(armyGroup& source)
{
    for (;;) {
        int bestIndex = -1;
        int weakestIndex = -1;
        long bestGain = 0;
        int weakestValue = 0;
        for (int i = 0; i < ARMY_GROUP_SLOT_COUNT; ++i) {
            if (armies[i] == eCreatureNone)
                break;
            long best_value = akCreatureTypeTraits[armies[i]].AI_value
                         * numTroops[i];
            if (weakestIndex < 0 || weakestValue >= best_value) {
                weakestValue = best_value;
                weakestIndex = i;
            }
        }
        for (int j = 0; j < ARMY_GROUP_SLOT_COUNT; ++j) {
            if (source.armies[j] == eCreatureNone)
                continue;
            long gain = akCreatureTypeTraits[source.armies[j]].AI_value
                        * source.numTroops[j];
            if (!CanJoin(source.armies[j]))
                gain -= weakestValue;
            if (gain > bestGain) {
                bestGain = gain;
                bestIndex = j;
            }
        }
        if (bestIndex < 0)
            return;
        if (CanJoin(source.armies[bestIndex])) {
            Add(source.armies[bestIndex], source.numTroops[bestIndex], -1);
            source.Dismiss(bestIndex);
        } else {
            std::swap(source.armies[bestIndex], armies[weakestIndex]);
            std::swap(source.numTroops[bestIndex], numTroops[weakestIndex]);
        }
    }
}

// Complete's neutral alignment requires the ten-byte array below. The
// source keeps the two town-classification helper calls. Text indices
// 38/39 are holy good/evil and 41/40 evil-fog good/evil.
std::string armyGroup::get_morale_description(
    TCreatureType creature, int morale, const hero* ownerHero,
    const town* ownerTown, const hero* other_hero,
    const armyGroup* other_group, int magicTerrain,
    unsigned char groupAlignments) const
{
    if (magicTerrain == MAGIC_TERRAIN_CURSED_GROUND)
        return cMoraleInfo[27];

    // Indexed, not a named `const TCreatureTypeTraits&`.
    if (akCreatureTypeTraits[creature].attributes & creatureNoMorale)
        return cMoraleInfo[28];

    int currentMorale = GetMorale(
        ownerHero, ownerTown, other_hero, other_group, false,
        groupAlignments, false);
    std::string result;

    if (ownerHero)
        result = ownerHero->get_morale_description();

    // Complete terrain adjustments use the original incoming morale value.
    if (magicTerrain == MAGIC_TERRAIN_HOLY_GROUND) {
        int alignment = classifyTownAlignment(gpGame->getAlignment(creature));
        if (alignment == moralAlignmentGood) {
            --morale;
            result += cMoraleInfo[38];
        } else if (alignment == moralAlignmentEvil) {
            ++morale;
            result += cMoraleInfo[39];
        }
    } else if (magicTerrain == MAGIC_TERRAIN_EVIL_FOG) {
        int alignment = classifyTownAlignment(gpGame->getAlignment(creature));
        if (alignment == moralAlignmentGood) {
            ++morale;
            result += cMoraleInfo[41];
        } else if (alignment == moralAlignmentEvil) {
            --morale;
            result += cMoraleInfo[40];
        }
    }

    unsigned char alignments[kNumTownTypes + 1];
    int numAlignments = GetAlignments(alignments);
    if (groupAlignments) {
        int grouped = 0;
        for (int alignment = -1; alignment < kNumTownTypes; ++alignment) {
            if (alignments[alignment + 1] > 0 && alignment != -1) {
                if (getAngelicAllianceAlignments().test(alignment))
                    ++grouped;
            }
        }
        if (grouped > 1)
            numAlignments += 1 - grouped;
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
                                GetArmyName(angel_type, 2));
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
                GetArmyName(dragonType, 2));
    }

    if (ownerTown) {
        if (ownerTown->HasBuilding(TAVERN_ID, false))
            result += format_string(
                "\n%s +1", GetBuildingName(ownerTown->townType, TAVERN_ID));
        if (ownerTown->townType == TOWN_CASTLE
            && ownerTown->HasBuilding(EXTRA_1_ID, true))
            result += format_string(
                "\n%s +2", GetBuildingName(TOWN_CASTLE, EXTRA_1_ID));
    }

    if (creature == eCreatureMinotaur
        || creature == eCreatureMinotaurKing) {
        if (currentMorale < 1) {
            result += format_string(cMoraleInfo[35],
                                    GetArmyName(creature, 2));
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

// The town-classification helper call stays. The town-type snapshot stays
// within its nonnull guard, and the formatted string is a temporary. Luck
// remains int.
std::string armyGroup::get_luck_description(
    TCreatureType creature, int luck, const hero* our_hero,
    const town* our_town, const hero* enemy_hero,
    const armyGroup* enemy_group, int magicTerrain) const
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
        if (classifyTownAlignment(gpGame->getAlignment(creature))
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
                                    GetArmyName(devilType, 2));
    }

    if (our_town) {
        char ourTownType = our_town->townType;
        if (ourTownType == TOWN_RAMPART
            && our_town->HasBuilding(EXTRA_0_ID, true)) {
            result += format_string(
                "\n%s +2", GetBuildingName(TOWN_RAMPART, EXTRA_0_ID));
        }
    }

    if (creature == eCreatureHalfling && currentLuck < 1) {
        result += format_string("%s are always lucky",
                                GetArmyName(creature, 2));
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
        if (armies[i] == eCreatureNone)
            continue;
        int alignment = gpGame->getAlignment(armies[i]);
        TTerrainType terrain = townManager::GetNativeTerrain(alignment);
        if (native != eTerrainNone) {
            if (terrain != native)
                return eTerrainNone;
        } else
            native = terrain;
    }
    return native;
}
