#include "va.h"
#include "includes.h"

#include <algorithm>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#include "army.h"

#include "ai.h"
#include "armygrp.h"
#include "bitmap16.h"
#include "cmbtmgr.h"
#include "combatwindow.h"
#include "creaturetype.h"
#include "csprite.h"
#include "cspriteframe.h"
#include "drawing.h"
#include "findpath.h"
#include "font.h"
#include "game.h"
#include "hero.h"
#include "herospec.h"
#include "kb.h"
#include "kbwin.h"
#include "misc.h"
#include "monframeinfo.h"
#include "palette.h"
#include "path.h"
#include "prefs.h"
#include "resourcemanager.h"
#include "sample.h"
#include "soundmgr.h"
#include "terrain.h"
#include "textresource.h"
#include "town.h"
#include "townmgr.h"
#include "winmgr.h"

// Retail scalar state; startup initial values come from the pinned image.
DATA(0x00660868) int giWalkingFrom = -1;
DATA(0x0066086c) int giWalkingFrom2 = -1;
DATA(0x00660870) int giWalkingTo = -1;
DATA(0x00660874) int giWalkingTo2 = -1;
// Retail table initializers, in the layouts used by their named consumers.
DATA(0x00660878) long g_wideDirectionRingIndex[COMBAT_DIRECTION_WIDE_LOWER + 1] = { 0, 1, 2, 4, 5, 6, 7, 3 };
DATA(0x00660898) long g_wideDirectionRingOrder[COMBAT_DIRECTION_WIDE_LOWER + 1] = { 0, 1, 2, 7, 3, 4, 5, 6 };
DATA(0x00693858) int giWalkingYMod;

#ifdef min
#undef min
#endif
#ifdef max
#undef max
#endif

// E:\gamedcs\army.cpp:52
VA(0x0043d250, 0x1A8)
DC_ADDRESS(0x0436b8, 0xf4)
MAC_ADDRESS(0x048b38, 0x1ac)  // anchor-global + member-construction run
army::army()
{
    stdIcon = NULL;
    missileIcon = NULL;
    image_height = 0;
    gridIndex = 0;
    for (int i = 0; i < MAX_SAMPLES; i++) {
        armySample[i] = NULL;
    }
    groupToAttack = -1;
    indexToAttack = -1;
    attackLimit = 0;
    targetCellIndex = 0;
    yModify = NULL;
    bShowTroopCount = 1;
    ySpecialMod = 0;
    xSpecialMod = 0;
    retaliationCount = 1;
    IsMoving = 0;
    LetsPretendImNotHere = 0;
}

VA(0x0043d400, 0x136)
MAC_ADDRESS(0x048cf0, 0x140)
army::~army()
{
}

// Original: army::set_retaliation_count; army.cpp:77
// Inlined in Init and ResetRound. DC line 80 increments the Griffin
// allowance.
// Mac 0x48e90 reads COUNTERSTRIKE at +0x280; DC set_retaliation_count makes
// no get_spell_time call (see army.h get_spell_time), so the row is read directly.
DC_ADDRESS(0x0437ac, 0x84)
MAC_ADDRESS(0x048e5c, 0x68)
void army::set_retaliation_count()
{
    retaliationCount = 1;
    if (armyType == eCreatureGriffin)
        retaliationCount++;
    if (armyType == eCreatureRoyalGriffin)
        retaliationCount = 5000;
    if (spellInfluence[eSpellCounterstrike])
        retaliationCount += counterstrokeBonus;
    if (Is(creatureSiegeWeapon))
        retaliationCount = 0;
}

VA(0x0043d540, 0x34)
DC_ADDRESS(0x043830, 0x3a)
MAC_ADDRESS(0x048ec4, 0x68)
void army::play_sample(army::TSampleID id)
{
    if (!gpCombatManager->IsQuickCombat()
        && armySample[id]) {
        gpSoundManager->MemorySample(armySample[id]);
    }
}

VA(0x0043d580, 0x37)
DC_ADDRESS(0x04386c, 0x3c)
MAC_ADDRESS(0x048f2c, 0x6c)
void army::stop_sample(army::TSampleID id)
{
    if (!gpCombatManager->IsQuickCombat()
        && armySample[id]) {
        gpSoundManager->StopSample(armySample[id]->memSample.memHSample);
    }
}

// Put the stack back to its "loaded but not in a battle" state: drop
// every sound and the sprite, wipe the standing-spell row and the
// spell queue, reset the scalars that mean "nothing here", and empty
// both aura lists.
VA(0x0043d5c0, 0x166)
DC_ADDRESS(0x0438e8, 0xc8)
MAC_ADDRESS(0x049008, 0x100)  // anchor-bracket + arity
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
    bShowPowEffect = 0;
    reset_this_round = 0;
    iPostPowSpellToCast = -1;
    iMirrorSourceIndex = -1;
    iMirrorDestIndex = -1;
    origPos = -1;
    numTroopsToShowOverride = -1;
    joustBonus = 0;
    is_area_effect_target = 0;
    aura_sources.clear();
    aura_clients.clear();
}

// E:\gamedcs\army.cpp:109
// Inlined in range_attack; Mac retains the body.
DC_ADDRESS(0x0438a8, 0x3e)
MAC_ADDRESS(0x048f98, 0x70)
inline void army::WaitSample(army::TSampleID which)
{
    if (!gpCombatManager->IsQuickCombat()
        && armySample[which]) {
        gpSoundManager->WaitSample(armySample[which]->memSample.memHSample, -1);
    }
}

VA(0x0043d730, 0x17D)
DC_ADDRESS(0x0439b0, 0x3ea)
MAC_ADDRESS(0x049108, 0x1d8)
void army::initialize(TCreatureType type, long number, const hero* owner,
                      long new_group, long new_index, long new_grid_index)
{
    InitClean();
    armyType = type;
    numTroops = number;
    iDrawPriority = DP_NORMAL;
    TCreatureTypeTraits* traits = &sMonInfo;
    *traits = akCreatureTypeTraits[type];
    traits->townType = gpGame->getAlignment(type);
    if (owner != NULL)
        owner->applyCreatureStatBonuses(type, traits);
    if (gpCombatManager->m_magicTerrain
            != COMBAT_SPELL_RESTRICTION_NO_CREATURE_SPELLS
        && townManager::GetNativeTerrain(sMonInfo.townType)
               == gpCombatManager->combatTerrain)
        OnNativeTerrain = 1;
    else
        OnNativeTerrain = 0;
    if (OnNativeTerrain) {
        if (!Is(creatureSiegeWeapon))
            sMonInfo.speed++;
        sMonInfo.attackSkill++;
        sMonInfo.defenseSkill++;
    }
    facing = 1 - new_group;
    currFrameType = cs_wait;
    groupToAttack = -1;
    group = new_group;
    indexToAttack = -1;
    index = new_index;
    gridIndex = new_grid_index;
    numTroopsBattleResurrected = 0;
    currFrameIndex = 0;
    iLuckStatus = 0;
    residualDamage = 0;
    bShowAttackFrames = 0;
    residualBlindness = 0;
    residualParalyze = 0;
    bAllUnitsKilled = 0;
    bSomeUnitsDamaged = 0;
    show_fire_shield = 0;
    origNumTroops = numTroops;
    origSpeed = sMonInfo.speed;
    origHitPoints = sMonInfo.hitPoints;
    poison_penalty = 1.0f;
}

VA(0x0043d8b0, 0x135)
DC_ADDRESS(0x043d9c, 0xe4)
// DC records hexcell& back_cell. Both side stores read group
// directly: DC Init has no get_owning_side call.
// Complete/Mac add_aura precedes retaliation setup, unlike the older DC order.
MAC_ADDRESS(0x0492e0, 0x13c)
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
            hexcell& backCell =
                gpCombatManager->cell[gridIndex + OffsetToFront(-1)];
            backCell.armyGroup = static_cast<signed char>(group);
            backCell.armyIndex = static_cast<signed char>(index);
            backCell.partOfDouble = facing != 0;
            cell->partOfDouble = facing == 0;
        }
        add_aura();
    }
    origPos = iOrigPos;
    set_retaliation_count();
}

