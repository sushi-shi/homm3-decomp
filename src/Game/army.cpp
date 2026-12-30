#include "va.h"
#include "terrain.h"
#include "struct.h"
#include "includes.h"

#include <algorithm>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#include "creaturetype.h"
#include "army.h"

#include "armygrp.h"
#include "resourcemanager.h"
#include "sample.h"
#include "soundmgr.h"
#include "spelleffect_flags.h"
#include "bitmap16.h"
#include "cspriteframe.h"
#include "csprite.h"
#include "hexcell.h"
#include "cmbtmgr.h"
#include "drawing.h"
#include "combatwindow.h"
#include "findpath.h"
#include "font.h"
#include "game.h"
#include "hero.h"
#include "herospec.h"
#include "global.h"
#include "kb.h"
#include "misc.h"
#include "monframeinfo.h"
#include "palette.h"
#include "path.h"
#include "prefs.h"
#include "textresource.h"
#include "town.h"
#include "townmgr.h"
#include "winmgr.h"

DATA(0x00660868) int giWalkingFrom = combatManager::INVALID_HEX_INDEX;
DATA(0x0066086c) int giWalkingFrom2 = combatManager::INVALID_HEX_INDEX;
DATA(0x00660870) int giWalkingTo = combatManager::INVALID_HEX_INDEX;
DATA(0x00660874) int giWalkingTo2 = combatManager::INVALID_HEX_INDEX;
// RingIndex gives a direction's position in the clockwise walk.
// RingOrder maps that position back to a direction (see get_clockwise).
DATA(0x00660878) long g_wideDirectionRingIndex[COMBAT_DIRECTION_WIDE_COUNT] = {
    0, 1, 2, 4, 5, 6, 7, 3
};
DATA(0x00660898) long g_wideDirectionRingOrder[COMBAT_DIRECTION_WIDE_COUNT] = {
    COMBAT_DIRECTION_NORTHEAST, COMBAT_DIRECTION_EAST,
    COMBAT_DIRECTION_SOUTHEAST, COMBAT_DIRECTION_WIDE_LOWER,
    COMBAT_DIRECTION_SOUTHWEST, COMBAT_DIRECTION_WEST,
    COMBAT_DIRECTION_NORTHWEST, COMBAT_DIRECTION_WIDE_UPPER
};
DATA(0x00693858) int giWalkingYMod = 0;

#ifdef min
#undef min
#endif
#ifdef max
#undef max
#endif

VA(0x0043d250, 0x1A8)
DC_ADDRESS(0x0436b8, 0xf4)
MAC_ADDRESS(0x048b38, 0x1ac)  // anchor-global + member-construction run
OD_ADDRESS(0x478a10, 0x1c7)
DC_LOC(52, 20)
army::army()
{
    stdIcon = NULL;
    missileIcon = NULL;
    image_height = 0;
    gridIndex = 0;
    for (int i = 0; i < MAX_SAMPLES; i++) {
        armySample[i] = NULL;
    }
    groupToAttack = NO_COMBAT_STACK;
    indexToAttack = NO_COMBAT_STACK;
    attackLimit = 0;
    targetCellIndex = 0;
    yModify = NULL;
    bShowTroopCount = true;
    ySpecialMod = 0;
    xSpecialMod = 0;
    retaliationCount = 1;
    IsMoving = false;
    LetsPretendImNotHere = false;
}

VA(0x0043d400, 0x136)
MAC_ADDRESS(0x048cf0, 0x140)
OD_ADDRESS(0x478c50, 0xd1)
army::~army()
{
}

// Royal griffins use a large fixed count for unlimited retaliation.
DC_ADDRESS(0x0437ac, 0x84)
MAC_ADDRESS(0x048e5c, 0x68)
DC_LOC(77, 14)
void army::set_retaliation_count()
{
    retaliationCount = 1;
    if (armyType == eCreatureGriffin)
        retaliationCount++;
    if (armyType == eCreatureRoyalGriffin)
        retaliationCount = 5000;
    if (spellInfluence[eSpellCounterstroke])
        retaliationCount += counterstrokeBonus;
    if (Is(creatureSiegeWeapon))
        retaliationCount = 0;
}

VA(0x0043d540, 0x34)
DC_ADDRESS(0x043830, 0x3a)
MAC_ADDRESS(0x048ec4, 0x68)
OD_ADDRESS(0x478e30, 0x5f)
DC_LOC(93, 6)
void army::play_sample(army::TSampleID id)
{
    if (gpCombatManager->IsQuickCombat())
        return;
    if (armySample[id])
        gpSoundManager->MemorySample(armySample[id]);
}

VA(0x0043d580, 0x37)
DC_ADDRESS(0x04386c, 0x3c)
MAC_ADDRESS(0x048f2c, 0x6c)
OD_ADDRESS(0x478eb0, 0x62)
DC_LOC(101, 6)
void army::stop_sample(army::TSampleID id)
{
    if (gpCombatManager->IsQuickCombat())
        return;
    if (armySample[id])
        gpSoundManager->StopSample(armySample[id]->memSample.memHSample);
}

DC_ADDRESS(0x0438a8, 0x3e)
MAC_ADDRESS(0x048f98, 0x70)
DC_LOC(109, 6)
void army::WaitSample(army::TSampleID which)
{
    if (gpCombatManager->IsQuickCombat())
        return;
    if (armySample[which])
        gpSoundManager->WaitSample(armySample[which]->memSample.memHSample);
}

// Reset transient combat state before assigning this stack to a battle.
VA(0x0043d5c0, 0x166)
DC_ADDRESS(0x0438e8, 0xc8)
MAC_ADDRESS(0x049008, 0x100)  // anchor-bracket + arity
OD_ADDRESS(0x478fb0, 0x123)
DC_LOC(117, 27)
void army::InitClean()
{
    for (int i = 0; i < MAX_SAMPLES; i++) {
        armySample[i] = NULL;
    }
    iRoundsLeftBeforeVanish = -1;
    numSpellInfluences = 0;
    memset(spellInfluence, 0, sizeof(spellInfluence));
    SpellInfluenceQueue.clear();
    iLastFidgetTime = GameTime::Get();
    stdIcon = NULL;
    image_height = 0;
    bShowPowEffect = false;
    reset_this_round = false;
    iPostPowSpellToCast = eSpellNone;
    iMirrorSourceIndex = NO_COMBAT_STACK;
    iMirrorDestIndex = NO_COMBAT_STACK;
    origPos = -1;
    numTroopsToShowOverride = NO_TROOP_COUNT_OVERRIDE;
    joustBonus = 0;
    is_area_effect_target = false;
    aura_sources.clear();
    aura_clients.clear();
}

VA(0x0043d730, 0x17D)
DC_ADDRESS(0x0439b0, 0x3ea)
MAC_ADDRESS(0x049108, 0x1d8)
OD_ADDRESS(0x479120, 0x209)
DC_LOC(150, 105)
void army::initialize(TCreatureType type, long number, const hero* owner,
                      long new_group, long new_index, long new_grid_index)
{
    InitClean();
    armyType = type;
    numTroops = number;
    iDrawPriority = combatManager::DP_NORMAL;
    sMonInfo = akCreatureTypeTraits[type];
    sMonInfo.townType = gpGame->get_creature_alignment(type);
    if (owner != NULL)
        owner->applyCreatureStatBonuses(type, &sMonInfo);
    if (gpCombatManager->m_magicTerrain
            != MAGIC_TERRAIN_CURSED_GROUND
        && townManager::GetNativeTerrain(sMonInfo.townType)
               == gpCombatManager->combatTerrain)
        OnNativeTerrain = true;
    else
        OnNativeTerrain = false;
    if (OnNativeTerrain) {
        if (!Is(creatureSiegeWeapon))
            sMonInfo.speed++;
        sMonInfo.attackSkill++;
        sMonInfo.defenseSkill++;
    }
    numTroopsBattleResurrected = 0;
    facing = 1 - new_group;
    currFrameType = cs_wait;
    currFrameIndex = 0;
    iLuckStatus = 0;
    groupToAttack = NO_COMBAT_STACK;
    indexToAttack = NO_COMBAT_STACK;
    bShowAttackFrames = false;
    residualDamage = 0;
    residualBlindness = false;
    residualParalyze = false;
    bAllUnitsKilled = false;
    bSomeUnitsDamaged = false;
    show_fire_shield = false;
    group = new_group;
    index = new_index;
    gridIndex = new_grid_index;
    origNumTroops = numTroops;
    origSpeed = sMonInfo.speed;
    origHitPoints = sMonInfo.hitPoints;
    poison_penalty = 1.0f;
}

// Register the aura before setting up retaliation.
//
// Evidence: Mac follows the Windows sequence.
// Dreamcast does these in the opposite order.
VA(0x0043d8b0, 0x135)
DC_ADDRESS(0x043d9c, 0xe4)
MAC_ADDRESS(0x0492e0, 0x13c)
OD_ADDRESS(0x4793d0, 0x121)
DC_LOC(261, 24)
void army::Init(int armyId, int newNumTroops, const hero* owner, int side,
                int inIndex, int iGridIndex, int iOrigPos)
{
    initialize(TCreatureType(armyId), newNumTroops, owner, side, inIndex,
               iGridIndex);
    if (gpCombatManager->ValidHex(gridIndex)) {
        hexcell* cell = &gpCombatManager->cell[gridIndex];
        cell->armyGroup = static_cast<signed char>(group);
        cell->armyIndex = static_cast<signed char>(index);
        cell->partOfDouble = -1;
        if (Is(creatureDoubleWide)) {
            hexcell& back_cell =
                gpCombatManager->cell[gridIndex + OffsetToFront()];
            back_cell.armyGroup = static_cast<signed char>(group);
            back_cell.armyIndex = static_cast<signed char>(index);
            back_cell.partOfDouble = facing != FACING_LEFT;
            cell->partOfDouble = facing == FACING_LEFT;
        }
        add_aura();
    }
    origPos = iOrigPos;
    set_retaliation_count();
}

VA(0x0043d9f0, 0x525)
DC_ADDRESS(0x043e80, 0x3ca)
MAC_ADDRESS(0x04941c, 0x774)
OD_ADDRESS(0x479540, 0x5f7)
DC_LOC(288, 186)
void army::LoadResources()
{
    if (gpCombatManager->IsQuickCombat())
        return;

    sMonFrameInfo = gMonFrameInfo[armyType];
    origWalkCycleTime = sMonFrameInfo.iWalkCycleTime;

    if (!Is(creatureSiegeWeapon)) {
        sprintf(gText, DATA_COMPGEN(0x00660a10, moveSampleFormat,
                                    "%smove.82M"),
                sMonInfo.cSamplePrefix);
        armySample[WALK_SAMPLE] = ResourceManager::GetSample(gText);
    } else {
        armySample[WALK_SAMPLE] = NULL;
    }

    if (armyType == eCreatureBallista)
        sprintf(gText, DATA_COMPGEN(0x00660a04, shotSampleFormat,
                                    "%sshot.82M"),
                sMonInfo.cSamplePrefix);
    else if (Is(creatureSiegeWeapon))
        sprintf(gText, DATA_COMPGEN(0x006609f8, winceSampleFormat,
                                    "%swnce.82M"),
                sMonInfo.cSamplePrefix);
    else
        sprintf(gText, DATA_COMPGEN(0x006609ec, attackSampleFormat,
                                    "%sattk.82M"),
                sMonInfo.cSamplePrefix);
    armySample[ATTACK_SAMPLE] = ResourceManager::GetSample(gText);

    sprintf(gText, DATA_COMPGEN(0x006609f8, winceSampleFormat,
                                "%swnce.82M"),
            sMonInfo.cSamplePrefix);
    armySample[WINCE_SAMPLE] = ResourceManager::GetSample(gText);

    sprintf(gText, DATA_COMPGEN(0x006609e0, killSampleFormat,
                                "%skill.82M"),
            sMonInfo.cSamplePrefix);
    armySample[DIE_SAMPLE] = ResourceManager::GetSample(gText);

    if (Is(creatureSiegeWeapon))
        sprintf(gText, DATA_COMPGEN(0x006609f8, winceSampleFormat,
                                    "%swnce.82M"),
                sMonInfo.cSamplePrefix);
    else
        sprintf(gText, DATA_COMPGEN(0x006609d4, defendSampleFormat,
                                    "%sdfnd.82M"),
                sMonInfo.cSamplePrefix);
    armySample[DEFEND_SAMPLE] = ResourceManager::GetSample(gText);

    // Retail bug: The Faerie Dragon is missing here. Its casting sound
    // ships with the game but is never loaded, so it casts without it.
    //
    // Evidence: Both sound archives hold faershot; cast_spell plays
    // SHOOT_SAMPLE for every caster.
    if (Is(creatureShootingArmy) || armyType == eCreatureCaliph
        || armyType == eCreatureOgreMage) {
        sprintf(gText, DATA_COMPGEN(0x00660a04, shotSampleFormat,
                                    "%sshot.82M"),
                sMonInfo.cSamplePrefix);
        armySample[SHOOT_SAMPLE] = ResourceManager::GetSample(gText);
    } else {
        armySample[SHOOT_SAMPLE] = NULL;
    }

    if (armyType == eCreatureVampire
        || armyType == eCreatureNosferatu
        || armyType == eCreatureDevil
        || armyType == eCreatureArchDevil) {
        sprintf(gText, DATA_COMPGEN(0x006609c8, ext1SampleFormat,
                                    "%sext1.82M"),
                sMonInfo.cSamplePrefix);
        armySample[PRE_WALK_SAMPLE] = ResourceManager::GetSample(gText);
        sprintf(gText, DATA_COMPGEN(0x006609bc, ext2SampleFormat,
                                    "%sext2.82M"),
                sMonInfo.cSamplePrefix);
        armySample[POST_WALK_SAMPLE] = ResourceManager::GetSample(gText);
    } else {
        armySample[PRE_WALK_SAMPLE] = NULL;
        armySample[POST_WALK_SAMPLE] = NULL;
    }

    for (int i = 0; i < MAX_SAMPLES; i++) {
        if (armySample[i]) {
            armySample[i]->memSample.memVolume = 64;  // Half volume on the 0..127 scale.
            armySample[i]->memSample.memCindex = SOUND_CHANNEL_EFFECTS;
            armySample[i]->memSample.memLooping = i == WALK_SAMPLE
                ? MILES_LOOP_FOREVER : MILES_PLAY_ONCE;
        }
    }

    stdIcon = ResourceManager::GetSprite(akCreatureTypeTraits[armyType]
                                             .m_sprite_name);
    image_height = OFFSET_Y - stdIcon->GetCroppedY(cs_wait, 0);

    if (Is(creatureShootingArmy)) {
        const char* missileName;
        switch (armyType) {
        case eCreatureLightCrossbowman:
        case eCreatureHeavyCrossbowman:
            missileName = DATA_COMPGEN(0x006609b0, crossbowMissileName,
                                       "plcbowx.def");
            break;
        case eCreatureMonk:
        case eCreatureZealot:
            missileName = DATA_COMPGEN(0x006609a4, zealotMissileName,
                                       "cprzeax.def");
            break;
        case eCreatureWoodElf:
        case eCreatureGrandElf:
        case eCreatureSharpshooter:
            missileName = DATA_COMPGEN(0x00660998, elfMissileName,
                                       "pelfx.def");
            break;
        case eCreatureMasterGremlin:
            missileName = DATA_COMPGEN(0x0066098c, gremlinMissileName,
                                       "cprgre.def");
            break;
        case eCreatureMage:
        case eCreatureArchMage:
        case eCreatureEnchanter:
            missileName = DATA_COMPGEN(0x00660914, mageMissileName,
                                       "pmagex.def");
            break;
        case eCreatureHalfling:
            missileName = DATA_COMPGEN(0x00660980, halflingMissileName,
                                       "Phalf.def");
            break;
        case eCreatureGreaterTitan:
            missileName = DATA_COMPGEN(0x006608fc, titanMissileName,
                                       "cprgtix.def");
            break;
        case eCreatureGog:
        case eCreatureMagog:
            missileName = DATA_COMPGEN(0x00660974, gogMissileName,
                                       "cprgogx.def");
            break;
        case eCreatureLich:
        case eCreaturePowerLich:
            missileName = DATA_COMPGEN(0x00660968, lichMissileName,
                                       "PLICH.def");
            break;
        case eCreatureMedusa:
        case eCreatureMedusaQueen:
            missileName = DATA_COMPGEN(0x0066095c, medusaMissileName,
                                       "pmedusx.def");
            break;
        case eCreatureOrc:
        case eCreatureOrcChieftain:
            missileName = DATA_COMPGEN(0x00660950, orcMissileName,
                                       "porchx.def");
            break;
        case eCreatureCyclops:
        case eCreatureCyclopsLord:
            missileName = DATA_COMPGEN(0x00660944, cyclopsMissileName,
                                       "PCYCLBX.def");
            break;
        case eCreaturePrimitiveLizardman:
        case eCreatureAdvancedLizardman:
            missileName = DATA_COMPGEN(0x00660938, lizardMissileName,
                                       "pplizax.def");
            break;
        case eCreatureBallista:
            missileName = DATA_COMPGEN(0x0066092c, ballistaMissileName,
                                       "SMBalx.def");
            break;
        case eCreatureCatapult:
            missileName = DATA_COMPGEN(0x00660920, catapultMissileName,
                                       "SMCatx.def");
            break;
        case eCreatureBeholder:
        case eCreatureEvilEye:
            missileName = DATA_COMPGEN(0x00660914, mageMissileName,
                                       "pmagex.def");
            break;
        case eCreatureIceElemental:
            missileName = DATA_COMPGEN(0x00660908, iceMissileName,
                                       "PiceE.def");
            break;
        case eCreatureStormElemental:
            missileName = DATA_COMPGEN(0x006608fc, titanMissileName,
                                       "cprgtix.def");
            break;
        }
        missileIcon = ResourceManager::GetSprite(missileName);
    } else {
        missileIcon = NULL;
    }
}

VA(0x0043df20, 0xDD)
DC_ADDRESS(0x044318, 0x9c)
MAC_ADDRESS(0x049b90, 0x150)
OD_ADDRESS(0x479d20, 0x106)
DC_LOC(507, 30)
void army::SetLuck(const hero* ownerHero, const armyGroup* ownerGroup,
                   const town* ownerTown, const hero* otherHero,
                   const armyGroup* otherGroup, TSpecialTerrainType magicTerrain)
{
    int luck = 0;
    if (magicTerrain == MAGIC_TERRAIN_CURSED_GROUND) {
        // Cursed ground cancels luck.
    } else if ((ownerHero && ownerHero->IsWieldingArtifact(
                    eArtifactHourglassOfTheEvilHour))
               || (otherHero && otherHero->IsWieldingArtifact(
                    eArtifactHourglassOfTheEvilHour))) {
        // The Hourglass of the Evil Hour on either side cancels it too.
    } else {
        if (ownerGroup) {
            luck += ownerGroup->GetLuck(
                ownerHero, ownerTown, otherHero, otherGroup, false, false);
        }
        if (spellInfluence[eSpellFortune])
            luck += fortuneBonus;
        if (spellInfluence[eSpellMisfortune])
            luck -= misfortunePenalty;

        if (magicTerrain == MAGIC_TERRAIN_CLOVER_FIELD) {
            if (classifyTownAlignment(sMonInfo.townType)
                == moralAlignmentNeutral)
                luck += 2;
        }

        if (armyType == eCreatureHalfling && luck < 1)
            luck = 1;
    }
    iLuck = luck;
}

// Windows passes a separate flag for the Angelic Alliance.
VA(0x0043e000, 0x139)
DC_ADDRESS(0x0443b4, 0xf4)
MAC_ADDRESS(0x049ce0, 0x1f4)
OD_ADDRESS(0x479ee0, 0x18f)
DC_LOC(540, 52)
void army::SetMorale(const hero* ownerHero, const armyGroup* ownerGroup,
                     const town* ownerTown, const hero* otherHero,
                     const armyGroup* otherGroup, TSpecialTerrainType magicTerrain,
                     bool hasAngelicAlliance)
{
    int morale = 0;
    if (magicTerrain == MAGIC_TERRAIN_CURSED_GROUND) {
        // Cursed ground cancels morale.
    } else if (Is(creatureNoMorale)) {
        // Undead, elementals and the like have none either.
    } else {
        if (ownerGroup) {
            morale += ownerGroup->GetMorale(
                ownerHero, ownerTown, otherHero, otherGroup, false,
                hasAngelicAlliance, false);
        }
        if (spellInfluence[eSpellMirth])
            morale += mirthBonus;
        if (spellInfluence[eSpellSorrow])
            morale -= sorrowPenalty;

        if (magicTerrain == MAGIC_TERRAIN_HOLY_GROUND) {
            int alignment = classifyTownAlignment(sMonInfo.townType);
            if (alignment == moralAlignmentGood)
                ++morale;
            else if (alignment == moralAlignmentEvil)
                --morale;
        } else if (magicTerrain == MAGIC_TERRAIN_EVIL_FOG) {
            int alignment = classifyTownAlignment(sMonInfo.townType);
            if (alignment == moralAlignmentGood)
                --morale;
            else if (alignment == moralAlignmentEvil)
                ++morale;
        }

        if ((armyType == eCreatureMinotaur
             || armyType == eCreatureMinotaurKing)
            && morale < 1) {
            morale = 1;
        }
        if (ownerHero
            && ownerHero->IsWieldingArtifact(
                eArtifactSpiritOfOppression)
            && morale > 0) {
            morale = 0;
        }
        if (otherHero
            && otherHero->IsWieldingArtifact(
                eArtifactSpiritOfOppression)
            && morale > 0) {
            morale = 0;
        }
    }
    iMorale = morale;
}

