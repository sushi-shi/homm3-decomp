#include "era.h"
#include "era_none.h"
#include "era_creatures.h"
#include "era_wog_text.h"
#include "era_repairs.h"
#include "era_hooks.h"
#include "era_career.h"
#include "era_magic.h"
#include "era_events.h"
#include "era_emissary.h"
#include "era_talents.h"
#include "era_mixed.h"
#include "era_troops.h"
#include "army.h"
#include "text.h"
#include "includes.h"

#include <algorithm>
#include <bitset>
#include <stdio.h>
#include <stdlib.h>
#include <limits.h>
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
#include "hdoptions.h"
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
#include "language.h"

static TSplitWindow* g_armySplitWindow;

bool armyGroup::HasCreatures() const
{
    for (i32 i = 0; i < ARMY_GROUP_SLOT_COUNT; ++i) {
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
    msg.extra = reinterpret_cast<intptr_t>(gText);
    BroadcastMessage(msg);

    sprintf(gText, "%d", m_destinationTroops);
    msg.codeY = SPLIT_WIDGET_DESTINATION_ENTRY;
    msg.extra = reinterpret_cast<intptr_t>(gText);
    BroadcastMessage(msg);

    if (bUpdate) {
        m_hint.show(*this, SPLIT_WIDGET_ROLLOVER_TEXT, m_sourceTroops, m_destinationTroops);
        DrawWindow(true);
    }
}

void SplitSliderCallback(i32 state, heroWindow* parent_window)
{
    g_armySplitWindow->m_destinationTroops =
        state + g_armySplitWindow->m_minimumTransfer;
    g_armySplitWindow->m_sourceTroops =
        g_armySplitWindow->m_totalTroops - g_armySplitWindow->m_destinationTroops;
    g_armySplitWindow->UpdateSplitArmy(true);
}

TSplitWindow::TSplitWindow(i32 x2, i32 y2, const armyGroup& source, i32 from, const armyGroup& target, i32 to)
    : CAdvPopup(gScreen.originX + x2, gScreen.originY + y2, 0x12a, 0x151,
                SAVEBACK | DROP_SHADOW),
      m_hint(source, from, target, to)
{
    m_creature = source.armies[from];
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
        Era::plugins() ? "iCN6432.def" : "iCancel.def", button::eButtonNormal, button::eButtonSelected, true, KEYCODE_ESCAPE));

    for (std::vector<widget*>::iterator it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, APPEND_PRIORITY);
        else
            MemError();
    }
}

TSplitWindow::~TSplitWindow()
{
    for (std::vector<widget*>::iterator it = Widgets.begin(); it != Widgets.end(); ++it)
        delete *it;
}

// With HD+ there is nothing to split between a lone creature and an empty
// slot or another lone creature. The original's window for it could only
// move that creature.
void armyGroup::SplitArmy(i32 srcIndex, armyGroup* ag, i32 destIndex, bool inSrcRestricted, bool inDestRestricted)
{
    // The unrestricted slider also needs one entry for zero.
    if (Era::plugins() && (u32(srcIndex)>=ARMY_GROUP_SLOT_COUNT || !ag ||
        u32(destIndex)>=ARMY_GROUP_SLOT_COUNT || (this==ag && srcIndex==destIndex) ||
        numTroops[srcIndex]<=0 || ag->numTroops[destIndex]<0 ||
        ag->numTroops[destIndex]>=INT_MAX-numTroops[srcIndex]))
        return;
    if (Era::mayGiveAll())
        inSrcRestricted = inDestRestricted = false;
    else if (gHDOptions.hdPlus && get_creature_total() < 2
        && (ag->armies[destIndex] == eCreatureNone
            || ag->get_creature_total() < 2))
        return;
    g_armySplitWindow = new TSplitWindow(177, 20, *this, srcIndex, *ag, destIndex);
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

        if (!g_armySplitWindow->Confirm(*this, srcIndex, *ag, destIndex)) {
            delete g_armySplitWindow;
            return;
        }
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

void TSplitWindow::SetRolloverText(i32 codeY)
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

    if (!gText[0] && Era::plugins())
        m_hint.show(*this, SPLIT_WIDGET_ROLLOVER_TEXT, m_sourceTroops, m_destinationTroops);
    else
        BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_TEXT,
                         SPLIT_WIDGET_ROLLOVER_TEXT, reinterpret_cast<intptr_t>(gText));
    DrawWindow(false, SPLIT_WIDGET_ROLLOVER_BACK, SPLIT_WIDGET_ROLLOVER_TEXT);
    gpWindowManager->UpdateScreen(x + 8, y + 312, 282, 17);
}