VA(0x0043d9f0, 0x525)
DC_ADDRESS(0x043e80, 0x3ca)
MAC_ADDRESS(0x04941c, 0x774)
void army::LoadResources()
{
    if (gpCombatManager->IsQuickCombat())
        return;

    memcpy(sMonFrameInfo.iMissileOffset, &g_monFrameInfo[armyType],
           sizeof(SMonFrameInfo));
    origWalkCycleTime = sMonFrameInfo.iWalkCycleTime;

    sample* s;
    if (!Is(creatureSiegeWeapon)) {
        sprintf(gText, DATA_COMPGEN(0x00660a10, moveSampleFormat,
                                    "%smove.82M"),
                sMonInfo.cSamplePrefix);
        s = ResourceManager::GetSample(gText);
        armySample[WALK_SAMPLE] = s;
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
    s = ResourceManager::GetSample(gText);
    armySample[ATTACK_SAMPLE] = s;

    sprintf(gText, DATA_COMPGEN(0x006609f8, winceSampleFormat,
                                "%swnce.82M"),
            sMonInfo.cSamplePrefix);
    s = ResourceManager::GetSample(gText);
    armySample[WINCE_SAMPLE] = s;

    sprintf(gText, DATA_COMPGEN(0x006609e0, killSampleFormat,
                                "%skill.82M"),
            sMonInfo.cSamplePrefix);
    s = ResourceManager::GetSample(gText);
    armySample[DIE_SAMPLE] = s;

    if (Is(creatureSiegeWeapon))
        sprintf(gText, DATA_COMPGEN(0x006609f8, winceSampleFormat,
                                    "%swnce.82M"),
                sMonInfo.cSamplePrefix);
    else
        sprintf(gText, DATA_COMPGEN(0x006609d4, defendSampleFormat,
                                    "%sdfnd.82M"),
                sMonInfo.cSamplePrefix);
    s = ResourceManager::GetSample(gText);
    armySample[DEFEND_SAMPLE] = s;

    if (Is(creatureShootingArmy) || armyType == eCreatureMasterGenie
        || armyType == eCreatureOgreMage) {
        sprintf(gText, DATA_COMPGEN(0x00660a04, shotSampleFormat,
                                    "%sshot.82M"),
                sMonInfo.cSamplePrefix);
        s = ResourceManager::GetSample(gText);
        armySample[SHOOT_SAMPLE] = s;
    } else {
        armySample[SHOOT_SAMPLE] = NULL;
    }

    if (armyType == eCreatureVampire
        || armyType == eCreatureVampireLord
        || armyType == eCreatureDevil
        || armyType == eCreatureArchDevil) {
        sprintf(gText, DATA_COMPGEN(0x006609c8, ext1SampleFormat,
                                    "%sext1.82M"),
                sMonInfo.cSamplePrefix);
        s = ResourceManager::GetSample(gText);
        armySample[PRE_WALK_SAMPLE] = s;
        sprintf(gText, DATA_COMPGEN(0x006609bc, ext2SampleFormat,
                                    "%sext2.82M"),
                sMonInfo.cSamplePrefix);
        s = ResourceManager::GetSample(gText);
        armySample[POST_WALK_SAMPLE] = s;
    } else {
        armySample[PRE_WALK_SAMPLE] = NULL;
        armySample[POST_WALK_SAMPLE] = NULL;
    }

    for (int i = 0; i < MAX_SAMPLES; i++) {
        if (armySample[i]) {
            armySample[i]->memSample.memVolume = 64;
            armySample[i]->memSample.memCindex = 3;
            armySample[i]->memSample.memLooping = i != 0;
        }
    }

    CSprite* icon =
        ResourceManager::GetSprite(akCreatureTypeTraits[armyType]
                                       .m_sprite_name);
    stdIcon = icon;
    image_height = OFFSET_Y - stdIcon->GetFrame(cs_wait, 0)->GetCroppedY();

    if (Is(creatureShootingArmy)) {
        const char* missileName;
        switch (armyType) {
        case eCreatureArcher:
        case eCreatureMarksman:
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
        case eCreatureHalfling:
            missileName = DATA_COMPGEN(0x00660980, halflingMissileName,
                                       "Phalf.def");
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
        case eCreatureCyclopsKing:
            missileName = DATA_COMPGEN(0x00660944, cyclopsMissileName,
                                       "PCYCLBX.def");
            break;
        case eCreatureLizardman:
        case eCreatureLizardWarrior:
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
        case eCreatureMage:
        case eCreatureArchMage:
        case eCreatureBeholder:
        case eCreatureEvilEye:
        case eCreatureEnchanter:
            missileName = DATA_COMPGEN(0x00660914, mageMissileName,
                                       "pmagex.def");
            break;
        case eCreatureIceElemental:
            missileName = DATA_COMPGEN(0x00660908, iceMissileName,
                                       "PiceE.def");
            break;
        case eCreatureTitan:
        case eCreatureStormElemental:
            missileName = DATA_COMPGEN(0x006608fc, titanMissileName,
                                       "cprgtix.def");
            break;
        }
        CSprite* missile = ResourceManager::GetSprite(missileName);
        missileIcon = missile;
    } else {
        missileIcon = NULL;
    }
}

VA(0x0043df20, 0xDD)
DC_ADDRESS(0x044318, 0x9c)
MAC_ADDRESS(0x049b90, 0x150)
void army::SetLuck(const hero* ownerHero, const armyGroup* ownerGroup,
                   const town* ownerTown, const hero* otherHero,
                   const armyGroup* otherGroup, int magicTerrain)
{
    int luck = 0;
    if (magicTerrain != MAGIC_TERRAIN_CURSED_GROUND
        && (!ownerHero || !ownerHero->IsWieldingArtifact(
            eArtifactHourglassOfTheEvilHour))
        && (!otherHero || !otherHero->IsWieldingArtifact(
            eArtifactHourglassOfTheEvilHour))) {
        if (ownerGroup) {
            luck = ownerGroup->GetLuck(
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

// Complete extends the DC signature with a seventh, byte-wide alignment gate.
VA(0x0043e000, 0x139)
DC_ADDRESS(0x0443b4, 0xf4)
MAC_ADDRESS(0x049ce0, 0x1f4)
void army::SetMorale(const hero* ownerHero, const armyGroup* ownerGroup,
                     const town* ownerTown, const hero* otherHero,
                     const armyGroup* otherGroup, int magicTerrain,
                     unsigned char groupAlignments)
{
    int value = 0;
    if (magicTerrain != MAGIC_TERRAIN_CURSED_GROUND && !Is(creatureNoMorale)) {
        if (ownerGroup) {
            value = ownerGroup->GetMorale(
                ownerHero, ownerTown, otherHero, otherGroup, false,
                groupAlignments, false);
        }
        if (spellInfluence[eSpellMirth])
            value += mirthBonus;
        if (spellInfluence[eSpellSorrow])
            value -= sorrowPenalty;

        if (magicTerrain == MAGIC_TERRAIN_HOLY_GROUND) {
            int alignment = classifyTownAlignment(sMonInfo.townType);
            if (alignment == moralAlignmentGood)
                ++value;
            else if (alignment == moralAlignmentEvil)
                --value;
        } else if (magicTerrain == MAGIC_TERRAIN_EVIL_FOG) {
            int alignment = classifyTownAlignment(sMonInfo.townType);
            if (alignment == moralAlignmentGood)
                --value;
            else if (alignment == moralAlignmentEvil)
                ++value;
        }

        if ((armyType == eCreatureMinotaur
             || armyType == eCreatureMinotaurKing)
            && value < 1) {
            value = 1;
        }
        if (ownerHero
            && ownerHero->IsWieldingArtifact(
                eArtifactSpiritOfOppression)
            && value > 0) {
            value = 0;
        }
        if (otherHero
            && otherHero->IsWieldingArtifact(
                eArtifactSpiritOfOppression)
            && value > 0) {
            value = 0;
        }
    }
    iMorale = value;
}

// E:\gamedcs\army.cpp:596
// One stack onto the combat buffer: the MirrorImage slide pair joins
// the caller's point, a mid-step walk displacement (44/42 pixels per
// full walk cycle, halved on the diagonals, the vertical half
// published through giWalkingYMod), then - unless only the count box
// is wanted - the highlight color (hover 0x70, last-moved 0x60, area
// effect 0x70, read out of gSystemPalette), one of four palette tints
// under the /GX frame (the clone's rolling AdjustHSV over
// PaletteEffect, the petrify AdjustSaturation, the Stone-row Gray,
// the Bloodlust red AdjustHSV), DrawCreature, and the palette restore.
// The count box picks its side off facing and the neighbour hex's
// occupancy, clips against combatGridBitmap, colorizes 28x9 (a plain
// 0.75 hue, or the standing-spell AFFINITY hue - signed row sum over
// absolute row sum of akSpellTraits m_karma, mapped to (x+1)/6), and
// prints the count in gpTinyFont. The pow overlay places powSprite by
// the effect row's flags nibble and draws it with bit 8 as the alpha.
VA(0x0043e140, 0x8C0)
DC_ADDRESS(0x0444a8, 0x8a6)
MAC_ADDRESS(0x049ed4, 0x810)  // anchor-global
void army::DrawToBuffer(int x, int y, int bNumBoxOnly)
{
    // Placement modes outside 0..3 leave the coordinates unassigned, as in
    // DC 0x44d0c and Mac 0x4a570.
    int powX;
    int powY;
    if (gpCombatManager->bBattleOver != 0)
        return;
    if (gpCombatManager->IsQuickCombat())
        return;

    y += ySpecialMod;
    x += xSpecialMod;
    if (currFrameType == cs_walk && !Is(creatureFlyingArmy)) {
        int frames = stdIcon->GetNumFrames(0);
        long stepY = currFrameIndex * 42 / frames;
        long stepX = currFrameIndex * 44 / frames;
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
        int highlight = 0;
        if (gpCombatManager->highlighterOn != 0
            && gridIndex == gpCombatManager->highlighterIndex)
            highlight = 0x70;
        if (gpCombatManager->m_lastMovedArmy == this)
            highlight = 0x60;
        if (is_area_effect_target)
            highlight = 0x70;

        TPalette16 saved;
        unsigned char restore = 0;
        if (Is(creatureRedColoring)) {
            memcpy(saved.Palette, stdIcon->GetPalette(), sizeof(saved.Palette));
            TPalette16 tinted(stdIcon->GetPalette());
            tinted.AdjustHSV(0, PaletteEffect, PaletteEffect + 1.0f,
                             PaletteEffect + 1.0f);
            memcpy(stdIcon->GetPalette(), tinted.Palette, sizeof(tinted.Palette));
            restore = 1;
        } else if (Is(creatureGreyColoring)) {
            memcpy(saved.Palette, stdIcon->GetPalette(), sizeof(saved.Palette));
            TPalette16 tinted(stdIcon->GetPalette());
            tinted.AdjustSaturation(PaletteEffect);
            memcpy(stdIcon->GetPalette(), tinted.Palette, sizeof(tinted.Palette));
            restore = 1;
        } else if (spellInfluence[eSpellStone] > 0) {
            memcpy(saved.Palette, stdIcon->GetPalette(), sizeof(saved.Palette));
            TPalette16 tinted(stdIcon->GetPalette());
            tinted.Gray();
            memcpy(stdIcon->GetPalette(), tinted.Palette, sizeof(tinted.Palette));
            restore = 1;
        } else if (Is(creatureClone)) {
            memcpy(saved.Palette, stdIcon->GetPalette(), sizeof(saved.Palette));
            TPalette16 tinted(stdIcon->GetPalette());
            tinted.AdjustHSV(0.67f, 1.0f, 2.0f, 2.0f);
            memcpy(stdIcon->GetPalette(), tinted.Palette, sizeof(tinted.Palette));
            restore = 1;
        }

        int drawX =
            facing == 0 ? x - stdIcon->GetWidth() + OFFSET_X : x - OFFSET_X;
        long drawY = y - OFFSET_Y;
        gpCombatManager->DrawCreature(
            stdIcon, currFrameType, currFrameIndex, drawX, drawY, NULL,
            gridIndex, facing == 0, gGamePalette->Palette[highlight]);

        if (restore)
            memcpy(stdIcon->GetPalette(), saved.Palette, sizeof(saved.Palette));
    }

    if (gpCombatManager->ComputeExtentOnly != 0
        || (!Is(creatureImmobilized) && !Is(creatureSiegeWeapon) && !IsMoving
            && (currFrameType == cs_wait
                || currFrameType == cs_fidget))) {
        int step = 1;
        long xoff;
        int yoff;
        if (facing == 0) {
            xoff = 0x34;
            yoff = -0x1e;
        } else {
            xoff = 0x16;
            yoff = -0xf;
        }
        if (Is(creatureDoubleWide)) {
            xoff += 0x2c;
            ++step;
        }
        long neighborIndex = gridIndex + (facing == 0 ? -step : step);
        if ((gpCombatManager->cell[neighborIndex].HasArmy()
             && !gpCombatManager->cell[neighborIndex].get_army()->IsMoving)
            || (gpCombatManager->cell[neighborIndex].attributes & hexcell::IS_BLOCKED)) {
            xoff -= 0x25;
            yoff = -0xf;
        } else {
            xoff += sMonFrameInfo.iExtraNumTroopsXOffset;
        }
        long numboxX = x + (facing == 0 ? -xoff : xoff);
        long numboxY = y + yoff;
        if (gpCombatManager->DrawObject(
                gpCombatManager->NumberWindow, numboxX, numboxY)) {
            if (numSpellInfluences == 0) {
                gpWindowManager->screenBitmap->Colorize(
                    numboxX + 1, numboxY + 1, 0x1c, 9, 0.75f, 0.8f);
            } else {
                gpWindowManager->screenBitmap->Colorize(
                    numboxX + 1, numboxY + 1, 0x1c, 9,
                    static_cast<float>((ComputeKarma() + 1.0) * 0.1667f),
                    0.8f);
            }
            char countText[10];
            // The count reuses the spent x parameter.
            x = numTroopsToShowOverride == -1 ? numTroops
                                              : numTroopsToShowOverride;
            sprintf(countText,
                    DATA_COMPGEN(0x00660a1c, decimalFormat, "%d"), x);
            tinyFont->DrawBoundedString(
                countText, gpWindowManager->screenBitmap, numboxX,
                numboxY, 0x1e, 0xf, font::WHITE, 1, -1);
        }
    }

    if (bShowPowEffect != 0 && bNumBoxOnly == 0) {
        if (gpCombatManager->gCurSpellEffectFrame
            < gpCombatManager->gCurLoadedSpellIcon->GetNumFrames(0)) {
            // The effect flags reuse x too.
            x = akSpellEffectTraits[gpCombatManager->gCurLoadedSpellEffect]
                    .m_flags;
            switch (x & 0xf) {
            case SPELL_EFFECT_PLACE_OVERHEAD:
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
                if (facing == 0)
                    powX -= gpCombatManager->gCurLoadedSpellIcon->GetWidth();
                powY = MidY() - gpCombatManager->gCurLoadedSpellIcon->GetHeight() / 2;
                break;
            }
            gpCombatManager->DrawSpellEffect(
                gpCombatManager->gCurLoadedSpellIcon,
                gpCombatManager->gCurSpellEffectFrame, powX, powY, facing == 0,
                (static_cast<unsigned long>(x) >> 8) & 1);
        }
    }
}

// Original: army::ComputeKarma; army.cpp:891
// Inlined in DrawToBuffer; Complete's spell table grew from DC's 80 entries
// to 81.
// Mac 0x4a720 reads row i before the karma table; DC ComputeKarma makes no
// get_spell_time call (see army.h get_spell_time).
DC_ADDRESS(0x044d50, 0xc2)
MAC_ADDRESS(0x04a6e4, 0xcc)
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

// Append `arg` to `array` unless it is already there, answering whether
// it went in.
//
// It has no retail out-of-line copy: every call site expands it and
// /OPT:REF drops the unreferenced body. Dreamcast records an external
// (S_GPROC32) army.obj procedure.
//
// The membership test is std::find (DC army.obj carries its `army**`
// instantiation).
// E:\gamedcs\army.cpp:917
DC_ADDRESS(0x044e14, 0xac)
MAC_ADDRESS(0x04a7b0, 0xdc)
unsigned char add_item(std::vector<army*>& array, army* arg)
{
    if (std::find(array.begin(), array.end(), arg) != array.end())
        return 0;
    array.push_back(arg);
    return 1;
}

// Drop the first occurrence of `arg` from `array`, searching BACKWARDS.
VA(0x0043ea00, 0x67)
DC_ADDRESS(0x044ec0, 0x4a)
MAC_ADDRESS(0x04a88c, 0x78)
void erase_item(std::vector<army*>& array, const army* arg)
{
    unsigned i = array.size();
    while (i-- != 0) {
        if (array[i] == arg) {
            array.erase(array.begin() + i);
            return;
        }
    }
}

// Wire this stack into the unicorn aura in both directions: every
// adjacent unicorn on its own side gains it as a client, and if this
// stack IS a unicorn every adjacent ally of its own becomes one.
// creatureImmobilized (0x200000) is the bit ProcessDeath raises; a corpse
// neither gives nor takes an aura.
VA(0x0043ea70, 0x1DD)
DC_ADDRESS(0x044f0c, 0xf2)
MAC_ADDRESS(0x04a904, 0x180)
void army::add_aura()
{
    long count;
    if (Is(creatureDoubleWide))
        count = 8;
    else
        count = 6;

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
            && !other->Is(creatureImmobilized)) {
            add_item(other->aura_clients, this);
            add_item(aura_sources, other);
        }
        if ((armyType == eCreatureUnicorn
             || armyType == eCreatureWarUnicorn)
            && other->get_owning_side() == get_controlling_side()
            && !other->Is(creatureImmobilized)) {
            add_item(other->aura_sources, this);
            add_item(aura_clients, other);
        }
    }
}

// Tear this stack out of both halves of the aura relationship: every
// stack whose aura reaches it, and every stack its own aura reaches.
VA(0x0043ec50, 0x1B4)
DC_ADDRESS(0x045000, 0xbc)
MAC_ADDRESS(0x04aa84, 0xa8)
void army::remove_aura()
{
    long i = aura_sources.size();
    while (i-- > 0) {
        erase_item(aura_sources[i]->aura_clients, this);
    }
    aura_sources.clear();

    long j = aura_clients.size();
    while (j-- > 0) {
        erase_item(aura_clients[j]->aura_sources, this);
    }
    aura_clients.clear();
}

// The same teardown for the BIND relationship, plus the one rule that
// makes it different: a stack stops being bound the moment the last
// binder lets go, so each army this one had bound gets its bind row
// cancelled once its `binders` list comes up empty.
VA(0x0043ee10, 0x1C2)
DC_ADDRESS(0x0450bc, 0xa6)
MAC_ADDRESS(0x04ab2c, 0xc4)
void army::remove_binding()
{
    long i = bound_armies.size();
    while (i-- > 0) {
        erase_item(bound_armies[i]->binders, this);
        if (bound_armies[i]->binders.size() == 0)
            bound_armies[i]->CancelIndividualSpell(eSpellBind);
    }
    bound_armies.clear();

    long j = binders.size();
    while (j-- > 0) {
        erase_item(binders[j]->bound_armies, this);
    }
    binders.clear();
}

// Raise or lower the area-effect latch and re-pose the stack. The
// answer is "did the latch actually change", which is why the
// no-op arm returns 0 before touching anything else.
VA(0x0043efe0, 0xCF)
DC_ADDRESS(0x045164, 0xa0)
MAC_ADDRESS(0x04abf0, 0x118)  // DC reads the side directly; Mac 0x4ac24's load is the same field read.
bool army::set_inside_area_effect(unsigned char arg)
{
    if (is_area_effect_target == arg)
        return 0;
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
    return 1;
}

// E:\gamedcs\army.cpp:1062
// DC EndWalk, called at Walk:1163 and WalkTo:2439.
// Inlined; no standalone retail body.
DC_ADDRESS(0x045204, 0x50)
MAC_ADDRESS(0x04ad08, 0x8c)
void army::EndWalk()
{
    if (!gpCombatManager->IsQuickCombat()) {
        play_sample(POST_WALK_SAMPLE);
        if (armySample[WALK_SAMPLE])
            gpSoundManager->StopSample(
                armySample[WALK_SAMPLE]->memSample.memHSample);
        PlayAnimation(cs_postwalk, -1, 0);
        PlayAnimation(cs_wait, 1, 0);
    }
}

// One hex of a walk: turn to face the step if it needs turning, publish
// the from/to pair the redraw reads, play the walk animation, and move
// the stack in the grid.
VA(0x0043f0b0, 0x206)
DC_ADDRESS(0x045254, 0x172)
MAC_ADDRESS(0x04ad94, 0x20c)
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
        giWalkingFrom2 = gridIndex + OffsetToFront(-1);
        giWalkingTo2 = next_cell + OffsetToFront(-1);
    } else {
        giWalkingFrom2 = -1;
        giWalkingTo2 = -1;
    }
    walkDirection = direction;
    if (direction == COMBAT_DIRECTION_NORTHEAST || direction == COMBAT_DIRECTION_NORTHWEST)
        iDrawPriority = DP_WALKING_UP;
    if (direction == COMBAT_DIRECTION_SOUTHEAST || direction == COMBAT_DIRECTION_SOUTHWEST)
        iDrawPriority = DP_WALKING_DOWN;
    if (!gpCombatManager->IsQuickCombat()) {
        if (initial_walk) {
            play_sample(PRE_WALK_SAMPLE);
            PlayAnimation(cs_prewalk, -1, 0);
            play_sample(WALK_SAMPLE);
        }
        PlayAnimation(cs_walk, -1, 0);
    }
    gpCombatManager->RemoveArmyFromGrid(*this);
    gridIndex = next_cell;
    gpCombatManager->PlaceArmyInGrid(*this, next_cell);
    giWalkingFrom = -1;
    giWalkingFrom2 = -1;
    giWalkingTo = -1;
    giWalkingTo2 = -1;
    iDrawPriority = DP_NORMAL;
    if (end_walk)
        this->EndWalk();
}

// E:\gamedcs\army.cpp:1171. Windows and Mac use (distance + 20)/40 flight
// frames.
VA(0x0043f2c0, 0x63B)
DC_ADDRESS(0x0453c8, 0x4d8)
MAC_ADDRESS(0x04afa0, 0x68c)  // MAC_ABSTRACTION_FROM(tokens1:1b8626a2ce74,31.8986): Windows recovery of the SLimitData/CombatAreaLimits identities and DC's else-if missile chain; CW reallocates the restructured body (masked 255 -> 241 of 419).
void army::animate_missile(army* armyToAttack)
{
    if (gpCombatManager->IsQuickCombat())
        return;

    int targetX = armyToAttack->MidX();
    int targetY = armyToAttack->MidY();
    gpCombatManager->ResetLimitCreature();
    gpCombatManager->MarkCreatureEffect(group, index);
    gpCombatManager->ComputeMaxExtent();

    int startX;
    int startY;
    int missileFrame;
    combatManager::GetMissileStartingPosition(armyType,
                               gpCombatManager->cell[gridIndex].refX,
                               gpCombatManager->cell[gridIndex].refY,
                               facing, targetX, targetY, missileIcon,
                               &startX, &startY, &currFrameType,
                               &missileFrame);
    currFrameIndex = 0;
    play_sample(SHOOT_SAMPLE);

    int frames;
    if (sMonFrameInfo.iAttackFrames > 0)
        frames = sMonFrameInfo.iAttackFrames;
    else
        frames = stdIcon->GetNumFrames(currFrameType);
    long delay = sMonFrameInfo.iAttackStartCycleTime / frames;
    for (currFrameIndex = 0; currFrameIndex < frames; currFrameIndex++) {
        gpCombatManager->DrawFrame(true, true, false, delay, true, true);
    }
    currFrameIndex--;

    long deltaX = targetX - startX;
    long deltaY = targetY - startY;
    int arrowtraveldist = static_cast<int>(sqrt(
        static_cast<double>(deltaY * deltaY + deltaX * deltaX)));

    if (armyType == eCreatureEnchanter) {
        gpCombatManager->animateMagicArrow(startX, startY, armyToAttack);
    } else if (Is(creatureShootsRay)) {
        GameTime::Delay(static_cast<long>(
            combatManager::CombatSpeedMod[gConfig.iCombatSpeed] * 115.0f));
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
        gpCombatManager->DoBolt(1, startX, startY, targetX, targetY, 0, 0,
                                5, 4, color, 0, 0,
                                arrowtraveldist / 15 + 15, 1, 0, 10,
                                0);
    } else {
        int width = missileIcon->GetWidth();
        int height = missileIcon->GetHeight();

        int nframes = (arrowtraveldist + 20) / 40;
        int stepX;
        int stepY;
        if (nframes > 0) {
            stepX = deltaX / nframes;
            stepY = deltaY / nframes;
        } else {
            stepX = deltaX;
            stepY = deltaY;
        }
        int x = startX - width / 2;
        int y = startY - height / 2;

        Bitmap16Bit saved(width, height);
        SLimitData updateArea = heroWindowManager::NullLimits;
        const int missileperiod = static_cast<int>(
            combatManager::CombatSpeedMod[gConfig.iCombatSpeed] * 33.0f);

        long frame = 0;
        if (nframes > 0) {
            for (; frame < nframes; frame++) {
                unsigned long nextFrameTime =
                    GameTime::Get() + missileperiod;
                if (frame != 0) {
                    saved.Draw(0, 0, width, height,
                               gpWindowManager->screenBitmap, x, y, false);
                    updateArea = SLimitData(x, y, x + width - 1, y + height - 1);
                    x += stepX;
                    y += stepY;
                }
                saved.Grab(gpWindowManager->screenBitmap, x, y);
                missileIcon->Draw(0, missileFrame, 0, 0, width, height,
                                  gpWindowManager->screenBitmap, x, y,
                                  targetX < startX, true);
                // DC army.cpp:1326-1327: Include, then Clip.
                updateArea.Include(SLimitData(x, y, x + width - 1, y + height - 1));
                updateArea.Clip(combatManager::CombatAreaLimits);
                // DC army.cpp:1335/1336 retains the extent calls.
                if (!gpCombatManager->ScrollTo(updateArea, true, true, true))
                    gpCombatManager->UpdateCombatArea(updateArea);
                GameTime::DelayTil(nextFrameTime);
            }
        }
        saved.Draw(0, 0, width, height, gpWindowManager->screenBitmap, x, y, false);
        gpCombatManager->UpdateCombatArea(x, y, width, height);  // DC army.cpp:1348
    }
}

// E:\gamedcs\army.cpp:1356
// One landed volley: the luck roll (CheckLuck, as in doAttack), then the
// missile flies (animate_missile), the ammo counts down unless the owner
// wields the Ammo Cart, and the damage routes three ways: the Magog's
// fireball and the two Liches' death cloud each play their pseudo-spell's
// effect sprite over the target hex and splash every stack on the seven
// hexes (centre + six neighbours, GetAdjacentCellIndexNoArmy), where the
// cloud spares non-living stacks on the OUTER six; everything else is
// one DamageEnemy call on the target alone.
VA(0x0043f900, 0x7F9)
DC_ADDRESS(0x0458a0, 0x5d0)
MAC_ADDRESS(0x04b62c, 0x6e4)  // dc-bracket forced
void army::range_attack(army* armyToAttack)
{
    CheckLuck();
    animate_missile(armyToAttack);
    if (!get_owner()
        || !get_owner()->IsWieldingArtifact(eArtifactAmmoCart))
        sMonInfo.numShots--;
    if (armyType == eCreatureMagog) {
        long effect = akSpellTraits[eSpellFireball].m_effect;
        if (effect != -1
            && !gpCombatManager->IsQuickCombat()) {
            launch_sample(akSpellTraits[eSpellFireball].m_sample, -1, 3);
            CSprite* spr =
                ResourceManager::GetSprite(akSpellEffectTraits[effect]
                                               .m_name);
            long x = armyToAttack->MidX() - spr->GetWidth() / 2;
            long y = armyToAttack->MidY() - spr->GetHeight() / 2;
            gpCombatManager->ScrollTo(
                x + spr->GetWidth() / 2,
                y + spr->GetHeight() / 2, true, true, true);
            for (long frame = 0; frame < spr->GetNumFrames(0); frame++) {
                gpCombatManager->DrawFrame(false, false, false, 50, true, true);
                gpCombatManager->DrawSpellEffect(spr, frame, x, y, false, false);
                gpCombatManager->UpdateCombatArea();
            }
            gpCombatManager->DrawFrame(true, false, false, 0, true, false);
            ResourceManager::Dispose(spr);
        }
        gpCombatManager->ClearEffects();
        int killed = 0;
        long damage = 0;
        army* first = NULL;
        unsigned char multiple = 0;
        int dmg;
        int killedNow;
        for (long i = 0; i < COMBAT_DIRECTION_COUNT + 1; i++) {
            long hex;
            if (i == COMBAT_DIRECTION_COUNT)
                hex = targetCellIndex;
            else
                hex = GetAdjacentCellIndexNoArmy(targetCellIndex, i);
            hexcell* cell = &gpCombatManager->cell[hex];
            if (!gpCombatManager->ValidHex(hex) || !cell->HasArmy())
                continue;
            const int slot = cell->armyIndex;
            long side = cell->armyGroup;
            army* a = cell->get_army();
            if (gpCombatManager->ArmyEffected[side][slot] != 0)
                continue;
            gpCombatManager->ArmyEffected[side][slot] = true;
            if (first == NULL)
                first = a;
            else if (first->armyType != a->armyType)
                multiple = 1;
            DamageEnemy(a, &dmg, &killedNow, true);
            damage += dmg;
            killed += killedNow;
        }
        if (damage > 0) {
            if (multiple)
                first = NULL;
            gpCombatManager->damage_message(GetName(),
                                            numTroops, damage, first,
                                            killed);
            gpCombatManager->PowEffect(TSpellEffectID(effect), 1);
        }
    } else if (armyType == eCreatureLich
               || armyType == eCreaturePowerLich) {
        long effect = akSpellTraits[eSpellDeathCloud].m_effect;
        if (effect != -1
            && !gpCombatManager->IsQuickCombat()) {
            launch_sample(akSpellTraits[eSpellDeathCloud].m_sample, -1,
                          3);
            CSprite* spr =
                ResourceManager::GetSprite(akSpellEffectTraits[effect]
                                               .m_name);
            long x = armyToAttack->MidX() - spr->GetWidth() / 2;
            long y = armyToAttack->MidY() - spr->GetHeight() / 2;
            for (long frame = 0; frame < spr->GetNumFrames(0); frame++) {
                gpCombatManager->DrawFrame(false, false, false, 100, true, true);
                gpCombatManager->DrawSpellEffect(spr, frame, x, y, false, false);
                gpCombatManager->UpdateCombatArea();
            }
            gpCombatManager->DrawFrame(true, false, false, 0, true, false);
            ResourceManager::Dispose(spr);
        }
        gpCombatManager->ClearEffects();
        int killed = 0;
        int damage = 0;
        army* first = NULL;
        unsigned char multiple = 0;
        int dmg;
        int killedNow;
        for (long i = 0; i < COMBAT_DIRECTION_COUNT + 1; i++) {
            long hex;
            if (i == COMBAT_DIRECTION_COUNT)
                hex = targetCellIndex;
            else
                hex = GetAdjacentCellIndexNoArmy(targetCellIndex, i);
            hexcell* cell = &gpCombatManager->cell[hex];
            if (!gpCombatManager->ValidHex(hex) || !cell->HasArmy())
                continue;
            const int slot = cell->armyIndex;
            const int side = cell->armyGroup;
            army* a = cell->get_army();
            if (i != COMBAT_DIRECTION_COUNT && !a->Is(creatureAlive))
                continue;
            if (gpCombatManager->ArmyEffected[side][slot] != 0)
                continue;
            gpCombatManager->ArmyEffected[side][slot] = true;
            DamageEnemy(a, &dmg, &killedNow, true);
            damage += dmg;
            killed += killedNow;
            if (first == NULL)
                first = a;
            else if (first->armyType != a->armyType)
                multiple = 1;
        }
        if (damage > 0) {
            if (multiple)
                first = NULL;
            gpCombatManager->damage_message(GetName(),
                                            numTroops, damage, first,
                                            killed);
            gpCombatManager->PowEffect(eSpellEffectNone, 1);
        }
    } else {
        int killed;
        int damage;
        DamageEnemy(armyToAttack, &damage, &killed, true);
        gpCombatManager->PowEffect(eSpellEffectNone, 0);
        gpCombatManager->damage_message(GetName(), numTroops, damage,
                                        armyToAttack, killed);
        if (gpCombatManager->IsQuickCombat())
            return;
        WaitSample(SHOOT_SAMPLE);
    }
}

// One stack's whole shooting turn: resolve the target it was told to
// attack, turn to face it, fire between one and three volleys, turn
// back, and drop the spells an attack cancels.
VA(0x00440160, 0x1A6)
DC_ADDRESS(0x045e70, 0x150)
MAC_ADDRESS(0x04bd10, 0x1a0)
void army::range_attack()
{
    yModify = NULL;
    if (groupToAttack < 0)
        return;
    if (indexToAttack < 0)
        return;
    army* target = &gpCombatManager->Armies[groupToAttack][indexToAttack];
    if (armyType == eCreatureArrowTower) {
        gpCombatManager->KeepAttack(indexToAttack);
        return;
    }
    long targetX = gpCombatManager->cell[target->gridIndex].refX;
    long ourX = gpCombatManager->cell[get_second_grid_index()].refX;
    long oldFacing = facing;
    if (targetX > ourX && facing != FACING_DEFENDER) {
        SetupAnimation();
        Turn(true);
    }
    if (targetX < ourX && facing != FACING_ATTACKER) {
        SetupAnimation();
        Turn(true);
    }
    range_attack(target);
    if (Is(creatureTwoAttacks) && target->numTroops > 0)
        range_attack(target);
    if (armyType == eCreatureBallista && target->numTroops > 0
        && get_controller()
        && get_controller()->SSLevel[eSecSkillBattlefieldBallistics]
               > 1) {
        range_attack(target);
    }
    if (facing != oldFacing) {
        SetupAnimation();
        Turn(true);
    }
    CancelSpellType(ARMY_CANCEL_SPELLS_AFTER_ATTACK);
}

// E:\gamedcs\army.cpp:1629 / 1643; inlined at every Windows use. One hex
// step around the combat ring: a one-hex stack walks its six neighbours
// with +-1 modulo 6, a two-hex stack has eight and they are not in ring
// order, so it goes through the index/order table pair.
DC_ADDRESS(0x045fc0, 0x46)
MAC_ADDRESS(0x04beb0, 0x60)
long army::get_clockwise(long direction) const
{
    if (Is(creatureDoubleWide))
        return g_wideDirectionRingOrder[
            (g_wideDirectionRingIndex[direction] + 1) % 8];
    return (direction + 1) % COMBAT_DIRECTION_COUNT;
}

DC_ADDRESS(0x046008, 0x46)
MAC_ADDRESS(0x04bf10, 0x60)
long army::get_counter_clockwise(long direction) const
{
    if (Is(creatureDoubleWide))
        return g_wideDirectionRingOrder[
            (g_wideDirectionRingIndex[direction] + 7) % 8];
    return (direction + 5) % COMBAT_DIRECTION_COUNT;
}

// THE MASK IS A SKIP MASK, not a hit mask: `test attackMask, 1 << i`
// jumps to the increment when the bit is SET. The two accumulator
// pointers are read-modify-written, never initialised, so the caller
// owns them across however many sweeps a turn makes.
VA(0x00440310, 0x1EB)
DC_ADDRESS(0x046050, 0x150)
MAC_ADDRESS(0x04bf70, 0x1fc)
void army::do_multi_head_attack(unsigned attackMask, int* damage, int* killed,
                                long* fire_damage)
{
    army* firstTarget = NULL;
    int tempDamage;
    int tempKilled;
    unsigned char mixedTypes = 0;
    for (int i = 0; i < COMBAT_DIRECTION_WIDE_LOWER + 1; i++) {
        if (attackMask & (1 << i))
            continue;
        long hex = get_adjacent_hex(i);
        if (!gpCombatManager->ValidHex(hex))
            continue;
        army* target = gpCombatManager->cell[hex].get_army();
        if (!target || target->hitByCreature)
            continue;
        long tempFire = DamageEnemy(target, &tempDamage, &tempKilled, false);
        if (tempFire > 0) {
            target->show_fire_shield = 1;
            *fire_damage += tempFire;
        }
        *damage += tempDamage;
        *killed += tempKilled;
        gpCombatManager->MarkCreatureEffect(target->group,
                                            target->index);
        target->hitByCreature = 1;
        if (!firstTarget || firstTarget->armyType == target->armyType)
            firstTarget = target;
        else
            mixedTypes = 1;
    }
    if (mixedTypes)
        firstTarget = NULL;
    gpCombatManager->damage_message(GetName(), numTroops,
                                    *damage, firstTarget, *killed);
}

// The on-attack debuff roll: does THIS attacker's special land on
// `target`? The switch is over the ATTACKER's creatureType (source
// order = layout order for the jump table), each arm rolls its chance,
// runs SpellCastWorks for the real spells, and parks the landed effect
// in the target's iPostPowSpellToCast for the post-animation pow to
// apply. Returns 1 only for the three incapacitators - blind, stone,
// paralyze - which is what suppresses the retaliation.
// Original public ?check_special_attack@army@@QAA_NPAV1@@Z proves bool.
// The dendroid arm is two add_item calls, the first one guarded: an
// already-bound target returns without re-raising the pending spell or the
// mirror link.
VA(0x00440500, 0x4B4)
DC_ADDRESS(0x0461a0, 0x33e)
MAC_ADDRESS(0x04c16c, 0x440)
bool army::check_special_attack(army* target)
{
    switch (armyType) {
    case eCreatureGhostDragon:
        if (target->Is(creatureAlive) && SRandom(1, 100) <= 20
            && target->numTroops > 0
            && gpCombatManager->SpellCastWorks(eSpellAge,
                                               get_controlling_side(),
                                               target, true, 1))
            target->iPostPowSpellToCast = eSpellAge;
        return false;
    case eCreatureZombie:
        if (target->Is(creatureAlive) && SRandom(1, 100) <= 20
            && target->numTroops > 0
            && gpCombatManager->SpellCastWorks(eSpellDisease,
                                               get_controlling_side(),
                                               target, true, 1))
            target->iPostPowSpellToCast = eSpellDisease;
        return false;
    case eCreatureUnicorn:
    case eCreatureWarUnicorn:
        if (SRandom(1, 100) <= 20 && target->numTroops > 0
            && gpCombatManager->SpellCastWorks(eSpellBlind,
                                               get_controlling_side(),
                                               target, true, 1)) {
            target->iPostPowSpellToCast = eSpellBlind;
            return true;
        }
        return false;
    case eCreatureDendroidGuard:
    case eCreatureDendroidSoldier:
        if (!add_item(target->binders, this))
            return false;
        target->iPostPowSpellToCast = eSpellBind;
        add_item(bound_armies, target);
        return false;
    case eCreatureBlackKnight:
    case eCreatureDreadKnight:
    case eCreatureMummy:
        if (SRandom(1, 100) <= 25 && target->numTroops > 0
            && gpCombatManager->SpellCastWorks(eSpellCurse,
                                               get_controlling_side(),
                                               target, true, 1))
            target->iPostPowSpellToCast = eSpellCurse;
        return false;
    case eCreatureMedusa:
    case eCreatureMedusaQueen:
    case eCreatureBasilisk:
    case eCreatureGreaterBasilisk:
        if (SRandom(1, 100) <= 20 && target->numTroops > 0
            && gpCombatManager->SpellCastWorks(eSpellStone,
                                               get_controlling_side(),
                                               target, true, 1)) {
            target->iPostPowSpellToCast = eSpellStone;
            return true;
        }
        return false;
    case eCreatureRustDragon:
        if (target->numTroops > 0 && target->sMonInfo.defenseSkill > 0)
            target->iPostPowSpellToCast = eSpellAcidBreathDefense;
        return false;
    case eCreatureWyvernMonarch:
        if (target->Is(creatureAlive) && SRandom(1, 100) <= 30
            && target->numTroops > 0
            && gpCombatManager->SpellCastWorks(eSpellPoison,
                                               get_controlling_side(),
                                               target, true, 1))
            target->iPostPowSpellToCast = eSpellPoison;
        return false;
    case eCreatureScorpicore:
        if (SRandom(1, 100) <= 20 && target->numTroops > 0
            && gpCombatManager->SpellCastWorks(eSpellParalyze,
                                               get_controlling_side(),
                                               target, true, 1)) {
            target->iPostPowSpellToCast = eSpellParalyze;
            return true;
        }
        return false;
    }
    return false;
}

// The retaliation a Fire Shield charges the attacker, and the one body
// in this TU that repaints the WHOLE field: every stack the shield
// touched is marked, the effect is played once, and the marks are
// cleared again.
VA(0x004409c0, 0x1F9)
DC_ADDRESS(0x0464e0, 0x178)
MAC_ADDRESS(0x04c5ac, 0x258)
void army::do_fire_shield(long damage)
{
    long side;
    int i;
    army* a;
    gpCombatManager->ResetLimitCreature();
    // Direct side read: DC DoFireShield has no get_owning_side call.
    gpCombatManager->MarkCreatureEffect(group, index);
    for (side = 0; side < 2; side++) {
        a = &gpCombatManager->Armies[side][0];
        for (i = gpCombatManager->numArmies[side]; i-- > 0; a++) {
            if (a->show_fire_shield) {
                gpCombatManager->MarkCreatureEffect(side, a->index);
                a->bShowPowEffect = 1;
            }
        }
    }
    for (side = 0; side < 2; side++) {
        a = &gpCombatManager->Armies[side][0];
        for (i = gpCombatManager->numArmies[side]; i-- > 0; a++)
            a->show_fire_shield = 0;
    }
    int killed = Damage(damage);
    SAMPLE2 sample;
    if (!gpCombatManager->IsQuickCombat())
        sample = LoadPlaySample(akSpellTraits[eSpellFireShield].m_sample);
    gpCombatManager->PowEffect(eSpellEffectFireShield, 0);
    gpCombatManager->damage_message(akSpellTraits[eSpellFireShield].m_name, 1,
                                    damage, this, killed);
    if (!gpCombatManager->IsQuickCombat())
        WaitEndSample(sample, -1);
}

// E:\gamedcs\army.cpp:1896
// The blow has landed; now the attacker's aftermath, one arm per
// special: the Vampire Lord drains min(damage, victim life, missing
// life) back into its own stack and resurrects a Lord per full
// hit-point block; the Mighty Gorgon death-stares up to
// (numTroops+9)/10 victims dead at 10% a head; the Thunderbird lands
// a 20% Lightning Bolt at 10 damage a bird; the Serpent/Dragon Fly
// dispels (the Dragon Fly adding advanced Weakness); and the Rust
// Dragon's 20% acid breath burns half a damage roll per head. Every
// arm reads the bytes' own quick-combat asymmetries faithfully -
// the Gorgon and Rust Dragon copy UNINITIALIZED SAMPLE2 slots on the
// quick path (guarded again before WaitEndSample), and the Rust arm
// constructs a std::string it never uses (its dtor constant-folds
// away over the known-null _Ptr; only the EH state betrays it).
VA(0x00440bc0, 0xA41)
DC_ADDRESS(0x046658, 0x592)
MAC_ADDRESS(0x04c804, 0xa84)  // anchor-global
void army::do_post_attack(army* target, int iDamage, int iKilled,
                          int total_life)
{
    switch (armyType) {
    case eCreatureVampireLord:
        if (target->Is(creatureAlive)) {
            long deadVampires = 0;
            long missingTroops = origNumTroops - numTroops;
            long damageRecovered = min(iDamage, total_life);
            damageRecovered = min(damageRecovered,
                sMonInfo.hitPoints * missingTroops + residualDamage);
            residualDamage -= damageRecovered;
            if (residualDamage < 0) {
                deadVampires =
                    (sMonInfo.hitPoints - residualDamage - 1) / sMonInfo.hitPoints;
                residualDamage += sMonInfo.hitPoints * deadVampires;
                numTroops += deadVampires;
            }
            if (damageRecovered > 0) {
                std::string text;
                const char* targetName =
                    target->GetName(target->numTroops + iKilled);
                if (numTroops - deadVampires == 1)
                    text = format_string(GameText->GetText(GENERAL_TEXT_LIFE_DRAIN_ONE_FORMAT),
                                         GetName(numTroops - deadVampires),
                                         damageRecovered, targetName);
                else
                    text = format_string(GameText->GetText(GENERAL_TEXT_LIFE_DRAIN_MANY_FORMAT),
                                         GetName(numTroops - deadVampires),
                                         damageRecovered, targetName);
                if (deadVampires > 0) {
                    if (deadVampires == 1)
                        text += GameText->GetText(GENERAL_TEXT_LIFE_DRAIN_RAISE_ONE_SUFFIX);
                    else
                        text += format_string(GameText->GetText(GENERAL_TEXT_LIFE_DRAIN_RAISE_MANY_SUFFIX_FORMAT),
                                              deadVampires);
                }
                if (!gpCombatManager->IsQuickCombat()) {
                    gpCombatManager->mainWindow->combat_message(
                        text.c_str(), true, false);
                    SAMPLE2 sample = LoadPlaySample(
                        DATA_COMPGEN(0x00660a40, drainLifeSampleName,
                                     "DrainLif.wav"));
                    gpCombatManager->SpellEffect(eSpellEffectDrainLife, this, 100, false);
                    WaitEndSample(sample, -1);
                }
            }
        }
        break;

    case eCreatureMightyGorgon: {
        int stares = 0;
        if (target->Is(creatureAlive)) {
            for (long i = 0; i < numTroops; i++) {
                if (Random(1, 100) <= 10)
                    stares++;
            }
            long dead = min(stares, target->numTroops);
            dead = min(dead, (numTroops + 9) / 10);
            if (dead > 0) {
                long damage =
                    target->sMonInfo.hitPoints * dead - target->residualDamage;
                std::string text;
                if (dead == 1)
                    text = format_string(GameText->GetText(GENERAL_TEXT_DEATH_STARE_ONE_FORMAT),
                                         target->GetName(dead),
                                         GetName());
                else
                    text = format_string(GameText->GetText(GENERAL_TEXT_DEATH_STARE_MANY_FORMAT),
                                         dead,
                                         target->GetName(dead),
                                         GetName());
                SAMPLE2 sample;
                if (!gpCombatManager->IsQuickCombat()) {
                    gpCombatManager->mainWindow->combat_message(
                        text.c_str(), true, false);
                    sample = LoadPlaySample(
                        akSpellTraits[eSpellDeathStare].m_sample);
                    gpCombatManager->SpellEffect(eSpellEffectDeathStare, target, 100, false);
                }
                target->Damage(damage);
                gpCombatManager->PowEffect(eSpellEffectNone, 1);
                if (!gpCombatManager->IsQuickCombat())
                    WaitEndSample(sample, -1);
            }
        }
        break;
    }

    case eCreatureThunderbird:
        if (target->numTroops > 0 && SRandom(1, 100) <= 20) {
            if (gpCombatManager->SpellCastWorks(eSpellLightningBolt,
                                                get_controlling_side(),
                                                target, true, 1)) {
                long damage = numTroops * 10;
                damage = gpCombatManager->ModifySpellDamage(
                    damage, eSpellLightningBolt, NULL, NULL, target, 0);
                if (damage > 0) {
                    std::string text;
                    SAMPLE2 sample;
                    if (!gpCombatManager->IsQuickCombat()) {
                        text = format_string(
                            GameText->GetText(GENERAL_TEXT_LIGHTNING_STRIKE_FORMAT),
                            target->GetName());
                        gpCombatManager->mainWindow->combat_message(
                            text.c_str(), true, false);
                        sample = LoadPlaySample(
                            DATA_COMPGEN(0x00660a30,
                                         lightningBoltSampleName,
                                         "LightBlt.wav"));
                        gpCombatManager->SpellEffect(eSpellEffectLightning_Bolt, target, 10, false);
                    }
                    long killed = target->Damage(damage);
                    gpCombatManager->damage_message(
                        akSpellTraits[eSpellLightningBolt].m_name, 1,
                        damage, target, killed);
                    target->bShowPowEffect = 1;
                    gpCombatManager->PowEffect(eSpellEffectLightning_Dust, 1);
                    if (!gpCombatManager->IsQuickCombat())
                        WaitEndSample(sample, -1);
                }
            }
        }
        break;

    case eCreatureSerpentFly:
    case eCreatureDragonFly:
        if (target->numTroops > 0) {
            if (gpCombatManager->SpellCastWorks(eSpellDispelHelpful,
                                                get_controlling_side(),
                                                target, true, 1))
                gpCombatManager->CastSpell(eSpellDispelHelpful,
                                           target->gridIndex, 1, -1, eMasteryNone,
                                           3);
            if (armyType == eCreatureDragonFly
                && target->spellInfluence[eSpellWeakness] == 0) {
                if (gpCombatManager->SpellCastWorks(
                        eSpellWeakness, get_controlling_side(), target,
                        true, 1))
                    gpCombatManager->CastSpell(eSpellWeakness,
                                               target->gridIndex, 1, -1,
                                               eMasteryAdvanced, 3);
            }
        }
        break;

    case eCreatureRustDragon:
        if (target->numTroops > 0 && SRandom(1, 100) <= 20) {
            long damage = SRandom(sMonInfo.damageLowBound, sMonInfo.damageHighBound) * numTroops / 2;
            if (damage > 0) {
                std::string text;
                SAMPLE2 sample;
                if (!gpCombatManager->IsQuickCombat())
                    sample = LoadPlaySample(
                        akSpellTraits[eSpellAcidBreathDefense]
                            .m_sample);
                long killed = target->Damage(damage);
                gpCombatManager->damage_message(
                    akSpellTraits[eSpellAcidBreathDefense].m_name, 1,
                    damage, target, killed);
                if (!gpCombatManager->IsQuickCombat()) {
                    gpCombatManager->SpellEffect(eSpellEffectAcidBreath, target,
                                                 100, false);
                    WaitEndSample(sample, -1);
                }
                gpCombatManager->PowEffect(eSpellEffectNone, 1);
            }
        }
        break;
    }
}

// Queue this stack for the next combat redraw. No native counterpart:
// DC do_attack calls MarkCreatureEffect directly and Mac expands the
// marking at each doAttack site. Retail doAttack's three marking sequences
// fit one expanded helper per site; the slot copy follows
// combatManager::CheckChangeHighlighter's marking.
void army::markForEffect()
{
    int slot = index;
    gpCombatManager->MarkCreatureEffect(get_owning_side(), slot);
}

// E:\gamedcs\army.cpp:2044
// One swing, fully resolved: mark who gets hit (the hydra's whole
// adjacency mask - widened by the Cerberus's two ring neighbours - or
// the struck stack plus the dragon's-breath cell behind it), roll the
// luck bonus, deal and apply the damage, pick the attack frame row
// from the direction, run the on-attack special, print the damage
// line and hand the kill accounting to do_post_attack. Returns 1 when
// the blow incapacitated the defender (the special's own answer, or a
// fresh full blind).
//
// Dreamcast records the three MarkCreatureEffect source calls; the
// canonical helper expands through markForEffect at each retail site.
// Mac 0x4d3e8 expands the same owning-side accessor for this stack as for
// the target and the stack behind it.
//
// Original public ?do_attack@army@@AAA_NPAV1@H@Z proves this overload is
// private and returns bool. The direction overload is the public entry;
// all calls to the single-swing helper remain inside army. Mac forwards
// CheckSpecialAttack's byte result, replacing it with true for fresh blind.
// Mac 0x4d3e8, 0x4d488 and 0x4d4e4 load the same full-width side
// returned by get_owning_side at each marking site. Residual: the EDI/EBX
// reload order after the hydra call.
// 2026-11-28: that reload is period-64 handle state, not this body. The
// unit's only offset-sensitive row is this one (compile-m: retail at top
// offsets 28, 36..44, 48..51, 58, 59). Typedefs placed just above CheckLuck,
// which move only its "goodluck.82m" literal, give 100% at +28, +41..44,
// +58 and +59. The source was exact until 9dad4ba60 added the inferred
// ScenarioStruct::getStartOptionPlayer to the game.h chain; removing that
// accessor alone restores 100%, as does removing getDifficulty and
// TQuestGuard::getQuest together. Replacing markForEffect with direct
// MarkCreatureEffect calls scores 99.92.
VA(0x00441610, 0x6A0)
DC_ADDRESS(0x046bec, 0x3c2)
MAC_ADDRESS(0x04d288, 0x638)  // corroborates
bool army::do_attack(army* armyToAttack, int direction)
{
    unsigned attackMask;
    army* behind = NULL;
    gpCombatManager->ResetHitByCreature();
    if (Is(creatureMultiHeaded)) {
        if (spellInfluence[eSpellBerserk])
            attackMask = GetAttackMask(gridIndex, 2, -1);
        else
            attackMask = GetAttackMask(gridIndex, 1, -1);
        if (armyType == eCreatureCerberus) {
            unsigned mask = 0xff;
            mask &= ~(1u << direction);
            mask &= ~(1u << get_counter_clockwise(direction));
            mask &= ~(1u << get_clockwise(direction));
            attackMask |= mask;
        }
    } else {
        armyToAttack->hitByCreature = 1;
        if (Is(creatureHasExtendedAttack)) {
            int adjacentHex = get_adjacent_hex(direction);
            long behindHex = GetAdjacentCellIndex(adjacentHex, direction);
            if (gpCombatManager->ValidHex(behindHex)) {
                behind = gpCombatManager->cell[behindHex].get_army();
                if (behind) {
                    if (behind->hitByCreature)
                        behind = NULL;
                    else
                        behind->hitByCreature = 1;
                }
            }
        }
    }
    gpCombatManager->ResetLimitCreature();
    markForEffect();
    CheckLuck();
    int damage = 0;
    int killed = 0;
    int nextDamage = 0;
    int nextKilled = 0;
    long fireDamage = 0;
    long totalLife = 0;
    if (Is(creatureMultiHeaded)) {
        do_multi_head_attack(attackMask, &damage, &killed,
                             &fireDamage);
    } else {
        armyToAttack->markForEffect();
        if (behind)
            behind->markForEffect();
        totalLife = armyToAttack->get_total_hit_points(false);
        fireDamage = DamageEnemy(armyToAttack, &damage, &killed, false);
        if (fireDamage > 0)
            armyToAttack->show_fire_shield = 1;
        if (behind)
            DamageEnemy(behind, &nextDamage, &nextKilled, false);
    }
    gpCombatManager->ComputeMaxExtent();
    bShowAttackFrames = 1;
    if (armyType != eCreatureHydra && armyType != eCreatureChaosHydra
        && !gpCombatManager->IsQuickCombat()) {
        if (direction == COMBAT_DIRECTION_WIDE_UPPER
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
            if (behind && stdIcon->IsValidSeq(cs_special_r)) {
                iShowAttackFrameType = cs_special_r;
            } else if (armyType == eCreatureBallista) {
                iShowAttackFrameType = cs_range_r;
            } else {
                iShowAttackFrameType = cs_attack_r;
            }
        } else {
            if (behind && stdIcon->IsValidSeq(cs_special_dr))
                iShowAttackFrameType = cs_special_dr;
            else if (armyType == eCreatureBallista)
                iShowAttackFrameType = cs_range_dr;
            else
                iShowAttackFrameType = cs_attack_dr;
        }
    } else {
        iShowAttackFrameType = cs_attack_r;
    }
    bool special = check_special_attack(armyToAttack);
    gpCombatManager->PowEffect(eSpellEffectNone, 0);
    if (!Is(creatureMultiHeaded)) {
        if (behind && behind->armyType != armyToAttack->armyType)
            gpCombatManager->damage_message(
                GetName(), numTroops,
                damage + nextDamage, NULL, killed + nextKilled);
        else
            gpCombatManager->damage_message(
                GetName(), numTroops, damage, armyToAttack, killed);
    }
    do_post_attack(armyToAttack, damage, killed, totalLife);
    if (fireDamage > 0)
        do_fire_shield(fireDamage);
    if (armyToAttack->residualBlindness && armyToAttack->blindFactor == 0.0)
        return true;
    else
        return special;
}

// The whole melee exchange in one direction: turn the defender to face
// the blow, land it, let the defender retaliate, take a second swing if
// this stack has one, and put both facings back.
VA(0x00441cb0, 0x2BE)
DC_ADDRESS(0x046fb0, 0x2c0)
MAC_ADDRESS(0x04d8c0, 0x36c)
void army::do_attack(int direction)
{
    iDrawPriority = 6;
    int hex = get_adjacent_hex(direction);
    if (!gpCombatManager->ValidHex(hex))
        return;
    army* armyToAttack = gpCombatManager->cell[hex].get_army();
    if (!armyToAttack)
        return;
    int savedArmyToAttackFacing = armyToAttack->facing;
    int counterDirection = armyToAttack->get_attack_direction(this);
    if (armyToAttack->NeedToTurn(counterDirection)) {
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
        armyToAttack->residualBlindness = 1;
    if (armyToAttack->spellInfluence[eSpellParalyze])
        armyToAttack->residualParalyze = 1;
    bool killed = do_attack(armyToAttack, direction);
    joustBonus = 0;
    if (armyToAttack->numTroops > 0
        && armyToAttack->can_retaliate(*this) && !killed) {
        GameTime::Delay(static_cast<int>(
            combatManager::CombatSpeedMod[gConfig.iCombatSpeed] * 150.0f));
        gpCombatManager->currControl = 1 - gpCombatManager->currControl;
        armyToAttack->do_attack(this, counterDirection);
        gpCombatManager->currControl = 1 - gpCombatManager->currControl;
        armyToAttack->retaliationCount--;
    }
    armyToAttack->residualBlindness = 0;
    armyToAttack->residualParalyze = 0;
    if (Is(creatureTwoAttacks) && armyToAttack->numTroops > 0 && !Is(creatureShootingArmy)
        && !IsIncapacitated() && numTroops > 0) {
        GameTime::Delay(static_cast<int>(
            combatManager::CombatSpeedMod[gConfig.iCombatSpeed] * 150.0f));
        do_attack(armyToAttack, direction);
    }
    if (!armyToAttack->Is(creatureImmobilized)) {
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
    groupToAttack = -1;
}

// The arrow-tower guard in front of the combat manager's landmine /
// fire-wall worker (0x46a570). Two things worth recording.
// Original ?check_obstacle_attacks@army@@QAA_N_N@Z proves both
// boolean domains; Complete delegates the older inline operation.
VA(0x00441f70, 0x26)
DC_ADDRESS(0x047270, 0x84)
MAC_ADDRESS(0x04dc2c, 0x44)
bool army::check_obstacle_attacks(bool is_walking)
{
    if (armyType == eCreatureArrowTower)
        return false;
    return gpCombatManager->checkObstacleAttacks(this, is_walking);
}

// E:\gamedcs\army.cpp:2386
// The whole walk: path to the destination, tear the stack out of the
// aura and bind graphs, then step the path cell by cell - lowering the
// drawbridge when the next cell asks for it, stopping dead (result 0)
// on a moat-slowed cell or a hidden trap it reveals, charging up the
// Champion's joustBonus with the step count - and re-wire auras and
// facing at the end.
// DC names/types: save_facing (int), direction and both next_cell locals
// (const int). Stopping happens before revealing the obstacle (DC 2459
// before GetObstacle:2461, likewise 2481/2483).
// CancelSpellType(AFTER_MOVE) currently cancels nothing; Mac retains the
// call (0:0x4dfd0).
VA(0x00441fa0, 0x461)
DC_ADDRESS(0x0472f4, 0x2f8)
MAC_ADDRESS(0x04dc70, 0x3a4)  // anchor-global
bool army::WalkTo(int destIndex, bool restore_facing)
{
    groupToAttack = indexToAttack = -1;
    if (!FindPath(destIndex, GetSpeed(), 0, 0))
        return false;
    int saveFacing = facing;
    remove_aura();
    remove_binding();
    bool succeeded = true;
    long stop;
    if (!gpCombatManager->InPlacementPhase) {
        stop = gpSearchArray->get_path_steps() - GetSpeed();
        if (stop < 0)
            stop = 0;
    } else {
        stop = 0;
    }
    long last = gpSearchArray->get_path_steps() - 1;
    bool initialWalk = true;
    IsMoving = 1;
    joustBonus = last - stop + 1;
    for (long i = last; i >= stop; i--) {
        const int direction = gpSearchArray->get_step(i);
        const int nextCell = GetAdjacentCellIndex(gridIndex, direction);
        if (gpCombatManager->should_lower_door(this, nextCell)) {
            if (!initialWalk) {
                EndWalk();
                currFrameType = cs_wait;
                currFrameIndex = 0;
                gpCombatManager->DrawFrame(true, false, false, 0, true, false);
            }
            gpCombatManager->LowerDoor();
            gpCombatManager->Extent = heroWindowManager::NullLimits;
            initialWalk = true;
        }
        if (gpSearchArray->is_moat(static_cast<short>(nextCell))) {
            stop = i;
            succeeded = false;
        } else if (gpCombatManager->cell[nextCell].attributes & hexcell::IS_QUICKSAND) {
            stop = i;
            succeeded = false;
            gpCombatManager->GetObstacle(
                gpCombatManager->cell[nextCell].obstacleIndex)
                .is_visible = 1;
        }
        if (Is(creatureDoubleWide)) {
            const int nextCell = GetAdjacentCellIndex(gridIndex, direction)
                                 + OffsetToFront(-1);
            if (gpSearchArray
                    ->is_moat(static_cast<short>(nextCell))) {
                stop = i;
                succeeded = false;
            } else if (gpCombatManager->cell[nextCell].attributes & hexcell::IS_QUICKSAND) {
                stop = i;
                succeeded = false;
                gpCombatManager->GetObstacle(
                    gpCombatManager->cell[nextCell].obstacleIndex)
                    .is_visible = 1;
            }
        }
        Walk(gpSearchArray->get_step(i), i == stop, initialWalk);
        initialWalk = false;
        check_obstacle_attacks(i != stop);
        if (numTroops <= 0) {
            succeeded = false;
            break;
        }
    }
    if (numTroops > 0) {
        if (facing != saveFacing && restore_facing)
            Turn(true);
        add_aura();
        currFrameType = cs_wait;
        currFrameIndex = 0;
    }
    IsMoving = 0;
    CancelSpellType(ARMY_CANCEL_SPELLS_AFTER_MOVE);
    gpCombatManager->DrawFrame(true, false, false, 0, true, false);
    gpCombatManager->TestRaiseDoor();
    return succeeded;
}

// E:\gamedcs\army.cpp:2528
// Dreamcast line 2535 tests get_controller and line 2536 is that test's
// unbraced return: its scope pair closes before the luck load, which sits at
// function level ahead of the roll's own scope. The load stays in r11 across
// the SRandom call and feeds min afterwards, so luck is a local copy rather
// than a second member read. Lines 2537..2541 carry no row for the copy or
// the combined condition; luckStatus = 1 follows at 2542.
DC_ADDRESS(0x0475ec, 0xa4)
MAC_ADDRESS(0x04e014, 0x160)
inline void army::CheckLuck()
{
    iLuckStatus = 0;
    if (!get_controller())
        return;
    int luck = iLuck;
    // Mac 0x4e084 calls SRandom; Windows folds its body with random.
    if (luck > 0 && SRandom(1, 24) <= min(luck, 3)) {
        iLuckStatus = 1;
        if (!gpCombatManager->IsQuickCombat()) {
            launch_sample(DATA_COMPGEN(0x00660a20, goodLuckSampleName,
                                       "goodluck.82m"),
                          -1, 3);
            sprintf(gText, GameText->GetText(GENERAL_TEXT_GOOD_LUCK_FORMAT), GetName());
            gpCombatManager->mainWindow->combat_message(gText, true, false);
            gpCombatManager->SpellEffect(
                eSpellEffectFortune, this, 100, false);
        }
    }
}

// Original DC ?get_adjusted_attack@army@@QBAJPBV1@_N@Z proves bool
// rangedAttack, matching the predicate parameter used by the modifier leaf.
VA(0x00442410, 0x13B)
DC_ADDRESS(0x047690, 0x128)
MAC_ADDRESS(0x04e174, 0x160)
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
            attack += 8;
            if (get_controller()) {
                hero* castingHero = get_controller();
                attack += castingHero->GetHeroSpellBonus(eSpellSlayer, sMonInfo.level, 8);
            }
        }
    }
    if (spellInfluence[eSpellFrenzy])
        return static_cast<long>(
            get_adjusted_defense(enemy, false) * frenzyAdjust + attack);
    return attack;
}