// Interpolate the walking position and tint the creature's palette for
// the current effects. Draw the count box on the side with room for it.
// The hue reflects the balance of helpful and harmful spells.
//
// Dead in retail (never read; SoD 3.1 /Od 0x47a130, unconfirmed in Complete):
// the initial value of selected.
VA(0x0043e140, 0x8C0)
DC_ADDRESS(0x0444a8, 0x8a6)
MAC_ADDRESS(0x049ed4, 0x810)  // anchor-global
OD_ADDRESS(0x47a0e0, 0xbd2)
DC_LOC(596, 287)
void army::DrawToBuffer(int x, int y, int bNumBoxOnly)
{
    if (gpCombatManager->bBattleOver != 0)
        return;
    if (gpCombatManager->IsQuickCombat())
        return;
    int selected = 0;
    int powX;
    int powY;

    y += ySpecialMod;
    x += xSpecialMod;
    if (currFrameType == cs_walk && !Is(creatureFlyingArmy)) {
        long stepY;
        long stepX;
        int numFrames = stdIcon->GetNumFrames(currFrameType);
        stepY = currFrameIndex * COMBAT_HEX_ROW_STEP / numFrames;
        stepX = currFrameIndex * COMBAT_HEX_WIDTH / numFrames;
        switch (walkDirection) {
        case COMBAT_DIRECTION_NORTHEAST:
            x += stepX / 2;
            y -= stepY;
            giWalkingYMod = -stepY;
            break;
        case COMBAT_DIRECTION_EAST:
            x += stepX;
            break;
        case COMBAT_DIRECTION_SOUTHEAST:
            x += stepX / 2;
            y += stepY;
            giWalkingYMod = stepY;
            break;
        case COMBAT_DIRECTION_SOUTHWEST:
            x -= stepX / 2;
            y += stepY;
            giWalkingYMod = stepY;
            break;
        case COMBAT_DIRECTION_WEST:
            x -= stepX;
            break;
        case COMBAT_DIRECTION_NORTHWEST:
            x -= stepX / 2;
            y -= stepY;
            giWalkingYMod = -stepY;
            break;
        case COMBAT_DIRECTION_WIDE_UPPER:
            y -= stepY;
            giWalkingYMod = -stepY;
            break;
        case COMBAT_DIRECTION_WIDE_LOWER:
            y += stepY;
            giWalkingYMod = stepY;
            break;
        }
    }

    if (bNumBoxOnly == 0) {
        int iFrameColor = 0;
        if (gpCombatManager->highlighterOn != 0
            && gridIndex == gpCombatManager->highlighterIndex)
            iFrameColor = 0x70;
        if (gpCombatManager->m_selectorArmy == this)
            iFrameColor = 0x60;
        if (is_area_effect_target)
            iFrameColor = 0x70;

        TPalette16 save_palette;
        bool palette_was_modified = false;
        if (Is(creatureRedColoring)) {
            memcpy(save_palette.Palette, stdIcon->GetPalette(), sizeof(save_palette.Palette));
            TPalette16 modified_palette(stdIcon->GetPalette());
            modified_palette.AdjustHSV(0, PaletteEffect, 1.0f + PaletteEffect,
                             1.0f + PaletteEffect);
            memcpy(stdIcon->GetPalette(), modified_palette.Palette, sizeof(modified_palette.Palette));
            palette_was_modified = true;
        } else if (Is(creatureGreyColoring)) {
            memcpy(save_palette.Palette, stdIcon->GetPalette(), sizeof(save_palette.Palette));
            TPalette16 modified_palette(stdIcon->GetPalette());
            modified_palette.AdjustSaturation(PaletteEffect);
            memcpy(stdIcon->GetPalette(), modified_palette.Palette, sizeof(modified_palette.Palette));
            palette_was_modified = true;
        } else if (spellInfluence[eSpellStoneGaze] > 0) {
            memcpy(save_palette.Palette, stdIcon->GetPalette(), sizeof(save_palette.Palette));
            TPalette16 modified_palette(stdIcon->GetPalette());
            modified_palette.Gray();
            memcpy(stdIcon->GetPalette(), modified_palette.Palette, sizeof(modified_palette.Palette));
            palette_was_modified = true;
        } else if (Is(creatureClone)) {
            memcpy(save_palette.Palette, stdIcon->GetPalette(), sizeof(save_palette.Palette));
            TPalette16 modified_palette(stdIcon->GetPalette());
            modified_palette.AdjustHSV(0.67f, 1.0f, 2.0f, 2.0f);
            memcpy(stdIcon->GetPalette(), modified_palette.Palette, sizeof(modified_palette.Palette));
            palette_was_modified = true;
        }

        int ulx;
        if (facing == FACING_LEFT)
            ulx = x - (stdIcon->GetWidth() - OFFSET_X);
        else
            ulx = x - OFFSET_X;
        long drawY = y - OFFSET_Y;
        gpCombatManager->DrawCreature(
            stdIcon, currFrameType, currFrameIndex, ulx, drawY, NULL,
            gridIndex, facing == FACING_LEFT, gGamePalette->Palette[iFrameColor]);

        if (palette_was_modified)
            memcpy(stdIcon->GetPalette(), save_palette.Palette, sizeof(save_palette.Palette));
    }

    if (gpCombatManager->ComputeExtentOnly != 0
        || (!Is(creatureDead) && !Is(creatureSiegeWeapon) && !IsMoving
            && (currFrameType == cs_wait
                || currFrameType == cs_fidget))) {
        const int NUMBOX_WIDTH = 30;
        const int NUMBOX_HEIGHT = 15;
        long xoff;
        int yoff;
        int hex_off = 1;
        if (facing == FACING_LEFT) {
            xoff = COMBAT_HEX_WIDTH / 2 + NUMBOX_WIDTH;
            yoff = -2 * NUMBOX_HEIGHT;
        } else {
            xoff = COMBAT_HEX_WIDTH / 2;
            yoff = -NUMBOX_HEIGHT;
        }
        if (Is(creatureDoubleWide)) {
            xoff += COMBAT_HEX_WIDTH;
            ++hex_off;
        }
        long neighborIndex = gridIndex + (facing == FACING_LEFT ? -hex_off : hex_off);
        if ((gpCombatManager->cell[neighborIndex].HasArmy()
             && !gpCombatManager->cell[neighborIndex].get_army()->IsMoving)
            || (gpCombatManager->cell[neighborIndex].attributes & hexcell::IS_BLOCKED)) {
            xoff -= (COMBAT_HEX_WIDTH + NUMBOX_WIDTH) / 2;
            yoff = -NUMBOX_HEIGHT;
        } else {
            xoff += sMonFrameInfo.iExtraNumTroopsXOffset;
        }
        long numboxX = x + (facing == FACING_LEFT ? -xoff : xoff);
        long numboxY = y + yoff;
        if (gpCombatManager->DrawObject(
                gpCombatManager->NumberWindow, numboxX, numboxY)) {
            if (numSpellInfluences == 0) {
                gpWindowManager->screenBitmap->Colorize(
                    numboxX + 1, numboxY + 1, NUMBOX_WIDTH - 2, 9, 0.75f, 0.8f);
            } else {
                gpWindowManager->screenBitmap->Colorize(
                    numboxX + 1, numboxY + 1, NUMBOX_WIDTH - 2, 9,
                    static_cast<float>(ComputeKarma() * 0.1667f + 0.1667f),
                    0.8f);
            }
            char text[10];
            sprintf(text,
                    DATA_COMPGEN(0x00660a1c, decimalFormat, "%d"),
                    numTroopsToShowOverride != NO_TROOP_COUNT_OVERRIDE
                        ? numTroopsToShowOverride
                        : numTroops);
            tinyFont->DrawBoundedString(
                text, gpWindowManager->screenBitmap, numboxX,
                numboxY, NUMBOX_WIDTH, NUMBOX_HEIGHT, font::WHITE, font::CENTER_JUSTIFIED);
        }
    }

    if (bShowPowEffect != 0 && bNumBoxOnly == 0) {
        if (gpCombatManager->gCurSpellEffectFrame
            < gpCombatManager->gCurLoadedSpellIcon->GetNumFrames()) {
            switch (akSpellEffectTraits[gpCombatManager->gCurLoadedSpellEffect]
                        .m_flags
                    & SPELL_EFFECT_PLACEMENT_MASK) {
            case SPELL_EFFECT_PLACE_BOTTOM:
                powX = MidX() - gpCombatManager->gCurLoadedSpellIcon->GetWidth() / 2;
                powY = BottomY() - gpCombatManager->gCurLoadedSpellIcon->GetHeight();
                break;
            case SPELL_EFFECT_PLACE_CENTERED:
                powX = MidX() - gpCombatManager->gCurLoadedSpellIcon->GetWidth() / 2;
                powY = MidY() - gpCombatManager->gCurLoadedSpellIcon->GetHeight() / 2;
                break;
            case SPELL_EFFECT_PLACE_ABOVE:
                powX = MidX() - gpCombatManager->gCurLoadedSpellIcon->GetWidth() / 2;
                powY = TopY() - gpCombatManager->gCurLoadedSpellIcon->GetHeight();
                break;
            case SPELL_EFFECT_PLACE_FLANK:
                powX = FrontX();
                if (facing == FACING_LEFT)
                    powX -= gpCombatManager->gCurLoadedSpellIcon->GetWidth();
                powY = MidY() - gpCombatManager->gCurLoadedSpellIcon->GetHeight() / 2;
                break;
            }
            gpCombatManager->DrawSpellEffect(
                gpCombatManager->gCurLoadedSpellIcon,
                gpCombatManager->gCurSpellEffectFrame, powX, powY,
                facing == FACING_LEFT,
                (akSpellEffectTraits[gpCombatManager->gCurLoadedSpellEffect]
                     .m_flags
                 & SPELL_EFFECT_ALPHA_BLEND)
                    != 0);
        }
    }
}

// Ignore spells with zero karma when normalizing the total.
DC_ADDRESS(0x044d50, 0xc2)
MAC_ADDRESS(0x04a6e4, 0xcc)
DC_LOC(891, 18)
double army::ComputeKarma() const
{
    if (numSpellInfluences == 0)
        return 0.0;
    long sum = 0;
    long absSum = 0;
    for (long i = 0; i < kNumSpellsAndCreatureEffects; i++) {
        if (spellInfluence[i] != 0) {
            sum += akSpellTraits[i].m_karma;
            absSum += abs(akSpellTraits[i].m_karma);
        }
    }
    if (absSum == 0)
        return 0.0;
    return sum / static_cast<double>(absSum);
}

// Each neighbor can appear only once in an aura or binding list.
DC_ADDRESS(0x044e14, 0xac)
MAC_ADDRESS(0x04a7b0, 0xdc)
DC_LOC(917, 5)
bool add_item(army_array& array, army* arg)
{
    if (std::find(array.begin(), array.end(), arg) == array.end()) {
        array.push_back(arg);
        return true;
    }
    return false;
}

// Remove the last occurrence.
VA(0x0043ea00, 0x67)
DC_ADDRESS(0x044ec0, 0x4a)
MAC_ADDRESS(0x04a88c, 0x78)
OD_ADDRESS(0x47b130, 0x59)
DC_LOC(930, 10)
void erase_item(army_array& array, const army* arg)
{
    unsigned i = array.size();
    while (i-- != 0) {
        if (array[i] == arg) {
            array.erase(array.begin() + i);
            return;
        }
    }
}

// For each unicorn, link its controller's allies to it in both directions.
VA(0x0043ea70, 0x1DD)
DC_ADDRESS(0x044f0c, 0xf2)
MAC_ADDRESS(0x04a904, 0x180)
OD_ADDRESS(0x47b1a0, 0x170)
DC_LOC(948, 34)
void army::add_aura()
{
    long count;
    if (Is(creatureDoubleWide))
        count = COMBAT_DIRECTION_WIDE_COUNT;
    else
        count = COMBAT_DIRECTION_COUNT;

    while (count-- > 0) {
        long hex = get_adjacent_hex(count);
        if (!gpCombatManager->ValidHex(hex))
            continue;
        army* other = gpCombatManager->cell[hex].get_army();
        if (!other)
            continue;

        if ((other->armyType == eCreatureUnicorn
             || other->armyType == eCreatureWarUnicorn)
            && other->get_controlling_side() == get_owning_side()
            && !other->Is(creatureDead)) {
            add_item(other->aura_clients, this);
            add_item(aura_sources, other);
        }
        if ((armyType == eCreatureUnicorn
             || armyType == eCreatureWarUnicorn)
            && other->get_owning_side() == get_controlling_side()
            && !other->Is(creatureDead)) {
            add_item(other->aura_sources, this);
            add_item(aura_clients, other);
        }
    }
}

// Each affected stack also keeps a list of the sources of its aura.
VA(0x0043ec50, 0x1B4)
DC_ADDRESS(0x045000, 0xbc)
MAC_ADDRESS(0x04aa84, 0xa8)
OD_ADDRESS(0x47b370, 0xc2)
DC_LOC(988, 17)
void army::remove_aura()
{
    long i = aura_sources.size();
    while (i-- > 0) {
        erase_item(aura_sources[i]->aura_clients, this);
    }
    aura_sources.clear();

    i = aura_clients.size();
    while (i-- > 0) {
        erase_item(aura_clients[i]->aura_sources, this);
    }
    aura_clients.clear();
}

// A stack remains bound until it loses its last binder.
VA(0x0043ee10, 0x1C2)
DC_ADDRESS(0x0450bc, 0xa6)
MAC_ADDRESS(0x04ab2c, 0xc4)
OD_ADDRESS(0x47b470, 0x101)
DC_LOC(1010, 19)
void army::remove_binding()
{
    long i = bound_armies.size();
    while (i-- > 0) {
        erase_item(bound_armies[i]->binders, this);
        if (bound_armies[i]->binders.size() == 0)
            bound_armies[i]->CancelIndividualSpell(eSpellBind);
    }
    bound_armies.clear();

    i = binders.size();
    while (i-- > 0) {
        erase_item(binders[i]->bound_armies, this);
    }
    binders.clear();
}

VA(0x0043efe0, 0xCF)
DC_ADDRESS(0x045164, 0xa0)
MAC_ADDRESS(0x04abf0, 0x118)  // DC reads the side directly; Mac 0x4ac24's load is the same field read.
OD_ADDRESS(0x47b5c0, 0xc7)
DC_LOC(1034, 20)
bool army::set_inside_area_effect(bool arg)
{
    if (is_area_effect_target == arg)
        return false;
    is_area_effect_target = arg;
    gpCombatManager->MarkCreatureEffect(group, index);
    if (is_area_effect_target) {
        if (stdIcon->IsValidSeq(cs_fidget)
            && currFrameType != cs_fidget) {
            currFrameType = cs_fidget;
            currFrameIndex = 0;
        } else if (currFrameType != cs_wait) {
            currFrameType = cs_wait;
            currFrameIndex = 0;
        }
    }
    return true;
}

DC_ADDRESS(0x045204, 0x50)
MAC_ADDRESS(0x04ad08, 0x8c)
DC_LOC(1062, 15)
void army::EndWalk()
{
    if (gpCombatManager->IsQuickCombat())
        return;
    play_sample(POST_WALK_SAMPLE);
    if (armySample[WALK_SAMPLE])
        gpSoundManager->StopSample(
            armySample[WALK_SAMPLE]->memSample.memHSample);
    PlayAnimation(cs_postwalk, PLAY_TO_END, 0);
    PlayAnimation(cs_wait, 1, 0);
}

// Publish both hexes of a wide stack while the step is animated.
VA(0x0043f0b0, 0x206)
DC_ADDRESS(0x045254, 0x172)
MAC_ADDRESS(0x04ad94, 0x20c)
OD_ADDRESS(0x47b800, 0x1cc)
DC_LOC(1087, 79)
void army::Walk(int direction, bool end_walk, bool initial_walk)
{
    if (initial_walk)
        SetupAnimation();
    if (NeedToTurn(direction))
        Turn(initial_walk);
    int next_cell = GetAdjacentCellIndex(gridIndex, direction);
    giWalkingFrom = gridIndex;
    giWalkingTo = next_cell;
    giWalkingYMod = 0;
    if (Is(creatureDoubleWide)) {
        giWalkingFrom2 = gridIndex + OffsetToFront();
        giWalkingTo2 = next_cell + OffsetToFront();
    } else {
        giWalkingFrom2 = combatManager::INVALID_HEX_INDEX;
        giWalkingTo2 = combatManager::INVALID_HEX_INDEX;
    }
    walkDirection = direction;
    if (direction == COMBAT_DIRECTION_NORTHEAST || direction == COMBAT_DIRECTION_NORTHWEST)
        iDrawPriority = combatManager::DP_WALKING_UP;
    if (direction == COMBAT_DIRECTION_SOUTHEAST || direction == COMBAT_DIRECTION_SOUTHWEST)
        iDrawPriority = combatManager::DP_WALKING_DOWN;
    if (!gpCombatManager->IsQuickCombat()) {
        if (initial_walk) {
            play_sample(PRE_WALK_SAMPLE);
            PlayAnimation(cs_prewalk, PLAY_TO_END, 0);
            play_sample(WALK_SAMPLE);
        }
        PlayAnimation(cs_walk, PLAY_TO_END, 0);
    }
    gpCombatManager->RemoveArmyFromGrid(*this);
    gridIndex = next_cell;
    gpCombatManager->PlaceArmyInGrid(*this, next_cell);
    giWalkingFrom = combatManager::INVALID_HEX_INDEX;
    giWalkingFrom2 = combatManager::INVALID_HEX_INDEX;
    giWalkingTo = combatManager::INVALID_HEX_INDEX;
    giWalkingTo2 = combatManager::INVALID_HEX_INDEX;
    iDrawPriority = combatManager::DP_NORMAL;
    if (end_walk)
        this->EndWalk();
}

// Round the distance to the nearest 40 pixels to get the flight time in frames.
VA(0x0043f2c0, 0x63B)
DC_ADDRESS(0x0453c8, 0x4d8)
MAC_ADDRESS(0x04afa0, 0x68c)  // MAC_ABSTRACTION_FROM(tokens1:1b8626a2ce74,31.8986): Windows recovery of the SLimitData/CombatAreaLimits identities and DC's else-if missile chain; CW reallocates the restructured body (masked 255 -> 241 of 419).
DC_LOC(1171, 180)
void army::animate_missile(army* armyToAttack)
{
    if (gpCombatManager->IsQuickCombat())
        return;

    int startX;
    int startY;
    int destX = armyToAttack->MidX();
    int destY = armyToAttack->MidY();
    gpCombatManager->ResetLimitCreature();
    gpCombatManager->MarkCreatureEffect(group, index);
    gpCombatManager->ComputeMaxExtent();

    int missileFrame;
    combatManager::GetMissileStartingPosition(armyType,
                               gpCombatManager->cell[gridIndex].refX,
                               gpCombatManager->cell[gridIndex].refY,
                               facing, destX, destY, missileIcon,
                               &startX, &startY, &currFrameType,
                               &missileFrame);
    currFrameIndex = 0;
    play_sample(SHOOT_SAMPLE);

    int iTtlFrames = sMonFrameInfo.iAttackFrames > 0
                         ? sMonFrameInfo.iAttackFrames
                         : stdIcon->GetNumFrames(currFrameType);
    long delay = sMonFrameInfo.iAttackStartCycleTime / iTtlFrames;
    for (currFrameIndex = 0; currFrameIndex < iTtlFrames; currFrameIndex++) {
        gpCombatManager->DrawFrame(true, true, false, delay, true, true);
    }
    currFrameIndex--;

    long deltaX = destX - startX;
    long deltaY = destY - startY;
    int arrowtraveldist = static_cast<int>(sqrt(
        static_cast<double>(deltaX * deltaX + deltaY * deltaY)));

    if (armyType == eCreatureEnchanter) {
        gpCombatManager->shoot_magic_arrow(startX, startY, armyToAttack);
    } else if (Is(creatureShootsRay)) {
        GameTime::Delay(static_cast<long>(
            115.0f * combatManager::CombatSpeedMod[gConfig.iCombatSpeed]));
        long color;
        switch (armyType) {
        case eCreatureArchMage:
            color = BOLT_COLOR_GREEN;
            break;
        case eCreatureBeholder:
        case eCreatureEvilEye:
        case eCreaturePsychicElemental:
        case eCreatureMagicElemental:
            color = BOLT_COLOR_WHITE;
            break;
        default:
            color = 0;
            break;
        }
        gpCombatManager->DoBolt(1, startX, startY, destX, destY, 0, 0,
                                5, 4, color, 0, 0,
                                arrowtraveldist / 15 + 15, 1, 0, 10,
                                0);
    } else {
        int width = missileIcon->GetWidth();
        int height = missileIcon->GetHeight();

        int nframes = (arrowtraveldist + ARROW_STEP / 2) / ARROW_STEP;
        int addX;
        int addY;
        if (nframes > 0) {
            addX = deltaX / nframes;
            addY = deltaY / nframes;
        } else {
            addX = deltaX;
            addY = deltaY;
        }
        int x = startX - width / 2;
        int y = startY - height / 2;

        Bitmap16Bit saved(width, height);
        SLimitData update_area = heroWindowManager::NullLimits;
        const int ARROW_PERIOD = static_cast<int>(
            33.0f * combatManager::CombatSpeedMod[gConfig.iCombatSpeed]);

        for (int arrowFrame = 0; arrowFrame < nframes; arrowFrame++) {
            unsigned long next_frame_time =
                GameTime::Get() + ARROW_PERIOD;
            if (arrowFrame != 0) {
                saved.Draw(0, 0, width, height,
                           gpWindowManager->screenBitmap, x, y, false);
                update_area = SLimitData(x, y, x + width - 1, y + height - 1);
                x += addX;
                y += addY;
            }
            saved.Grab(gpWindowManager->screenBitmap, x, y);
            missileIcon->Draw(0, missileFrame, 0, 0, width, height,
                              gpWindowManager->screenBitmap, x, y,
                              destX < startX, true);
            update_area.Include(SLimitData(x, y, x + width - 1, y + height - 1));
            update_area.Clip(combatManager::CombatAreaLimits);
            // Only Dreamcast has to scroll the combat view first.
            gpWindowManager->UpdateScreen(update_area);
            GameTime::DelayTil(next_frame_time);
        }
        saved.Draw(0, 0, width, height, gpWindowManager->screenBitmap, x, y, false);
        gpWindowManager->UpdateScreen(x, y, width, height);
    }
}