i32 TSplitWindow::WindowHandler(message& msg)
{
    i32 updateArmy = 0;
    i32 closeDialog = 0;
    i32 result = CAdvPopup::WindowHandler(msg);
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
float get_spell_work_chance(SpellID spell, TCreatureType target_army_type, const hero* const casting_hero, const hero* const target_hero,
                            const army* target_army, bool hostile)
{
    const TCreatureTypeTraits* creatureRec = &akCreatureTypeTraits[target_army_type];
    // With ERA a stack in battle counts with what it is now.
    u32 attrs = target_army && Era::plugins() ? target_army->sMonInfo.attributes : creatureRec->attributes;
    // Battle targeting already applied this rule to the live stack.
    // An off-field estimate has only the creature's ordinary traits.
    if (!target_army && !Era::acceptsSpellTarget(spell,attrs))
        return 0.0f;
    const TSpellTraits* spellRec = &akSpellTraits[spell];
    const bool friendly = !hostile && spellRec->m_karma > 0;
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
    const Era::CreatureDefinition& magic = Era::definitionOf(target_army_type);
    chance = 1.0f;
    if (!(casting_hero
            && casting_hero->IsWieldingArtifact(eArtifactOrbOfVulnerability))
        && !(target_hero
            && target_hero->IsWieldingArtifact(eArtifactOrbOfVulnerability))) {
        if (magic.spellImmune || (IsMindSpell(spell) && (attrs & creatureImmuneToMindSpells))
            || Era::spellWard(spell,target_hero))
            return 0.0f;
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
        // "game bug fixes extended.dll" (0x10009D10 at 0x44A4C7) moves
        // hostile rank resistance before the hero's. Either Orb skips
        // both. Off-field estimates know the creature type but have no rank.
        if (target_army && Era::plugins() && !friendly) {
            const i32 resisted = 100 - i32(chance * 100.0f + 0.5f);
            chance = 1.0f - Era::resistance(target_army, spell, resisted, false) / 100.0f;
        }
        if (target_hero)
            chance -= 1.0f - target_hero->GetMagicResistanceFactor();
    }
    if (friendly) {
        return 1.0f;
    }
    // This part of resistance survives either Orb and applies to
    // off-field estimates that only know the creature type.
    if (magic.resistance)
        chance -= magic.resistance / 100.0f;
    if (chance < 0.0f)
        chance = 0.0f;
    return chance;
}

i32 armyGroup::save(TAbstractFile* outfile)
{
    u32 count = outfile->write(armies, sizeof(armies));
    if (count < sizeof(armies))
        return -1;
    count = outfile->write(numTroops, sizeof(numTroops));
    if (count < sizeof(numTroops))
        return -1;
    return 0;
}

i32 armyGroup::load(TAbstractFile* infile)
{
    u32 count = infile->read(armies, sizeof(armies));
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

armyGroup::armyGroup(TCreatureType type, i32 amount)
{
    Initialize();
    for (i16 i = 0;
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
    for (i32 i = 0; i < ARMY_GROUP_SLOT_COUNT; ++i) {
        if (armies[i] != eCreatureNone
                && !(akCreatureTypeTraits[armies[i]].attributes & creatureUndead))
            return false;
    }
    return true;
}

bool armyGroup::HasSomeUndead() const
{
    for (i32 i = 0; i < ARMY_GROUP_SLOT_COUNT; ++i) {
        if (armies[i] != eCreatureNone) {
            if (akCreatureTypeTraits[armies[i]].attributes & creatureUndead)
                return true;
        }
    }
    return false;
}

void armyGroup::Dismiss(i32 whichIndex)
{
    Era::Troops::leave(*this, whichIndex);
    armies[whichIndex] = eCreatureNone;
    numTroops[whichIndex] = 0;
}

bool armyGroup::IsMember(TCreatureType monType) const
{
    for (i32 i = 0; i < ARMY_GROUP_SLOT_COUNT; ++i) {
        if (armies[i] == monType)
            return true;
    }
    return false;
}

// The neutral creatures occupy the first bucket. Count only occupied
// alignments and ignore siege weapons.
i32 armyGroup::GetAlignments(u8 (*alignments)[kNumTownTypes + 1]) const
{
    i32 i;
    u8 stack_count[kNumTownTypes + 1];
    if (!alignments)
        alignments = &stack_count;
    u8* counts = *alignments;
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
    i32 count = 0;
    for (i = 0; i < kNumTownTypes + 1; ++i) {
        if (counts[i] > 0)
            ++count;
    }
    return count;
}

// Never called.
// GetMorale groups towns for the Angelic Alliance before applying this bonus.
i32 armyGroup::GetHomogeneityMoraleAdjust() const
{
    i32 alignments = GetAlignments(NULL);
    return 2 - alignments;
}

i32 armyGroup::CanJoin(TCreatureType monType) const
{
    for (i32 i = 0; i < ARMY_GROUP_SLOT_COUNT; ++i) {
        if (armies[i] == monType || armies[i] == eCreatureNone)
            return 1;
    }
    return 0;
}

i32 armyGroup::get_AI_value() const
{
    return Era::commandedValue(*this, get_creature_value());
}

i32 armyGroup::get_creature_value() const
{
    if (Era::engineRepairs()) {
        // Seven signed products can exceed 64 bits together. Keep the
        // carry separately so opposite signs cancel before applying the cap.
        i64 high = 0, low = 0;
        for (i32 slot = 0; slot < ARMY_GROUP_SLOT_COUNT; ++slot) {
            if (armies[slot] != eCreatureNone) {
                const i64 worth = i64(akCreatureTypeTraits[armies[slot]].AI_value) * numTroops[slot];
                high += worth >> 32;
                low += static_cast<u32>(worth);
            }
        }
        high += low >> 32;
        if (high < 0)
            return 0;
        const u32 total = static_cast<u32>(low);
        return high > 0 || total > Era::MostWorth ? Era::MostWorth : static_cast<i32>(total);
    }
    i32 value = 0;
    for (i16 i = 0; i < ARMY_GROUP_SLOT_COUNT; ++i) {
        if (armies[i] != eCreatureNone)
            value += akCreatureTypeTraits[armies[i]].AI_value * numTroops[i];
    }
    return value;
}

i32 armyGroup::GetNumArmies() const
{
    i32 numArmies = 0;
    for (i32 i = 0; i < ARMY_GROUP_SLOT_COUNT; ++i) {
        if (armies[i] != eCreatureNone)
            ++numArmies;
    }
    return numArmies;
}

static i32 joinSlot(const armyGroup& group, TCreatureType type)
{
    i32 empty = -1;
    for (i32 i=0; i<armyGroup::ARMY_GROUP_SLOT_COUNT; ++i) {
        if (group.armies[i] == type)
            return i;
        if (group.armies[i] == eCreatureNone && empty < 0)
            empty = i;
    }
    return empty;
}

i32 armyGroup::Add(TCreatureType armyType, i32 newNumTroops, i32 newIndex)
{
    if (newIndex == -1)
        newIndex = joinSlot(*this, armyType);
    if (newIndex == -1 || !Era::Troops::recruit(*this, newIndex, armyType, newNumTroops))
        return 0;
    armies[newIndex] = armyType;
    if (numTroops[newIndex] < 0)
        numTroops[newIndex] = 0;
    numTroops[newIndex] += newNumTroops;
    return 1;
}

// With incomingOrder a number that only one of the two can keep, such as the
// order of a banner, is that of the arriving stack.
bool armyGroup::Combine(i32 from, armyGroup& target, i32 to, bool incomingOrder)
{
    if (u32(from)>=ARMY_GROUP_SLOT_COUNT)
        return false;
    if (to == -1)
        to = joinSlot(target, armies[from]);
    if (u32(to)>=ARMY_GROUP_SLOT_COUNT)
        return false;
    if (Era::plugins()) {
        if (numTroops[from] <= 0 || target.numTroops[to] > INT_MAX-numTroops[from] ||
            !Era::Troops::transfer(*this, from, target, to, target.numTroops[to]+numTroops[from], eCreatureNone, incomingOrder))
            return false;
    }
    target.armies[to] = armies[from];
    target.numTroops[to] += numTroops[from];
    armies[from] = eCreatureNone;
    numTroops[from] = 0;
    return true;
}

void armyGroup::Swap(i32 srcIndex, armyGroup* destGroup, i32 destIndex)
{
    if (!Era::Troops::swap(*this, srcIndex, *destGroup, destIndex))
        return;
    TCreatureType army = armies[srcIndex];
    armies[srcIndex] = destGroup->armies[destIndex];
    destGroup->armies[destIndex] = army;
    // Retail bug: only the source count passes through a signed short.
    // Counts above 32767 can become negative in the destination. HD+
    // and "game bug fixes extended.dll" (0x44AA4F) carry the whole count.
    const bool wholeCount = gHDOptions.hdPlus || Era::plugins();
    const i32 troops = wholeCount ? numTroops[srcIndex]
                                  : static_cast<i16>(numTroops[srcIndex]);
    numTroops[srcIndex] = destGroup->numTroops[destIndex];
    destGroup->numTroops[destIndex] = troops;
}

// Never called.
// Roll for each troop and spare the first stack's last unit below a 99.9% rate.
void armyGroup::DamageGroup(float casualtyRate)
{
    i32 limit = static_cast<i32>(casualtyRate * 100.0);
    i32 first = 1;
    for (i32 slot = 0; slot < ARMY_GROUP_SLOT_COUNT; ++slot) {
        if (armies[slot] != eCreatureNone) {
            i32 casualties = 0;
            for (i32 troop = 0; troop < numTroops[slot]; ++troop) {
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

i32 armyGroup::get_creature_total() const
{
    i32 i;
    i32 total = 0;
    for (i = 0; i < ARMY_GROUP_SLOT_COUNT; i++) {
        if (armies[i] != eCreatureNone)
            total += numTroops[i];
    }
    return total;
}

i32 armyGroup::get_creature_total(TCreatureType monType) const
{
    i32 i;
    i32 total = 0;
    for (i = 0; i < ARMY_GROUP_SLOT_COUNT; i++) {
        if (armies[i] == monType)
            total += numTroops[i];
    }
    return total;
}

const char* armyGroup::GetArmySizeName(i32 howMany, i32 iNameSet)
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

i32 armyGroup::GetMorale(const hero* ownerHero, const town* ownerTown,
                         const hero* otherHero, const armyGroup* otherGroup,
                         bool on_cursed_ground,
                         bool hasAngelicAlliance,
                         bool apply_limits) const
{
    if (on_cursed_ground)
        return 0;
    i32 morale = 0;
    if (ownerHero)
        morale += ownerHero->GetMorale(otherHero, on_cursed_ground, false);
    u8 alignments[kNumTownTypes + 1];
    i32 numAlignments = GetAlignments(&alignments);
    if (hasAngelicAlliance) {
        i32 grouped = 0;
        for (i32 a = eTownNeutral; a < kNumTownTypes; ++a) {
            if (alignments[a + 1] > 0 && a != eTownNeutral) {
                if (get_angelic_alliance_alignment_mask()[a])
                    ++grouped;
            }
        }
        if (grouped > 1)
            numAlignments -= grouped - 1;
    }
    numAlignments = Era::unite(ownerHero, numAlignments);
    // A Mixed Neutrals formation fights as a single faction. Calculate its
    // composition bonus once, alongside the normal spell and terrain effects.
    if (Era::mixedArmy(this))
        ++morale;
    else {
        morale += 2 - numAlignments;
        if (HasSomeUndead())
            morale--;
    }
    i32 angels = IsMember(eCreatureAngel) || IsMember(eCreatureArchangel) ? 1 : 0;
    morale += max(angels, Era::influence(this, Era::MoraleAura));
    if (otherGroup) {
        i32 base=(otherGroup->IsMember(eCreatureBoneDragon) || otherGroup->IsMember(eCreatureGhostDragon)) ? 1 : 0;
        morale-=max(base,Era::influence(otherGroup,Era::MoralePenalty));
    }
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

i32 armyGroup::GetArmyMorale(i32 index, const hero* ownerHero,
                             const town* ownerTown,
                             TSpecialTerrainType magicTerrain,
                             bool hasAngelicAlliance,
                             bool apply_limits) const
{
    if (magicTerrain == MAGIC_TERRAIN_CURSED_GROUND)
        return 0;
    if (akCreatureTypeTraits[armies[index]].attributes & creatureNoMorale)
        return 0;
    i32 morale = GetMorale(ownerHero, ownerTown, NULL, NULL, false,
                           hasAngelicAlliance, false);
    if (magicTerrain == MAGIC_TERRAIN_HOLY_GROUND) {
        i32 alignment =
            classifyTownAlignment(gpGame->get_creature_alignment(armies[index]));
        if (alignment == moralAlignmentGood)
            morale++;
        else if (alignment == moralAlignmentEvil)
            morale--;
    } else if (magicTerrain == MAGIC_TERRAIN_EVIL_FOG) {
        i32 alignment =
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

i32 armyGroup::GetLuck(const hero* ownerHero, const town* ownerTown, const hero* otherHero, const armyGroup* otherGroup, bool on_cursed_ground, bool apply_limits) const
{
    if (on_cursed_ground)
        return 0;
    if (!Era::plugins()
        && ((ownerHero && ownerHero->IsWieldingArtifact(eArtifactHourglassOfTheEvilHour))
            || (otherHero && otherHero->IsWieldingArtifact(eArtifactHourglassOfTheEvilHour))))
        return 0;
    i32 luck = 0;
    if (ownerHero)
        luck += ownerHero->GetLuck(otherHero, on_cursed_ground, false);
    luck+=Era::influence(this,Era::LuckAura);
    if (otherGroup) {
        i32 base=(otherGroup->IsMember(eCreatureDevil) || otherGroup->IsMember(eCreatureArchDevil)) ? 1 : 0;
        luck-=max(base,Era::influence(otherGroup,Era::LuckPenalty));
    }
    if (ownerTown && ownerTown->townType == eTownRampart
        && ownerTown->HasBuilding(const_rainbow, true))
        luck += 2;
    return apply_limits
        ? limit(-MORALE_LUCK_LIMIT, luck, MORALE_LUCK_LIMIT) : luck;
}

i32 armyGroup::GetArmyLuck(i32 index, const hero* ownerHero, const town* ownerTown, TSpecialTerrainType magicTerrain, bool apply_limits) const
{
    if (magicTerrain == MAGIC_TERRAIN_CURSED_GROUND)
        return 0;
    i32 luck = GetLuck(ownerHero, ownerTown, NULL, NULL, false, false);
    if (magicTerrain == MAGIC_TERRAIN_CLOVER_FIELD) {
        if (classifyTownAlignment(gpGame->get_creature_alignment(armies[index]))
            == moralAlignmentNeutral)
            luck += 2;
    }
    if (armies[index] == eCreatureHalfling && luck < 1)
        luck = 1;
    // In ERA the Hourglass takes away good luck only.
    if (Era::plugins() && luck > 0 && ownerHero
        && ownerHero->IsWieldingArtifact(eArtifactHourglassOfTheEvilHour))
        luck = 0;
    return apply_limits ? Era::luckLimit(luck) : luck;
}

i32 modify_spell_damage(i32 damage, SpellID spell, TCreatureType creature)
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
    i32 i;
    i32 j;
    i32 k;
    Era::Troops::Merge ranks;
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
                if (Era::plugins() && ag1.numTroops[j] > INT_MAX-ag2.numTroops[i])
                    return false;
                ranks.absorb(j, i);
                ag1.numTroops[j] += ag2.numTroops[i];
                ag2.numTroops[i] = 0;
                ag2.armies[i] = eCreatureNone;
                ++i;
            } else {
                j = 0;
                while (j < ARMY_GROUP_SLOT_COUNT && ag1.numTroops[j] != 0)
                    ++j;
                if (j < ARMY_GROUP_SLOT_COUNT) {
                    ranks.absorb(j, i);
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
                            if (Era::plugins() && (ag1.numTroops[k]<=0 || ag1.numTroops[j]>INT_MAX-ag1.numTroops[k]))
                                return false;
                            ranks.combine(j, k);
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
    if (!ranks.commit(*this, ag1, ag))
        return false;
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
    i32 i;
    i32 value;
    i32 best_army;
    i32 best_value;
    i32 worst_army;
    i32 worst_value;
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
                if (!source.Combine(best_army, *this, Era::NoSlot, false))
                    break;
            } else {
                if (!Era::Troops::swap(source, best_army, *this, worst_army))
                    break;
                std::swap(source.armies[best_army], armies[worst_army]);
                std::swap(source.numTroops[best_army], numTroops[worst_army]);
            }
        }
    } while (best_army >= 0);
}

std::string armyGroup::get_morale_description(
    TCreatureType creature, i32 morale, const hero* ownerHero,
    const town* ownerTown, const hero* other_hero,
    const armyGroup* other_group, TSpecialTerrainType magicTerrain,
    bool hasAngelicAlliance) const
{
    if (magicTerrain == MAGIC_TERRAIN_CURSED_GROUND)
        return cMoraleInfo[27];

    if (akCreatureTypeTraits[creature].attributes & creatureNoMorale)
        return cMoraleInfo[28];

    i32 currentMorale = GetMorale(
        ownerHero, ownerTown, other_hero, other_group, false,
        hasAngelicAlliance, false);
    std::string result;

    if (ownerHero)
        result = ownerHero->get_morale_description();

    // Subtract terrain bonuses already explained here so they do not
    // count again in the remaining modifier.
    if (magicTerrain == MAGIC_TERRAIN_HOLY_GROUND) {
        i32 alignment = classifyTownAlignment(gpGame->get_creature_alignment(creature));
        if (alignment == moralAlignmentGood) {
            --morale;
            result += cMoraleInfo[38];
        } else if (alignment == moralAlignmentEvil) {
            ++morale;
            result += cMoraleInfo[39];
        }
    } else if (magicTerrain == MAGIC_TERRAIN_EVIL_FOG) {
        i32 alignment = classifyTownAlignment(gpGame->get_creature_alignment(creature));
        if (alignment == moralAlignmentGood) {
            ++morale;
            result += cMoraleInfo[41];
        } else if (alignment == moralAlignmentEvil) {
            --morale;
            result += cMoraleInfo[40];
        }
    }

    i32 numAlignments;
    u8 alignments[kNumTownTypes + 1];
    numAlignments = GetAlignments(&alignments);
    if (hasAngelicAlliance) {
        i32 grouped = 0;
        for (i32 alignment = eTownNeutral; alignment < kNumTownTypes; ++alignment) {
            if (alignments[alignment + 1] > 0 && alignment != eTownNeutral) {
                if (get_angelic_alliance_alignment_mask()[alignment])
                    ++grouped;
            }
        }
        if (grouped > 1)
            numAlignments -= grouped - 1;
    }

    numAlignments = Era::unite(ownerHero, numAlignments);
    if (numAlignments >= 3) {
        i32 penalty;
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
    if (!Era::describeInfluence(this,Era::MoraleAura,result)
        && (IsMember(eCreatureAngel) || IsMember(eCreatureArchangel))) {
        angel_type = eCreatureAngel;
        if (IsMember(eCreatureArchangel))
            angel_type = eCreatureArchangel;
        result += format_string(cMoraleInfo[32],
                                GetArmyName(angel_type));
    }

    if (other_group && !Era::describeInfluence(other_group,Era::MoralePenalty,result)) {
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
    TCreatureType creature, i32 luck, const hero* our_hero,
    const town* our_town, const hero* enemy_hero,
    const armyGroup* enemy_group, TSpecialTerrainType magicTerrain) const
{
    if (magicTerrain == MAGIC_TERRAIN_CURSED_GROUND)
        return cLuckInfo[22];

    const bool hourglass = (our_hero && our_hero->IsWieldingArtifact(
                        eArtifactHourglassOfTheEvilHour))
        || (enemy_hero && enemy_hero->IsWieldingArtifact(
                           eArtifactHourglassOfTheEvilHour));
    if (hourglass && !Era::plugins()) {
        return format_string(cLuckInfo[23],
                             akArtifactTraits[
                                 eArtifactHourglassOfTheEvilHour].m_name);
    }

    i32 currentLuck = GetLuck(
        our_hero, our_town, enemy_hero, enemy_group, false, false);
    std::string result;
    if (our_hero)
        result = our_hero->get_luck_description();

    if (magicTerrain == MAGIC_TERRAIN_CLOVER_FIELD) {
        if (classifyTownAlignment(gpGame->get_creature_alignment(creature))
            == moralAlignmentNeutral) {
            // ERA counts the field before it asks whether halflings
            // need their point of luck.
            if (Era::plugins())
                currentLuck += 2;
            else
                luck -= 2;
            result += cLuckInfo[24];
        }
    }

    if (enemy_group && !Era::describeInfluence(enemy_group,Era::LuckPenalty,result)) {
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
        result += format_string(Era::plugins() ? Era::wogText(Era::Wog::HalflingLuck)
                                               : language::Tr("combat.luck.always"),
                                GetArmyName(creature));
        currentLuck = 1;
    }

    if (hourglass && currentLuck > 0)
        return format_string(cLuckInfo[23],
                             akArtifactTraits[
                                 eArtifactHourglassOfTheEvilHour].m_name);

    // gem_fixes.erm 742-761 inserts the Ghost Behemoth line at the
    // start of the spell section, after enemy, town and Halfling effects.
    Era::describeInfluence(this,Era::LuckAura,result);
    luck -= currentLuck;
    if (luck)
        result += format_string(cMoraleInfo[36], luck);

    return result;
}

TTerrainType armyGroup::GetNativeTerrain() const
{
    TTerrainType native = eTerrainNone;
    for (i32 i = 0; i < ARMY_GROUP_SLOT_COUNT; ++i) {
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

i32 armyGroup::GetFirstEmptySlot() const
{
    for (i32 i = 0; i < ARMY_GROUP_SLOT_COUNT; ++i) {
        if (armies[i] == eCreatureNone)
            return i;
    }
    return NO_ARMY_SLOT;
}

bool armyGroup::MoveTroops(i32 slot, armyGroup& destination, i32 target,
                           i32 count, bool incomingOrder)
{
    const i32 there = destination.armies[target] == eCreatureNone
        ? 0 : destination.numTroops[target];
    Era::EmissaryMove move(*this, slot, destination, target);
    if (!move.allowed())
        return false;
    if (Era::plugins()
        && (there > INT_MAX - count
            || !Era::Troops::transfer(*this, slot, destination, target, there + count,
                                      eCreatureNone, incomingOrder)))
        return false;
    destination.armies[target] = armies[slot];
    destination.numTroops[target] = there + count;
    numTroops[slot] -= count;
    if (numTroops[slot] == 0)
        armies[slot] = eCreatureNone;
    move.done();
    return true;
}

bool armyGroup::SplitOffOne(i32 slot)
{
    if (armies[slot] == eCreatureNone || numTroops[slot] == 1)
        return false;
    i32 empty = GetFirstEmptySlot();
    if (empty == NO_ARMY_SLOT)
        return false;
    return MoveTroops(slot, *this, empty, 1, false);
}

bool armyGroup::SplitInHalf(i32 slot)
{
    if (armies[slot] == eCreatureNone || numTroops[slot] == 1)
        return false;
    i32 empty = GetFirstEmptySlot();
    if (empty == NO_ARMY_SLOT)
        return false;
    return MoveTroops(slot, *this, empty, numTroops[slot] / 2, false);
}

// Stacks of a single creature stay as they are. The others share the
// total; the first stacks in slot order take the remainder, one each.
// Once they are even, the creature takes the first empty slot too:
//
//     Imp 9, Imp 1, Imp 4, empty   ->  Imp 7, Imp 1, Imp 6, empty
//     Imp 7, Imp 1, Imp 6, empty   ->  Imp 5, Imp 1, Imp 4, Imp 4
bool armyGroup::SplitEvenly(i32 slot)
{
    TCreatureType creature = armies[slot];
    if (creature == eCreatureNone || numTroops[slot] == 1)
        return false;
    for (;;) {
        bool shared[ARMY_GROUP_SLOT_COUNT];
        i32 total = 0;
        i32 stacks = 0;
        i32 i;
        for (i = 0; i < ARMY_GROUP_SLOT_COUNT; ++i) {
            shared[i] = armies[i] == creature && numTroops[i] != 1;
            if (shared[i]) {
                total += numTroops[i];
                ++stacks;
            }
        }
        i32 share[ARMY_GROUP_SLOT_COUNT];
        i32 remainder = total % stacks;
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
            // From the stacks with too many to those with too few.
            i32 to = 0;
            for (i = 0; i < ARMY_GROUP_SLOT_COUNT; ++i) {
                while (shared[i] && numTroops[i] > share[i]) {
                    while (!shared[to] || numTroops[to] >= share[to])
                        ++to;
                    if (!MoveTroops(i, *this, to,
                                    min(numTroops[i] - share[i], share[to] - numTroops[to]),
                                    false))
                        break;
                }
            }
            for (i = 0; i < ARMY_GROUP_SLOT_COUNT; ++i) {
                if (shared[i] && numTroops[i] == 0)
                    armies[i] = eCreatureNone;
            }
            return true;
        }
        i32 empty = GetFirstEmptySlot();
        if (empty == NO_ARMY_SLOT)
            return false;
        armies[empty] = creature;
        numTroops[empty] = 0;
    }
}

bool armyGroup::Combine(i32 slot)
{
    if (armies[slot] == eCreatureNone)
        return false;
    bool changed = false;
    for (i32 i = 0; i < ARMY_GROUP_SLOT_COUNT; ++i) {
        if (i != slot && armies[i] == armies[slot]
            && MoveTroops(i, *this, slot, numTroops[i], false))
            changed = true;
    }
    return changed;
}

// The slot of this army that a stack of creature from slot lands on,
// or NO_ARMY_SLOT when there is no room.
i32 armyGroup::FindLanding(i32 slot, TCreatureType creature,
                           EStackLanding landing) const
{
    i32 sameCreature = NO_ARMY_SLOT;
    i32 i;
    for (i = 0; i < ARMY_GROUP_SLOT_COUNT; ++i) {
        if (armies[i] == creature) {
            sameCreature = i;
            break;
        }
    }
    i32 freeSlot = armies[slot] == eCreatureNone ? slot : GetFirstEmptySlot();
    if (landing == LAND_IN_SAME_SLOT)
        return freeSlot != NO_ARMY_SLOT ? freeSlot : sameCreature;
    if (sameCreature == NO_ARMY_SLOT)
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

bool armyGroup::MoveStack(i32 slot, armyGroup& destination,
                          EStackLanding landing, bool keepLast)
{
    if (slot < 0 || armies[slot] == eCreatureNone)
        return false;
    i32 moving = numTroops[slot];
    if (keepLast && GetNumArmies() == 1) {
        if (moving == 1)
            return false;
        --moving;
    }
    i32 target = destination.FindLanding(slot, armies[slot], landing);
    if (target == NO_ARMY_SLOT)
        return false;
    return MoveTroops(slot, destination, target, moving, true);
}

// How far a creature is upgraded, for the order of a whole-army move:
// UPGRADED is the upgraded half of each town and Conflux pair, which has
// the odd number, DRAGON the four dragons of the Armageddon's Blade.
enum EUpgradeRank {
    UPGRADE_RANK_NONE = 0,
    UPGRADE_RANK_UPGRADED = 1,
    UPGRADE_RANK_DRAGON = 3
};

static i32 GetUpgradeRank(TCreatureType creature)
{
    if ((creature >= eCreaturePikeman && creature <= eCreatureChaosHydra)
        || (creature >= eCreaturePixie && creature <= eCreaturePhoenix))
        return creature & 1 ? UPGRADE_RANK_UPGRADED : UPGRADE_RANK_NONE;
    if (creature >= eCreatureAzureDragon && creature <= eCreatureRustDragon)
        return UPGRADE_RANK_DRAGON;
    return UPGRADE_RANK_NONE;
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
                         bool keepLast, i32 keepSlot)
{
    // The slots by strength; equal stacks keep their slot order.
    i32 order[ARMY_GROUP_SLOT_COUNT];
    i32 stacks = 0;
    i32 i;
    for (i = 0; i < ARMY_GROUP_SLOT_COUNT; ++i) {
        if (armies[i] == eCreatureNone)
            continue;
        i32 at = stacks++;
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

bool armyGroup::MoveOne(i32 slot, armyGroup& destination)
{
    if (armies[slot] == eCreatureNone || numTroops[slot] == 1)
        return false;
    i32 empty = destination.GetFirstEmptySlot();
    if (empty == NO_ARMY_SLOT)
        return false;
    return MoveTroops(slot, destination, empty, 1, true);
}

bool armyGroup::GiveOne(i32 slot, armyGroup& destination)
{
    TCreatureType creature = armies[slot];
    if (creature == eCreatureNone || numTroops[slot] == 1)
        return false;
    i32 target = NO_ARMY_SLOT;
    for (i32 i = 0; i < ARMY_GROUP_SLOT_COUNT; ++i) {
        if (destination.armies[i] == creature
            && (target == NO_ARMY_SLOT
                || destination.numTroops[i] > destination.numTroops[target]))
            target = i;
    }
    if (target == NO_ARMY_SLOT) {
        target = destination.GetFirstEmptySlot();
        if (target == NO_ARMY_SLOT)
            return false;
    }
    return MoveTroops(slot, destination, target, 1, true);
}

bool armyGroup::MoveAllButOne(i32 slot, armyGroup& destination,
                              i32 destinationSlot)
{
    TCreatureType creature = armies[slot];
    if (creature == eCreatureNone || numTroops[slot] < 2)
        return false;
    TCreatureType there = destination.armies[destinationSlot];
    if (there != eCreatureNone && there != creature)
        return false;
    return MoveTroops(slot, destination, destinationSlot, numTroops[slot] - 1, true);
}

// Unlike Swap, the counts keep all their digits.
void armyGroup::SwapArmies(armyGroup& other)
{
    for (i32 i = 0; i < ARMY_GROUP_SLOT_COUNT; ++i) {
        Era::EmissaryMove move(*this, i, other, i);
        if (!move.allowed() || !Era::Troops::swap(*this, i, other, i))
            continue;
        std::swap(armies[i], other.armies[i]);
        std::swap(numTroops[i], other.numTroops[i]);
        move.done();
    }
}

bool armyGroup::AddToLargestStack(TCreatureType creature, i32 count)
{
    i32 target = NO_ARMY_SLOT;
    for (i32 slot = 0; slot < ARMY_GROUP_SLOT_COUNT; ++slot) {
        if (armies[slot] == creature
            && (target == NO_ARMY_SLOT || numTroops[slot] > numTroops[target]))
            target = slot;
    }
    if (target == NO_ARMY_SLOT) {
        target = GetFirstEmptySlot();
        if (target == NO_ARMY_SLOT)
            return false;
        numTroops[target] = 0;
    }
    return Add(creature, count, target) != 0;
}