// DC2624/2626 separates the adjusted call from the base-skill subtraction.
// Original DC ?get_attack_modifier@army@@QBAJPBV1@_N@Z proves the same
// bool contract as get_adjusted_attack; preserve the call and named result.
VA(0x00442550, 0x35)
DC_ADDRESS(0x0477b8, 0x30)
MAC_ADDRESS(0x04e2d4, 0x48)
long army::get_attack_modifier(const army* enemy,
                               bool ranged_attack) const
{
    long adjusted = get_adjusted_attack(enemy, ranged_attack);
    return adjusted - akCreatureTypeTraits[armyType].attackSkill;
}

// Original public ?get_adjusted_defense@army@@QBAJPBV1@_N@Z proves the
// Frenzy flag bool.
VA(0x00442590, 0xC2)
DC_ADDRESS(0x0477e8, 0xde)
MAC_ADDRESS(0x04e31c, 0x17c)
long army::get_adjusted_defense(const army* enemy,
                                bool frenzy_included) const
{
    if (frenzy_included && spellInfluence[eSpellFrenzy])
        return 0;
    long defense = sMonInfo.defenseSkill;
    if (enemy) {
        if (enemy->armyType == eCreatureBehemoth)
            defense = static_cast<long>(defense - defense * 0.4f);
        else if (enemy->armyType == eCreatureAncientBehemoth)
            defense = static_cast<long>(defense - defense * 0.8f);
    }
    if (gpCombatManager->bMoatOn) {
        int secondHex;
        if (Is(creatureDoubleWide))
            secondHex = gridIndex + OffsetToFront(-1);
        else
            secondHex = -1;
        if (gpCombatManager->IsInMoat(gridIndex, NULL)
            || gpCombatManager->IsInMoat(secondHex, NULL))
            defense -= 3;
    }
    return defense;
}