// Hit each stack only once in the seven-hex blast. A lich's death
// cloud spares non-living stacks outside the target hex.
VA(0x0043f900, 0x7F9)
DC_ADDRESS(0x0458a0, 0x5d0)
MAC_ADDRESS(0x04b62c, 0x6e4)  // dc-bracket forced
DC_LOC(1356, 181)
void army::range_attack(army* armyToAttack)
{
    CheckLuck();
    animate_missile(armyToAttack);
    if (!get_owner()
        || !get_owner()->IsWieldingArtifact(eArtifactAmmoCart))
        sMonInfo.numShots--;
    if (armyType == eCreatureMagog) {
        TSpellEffectID effect_id = akSpellTraits[eSpellSpontaneousCombustion].m_effect;
        if (effect_id != eSpellEffectNone
            && !gpCombatManager->IsQuickCombat()) {
            launch_sample(akSpellTraits[eSpellSpontaneousCombustion].m_sample);
            CSprite* spr =
                ResourceManager::GetSprite(akSpellEffectTraits[effect_id]
                                               .m_name);
            long x = armyToAttack->MidX() - spr->GetWidth() / 2;
            long y = armyToAttack->MidY() - spr->GetHeight() / 2;
            for (long frame = 0; frame < spr->GetNumFrames(); frame++) {
                gpCombatManager->DrawFrame(false, false, false,
                    combatManager::BASE_COMBAT_ANIMATION_PERIOD, true, true);
                gpCombatManager->DrawSpellEffect(spr, frame, x, y, false, false);
                gpCombatManager->UpdateCombatArea();
            }
            gpCombatManager->DrawFrame();
            ResourceManager::Dispose(spr);
        }
        gpCombatManager->ClearEffects();
        int total_killed = 0;
        int total_damage = 0;
        army* first = NULL;
        bool multiple_targets = false;
        // Retail bug: nothing leaves out the Magogs themselves. With the
        // Bow of the Sharpshooter they can shoot a stack next to them and
        // burn in their own fire. A target of one hex is hit last, only by
        // the ones that are left.
        for (long i = 0; i < COMBAT_DIRECTION_COUNT + 1; i++) {
            long hex = i == COMBAT_DIRECTION_COUNT
                           ? targetCellIndex
                           : GetAdjacentCellIndexNoArmy(targetCellIndex, i);
            hexcell* cell = &gpCombatManager->cell[hex];
            if (gpCombatManager->ValidHex(hex) && cell->HasArmy()) {
                const int index = cell->armyIndex;
                long group = cell->armyGroup;
                army* a = cell->get_army();
                int killed;
                int damage;
                if (gpCombatManager->ArmyEffected[group][index] == 0) {
                    gpCombatManager->ArmyEffected[group][index] = true;
                    if (first == NULL)
                        first = a;
                    else if (first->armyType != a->armyType)
                        multiple_targets = true;
                    DamageEnemy(a, &damage, &killed, true);
                    total_damage += damage;
                    total_killed += killed;
                }
            }
        }
        if (total_damage > 0) {
            if (multiple_targets)
                first = NULL;
            gpCombatManager->damage_message(GetName(),
                                            numTroops, total_damage, first,
                                            total_killed);
            gpCombatManager->PowEffect(effect_id, 1);
        }
    } else if (armyType == eCreatureLich
               || armyType == eCreaturePowerLich) {
        TSpellEffectID effect = akSpellTraits[eSpellDeathCloud].m_effect;
        if (effect != eSpellEffectNone
            && !gpCombatManager->IsQuickCombat()) {
            launch_sample(akSpellTraits[eSpellDeathCloud].m_sample);
            CSprite* spr =
                ResourceManager::GetSprite(akSpellEffectTraits[effect]
                                               .m_name);
            long x = armyToAttack->MidX() - spr->GetWidth() / 2;
            long y = armyToAttack->MidY() - spr->GetHeight() / 2;
            for (long frame = 0; frame < spr->GetNumFrames(); frame++) {
                gpCombatManager->DrawFrame(false, false, false,
                    combatManager::DEFAULT_FRAME_DELAY, true, true);
                gpCombatManager->DrawSpellEffect(spr, frame, x, y, false, false);
                gpCombatManager->UpdateCombatArea();
            }
            gpCombatManager->DrawFrame();
            ResourceManager::Dispose(spr);
        }
        gpCombatManager->ClearEffects();
        int total_killed = 0;
        int total_damage = 0;
        army* first = NULL;
        bool multiple_targets = false;
        for (long i = 0; i < COMBAT_DIRECTION_COUNT + 1; i++) {
            long hex = i == COMBAT_DIRECTION_COUNT
                           ? targetCellIndex
                           : GetAdjacentCellIndexNoArmy(targetCellIndex, i);
            hexcell* cell = &gpCombatManager->cell[hex];
            if (gpCombatManager->ValidHex(hex) && cell->HasArmy()) {
                const int index = cell->armyIndex;
                const int group = cell->armyGroup;
                army* a = cell->get_army();
                int killed;
                int damage;
                if ((i == COMBAT_DIRECTION_COUNT || a->Is(creatureAlive))
                    && gpCombatManager->ArmyEffected[group][index] == 0) {
                    gpCombatManager->ArmyEffected[group][index] = true;
                    DamageEnemy(a, &damage, &killed, true);
                    total_damage += damage;
                    total_killed += killed;
                    if (first == NULL)
                        first = a;
                    else if (first->armyType != a->armyType)
                        multiple_targets = true;
                }
            }
        }
        if (total_damage > 0) {
            if (multiple_targets)
                first = NULL;
            gpCombatManager->damage_message(GetName(),
                                            numTroops, total_damage, first,
                                            total_killed);
            gpCombatManager->PowEffect(eSpellEffectNone, 1);
        }
    } else {
        int iDamage;
        int iKilled;
        DamageEnemy(armyToAttack, &iDamage, &iKilled, true);
        gpCombatManager->PowEffect(eSpellEffectNone, 0);
        gpCombatManager->damage_message(GetName(), numTroops, iDamage,
                                        armyToAttack, iKilled);
        if (!gpCombatManager->IsQuickCombat())
            WaitSample(SHOOT_SAMPLE);
    }
}

// Turn to face the target, fire, then restore the original facing.
//
// Dead in retail (never read; SoD 3.1 /Od 0x47cd30, unconfirmed in Complete):
// the first save of oldFacing and the two vertical coordinates.
VA(0x00440160, 0x1A6)
DC_ADDRESS(0x045e70, 0x150)
MAC_ADDRESS(0x04bd10, 0x1a0)
OD_ADDRESS(0x47cd30, 0x1e8)
DC_LOC(1541, 68)
void army::range_attack()
{
    long oldFacing = facing;
    yModify = NULL;
    if (groupToAttack < 0 || indexToAttack < 0)
        return;
    army* target = &gpCombatManager->Armies[groupToAttack][indexToAttack];
    if (armyType == eCreatureArrowTower) {
        gpCombatManager->KeepAttack(indexToAttack);
        return;
    }
    long targetX = gpCombatManager->cell[target->gridIndex].refX;
    long targetY = gpCombatManager->cell[target->gridIndex].refY;
    long ourHex = get_second_grid_index();
    long ourX = gpCombatManager->cell[ourHex].refX;
    long ourY = gpCombatManager->cell[ourHex].refY;
    oldFacing = facing;
    if (targetX > ourX && facing != FACING_RIGHT) {
        SetupAnimation();
        Turn(true);
    }
    if (targetX < ourX && facing != FACING_LEFT) {
        SetupAnimation();
        Turn(true);
    }
    range_attack(target);
    // Retail bug: The second volley does not ask for another shot, so a
    // stack with one shot left still shoots twice.
    if (Is(creatureTwoAttacks) && target->numTroops > 0)
        range_attack(target);
    if (armyType == eCreatureBallista && target->numTroops > 0
        && get_controller()
        && get_controller()->SSLevel[eSecSkillBattlefieldBallistics]
               > eMasteryBasic) {
        range_attack(target);
    }
    if (facing != oldFacing) {
        SetupAnimation();
        Turn(true);
    }
    CancelSpellType(ARMY_CANCEL_SPELLS_AFTER_ATTACK);
}

// Directions around the occupied hexes (#). The two extra neighbors
// lie between the ends of a wide stack, so use the tables to turn.
//
//      5   0           5   6   0
//    4   #   1       4   #   #   1
//      3   2           3   7   2
DC_ADDRESS(0x045fc0, 0x46)
MAC_ADDRESS(0x04beb0, 0x60)
DC_LOC(1629, 6)
long army::get_clockwise(long direction) const
{
    if (Is(creatureDoubleWide)) {
        direction = g_wideDirectionRingIndex[direction];
        direction = (direction + 1) % COMBAT_DIRECTION_WIDE_COUNT;
        return g_wideDirectionRingOrder[direction];
    }
    return (direction + 1) % COMBAT_DIRECTION_COUNT;
}

DC_ADDRESS(0x046008, 0x46)
MAC_ADDRESS(0x04bf10, 0x60)
DC_LOC(1643, 6)
long army::get_counter_clockwise(long direction) const
{
    if (Is(creatureDoubleWide)) {
        direction = g_wideDirectionRingIndex[direction];
        direction = (direction + COMBAT_DIRECTION_WIDE_COUNT - 1)
                  % COMBAT_DIRECTION_WIDE_COUNT;
        return g_wideDirectionRingOrder[direction];
    }
    return (direction + COMBAT_DIRECTION_COUNT - 1) % COMBAT_DIRECTION_COUNT;
}

// A set bit skips a direction. The caller collects the damage,
// kills and fire shield damage across all targets.
VA(0x00440310, 0x1EB)
DC_ADDRESS(0x046050, 0x150)
MAC_ADDRESS(0x04bf70, 0x1fc)
OD_ADDRESS(0x47d0a0, 0x18e)
DC_LOC(1665, 46)
void army::do_multi_head_attack(unsigned attackMask, int* damage, int* killed,
                                long* fire_damage)
{
    army* first_target = NULL;
    bool mixedTypes = false;
    for (int i = 0; i < COMBAT_DIRECTION_WIDE_COUNT; i++) {
        if (!(attackMask & (1 << i))) {
            long hex = get_adjacent_hex(i);
            if (gpCombatManager->ValidHex(hex)) {
                army* target = gpCombatManager->cell[hex].get_army();
                if (!target)
                    continue;
                if (!target->hitByCreature) {
                    int iTempDamage;
                    int iTempKilled;
                    long fireShieldDamage = DamageEnemy(
                        target, &iTempDamage, &iTempKilled, false);
                    if (fireShieldDamage > 0) {
                        target->show_fire_shield = true;
                        *fire_damage += fireShieldDamage;
                    }
                    *damage += iTempDamage;
                    *killed += iTempKilled;
                    gpCombatManager->MarkCreatureEffect(target->group,
                                                        target->index);
                    target->hitByCreature = true;
                    if (!first_target
                        || first_target->armyType == target->armyType)
                        first_target = target;
                    else
                        mixedTypes = true;
                }
            }
        }
    }
    if (mixedTypes)
        first_target = NULL;
    gpCombatManager->damage_message(GetName(), numTroops,
                                    *damage, first_target, *killed);
}

// Queue a special attack for the impact animation. Return true for
// blindness, petrification or paralysis to prevent retaliation.
VA(0x00440500, 0x4B4)
DC_ADDRESS(0x0461a0, 0x33e)
MAC_ADDRESS(0x04c16c, 0x440)
OD_ADDRESS(0x47d2a0, 0x3d9)
DC_LOC(1717, 123)
bool army::check_special_attack(army* target)
{
    switch (armyType) {
    case eCreatureGhostDragon:
        if (target->Is(creatureAlive) && SRandom(1, 100) <= 20
            && target->numTroops > 0
            && gpCombatManager->SpellCastWorks(eSpellAge,
                                               get_controlling_side(),
                                               target, true, combatManager::eCasterCreature))
            target->iPostPowSpellToCast = eSpellAge;
        break;
    case eCreatureZombieLord:
        if (target->Is(creatureAlive) && SRandom(1, 100) <= 20
            && target->numTroops > 0
            && gpCombatManager->SpellCastWorks(eSpellDisease,
                                               get_controlling_side(),
                                               target, true, combatManager::eCasterCreature))
            target->iPostPowSpellToCast = eSpellDisease;
        break;
    case eCreatureUnicorn:
    case eCreatureWarUnicorn:
        if (SRandom(1, 100) <= 20 && target->numTroops > 0
            && gpCombatManager->SpellCastWorks(eSpellBlind,
                                               get_controlling_side(),
                                               target, true, combatManager::eCasterCreature)) {
            target->iPostPowSpellToCast = eSpellBlind;
            return true;
        }
        break;
    case eCreatureTreefolk:
    case eCreatureBriarTreefolk:
        if (add_item(target->binders, this)) {
            target->iPostPowSpellToCast = eSpellBind;
            add_item(bound_armies, target);
        }
        break;
    case eCreatureBlackKnight:
    case eCreatureBlackLord:
    case eCreatureMummy:
        if (SRandom(1, 100) <= 25 && target->numTroops > 0
            && gpCombatManager->SpellCastWorks(eSpellCurse,
                                               get_controlling_side(),
                                               target, true, combatManager::eCasterCreature))
            target->iPostPowSpellToCast = eSpellCurse;
        break;
    case eCreatureMedusa:
    case eCreatureMedusaQueen:
    case eCreatureBasilisk:
    case eCreatureGreaterBasilisk:
        if (SRandom(1, 100) <= 20 && target->numTroops > 0
            && gpCombatManager->SpellCastWorks(eSpellStoneGaze,
                                               get_controlling_side(),
                                               target, true, combatManager::eCasterCreature)) {
            target->iPostPowSpellToCast = eSpellStoneGaze;
            return true;
        }
        break;
    case eCreatureRustDragon:
        if (target->numTroops > 0 && target->sMonInfo.defenseSkill > 0)
            target->iPostPowSpellToCast = eSpellAcidBreathDefense;
        break;
    case eCreatureWyvernMonarch:
        if (target->Is(creatureAlive) && SRandom(1, 100) <= 30
            && target->numTroops > 0
            && gpCombatManager->SpellCastWorks(eSpellPoison,
                                               get_controlling_side(),
                                               target, true, combatManager::eCasterCreature))
            target->iPostPowSpellToCast = eSpellPoison;
        break;
    case eCreatureScorpicore:
        if (SRandom(1, 100) <= 20 && target->numTroops > 0
            && gpCombatManager->SpellCastWorks(eSpellParalyze,
                                               get_controlling_side(),
                                               target, true, combatManager::eCasterCreature)) {
            target->iPostPowSpellToCast = eSpellParalyze;
            return true;
        }
        break;
    }
    return false;
}

// Show all triggered fire shields together and deal the combined damage.
VA(0x004409c0, 0x1F9)
DC_ADDRESS(0x0464e0, 0x178)
MAC_ADDRESS(0x04c5ac, 0x258)
OD_ADDRESS(0x47d770, 0x1e8)
DC_LOC(1846, 45)
void army::do_fire_shield(long damage)
{
    long side;
    int i;
    army* a;
    gpCombatManager->ResetLimitCreature();
    gpCombatManager->MarkCreatureEffect(group, index);
    for (side = 0; side < combatManager::NUM_SIDES; side++) {
        a = &gpCombatManager->Armies[side][0];
        for (i = gpCombatManager->numArmies[side]; i-- > 0; a++) {
            if (a->show_fire_shield) {
                gpCombatManager->MarkCreatureEffect(side, a->index);
                a->bShowPowEffect = true;
            }
        }
    }
    for (side = 0; side < combatManager::NUM_SIDES; side++) {
        a = &gpCombatManager->Armies[side][0];
        for (i = gpCombatManager->numArmies[side]; i-- > 0; a++)
            a->show_fire_shield = false;
    }
    int killed = Damage(damage);
    SAMPLE2 sample;
    if (!gpCombatManager->IsQuickCombat())
        sample = LoadPlaySample(akSpellTraits[eSpellFireShield].m_sample);
    gpCombatManager->PowEffect(eSpellEffectFireShield, 0);
    gpCombatManager->damage_message(akSpellTraits[eSpellFireShield].m_name, 1,
                                    damage, this, killed);
    if (!gpCombatManager->IsQuickCombat())
        WaitEndSample(sample);
}

// Resolve effects that depend on the result of the attack. Life drain
// cannot restore more than the victim's remaining life. Death stare
// kills at most one victim for every ten gorgons, rounded up.
//
// Dead in retail (never used; SoD 3.1 /Od 0x47e2aa, confirmed in Complete):
// the rust dragon's local string.
VA(0x00440bc0, 0xA41)
DC_ADDRESS(0x046658, 0x592)
MAC_ADDRESS(0x04c804, 0xa84)  // anchor-global
DC_LOC(1896, 142)
void army::do_post_attack(army* target, int iDamage, int iKilled,
                          int total_life)
{
    switch (armyType) {
    case eCreatureNosferatu: {
        if (!target->Is(creatureAlive))
            break;
        long damage_recovered = 0;
        long dead_vampires = 0;
        long missingTroops = origNumTroops - numTroops;
        damage_recovered = min(iDamage, total_life);
        damage_recovered = min(damage_recovered,
            missingTroops * sMonInfo.hitPoints + residualDamage);
        residualDamage -= damage_recovered;
        if (residualDamage < 0) {
            dead_vampires = (-residualDamage + sMonInfo.hitPoints - 1)
                            / sMonInfo.hitPoints;
            residualDamage += dead_vampires * sMonInfo.hitPoints;
            numTroops += dead_vampires;
        }
        if (damage_recovered > 0) {
            std::string result;
            const char* target_name =
                target->GetName(target->numTroops + iKilled);
            if (numTroops - dead_vampires == 1)
                result = format_string((*GameText)[GENERAL_TEXT_LIFE_DRAIN_ONE_FORMAT],
                                     GetName(CREATURE_NAME_SINGULAR),
                                     damage_recovered, target_name);
            else
                result = format_string((*GameText)[GENERAL_TEXT_LIFE_DRAIN_MANY_FORMAT],
                                     GetName(CREATURE_NAME_PLURAL),
                                     damage_recovered, target_name);
            if (dead_vampires > 0) {
                if (dead_vampires == 1)
                    result += (*GameText)[GENERAL_TEXT_LIFE_DRAIN_RAISE_ONE_SUFFIX];
                else
                    result += format_string((*GameText)[GENERAL_TEXT_LIFE_DRAIN_RAISE_MANY_SUFFIX_FORMAT],
                                          dead_vampires);
            }
            if (!gpCombatManager->IsQuickCombat()) {
                gpCombatManager->mainWindow->combat_message(
                    result.c_str(), true, false);
                SAMPLE2 sample = LoadPlaySample(
                    DATA_COMPGEN(0x00660a40, drainLifeSampleName,
                                 "DrainLif.wav"));
                gpCombatManager->SpellEffect(eSpellEffectDrainLife, this,
                    combatManager::DEFAULT_FRAME_DELAY, false);
                WaitEndSample(sample);
            }
        }
        break;
    }

    case eCreatureBronzeGorgon: {
        int stares = 0;
        if (!target->Is(creatureAlive))
            break;
        for (long i = 0; i < numTroops; i++) {
            if (Random(1, 100) <= 10)
                stares++;
        }
        stares = min(stares, target->numTroops);
        stares = min(stares, (numTroops + 9) / 10);
        if (stares > 0) {
            long damage =
                target->sMonInfo.hitPoints * stares - target->residualDamage;
            std::string result;
            if (stares == 1)
                result = format_string((*GameText)[GENERAL_TEXT_DEATH_STARE_ONE_FORMAT],
                                     target->GetName(stares),
                                     GetName());
            else
                result = format_string((*GameText)[GENERAL_TEXT_DEATH_STARE_MANY_FORMAT],
                                     stares,
                                     target->GetName(stares),
                                     GetName());
            SAMPLE2 death_stare_sample;
            if (!gpCombatManager->IsQuickCombat()) {
                gpCombatManager->mainWindow->combat_message(
                    result.c_str(), true, false);
                death_stare_sample = LoadPlaySample(
                    akSpellTraits[eSpellDeathStare].m_sample);
                gpCombatManager->SpellEffect(eSpellEffectDeathStare, target,
                    combatManager::DEFAULT_FRAME_DELAY, false);
            }
            target->Damage(damage);
            gpCombatManager->PowEffect(eSpellEffectNone, 1);
            if (!gpCombatManager->IsQuickCombat())
                WaitEndSample(death_stare_sample);
        }
        break;
    }

    case eCreatureThunderbird:
        if (target->numTroops > 0 && SRandom(1, 100) <= 20) {
            if (gpCombatManager->SpellCastWorks(eSpellLightningBolt,
                                                get_controlling_side(),
                                                target, true, combatManager::eCasterCreature)) {
                long damage = numTroops * 10;
                long killed;
                damage = gpCombatManager->ModifySpellDamage(
                    damage, eSpellLightningBolt, NULL, NULL, target, false);
                if (damage > 0) {
                    std::string result;
                    SAMPLE2 lightning_sample;
                    if (!gpCombatManager->IsQuickCombat()) {
                        result = format_string(
                            (*GameText)[GENERAL_TEXT_LIGHTNING_STRIKE_FORMAT],
                            target->GetName());
                        gpCombatManager->mainWindow->combat_message(
                            result.c_str(), true, false);
                        lightning_sample = LoadPlaySample(
                            DATA_COMPGEN(0x00660a30,
                                         lightningBoltSampleName,
                                         "LightBlt.wav"));
                        gpCombatManager->SpellEffect(eSpellEffectLightning_Bolt, target,
                            combatManager::LIGHTNING_BOLT_DELAY, false);
                    }
                    killed = target->Damage(damage);
                    gpCombatManager->damage_message(
                        akSpellTraits[eSpellLightningBolt].m_name, 1,
                        damage, target, killed);
                    target->bShowPowEffect = true;
                    gpCombatManager->PowEffect(eSpellEffectLightning_Dust, 1);
                    if (!gpCombatManager->IsQuickCombat())
                        WaitEndSample(lightning_sample);
                }
            }
        }
        break;

    case eCreatureSerpentFly:
    case eCreatureDragonFly:
        if (target->numTroops > 0) {
            if (gpCombatManager->SpellCastWorks(eSpellDispelHelpful,
                                                get_controlling_side(),
                                                target, true, combatManager::eCasterCreature))
                gpCombatManager->CastSpell(
                    eSpellDispelHelpful, target->gridIndex, combatManager::eCasterCreature,
                    combatManager::INVALID_HEX_INDEX, eMasteryNone, 3);
            if (armyType == eCreatureDragonFly
                && target->spellInfluence[eSpellWeakness] == 0) {
                if (gpCombatManager->SpellCastWorks(
                        eSpellWeakness, get_controlling_side(), target,
                        true, combatManager::eCasterCreature))
                    gpCombatManager->CastSpell(
                        eSpellWeakness, target->gridIndex, combatManager::eCasterCreature,
                        combatManager::INVALID_HEX_INDEX, eMasteryAdvanced, 3);
            }
        }
        break;

    case eCreatureRustDragon:
        if (target->numTroops > 0 && SRandom(1, 100) <= 20) {
            long damage = numTroops * SRandom(sMonInfo.damageLowBound, sMonInfo.damageHighBound) / 2;
            long killed;
            if (damage > 0) {
                std::string text;
                SAMPLE2 sample;
                if (!gpCombatManager->IsQuickCombat())
                    sample = LoadPlaySample(
                        akSpellTraits[eSpellAcidBreathDefense]
                            .m_sample);
                killed = target->Damage(damage);
                gpCombatManager->damage_message(
                    akSpellTraits[eSpellAcidBreathDefense].m_name, 1,
                    damage, target, killed);
                if (!gpCombatManager->IsQuickCombat()) {
                    gpCombatManager->SpellEffect(eSpellEffectAcidBreath, target,
                        combatManager::DEFAULT_FRAME_DELAY, false);
                    WaitEndSample(sample);
                }
                gpCombatManager->PowEffect(eSpellEffectNone, 1);
            }
        }
        break;
    }
}