VA(0x00442660, 0x29)
DC_ADDRESS(0x0478c8, 0x32)
MAC_ADDRESS(0x04e498, 0x50)
long army::get_defense_modifier() const
{
    long adjusted = get_adjusted_defense(NULL, true);
    return adjusted - akCreatureTypeTraits[armyType].defenseSkill;
}

// E:\gamedcs\army.cpp:2680: the recovered base modifier returns 1.0.
// Complete's full damage-reduction operation starts from the same baseline.
DC_ADDRESS(0x0478fc, 0x8)
inline double army::get_defense_damage_modifier(
    unsigned char ranged_attack) const
{
    return 1.0;
}

// The controller/owner pair; they differ by exactly the hypnotize flip.
VA(0x00442690, 0x39)
DC_ADDRESS(0x047904, 0x1e)
MAC_ADDRESS(0x04e4e8, 0x34)
hero* army::get_controller() const
{
    return gpCombatManager->Heroes[get_controlling_side()];
}

VA(0x004426d0, 0x14)
DC_ADDRESS(0x047924, 0x1e)
MAC_ADDRESS(0x04e51c, 0x1c)
hero* army::get_owner() const
{
    return gpCombatManager->Heroes[get_owning_side()];
}

// E:\gamedcs\army.cpp:2708
DC_ADDRESS(0x047944, 0xd0)
MAC_ADDRESS(0x04e538, 0xe4)
unsigned char is_natural_enemy(TCreatureType attacker, TCreatureType defender)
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
    case eCreatureEfreeti:
    case eCreatureEfreetSultan:
        return defender == eCreatureGenie
               || defender == eCreatureMasterGenie;
    case eCreatureGenie:
    case eCreatureMasterGenie:
        return defender == eCreatureEfreeti
               || defender == eCreatureEfreetSultan;
    case eCreatureBlackDragon:
        return defender == eCreatureTitan;
    case eCreatureTitan:
        return defender == eCreatureBlackDragon;
    }
    return 0;
}

VA(0x004426f0, 0x8B)
DC_ADDRESS(0x047a14, 0xe4)
MAC_ADDRESS(0x04e61c, 0xd8)
double army::get_average_damage() const
{
    if (spellInfluence[eSpellBless])
        return blessFactor + sMonInfo.damageHighBound;
    if (spellInfluence[eSpellCurse])
        return cppMax(sMonInfo.damageLowBound - curseFactor, 1);
    return (sMonInfo.damageHighBound + sMonInfo.damageLowBound) / 2.0;
}

// Original DC public ?get_average_damage@army@@QBAJABV1@_NJ1J@Z proves
// const army& and both bool flags.
VA(0x00442780, 0x100)
DC_ADDRESS(0x047af8, 0xd2)
MAC_ADDRESS(0x04e6f4, 0xdc)
long army::get_average_damage(const army& enemy, bool ranged_attack, long amount, bool limit_damage, long distance) const
{
    double average = get_average_damage();
    long damage = adjust_damage(const_cast<army*>(&enemy),
                                static_cast<long>(amount * average),
                                ranged_attack, true, distance, NULL);
    long totalLife = enemy.get_total_hit_points(false);
    if (damage < 1)
        damage = 1;
    if (ranged_attack && Is(creatureTwoAttacks))
        damage += damage;
    if (limit_damage && damage > totalLife)
        damage = totalLife;
    return damage;
}

// Original ?is_enemy@army@@QBA_NPBV1@@Z proves the bool result.
VA(0x00442880, 0x68)
DC_ADDRESS(0x047bcc, 0x38)
MAC_ADDRESS(0x04e7d0, 0x70)
bool army::is_enemy(const army* arg) const
{
    if (!arg)
        return false;
    if (this == arg)
        return false;
    if (!spellInfluence[eSpellBerserk] && !arg->spellInfluence[eSpellBerserk])
        return get_controlling_side() != arg->get_owning_side();
    return true;
}

// DC public ?can_shoot@army@@QBA_NPBV1@@Z proves a native bool result. DC
// line 2797 is a combined predicate; Complete adds the controller artifact
// exemption before adjacency.
VA(0x004428f0, 0xF6)
DC_ADDRESS(0x047c04, 0x6e)
MAC_ADDRESS(0x04e840, 0x118)
bool army::can_shoot(const army* excluded) const
{
    if (armyType == eCreatureBallista
        || armyType == eCreatureArrowTower)
        return true;
    if (!Is(creatureShootingArmy) || sMonInfo.numShots <= 0)
        return false;
    hero* controller = get_controller();
    return ((controller
             && controller->IsWieldingArtifact(eArtifactBowOfTheSharpshooter))
            || !enemy_is_adjacent(excluded))
           && (spellInfluence[eSpellForgetfulness] == 0 || forgetfulness_level < 2);
}

// Original ?enemy_is_adjacent@army@@QBA_NPBV1@@Z proves the bool result.
VA(0x004429f0, 0x5C)
DC_ADDRESS(0x047c74, 0x80)
MAC_ADDRESS(0x04e958, 0x94)
bool army::enemy_is_adjacent(const army* excluded) const
{
    if (gpCombatManager->enemy_is_adjacent(this, gridIndex, excluded))
        return true;
    if (Is(creatureDoubleWide))
        return gpCombatManager->enemy_is_adjacent(
            this, get_second_grid_index(), excluded);
    return false;
}

// The Artillery multipliers get_unit_combat_value's ballista arm
// indexes by the controller's skill level, at .rdata 0x63b7f0 -
// {1.0, 1.5, 1.5, 2.0} read from the hash-verified image. Name is a
// source-facing invention; no roster row reaches the table.
DATA(0x0063b7f0)
static const double skill_value[4] = { 1.0, 1.5, 1.5, 2.0 };

// E:\gamedcs\army.cpp:2820
// Dreamcast recovers the source boundaries: attack/defense modifiers,
// defense-damage adjustment, can_shoot(0), three independent controller
// reads, get_average_damage, and two get_total_hit_points(0) calls.
// The side-mass exclusion mask is 0x600040: siege, immobilized and summoned
// armies.
// Original DC public ?get_unit_combat_value@army@@QBANJJ_NPBV1@@Z.
VA(0x00442a50, 0x410)
DC_ADDRESS(0x047cf4, 0x472)
MAC_ADDRESS(0x04e9ec, 0x30c)  // anchor-global
double army::get_unit_combat_value(long lowest_attack, long lowest_defense,
                                   bool ranged,
                                   const army* excluded) const
{
    long attackDiff = get_attack_modifier(NULL, ranged) - lowest_attack;
    long defenseDiff = get_defense_modifier() - lowest_defense;
    double defense = ComputeDefenderDamageReduction(ranged);
    defense = (defenseDiff * 0.05 + 1.0) * defense;
    if (ranged && !can_shoot(NULL))
        ranged = false;
    double attack = attackDiff * 0.05 + 1.0;
    if (!ranged && Is(creatureShootingArmy))
        attack = attack * 0.5;
    if (armyType == eCreatureBallista) {
        if (get_controller()) {
            if (get_controller()
                    ->get_secondary_skill(eSecSkillBattlefieldBallistics) > 1)
                attack = attack + attack;
            attack =
                attack
                * skill_value[get_controller()->get_secondary_skill(
                    eSecSkillBattlefieldBallistics)];
        }
    }
    if (spellInfluence[eSpellBless] || spellInfluence[eSpellCurse]) {
        long damageRange = sMonInfo.damageLowBound + sMonInfo.damageHighBound;
        double baseAverage = damageRange / 2.0;
        double averageDamage = get_average_damage();
        attack = averageDamage / baseAverage * attack;
    }
    if (ranged && Is(creatureTwoAttacks))
        attack = attack + attack;
    double result = sqrt(attack * defense)
                    * akCreatureTypeTraits[armyType].baseFightValue;
    if (Is(creatureSiegeWeapon | creatureSummoned)) {
        long total = get_total_hit_points(false);
        long sum = 0;
        army* stack = gpCombatManager->Armies[group];
        for (long i = 0; i < gpCombatManager->numArmies[group];
             i++, stack++) {
            if (!stack->Is(creatureSiegeWeapon | creatureImmobilized | creatureSummoned)) {
                sum += stack->get_total_hit_points(false);
            }
        }
        if (total == 0)
            result = 0.1;
        else
            result = sum * result / (total + sum);
    }
    return result;
}

// The two tails are the same product seen two ways: a stack whose
// creature bit 23 is set is priced by raw count, everyone else by the
// EFFECTIVE count `(hitPoints * numTroops - topCreatureDamage) /
// hitPoints`, which folds the wounded top creature back in as a
// fraction. Both quotients divide the per-unit value, so the division
// is written last in both arms.
VA(0x00442e60, 0x169)
DC_ADDRESS(0x048168, 0x186)
MAC_ADDRESS(0x04ecf8, 0x12c)
long army::get_total_combat_value(long lowest_attack, long lowest_defense) const
{
    if (numTroops <= 0)
        return 0;
    bool ranged = can_shoot(NULL);
    double value = get_unit_combat_value(lowest_attack, lowest_defense,
                                         ranged, NULL);
    if (Is(creatureClone))
        return static_cast<long>(numTroops * value / 5.0);
    return static_cast<long>(get_total_hit_points(false)
                             * value / sMonInfo.hitPoints);
}

// Original DC public ?get_loss_combat_value@army@@QBAJJJ_NJ0@Z proves
// both flags bool, with 0 backreferencing _N.
VA(0x00442fd0, 0xA9)
DC_ADDRESS(0x0482f0, 0x164)
MAC_ADDRESS(0x04ee24, 0x114)
long army::get_loss_combat_value(long lowest_attack, long lowest_defense,
                                 bool ranged, long damage,
                                 bool kills_only) const
{
    double value = get_unit_combat_value(lowest_attack, lowest_defense,
                                         ranged, NULL);
    if (Is(creatureClone))
        return static_cast<long>(numTroops * value / 5.0);
    if (kills_only)
        value = 1000.0;
    long lost = 0;
    if (damage % sMonInfo.hitPoints + residualDamage >= sMonInfo.hitPoints)
        lost = residualDamage;
    return static_cast<long>((lost + damage) * value / sMonInfo.hitPoints);
}

// Original DC public ?get_total_hit_points@army@@QBAJ_N@Z.
VA(0x00443080, 0x50)
DC_ADDRESS(0x048454, 0x4c)
MAC_ADDRESS(0x04ef38, 0x68)
long army::get_total_hit_points(bool simulated) const
{
    long total;
    if (Is(creatureClone))
        total = 1;
    else
        total = sMonInfo.hitPoints * numTroops - residualDamage;
    if (simulated)
        total = max(total - AI_expected_damage, 0);
    return total;
}

VA(0x004430d0, 0x56)
DC_ADDRESS(0x0484a0, 0x2e)
MAC_ADDRESS(0x04efa0, 0x5c)
void army::set_AI_expected_damage(long arg)
{
    AI_expected_damage = min(arg, get_total_hit_points(false));
}

VA(0x00443130, 0x25)
DC_ADDRESS(0x0484d0, 0x54)
MAC_ADDRESS(0x04effc, 0x30)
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
int army::ComputeBaseDamage(unsigned char simulate_only) const
{
    int num;
    if (spellInfluence[eSpellForgetfulness] > 0 && Is(creatureShootingArmy))
        num = cppMax(numTroops / 2, 1);
    else
        num = numTroops;

    int low;
    int high;
    if (armyType == eCreatureBallista) {
        const hero* shooter = get_controller();
        low = (shooter->GetPrimarySkill(ePriSkillAttack) + 1) * sMonInfo.damageLowBound;
        high = (shooter->GetPrimarySkill(ePriSkillAttack) + 1) * sMonInfo.damageHighBound;
    } else {
        low = sMonInfo.damageLowBound;
        high = sMonInfo.damageHighBound;
    }

    int damage;
    if (spellInfluence[eSpellBless]) {
        damage = (high + blessFactor) * num;
    } else if (spellInfluence[eSpellCurse]) {
        damage = cppMax(low - curseFactor, 1) * num;
    } else if (simulate_only) {
        damage = (low + high) * num / 2;
    } else {
        int total = 0;
        if (num > 10) {
            for (int i = 0; i < 10; i++)
                total += SRandom(low, high);
            damage = total * num / 10;
        } else {
            for (int i = 0; i < num; i++)
                total += SRandom(low, high);
            damage = total;
        }
    }
    return damage;
}

// Complete separates the numeric damage bonus from the combat message and sound
// so estimated-damage calculations can reuse it. Dreamcast combines these paths.
VA(0x00443320, 0x514)
MAC_ADDRESS(0x04f230, 0x530)
int army::computeAttackerBonus(int baseDamage, bool isShooting,
                                 army* defender, bool announce,
                                 long distance) const
{
    int bonus = 0;
    if ((armyType == eCreatureCavalier
         || armyType == eCreatureChampion)
        && defender->armyType != eCreaturePikeman
        && defender->armyType != eCreatureHalberdier) {
        bonus = static_cast<long>(static_cast<double>(baseDamage)
                                  * distance * 0.05);
    }
    if (iLuckStatus > 0)
        bonus += baseDamage;

    long attack = get_adjusted_attack(defender, isShooting);
    long defense = defender->get_adjusted_defense(this, true);
    if (attack >= defense) {
        double factor = (attack - defense) * 0.05;
        if (factor > 3.0)
            factor = 3.0;
        bonus = static_cast<long>(baseDamage * factor + bonus);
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

        unsigned char hates =
            is_natural_enemy(armyType, defender->armyType);
        if (hates) {
            bonus += baseDamage / 2;
            if (announce) {
                if (!gpCombatManager->IsQuickCombat()) {
                    std::string text;
                    if (numTroops == 1)
                        text = format_string(
                            GameText->GetText(GENERAL_TEXT_HATRED_DAMAGE_ONE_FORMAT),
                            GetName(),
                            defender->GetName());
                    else
                        text = format_string(
                            GameText->GetText(GENERAL_TEXT_HATRED_DAMAGE_MANY_FORMAT),
                            GetName(),
                            defender->GetName());
                    gpCombatManager->mainWindow->combat_message(
                        text.c_str(), true, false);
                }
            }
        }
    }

    long total = bonus;
    hero* controller = get_controller();
    if (controller != NULL) {
        if (isShooting)
            total = static_cast<long>(
                controller->GetArcheryFactor()
                    * static_cast<float>(baseDamage)
                + static_cast<float>(bonus));
        else
            total = static_cast<long>(
                controller->GetOffenseFactor()
                    * static_cast<float>(baseDamage)
                + static_cast<float>(bonus));
        if (spellInfluence[eSpellBless])
            total += controller->GetHeroSpellBonus(eSpellBless,
                                                   sMonInfo.level,
                                                   baseDamage);
    }
    return total;
}

// The Artillery double-damage chance per mastery, at .rdata 0x63b810 -
// {0, 50, 75, 100} read from the hash-verified image. Name is a
// source-facing invention like skill_value above; no roster row
// reaches the table.
DATA(0x0063b810)
static const int double_chance[4] = { 0, 50, 75, 100 };

// Original DC public ?ComputeAttackerDamageBonuses@army@@QBAHH_NPAV1@0J@Z
// proves both flags bool.
VA(0x00443840, 0x344)
DC_ADDRESS(0x04868c, 0x582)
MAC_ADDRESS(0x04f760, 0x358)
int army::ComputeAttackerDamageBonuses(int base_damage,
                                       bool is_shooting,
                                       army* defender,
                                       bool simulate_only,
                                       long distance) const
{
    int result = computeAttackerBonus(base_damage, is_shooting, defender,
                                        simulate_only == 0, distance);
    switch (armyType) {
    case eCreatureBallista: {
        hero* controlling = get_controller();
        long mastery =
            controlling->get_secondary_skill(eSecSkillBattlefieldBallistics);
        if (!simulate_only
            && SRandom(1, 100) <= double_chance[mastery]) {
            result += base_damage;
            if (!gpCombatManager->IsQuickCombat()) {
                std::string text;
                const char* creatureName;
                creatureName = GetName();
                text = format_string((*GameText)[GENERAL_TEXT_DOUBLE_DAMAGE_ONE_FORMAT],
                                     creatureName);
                gpCombatManager->mainWindow->combat_message(
                    text.c_str(), true, false);
            }
        }
        break;
    }

    case eCreatureDreadKnight:
        if (!simulate_only && SRandom(1, 100) <= 20) {
            result += base_damage;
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
                    eSpellEffectDeathBlow, defender, 100,
                    false);
                WaitEndSample(sample, -1);
            }
        }
        break;
    }
    return result;
}

// E:\gamedcs\army.cpp:3230
DC_ADDRESS(0x048c10, 0x50)
MAC_ADDRESS(0x04fab8, 0x8)
inline int army::ComputeDefenderDamageBonuses(int base_damage) const
{
    return 0;
}

// Original DC public ?ComputeAttackerDamageReduction@army@@QBANPBV1@_N@Z
// proves the shooting parameter bool independently of its lowered debug type.
VA(0x00443b90, 0x1FE)
DC_ADDRESS(0x048c60, 0x364)
MAC_ADDRESS(0x04fac0, 0x244)
double army::ComputeAttackerDamageReduction(const army* defender,
                                            bool is_shooting) const
{
    double reduction = 1.0;
    long attack = get_adjusted_attack(defender, is_shooting);
    long defense = defender->get_adjusted_defense(this, true);
    if (defense > attack) {
        double factor = 1.0 - (defense - attack) * 0.025;
        if (factor < 0.3)
            factor = 0.3;
        reduction = factor;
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
    if (residualBlindness && residualParalyze) {
        double penalty = min(
            blindFactor, akSpellTraits[eSpellBlind].m_mastery_bonus[2] / 100.0);
        reduction = penalty * reduction;
    } else if (residualBlindness)
        reduction = blindFactor * reduction;
    else if (residualParalyze)
        reduction = akSpellTraits[eSpellBlind].m_mastery_bonus[2] / 100.0
                    * reduction;
    return reduction;
}

// Original DC public ?ComputeDefenderDamageReduction@army@@QBAN_N@Z.
VA(0x00443d90, 0x9C)
DC_ADDRESS(0x048fc4, 0x12e)
MAC_ADDRESS(0x04fd04, 0x88)
double army::ComputeDefenderDamageReduction(bool is_shooting) const
{
    double reduction = get_defense_damage_modifier(is_shooting);
    if (is_shooting) {
        if (spellInfluence[eSpellAirShield])
            reduction *= airShieldDamageFactor;
    } else {
        if (spellInfluence[eSpellShield])
            reduction *= shieldDamageFactor;
    }
    if (spellInfluence[eSpellStone])
        reduction *= 0.5;
    hero* castingHero = get_controller();
    if (castingHero)
        reduction *= castingHero->GetDefenseFactor();
    return reduction;
}

// Complete-only damage estimate used by the two ai_tactical skill-value
// helpers. Its original name is unknown; the DC DamageEnemy interface and
// helper sequence describe a different operation.
                       // functions) + arity ret 0x10, retail-only slot
VA(0x00443e30, 0x101)
MAC_ADDRESS(0x04fd8c, 0xf4)  // anchor-callee (ai_tactical's two skill-value; MAC_ABSTRACTION_FROM(tokens1:c55baa363583,55.5556): DC-backed bool ranged interface and accumulated damage local; masked shape rises from 40 to 48 of 61 retail instructions.
long army::getEstimatedDamage(const army* target, long amount,
                                bool ranged, long distance) const
{
    if (!target)
        return 0;
    long damage = amount + computeAttackerBonus(
        amount, ranged, const_cast<army*>(target), false, distance);
    damage += target->ComputeDefenderDamageBonuses(amount);
    damage = static_cast<long>(
        ComputeAttackerDamageReduction(target, ranged) * damage);
    damage = static_cast<long>(
        damage * target->ComputeDefenderDamageReduction(ranged));
    if (damage <= 0)
        damage = 1;
    return damage;
}

// Original DC public ?adjust_damage@army@@QBAJPAV1@J_N1JPAJ@Z:
// both flags bool (1 backreferences the earlier _N parameter).
VA(0x00443f40, 0x14F)
DC_ADDRESS(0x0490f4, 0x16c)
MAC_ADDRESS(0x04fe80, 0x134)
long army::adjust_damage(army* enemy, long base_damage, bool bIsShot,
                         bool simulated, long distance,
                         long* fire_damage) const
{
    if (fire_damage)
        *fire_damage = 0;
    if (!enemy)
        return 0;
    int total_damage = base_damage
        + ComputeAttackerDamageBonuses(
            base_damage, bIsShot, enemy, simulated, distance)
        + enemy->ComputeDefenderDamageBonuses(base_damage);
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

// E:\gamedcs\army.cpp:3406
// Original DC public ?DamageEnemy@army@@QAAJPAV1@PAH1_N@Z proves bool.
DC_ADDRESS(0x049260, 0x68)
MAC_ADDRESS(0x04ffb4, 0x98)
inline long army::DamageEnemy(army* enemy, int* iDamage, int* iKilled,
                              bool bIsShot)
{
    long fireDamage = 0;
    if (!enemy)
        return 0;
    long damage = ComputeBaseDamage(0);
    *iDamage = adjust_damage(enemy, damage, bIsShot, false, joustBonus,
                             &fireDamage);
    *iKilled = enemy->Damage(*iDamage);
    iLuckStatus = 0;
    return fireDamage;
}

VA(0x00444090, 0x8F)
DC_ADDRESS(0x0492c8, 0x92)
MAC_ADDRESS(0x05004c, 0xac)
int army::Damage(int damage)
{
    int total = damage + residualDamage;
    int killed = total / sMonInfo.hitPoints;
    residualDamage = total % sMonInfo.hitPoints;
    if (Is(creatureClone)) {
        killed = numTroops;
        residualDamage = 0;
    }
    bSomeUnitsDamaged = 1;
    if (killed > 0)
        numTroopsToShowOverride = numTroops;
    if (killed > numTroops)
        killed = numTroops;
    numTroops -= killed;
    if (numTroops <= 0)
        bAllUnitsKilled = 1;
    CancelSpellType(ARMY_CANCEL_SPELLS_AFTER_DAMAGE);
    return killed;
}

// Original: army::Strength; army.cpp:3481
// DC3482 multiplies the current troop count by baseFightValue (traits+46);
// Complete widens that traits field to int at +64.
DC_ADDRESS(0x04935c, 0x44)
unsigned long army::Strength()
{
    return numTroops * akCreatureTypeTraits[armyType].baseFightValue;
}

// E:\gamedcs\army.cpp:3492
// cell2 and gi2 (DC pCell2, iGI2) are function-scope locals assigned only
// in the two-hex arm, and every read is behind a two-hex test; retail
// leaves them uninitialised on the one-hex path - do not initialise them.
// `fadeElementals` is never read: a dead parameter, transcribed faithfully.
VA(0x00444120, 0x3A6)
DC_ADDRESS(0x0493a0, 0x2f4)
MAC_ADDRESS(0x0500f8, 0x338)
void army::ProcessDeath(int bFadeElementals)
{
    if (Is(creatureImmobilized))
        return;

    remove_aura();
    remove_binding();

    if (!spellInfluence[eSpellHypnotize]) {
        if (Random(1, 100) < 60)
            gpCombatManager->PlayDoh[get_owning_side()] = 1;
        else if (Random(1, 100) < 80)
            gpCombatManager->PlayYeah[1 - get_owning_side()] = 1;
    }

    // DC 0x49420 calls the canonical member (army.cpp:3512).
    CancelAllSpells();

    sMonInfo.attributes |= creatureImmobilized;
    bAllUnitsKilled = 0;

    if (gpCombatManager->ValidHex(gridIndex)) {
        hexcell* cell = &gpCombatManager->cell[gridIndex];
        unsigned char twoHex = Is(creatureDoubleWide);
        hexcell* cell2;
        int gi2;
        if (twoHex) {
            gi2 = gridIndex + OffsetToFront(-1);
            cell2 = &gpCombatManager->cell[gi2];
        }
        if (LeavesNoBody()) {
            gpCombatManager->bCreatureVanish[get_owning_side()][index] = 1;
            gpCombatManager->bSomeCreaturesVanish = 1;
        } else {
            if (cell->iBodiesInHex < 14
                && (!twoHex || cell2->iBodiesInHex < 14)) {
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
                    if (gpCombatManager->cell[gi2].HasArmy()) {
                        cell2->deadArmyGroup[cell2->iBodiesInHex] =
                            gpCombatManager->cell[gi2].armyGroup;
                        cell2->deadArmyIndex[cell2->iBodiesInHex] =
                            gpCombatManager->cell[gi2].armyIndex;
                        cell2->deadPartOfDouble[cell2->iBodiesInHex] =
                            gpCombatManager->cell[gi2].partOfDouble;
                        cell2->iBodiesInHex++;
                    }
                }
            }
            gpCombatManager->highlighterOn = 0;
            cell->armyGroup = -1;
            cell->armyIndex = -1;
            if (Is(creatureDoubleWide)) {
                cell2->armyGroup = -1;
                cell2->armyIndex = -1;
            }
        }
        if (iMirrorSourceIndex != -1) {
            army* mirror =
                &gpCombatManager->Armies[get_owning_side()][iMirrorSourceIndex];
            if (mirror->iMirrorDestIndex == index)
                mirror->iMirrorDestIndex = -1;
        }
        if (iMirrorDestIndex != -1) {
            army* clone =
                &gpCombatManager->Armies[get_owning_side()][iMirrorDestIndex];
            clone->numTroops = 0;
            clone->ProcessDeath(bFadeElementals);
        }
    }
}

VA(0x004444d0, 0x3B)
DC_ADDRESS(0x049694, 0x48)
MAC_ADDRESS(0x050430, 0x7c)  // decorated identity + CancelIndividualSpell edges
void army::CancelSpellType(int iSpellType)
{
    switch (iSpellType) {
    case ARMY_CANCEL_SPELLS_AFTER_ATTACK:
        CancelIndividualSpell(eSpellBerserk);
        break;
    case ARMY_CANCEL_SPELLS_AFTER_DAMAGE:
        CancelIndividualSpell(eSpellBlind);
        CancelIndividualSpell(eSpellStone);
        CancelIndividualSpell(eSpellParalyze);
        break;
    }
}

// Original: army::adjust_hitpoints; army.cpp:3660
// Inlined in ResetRound and the AGE/POISON spell paths.
// Mac 0x504ac reads AGE at +0x2c4, as a direct row read and an inline
// get_spell_time(eSpellAge) both would; DC adjust_hitpoints makes no
// get_spell_time call (see army.h get_spell_time). Retail agrees: expanded in
// ResetRound, the AGE load is scheduled above the poison-factor store
// (+0x4a4). VC6 hoists it across that store only for the constant-offset
// field read; the inline getter's substituted index keeps the load behind
// the store.
DC_ADDRESS(0x0496dc, 0x6a)
MAC_ADDRESS(0x0504ac, 0xd4)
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

// Take one standing spell off this stack: clear its round row, undo
// whatever the spell had folded into the stack's own words, and pull
// the spell's entry back out of the cast-order queue. Disrupting Ray
// is the one spell that never comes off.
//
// The switch arms are in Dreamcast source order: BIND's binder teardown,
// HYPNOTIZE's remove_aura/add_aura helper pair, then the seven stat
// restores.
//
// The AGE arm re-reads spellInfluence[eSpellAge] AFTER the entry code
// zeroed it, so its 0.5f halving arm is dead at runtime - the
// uninitialized-`level` class of retail quirk: transcribe, do not fix.
// Its rounding constant is +0.95f (read from the image at 0x63b8c8),
// not the usual +0.5f.
//
// The tail pulls the spell out of SpellInfluenceQueue with std::find and the
// single-iterator erase (DC 3790..3792 names the iterator si).
VA(0x00444510, 0x3DB)
DC_ADDRESS(0x049748, 0x262)
MAC_ADDRESS(0x050580, 0x3b4)  // anchor-global
void army::CancelIndividualSpell(int spell)
{
    if (spellInfluence[spell] <= 0)
        return;
    if (spell == eSpellDisruptingRay)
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
    case eSpellStoneSkin:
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
    case eSpellHaste:
        if (!Is(creatureSiegeWeapon)) {
            sMonInfo.speed -= tailwindBonus;
            sMonFrameInfo.iWalkCycleTime = origWalkCycleTime;
        }
        break;
    case eSpellSlow:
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
                                        SpellInfluenceQueue.end(), spell);
    if (si != SpellInfluenceQueue.end())
        SpellInfluenceQueue.erase(si);
}