// Resolve one melee strike. A hydra can hit every neighbor. Cerberus
// attacks the chosen hex and its two neighbors around the ring. Dragon
// breath can carry on through the target to a second stack.
// Return true if the defender cannot retaliate after this strike.
VA(0x00441610, 0x6A0)
DC_ADDRESS(0x046bec, 0x3c2)
MAC_ADDRESS(0x04d288, 0x638)  // corroborates
DC_LOC(2044, 166)
bool army::do_attack(army* armyToAttack, int direction)
{
    bool special = false;
    unsigned attackMask;
    army* behind = NULL;
    gpCombatManager->ResetHitByCreature();
    if (Is(creatureMultiHeaded)) {
        if (spellInfluence[eSpellBerserk])
            attackMask = GetAttackMask(gridIndex, ATTACK_CRITERIA_OCCUPIED,
                                       combatManager::INVALID_HEX_INDEX);
        else
            attackMask = GetAttackMask(gridIndex, ATTACK_CRITERIA_ENEMY,
                                       combatManager::INVALID_HEX_INDEX);
        if (armyType == eCreatureCerberus) {
            unsigned mask = COMBAT_DIRECTION_WIDE_MASK;
            mask &= ~(1u << direction);
            mask &= ~(1u << get_counter_clockwise(direction));
            mask &= ~(1u << get_clockwise(direction));
            attackMask |= mask;
        }
    } else {
        armyToAttack->hitByCreature = true;
        // The stack behind the target is struck whichever side it fights
        // for, so a breath can hit a friendly stack.
        if (Is(creatureHasExtendedAttack)) {
            int hex = get_adjacent_hex(direction);
            hex = GetAdjacentCellIndex(hex, direction);
            if (gpCombatManager->ValidHex(hex)) {
                behind = gpCombatManager->cell[hex].get_army();
                if (behind) {
                    if (behind->hitByCreature)
                        behind = NULL;
                    else
                        behind->hitByCreature = true;
                }
            }
        }
    }
    gpCombatManager->ResetLimitCreature();
    gpCombatManager->MarkCreatureEffect(group, index);
    CheckLuck();
    int iDamage = 0;
    int iKilled = 0;
    int iNextDamage = 0;
    int iNextKilled = 0;
    long fire_damage = 0;
    long total_life = 0;
    if (Is(creatureMultiHeaded)) {
        do_multi_head_attack(attackMask, &iDamage, &iKilled,
                             &fire_damage);
    } else {
        gpCombatManager->MarkCreatureEffect(armyToAttack->group,
                                            armyToAttack->index);
        if (behind)
            gpCombatManager->MarkCreatureEffect(behind->group, behind->index);
        total_life = armyToAttack->get_total_hit_points(false);
        fire_damage = DamageEnemy(armyToAttack, &iDamage, &iKilled, false);
        if (fire_damage > 0)
            armyToAttack->show_fire_shield = true;
        if (behind)
            DamageEnemy(behind, &iNextDamage, &iNextKilled, false);
    }
    gpCombatManager->ComputeMaxExtent();
    bShowAttackFrames = true;
    if (armyType == eCreatureHydra || armyType == eCreatureChaosHydra) {
        iShowAttackFrameType = cs_attack_r;
    } else if (gpCombatManager->IsQuickCombat()) {
        iShowAttackFrameType = cs_attack_r;
    } else if (direction == COMBAT_DIRECTION_WIDE_UPPER
               || direction == COMBAT_DIRECTION_NORTHWEST
               || direction == COMBAT_DIRECTION_NORTHEAST) {
        if (behind && stdIcon->IsValidSeq(cs_special_ur))
            iShowAttackFrameType = cs_special_ur;
        else if (armyType == eCreatureBallista)
            iShowAttackFrameType = cs_range_ur;
        else
            iShowAttackFrameType = cs_attack_ur;
    } else if (direction == COMBAT_DIRECTION_EAST
               || direction == COMBAT_DIRECTION_WEST) {
        if (behind && stdIcon->IsValidSeq(cs_special_r))
            iShowAttackFrameType = cs_special_r;
        else if (armyType == eCreatureBallista)
            iShowAttackFrameType = cs_range_r;
        else
            iShowAttackFrameType = cs_attack_r;
    } else {
        if (behind && stdIcon->IsValidSeq(cs_special_dr))
            iShowAttackFrameType = cs_special_dr;
        else if (armyType == eCreatureBallista)
            iShowAttackFrameType = cs_range_dr;
        else
            iShowAttackFrameType = cs_attack_dr;
    }
    special = check_special_attack(armyToAttack);
    gpCombatManager->PowEffect(eSpellEffectNone, 0);
    if (!Is(creatureMultiHeaded)) {
        // Retail bug: if a breath attack hits two stacks of the same
        // creature, the message only gives the damage and losses of the
        // first.
        if (behind && behind->armyType != armyToAttack->armyType)
            gpCombatManager->damage_message(
                GetName(), numTroops,
                iDamage + iNextDamage, NULL, iKilled + iNextKilled);
        else
            gpCombatManager->damage_message(
                GetName(), numTroops, iDamage, armyToAttack, iKilled);
    }
    do_post_attack(armyToAttack, iDamage, iKilled, total_life);
    if (fire_damage > 0)
        do_fire_shield(fire_damage);
    if (armyToAttack->residualBlindness && armyToAttack->blindFactor == 0.0)
        special = true;
    return special;
}

// Turn the defender toward the attacker for the exchange. Retaliation
// takes place between the attacker's first and second strikes.
VA(0x00441cb0, 0x2BE)
DC_ADDRESS(0x046fb0, 0x2c0)
MAC_ADDRESS(0x04d8c0, 0x36c)
OD_ADDRESS(0x47ed00, 0x354)
DC_LOC(2217, 135)
void army::do_attack(int direction)
{
    army* armyToAttack = NULL;
    int savedArmyToAttackFacing;
    iDrawPriority = combatManager::DP_ATTACKING;
    int hex = get_adjacent_hex(direction);
    if (!gpCombatManager->ValidHex(hex))
        return;
    armyToAttack = gpCombatManager->cell[hex].get_army();
    if (!armyToAttack)
        return;
    savedArmyToAttackFacing = armyToAttack->facing;
    int counter_direction = armyToAttack->get_attack_direction(this);
    if (armyToAttack->NeedToTurn(counter_direction)) {
        int savedSide = gpCombatManager->currArmyGroup;
        int savedSlot = gpCombatManager->currArmyIndex;
        gpCombatManager->currArmyGroup = armyToAttack->group;
        gpCombatManager->currArmyIndex = armyToAttack->index;
        armyToAttack->SetupAnimation();
        armyToAttack->Turn(true);
        gpCombatManager->currArmyGroup = savedSide;
        gpCombatManager->currArmyIndex = savedSlot;
    }
    if (armyToAttack->spellInfluence[eSpellBlind])
        armyToAttack->residualBlindness = true;
    if (armyToAttack->spellInfluence[eSpellParalyze])
        armyToAttack->residualParalyze = true;
    bool incapacitated = do_attack(armyToAttack, direction);
    joustBonus = 0;
    // Retail bug: Nothing checks that the attacker is still alive. If Fire
    // Shield has just killed it, the defender strikes an empty hex and uses
    // up a retaliation.
    if (armyToAttack->numTroops > 0
        && armyToAttack->can_retaliate(*this) && !incapacitated) {
        // Retail bug: Quick combat has nothing to show but still waits here,
        // and again before a second strike.
        GameTime::Delay(static_cast<int>(
            150.0f * combatManager::CombatSpeedMod[gConfig.iCombatSpeed]));
        gpCombatManager->currControl = 1 - gpCombatManager->currControl;
        armyToAttack->do_attack(this, counter_direction);
        gpCombatManager->currControl = 1 - gpCombatManager->currControl;
        armyToAttack->retaliationCount--;
    }
    armyToAttack->residualBlindness = false;
    armyToAttack->residualParalyze = false;
    if (Is(creatureTwoAttacks) && armyToAttack->numTroops > 0 && !Is(creatureShootingArmy)
        && !IsIncapacitated() && numTroops > 0) {
        GameTime::Delay(static_cast<int>(
            150.0f * combatManager::CombatSpeedMod[gConfig.iCombatSpeed]));
        do_attack(armyToAttack, direction);
    }
    if (!armyToAttack->Is(creatureDead)) {
        if (savedArmyToAttackFacing != armyToAttack->facing) {
            int savedSide = gpCombatManager->currArmyGroup;
            int savedSlot = gpCombatManager->currArmyIndex;
            gpCombatManager->currArmyGroup = armyToAttack->group;
            gpCombatManager->currArmyIndex = armyToAttack->index;
            armyToAttack->SetupAnimation();
            armyToAttack->Turn(true);
            gpCombatManager->currArmyGroup = savedSide;
            gpCombatManager->currArmyIndex = savedSlot;
        }
    }
    CancelSpellType(ARMY_CANCEL_SPELLS_AFTER_ATTACK);
    groupToAttack = NO_COMBAT_STACK;
}

VA(0x00441f70, 0x26)
DC_ADDRESS(0x047270, 0x84)
MAC_ADDRESS(0x04dc2c, 0x44)
OD_ADDRESS(0x47f170, 0x38)
DC_LOC(2358, 19)
bool army::check_obstacle_attacks(bool is_walking)
{
    if (armyType == eCreatureArrowTower)
        return false;
    return gpCombatManager->check_obstacle_attacks(this, is_walking);
}

// Crossing a moat or quicksand ends the move. Check both halves of a
// wide stack and reveal quicksand before animating the step.
//
// Evidence: Mac 0x4dfd0 keeps the spell cancellation after the walk.
VA(0x00441fa0, 0x461)
DC_ADDRESS(0x0472f4, 0x2f8)
MAC_ADDRESS(0x04dc70, 0x3a4)  // anchor-global
DC_LOC(2386, 138)
bool army::WalkTo(int destIndex, bool restore_facing)
{
    groupToAttack = indexToAttack = NO_COMBAT_STACK;
    if (!FindPath(destIndex, GetSpeed(), false, false))
        return false;
    int save_facing = facing;
    remove_aura();
    remove_binding();
    bool succeeded = true;
    long stop;
    if (gpCombatManager->InPlacementPhase) {
        stop = 0;
    } else {
        stop = gpSearchArray->get_path_steps() - GetSpeed();
        if (stop < 0)
            stop = 0;
    }
    long last = gpSearchArray->get_path_steps() - 1;
    bool initial_walk = true;
    joustBonus = last - stop + 1;
    IsMoving = true;
    for (long i = last; i >= stop; i--) {
        const int direction = gpSearchArray->get_step(i);
        const int next_cell = GetAdjacentCellIndex(gridIndex, direction);
        if (gpCombatManager->should_lower_door(this, next_cell)) {
            if (!initial_walk) {
                EndWalk();
                currFrameType = cs_wait;
                currFrameIndex = 0;
                gpCombatManager->DrawFrame();
            }
            gpCombatManager->LowerDoor();
            gpCombatManager->Extent = heroWindowManager::NullLimits;
            initial_walk = true;
        }
        if (gpSearchArray->is_moat(static_cast<short>(next_cell))) {
            stop = i;
            succeeded = false;
        } else {
            unsigned int attributes = gpCombatManager->cell[next_cell].attributes;
            if (attributes & hexcell::IS_QUICKSAND) {
                stop = i;
                succeeded = false;
                gpCombatManager->GetObstacle(next_cell).is_visible = 1;
            }
        }
        if (Is(creatureDoubleWide)) {
            const int next_cell = GetAdjacentCellIndex(gridIndex, direction)
                                 + OffsetToFront();
            if (gpSearchArray
                    ->is_moat(static_cast<short>(next_cell))) {
                stop = i;
                succeeded = false;
            } else {
                unsigned int attributes =
                    gpCombatManager->cell[next_cell].attributes;
                if (attributes & hexcell::IS_QUICKSAND) {
                    stop = i;
                    succeeded = false;
                    gpCombatManager->GetObstacle(next_cell).is_visible = 1;
                }
            }
        }
        Walk(gpSearchArray->get_step(i), i == stop, initial_walk);
        initial_walk = false;
        // Retail bug: After an obstacle hurts the stack, Extent is empty.
        // The next step does not measure it again, so its first frame is
        // drawn over the standing stack.
        check_obstacle_attacks(i != stop);
        if (numTroops <= 0) {
            succeeded = false;
            break;
        }
    }
    if (numTroops > 0) {
        if (facing != save_facing && restore_facing)
            Turn(true);
        add_aura();
        currFrameType = cs_wait;
        currFrameIndex = 0;
    }
    IsMoving = false;
    CancelSpellType(ARMY_CANCEL_SPELLS_AFTER_MOVE);
    gpCombatManager->DrawFrame();
    gpCombatManager->TestRaiseDoor();
    return succeeded;
}

// The controller must be a hero. Luck above three gives no further bonus.
DC_ADDRESS(0x0475ec, 0xa4)
MAC_ADDRESS(0x04e014, 0x160)
DC_LOC(2528, 41)
void army::CheckLuck()
{
    iLuckStatus = 0;
    if (!get_controller())
        return;
    if (iLuck > 0
        && SRandom(1, GOOD_MORALE_LUCK_ROLL) <= min(iLuck, MORALE_LUCK_LIMIT)) {
        iLuckStatus = 1;
        if (!gpCombatManager->IsQuickCombat()) {
            launch_sample(DATA_COMPGEN(0x00660a20, goodLuckSampleName,
                                       "goodluck.82m"));
            sprintf(gText, (*GameText)[GENERAL_TEXT_GOOD_LUCK_FORMAT], GetName());
            gpCombatManager->mainWindow->combat_message(gText, true, false);
            gpCombatManager->SpellEffect(
                eSpellEffectFortune, this, combatManager::DEFAULT_FRAME_DELAY, false);
        }
    }
}

VA(0x00442410, 0x13B)
DC_ADDRESS(0x047690, 0x128)
MAC_ADDRESS(0x04e174, 0x160)
DC_LOC(2575, 42)
long army::get_adjusted_attack(const army* enemy,
                               bool ranged_attack) const
{
    long attack = sMonInfo.attackSkill;
    if (ranged_attack) {
        if (spellInfluence[eSpellPrecision])
            attack += precisionBonus;
    } else {
        if (spellInfluence[eSpellBloodLust])
            attack += bloodlustBonus;
    }
    if (spellInfluence[eSpellSlayer] && enemy) {
        if ((enemy->Is(creatureKing1) && slayerLevel >= eMasteryNone)
            || (enemy->Is(creatureKing2) && slayerLevel >= eMasteryAdvanced)
            || (enemy->Is(creatureKing3) && slayerLevel >= eMasteryExpert)) {
            // Mastery changes which creatures qualify. The bonus stays fixed.
            const int slayerBonus = 8;
            attack += slayerBonus;
            if (get_controller())
                attack += get_controller()->GetHeroSpellBonus(
                    eSpellSlayer, sMonInfo.level, slayerBonus);
        }
    }
    if (spellInfluence[eSpellFrenzy]) {
        // Retail bug: this is the defense against this enemy, so a
        // Behemoth's claws lower it first. Frenzy gives less attack against
        // Behemoths.
        long defense = get_adjusted_defense(enemy, false);
        attack = static_cast<long>(attack + defense * frenzyAdjust);
    }
    return attack;
}

VA(0x00442550, 0x35)
DC_ADDRESS(0x0477b8, 0x30)
MAC_ADDRESS(0x04e2d4, 0x48)
OD_ADDRESS(0x47f920, 0x40)
DC_LOC(2623, 4)
long army::get_attack_modifier(const army* enemy,
                               bool ranged_attack) const
{
    long adjusted = get_adjusted_attack(enemy, ranged_attack);
    return adjusted - akCreatureTypeTraits[armyType].attackSkill;
}

VA(0x00442590, 0xC2)
DC_ADDRESS(0x0477e8, 0xde)
MAC_ADDRESS(0x04e31c, 0x17c)
DC_LOC(2633, 31)
long army::get_adjusted_defense(const army* enemy,
                                bool frenzy_included) const
{
    if (frenzy_included && spellInfluence[eSpellFrenzy])
        return 0;
    long defense = sMonInfo.defenseSkill;
    if (enemy) {
        if (enemy->armyType == eCreatureYoungBehemoth)
            defense = static_cast<long>(defense - defense * 0.4f);
        else if (enemy->armyType == eCreatureAncientBehemoth)
            defense = static_cast<long>(defense - defense * 0.8f);
    }
    if (gpCombatManager->bMoatOn) {
        int secondHex = Is(creatureDoubleWide)
            ? gridIndex + OffsetToFront() : combatManager::INVALID_HEX_INDEX;
        if (gpCombatManager->IsInMoat(gridIndex, NULL)
            || gpCombatManager->IsInMoat(secondHex, NULL))
            defense -= 3;
    }
    return defense;
}

VA(0x00442660, 0x29)
DC_ADDRESS(0x0478c8, 0x32)
MAC_ADDRESS(0x04e498, 0x50)
OD_ADDRESS(0x47fad0, 0x38)
DC_LOC(2670, 4)
long army::get_defense_modifier() const
{
    long adjusted = get_adjusted_defense(NULL, true);
    return adjusted - akCreatureTypeTraits[armyType].defenseSkill;
}

// Dead in retail (never called; unconfirmed in Complete): The baseline
// multiplier leaves damage unchanged.
//
// Evidence: Dreamcast emits this helper. ComputeDefenderDamageReduction
// uses 1.0 directly in SoD and on Mac.
DC_ADDRESS(0x0478fc, 0x8)
DC_LOC(2680, 5)
inline double army::get_defense_damage_modifier(
    bool ranged_attack) const
{
    return 1.0;
}

// Hypnotize changes control while ownership stays with the original side.
VA(0x00442690, 0x39)
DC_ADDRESS(0x047904, 0x1e)
MAC_ADDRESS(0x04e4e8, 0x34)
OD_ADDRESS(0x47fb20, 0x28)
DC_LOC(2691, 3)
hero* army::get_controller() const
{
    return gpCombatManager->Heroes[get_controlling_side()];
}

VA(0x004426d0, 0x14)
DC_ADDRESS(0x047924, 0x1e)
MAC_ADDRESS(0x04e51c, 0x1c)
DC_LOC(2698, 3)
hero* army::get_owner() const
{
    return gpCombatManager->Heroes[get_owning_side()];
}

DC_ADDRESS(0x047944, 0xd0)
MAC_ADDRESS(0x04e538, 0xe4)
DC_LOC(2708, 26)
bool is_natural_enemy(TCreatureType attacker, TCreatureType defender)
{
    switch (attacker) {
    case eCreatureAngel:
    case eCreatureArchangel:
        return defender == eCreatureDevil
               || defender == eCreatureArchDevil;
    case eCreatureDevil:
    case eCreatureArchDevil:
        return defender == eCreatureAngel
               || defender == eCreatureArchangel;
    case eCreatureEfreet:
    case eCreatureEfreetSultan:
        return defender == eCreatureGenie
               || defender == eCreatureCaliph;
    case eCreatureGenie:
    case eCreatureCaliph:
        return defender == eCreatureEfreet
               || defender == eCreatureEfreetSultan;
    case eCreatureBlackDragon:
        return defender == eCreatureGreaterTitan;
    case eCreatureGreaterTitan:
        return defender == eCreatureBlackDragon;
    }
    return false;
}

VA(0x004426f0, 0x8B)
DC_ADDRESS(0x047a14, 0xe4)
MAC_ADDRESS(0x04e61c, 0xd8)
OD_ADDRESS(0x47fd30, 0x88)
DC_LOC(2740, 5)
double army::get_average_damage() const
{
    if (spellInfluence[eSpellBless])
        return sMonInfo.damageHighBound + blessFactor;
    if (spellInfluence[eSpellCurse])
        return max(sMonInfo.damageLowBound - curseFactor, 1);
    return (sMonInfo.damageHighBound + sMonInfo.damageLowBound) / 2.0;
}

VA(0x00442780, 0x100)
DC_ADDRESS(0x047af8, 0xd2)
MAC_ADDRESS(0x04e6f4, 0xdc)
DC_LOC(2756, 14)
long army::get_average_damage(const army& enemy, bool ranged_attack, long amount, bool limit_damage, long distance) const
{
    // Retail bug: Forgetfulness halves the shots of a stack, but this
    // estimate still counts every shooter. The computer expects twice the
    // damage.
    long baseDamage = static_cast<long>(amount * get_average_damage());
    army* target = const_cast<army*>(&enemy);
    long damage = adjust_damage(target, baseDamage, ranged_attack, true,
                                distance, NULL);
    long totalLife = enemy.get_total_hit_points(false);
    if (damage < 1)
        damage = 1;
    if (ranged_attack && Is(creatureTwoAttacks))
        damage *= 2;
    if (limit_damage && damage > totalLife)
        damage = totalLife;
    return damage;
}

VA(0x00442880, 0x68)
DC_ADDRESS(0x047bcc, 0x38)
MAC_ADDRESS(0x04e7d0, 0x70)
OD_ADDRESS(0x47fed0, 0x62)
DC_LOC(2776, 6)
bool army::is_enemy(const army* arg) const
{
    if (!arg)
        return false;
    if (this == arg)
        return false;
    if (spellInfluence[eSpellBerserk] || arg->spellInfluence[eSpellBerserk])
        return true;
    return get_controlling_side() != arg->get_owning_side();
}

// The Bow of the Sharpshooter allows shooting next to an enemy.
VA(0x004428f0, 0xF6)
DC_ADDRESS(0x047c04, 0x6e)
MAC_ADDRESS(0x04e840, 0x118)
DC_LOC(2790, 8)
bool army::can_shoot(const army* excluded) const
{
    // A ballista never runs out of shots, although they are still counted.
    if (armyType == eCreatureBallista
        || armyType == eCreatureArrowTower)
        return true;
    if (!Is(creatureShootingArmy) || sMonInfo.numShots <= 0)
        return false;
    hero* controller = gpCombatManager->Heroes[get_controlling_side()];
    return ((controller
             && controller->IsWieldingArtifact(eArtifactBowOfTheSharpshooter))
            || !enemy_is_adjacent(excluded))
           && (spellInfluence[eSpellForgetfulness] == 0 || forgetfulness_level < eMasteryAdvanced);
}

VA(0x004429f0, 0x5C)
DC_ADDRESS(0x047c74, 0x80)
MAC_ADDRESS(0x04e958, 0x94)
OD_ADDRESS(0x480050, 0x6f)
DC_LOC(2804, 7)
bool army::enemy_is_adjacent(const army* excluded) const
{
    if (gpCombatManager->enemy_is_adjacent(this, gridIndex, excluded))
        return true;
    if (Is(creatureDoubleWide))
        return gpCombatManager->enemy_is_adjacent(
            this, get_second_grid_index(), excluded);
    return false;
}

// Summons and siege engines lose value as their side's regular troops die.
VA(0x00442a50, 0x410)
DC_ADDRESS(0x047cf4, 0x472)
MAC_ADDRESS(0x04e9ec, 0x30c)  // anchor-global
DC_LOC(2820, 84)
double army::get_unit_combat_value(long lowest_attack, long lowest_defense,
                                   bool ranged,
                                   const army* excluded) const
{
    // Artillery multipliers by mastery.
    DATA(0x0063b7f0) static const double skill_value[kNumMasteries + 1] = { 1.0, 1.5, 1.5, 2.0 };
    long attackDiff = get_attack_modifier(NULL, ranged) - lowest_attack;
    long defenseDiff = get_defense_modifier() - lowest_defense;
    double attack;
    // Retail bug: the reduction is the part of the damage that still gets
    // through, so it should divide. Armorer, Shield and Air Shield make a
    // stack worth less to the computer instead of more.
    double defense = (defenseDiff * 0.05 + 1.0)
                     * ComputeDefenderDamageReduction(ranged);
    // Retail bug: excluded is never used. A melee stack that already stands
    // beside a shooter sees no gain in keeping it blocked.
    if (ranged && !can_shoot(NULL))
        ranged = false;
    attack = attackDiff * 0.05 + 1.0;
    if (!ranged && Is(creatureShootingArmy))
        attack *= 0.5;
    if (armyType == eCreatureBallista && get_controller()) {
        if (get_controller()->SSLevel[eSecSkillBattlefieldBallistics]
                > eMasteryBasic)
            attack *= 2;
        int skill = get_controller()->get_secondary_skill(
            eSecSkillBattlefieldBallistics);
        attack *= skill_value[skill];
    }
    if (spellInfluence[eSpellBless] || spellInfluence[eSpellCurse]) {
        double average_damage =
            (sMonInfo.damageHighBound + sMonInfo.damageLowBound) / 2.0;
        attack = get_average_damage() / average_damage * attack;
    }
    if (ranged && Is(creatureTwoAttacks))
        attack *= 2;
    double result = sqrt(attack * defense)
                    * akCreatureTypeTraits[armyType].baseFightValue;
    if (Is(creatureSiegeWeapon | creatureSummoned)) {
        long total = get_total_hit_points(false);
        long sum = 0;
        long i;
        army* stack = gpCombatManager->Armies[group];
        for (i = 0; i < gpCombatManager->numArmies[group]; i++, stack++) {
            if (!stack->Is(creatureSiegeWeapon | creatureDead | creatureSummoned))
                sum += stack->get_total_hit_points(false);
        }
        if (total == 0)
            result = 0.1;
        else
            // Retail bug: once the side's regular troops are dead, sum is
            // zero and its summoned stacks are worth nothing. The computer
            // stops casting spells at the elementals that are left.
            result = sum * result / (sum + total);
    }
    return result;
}

// Clones count for a fifth of their strength. For other troops, include
// the fraction of health left on the wounded creature.
VA(0x00442e60, 0x169)
DC_ADDRESS(0x048168, 0x186)
MAC_ADDRESS(0x04ecf8, 0x12c)
OD_ADDRESS(0x480420, 0x95)
DC_LOC(2910, 9)
long army::get_total_combat_value(long lowest_attack, long lowest_defense) const
{
    if (numTroops <= 0)
        return 0;
    bool ranged = can_shoot(NULL);
    double result = get_unit_combat_value(lowest_attack, lowest_defense,
                                         ranged, NULL);
    if (Is(creatureClone))
        return static_cast<long>(numTroops * result / 5.0);
    return static_cast<long>(get_total_hit_points(false)
                             * result / sMonInfo.hitPoints);
}

VA(0x00442fd0, 0xA9)
DC_ADDRESS(0x0482f0, 0x164)
MAC_ADDRESS(0x04ee24, 0x114)
OD_ADDRESS(0x4804e0, 0xc0)
DC_LOC(2928, 23)
long army::get_loss_combat_value(long lowest_attack, long lowest_defense,
                                 bool ranged, long damage,
                                 bool kills_only) const
{
    double result = get_unit_combat_value(lowest_attack, lowest_defense,
                                         ranged, NULL);
    if (Is(creatureClone))
        return static_cast<long>(numTroops * result / 5.0);
    if (kills_only)
        result = 1000.0;
    long lost = 0;
    if (damage % sMonInfo.hitPoints + residualDamage >= sMonInfo.hitPoints)
        lost = residualDamage;
    return static_cast<long>((damage + lost) * result / sMonInfo.hitPoints);
}

VA(0x00443080, 0x50)
DC_ADDRESS(0x048454, 0x4c)
MAC_ADDRESS(0x04ef38, 0x68)
OD_ADDRESS(0x4805d0, 0x7d)
DC_LOC(2960, 13)
long army::get_total_hit_points(bool simulated) const
{
    long total;
    if (Is(creatureClone))
        total = 1;
    else
        // Retail bug: the product no longer fits when a stack has more than
        // 2,147,483,647 hit points. The total is then usually negative, and
        // the computer takes the stack for dead.
        total = numTroops * sMonInfo.hitPoints - residualDamage;
    if (simulated) {
        total -= AI_expected_damage;
        total = max(total, 0);
    }
    return total;
}

VA(0x004430d0, 0x56)
DC_ADDRESS(0x0484a0, 0x2e)
MAC_ADDRESS(0x04efa0, 0x5c)
OD_ADDRESS(0x480670, 0x35)
DC_LOC(2982, 3)
void army::set_AI_expected_damage(long arg)
{
    AI_expected_damage = min(arg, get_total_hit_points(false));
}

VA(0x00443130, 0x25)
DC_ADDRESS(0x0484d0, 0x54)
MAC_ADDRESS(0x04effc, 0x30)
OD_ADDRESS(0x4806c0, 0x41)
DC_LOC(2988, 5)
float army::get_fire_shield_strength() const
{
    if (spellInfluence[eSpellFireShield])
        return fire_shield_strength;
    if (armyType == eCreatureEfreetSultan)
        return DATA_COMPGEN(0x0063b8b4, innateFireShieldStrength, 0.2f);
    return DATA_COMPGEN(0x0063ac64, zeroFireShieldStrength, 0.0f);
}

VA(0x00443160, 0x1BF)
DC_ADDRESS(0x048524, 0x168)
MAC_ADDRESS(0x04f02c, 0x204)
OD_ADDRESS(0x480720, 0x1c6)
DC_LOC(3002, 63)
int army::ComputeBaseDamage(bool simulate_only) const
{
    // Retail bug: Forgetfulness should only make half the stack forget how to
    // shoot. It also halves the damage when the stack fights hand to hand.
    const int adjusted_numTroops =
        spellInfluence[eSpellForgetfulness] > 0 && Is(creatureShootingArmy)
            ? max(numTroops / 2, 1)
            : numTroops;

    int low;
    int high;
    if (armyType == eCreatureBallista) {
        const hero* const controller = get_controller();
        low = (controller->GetPrimarySkill(ePriSkillAttack) + 1) * sMonInfo.damageLowBound;
        high = (controller->GetPrimarySkill(ePriSkillAttack) + 1) * sMonInfo.damageHighBound;
    } else {
        low = sMonInfo.damageLowBound;
        high = sMonInfo.damageHighBound;
    }

    int damage;
    if (spellInfluence[eSpellBless]) {
        damage = (high + blessFactor) * adjusted_numTroops;
    } else if (spellInfluence[eSpellCurse]) {
        damage = max(low - curseFactor, 1) * adjusted_numTroops;
    } else if (simulate_only) {
        damage = adjusted_numTroops * (high + low) / 2;
    } else {
        damage = 0;
        int i;
        // Large stacks roll a sample and scale its sum before rounding.
        const int sampleSize = 10;
        if (adjusted_numTroops > sampleSize) {
            for (i = 0; i < sampleSize; i++)
                damage += SRandom(low, high);
            damage = damage * adjusted_numTroops / sampleSize;
        } else {
            for (i = 0; i < adjusted_numTroops; i++)
                damage += SRandom(low, high);
        }
    }
    return damage;
}

// The damage estimate and the actual attack share this calculation.
// Only the actual attack announces a bonus against a natural enemy.
VA(0x00443320, 0x514)
MAC_ADDRESS(0x04f230, 0x530)
int army::computeAttackerBonus(int baseDamage, bool isShooting,
                                 army* defender, bool announce,
                                 long distance) const
{
    int bonus = 0;
    // Jousting adds 5% per hex traveled. Pikemen and Halberdiers are immune.
    if ((armyType == eCreatureCavalier
         || armyType == eCreatureChampion)
        && defender->armyType != eCreaturePikeman
        && defender->armyType != eCreatureHalberdier)
        bonus += distance * 0.05 * baseDamage;
    if (iLuckStatus > 0)
        bonus += baseDamage;

    long attack = get_adjusted_attack(defender, isShooting);
    long defense = defender->get_adjusted_defense(this, true);
    if (attack >= defense) {
        // Each point of attack over defense adds 5%, up to +300%.
        double factor = (attack - defense) * 0.05;
        if (factor > 3.0)
            factor = 3.0;
        bonus += baseDamage * factor;
    }

    if (defender != NULL) {
        switch (armyType) {
        case eCreatureEarthElemental:
        case eCreatureMagmaElemental:
            if (defender->armyType == eCreatureAirElemental
                || defender->armyType == eCreatureStormElemental)
                bonus += baseDamage;
            break;
        case eCreatureAirElemental:
        case eCreatureStormElemental:
            if (defender->armyType == eCreatureEarthElemental
                || defender->armyType == eCreatureMagmaElemental)
                bonus += baseDamage;
            break;
        case eCreatureWaterElemental:
        case eCreatureIceElemental:
            if (defender->armyType == eCreatureFireElemental
                || defender->armyType == eCreatureEnergyElemental)
                bonus += baseDamage;
            break;
        case eCreatureFireElemental:
        case eCreatureEnergyElemental:
            if (defender->armyType == eCreatureWaterElemental
                || defender->armyType == eCreatureIceElemental)
                bonus += baseDamage;
            break;
        }

        if (is_natural_enemy(armyType, defender->armyType)) {
            bonus += baseDamage / 2;
            if (announce) {
                if (!gpCombatManager->IsQuickCombat()) {
                    std::string text;
                    if (numTroops == 1)
                        text = format_string(
                            (*GameText)[GENERAL_TEXT_HATRED_DAMAGE_ONE_FORMAT],
                            GetName(),
                            defender->GetName());
                    else
                        text = format_string(
                            (*GameText)[GENERAL_TEXT_HATRED_DAMAGE_MANY_FORMAT],
                            GetName(),
                            defender->GetName());
                    gpCombatManager->mainWindow->combat_message(
                        text.c_str(), true, false);
                }
            }
        }
    }

    hero* controller = get_controller();
    if (controller != NULL) {
        if (isShooting)
            bonus = static_cast<int>(
                bonus + baseDamage * controller->GetArcheryFactor());
        else
            bonus = static_cast<int>(
                bonus + baseDamage * controller->GetOffenseFactor());
        if (spellInfluence[eSpellBless])
            bonus += controller->GetHeroSpellBonus(eSpellBless,
                                                   sMonInfo.level,
                                                   baseDamage);
    }
    return bonus;
}

VA(0x00443840, 0x344)
DC_ADDRESS(0x04868c, 0x582)
MAC_ADDRESS(0x04f760, 0x358)
DC_LOC(3076, 145)
int army::ComputeAttackerDamageBonuses(int base_damage,
                                       bool is_shooting,
                                       army* defender,
                                       bool simulate_only,
                                       long distance) const
{
    // Chance of double damage with a ballista, by Artillery mastery.
    DATA(0x0063b810) static const int double_chance[kNumMasteries + 1] = { 0, 50, 75, 100 };
    int bonus = computeAttackerBonus(base_damage, is_shooting, defender,
                                        simulate_only == 0, distance);
    switch (armyType) {
    case eCreatureBallista: {
        long mastery = get_controller()->get_secondary_skill(
            eSecSkillBattlefieldBallistics);
        if (!simulate_only
            && SRandom(1, 100) <= double_chance[mastery]) {
            bonus += base_damage;
            if (!gpCombatManager->IsQuickCombat()) {
                std::string text;
                text = format_string((*GameText)[GENERAL_TEXT_DOUBLE_DAMAGE_ONE_FORMAT],
                                     GetName());
                gpCombatManager->mainWindow->combat_message(
                    text.c_str(), true, false);
            }
        }
        break;
    }

    case eCreatureBlackLord:
        if (!simulate_only && SRandom(1, 100) <= 20) {
            bonus += base_damage;
            if (!gpCombatManager->IsQuickCombat()) {
                std::string text;
                if (numTroops == 1)
                    text = format_string((*GameText)[GENERAL_TEXT_DOUBLE_DAMAGE_ONE_FORMAT],
                                         GetName());
                else
                    text = format_string((*GameText)[GENERAL_TEXT_DOUBLE_DAMAGE_MANY_FORMAT],
                                         GetName());
                gpCombatManager->mainWindow->combat_message(
                    text.c_str(), true, false);
                SAMPLE2 sample = LoadPlaySample(
                    DATA_COMPGEN(0x00660a50, deathBlowSampleName,
                                 "Deathblo.wav"));
                gpCombatManager->SpellEffect(
                    eSpellEffectDeathBlow, defender, combatManager::DEFAULT_FRAME_DELAY,
                    false);
                WaitEndSample(sample);
            }
        }
        break;
    }
    return bonus;
}

DC_ADDRESS(0x048c10, 0x50)
MAC_ADDRESS(0x04fab8, 0x8)
DC_LOC(3230, 4)
int army::ComputeDefenderDamageBonuses(int base_damage) const
{
    return 0;
}

VA(0x00443b90, 0x1FE)
DC_ADDRESS(0x048c60, 0x364)
MAC_ADDRESS(0x04fac0, 0x244)
DC_LOC(3243, 66)
double army::ComputeAttackerDamageReduction(const army* defender,
                                            bool is_shooting) const
{
    double reduction = 1.0;
    long attack = get_adjusted_attack(defender, is_shooting);
    long defense = defender->get_adjusted_defense(this, true);
    if (defense > attack) {
        // Each point of defense over attack removes 2.5%, up to 70%.
        double attack_vs_defense = 1.0 - (defense - attack) * 0.025;
        if (attack_vs_defense < 0.3)
            attack_vs_defense = 0.3;
        reduction *= attack_vs_defense;
    }
    if (armyType == eCreaturePsychicElemental
            && defender->Is(creatureImmuneToMindSpells))
        reduction *= 0.5;
    if (armyType == eCreatureMagicElemental
            && (defender->armyType == eCreatureMagicElemental
                || defender->armyType == eCreatureBlackDragon))
        reduction *= 0.5;
    if (is_shooting) {
        int hex = gridIndex;
        if (Is(creatureDoubleWide))
            hex = get_second_grid_index();
        if (gpCombatManager->ShotIsThroughWall(this, hex, defender->gridIndex))
            reduction *= 0.5;
        if (gpCombatManager->ShotIsNotOptimal(this, defender))
            reduction *= 0.5;
    }
    if (Is(creatureShootingArmy) && !is_shooting && !Is(creatureNoMeleePenalty))
        reduction *= 0.5;
    if (residualBlindness && residualParalyze)
        reduction = min(blindFactor,
                        akSpellTraits[eSpellBlind].m_mastery_bonus[eMasteryAdvanced] / 100.0)
                    * reduction;
    else if (residualBlindness)
        reduction = blindFactor * reduction;
    else if (residualParalyze)
        reduction = akSpellTraits[eSpellBlind].m_mastery_bonus[eMasteryAdvanced] / 100.0
                    * reduction;
    return reduction;
}

VA(0x00443d90, 0x9C)
DC_ADDRESS(0x048fc4, 0x12e)
MAC_ADDRESS(0x04fd04, 0x88)
OD_ADDRESS(0x481520, 0xa1)
DC_LOC(3319, 28)
double army::ComputeDefenderDamageReduction(bool is_shooting) const
{
    double reduction = 1.0;
    if (is_shooting) {
        if (spellInfluence[eSpellAirShield])
            reduction *= airShieldDamageFactor;
    } else {
        if (spellInfluence[eSpellShield])
            reduction *= shieldDamageFactor;
    }
    if (spellInfluence[eSpellStoneGaze])
        reduction *= 0.5;
    hero* castingHero = get_controller();
    if (castingHero)
        reduction *= castingHero->GetDefenseFactor();
    return reduction;
}

// The tactical AI estimates damage without random bonuses or messages.
VA(0x00443e30, 0x101)
MAC_ADDRESS(0x04fd8c, 0xf4)  // anchor-callee (ai_tactical's two skill-value; MAC_ABSTRACTION_FROM(tokens1:c55baa363583,55.5556): DC-backed bool ranged interface and accumulated damage local; masked shape rises from 40 to 48 of 61 retail instructions.
long army::getEstimatedDamage(const army* target, long amount,
                                bool ranged, long distance) const
{
    if (!target)
        return 0;
    long damage = amount;
    damage += computeAttackerBonus(
        amount, ranged, const_cast<army*>(target), false, distance);
    damage += target->ComputeDefenderDamageBonuses(amount);
    damage = static_cast<long>(
        damage * ComputeAttackerDamageReduction(target, ranged));
    damage = static_cast<long>(
        damage * target->ComputeDefenderDamageReduction(ranged));
    if (damage <= 0)
        damage = 1;
    return damage;
}

// A lucky shot with Attack four points above Defense gets two
// bonuses on the same roll. A wall and long range each halve the sum.
// A hero's Archery would add a third bonus before the halving.
//
//    (100 + 100 + 20) / 2 / 2 = 55
//    base  luck   +4  wall  range
VA(0x00443f40, 0x14F)
DC_ADDRESS(0x0490f4, 0x16c)
MAC_ADDRESS(0x04fe80, 0x134)
OD_ADDRESS(0x4816d0, 0xea)
DC_LOC(3356, 40)
long army::adjust_damage(army* enemy, long base_damage, bool bIsShot,
                         bool simulated, long distance,
                         long* fire_damage) const
{
    if (fire_damage)
        *fire_damage = 0;
    if (!enemy)
        return 0;
    int total_damage = base_damage;
    total_damage += ComputeAttackerDamageBonuses(
        base_damage, bIsShot, enemy, simulated, distance);
    total_damage += enemy->ComputeDefenderDamageBonuses(base_damage);
    if (fire_damage) {
        *fire_damage = gpCombatManager->compute_fire_shield_damage(
            total_damage, this, enemy, enemy->get_total_hit_points(false));
    }
    total_damage = static_cast<long>(
        total_damage * ComputeAttackerDamageReduction(enemy, bIsShot));
    total_damage = static_cast<long>(
        total_damage * enemy->ComputeDefenderDamageReduction(bIsShot));
    if (total_damage <= 0)
        total_damage = 1;
    return total_damage;
}

DC_ADDRESS(0x049260, 0x68)
MAC_ADDRESS(0x04ffb4, 0x98)
DC_LOC(3406, 26)
long army::DamageEnemy(army* enemy, int* iDamage, int* iKilled,
                       bool bIsShot)
{
    long fire_damage = 0;
    if (!enemy)
        return 0;
    long damage = ComputeBaseDamage(false);
    long adjusted = adjust_damage(enemy, damage, bIsShot, false, joustBonus,
                                  &fire_damage);
    *iDamage = adjusted;
    *iKilled = enemy->Damage(adjusted);
    iLuckStatus = 0;
    return fire_damage;
}

VA(0x00444090, 0x8F)
DC_ADDRESS(0x0492c8, 0x92)
MAC_ADDRESS(0x05004c, 0xac)
OD_ADDRESS(0x4818a0, 0xcc)
DC_LOC(3441, 31)
int army::Damage(int damage)
{
    damage += residualDamage;
    int killed = damage / sMonInfo.hitPoints;
    // Retail bug: The remainder stays after the last creature dies, so
    // get_total_hit_points can be negative for a dead stack.
    residualDamage = damage % sMonInfo.hitPoints;
    if (Is(creatureClone)) {
        killed = numTroops;
        residualDamage = 0;
    }
    bSomeUnitsDamaged = true;
    if (killed > 0) {
        numTroopsToShowOverride = numTroops;
    }
    if (killed > numTroops)
        killed = numTroops;
    numTroops -= killed;
    if (numTroops <= 0)
        bAllUnitsKilled = true;
    CancelSpellType(ARMY_CANCEL_SPELLS_AFTER_DAMAGE);
    return killed;
}

// Dead in retail (never called; SoD 3.1 /Od 0x4819a0, unconfirmed in Complete):
// the stack's raw fighting strength before bonuses.
DC_ADDRESS(0x04935c, 0x44)
OD_ADDRESS(0x4819a0, 0x2f)
DC_LOC(3481, 2)
unsigned long army::Strength()
{
    return akCreatureTypeTraits[armyType].baseFightValue * numTroops;
}

// For a wide stack, save the body in both hexes only when both have room.
VA(0x00444120, 0x3A6)
DC_ADDRESS(0x0493a0, 0x2f4)
MAC_ADDRESS(0x0500f8, 0x338)
OD_ADDRESS(0x4819e0, 0x3cc)
DC_LOC(3492, 130)
void army::ProcessDeath(int bFadeElementals)
{
    if (Is(creatureDead))
        return;

    remove_aura();
    remove_binding();

    if (!spellInfluence[eSpellHypnotize]) {
        if (Random(1, 100) < 60)
            gpCombatManager->PlayDoh[get_owning_side()] = 1;
        else if (Random(1, 100) < 80)
            gpCombatManager->PlayYeah[1 - get_owning_side()] = 1;
    }

    CancelAllSpells();

    sMonInfo.attributes |= creatureDead;
    bAllUnitsKilled = false;

    if (!gpCombatManager->ValidHex(gridIndex))
        return;

    hexcell* cell = &gpCombatManager->cell[gridIndex];
    int iGI2;
    hexcell* cell2;
    if (Is(creatureDoubleWide)) {
        iGI2 = gridIndex + OffsetToFront();
        cell2 = &gpCombatManager->cell[iGI2];
    }
    if (LeavesNoBody()) {
        gpCombatManager->bCreatureVanish[group][index] = 1;
        gpCombatManager->bSomeCreaturesVanish = true;
    } else {
        if (cell->iBodiesInHex < hexcell::MAX_BODIES
            && (!Is(creatureDoubleWide)
                || cell2->iBodiesInHex < hexcell::MAX_BODIES)) {
            if (gpCombatManager->cell[gridIndex].HasArmy()) {
                cell->deadArmyGroup[cell->iBodiesInHex] =
                    gpCombatManager->cell[gridIndex].armyGroup;
                cell->deadArmyIndex[cell->iBodiesInHex] =
                    gpCombatManager->cell[gridIndex].armyIndex;
                cell->deadPartOfDouble[cell->iBodiesInHex] =
                    gpCombatManager->cell[gridIndex].partOfDouble;
                cell->iBodiesInHex++;
            }
            if (Is(creatureDoubleWide)) {
                if (gpCombatManager->cell[iGI2].HasArmy()) {
                    cell2->deadArmyGroup[cell2->iBodiesInHex] =
                        gpCombatManager->cell[iGI2].armyGroup;
                    cell2->deadArmyIndex[cell2->iBodiesInHex] =
                        gpCombatManager->cell[iGI2].armyIndex;
                    cell2->deadPartOfDouble[cell2->iBodiesInHex] =
                        gpCombatManager->cell[iGI2].partOfDouble;
                    cell2->iBodiesInHex++;
                }
            }
        }
        gpCombatManager->highlighterOn = false;
        cell->armyGroup = NO_COMBAT_STACK;
        cell->armyIndex = NO_COMBAT_STACK;
        if (Is(creatureDoubleWide)) {
            cell2->armyGroup = NO_COMBAT_STACK;
            cell2->armyIndex = NO_COMBAT_STACK;
        }
    }
    if (iMirrorSourceIndex != NO_COMBAT_STACK) {
        army* original =
            &gpCombatManager->Armies[group][iMirrorSourceIndex];
        if (original->iMirrorDestIndex == index)
            original->iMirrorDestIndex = NO_COMBAT_STACK;
    }
    if (iMirrorDestIndex != NO_COMBAT_STACK) {
        army* clone =
            &gpCombatManager->Armies[group][iMirrorDestIndex];
        clone->numTroops = 0;
        clone->ProcessDeath(0);
    }
}

VA(0x004444d0, 0x3B)
DC_ADDRESS(0x049694, 0x48)
MAC_ADDRESS(0x050430, 0x7c)  // decorated identity + CancelIndividualSpell edges
OD_ADDRESS(0x481ed0, 0x53)
DC_LOC(3631, 21)
void army::CancelSpellType(int iSpellType)
{
    switch (iSpellType) {
    case ARMY_CANCEL_SPELLS_AFTER_ATTACK:
        CancelIndividualSpell(eSpellBerserk);
        break;
    case ARMY_CANCEL_SPELLS_AFTER_DAMAGE:
        CancelIndividualSpell(eSpellBlind);
        CancelIndividualSpell(eSpellStoneGaze);
        CancelIndividualSpell(eSpellParalyze);
        break;
    }
}

// Recalculate health from the original stat so repeated poisoning
// and aging do not compound rounding errors.
DC_ADDRESS(0x0496dc, 0x6a)
MAC_ADDRESS(0x0504ac, 0xd4)
DC_LOC(3660, 7)
void army::adjust_hitpoints()
{
    if (spellInfluence[eSpellAge])
        sMonInfo.hitPoints = static_cast<int>(
            origHitPoints * poison_penalty * 0.5f + 0.95f);
    else
        sMonInfo.hitPoints = static_cast<int>(
            origHitPoints * poison_penalty + 0.95f);
    residualDamage = min(residualDamage, sMonInfo.hitPoints - 1);
}