// Cancel spells with positive durations. Complete has 81 spell entries;
// Dreamcast has 80.
// E:\gamedcs\army.cpp:3802
// Mac 0x50c48 reads row i; DC makes no get_spell_time call (see army.h).
DC_ADDRESS(0x0499ac, 0x3a)
MAC_ADDRESS(0x050c24, 0x68)
void army::CancelAllSpells()
{
    for (int i = 0; i < kNumSpellsAndCreatureEffects; i++) {
        if (spellInfluence[i] > 0)
            CancelIndividualSpell(i);
    }
}

// Put one spell ON this stack: pick how many rounds it stands (255 for
// the three that never time out on their own, "until your next turn"
// for Frenzy, the caster's power for everything else), raise-or-return
// if the spell is already standing, otherwise record it, fold its
// per-mastery traits amount into the stack's own words, and append it
// to the cast-order queue. The exact inverse of CancelIndividualSpell
// above, arm for arm.
// Poison's double max result is named before its float conversion.
VA(0x004448f0, 0xB99)
DC_ADDRESS(0x0499e8, 0x900)
MAC_ADDRESS(0x050c8c, 0x7a8)  // anchor-global
void army::SetSpellInfluence(int spell, int power, int mastery,
                             const hero* castingHero)
{
    long rounds;
    switch (spell) {
    case eSpellDisruptingRay:
    case eSpellBerserk:
    case eSpellBind:
        rounds = 255;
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
        if (castingHero)
            bloodlustBonus += castingHero->GetHeroSpellBonus(
                spell, sMonInfo.level, amount);
        break;
    case eSpellPrecision:
        precisionBonus = amount;
        if (castingHero)
            precisionBonus += castingHero->GetHeroSpellBonus(
                spell, sMonInfo.level, amount);
        break;
    case eSpellWeakness:
        weaknessPenalty = amount;
        if (castingHero)
            weaknessPenalty += castingHero->GetHeroSpellBonus(
                spell, sMonInfo.level, amount);
        if (sMonInfo.attackSkill < weaknessPenalty)
            weaknessPenalty = sMonInfo.attackSkill;
        sMonInfo.attackSkill = sMonInfo.attackSkill - weaknessPenalty;
        break;
    case eSpellStoneSkin:
        toughskinBonus = amount;
        if (castingHero)
            toughskinBonus += castingHero->GetHeroSpellBonus(
                spell, sMonInfo.level, amount);
        sMonInfo.defenseSkill = sMonInfo.defenseSkill + toughskinBonus;
        break;
    case eSpellPrayer:
        prayerBonus = amount;
        if (castingHero)
            prayerBonus += castingHero->GetHeroSpellBonus(
                spell, sMonInfo.level, amount);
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
        if (castingHero)
            fortuneBonus += castingHero->GetHeroSpellBonus(
                spell, sMonInfo.level, amount);
        break;
    case eSpellMisfortune:
        misfortunePenalty = amount;
        break;
    case eSpellHaste:
        if (!Is(creatureSiegeWeapon)) {
            CancelIndividualSpell(eSpellSlow);
            tailwindBonus = amount;
            if (castingHero)
                tailwindBonus += castingHero->GetHeroSpellBonus(
                    spell, sMonInfo.level, amount);
            sMonInfo.speed = sMonInfo.speed + tailwindBonus;
            sMonFrameInfo.iWalkCycleTime =
                static_cast<long>(origWalkCycleTime * 0.65);
        }
        break;
    case eSpellSlow:
        if (!Is(creatureSiegeWeapon)) {
            CancelIndividualSpell(eSpellHaste);
            slowPenalty = amount / 100.0;
            sMonFrameInfo.iWalkCycleTime =
                static_cast<long>(origWalkCycleTime * 1.5);
        }
        break;
    case eSpellSlayer:
        slayerLevel = mastery;
        break;
    case eSpellFrenzy:
        frenzyAdjust = amount / 100.0;
        break;
    case eSpellCounterstrike:
        counterstrokeBonus = amount;
        retaliationCount = retaliationCount + amount;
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
    case eSpellPoison: {
        double poisonValue = cppMax(static_cast<double>(poison_penalty - 0.1f), 0.5);
        poison_penalty = static_cast<float>(poisonValue);
        adjust_hitpoints();
        break;
    }
    case eSpellAge:
        adjust_hitpoints();
        residualDamage = min(residualDamage, sMonInfo.hitPoints - 1);
        break;
    case eSpellMagicMirror:
        backlash_chance = amount;
        break;
    case eSpellForgetfulness:
        forgetfulness_level = mastery;
        break;
    }
    SpellInfluenceQueue.push_back(spell);
}

// Original: army::DecrementSpellRounds; army.cpp:4129
// Inlined in ResetRound. Complete has 81 spell entries; the older DC loop
// at line 4133 ends at 80.
// Mac 0x51458 reads the row once for both tests; DC DecrementSpellRounds
// makes no get_spell_time call (see army.h get_spell_time).
DC_ADDRESS(0x04a2e8, 0x5e)
MAC_ADDRESS(0x051434, 0x98)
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