// Clear the duration before undoing the spell. When Age wears off,
// adjust_hitpoints sees the cleared entry and restores the full value
// subject to any poison penalty. Disrupting Ray is permanent.
VA(0x00444510, 0x3DB)
DC_ADDRESS(0x049748, 0x262)
MAC_ADDRESS(0x050580, 0x3b4)  // anchor-global
OD_ADDRESS(0x482000, 0x355)
DC_LOC(3675, 119)
void army::CancelIndividualSpell(int spell)
{
    if (spellInfluence[spell] <= 0)
        return;
    if (spell == eSpellDisruptiveRay)
        return;
    numSpellInfluences--;
    spellInfluence[spell] = 0;
    switch (spell) {
    case eSpellBind: {
        unsigned i = binders.size();
        while (i-- != 0) {
            erase_item(binders[i]->bound_armies, this);
        }
        binders.clear();
        break;
    }
    case eSpellHypnotize:
        remove_aura();
        add_aura();
        break;
    case eSpellToughSkin:
        sMonInfo.defenseSkill -= toughskinBonus;
        break;
    case eSpellWeakness:
        sMonInfo.attackSkill += weaknessPenalty;
        break;
    case eSpellPrayer:
        sMonInfo.attackSkill -= prayerBonus;
        sMonInfo.defenseSkill -= prayerBonus;
        if (!Is(creatureSiegeWeapon))
            sMonInfo.speed -= prayerBonus;
        break;
    case eSpellTailWind:
        if (Is(creatureSiegeWeapon))
            break;
        sMonInfo.speed -= tailwindBonus;
        sMonFrameInfo.iWalkCycleTime = origWalkCycleTime;
        break;
    case eSpellMuckAndMire:
        sMonFrameInfo.iWalkCycleTime = origWalkCycleTime;
        break;
    case eSpellAge:
        adjust_hitpoints();
        break;
    case eSpellDisease:
        sMonInfo.attackSkill += diseaseAttackPenalty;
        sMonInfo.defenseSkill += diseaseDefensePenalty;
        break;
    }
    TSpellQueue::iterator si = std::find(SpellInfluenceQueue.begin(),
                                        SpellInfluenceQueue.end(), SpellID(spell));
    if (si != SpellInfluenceQueue.end())
        SpellInfluenceQueue.erase(si);
}

DC_ADDRESS(0x0499ac, 0x3a)
MAC_ADDRESS(0x050c24, 0x68)
DC_LOC(3802, 6)
void army::CancelAllSpells()
{
    for (int i = 0; i < kNumSpellsAndCreatureEffects; i++) {
        if (spellInfluence[i] > 0)
            CancelIndividualSpell(i);
    }
}

// Recasting can extend a spell or raise its stored mastery. Apply the
// stat changes and queue the spell only on the first cast.
VA(0x004448f0, 0xB99)
DC_ADDRESS(0x0499e8, 0x900)
MAC_ADDRESS(0x050c8c, 0x7a8)  // anchor-global
OD_ADDRESS(0x482490, 0x881)
DC_LOC(3816, 305)
void army::SetSpellInfluence(int spell, int power, TSkillMastery mastery,
                             const hero* casting_hero)
{
    long rounds;
    switch (spell) {
    case eSpellDisruptiveRay:
    case eSpellBerserk:
    case eSpellBind:
        // Retail bug: 255 stands for the whole battle, but in a very long
        // one Bind lets go while the Dendroids still stand there, and
        // Berserk ends without an attack.
        rounds = 255;  // These still count down once per round.
        break;
    case eSpellFrenzy:
        if (this == gpCombatManager->get_current_army())
            rounds = 1;
        else
            rounds = 2;
        break;
    default:
        rounds = power;
        break;
    }
    // Retail bug: A stronger recast raises the stored mastery but skips
    // the effect setup. Slayer still tests the first cast's slayerLevel.
    if (spellInfluence[spell] > 0) {
        if (rounds > spellInfluence[spell])
            spellInfluence[spell] = rounds;
        if (mastery > spell_level[spell])
            spell_level[spell] = mastery;
        return;
    }
    numSpellInfluences++;
    spellInfluence[spell] = rounds;
    spell_level[spell] = mastery;
    long amount = akSpellTraits[spell].m_mastery_bonus[mastery];
    switch (spell) {
    case eSpellShield:
        shieldDamageFactor = amount / 100.0;
        break;
    case eSpellAirShield:
        airShieldDamageFactor = amount / 100.0;
        break;
    case eSpellFireShield:
        fire_shield_strength = amount / 100.0;
        break;
    case eSpellProtectionFromAir:
        protectionFromAirFactor = amount / 100.0;
        break;
    case eSpellProtectionFromFire:
        protectionFromFireFactor = amount / 100.0;
        break;
    case eSpellProtectionFromWater:
        protectionFromWaterFactor = amount / 100.0;
        break;
    case eSpellProtectionFromEarth:
        protectionFromEarthFactor = amount / 100.0;
        break;
    case eSpellAntiMagic: {
        antiMagicSpellLevel = amount;
        for (int j = 0; j < kNumSpellsAndCreatureEffects; j++) {
            if (akSpellTraits[j].m_level < antiMagicSpellLevel
                && akSpellTraits[j].m_karma < 0
                && !(akSpellTraits[j].m_flags & SPELL_FLAG_CREATURE_EFFECT))
                CancelIndividualSpell(j);
        }
        break;
    }
    case eSpellBless:
        CancelIndividualSpell(eSpellCurse);
        blessFactor = amount;
        break;
    case eSpellCurse:
        CancelIndividualSpell(eSpellBless);
        curseFactor = amount;
        break;
    case eSpellBloodLust:
        bloodlustBonus = amount;
        if (casting_hero)
            bloodlustBonus += casting_hero->GetHeroSpellBonus(
                SpellID(spell), sMonInfo.level, amount);
        break;
    case eSpellPrecision:
        precisionBonus = amount;
        if (casting_hero)
            precisionBonus += casting_hero->GetHeroSpellBonus(
                SpellID(spell), sMonInfo.level, amount);
        break;
    case eSpellWeakness:
        weaknessPenalty = amount;
        if (casting_hero)
            weaknessPenalty += casting_hero->GetHeroSpellBonus(
                SpellID(spell), sMonInfo.level, amount);
        if (sMonInfo.attackSkill < weaknessPenalty)
            weaknessPenalty = sMonInfo.attackSkill;
        sMonInfo.attackSkill = sMonInfo.attackSkill - weaknessPenalty;
        break;
    case eSpellToughSkin:
        toughskinBonus = amount;
        if (casting_hero)
            toughskinBonus += casting_hero->GetHeroSpellBonus(
                SpellID(spell), sMonInfo.level, amount);
        sMonInfo.defenseSkill = sMonInfo.defenseSkill + toughskinBonus;
        break;
    case eSpellPrayer:
        prayerBonus = amount;
        if (casting_hero)
            prayerBonus += casting_hero->GetHeroSpellBonus(
                SpellID(spell), sMonInfo.level, amount);
        sMonInfo.attackSkill = sMonInfo.attackSkill + prayerBonus;
        sMonInfo.defenseSkill = sMonInfo.defenseSkill + prayerBonus;
        if (!Is(creatureSiegeWeapon))
            sMonInfo.speed = sMonInfo.speed + prayerBonus;
        break;
    case eSpellMirth:
        mirthBonus = amount;
        break;
    case eSpellSorrow:
        sorrowPenalty = amount;
        break;
    case eSpellFortune:
        fortuneBonus = amount;
        if (casting_hero)
            fortuneBonus += casting_hero->GetHeroSpellBonus(
                SpellID(spell), sMonInfo.level, amount);
        break;
    case eSpellMisfortune:
        misfortunePenalty = amount;
        break;
    case eSpellTailWind:
        if (Is(creatureSiegeWeapon))
            break;
        CancelIndividualSpell(eSpellMuckAndMire);
        tailwindBonus = amount;
        if (casting_hero)
            tailwindBonus += casting_hero->GetHeroSpellBonus(
                SpellID(spell), sMonInfo.level, amount);
        sMonInfo.speed = sMonInfo.speed + tailwindBonus;
        sMonFrameInfo.iWalkCycleTime =
            static_cast<long>(origWalkCycleTime * 0.65);
        break;
    case eSpellMuckAndMire:
        if (Is(creatureSiegeWeapon))
            break;
        CancelIndividualSpell(eSpellTailWind);
        slowPenalty = amount / 100.0;
        sMonFrameInfo.iWalkCycleTime =
            static_cast<long>(origWalkCycleTime * 1.5);
        break;
    case eSpellSlayer:
        slayerLevel = mastery;
        break;
    case eSpellFrenzy:
        frenzyAdjust = amount / 100.0;
        break;
    case eSpellCounterstroke:
        counterstrokeBonus = amount;
        retaliationCount = retaliationCount + counterstrokeBonus;
        break;
    case eSpellBerserk:
        CancelIndividualSpell(eSpellHypnotize);
        break;
    case eSpellHypnotize:
        CancelIndividualSpell(eSpellBerserk);
        remove_aura();
        add_aura();
        break;
    case eSpellBlind:
        blindFactor = amount / 100.0;
        break;
    case eSpellDisease:
        diseaseDefensePenalty = min(2, sMonInfo.defenseSkill);
        diseaseAttackPenalty = min(2, sMonInfo.attackSkill);
        sMonInfo.attackSkill = sMonInfo.attackSkill - diseaseAttackPenalty;
        sMonInfo.defenseSkill = sMonInfo.defenseSkill - diseaseDefensePenalty;
        break;
    case eSpellPoison:
        poison_penalty = max(poison_penalty - 0.1f, 0.5);
        adjust_hitpoints();
        break;
    case eSpellAge:
        adjust_hitpoints();
        residualDamage = min(residualDamage, sMonInfo.hitPoints - 1);
        break;
    case eSpellBacklash:
        backlash_chance = amount;
        break;
    case eSpellForgetfulness:
        forgetfulness_level = mastery;
        break;
    }
    SpellInfluenceQueue.push_back(SpellID(spell));
}

// Frenzy expires on the stack's own turn. Other effects count down here.
DC_ADDRESS(0x04a2e8, 0x5e)
MAC_ADDRESS(0x051434, 0x98)
DC_LOC(4129, 20)
void army::DecrementSpellRounds()
{
    for (int spell = 0; spell < kNumSpellsAndCreatureEffects; spell++) {
        if (spellInfluence[spell] > 0 && spell != eSpellFrenzy) {
            if (spellInfluence[spell] == 1)
                CancelIndividualSpell(spell);
            else
                spellInfluence[spell]--;
        }
    }

    if (iRoundsLeftBeforeVanish > 0)
        iRoundsLeftBeforeVanish--;
}

// Keep all stacks tied for nearest, regardless of side. A shooter uses
// hex distance. A melee stack needs a path to the target.
VA(0x00445490, 0x23B)
DC_ADDRESS(0x04a348, 0x138)
MAC_ADDRESS(0x0514cc, 0x1d0)  // anchor-global
OD_ADDRESS(0x483030, 0x189)
DC_LOC(4158, 42)
void army::get_berserk_targets(army_array& armies) const
{
    int side;
    long count;
    army* target;
    long value;
    long closest = 0;
    bool canShootTarget = can_shoot(NULL);
    if (!canShootTarget)
        gpSearchArray->SeedCombatPosition(this, -1, COMBAT_PATH_SEARCH_LIMIT,
                                          false);
    for (side = 0; side < combatManager::NUM_SIDES; side++) {
        target = gpCombatManager->Armies[side];
        count = gpCombatManager->numArmies[side];
        for (; count-- > 0; target++) {
            if (target->Is(creatureDead) || target == this
                || target->armyType == eCreatureArrowTower)
                continue;
            if (canShootTarget) {
                // Retail bug: Only the main hex of a wide stack counts. A
                // berserk shooter can pass over the nearest stack when its
                // other hex is the closer one.
                value = combatManager::get_distance(gridIndex, target->gridIndex);
            } else {
                if (!gpCombatManager->cell[target->gridIndex].bValidMove)
                    continue;
                value = gpSearchArray->get_hex(target->gridIndex)->cost;
            }
            if (armies.size() > 0 && value > closest)
                continue;
            if (value < closest)
                armies.clear();
            armies.push_back(target);
            closest = value;
        }
    }
}

VA(0x004456d0, 0x164)
DC_ADDRESS(0x04a480, 0x118)
MAC_ADDRESS(0x05169c, 0x118)
OD_ADDRESS(0x483220, 0x14f)
DC_LOC(4208, 35)
void army::GoBerserk()
{
    army_array list;
    get_berserk_targets(list);
    if (list.size() == 0) {
        gpCombatManager->giNextAction = COMBAT_ACTION_SKIP_TURN;
        return;
    }
    army* target = list[Random(0, list.size() - 1)];
    if (can_shoot(NULL)) {
        gpCombatManager->giNextAction = COMBAT_ACTION_ARMY_SHOOT_ATTACK;
        gpCombatManager->giNextActionGridIndex = target->gridIndex;
        DEBUG_TRACE(("Berserk %s shooting at %s", GetName(), target->GetName()));
        if (target->get_owning_side() == get_owning_side())
            gpCombatManager->PlayDoh[get_owning_side()] = 1;
        return;
    }
    gpCombatManager->berserk_attack(this, target);
}

VA(0x00445840, 0x66)
DC_ADDRESS(0x04a598, 0x78)
MAC_ADDRESS(0x0517b4, 0xac)
OD_ADDRESS(0x4833d0, 0xa0)
DC_LOC(4249, 18)
long army::get_attack_direction(long our_hex, const army* enemy,
                                long enemy_hex) const
{
    long hex;
    long direction;
    long secondHex = enemy_hex;
    if (enemy->Is(creatureDoubleWide))
        secondHex += enemy->OffsetToFront();
    for (direction = 0; direction < COMBAT_DIRECTION_WIDE_COUNT; direction++) {
        if (direction >= COMBAT_DIRECTION_COUNT && !Is(creatureDoubleWide))
            continue;
        hex = get_adjacent_hex(our_hex, direction);
        if (hex == enemy_hex || hex == secondHex)
            return direction;
    }
    return COMBAT_DIRECTION_NONE;
}

VA(0x004458b0, 0x9D)
DC_ADDRESS(0x04a610, 0x94)
MAC_ADDRESS(0x051860, 0x108)
OD_ADDRESS(0x4834a0, 0xc8)
DC_LOC(4273, 23)
long army::get_attack_direction(long our_hex, const army* enemy) const
{
    long hex;
    long direction;
    long best = COMBAT_DIRECTION_NONE;
    for (direction = 0; direction < COMBAT_DIRECTION_WIDE_COUNT; direction++) {
        if (direction >= COMBAT_DIRECTION_COUNT && !Is(creatureDoubleWide))
            continue;
        hex = get_adjacent_hex(our_hex, direction);
        if (!combatManager::ValidHex(hex))
            continue;
        if (enemy == gpCombatManager->cell[hex].get_army()) {
            if (!NeedToTurn(direction))
                return direction;
            if (best == COMBAT_DIRECTION_NONE)
                best = direction;
        }
    }
    return best;
}

VA(0x00445950, 0x107)
DC_ADDRESS(0x04a6a4, 0x108)
MAC_ADDRESS(0x051968, 0x16c)
OD_ADDRESS(0x4835a0, 0x15c)
DC_LOC(4303, 45)
bool army::simple_move(int hex, bool restore_facing)
{
    groupToAttack = NO_COMBAT_STACK;
    indexToAttack = NO_COMBAT_STACK;
    if (!gpCombatManager->ValidHex(hex))
        return false;
    if (!CanFit(hex, 0, NULL))
        return false;
    gpCombatManager->m_selectorArmy = NULL;
    gpCombatManager->TurnOffHighlighter(true);
    gpCombatManager->init_move(this);
    bool moved;
    if (Is(creatureFlyingArmy)) {
        targetCellIndex = hex;
        moved = ValidFlight(targetCellIndex, false);
        if (moved) {
            FlyTo(targetCellIndex, restore_facing);
            moved = true;
        }
    } else if (armyType == eCreatureDevil
               || armyType == eCreatureArchDevil) {
        targetCellIndex = hex;
        moved = ValidFlight(targetCellIndex, false);
        if (moved) {
            TeleportTo(targetCellIndex, restore_facing);
            moved = true;
        }
    } else {
        moved = WalkTo(hex, restore_facing);
    }
    gpCombatManager->m_selectorArmy = this;
    return moved;
}

VA(0x00445a60, 0x26D)
DC_ADDRESS(0x04a7ac, 0x10a)
MAC_ADDRESS(0x051ad4, 0x1b4)
OD_ADDRESS(0x483760, 0x17a)
DC_LOC(4356, 65)
bool army::attack_hex(int hex, bool restore_facing)
{
    groupToAttack = NO_COMBAT_STACK;
    indexToAttack = NO_COMBAT_STACK;
    if (!gpCombatManager->ValidHex(hex))
        return false;
    hexcell* cell = &gpCombatManager->cell[hex];
    army* target = cell->get_army();
    if (!target || target == this)
        return false;
    gpCombatManager->m_selectorArmy = NULL;
    gpCombatManager->TurnOffHighlighter(true);
    groupToAttack = cell->armyGroup;
    indexToAttack = cell->armyIndex;
    targetCellIndex = hex;
    if (can_shoot(NULL)) {
        range_attack();
    } else {
        int direction = get_attack_direction(target);
        if (direction >= 0) {
            if (NeedToTurn(direction)) {
                SetupAnimation();
                Turn(true);
            } else {
                restore_facing = false;
            }
            do_attack(direction);
            if (!Is(creatureDead) && restore_facing) {
                SetupAnimation();
                Turn(true);
            }
        }
    }
    gpCombatManager->m_selectorArmy = this;
    gpCombatManager->checkRebirth();
    return true;
}

VA(0x00445d10, 0x14)
DC_ADDRESS(0x04a8b8, 0x10)
MAC_ADDRESS(0x051c88, 0x20)
OD_ADDRESS(0x483940, 0x25)
DC_LOC(4427, 2)
bool army::move_to(int hex, bool restore_facing)
{
    return simple_move(hex, restore_facing);
}

// Choose the nearest surviving target by wall segment number.
// A tie gives the later segment a one-in-two chance.
DC_ADDRESS(0x04a8c8, 0xb2)
MAC_ADDRESS(0x051ca8, 0xac)
DC_LOC(4436, 29)
static TWallTargetId choose_wall_target(TWallTargetId wall,
                                        const TWallTargetId* targets,
                                        long count)
{
    TWallTargetId best = wall;
    long i;
    long bestDistance = 50;
    for (i = 0; i < count; i++) {
        if (targets[i] == wall)
            continue;
        if (!gpCombatManager->valid_wall_target(targets[i]))
            continue;
        // Retail bug: The main building comes last in the list, right after
        // the lower tower. A stray shot at it goes to the lower part of the
        // wall, although it stands higher than the gate.
        long distance = abs(targets[i] - wall);
        if (distance > bestDistance)
            continue;
        if (distance == bestDistance && SRandom(1, 100) > 50)
            continue;
        bestDistance = distance;
        best = targets[i];
    }
    return best;
}

// If a shot destroys the target, aim the next one at a surviving segment.
VA(0x00445d30, 0x189)
DC_ADDRESS(0x04a97c, 0xc0)
MAC_ADDRESS(0x051d54, 0x13c)
OD_ADDRESS(0x483970, 0x131)
DC_LOC(4471, 50)
void army::AttackWall(int iTargetGridIndex)
{
    DATA(0x0063b820) static const TWallTargetId all_targets[kNumWallTargets] = {
        eTargetUpperTower, eTargetUpperWall, eTargetMidUpperWall, eTargetGate,
        eTargetMidLowerWall, eTargetLowerWall, eTargetLowerTower, eTargetMainBuilding
    };
    gpCombatManager->m_selectorArmy = NULL;
    gpCombatManager->TurnOffHighlighter(true);
    TWallTargetId wall;
    wall = combatManager::GetTargetWallIndex(iTargetGridIndex);
    // Retail bug: A shot at a wall never lowers numShots, and the player's
    // pointer does not ask whether any are left. Cyclopes that have run out
    // can still batter the walls. Under computer control they stop.
    long level;
    hero* controller = get_controller();
    switch (armyType) {
    case eCreatureCatapult:
        level = controller->get_secondary_skill(eSecSkillSiegeBallistics);
        break;

    case eCreatureCyclops:
        level = eMasteryBasic;
        break;

    case eCreatureCyclopsLord:
        level = eMasteryAdvanced;
        break;
    }
    const type_ballistics_traits& ballistics = const_ballistics_traits[level];
    long shots = ballistics.shots;
    for (long i = 0; i < shots; i++) {
        attack_wall(wall, ballistics);
        if (i + 1 < shots && !gpCombatManager->valid_wall_target(wall)) {
            wall = choose_wall_target(wall, all_targets, kNumWallTargets);
            if (!gpCombatManager->valid_wall_target(wall))
                break;
        }
    }
    gpCombatManager->m_selectorArmy = this;
}

// Roll damage and accuracy separately. A miss can still damage a wall.
VA(0x00445ec0, 0x10C)
DC_ADDRESS(0x04aa3c, 0x90)
MAC_ADDRESS(0x051e90, 0x114)
OD_ADDRESS(0x483bf0, 0xf2)
DC_LOC(4526, 45)
void army::attack_wall(TWallTargetId wall,
                       const type_ballistics_traits& ballistics)
{
    DATA(0x0063b840) static const TWallTargetId walls[] = {
        eTargetUpperWall, eTargetMidUpperWall, eTargetLowerWall, eTargetMidLowerWall
    };
    int roll = SRandom(1, 100);
    long levels;
    // The last damage column gets whatever is left of the roll.
    for (levels = 0; levels < MAX_BALLISTICS_DAMAGE; levels++) {
        roll -= ballistics.chance_to_inflict_damage[levels];
        if (roll <= 0)
            break;
    }
    long chance;
    switch (wall) {
    case eTargetUpperTower:
    case eTargetLowerTower:
        chance = ballistics.chance_to_hit_tower;
        break;

    case eTargetMainBuilding:
        chance = ballistics.chance_to_hit_main_building;
        break;

    case eTargetGate:
        chance = ballistics.chance_to_hit_drawbridge;
        break;

    default:
        chance = ballistics.chance_to_hit_wall;
        break;
    }
    if (SRandom(1, 100) > chance) {
        wall = choose_wall_target(wall, walls, sizeof(walls) / sizeof(walls[0]));
    }
    attack_wall(wall, levels);
}

// Use the straight shot to estimate elevation, then launch from the
// chosen pose. Apply damage at impact, or immediately in quick combat.
VA(0x00445fd0, 0x526)
DC_ADDRESS(0x04aacc, 0x5a4)
MAC_ADDRESS(0x051fa4, 0x64c)  // anchor-callee
DC_LOC(4577, 159)
void army::attack_wall(TWallTargetId wall, long levelsDestroyed)
{
    if (gpCombatManager->IsQuickCombat()) {
        gpCombatManager->DamageWall(wall, levelsDestroyed);
        return;
    }

    const int destX = combatManager::wallTargets[wall].hit_x;
    const int destY = combatManager::wallTargets[wall].hit_y;

    long startX;
    if (facing == FACING_RIGHT)
        startX = gpCombatManager->cell[gridIndex].refX
                 + sMonFrameInfo.iMissileOffset[MISSILE_POSE_LEVEL][0];
    else
        startX = gpCombatManager->cell[gridIndex].refX
                 - sMonFrameInfo.iMissileOffset[MISSILE_POSE_LEVEL][0];
    int startY = gpCombatManager->cell[gridIndex].refY
                 + sMonFrameInfo.iMissileOffset[MISSILE_POSE_LEVEL][1];

    // Retail bug: The stack never turns. A Cyclops that has walked past the
    // wall throws the rock over its shoulder.
    //
    // Dead in retail (never read; SoD 3.1 /Od 0x483df5, unconfirmed in
    // Complete): the leftward-shot flag of cmbtmgr's missile flights.
    bool flipped = false;
    long dx = destX - startX;
    if (dx < 0) {
        flipped = true;
        dx = -dx;
    }
    long dy = destY - startY;
    float angle;
    if (dx == 0) {
        angle = (dy > 0) ? -90 : 90;
    } else {
        // Retail bug: Screen y grows downward and dy is not negated. The
        // shooter aims up at a low wall and down at a high one.
        const float RADIANS_TO_DEGREES = DATA_COMPGEN(
            0x0063b8f0, missileRadiansToDegrees, 57.2957763671875f);
        angle = static_cast<float>(
            atan(static_cast<double>(dy) / dx) * RADIANS_TO_DEGREES);
    }
    long pose;
    if (angle > 25.0f) {
        currFrameType = cs_range_ur;
        pose = MISSILE_POSE_UP;
    } else if (angle > -25.0f) {
        currFrameType = cs_range_r;
        pose = MISSILE_POSE_LEVEL;
    } else {
        currFrameType = cs_range_dr;
        pose = MISSILE_POSE_DOWN;
    }
    if (facing == FACING_RIGHT)
        startX = gpCombatManager->cell[gridIndex].refX
                 + sMonFrameInfo.iMissileOffset[pose][0];
    else
        startX = gpCombatManager->cell[gridIndex].refX
                 - sMonFrameInfo.iMissileOffset[pose][0];
    startY = gpCombatManager->cell[gridIndex].refY
             + sMonFrameInfo.iMissileOffset[pose][1];

    sample* sample2b = ResourceManager::GetSample(
        levelsDestroyed == 0 ? DATA_COMPGEN(0x00660a84, wallMissSampleName,
                                            "WallMiss.82m")
                             : DATA_COMPGEN(0x00660a78, wallHitSampleName,
                                            "WallHit.82m"));
    gpCombatManager->ResetLimitCreature();
    gpCombatManager->MarkCreatureEffect(group, index);
    gpCombatManager->ComputeMaxExtent();
    HSAMPLE shoot_sample =
        gpSoundManager->MemorySample(armySample[SHOOT_SAMPLE]);

    const int numFrames = sMonFrameInfo.iAttackFrames > 0
                           ? sMonFrameInfo.iAttackFrames
                           : stdIcon->GetNumFrames(currFrameType);
    long delay = sMonFrameInfo.iAttackStartCycleTime / numFrames;
    for (currFrameIndex = 0; currFrameIndex < numFrames; currFrameIndex++) {
        gpCombatManager->DrawFrame(true, true, false, delay, true, true);
    }

    // Retail bug: The frames after the release are never shown. The shooter
    // snaps back to standing as the rock leaves its hands.
    currFrameType = cs_wait;
    currFrameIndex = 0;
    gpCombatManager->ShootBallisticMissile(startX, startY, destX, destY,
                                           missileIcon);
    HSAMPLE hit_sample = gpSoundManager->MemorySample(sample2b);

    CSprite* explosion = ResourceManager::GetSprite(
        levelsDestroyed == 0
            ? DATA_COMPGEN(0x00660a6c, rockSpriteName, "CSGRCK.DEF")
            : DATA_COMPGEN(0x00660a60, explosionSpriteName, "SGEXPL.DEF"));
    gpCombatManager->Extent = SLimitData(
        destX - explosion->GetWidth() / 2,
        destY - explosion->GetHeight() / 2,
        destX - explosion->GetWidth() / 2 + explosion->GetWidth() - 1,
        destY - explosion->GetHeight() / 2 + explosion->GetHeight() - 1);
    gpCombatManager->Extent.Clip(combatManager::CombatAreaLimits);

    for (long frame = 0; frame < explosion->GetNumFrames(); frame++) {
        if (frame == combatManager::WALL_EXPLOSION_HIT_FRAME
            && levelsDestroyed != 0)
            gpCombatManager->DamageWall(wall, levelsDestroyed);
        gpCombatManager->DrawFrame(false, false, true,
            combatManager::DEFAULT_FRAME_DELAY, false, true);
        explosion->Draw(0, frame, 0, 0,
                        gpCombatManager->Extent.Width(),
                        gpCombatManager->Extent.Height(),
                        gpWindowManager->screenBitmap,
                        destX - explosion->GetWidth() / 2,
                        destY - explosion->GetHeight() / 2, false, true);
        // Evidence: DC army.cpp:4719/4720 scrolls and presents through
        // UpdateCombatArea; the game calls the window manager directly.
        gpWindowManager->UpdateScreen(gpCombatManager->Extent);
    }
    ResourceManager::Dispose(explosion);
    gpCombatManager->DrawFrame();
    gpSoundManager->WaitSample(shoot_sample);
    gpSoundManager->WaitSample(hit_sample);
    if (sample2b)
        ResourceManager::Dispose(sample2b);
    CancelSpellType(ARMY_CANCEL_SPELLS_AFTER_ATTACK);
}

VA(0x00446500, 0x126)
DC_ADDRESS(0x04b070, 0xda)
MAC_ADDRESS(0x0525f0, 0x164)
OD_ADDRESS(0x484410, 0x121)
DC_LOC(4739, 32)
void army::Cure(int level, int iSpellPower, const hero* casting_hero)
{
    poison_penalty = 1.0f;
    adjust_hitpoints();
    CancelIndividualSpell(eSpellCurse);
    CancelIndividualSpell(eSpellWeakness);
    CancelIndividualSpell(eSpellSorrow);
    CancelIndividualSpell(eSpellMisfortune);
    CancelIndividualSpell(eSpellMuckAndMire);
    CancelIndividualSpell(eSpellBerserk);
    CancelIndividualSpell(eSpellHypnotize);
    CancelIndividualSpell(eSpellForgetfulness);
    CancelIndividualSpell(eSpellBlind);
    CancelIndividualSpell(eSpellStoneGaze);
    CancelIndividualSpell(eSpellPoison);
    CancelIndividualSpell(eSpellDisease);
    CancelIndividualSpell(eSpellParalyze);
    CancelIndividualSpell(eSpellAge);
    const TSpellTraits& traits = akSpellTraits[eSpellCure];
    int healed = traits.m_power_factor * iSpellPower + traits.m_mastery_bonus[level];
    if (casting_hero)
        healed += casting_hero->GetHeroSpellBonus(eSpellCure, sMonInfo.level,
                                                  healed);
    residualDamage -= healed;
    if (residualDamage < 0)
        residualDamage = 0;
}

VA(0x00446630, 0x2E)
DC_ADDRESS(0x04b14c, 0x24)
MAC_ADDRESS(0x052754, 0x2c)
OD_ADDRESS(0x484580, 0x3c)
DC_LOC(4773, 2)
int army::MidY() const
{
    return gpCombatManager->cell[gridIndex].refY - image_height / 2;
}

DC_ADDRESS(0x04b170, 0x20)
MAC_ADDRESS(0x052780, 0x24)
DC_LOC(4779, 2)
int army::TopY() const
{
    return gpCombatManager->cell[gridIndex].refY - image_height;
}

DC_ADDRESS(0x04b190, 0x16)
MAC_ADDRESS(0x0527a4, 0x1c)
DC_LOC(4784, 2)
int army::BottomY() const
{
    return gpCombatManager->cell[gridIndex].refY;
}

VA(0x00446660, 0x35)
DC_ADDRESS(0x04b1a8, 0x64)
MAC_ADDRESS(0x0527c0, 0x48)
OD_ADDRESS(0x484650, 0x5b)
DC_LOC(4790, 7)
int army::MidX() const
{
    int x = gpCombatManager->cell[gridIndex].refX;
    if (Is(creatureDoubleWide))
        x += facing ? COMBAT_HEX_WIDTH / 2 : -COMBAT_HEX_WIDTH / 2;
    return x;
}

DC_ADDRESS(0x04b20c, 0x6c)
DC_LOC(4800, 9)
int army::RightX() const
{
    int offset;
    if (facing == FACING_LEFT)
        offset = OFFSET_X - stdIcon->GetCroppedX(cs_wait, 0);
    else
        offset = stdIcon->GetCroppedX(cs_wait, 0)
                 + stdIcon->GetCroppedWidth(cs_wait, 0) - OFFSET_X;
    return gpCombatManager->cell[gridIndex].refX + offset;
}

DC_ADDRESS(0x04b278, 0x6c)
DC_LOC(4812, 9)
int army::LeftX() const
{
    int offset;
    if (facing == FACING_LEFT)
        offset = OFFSET_X - stdIcon->GetCroppedX(cs_wait, 0)
                 - stdIcon->GetCroppedWidth(cs_wait, 0);
    else
        offset = stdIcon->GetCroppedX(cs_wait, 0) - OFFSET_X;
    return gpCombatManager->cell[gridIndex].refX + offset;
}

DC_ADDRESS(0x04b2e4, 0x6e)
MAC_ADDRESS(0x052808, 0x6c)
DC_LOC(4825, 8)
int army::FrontX() const
{
    int offset = stdIcon->GetCroppedX(cs_wait, 0)
                 + stdIcon->GetCroppedWidth(cs_wait, 0) - OFFSET_X;
    if (facing == FACING_LEFT)
        return gpCombatManager->cell[gridIndex].refX - offset;
    else
        return gpCombatManager->cell[gridIndex].refX + offset;
}

// A double-wide stack's gridIndex is one hex. Its second hex is the
// next column in the direction it faces, so Turn moves gridIndex to
// the other hex. partOfDouble numbers the halves left to right.
//
//         facing right                facing left
//   +-----------+--------+      +--------+-----------+
//   | gridIndex |   +1   |      |   -1   | gridIndex |
//   +-----------+--------+      +--------+-----------+
//      part 0     part 1          part 0     part 1
VA(0x004466a0, 0x1E)
DC_ADDRESS(0x04b354, 0x44)
MAC_ADDRESS(0x052874, 0x38)
OD_ADDRESS(0x4849d0, 0x40)
DC_LOC(4839, 3)
int army::get_second_grid_index() const
{
    if (!Is(creatureDoubleWide))
        return gridIndex;
    return gridIndex + OffsetToFront();
}

VA(0x004466c0, 0x5A)
DC_ADDRESS(0x04b398, 0x4e)
MAC_ADDRESS(0x0528ac, 0x8c)
OD_ADDRESS(0x484a20, 0x67)
DC_LOC(4850, 6)
bool army::is_adjacent(int arg) const
{
    if (gpCombatManager->is_adjacent(gridIndex, arg))
        return true;
    if (Is(creatureDoubleWide))
        return gpCombatManager->is_adjacent(get_second_grid_index(), arg);
    return false;
}

DC_ADDRESS(0x04b3e8, 0x3e)
DC_LOC(4864, 6)
bool army::is_adjacent(const army& other_army) const
{
    if (is_adjacent(other_army.gridIndex))
        return true;
    if (other_army.Is(creatureDoubleWide))
        return is_adjacent(other_army.get_second_grid_index());
    return false;
}

DC_ADDRESS(0x04b428, 0x2a)
DC_LOC(4881, 2)
int army::OtherArmyAdjacent(int OAgroup, int OAindex)
{
    return is_adjacent(gpCombatManager->Armies[OAgroup][OAindex]);
}

VA(0x00446720, 0x107)
DC_ADDRESS(0x04b454, 0x104)
MAC_ADDRESS(0x052938, 0x174)  // anchor-global
OD_ADDRESS(0x484b70, 0x166)
DC_LOC(4891, 51)
void army::Turn(bool play_animation)
{
    if (facing == FACING_LEFT) {
        if (play_animation)
            PlayAnimation(cs_turn_lf, PLAY_TO_END, 0);
        facing = FACING_RIGHT;
        if (Is(creatureDoubleWide)) {
            gridIndex--;
            gpCombatManager->cell[gridIndex].partOfDouble = 0;
            gpCombatManager->cell[gridIndex + 1].partOfDouble = 1;
        }
        if (play_animation)
            PlayAnimation(cs_turn_fr, PLAY_TO_END, 0);
    } else {
        if (play_animation)
            PlayAnimation(cs_turn_rf, PLAY_TO_END, 0);
        facing = FACING_LEFT;
        if (Is(creatureDoubleWide)) {
            gridIndex++;
            gpCombatManager->cell[gridIndex].partOfDouble = 1;
            gpCombatManager->cell[gridIndex - 1].partOfDouble = 0;
        }
        if (play_animation)
            PlayAnimation(cs_turn_fl, PLAY_TO_END, 0);
    }
    if (play_animation)
        PlayAnimation(cs_wait, 1, 0);
}

// Save a clean background without the moving stack.
VA(0x00446830, 0x103)
DC_ADDRESS(0x04b558, 0xca)
MAC_ADDRESS(0x052aac, 0x15c)
OD_ADDRESS(0x484d30, 0x129)
DC_LOC(4956, 32)
void army::SetupAnimation()
{
    if (gpCombatManager->IsQuickCombat())
        return;
    hexcell* cell = &gpCombatManager->cell[gridIndex];
    gpCombatManager->Extent = heroWindowManager::NullLimits;
    gpCombatManager->SaveBiggestExtent = true;
    gpCombatManager->ComputeExtentOnly = 1;
    DrawToBuffer(cell->refX, cell->refY, 0);
    gpCombatManager->ComputeExtentOnly = 0;
    gpCombatManager->SaveBiggestExtent = false;
    LetsPretendImNotHere = true;
    gpCombatManager->DrawFrame(false);
    LetsPretendImNotHere = false;
    gpWindowManager->screenBitmap->Draw(
        0, 0, SCREEN_WIDTH, SCREEN_HEIGHT,
        gpCombatManager->SaveScreenPostGrid, 0, 0, false);
    gpCombatManager->bBackgroundDrawn = 0;
}

// Restore the previous frame, then redraw the union of the old and new bounds.
VA(0x00446940, 0x2FE)
DC_ADDRESS(0x04b624, 0x2a0)
MAC_ADDRESS(0x052c08, 0x420)
OD_ADDRESS(0x484eb0, 0x310)
DC_LOC(4995, 90)
void army::PlayAnimation(int sequence, int nframes, int start_frame)
{
    if (gpCombatManager->IsQuickCombat())
        return;
    if (nframes < 0)
        nframes = stdIcon->GetNumFrames(sequence) - start_frame;
    currFrameType = sequence;
    int period;
    if (sequence == cs_walk)
        period = static_cast<int>(
            static_cast<float>(sMonFrameInfo.iWalkCycleTime)
            * combatManager::CombatSpeedMod[gConfig.iCombatSpeed]
            / static_cast<float>(stdIcon->GetNumFrames(sequence)));
    else
        period = static_cast<int>(
            100.0f * combatManager::CombatSpeedMod[gConfig.iCombatSpeed]);

    SLimitData bounds = gpCombatManager->Extent;
    for (currFrameIndex = start_frame;
         currFrameIndex < start_frame + nframes; currFrameIndex++) {
        SLimitData TtlExtent = bounds;
        gpCombatManager->SaveScreenPostGrid->Draw(
            TtlExtent.iMinX, TtlExtent.iMinY,
            TtlExtent.Width(),
            TtlExtent.Height(),
            gpWindowManager->screenBitmap,
            TtlExtent.iMinX, TtlExtent.iMinY, false);

        gpCombatManager->Extent = heroWindowManager::NullLimits;
        gpCombatManager->SaveBiggestExtent = true;
        gpCombatManager->ComputeExtentOnly = 1;
        DrawToBuffer(gpCombatManager->cell[gridIndex].refX,
                     gpCombatManager->cell[gridIndex].refY, 0);
        gpCombatManager->ComputeExtentOnly = 0;
        gpCombatManager->SaveBiggestExtent = false;

        gpCombatManager->Extent.iMinX -= 17;
        gpCombatManager->Extent.iMaxX += 17;
        bounds = gpCombatManager->Extent;
        TtlExtent.Include(bounds);
        gpCombatManager->Extent = TtlExtent;

        gpCombatManager->LimitToExtent = 1;
        gpCombatManager->DrawFrame(false, false, false, 0, false);
        gpCombatManager->LimitToExtent = 0;
        // Retail bug: The timer is not restarted for a new animation. After
        // a long wait, as for a sound to end, it is overdue and the second
        // frame replaces the first at once.
        GameTime::DelayTil(glTimers[GLOBAL_ANIMATION_TIMER_SLOT]);
        glTimers[GLOBAL_ANIMATION_TIMER_SLOT]
            = GameTime::NextFrameTime(
                glTimers[GLOBAL_ANIMATION_TIMER_SLOT], period);
        gpWindowManager->UpdateScreen(TtlExtent);
    }

    if (nframes > 0)
        currFrameIndex--;
}

// For a wide stack, try the other half of the unit on the opposite
// side if the usual hex is occupied or blocked. The shifted test
// accepts the active army, even when called on a different stack.
VA(0x00446c40, 0x1E1)
DC_ADDRESS(0x04b8c4, 0x1c4)
MAC_ADDRESS(0x053028, 0x374)  // DC and Mac 0x5310c/0x5322c load the owning side directly.
DC_LOC(5096, 71)
int army::CanFit(int destIndex, int bAllowShifting, int* iNewDestIndex) const
{
    if (iNewDestIndex)
        *iNewDestIndex = destIndex;

    if (!combatManager::ValidHex(destIndex)
            || combatManager::InInvisibleColumn(destIndex))
        return 0;
    const hexcell* cell = &gpCombatManager->cell[destIndex];
    if (gpCombatManager->HexIsBlocked(destIndex)
            || (cell->HasArmy()
                && (cell->armyGroup != group || cell->armyIndex != index)))
        return 0;

    if (!Is(creatureDoubleWide))
        return 1;

    int otherIndex = GetAdjacentCellIndex(destIndex, facing ? COMBAT_DIRECTION_EAST : COMBAT_DIRECTION_WEST);
    if (!combatManager::ValidHex(otherIndex)
            || combatManager::InInvisibleColumn(otherIndex))
        return 0;
    cell = &gpCombatManager->cell[otherIndex];
    if (!gpCombatManager->HexIsBlocked(otherIndex)
            && (!cell->HasArmy()
                || (cell->armyGroup == group && cell->armyIndex == index)))
        return 1;

    if (!bAllowShifting)
        return 0;
    otherIndex = GetAdjacentCellIndex(destIndex, facing ? COMBAT_DIRECTION_WEST : COMBAT_DIRECTION_EAST);
    if (!combatManager::ValidHex(otherIndex)
            || combatManager::InInvisibleColumn(otherIndex))
        return 0;
    cell = &gpCombatManager->cell[otherIndex];
    if (!gpCombatManager->HexIsBlocked(otherIndex)
            && (!cell->HasArmy()
                || (cell->armyGroup == gpCombatManager->currArmyGroup
                    && cell->armyIndex == gpCombatManager->currArmyIndex))) {
        if (iNewDestIndex)
            *iNewDestIndex = otherIndex;
        return 1;
    }
    return 0;
}

VA(0x00446e30, 0x2E1)
DC_ADDRESS(0x04ba88, 0x1fc)
MAC_ADDRESS(0x05339c, 0x300)
OD_ADDRESS(0x485600, 0x2e6)
DC_LOC(5177, 56)
void army::new_turn()
{
    if (reset_this_round)
        return;
    reset_this_round = true;
    if (Is(creatureDefending)) {
        sMonInfo.defenseSkill -= DefendBonus;
        sMonInfo.attributes &= ~creatureDefending;
    }
    if (gpCombatManager->InPlacementPhase != 0)
        return;
    if (residualDamage > 0) {
        const bool regenerates = armyType == eCreatureWight
            || armyType == eCreatureWraith || armyType == eCreatureTroll;
        if (regenerates
            || ((akCreatureTypeTraits[armyType].attributes & creatureAlive)
                && gpCombatManager->Heroes[group] != NULL
                && gpCombatManager->Heroes[group]->IsWieldingArtifact(eArtifactElixirOfLife))) {
            // Retail bug: A Troll with the Elixir of Life has more than 50
            // hit points, so its top creature may not heal completely.
            const int regenLimit = 50;
            residualDamage -= residualDamage > regenLimit ? regenLimit : residualDamage;
            if (!gpCombatManager->IsQuickCombat()) {
                SAMPLE2 sample = LoadPlaySample(
                    DATA_COMPGEN(0x00660a94, regenerSampleName,
                                 "Regener.wav"));
                std::string result;
                if (numTroops == 1)
                    result = format_string(
                        (*GameText)[GENERAL_TEXT_REGENERATION_ONE_FORMAT],
                        GetName());
                else
                    result = format_string(
                        (*GameText)[GENERAL_TEXT_REGENERATION_MANY_FORMAT],
                        GetName());
                gpCombatManager->mainWindow->combat_message(
                    result.c_str(), true, false);
                gpCombatManager->SpellEffect(
                    eSpellEffectRegenerate, this, combatManager::DEFAULT_FRAME_DELAY,
                    false);
                WaitEndSample(sample);
            }
        }
    }
    if (spellInfluence[eSpellFrenzy] != 0) {
        if (spellInfluence[eSpellFrenzy] > 1)
            spellInfluence[eSpellFrenzy]--;
        else
            CancelIndividualSpell(eSpellFrenzy);
    }
}

// Poison and summoned stack lifetimes start counting down after placement.
VA(0x00447120, 0x20A)
DC_ADDRESS(0x04bc84, 0xfa)
MAC_ADDRESS(0x05369c, 0x15c)
OD_ADDRESS(0x4859a0, 0x172)
DC_LOC(5238, 57)
void army::ResetRound()
{
    if (numTroops <= 0)
        return;

    sMonInfo.attributes &= ~(creatureMorale | creatureWaiting | creatureDone);
    reset_this_round = false;
    set_retaliation_count();

    if (!gpCombatManager->InPlacementPhase) {
        DecrementSpellRounds();

        if (spellInfluence[eSpellPoison] > 0) {
            int oldHitPoints = sMonInfo.hitPoints;
            poison_penalty = max(poison_penalty - 0.1f, 0.5);
            adjust_hitpoints();
            int lost = oldHitPoints - sMonInfo.hitPoints;
            if (lost > 0) {
                bShowPowEffect = true;
                bSomeUnitsDamaged = true;
                SAMPLE2 poison_sample;
                if (!gpCombatManager->IsQuickCombat()) {
                    poison_sample = LoadPlaySample(
                        DATA_COMPGEN(0x00660aa0, poisonWaveName, "Poison.wav"));
                    gpCombatManager->ShowSpellMessage(combatManager::eCasterCreature, eSpellPoison, this);
                }
                // Retail bug: PowEffect clears the list of stacks to remove.
                // A clone whose time ran out earlier in this pass is dead
                // but stays on the field.
                gpCombatManager->PowEffect(eSpellEffectPoison, 1);
                if (!gpCombatManager->IsQuickCombat())
                    WaitEndSample(poison_sample);
            }
        }

        if (iRoundsLeftBeforeVanish == 0)
            ProcessDeath(1);
    }
}