// The legal victims of a berserked stack: every living stack on either
// side except this one and the arrow towers, kept only while it ties or
// beats the closest distance seen so far.
// Original: army::get_berserk_targets; army.cpp:4158. Dreamcast names the
// two retained locals `closest` and `target`.
VA(0x00445490, 0x23B)
DC_ADDRESS(0x04a348, 0x138)
MAC_ADDRESS(0x0514cc, 0x1d0)  // anchor-global
void army::get_berserk_targets(std::vector<army*>& armies) const
{
    long closest = 0;
    unsigned char canShootTarget;
    army* target;
    if (can_shoot(NULL)) {
        canShootTarget = 1;
    } else {
        canShootTarget = 0;
        gpSearchArray->SeedCombatPosition(this, -1, 127, false, -1);
    }
    for (int side = 0; side < 2; side++) {
        target = gpCombatManager->Armies[side];
        long count = gpCombatManager->numArmies[side];
        for (; count-- > 0; target++) {
            if (target->Is(creatureImmobilized))
                continue;
            if (target == this)
                continue;
            if (target->armyType == eCreatureArrowTower)
                continue;
            long value;
            if (canShootTarget) {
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

// A berserked stack picks one of its legal victims at random and does
// whatever it can to it - shoot if it may shoot, swing otherwise - and
// if the list came back empty it simply defends.
VA(0x004456d0, 0x164)
DC_ADDRESS(0x04a480, 0x118)
MAC_ADDRESS(0x05169c, 0x118)
void army::GoBerserk()
{
    std::vector<army*> berserkTargets;
    get_berserk_targets(berserkTargets);
    int count = berserkTargets.size();
    if (count == 0) {
        gpCombatManager->giNextAction = COMBAT_ACTION_SKIP_TURN;
        return;
    }
    army* target = berserkTargets[Random(0, count - 1)];
    if (can_shoot(NULL)) {
        gpCombatManager->giNextAction = COMBAT_ACTION_ARMY_SHOOT_ATTACK;
        gpCombatManager->giNextActionGridIndex = target->gridIndex;
        if (target->get_owning_side() == get_owning_side())
            gpCombatManager->PlayDoh[get_owning_side()] = 1;
        return;
    }
    gpCombatManager->berserk_attack(this, target);
}

VA(0x00445840, 0x66)
DC_ADDRESS(0x04a598, 0x78)
MAC_ADDRESS(0x0517b4, 0xac)
long army::get_attack_direction(long our_hex, const army* enemy,
                                long enemy_hex) const
{
    long secondHex = enemy_hex;
    if (enemy->Is(creatureDoubleWide))
        secondHex = enemy_hex + enemy->OffsetToFront(-1);
    for (long direction = 0; direction < COMBAT_DIRECTION_WIDE_LOWER + 1; direction++) {
        if (direction < COMBAT_DIRECTION_COUNT || Is(creatureDoubleWide)) {
            long hex = get_adjacent_hex(our_hex, direction);
            if (hex == enemy_hex || hex == secondHex)
                return direction;
        }
    }
    return -1;
}

VA(0x004458b0, 0x9D)
DC_ADDRESS(0x04a610, 0x94)
MAC_ADDRESS(0x051860, 0x108)
inline long army::get_attack_direction(long our_hex, const army* enemy) const
{
    long best = -1;
    long direction = 0;
    for (;;) {
        if (direction < COMBAT_DIRECTION_COUNT || Is(creatureDoubleWide)) {
            long hex = get_adjacent_hex(our_hex, direction);
            if (combatManager::ValidHex(hex)
                && enemy == gpCombatManager->cell[hex].get_army()) {
                if (!NeedToTurn(direction))
                    return direction;
                if (best == -1)
                    best = direction;
            }
        }
        direction++;
        if (direction >= COMBAT_DIRECTION_WIDE_LOWER + 1)
            return best;
    }
}

// One stack, one hex, whichever way it travels: a flyer flies, a devil
// teleports, everything else walks. The attack target is cleared first,
// then the destination is bounds-checked and CanFit-tested, and only then
// does the manager clear its last-moved-stack slot, drop the highlighter
// and begin the obstacle traversal.
VA(0x00445950, 0x107)
DC_ADDRESS(0x04a6a4, 0x108)
MAC_ADDRESS(0x051968, 0x16c)
bool army::simple_move(int hex, bool restore_facing)
{
    groupToAttack = -1;
    indexToAttack = -1;
    if (!gpCombatManager->ValidHex(hex))
        return false;
    if (!CanFit(hex, 0, NULL))
        return false;
    gpCombatManager->m_lastMovedArmy = NULL;
    gpCombatManager->TurnOffHighlighter(true);
    gpCombatManager->beginObstacleTraversal(this);
    bool moved;
    if (Is(creatureFlyingArmy)) {
        targetCellIndex = hex;
        moved = ValidFlight(hex, false);
        if (moved) {
            FlyTo(targetCellIndex, restore_facing);
            moved = true;
        }
    } else if (armyType == eCreatureDevil
               || armyType == eCreatureArchDevil) {
        targetCellIndex = hex;
        moved = ValidFlight(hex, false);
        if (moved) {
            TeleportTo(targetCellIndex, restore_facing);
            moved = true;
        }
    } else {
        moved = WalkTo(hex, restore_facing);
    }
    gpCombatManager->m_lastMovedArmy = this;
    return moved;
}

// simple_move's sibling: one stack attacking one hex. The attack target
// is cleared first, the target is resolved and rejected if it is missing
// or is this stack itself, and then the stack either shoots or turns to a
// direction that reaches the target.
VA(0x00445a60, 0x26D)
DC_ADDRESS(0x04a7ac, 0x10a)
MAC_ADDRESS(0x051ad4, 0x1b4)
bool army::attack_hex(int hex, bool restore_facing)
{
    groupToAttack = -1;
    indexToAttack = -1;
    if (!gpCombatManager->ValidHex(hex))
        return false;
    hexcell* cell = &gpCombatManager->cell[hex];
    army* target = cell->get_army();
    if (!target || target == this)
        return false;
    gpCombatManager->m_lastMovedArmy = NULL;
    gpCombatManager->TurnOffHighlighter(true);
    groupToAttack = cell->armyGroup;
    indexToAttack = cell->armyIndex;
    targetCellIndex = hex;
    if (can_shoot(NULL)) {
        range_attack();
    } else {
        int direction = get_attack_direction(target);
        if (direction >= 0) {
            bool turned;
            if (NeedToTurn(direction)) {
                SetupAnimation();
                Turn(true);
                turned = restore_facing;
            } else {
                turned = false;
            }
            do_attack(direction);
            if (!Is(creatureImmobilized) && turned) {
                SetupAnimation();
                Turn(true);
            }
        }
    }
    gpCombatManager->m_lastMovedArmy = this;
    gpCombatManager->checkRebirth();
    return true;
}

#if 0  // @carcass

// E:\gamedcs\army.cpp:4427
// The old link-order join placed move_to at 0x445cd0; decorated-symbol and
// call-edge evidence instead prove its retail body at 0x445d10 below.
bool army::move_to(int hex, bool restore_facing)
{
    // @stub
}

#endif  // @carcass

// Every segment, in order, at 0x63b820: the eight-entry run AttackWall
// (0x445d30) re-aims over when the segment it was firing at falls, read
// the same POINTER-RUN way as the four-entry table below - the loop
// limit is the one-past address, which is why AttackWall's inlined
// chooser steps `add edi,4 / cmp edi,0x63b840` and lands exactly on the
// next table's base. NAME FROM THE DREAMCAST LINE TABLE: the static's
// own S_LDATA32 is `all_targets` (dc 0x4aa0c hands it to
// choose_wall_target with the count 8).
DATA(0x0063b820)
static const TWallTargetId all_targets[kNumWallTargets] = {
    eTargetUpperTower, eTargetUpperWall, eTargetMidUpperWall, eTargetGate,
    eTargetMidLowerWall, eTargetLowerWall, eTargetLowerTower, eTargetMainBuilding
};

// The four segments a missed catapult shot may be re-aimed at, at
// 0x63b840. Read as a POINTER RUN, which is why the loop's limit is the
// one-past address 0x63b850 in its own right: attack_wall (0x445ec0)
// steps `add edi,4 / cmp edi,0x63b850`, and one more army body at
// 0x447530 reads the same pair. NAME FROM THE DREAMCAST LINE TABLE
// (dc 0x4aaac, `walls` with the count 4).
DATA(0x0063b840)
static const TWallTargetId g_walls[4] = {
    eTargetUpperWall, eTargetMidUpperWall, eTargetLowerWall, eTargetMidLowerWall
};

// E:\gamedcs\army.cpp:4436
// STATIC: no retail out-of-line copy; inlined at its one call site,
// attack_wall.
DC_ADDRESS(0x04a8c8, 0xb2)
MAC_ADDRESS(0x051ca8, 0xac)
static TWallTargetId choose_wall_target(TWallTargetId wall,
                                        const TWallTargetId* targets,
                                        long count)
{
    TWallTargetId chosen = wall;
    long best = 50;
    for (long i = 0; i < count; i++) {
        if (targets[i] == wall)
            continue;
        if (!gpCombatManager->valid_wall_target(targets[i]))
            continue;
        long distance = abs(targets[i] - wall);
        if (distance > best)
            continue;
        if (distance == best && SRandom(1, 100) > 50)
            continue;
        best = distance;
        chosen = targets[i];
    }
    return chosen;
}

VA(0x00445d10, 0x14)
DC_ADDRESS(0x04a8b8, 0x10)
MAC_ADDRESS(0x051c88, 0x20)
bool army::move_to(int hex, bool restore_facing)
{
    return simple_move(hex, restore_facing);
}

// One catapult (or cyclops) bombardment: aim once at the segment the
// grid index falls on, then fire the ballistics row's `shots` at it,
// re-aiming at the nearest other STANDING segment whenever the one
// being fired at comes down.
VA(0x00445d30, 0x189)
DC_ADDRESS(0x04a97c, 0xc0)
MAC_ADDRESS(0x051d54, 0x13c)
void army::AttackWall(int iTargetGridIndex)
{
    gpCombatManager->m_lastMovedArmy = NULL;
    gpCombatManager->TurnOffHighlighter(true);
    TWallTargetId wall;
    // GetTargetWallIndex returns int in Complete and an enum in Dreamcast.
    wall = TWallTargetId(combatManager::GetTargetWallIndex(iTargetGridIndex));
    hero* controller = get_controller();
    long level;
    switch (armyType) {
    case eCreatureCatapult:
        level = controller->get_secondary_skill(eSecSkillSiegeBallistics);
        break;

    case eCreatureCyclops:
        level = 1;
        break;

    case eCreatureCyclopsKing:
        level = 2;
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
    gpCombatManager->m_lastMovedArmy = this;
}

// One catapult shot: how much of the aimed segment it takes down, and
// whether it lands on that segment at all.
// The jump table at 0x445fac maps all eight ids: 0 and 6 (the two
// tower rows) take the row's +0x1 chance, 7 (the keep) takes +0x0,
// 3 takes +0x2, and 1/2/4/5 plus everything out of range take +0x3.
VA(0x00445ec0, 0x10C)
DC_ADDRESS(0x04aa3c, 0x90)
MAC_ADDRESS(0x051e90, 0x114)
void army::attack_wall(TWallTargetId wall,
                       const type_ballistics_traits& ballistics)
{
    long levels;
    int roll = SRandom(1, 100);
    for (levels = 0; levels < 2; levels++) {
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
        wall = choose_wall_target(wall, g_walls, 4);
    }
    attack_wall(wall, levels);
}

// E:\gamedcs\army.cpp:4577
// The landed shot: aim from the catapult's launch point at the
// segment's own impact point (wallTargets' +0x4/+0x6 pair, sliced by
// this body), pick the ranged pose from the same +-25-degree atan the
// cast path uses, play the attack cycle, fly the missile, and run the
// explosion sprite over the wall - applying the damage on frame FIVE
// of that explosion, not before. A quick combat skips all of it and
// just applies the damage.
//
// The angle machinery is cast_spell's, statement for statement
// (missileRadiansToDegrees, the +-25 float pool pair, the
// `(dy > 0) ? -90 : 90` vertical arm); the first estimate reads the
// straight pair iMissileOffset[2]/[3], the aimed shot re-reads
// [2*pose]/[2*pose+1] with the chosen pose.
//
// DC names destX/destY/numFrames as const int and startY as int;
// sample2b, shoot_sample and hit_sample name the resource/sample lifetimes.
// DC army.cpp:4731 guards the sample; 4732 calls ResourceManager::Dispose.
VA(0x00445fd0, 0x526)
DC_ADDRESS(0x04aacc, 0x5a4)
MAC_ADDRESS(0x051fa4, 0x64c)  // anchor-callee
void army::attack_wall(TWallTargetId wall, long levelsDestroyed)
{
    if (gpCombatManager->IsQuickCombat()) {
        gpCombatManager->DamageWall(wall, levelsDestroyed);
        return;
    }

    const int destX = combatManager::wallTargets[wall].hit_x;
    const int destY = combatManager::wallTargets[wall].hit_y;

    long startX;
    if (facing == 1)
        startX = gpCombatManager->cell[gridIndex].refX
                 + sMonFrameInfo.iMissileOffset[1][0];
    else
        startX = gpCombatManager->cell[gridIndex].refX
                 - sMonFrameInfo.iMissileOffset[1][0];
    int startY = gpCombatManager->cell[gridIndex].refY
                 + sMonFrameInfo.iMissileOffset[1][1];

    long dx = destX - startX;
    if (dx < 0)
        dx = -dx;
    long dy = destY - startY;
    float angle;
    if (dx == 0) {
        angle = (dy > 0) ? -90 : 90;
    } else {
        angle = static_cast<float>(
            atan(static_cast<double>(dy) / dx)
            * DATA_COMPGEN(0x0063b8f0, missileRadiansToDegrees,
                           57.2957763671875));
    }
    long pose;
    if (angle > 25.0f) {
        currFrameType = cs_range_ur;
        pose = 0;
    } else if (angle > -25.0f) {
        currFrameType = cs_range_r;
        pose = 1;
    } else {
        currFrameType = cs_range_dr;
        pose = 2;
    }
    if (facing == 1)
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
    ds_memsample* shootSample =
        gpSoundManager->MemorySample(armySample[SHOOT_SAMPLE]);

    const int numFrames = sMonFrameInfo.iAttackFrames <= 0
                           ? stdIcon->GetNumFrames(currFrameType)
                           : sMonFrameInfo.iAttackFrames;
    long delay = sMonFrameInfo.iAttackStartCycleTime / numFrames;
    for (currFrameIndex = 0; currFrameIndex < numFrames; currFrameIndex++) {
        gpCombatManager->DrawFrame(true, true, false, delay, true, true);
    }

    currFrameType = cs_wait;
    currFrameIndex = 0;
    gpCombatManager->ShootBallisticMissile(startX, startY, destX, destY,
                                           missileIcon);
    ds_memsample* hitSample = gpSoundManager->MemorySample(sample2b);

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

    for (long frame = 0; frame < explosion->GetNumFrames(0); frame++) {
        if (frame == combatManager::WALL_EXPLOSION_HIT_FRAME
            && levelsDestroyed != 0)
            gpCombatManager->DamageWall(wall, levelsDestroyed);
        gpCombatManager->DrawFrame(false, false, true, 100, false, true);
        explosion->Draw(0, frame, 0, 0,
                        gpCombatManager->Extent.Width(),
                        gpCombatManager->Extent.Height(),
                        gpWindowManager->screenBitmap,
                        destX - explosion->GetWidth() / 2,
                        destY - explosion->GetHeight() / 2, false, true);
        // DC army.cpp:4719/4720: the fixed-viewport scroll and area update.
        if (!gpCombatManager->ScrollTo(gpCombatManager->Extent,
                                       true, true, true))
            gpCombatManager->UpdateCombatArea(
                gpCombatManager->Extent);
    }
    ResourceManager::Dispose(explosion);
    gpCombatManager->DrawFrame(true, false, false, 0, true, false);
    gpSoundManager->WaitSample(shootSample, -1);
    gpSoundManager->WaitSample(hitSample, -1);
    if (sample2b)
        ResourceManager::Dispose(sample2b);
    CancelSpellType(ARMY_CANCEL_SPELLS_AFTER_ATTACK);
}

VA(0x00446500, 0x126)
DC_ADDRESS(0x04b070, 0xda)
MAC_ADDRESS(0x0525f0, 0x164)
void army::Cure(int level, int iSpellPower, const hero* casting_hero)
{
    poison_penalty = 1.0f;
    adjust_hitpoints();
    CancelIndividualSpell(eSpellCurse);
    CancelIndividualSpell(eSpellWeakness);
    CancelIndividualSpell(eSpellSorrow);
    CancelIndividualSpell(eSpellMisfortune);
    CancelIndividualSpell(eSpellSlow);
    CancelIndividualSpell(eSpellBerserk);
    CancelIndividualSpell(eSpellHypnotize);
    CancelIndividualSpell(eSpellForgetfulness);
    CancelIndividualSpell(eSpellBlind);
    CancelIndividualSpell(eSpellStone);
    CancelIndividualSpell(eSpellPoison);
    CancelIndividualSpell(eSpellDisease);
    CancelIndividualSpell(eSpellParalyze);
    CancelIndividualSpell(eSpellAge);
    int healed = akSpellTraits[eSpellCure].m_mastery_bonus[level]
                 + akSpellTraits[eSpellCure].m_power_factor * iSpellPower;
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
int army::MidY() const
{
    return gpCombatManager->cell[gridIndex].refY - image_height / 2;
}

// Original: army::TopY; army.cpp:4779
DC_ADDRESS(0x04b170, 0x20)
MAC_ADDRESS(0x052780, 0x24)
int army::TopY() const
{
    return gpCombatManager->cell[gridIndex].refY - image_height;
}

// Original: army::BottomY; army.cpp:4784
DC_ADDRESS(0x04b190, 0x16)
MAC_ADDRESS(0x0527a4, 0x1c)
int army::BottomY() const
{
    return gpCombatManager->cell[gridIndex].refY;
}

VA(0x00446660, 0x35)
DC_ADDRESS(0x04b1a8, 0x64)
MAC_ADDRESS(0x0527c0, 0x48)
int army::MidX() const
{
    int x = gpCombatManager->cell[gridIndex].refX;
    if (Is(creatureDoubleWide))
        x += facing ? 22 : -22;
    return x;
}

// Original: army::RightX; army.cpp:4800
DC_ADDRESS(0x04b20c, 0x6c)
int army::RightX() const
{
    int offset;
    if (facing == 0)
        offset = OFFSET_X - stdIcon->GetCroppedX(cs_wait, 0);
    else
        offset = stdIcon->GetCroppedX(cs_wait, 0)
                 + stdIcon->GetCroppedWidth(cs_wait, 0) - OFFSET_X;
    return gpCombatManager->cell[gridIndex].refX + offset;
}

// Original: army::LeftX; army.cpp:4812
DC_ADDRESS(0x04b278, 0x6c)
int army::LeftX() const
{
    int offset;
    if (facing == 0)
        offset = OFFSET_X - stdIcon->GetCroppedX(cs_wait, 0)
                 - stdIcon->GetCroppedWidth(cs_wait, 0);
    else
        offset = stdIcon->GetCroppedX(cs_wait, 0) - OFFSET_X;
    return gpCombatManager->cell[gridIndex].refX + offset;
}

// Original: army::FrontX; army.cpp:4825
// Inlined in DrawToBuffer.
DC_ADDRESS(0x04b2e4, 0x6e)
MAC_ADDRESS(0x052808, 0x6c)
int army::FrontX() const
{
    int offset = stdIcon->GetCroppedX(cs_wait, 0)
                 + stdIcon->GetCroppedWidth(cs_wait, 0) - OFFSET_X;
    if (facing == 0)
        return gpCombatManager->cell[gridIndex].refX - offset;
    else
        return gpCombatManager->cell[gridIndex].refX + offset;
}

VA(0x004466a0, 0x1E)
DC_ADDRESS(0x04b354, 0x44)
MAC_ADDRESS(0x052874, 0x38)
int army::get_second_grid_index() const
{
    if (!Is(creatureDoubleWide))
        return gridIndex;
    return gridIndex + OffsetToFront(-1);
}

// Original is_adjacent publics QBA_NH and QBA_NABV1 prove bool results.
VA(0x004466c0, 0x5A)
DC_ADDRESS(0x04b398, 0x4e)
MAC_ADDRESS(0x0528ac, 0x8c)
bool army::is_adjacent(int arg) const
{
    if (gpCombatManager->is_adjacent(gridIndex, arg))
        return true;
    if (Is(creatureDoubleWide)) {
        int secondHex = get_second_grid_index();
        return gpCombatManager->is_adjacent(secondHex, arg);
    }
    return false;
}

// Original: army::is_adjacent; army.cpp:4864
DC_ADDRESS(0x04b3e8, 0x3e)
bool army::is_adjacent(const army& other_army) const
{
    if (is_adjacent(other_army.gridIndex))
        return true;
    if (other_army.Is(creatureDoubleWide))
        return is_adjacent(other_army.get_second_grid_index());
    return false;
}

// Original: army::OtherArmyAdjacent; army.cpp:4881
DC_ADDRESS(0x04b428, 0x2a)
int army::OtherArmyAdjacent(int OAgroup, int OAindex)
{
    return is_adjacent(gpCombatManager->Armies[OAgroup][OAindex]);
}

// Original Turn@@QAAX_N proves the animation flag is bool.
VA(0x00446720, 0x107)
DC_ADDRESS(0x04b454, 0x104)
MAC_ADDRESS(0x052938, 0x174)  // anchor-global
void army::Turn(bool play_animation)
{
    if (facing == FACING_ATTACKER) {
        if (play_animation)
            PlayAnimation(cs_turn_lf, -1, 0);
        facing = FACING_DEFENDER;
        if (Is(creatureDoubleWide)) {
            gridIndex--;
            gpCombatManager->cell[gridIndex].partOfDouble = 0;
            gpCombatManager->cell[gridIndex + 1].partOfDouble = 1;
        }
        if (play_animation)
            PlayAnimation(cs_turn_fr, -1, 0);
    } else {
        if (play_animation)
            PlayAnimation(cs_turn_rf, -1, 0);
        facing = FACING_ATTACKER;
        if (Is(creatureDoubleWide)) {
            gridIndex++;
            gpCombatManager->cell[gridIndex].partOfDouble = 1;
            gpCombatManager->cell[gridIndex - 1].partOfDouble = 0;
        }
        if (play_animation)
            PlayAnimation(cs_turn_fl, -1, 0);
    }
    if (play_animation)
        PlayAnimation(cs_wait, 1, 0);
}

// Capture the battlefield without this stack on it, once, before an
// animation starts: widen the draw limits to the whole combat area,
// draw this stack's cell into the buffer, take one full frame with
// LetsPretendImNotHere raised, and blit the 800x600 result into the
// manager's backup bitmap. Quick combat skips the lot.
VA(0x00446830, 0x103)
DC_ADDRESS(0x04b558, 0xca)
MAC_ADDRESS(0x052aac, 0x15c)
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
    LetsPretendImNotHere = 1;
    gpCombatManager->DrawFrame(false, false, false, 0, true, false);
    LetsPretendImNotHere = 0;
    gpWindowManager->screenBitmap->Draw(
        0, 0, WINDOW_SCREEN_WIDTH, WINDOW_SCREEN_HEIGHT,
        gpCombatManager->SaveScreenPostGrid, 0, 0, false);
    gpCombatManager->bBackgroundDrawn = 0;
}

// Run one animation sequence to the screen, frame by frame, pacing
// itself off the adventure timer. Every frame first repaints the clean
// background SetupAnimation captured over the extent the LAST frame
// dirtied, then redraws this stack into the buffer with the extent
// widened by half a hex either side, unions the two rectangles, takes a
// full frame and blits exactly that union. Quick combat skips the lot.
VA(0x00446940, 0x2FE)
DC_ADDRESS(0x04b624, 0x2a0)
MAC_ADDRESS(0x052c08, 0x420)
void army::PlayAnimation(int sequence, int nframes, int start_frame)
{
    if (gpCombatManager->IsQuickCombat())
        return;
    if (nframes < 0)
        nframes = stdIcon->GetNumFrames(sequence) - start_frame;
    currFrameType = sequence;
    int frameDelay;
    if (sequence == cs_walk)
        frameDelay = static_cast<int>(
            static_cast<float>(sMonFrameInfo.iWalkCycleTime)
            * combatManager::CombatSpeedMod[gConfig.iCombatSpeed]
            / static_cast<float>(stdIcon->GetNumFrames(0)));
    else
        frameDelay = static_cast<int>(
            combatManager::CombatSpeedMod[gConfig.iCombatSpeed] * 100.0f);

    SLimitData bounds = gpCombatManager->Extent;
    for (currFrameIndex = start_frame;
         currFrameIndex < nframes + start_frame; currFrameIndex++) {
        SLimitData frame = bounds;
        gpCombatManager->SaveScreenPostGrid->Draw(
            frame.iMinX, frame.iMinY,
            frame.Width(),
            frame.Height(),
            gpWindowManager->screenBitmap,
            frame.iMinX, frame.iMinY, false);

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
        frame.Include(bounds);
        gpCombatManager->Extent = frame;

        gpCombatManager->LimitToExtent = 1;
        gpCombatManager->DrawFrame(false, false, false, 0, false, false);
        gpCombatManager->LimitToExtent = 0;
        GameTime::DelayTil(glTimers[GLOBAL_ADVENTURE_ANIMATION_TIMER_SLOT]);
        glTimers[GLOBAL_ADVENTURE_ANIMATION_TIMER_SLOT]
            = GameTime::NextFrameTime(
                glTimers[GLOBAL_ADVENTURE_ANIMATION_TIMER_SLOT], frameDelay);
        gpWindowManager->UpdateScreen(
            frame.iMinX, frame.iMinY,
            frame.Width(),
            frame.Height());
    }

    if (nframes > 0)
        currFrameIndex--;
}

// "Can this stack stand on destIndex?" - the placement predicate
// searchArray::mark_teleport (0x4b2ff0) already calls with (hex, 0, 0).
// Three copies of the same on-grid test: never a margin column, never a
// blocked hex, and the cell either empty or already MINE. A one-hex
// stack is done after the first; a two-hex stack must also fit its
// trailing hex, and when that fails and shifting is allowed it retries
// one hex the OTHER way and reports the shifted anchor through
// iNewDestIndex.
VA(0x00446c40, 0x1E1)
DC_ADDRESS(0x04b8c4, 0x1c4)
MAC_ADDRESS(0x053028, 0x374)  // DC and Mac 0x5310c/0x5322c load the owning side directly.
int army::CanFit(int destIndex, int bAllowShifting, int* iNewDestIndex) const
{
    if (iNewDestIndex)
        *iNewDestIndex = destIndex;

    if (!combatManager::ValidHex(destIndex))
        return 0;
    if (combatManager::InInvisibleColumn(destIndex))
        return 0;

    const hexcell* cell = &gpCombatManager->cell[destIndex];
    if (gpCombatManager->HexIsBlocked(destIndex))
        return 0;
    if (cell->HasArmy()) {
        if (cell->armyGroup != group)
            return 0;
        if (cell->armyIndex != index)
            return 0;
    }

    if (!Is(creatureDoubleWide))
        return 1;

    int otherIndex = GetAdjacentCellIndex(destIndex, facing ? 1 : 4);
    if (!combatManager::ValidHex(otherIndex))
        return 0;
    if (combatManager::InInvisibleColumn(otherIndex))
        return 0;
    hexcell* otherCell = &gpCombatManager->cell[otherIndex];
    if (!gpCombatManager->HexIsBlocked(otherIndex)) {
        if (!otherCell->HasArmy()
                || (otherCell->armyGroup == group
                    && otherCell->armyIndex == index))
            return 1;
    }

    if (bAllowShifting) {
        int shiftedIndex = GetAdjacentCellIndex(destIndex, facing ? 4 : 1);
        if (!combatManager::ValidHex(shiftedIndex))
            return 0;
        if (combatManager::InInvisibleColumn(shiftedIndex))
            return 0;
        hexcell* shiftedCell = &gpCombatManager->cell[shiftedIndex];
        if (gpCombatManager->HexIsBlocked(shiftedIndex))
            return 0;
        if (shiftedCell->HasArmy()) {
            if (shiftedCell->armyGroup != gpCombatManager->currArmyGroup)
                return 0;
            if (shiftedCell->armyIndex != gpCombatManager->currArmyIndex)
                return 0;
        }
        if (iNewDestIndex)
            *iNewDestIndex = shiftedIndex;
        return 1;
    }
    return 0;
}

VA(0x00446e30, 0x2E1)
DC_ADDRESS(0x04ba88, 0x1fc)
MAC_ADDRESS(0x05339c, 0x300)
void army::new_turn()
{
    if (reset_this_round != 0)
        return;
    reset_this_round = 1;
    if (Is(creatureDefending)) {
        sMonInfo.defenseSkill -= DefendBonus;
        sMonInfo.attributes &= ~creatureDefending;
    }
    if (gpCombatManager->InPlacementPhase != 0)
        return;
    if (residualDamage > 0) {
        // Not getOwner(): DC NewTurn has no get_owner call.
        if (armyType == eCreatureWight
            || armyType == eCreatureWraith
            || armyType == eCreatureTroll
            || ((akCreatureTypeTraits[armyType].attributes
                 & creatureAlive)
                && gpCombatManager->Heroes[group] != NULL
                && gpCombatManager->Heroes[group]
                       ->IsWieldingArtifact(eArtifactElixirOfLife))) {
            long heal = residualDamage;
            long amount = heal > 50 ? 50 : heal;
            residualDamage = heal - amount;
            if (!gpCombatManager->IsQuickCombat()) {
                SAMPLE2 sample = LoadPlaySample(
                    DATA_COMPGEN(0x00660a94, regenerSampleName,
                                 "Regener.wav"));
                std::string text;
                if (numTroops == 1)
                    text = format_string(
                        (*GameText)[GENERAL_TEXT_REGENERATION_ONE_FORMAT],
                        GetName());
                else
                    text = format_string(
                        (*GameText)[GENERAL_TEXT_REGENERATION_MANY_FORMAT],
                        GetName());
                gpCombatManager->mainWindow->combat_message(
                    text.c_str(), true, false);
                gpCombatManager->SpellEffect(
                    eSpellEffectRegenerate, this, 100,
                    false);
                WaitEndSample(sample, -1);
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

// Everything a stack does between rounds: the round-scoped creature
// bits cleared, the retaliation allowance rebuilt, every standing spell
// row decremented, and - if poison is on it - one more slice off its
// maximum hit points with the sample, the pow effect and the message
// that go with it. A summoned stack counts down here too, and the round
// it reaches zero it is sent to ProcessDeath.
VA(0x00447120, 0x20A)
DC_ADDRESS(0x04bc84, 0xfa)
MAC_ADDRESS(0x05369c, 0x15c)
void army::ResetRound()
{
    if (numTroops <= 0)
        return;

    sMonInfo.attributes &= ~(creatureMorale | creatureWaiting | creatureDone);
    reset_this_round = 0;
    set_retaliation_count();

    if (gpCombatManager->InPlacementPhase)
        return;

    DecrementSpellRounds();

    if (spellInfluence[eSpellPoison] > 0) {
        int oldHitPoints = sMonInfo.hitPoints;
        double factor = cppMax<double>(poison_penalty - 0.1f, 0.5);
        poison_penalty = static_cast<float>(factor);
        adjust_hitpoints();
        if (oldHitPoints - sMonInfo.hitPoints > 0) {
            bShowPowEffect = 1;
            bSomeUnitsDamaged = 1;
            SAMPLE2 sample;
            if (!gpCombatManager->IsQuickCombat()) {
                sample = LoadPlaySample(
                    DATA_COMPGEN(0x00660aa0, poisonWaveName, "Poison.wav"));
                gpCombatManager->ShowSpellMessage(1, eSpellPoison, this);
            }
            gpCombatManager->PowEffect(eSpellEffectPoison, 1);
            if (!gpCombatManager->IsQuickCombat())
                WaitEndSample(sample, -1);
        }
    }

    if (iRoundsLeftBeforeVanish == 0)
        ProcessDeath(1);
}

VA(0x00447330, 0x9C)
DC_ADDRESS(0x04bd80, 0xe4)
MAC_ADDRESS(0x0537f8, 0x100)
long army::get_resurrection_size(const army* target) const
{
    if (armyType == eCreatureArchangel) {
        int missing = target->origNumTroops - target->numTroops;
        int raised = numTroops * 100 / target->sMonInfo.hitPoints;
        return min(raised, missing);
    }
    int totalLife = target->sMonInfo.hitPoints * target->origNumTroops;
    int raised = min(totalLife, numTroops * 50)
        / akCreatureTypeTraits[eCreatureDemon].hitPoints;
    return min(raised, target->origNumTroops);
}

VA(0x004473d0, 0x13D)
DC_ADDRESS(0x04be64, 0x88)
MAC_ADDRESS(0x0538f8, 0x144)
bool army::can_cast_resurrect(long hex) const
{
    if (!can_cast_resurrect())
        return false;
    long side = get_controlling_side();
    if (!gpCombatManager->can_cast_spells(side, false))
        return false;
    army* target;
    if (armyType == eCreaturePitLord)
        target = gpCombatManager->find_demonic_resurrection_target(side, hex);
    else
        target = gpCombatManager->find_resurrection_target(side, hex, 1);
    if (!target)
        return false;
    return get_resurrection_size(target) > 0;
}

// The Faerie Dragon's lottery: (spell, weight) pairs, -1-terminated,
// read from the hash-verified image at 0x63b850 (.rdata, so const).
// The eight direct-damage spells at their proven ids.
DATA(0x0063b850)
static const int g_faerieDragonSpells[] = {
    eSpellIceBolt,        22,
    eSpellLightningBolt,  22,
    eSpellFireball,        21,
    eSpellMagicArrow,     10,
    eSpellFrostRing,      10,
    eSpellChainLightning, 5,
    eSpellMeteorShower,   5,
    eSpellInferno,         5,
    -1,
};

// Uses DC's guarded-return get_controlling_side (see army.h).
VA(0x00447510, 0x1A8)
MAC_ADDRESS(0x053a3c, 0x18c)
void army::chooseFaerieDragonSpell()
{
    long total = 0;
    const int* p = g_faerieDragonSpells;
    if (sMonInfo.m_hasSpell == 0)
        return;
    while (*p >= 0) {
        total += *++p;
        ++p;
    }
    long roll = rand() % total;
    for (p = g_faerieDragonSpells; *p >= 0; p += 2) {
        roll -= p[1];
        if (roll < 0) {
            m_faerieDragonSpell = *p;
            break;
        }
    }

    if (gpCombatManager->IsQuickCombat())
        return;
    if (gpCombatManager->IsHuman[get_controlling_side()]) {
        const char* fmt =
            numTroops == 1
                ? DATA_COMPGEN(0x00660ad0, faerieReadiesFormat,
                               "The %s readies %s (press F to cast)")
                : DATA_COMPGEN(0x00660aac, faerieReadyFormat,
                               "The %s ready %s (press F to cast)");
        gpCombatManager->mainWindow->combat_message(
            format_string(fmt, GetName(),
                          akSpellTraits[m_faerieDragonSpell].m_name)
                .c_str(),
            true, false);
    }
}

// DC public ?can_cast_spell@army@@QBA_NJ@Z proves native bool.
VA(0x004476c0, 0x3BA)
DC_ADDRESS(0x04beec, 0x116)
MAC_ADDRESS(0x053bc8, 0x338)
bool army::can_cast_spell(long hex) const
{
    if (sMonInfo.m_hasSpell == 0)
        return false;
    if (!gpCombatManager->can_cast_spells(get_controlling_side(), false))
        return false;
    if (!combatManager::ValidHex(hex))
        return false;
    army* target = gpCombatManager->cell[hex].get_army();
    switch (armyType) {
    case eCreatureArchangel:
    case eCreaturePitLord:
        return can_cast_resurrect(hex);
    case eCreatureMasterGenie:
        return target && get_valid_caliph_spells(target) > 0;
    case eCreatureFaerieDragon:
        return target != NULL
            && gpCombatManager->ValidSpellTargetArmy(
                m_faerieDragonSpell, get_controlling_side(), target, true, 1);
    case eCreatureStormElemental:
        return target != NULL
            && gpCombatManager->ValidSpellTargetArmy(
                eSpellProtectionFromAir, get_controlling_side(), target, true, 1);
    case eCreatureIceElemental:
        return target != NULL
            && gpCombatManager->ValidSpellTargetArmy(
                eSpellProtectionFromWater, get_controlling_side(), target, true, 1);
    case eCreatureEnergyElemental:
        return target != NULL
            && gpCombatManager->ValidSpellTargetArmy(
                eSpellProtectionFromFire, get_controlling_side(), target, true, 1);
    case eCreatureMagmaElemental:
        return target != NULL
            && gpCombatManager->ValidSpellTargetArmy(
                eSpellProtectionFromEarth, get_controlling_side(), target, true, 1);
    case eCreatureOgreMage:
        return target != NULL
            && gpCombatManager->ValidSpellTargetArmy(
                eSpellBloodLust, get_controlling_side(), target, true, 1);
    }
    return false;
}

// Original: army::cast_resurrect; army.cpp:5396
// Inlined in CastSpell, as is the demonic variant below.
DC_ADDRESS(0x04c004, 0x80)
MAC_ADDRESS(0x053f00, 0xc4)
void army::cast_resurrect(long hex)
{
    army* target = gpCombatManager->find_resurrection_target(
        get_controlling_side(), hex, 1);
    if (!target)
        return;
    SAMPLE2 sound;
    if (!gpCombatManager->IsQuickCombat())
        sound = LoadPlaySample(DATA_COMPGEN(
            0x00660af4, resurrectSampleName, "Resurect.wav"));
    gpCombatManager->Resurrect(target, numTroops * 100, false);
    if (!gpCombatManager->IsQuickCombat())
        WaitEndSample(sound, -1);
}

// Original: army::cast_demonic_resurrect; army.cpp:5419
DC_ADDRESS(0x04c084, 0x6c)
MAC_ADDRESS(0x053fc4, 0x70)
void army::cast_demonic_resurrect(long hex)
{
    army* target = gpCombatManager->find_demonic_resurrection_target(
        get_controlling_side(), hex);
    if (!target)
        return;
    gpCombatManager->demonic_resurrection(this, target);
}

// Original: group_has_melee; army.cpp:5433
// DC5437/5455/5473 all count down with i-- > 0. Inlined in the
// spell-validity worker.
DC_ADDRESS(0x04c0f0, 0x64)
MAC_ADDRESS(0x054034, 0x134)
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

// Original: group_has_shooters; army.cpp:5451
DC_ADDRESS(0x04c154, 0x64)
MAC_ADDRESS(0x054168, 0x134)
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

// Original: group_has_dragons; army.cpp:5469
DC_ADDRESS(0x04c1b8, 0x56)
MAC_ADDRESS(0x05429c, 0x54)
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

// Complete's shared spell-validity worker is a desktop addition: the
// older DC is_valid_caliph_spell contains these per-spell tests itself.
// Both reuse the three ordinary group helpers above.
                       // tail-jump from 0x447eb0), retail-only slot
VA(0x00447a80, 0x429)
MAC_ADDRESS(0x0542f0, 0x17c)  // anchor-callee (four call sites, one of them the
bool isCreatureSpellUsefulOnTarget(int spell, const army* target)
{
    if (target->get_spell_time(spell))
        return false;
    long side = gpCombatManager->currControl;
    if (!gpCombatManager->ValidSpellTargetArmy(spell, side, target, true, 1))
        return false;
    switch (spell) {
    case eSpellProtectionFromAir:
    case eSpellProtectionFromFire:
    case eSpellProtectionFromWater:
    case eSpellProtectionFromEarth:
    case eSpellAntiMagic:
    case eSpellMagicMirror: {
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

// Mac retains this helper; the Enchanter calls it twice. Its name is
// inferred. Original bug: `targets` never advances, so the loop tests the
// side's first stack n times instead of each stack once.
MAC_ADDRESS(0x05446c, 0xac)
static bool enchanterSpellHasTarget(int spell)
{
    long side = gpCombatManager->currControl;
    if (akSpellTraits[spell].m_karma < 0)
        side = 1 - side;
    army* targets = gpCombatManager->Armies[side];
    long n = gpCombatManager->numArmies[side];
    while (n-- != 0) {
        if (isCreatureSpellUsefulOnTarget(spell, targets))
            return true;
    }
    return false;
}

// DC public ?is_valid_caliph_spell@@YA_NW4SpellID@@PBVarmy@@@Z proves bool.
VA(0x00447eb0, 0x21)
DC_ADDRESS(0x04c210, 0x164)
MAC_ADDRESS(0x054518, 0x44)
bool is_valid_caliph_spell(SpellID spell, const army* target)
{
    if (!(akSpellTraits[spell].m_flags & SPELL_FLAG_CALIPH_SPELL))
        return false;
    return isCreatureSpellUsefulOnTarget(spell, target);
}

// E:\gamedcs\army.cpp:5546
// Inlined in both callers; no standalone retail body.
DC_ADDRESS(0x04c374, 0x38)
MAC_ADDRESS(0x05455c, 0x68)
long army::get_valid_caliph_spells(const army* target) const
{
    long count = 0;
    for (SpellID spell = 10; spell < kNumSpells; spell++) {
        if (is_valid_caliph_spell(spell, target))
            count++;
    }
    return count;
}

VA(0x00447ee0, 0xF8)
DC_ADDRESS(0x04c3ac, 0xba)
MAC_ADDRESS(0x0545c4, 0xd8)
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
    long pick = Random(1, count);
    for (spell = 10; spell < kNumSpells; spell++) {
        if (is_valid_caliph_spell(spell, target)) {
            if (--pick == 0) {
                // This creature cast uses advanced mastery (2).
                gpCombatManager->CastSpell(spell, hex, 1, -1, eMasteryAdvanced, 6);
                return;
            }
        }
    }
}

// Mac retains this ordinary method after cast_caliph_spell; Windows inlines
// it in cast_spell. The name is inferred.
MAC_ADDRESS(0x05469c, 0x64)
void army::castFaerieDragonSpell(long hex)
{
    if (combatManager::ValidHex(hex))
        gpCombatManager->CastSpell(m_faerieDragonSpell, hex, 1, -1, eMasteryAdvanced,
                                   numTroops * 5);
}

// The Enchanter's per-turn mass-cast roster: (spell, weight) pairs,
// -1-terminated, read from the hash-verified image at 0x6608b8 (.data,
// so the source array was NOT const). Every id lands on an enumerator
// the tree already proves; the weights are the cast's lottery tickets.
DATA(0x006608b8)
static int g_enchanterSpells[] = {
    eSpellHaste,      15,
    eSpellAirShield, 10,
    eSpellSlow,       10,
    eSpellStoneSkin, 15,
    eSpellBloodLust,  5,
    eSpellBless,      15,
    eSpellCure,       10,
    eSpellWeakness,   4,
    -1,
};

// The Enchanter's turn: weigh every table spell that is still valid on
// SOME stack of its target side (negative akSpellTraits m_karma means
// a curse, so the enemy side is scanned), lottery one out by weight,
// pose every able Enchanter on the controlling side for the cast, and
// CastSpell it as a monster cast at expert mastery.
VA(0x00447fe0, 0x27E)
MAC_ADDRESS(0x054700, 0x1f4)
unsigned char army::castEnchanterSpell()
{
    if (!gpCombatManager->can_cast_spells(gpCombatManager->currControl,
                                          false))
        return 0;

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
        return 0;

    long roll = rand() % total;
    for (p = g_enchanterSpells; *p >= 0; p += 2) {
        spell = *p;
        if (enchanterSpellHasTarget(spell))
            roll -= p[1];
        if (roll < 0)
            break;
    }

    if (!gpCombatManager->IsQuickCombat()) {
        long side = get_controlling_side();
        army* stack = gpCombatManager->Armies[side];
        for (long i = 0; i < gpCombatManager->numArmies[side]; i++, stack++) {
            if (stack->armyType == eCreatureEnchanter
                && !stack->IsIncapacitated()
                && !stack->Is(creatureImmobilized)) {
                stack->bShowAttackFrames = 1;
                stack->iShowAttackFrameType = cs_range_r;
            }
        }
        play_sample(SHOOT_SAMPLE);
        gpCombatManager->PowEffect(eSpellEffectNone, 1);
    }
    gpCombatManager->CastSpell(spell, -1, 1, -1, eMasteryExpert, 3);
    return 1;
}

VA(0x00448260, 0x582)
DC_ADDRESS(0x04c468, 0x30e)
MAC_ADDRESS(0x0548f4, 0x4f0)
void army::cast_spell(long hex)
{
    long originalFacing = facing;
    if (!gpCombatManager->IsQuickCombat()) {
        long targetX = gpCombatManager->cell[hex].refX;
        long targetY = gpCombatManager->cell[hex].refY;
        long myX = MidX();
        long myY = MidY();
        unsigned char shouldTurn = 0;
        SetupAnimation();
        if (targetX > myX && facing == 0)
            shouldTurn = 1;
        if ((targetX < myX && facing == 1) || shouldTurn)
            Turn(true);
        gpCombatManager->ResetLimitCreature();
        // Direct side read: DC CastSpell has no get_owning_side call.
        gpCombatManager->MarkCreatureEffect(group, index);
        gpCombatManager->ComputeMaxExtent();
        long dx = targetX - myX;
        long dy = targetY - myY;
        if (dx < 0)
            dx = -dx;
        float angle;
        if (dx == 0) {
            angle = (dy > 0) ? -90 : 90;
        } else {
            angle = static_cast<float>(
                atan(static_cast<double>(dy) / dx)
                * DATA_COMPGEN(0x0063b8f0, missileRadiansToDegrees,
                               57.2957763671875));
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
        long delay = sMonFrameInfo.iAttackStartCycleTime / frames;
        for (currFrameIndex = 0; currFrameIndex < frames;
             currFrameIndex++) {
            gpCombatManager->DrawFrame(true, true, false, delay, true, true);
        }
        currFrameIndex = frames - 1;
    }
    sMonInfo.m_hasSpell--;
    switch (armyType) {
    case eCreatureArchangel:
        cast_resurrect(hex);
        break;
    case eCreaturePitLord:
        cast_demonic_resurrect(hex);
        break;
    case eCreatureMasterGenie:
        cast_caliph_spell(hex);
        break;
    case eCreatureFaerieDragon:
        castFaerieDragonSpell(hex);
        break;
    case eCreatureStormElemental:
        gpCombatManager->CastSpell(eSpellProtectionFromAir, hex, 1, -1,
                                   eMasteryAdvanced, 6);
        break;
    case eCreatureIceElemental:
        gpCombatManager->CastSpell(eSpellProtectionFromWater, hex, 1, -1,
                                   eMasteryAdvanced, 6);
        break;
    case eCreatureEnergyElemental:
        gpCombatManager->CastSpell(eSpellProtectionFromFire, hex, 1, -1,
                                   eMasteryAdvanced, 6);
        break;
    case eCreatureMagmaElemental:
        gpCombatManager->CastSpell(eSpellProtectionFromEarth, hex, 1, -1,
                                   eMasteryAdvanced, 6);
        break;
    case eCreatureOgreMage:
        gpCombatManager->CastSpell(eSpellBloodLust, hex, 1, -1, eMasteryAdvanced, 6);
        break;
    }
    WaitSample(SHOOT_SAMPLE);
    gpCombatManager->Extent = heroWindowManager::NullLimits;
    if (originalFacing != facing
        && !gpCombatManager->IsQuickCombat())
        Turn(true);
}

VA(0x004487f0, 0x43)
MAC_ADDRESS(0x054de4, 0x5c)
int army::getMagicMirrorChance() const
{
    int effect = 0;
    if (get_spell_time(eSpellMagicMirror) > 0)
        effect = backlash_chance;
    if (armyType == eCreatureFaerieDragon) {
        const TSpellTraits* mirrorTraits =
            &akSpellTraits[eSpellMagicMirror];
        int current = effect;
        int innate = mirrorTraits->m_mastery_bonus[0];
        const int& selected = current < innate ? innate : current;
        return selected;
    }
    return effect;
}

VA(0x00448840, 0x26F)
DC_ADDRESS(0x04c778, 0xb4)
MAC_ADDRESS(0x054e40, 0xd8)
void army::consider_attack(const army* enemy, long value, long attack_distance)
{
    long turns;
    if (!GetSpeed()) {
        turns = 1;
    } else {
        turns = (attack_distance + GetSpeed() - 1) / GetSpeed();
        if (turns < 1)
            turns = 1;
    }
    if (turns == 1)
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
long army::get_multi_head_directions(long our_hex, const army* enemy,
                                     long enemy_hex) const
{
    long mask = 0xff;
    if (!Is(creatureDoubleWide))
        mask = 0x3f;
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
long army::get_AI_target_time(long speed) const
{
    if (can_shoot(NULL))
        return 1;
    if (!speed)
        return 1;
    long turns = (AI_target_distance + speed - 1) / speed;
    if (turns < 1)
        return 1;
    return turns;
}

VA_COMPGEN(0x00448d30, 0x36, VECTOR_ERASE, army)

VA(0x00448cd0, 0x4B)
DC_ADDRESS(0x04c918, 0x50)
MAC_ADDRESS(0x055028, 0x6c)
int army::GetSpeed() const
{
    int speed = sMonInfo.speed;
    if (spellInfluence[eSpellSlow]) {
        if (Is(creatureSiegeWeapon))
            return 0;
        speed = static_cast<long>(speed * slowPenalty);
        if (speed <= 0)
            speed = 1;
    }
    return speed;
}

// army.obj's retained TResourceHandle<sample> default-constructor COMDAT.
VA_COMPGEN(0x00448d20, 0x9, CLASS_CTOR, TResourceHandle)

VA_COMPGEN(0x004490b0, 0x73, DEQUE_FREEFRONT, int)

VA_COMPGEN(0x00449130, 0x8E, DEQUE_FREEBACK, int)

// COMDAT pairing: deque<int>::erase(first, last).
VA_COMPGEN(0x00448db0, 0x2FE, DEQUE_ERASE, int)

// COMDAT pairing: vector<army*>::clear.
VA_COMPGEN(0x00448d70, 0x3D, VECTOR_CLEAR, army)

// COMDAT pairing: deque<int>::iterator::operator++ (0x449230, +4) and
// ::operator-- (0x449270, -4).
VA_COMPGEN(0x00449230, 0x33, DEQUE_ITERATOR_INC, int)

VA_COMPGEN(0x00449270, 0x33, DEQUE_ITERATOR_DEC, int)