VA(0x00447330, 0x9C)
DC_ADDRESS(0x04bd80, 0xe4)
MAC_ADDRESS(0x0537f8, 0x100)
DC_LOC(5300, 18)
long army::get_resurrection_size(const army* target) const
{
    long power = numTroops * PIT_LORD_RESURRECTION_HP;
    if (armyType == eCreatureArchangel) {
        power = numTroops * ARCHANGEL_RESURRECTION_HP;
        power /= target->sMonInfo.hitPoints;
        power = min(power, target->origNumTroops - target->numTroops);
        return power;
    }
    long max_hits = target->origNumTroops * target->sMonInfo.hitPoints;
    power = min(max_hits, power);
    power /= akCreatureTypeTraits[eCreatureSingleHornedDemon].hitPoints;
    power = min(power, target->origNumTroops);
    return power;
}

VA(0x004473d0, 0x13D)
DC_ADDRESS(0x04be64, 0x88)
MAC_ADDRESS(0x0538f8, 0x144)
DC_LOC(5324, 21)
bool army::can_cast_resurrect(long hex) const
{
    if (!can_cast_resurrect())
        return false;
    long side = get_controlling_side();
    // Dead in retail (redundant; SoD 3.1 /Od 0x485c8f, unconfirmed in
    // Complete): can_cast_resurrect() has already required a cast left.
    if (!sMonInfo.m_numSpells)
        return false;
    if (!gpCombatManager->can_cast_spells(side, false))
        return false;
    army* target;
    if (armyType == eCreaturePitFoe)
        target = gpCombatManager->find_demonic_resurrection_target(side, hex);
    else
        target = gpCombatManager->find_resurrection_target(side, hex, combatManager::eCasterCreature);
    if (!target)
        return false;
    return get_resurrection_size(target) > 0;
}

// Each spell ID is followed by its weight. The eight weights total 100.
DATA(0x0063b850)
static const int g_faerieDragonSpells[] = {
    eSpellIceRay,                22,
    eSpellLightningBolt,         22,
    eSpellSpontaneousCombustion, 21,
    eSpellMagicBolt,             10,
    eSpellFrostRing,             10,
    eSpellChainLightning,         5,
    eSpellMeteorShower,           5,
    eSpellFireblast,              5,
    eSpellNone
};

VA(0x00447510, 0x1A8)
MAC_ADDRESS(0x053a3c, 0x18c)
OD_ADDRESS(0x485d50, 0x17f)
void army::set_dragon_spell()
{
    long total = 0;
    const int* p = g_faerieDragonSpells;
    if (sMonInfo.m_numSpells == 0)
        return;
    while (*p >= 0) {
        total += *++p;
        ++p;
    }
    total = rand() % total;
    p = g_faerieDragonSpells;
    while (*p >= 0) {
        total -= p[1];
        if (total < 0) {
            m_faerieDragonSpell = *p;
            break;
        }
        p += 2;
    }

    if (!gpCombatManager->IsQuickCombat()
        && gpCombatManager->IsHuman[get_controlling_side()]) {
        const char* fmt;
        if (numTroops == 1)
            fmt = DATA_COMPGEN(0x00660ad0, faerieReadiesFormat,
                               "The %s readies %s (press F to cast)");
        else
            fmt = DATA_COMPGEN(0x00660aac, faerieReadyFormat,
                               "The %s ready %s (press F to cast)");
        gpCombatManager->mainWindow->combat_message(
            format_string(fmt, GetName(),
                          akSpellTraits[m_faerieDragonSpell].m_name)
                .c_str(),
            true, false);
    }
}

VA(0x004476c0, 0x3BA)
DC_ADDRESS(0x04beec, 0x116)
MAC_ADDRESS(0x053bc8, 0x338)
OD_ADDRESS(0x485f30, 0x331)
DC_LOC(5359, 31)
bool army::can_cast_spell(long hex) const
{
    if (sMonInfo.m_numSpells == 0)
        return false;
    if (!gpCombatManager->can_cast_spells(get_controlling_side(), false))
        return false;
    if (!combatManager::ValidHex(hex))
        return false;
    army* target = gpCombatManager->cell[hex].get_army();
    switch (armyType) {
    case eCreatureArchangel:
    case eCreaturePitFoe:
        return can_cast_resurrect(hex);
    case eCreatureCaliph:
        return target && get_valid_caliph_spells(target) > 0;
    case eCreatureFaerieDragon:
        return target != NULL
            && gpCombatManager->ValidSpellTargetArmy(
                SpellID(m_faerieDragonSpell), get_controlling_side(), target, true, combatManager::eCasterCreature);
    case eCreatureStormElemental:
        return target != NULL
            && gpCombatManager->ValidSpellTargetArmy(
                eSpellProtectionFromAir, get_controlling_side(), target, true, combatManager::eCasterCreature);
    case eCreatureIceElemental:
        return target != NULL
            && gpCombatManager->ValidSpellTargetArmy(
                eSpellProtectionFromWater, get_controlling_side(), target, true, combatManager::eCasterCreature);
    case eCreatureEnergyElemental:
        return target != NULL
            && gpCombatManager->ValidSpellTargetArmy(
                eSpellProtectionFromFire, get_controlling_side(), target, true, combatManager::eCasterCreature);
    case eCreatureMagmaElemental:
        return target != NULL
            && gpCombatManager->ValidSpellTargetArmy(
                eSpellProtectionFromEarth, get_controlling_side(), target, true, combatManager::eCasterCreature);
    case eCreatureOgreMage:
        return target != NULL
            && gpCombatManager->ValidSpellTargetArmy(
                eSpellBloodLust, get_controlling_side(), target, true, combatManager::eCasterCreature);
    }
    return false;
}

DC_ADDRESS(0x04c004, 0x80)
MAC_ADDRESS(0x053f00, 0xc4)
DC_LOC(5396, 17)
void army::cast_resurrect(long hex)
{
    army* target = gpCombatManager->find_resurrection_target(
        get_controlling_side(), hex, combatManager::eCasterCreature);
    if (!target)
        return;
    SAMPLE2 sound;
    if (!gpCombatManager->IsQuickCombat())
        sound = LoadPlaySample(DATA_COMPGEN(
            0x00660af4, resurrectSampleName, "Resurect.wav"));
    gpCombatManager->Resurrect(target, numTroops * ARCHANGEL_RESURRECTION_HP,
                               false);
    if (!gpCombatManager->IsQuickCombat())
        WaitEndSample(sound);
}

DC_ADDRESS(0x04c084, 0x6c)
MAC_ADDRESS(0x053fc4, 0x70)
DC_LOC(5419, 8)
void army::cast_demonic_resurrect(long hex)
{
    army* target = gpCombatManager->find_demonic_resurrection_target(
        get_controlling_side(), hex);
    if (!target)
        return;
    gpCombatManager->demonic_resurrection(this, target);
}

DC_ADDRESS(0x04c0f0, 0x64)
MAC_ADDRESS(0x054034, 0x134)
DC_LOC(5433, 12)
static bool group_has_melee(long group)
{
    long i = gpCombatManager->numArmies[group];
    while (i-- > 0) {
        army* enemy = &gpCombatManager->Armies[group][i];
        if (!enemy->cannot_attack() && !enemy->can_shoot(NULL))
            return true;
    }
    return false;
}

DC_ADDRESS(0x04c154, 0x64)
MAC_ADDRESS(0x054168, 0x134)
DC_LOC(5451, 12)
static bool group_has_shooters(long group)
{
    long i = gpCombatManager->numArmies[group];
    while (i-- > 0) {
        army* enemy = &gpCombatManager->Armies[group][i];
        if (!enemy->cannot_attack() && enemy->can_shoot(NULL))
            return true;
    }
    return false;
}

// Retail bug: Master Genies cast Slayer at the Advanced level, which also
// works on Devils and Angels, but here only dragons, Behemoths, Hydras and
// Phoenixes count. Dead ones count too, so a cast can be useless.
DC_ADDRESS(0x04c1b8, 0x56)
MAC_ADDRESS(0x05429c, 0x54)
DC_LOC(5469, 11)
static bool group_has_dragons(long group)
{
    long i = gpCombatManager->numArmies[group];
    while (i-- > 0) {
        army* enemy = &gpCombatManager->Armies[group][i];
        if (enemy->Is(creatureKing1))
            return true;
    }
    return false;
}

// Master Genies and Enchanters share the same usefulness checks.
VA(0x00447a80, 0x429)
MAC_ADDRESS(0x0542f0, 0x17c)
OD_ADDRESS(0x4864d0, 0x19a)
static bool isCreatureSpellUsefulOnTarget(int spell, const army* target)
{
    if (target->get_spell_time(SpellID(spell)))
        return false;
    long side = gpCombatManager->currControl;
    if (!gpCombatManager->ValidSpellTargetArmy(SpellID(spell), side, target, true,
                                               combatManager::eCasterCreature))
        return false;
    switch (spell) {
    case eSpellProtectionFromAir:
    case eSpellProtectionFromFire:
    case eSpellProtectionFromWater:
    case eSpellProtectionFromEarth:
    case eSpellAntiMagic:
    case eSpellBacklash: {
        hero* enemyHero = gpCombatManager->Heroes[1 - side];
        return enemyHero
               && enemyHero->IsWieldingArtifact(eArtifactSpellbook);
    }
    case eSpellCure:
        return target->residualDamage > 0;
    case eSpellPrayer:
        return !target->Is(creatureDone);
    case eSpellSlayer:
        return group_has_dragons(1 - side);
    case eSpellShield:
    case eSpellFireShield:
        return group_has_melee(1 - side);
    case eSpellAirShield:
        return group_has_shooters(1 - side);
    case eSpellPrecision:
        return target->can_shoot(NULL);
    case eSpellBloodLust:
        return !target->can_shoot(NULL);
    }
    return true;
}

// Retail bug: targets never advances. Every iteration checks the first
// stack on the chosen side.
MAC_ADDRESS(0x05446c, 0xac)
static bool enchanterSpellHasTarget(int spell)
{
    const TSpellTraits& traits = akSpellTraits[spell];
    long side = gpCombatManager->currControl;
    if (traits.m_karma < 0)
        side = 1 - side;
    army* targets = gpCombatManager->Armies[side];
    long n = gpCombatManager->numArmies[side];
    while (n-- != 0) {
        if (isCreatureSpellUsefulOnTarget(spell, targets))
            return true;
    }
    return false;
}

VA(0x00447eb0, 0x21)
DC_ADDRESS(0x04c210, 0x164)
MAC_ADDRESS(0x054518, 0x44)
OD_ADDRESS(0x486470, 0x47)
DC_LOC(5488, 51)
bool is_valid_caliph_spell(SpellID spell, const army* target)
{
    const TSpellTraits& traits = akSpellTraits[spell];
    if (!(traits.m_flags & SPELL_FLAG_CALIPH_SPELL))
        return false;
    return isCreatureSpellUsefulOnTarget(spell, target);
}

DC_ADDRESS(0x04c374, 0x38)
MAC_ADDRESS(0x05455c, 0x68)
DC_LOC(5546, 11)
long army::get_valid_caliph_spells(const army* target) const
{
    SpellID spell;
    long count = 0;
    for (spell = eSpellFirstCombatSpell; spell < kNumSpells;
         spell = SpellID(spell + 1)) {
        if (is_valid_caliph_spell(spell, target))
            count++;
    }
    return count;
}

VA(0x00447ee0, 0xF8)
DC_ADDRESS(0x04c3ac, 0xba)
MAC_ADDRESS(0x0545c4, 0xd8)
OD_ADDRESS(0x486950, 0xdc)
DC_LOC(5564, 28)
void army::cast_caliph_spell(long hex)
{
    if (!combatManager::ValidHex(hex))
        return;
    army* target = gpCombatManager->cell[hex].get_army();
    if (!target)
        return;
    SpellID spell;
    long count = get_valid_caliph_spells(target);
    if (count == 0)
        return;
    count = Random(1, count);
    for (spell = eSpellFirstCombatSpell; spell < kNumSpells; spell = SpellID(spell + 1)) {
        if (is_valid_caliph_spell(spell, target)) {
            if (--count == 0) {
                gpCombatManager->CastSpell(
                    spell, hex, combatManager::eCasterCreature,
                    combatManager::INVALID_HEX_INDEX, eMasteryAdvanced,
                    CREATURE_ENCHANTMENT_POWER);
                return;
            }
        }
    }
}

MAC_ADDRESS(0x05469c, 0x64)
void army::cast_dragon_spell(long hex)
{
    if (!combatManager::ValidHex(hex))
        return;
    gpCombatManager->CastSpell(
        SpellID(m_faerieDragonSpell), hex, combatManager::eCasterCreature,
        combatManager::INVALID_HEX_INDEX, eMasteryAdvanced,
        numTroops * FAERIE_DRAGON_SPELL_POWER);
}

// Mass spells and their weights, terminated by -1.
DATA(0x006608b8)
static int g_enchanterSpells[] = {
    eSpellTailWind,    15,
    eSpellAirShield,   10,
    eSpellMuckAndMire, 10,
    eSpellToughSkin,   15,
    eSpellBloodLust,    5,
    eSpellBless,       15,
    eSpellCure,        10,
    eSpellWeakness,     4,
    eSpellNone
};

// Weight only the spells that have a target. All available Enchanters
// on this side play the casting animation together.
VA(0x00447fe0, 0x27E)
MAC_ADDRESS(0x054700, 0x1f4)
OD_ADDRESS(0x486ae0, 0x1d9)
bool army::cast_enchanter_spell()
{
    if (!gpCombatManager->can_cast_spells(gpCombatManager->currControl,
                                          false))
        return false;

    long total = 0;
    const int* p = g_enchanterSpells;
    long spell;
    while (*p >= 0) {
        spell = *p++;
        if (enchanterSpellHasTarget(spell))
            total += *p;
        p++;
    }
    if (total == 0)
        return false;

    total = rand() % total;
    p = g_enchanterSpells;
    while (*p >= 0) {
        spell = *p;
        if (enchanterSpellHasTarget(spell))
            total -= p[1];
        if (total < 0)
            break;
        p += 2;
    }

    if (!gpCombatManager->IsQuickCombat()) {
        long side = get_controlling_side();
        long i;
        army* stack = gpCombatManager->Armies[side];
        for (i = 0; i < gpCombatManager->numArmies[side]; i++, stack++) {
            if (stack->armyType != eCreatureEnchanter)
                continue;
            if (stack->IsIncapacitated() || stack->Is(creatureDead))
                continue;
            stack->bShowAttackFrames = true;
            stack->iShowAttackFrameType = cs_range_r;
        }
        play_sample(SHOOT_SAMPLE);
        gpCombatManager->PowEffect(eSpellEffectNone, 1);
    }
    gpCombatManager->CastSpell(
        SpellID(spell), combatManager::INVALID_HEX_INDEX, combatManager::eCasterCreature,
        combatManager::INVALID_HEX_INDEX, eMasteryExpert, 3);
    return true;
}

VA(0x00448260, 0x582)
DC_ADDRESS(0x04c468, 0x30e)
MAC_ADDRESS(0x0548f4, 0x4f0)
DC_LOC(5601, 111)
void army::cast_spell(long hex)
{
    long saved_facing = facing;
    if (!gpCombatManager->IsQuickCombat()) {
        long dest_x = gpCombatManager->cell[hex].refX;
        long dest_y = gpCombatManager->cell[hex].refY;
        long myX = MidX();
        long source_y = MidY();
        bool shouldTurn = false;
        SetupAnimation();
        if (dest_x > myX && facing == FACING_LEFT)
            shouldTurn = true;
        if (dest_x < myX && facing == FACING_RIGHT)
            shouldTurn = true;
        if (shouldTurn)
            Turn(true);
        gpCombatManager->ResetLimitCreature();
        gpCombatManager->MarkCreatureEffect(group, index);
        gpCombatManager->ComputeMaxExtent();
        long dx = dest_x - myX;
        long dy = dest_y - source_y;
        if (dx < 0)
            dx = -dx;
        float angle;
        if (dx == 0) {
            angle = (dy > 0) ? -90 : 90;
        } else {
            // Retail bug: Screen y grows downward and dy is not negated. The
            // caster points up at a target below it and down at one above.
            const float RADIANS_TO_DEGREES = DATA_COMPGEN(
                0x0063b8f0, missileRadiansToDegrees, 57.2957763671875f);
            angle = static_cast<float>(
                atan(static_cast<double>(dy) / dx) * RADIANS_TO_DEGREES);
        }
        if (angle > 25.0f)
            currFrameType = cs_special_ur;
        else if (angle > -25.0f)
            currFrameType = cs_special_r;
        else
            currFrameType = cs_special_dr;
        long frames = stdIcon->GetNumFrames(currFrameType);
        if (frames == 0) {
            if (angle > 25.0f)
                currFrameType = cs_attack_ur;
            else if (angle > -25.0f)
                currFrameType = cs_attack_r;
            else
                currFrameType = cs_attack_dr;
            frames = stdIcon->GetNumFrames(currFrameType);
        }
        play_sample(SHOOT_SAMPLE);
        long animation_delay = sMonFrameInfo.iAttackStartCycleTime / frames;
        for (currFrameIndex = 0; currFrameIndex < frames;
             currFrameIndex++) {
            gpCombatManager->DrawFrame(true, true, false, animation_delay, true, true);
        }
        currFrameIndex = frames - 1;
    }
    sMonInfo.m_numSpells--;
    switch (armyType) {
    case eCreatureArchangel:
        cast_resurrect(hex);
        break;
    case eCreaturePitFoe:
        cast_demonic_resurrect(hex);
        break;
    case eCreatureCaliph:
        cast_caliph_spell(hex);
        break;
    case eCreatureFaerieDragon:
        cast_dragon_spell(hex);
        break;
    case eCreatureStormElemental:
        gpCombatManager->CastSpell(
            eSpellProtectionFromAir, hex, combatManager::eCasterCreature,
            combatManager::INVALID_HEX_INDEX, eMasteryAdvanced,
            CREATURE_ENCHANTMENT_POWER);
        break;
    case eCreatureIceElemental:
        gpCombatManager->CastSpell(
            eSpellProtectionFromWater, hex, combatManager::eCasterCreature,
            combatManager::INVALID_HEX_INDEX, eMasteryAdvanced,
            CREATURE_ENCHANTMENT_POWER);
        break;
    case eCreatureEnergyElemental:
        gpCombatManager->CastSpell(
            eSpellProtectionFromFire, hex, combatManager::eCasterCreature,
            combatManager::INVALID_HEX_INDEX, eMasteryAdvanced,
            CREATURE_ENCHANTMENT_POWER);
        break;
    case eCreatureMagmaElemental:
        gpCombatManager->CastSpell(
            eSpellProtectionFromEarth, hex, combatManager::eCasterCreature,
            combatManager::INVALID_HEX_INDEX, eMasteryAdvanced,
            CREATURE_ENCHANTMENT_POWER);
        break;
    case eCreatureOgreMage:
        gpCombatManager->CastSpell(
            eSpellBloodLust, hex, combatManager::eCasterCreature,
            combatManager::INVALID_HEX_INDEX, eMasteryAdvanced,
            CREATURE_ENCHANTMENT_POWER);
        break;
    }
    WaitSample(SHOOT_SAMPLE);
    // Retail bug: With an empty Extent the first frame of the turn back is
    // drawn over the last casting frame.
    gpCombatManager->Extent = heroWindowManager::NullLimits;
    // Retail bug: a Faerie Dragon that dies from its own spell is still
    // turned back. The turn ends in the standing pose, so the body gets up.
    if (saved_facing != facing
        && !gpCombatManager->IsQuickCombat())
        Turn(true);
}

VA(0x004487f0, 0x43)
MAC_ADDRESS(0x054de4, 0x5c)
long army::get_backlash_chance() const
{
    int effect = 0;
    if (spellInfluence[eSpellBacklash] > 0)
        effect = backlash_chance;
    if (armyType == eCreatureFaerieDragon)
        effect = max(effect, akSpellTraits[eSpellBacklash].m_mastery_bonus[eMasteryNone]);
    return effect;
}

VA(0x00448840, 0x26F)
DC_ADDRESS(0x04c778, 0xb4)
MAC_ADDRESS(0x054e40, 0xd8)
DC_LOC(5717, 32)
void army::consider_attack(const army* enemy, long value, long attack_distance)
{
    long turns;
    if (!GetSpeed())
        turns = AI_ATTACK_THIS_TURN;
    else
        turns = (attack_distance + GetSpeed() - 1) / GetSpeed();
    if (turns < AI_ATTACK_THIS_TURN)
        turns = AI_ATTACK_THIS_TURN;
    if (turns == AI_ATTACK_THIS_TURN)
        AI_possible_targets |= 1 << enemy->index;
    if (AI_target) {
        long current = get_AI_target_time();
        if (turns > current)
            return;
        if (turns == current && value <= AI_target_value)
            return;
    }
    AI_target = enemy;
    AI_target_value = value;
    AI_target_distance = attack_distance;
}

VA(0x00448ab0, 0x114)
DC_ADDRESS(0x04c82c, 0x6a)
MAC_ADDRESS(0x054f18, 0xa0)
OD_ADDRESS(0x487560, 0xa0)
DC_LOC(5757, 19)
long army::get_multi_head_directions(long our_hex, const army* enemy,
                                     long enemy_hex) const
{
    long mask = COMBAT_DIRECTION_WIDE_MASK;
    if (!Is(creatureDoubleWide))
        mask = COMBAT_DIRECTION_MASK;
    if (armyType == eCreatureCerberus) {
        long direction = get_attack_direction(our_hex, enemy, enemy_hex);

        mask = 1 << direction;
        mask |= 1 << get_counter_clockwise(direction);
        mask |= 1 << get_clockwise(direction);
    }
    return mask;
}

VA(0x00448bd0, 0xF6)
DC_ADDRESS(0x04c898, 0x80)
MAC_ADDRESS(0x054fb8, 0x70)
OD_ADDRESS(0x487630, 0x5c)
DC_LOC(5779, 8)
long army::get_AI_target_time(long speed) const
{
    if (can_shoot(NULL) || !speed)
        return AI_ATTACK_THIS_TURN;
    long turns = (AI_target_distance + speed - 1) / speed;
    if (turns < AI_ATTACK_THIS_TURN)
        turns = AI_ATTACK_THIS_TURN;
    return turns;
}

VA_COMPGEN(0x00448d30, 0x36, VECTOR_ERASE, army)

VA(0x00448cd0, 0x4B)
DC_ADDRESS(0x04c918, 0x50)
MAC_ADDRESS(0x055028, 0x6c)
OD_ADDRESS(0x4876b0, 0x66)
DC_LOC(5790, 17)
int army::GetSpeed() const
{
    int speed = sMonInfo.speed;
    if (spellInfluence[eSpellMuckAndMire]) {
        if (Is(creatureSiegeWeapon))
            return 0;
        speed = static_cast<long>(speed * slowPenalty);
        if (speed <= 0)
            speed = 1;
    }
    return speed;
}

VA_COMPGEN(0x00448d20, 0x9, CLASS_CTOR, t_resource_ptr)

VA_COMPGEN(0x004490b0, 0x73, DEQUE_FREEFRONT, SpellID)

VA_COMPGEN(0x00449130, 0x8E, DEQUE_FREEBACK, SpellID)

VA_COMPGEN(0x00448db0, 0x2FE, DEQUE_ERASE, SpellID)

VA_COMPGEN(0x00448d70, 0x3D, VECTOR_CLEAR, army)

VA_COMPGEN(0x00449230, 0x33, DEQUE_ITERATOR_INC, SpellID)

VA_COMPGEN(0x00449270, 0x33, DEQUE_ITERATOR_DEC, SpellID)
