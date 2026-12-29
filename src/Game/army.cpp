#include "era.h"
#include "era_rule_battle.h"
#include "era_profile.h"
#include "era_demolition.h"
#include "era_career.h"
#include "era_attack_choice.h"
#include "era_henchmen.h"
#include "era_creatures.h"
#include "era_challenge.h"
#include "era_mastery.h"
#include "era_arcana.h"
#include "era_officers.h"
#include "era_field_training.h"
#include "era_hits.h"
#include "era_health_bars.h"
#include "era_engineering.h"
#include "era_modes.h"
#include "era_field.h"
#include "era_training.h"
#include "era_machines.h"
#include "era_instinct.h"
#include "era_commanders.h"
#include "era_actions.h"
#include "era_battle.h"
#include "era_skills.h"
#include "era_achievements.h"
#include "era_magic.h"
#include "era_ranks.h"
#include "era_talents.h"
#include "era_gear.h"
#include "era_neutral.h"
#include "era_repairs.h"
#include "era_site_battle.h"
#include "terrain.h"
#include "struct.h"
#include "includes.h"

#include <algorithm>
#include <limits.h>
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

i32 giWalkingFrom = combatManager::INVALID_HEX_INDEX;
i32 giWalkingFrom2 = combatManager::INVALID_HEX_INDEX;
i32 giWalkingTo = combatManager::INVALID_HEX_INDEX;
i32 giWalkingTo2 = combatManager::INVALID_HEX_INDEX;
// RingIndex gives a direction's position in the clockwise walk.
// RingOrder maps that position back to a direction (see get_clockwise).
i32 g_wideDirectionRingIndex[COMBAT_DIRECTION_WIDE_COUNT] = {
    0, 1, 2, 4, 5, 6, 7, 3
};
ECombatDirection g_wideDirectionRingOrder[COMBAT_DIRECTION_WIDE_COUNT] = {
    COMBAT_DIRECTION_NORTHEAST, COMBAT_DIRECTION_EAST,
    COMBAT_DIRECTION_SOUTHEAST, COMBAT_DIRECTION_WIDE_LOWER,
    COMBAT_DIRECTION_SOUTHWEST, COMBAT_DIRECTION_WEST,
    COMBAT_DIRECTION_NORTHWEST, COMBAT_DIRECTION_WIDE_UPPER
};
i32 giWalkingYMod = 0;

#ifdef min
#undef min
#endif
#ifdef max
#undef max
#endif

army::army()
{
    stdIcon = NULL;
    missileIcon = NULL;
    image_height = 0;
    gridIndex = 0;
    for (i32 i = 0; i < MAX_SAMPLES; i++) {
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
    // Some rules of WoG read the rank of a spell that nobody has cast yet.
    memset(spell_level, 0, sizeof(spell_level));
    // BattleQueue reads these even before the first cast.
    prayerBonus = tailwindBonus = 0;
}

army::~army()
{
}

// Royal griffins use a large fixed count for unlimited retaliation.
void army::set_retaliation_count()
{
    retaliationCount = 1 + Era::commanderRetals(this);
    if (armyType == eCreatureGriffin)
        retaliationCount++;
    if (armyType == eCreatureRoyalGriffin)
        retaliationCount = 5000;
    i32 counters = Era::siteRetaliations(*this);
    if (counters)
        retaliationCount = counters;
    if (spellInfluence[eSpellCounterstroke])
        retaliationCount += counterstrokeBonus;
    retaliationCount += Era::extraReplies(armyType);
    if (Is(creatureSiegeWeapon))
        retaliationCount = 0;
}

void army::play_sample(army::TSampleID id)
{
    if (gpCombatManager->IsQuickCombat())
        return;
    if (armySample[id])
        gpSoundManager->MemorySample(armySample[id]);
}

void army::stop_sample(army::TSampleID id)
{
    if (gpCombatManager->IsQuickCombat())
        return;
    if (armySample[id])
        gpSoundManager->StopSample(armySample[id]->memSample.memHSample);
}

void army::WaitSample(army::TSampleID which)
{
    if (gpCombatManager->IsQuickCombat())
        return;
    if (armySample[which])
        gpSoundManager->WaitSample(armySample[which]->memSample.memHSample);
}

// Reset transient combat state before assigning this stack to a battle.
void army::InitClean()
{
    for (i32 i = 0; i < MAX_SAMPLES; i++) {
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
    eraManeuver = false;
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

void army::initialize(TCreatureType type, i32 number, const hero* owner,
                      ECombatSide new_group, i32 new_index, i32 new_grid_index,
                      const TCreatureTypeTraits* traits)
{
    InitClean();
    armyType = type;
    numTroops = number;
    iDrawPriority = combatManager::DP_NORMAL;
    sMonInfo = traits ? *traits : akCreatureTypeTraits[type];
    // Slayer works on everyone, for the computer's choice of spells as well.
    if (Era::reMagic())
        sMonInfo.attributes = (sMonInfo.attributes | creatureKing1) & ~(creatureKing2 | creatureKing3);
    sMonInfo.townType = gpGame->get_creature_alignment(type);
    if (owner != NULL)
        owner->applyCreatureStatBonuses(type, &sMonInfo);
    if (owner && type != eCreatureArrowTower && Era::freeAttack(owner))
        sMonInfo.attributes |= creatureFreeAttack;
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
    facing = initial_combat_facing(new_group);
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
void army::Init(TCreatureType armyId, i32 newNumTroops, const hero* owner, ECombatSide side,
                i32 inIndex, i32 iGridIndex, i32 iOrigPos, const TCreatureTypeTraits* traits, bool keepSpawn)
{
    initialize(armyId, newNumTroops, owner, side, inIndex,
               iGridIndex, traits);
    if (!keepSpawn) {
        Era::startStack(*this);
        Era::resetRoundMarks(*this);
    }
    if (gpCombatManager->ValidHex(gridIndex)) {
        hexcell* cell = &gpCombatManager->cell[gridIndex];
        cell->armyGroup = static_cast<i8>(group);
        cell->armyIndex = static_cast<i8>(index);
        cell->partOfDouble = -1;
        if (Is(creatureDoubleWide)) {
            hexcell& back_cell =
                gpCombatManager->cell[gridIndex + OffsetToFront()];
            back_cell.armyGroup = static_cast<i8>(group);
            back_cell.armyIndex = static_cast<i8>(index);
            back_cell.partOfDouble = facing != FACING_LEFT;
            cell->partOfDouble = facing == FACING_LEFT;
        }
        add_aura();
    }
    origPos = iOrigPos;
    Era::clearOfficerSlot(*this);
    // A deliberate change of shape keeps the guard's training and
    // abilities. Only a new occupant joins the defense.
    if (!keepSpawn)
        Era::clearGuard(*this);
    Era::masterStack(*this);
    set_retaliation_count();
    Era::sail(*this);
    if (!keepSpawn)
        Era::joinDefense(*this);
}

// Keep the occupant in the same slot through the change. There is no
// death, corpse, fresh summon, new activation or extra retaliation.
void army::changeForm(TCreatureType form, i32 count)
{
    const u32 flags = sMonInfo.attributes & (creatureDone | creatureWaiting | creatureMorale);
    const bool activated = reset_this_round;
    const bool maneuver = eraManeuver;
    const i32 replies = retaliationCount;
    const i32 mirror = iMirrorDestIndex;
    const i32 anchor = Is(creatureDoubleWide) && facing != initial_combat_facing(group)
        ? get_second_grid_index() : gridIndex;
    CancelAllSpells();
    remove_binding();
    remove_aura();
    gpCombatManager->RemoveArmyFromGrid(*this);
    Init(form,count,gpCombatManager->Heroes[group],group,index,anchor,origPos,NULL,true);
    LoadResources();
    sMonInfo.attributes |= flags;
    reset_this_round = activated;
    eraManeuver = maneuver;
    iMirrorDestIndex = mirror;
    Era::bareRank(*this);
    retaliationCount = replies;
    Era::instinctTurn(*this);
}

// WoG's table (0x79FDC0) goes on with its own creatures and the Commanders,
// both kinds of each town.
static const char* missileSpriteName(TCreatureType type)
{
    switch (type) {
    case eCreatureLightCrossbowman:
    case eCreatureHeavyCrossbowman:
    case eCreatureCentaur:
    case eCreatureEliteCentaur:
        return "plcbowx.def";
    case eCreatureMonk:
    case eCreatureZealot:
    case eCreatureSorceress:
        return "cprzeax.def";
    case eCreatureWoodElf:
    case eCreatureGrandElf:
    case eCreatureSharpshooter:
    case eCreatureSylvanCentaur:
        return "pelfx.def";
    case eCreatureMasterGremlin:
        return "cprgre.def";
    case eCreatureMage:
    case eCreatureArchMage:
    case eCreatureEnchanter:
    case eCreatureBeholder:
    case eCreatureEvilEye:
    case eCreatureArcticSharpshooter:
        return "pmagex.def";
    case eCreatureHalfling:
        return "Phalf.def";
    case eCreatureGreaterTitan:
    case eCreatureStormElemental:
    case eCreatureLordOfThunder:
        return "cprgtix.def";
    case eCreatureGog:
    case eCreatureMagog:
    case eCreatureLavaSharpshooter:
        return "cprgogx.def";
    case eCreatureLich:
    case eCreaturePowerLich:
    case eCreatureWarZealot:
        return "PLICH.def";
    case eCreatureDracolich:
        return "ZShot195.def";
    case eCreatureMedusa:
    case eCreatureMedusaQueen:
        return "pmedusx.def";
    case eCreatureOrc:
    case eCreatureOrcChieftain:
        return "porchx.def";
    case eCreatureCyclops:
    case eCreatureCyclopsLord:
        return "PCYCLBX.def";
    case eCreaturePrimitiveLizardman:
    case eCreatureAdvancedLizardman:
        return "pplizax.def";
    case eCreatureBallista:
        return "SMBalx.def";
    case eCreatureCatapult:
        return "SMCatx.def";
    case eCreatureIceElemental:
        return "PiceE.def";
    default:
        if (type >= eCreatureCommanderAttacker && type < eCreatureCommanderAttacker + 2 * kNumTownTypes) {
            static const char* const missiles[kNumTownTypes] = {
                "plcbowx.def", "cprzeax.def", "pmedusx.def", "cprgogx.def", "cprzeax.def",
                "cprgogx.def", "pelfx.def", "cprgogx.def", "pmagex.def" };
            return missiles[(type - eCreatureCommanderAttacker) % kNumTownTypes];
        }
        // Expansion ranged stacks without a dedicated missile use an arrow.
        if (type >= eCreatureSupremeArchangel)
            return "plcbowx.def";
        // Arrow towers shoot through KeepAttack and have no stack missile.
        return NULL;
    }
}

void army::LoadResources()
{
    if (gpCombatManager->IsQuickCombat())
        return;

    sMonFrameInfo = gMonFrameInfo[armyType];
    origWalkCycleTime = sMonFrameInfo.iWalkCycleTime;

    if (!Is(creatureSiegeWeapon)) {
        sprintf(gText, "%smove.82M",
                sMonInfo.cSamplePrefix);
        armySample[WALK_SAMPLE] = ResourceManager::GetSample(gText);
    } else {
        armySample[WALK_SAMPLE] = NULL;
    }

    if (armyType == eCreatureBallista)
        sprintf(gText, "%sshot.82M",
                sMonInfo.cSamplePrefix);
    else if (Is(creatureSiegeWeapon))
        sprintf(gText, "%swnce.82M",
                sMonInfo.cSamplePrefix);
    else
        sprintf(gText, "%sattk.82M",
                sMonInfo.cSamplePrefix);
    armySample[ATTACK_SAMPLE] = ResourceManager::GetSample(gText);

    sprintf(gText, "%swnce.82M",
            sMonInfo.cSamplePrefix);
    armySample[WINCE_SAMPLE] = ResourceManager::GetSample(gText);

    sprintf(gText, "%skill.82M",
            sMonInfo.cSamplePrefix);
    armySample[DIE_SAMPLE] = ResourceManager::GetSample(gText);

    if (Is(creatureSiegeWeapon))
        sprintf(gText, "%swnce.82M",
                sMonInfo.cSamplePrefix);
    else
        sprintf(gText, "%sdfnd.82M",
                sMonInfo.cSamplePrefix);
    armySample[DEFEND_SAMPLE] = ResourceManager::GetSample(gText);

    // Retail bug: The Faerie Dragon is missing here. Its casting sound
    // ships with the game but is never loaded, so it casts without it.
    if (Is(creatureShootingArmy) || armyType == eCreatureCaliph
#if HOMM3_FIX_BUGS
        || armyType == eCreatureFaerieDragon
#else
        // "game bug fixes extended.dll" (0x43D8DE).
        || (armyType == eCreatureFaerieDragon && Era::plugins())
#endif
        || armyType == eCreatureOgreMage) {
        sprintf(gText, "%sshot.82M",
                sMonInfo.cSamplePrefix);
        armySample[SHOOT_SAMPLE] = ResourceManager::GetSample(gText);
    } else {
        armySample[SHOOT_SAMPLE] = NULL;
    }

    if (armyType == eCreatureVampire
        || armyType == eCreatureNosferatu
        || Era::isDevil(armyType)) {
        sprintf(gText, "%sext1.82M",
                sMonInfo.cSamplePrefix);
        armySample[PRE_WALK_SAMPLE] = ResourceManager::GetSample(gText);
        sprintf(gText, "%sext2.82M",
                sMonInfo.cSamplePrefix);
        armySample[POST_WALK_SAMPLE] = ResourceManager::GetSample(gText);
    } else {
        armySample[PRE_WALK_SAMPLE] = NULL;
        armySample[POST_WALK_SAMPLE] = NULL;
    }

    for (i32 i = 0; i < MAX_SAMPLES; i++) {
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

    // Commanders have one at hand: they may learn to shoot later (0x43DA74).
    const char* missileName = Is(creatureShootingArmy) || Era::commanderUnit(armyType)
        ? missileSpriteName(armyType) : NULL;
    missileIcon = missileName ? ResourceManager::GetSprite(missileName) : NULL;
}

void army::SetLuck(const hero* ownerHero, const armyGroup* ownerGroup,
                   const town* ownerTown, const hero* otherHero,
                   const armyGroup* otherGroup, TSpecialTerrainType magicTerrain)
{
    i32 luck = 0;
    if (magicTerrain == MAGIC_TERRAIN_CURSED_GROUND) {
        // Cursed ground cancels luck.
    } else if (!Era::plugins()
               && ((ownerHero && ownerHero->IsWieldingArtifact(
                        eArtifactHourglassOfTheEvilHour))
                   || (otherHero && otherHero->IsWieldingArtifact(
                        eArtifactHourglassOfTheEvilHour)))) {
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
        // In ERA the Hourglass takes away good luck only.
        if (Era::plugins() && luck > 0
            && ((ownerHero && ownerHero->IsWieldingArtifact(
                     eArtifactHourglassOfTheEvilHour))
                || (otherHero && otherHero->IsWieldingArtifact(
                     eArtifactHourglassOfTheEvilHour))))
            luck = 0;
    }
    iLuck = luck - Era::omen(this);
}

// Windows passes a separate flag for the Angelic Alliance.
void army::SetMorale(const hero* ownerHero, const armyGroup* ownerGroup,
                     const town* ownerTown, const hero* otherHero,
                     const armyGroup* otherGroup, TSpecialTerrainType magicTerrain,
                     bool hasAngelicAlliance)
{
    i32 morale = 0;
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
        morale += Era::masterMorale(*this);

        if (magicTerrain == MAGIC_TERRAIN_HOLY_GROUND) {
            i32 alignment = classifyTownAlignment(sMonInfo.townType);
            if (alignment == moralAlignmentGood)
                ++morale;
            else if (alignment == moralAlignmentEvil)
                --morale;
        } else if (magicTerrain == MAGIC_TERRAIN_EVIL_FOG) {
            i32 alignment = classifyTownAlignment(sMonInfo.townType);
            if (alignment == moralAlignmentGood)
                --morale;
            else if (alignment == moralAlignmentEvil)
                ++morale;
        }

        if ((armyType == eCreatureMinotaur
             || armyType == eCreatureMinotaurKing || Era::cheerfulTalent(this)
             || Era::relicMorale(ownerHero,*this)) && morale < 1) {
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
void army::DrawToBuffer(i32 x, i32 y, i32 bNumBoxOnly)
{
    if (gpCombatManager->bBattleOver != 0)
        return;
    if (gpCombatManager->IsQuickCombat())
        return;
    i32 powX;
    i32 powY;

    y += ySpecialMod;
    x += xSpecialMod;
    if (currFrameType == cs_walk && !Is(creatureFlyingArmy)) {
        i32 stepY;
        i32 stepX;
        i32 numFrames = stdIcon->GetNumFrames(currFrameType);
        stepY = currFrameIndex * COMBAT_HEX_ROW_STEP / numFrames;
        stepX = currFrameIndex * COMBAT_HEX_WIDTH / numFrames;
        switch (walkDirection) {
        case COMBAT_DIRECTION_NONE:
        case COMBAT_DIRECTION_WIDE_COUNT:
            break;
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
        Era::woundSeen(*this);
        i32 iFrameColor = 0;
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

        i32 ulx;
        if (facing == FACING_LEFT)
            ulx = x - (stdIcon->GetWidth() - OFFSET_X);
        else
            ulx = x - OFFSET_X;
        i32 drawY = y - OFFSET_Y;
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
        const i32 NUMBOX_WIDTH = 30;
        const i32 NUMBOX_HEIGHT = 15;
        i32 xoff;
        i32 yoff;
        i32 hex_off = 1;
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
        i32 neighborIndex = gridIndex + (facing == FACING_LEFT ? -hex_off : hex_off);
        if ((gpCombatManager->cell[neighborIndex].HasArmy()
             && !gpCombatManager->cell[neighborIndex].get_army()->IsMoving)
            || (gpCombatManager->cell[neighborIndex].attributes & hexcell::IS_BLOCKED)) {
            xoff -= (COMBAT_HEX_WIDTH + NUMBOX_WIDTH) / 2;
            yoff = -NUMBOX_HEIGHT;
        } else {
            xoff += sMonFrameInfo.iExtraNumTroopsXOffset;
        }
        i32 numboxX = x + (facing == FACING_LEFT ? -xoff : xoff);
        i32 numboxY = y + yoff;
        Era::healthBar(*this, numboxX, numboxY);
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
            char text[12];
            Era::countText(text,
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
double army::ComputeKarma() const
{
    if (numSpellInfluences == 0)
        return 0.0;
    i32 sum = 0;
    i32 absSum = 0;
    for (i32 i = 0; i < kNumSpellsAndCreatureEffects; i++) {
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
bool add_item(army_array& array, army* arg)
{
    if (std::find(array.begin(), array.end(), arg) == array.end()) {
        array.push_back(arg);
        return true;
    }
    return false;
}

// Remove the last occurrence.
void erase_item(army_array& array, const army* arg)
{
    u32 i = array.size();
    while (i-- != 0) {
        if (array[i] == arg) {
            array.erase(array.begin() + i);
            return;
        }
    }
}

// For each unicorn, link its controller's allies to it in both directions.
void army::add_aura()
{
    for (i32 i = attack_direction_count(); i-- > 0; ) {
        i32 hex = get_adjacent_hex(ECombatDirection(i));
        if (!gpCombatManager->ValidHex(hex))
            continue;
        army* other = gpCombatManager->cell[hex].get_army();
        if (!other)
            continue;

        if ((other->armyType == eCreatureUnicorn
             || other->armyType == eCreatureWarUnicorn || Era::shelterTalent(other))
            && other->get_controlling_side() == get_owning_side()
            && !other->Is(creatureDead)) {
            add_item(other->aura_clients, this);
            add_item(aura_sources, other);
        }
        if ((armyType == eCreatureUnicorn
             || armyType == eCreatureWarUnicorn || Era::shelterTalent(this))
            && other->get_owning_side() == get_controlling_side()
            && !other->Is(creatureDead)) {
            add_item(other->aura_sources, this);
            add_item(aura_clients, other);
        }
    }
}

// Each affected stack also keeps a list of the sources of its aura.
void army::remove_aura()
{
    i32 i = aura_sources.size();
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
void army::remove_binding()
{
    i32 i = bound_armies.size();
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
void army::Walk(ECombatDirection direction, bool end_walk, bool initial_walk)
{
    if (initial_walk)
        SetupAnimation();
    if (NeedToTurn(direction))
        Turn(initial_walk);
    i32 next_cell = GetAdjacentCellIndex(gridIndex, direction);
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
void army::animate_missile(army* armyToAttack)
{
    if (gpCombatManager->IsQuickCombat())
        return;

    i32 startX;
    i32 startY;
    i32 destX = armyToAttack->MidX();
    i32 destY = armyToAttack->MidY();
    gpCombatManager->ResetLimitCreature();
    gpCombatManager->MarkCreatureEffect(group, index);
    gpCombatManager->ComputeMaxExtent();

    i32 missileFrame;
    combatManager::GetMissileStartingPosition(armyType,
                               gpCombatManager->cell[gridIndex].refX,
                               gpCombatManager->cell[gridIndex].refY,
                               facing, destX, destY, missileIcon,
                               &startX, &startY, &currFrameType,
                               &missileFrame);
    currFrameIndex = 0;
    play_sample(SHOOT_SAMPLE);

    i32 iTtlFrames = sMonFrameInfo.iAttackFrames > 0
                         ? sMonFrameInfo.iAttackFrames
                         : stdIcon->GetNumFrames(currFrameType);
    i32 delay = sMonFrameInfo.iAttackStartCycleTime / iTtlFrames;
    for (currFrameIndex = 0; currFrameIndex < iTtlFrames; currFrameIndex++) {
        gpCombatManager->DrawFrame(true, true, false, delay, true, true);
    }
    currFrameIndex--;

    i32 deltaX = destX - startX;
    i32 deltaY = destY - startY;
    i32 arrowtraveldist = static_cast<i32>(sqrt(
        static_cast<double>(deltaX * deltaX + deltaY * deltaY)));

    if (armyType == eCreatureEnchanter) {
        gpCombatManager->shoot_magic_arrow(startX, startY, armyToAttack);
    } else if (Is(creatureShootsRay)) {
        GameTime::Delay(static_cast<i32>(
            115.0f * combatManager::CombatSpeedMod[gConfig.iCombatSpeed]));
        i32 color;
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
        i32 width = missileIcon->GetWidth();
        i32 height = missileIcon->GetHeight();

        i32 nframes = (arrowtraveldist + ARROW_STEP / 2) / ARROW_STEP;
        i32 addX;
        i32 addY;
        if (nframes > 0) {
            addX = deltaX / nframes;
            addY = deltaY / nframes;
        } else {
            addX = deltaX;
            addY = deltaY;
        }
        i32 x = startX - width / 2;
        i32 y = startY - height / 2;

        Bitmap16Bit saved(width, height);
        SLimitData update_area = heroWindowManager::NullLimits;
        const i32 ARROW_PERIOD = static_cast<i32>(
            33.0f * combatManager::CombatSpeedMod[gConfig.iCombatSpeed]);

        for (i32 arrowFrame = 0; arrowFrame < nframes; arrowFrame++) {
            u32 next_frame_time =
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
            gpWindowManager->UpdateScreen(update_area);
            GameTime::DelayTil(next_frame_time);
        }
        saved.Draw(0, 0, width, height, gpWindowManager->screenBitmap, x, y, false);
        gpWindowManager->UpdateScreen(x, y, width, height);
    }
}

// A single extra ballista shot consumes neither the unit's normal
// turn nor its ammunition. Keep ordinary damage and kill accounting.
void army::openingShot(army* target)
{
    i32 savedLuck=iLuck, savedMorale=iMorale, oldStatus=iLuckStatus;
    i32 shots=sMonInfo.numShots;
    iLuck=iMorale=iLuckStatus=0;
    sMonInfo.numShots=1;
    range_attack(target);
    sMonInfo.numShots=shots;
    iLuck=savedLuck;
    iMorale=savedMorale;
    iLuckStatus=oldStatus;
}

void army::shootAt(army* target)
{
    range_attack(target);
}

void army::followUp(army* target)
{
    ECombatDirection direction = get_attack_direction(target);
    if (direction != COMBAT_DIRECTION_NONE)
        do_attack(target, direction, Era::StrikeExtraCounter);
}

void army::strikeBack(army* target)
{
    do_attack(target, COMBAT_DIRECTION_NORTHEAST, Era::StrikeExtraCounter);
}

// Hit each stack only once in the seven-hex blast. A lich's death
// cloud spares non-living stacks outside the target hex.
void army::range_attack(army* armyToAttack, Era::StrikeRole role, i32 ordinal)
{
    Era::aimAt(armyToAttack);
    const Era::StrikeFrame blow(this, armyToAttack, true, role, ordinal);
    CheckLuck();
    animate_missile(armyToAttack);
    if (!get_owner() || !get_owner()->IsWieldingArtifact(eArtifactAmmoCart)
        || !Era::machineEnabled(*get_owner(), eCreatureAmmoCart))
        sMonInfo.numShots--;
    i32 landed = 0;
    const bool blast = armyType == eCreatureMagog || Era::deathCloud(armyType);
    if (armyType == eCreatureMagog) {
        TSpellEffectID effect_id = akSpellTraits[eSpellSpontaneousCombustion].m_effect;
        if (effect_id != eSpellEffectNone
            && !gpCombatManager->IsQuickCombat()) {
            launch_sample(akSpellTraits[eSpellSpontaneousCombustion].m_sample);
            CSprite* spr =
                ResourceManager::GetSprite(akSpellEffectTraits[effect_id]
                                               .m_name);
            i32 x = armyToAttack->MidX() - spr->GetWidth() / 2;
            i32 y = armyToAttack->MidY() - spr->GetHeight() / 2;
            for (i32 frame = 0; frame < spr->GetNumFrames(); frame++) {
                gpCombatManager->DrawFrame(false, false, false,
                    combatManager::BASE_COMBAT_ANIMATION_PERIOD, true, true);
                gpCombatManager->DrawSpellEffect(spr, frame, x, y, false, false);
                gpCombatManager->UpdateCombatArea();
            }
            gpCombatManager->DrawFrame();
            ResourceManager::Dispose(spr);
        }
        gpCombatManager->ClearEffects();
        i32 total_killed = 0;
        i32 total_damage = 0;
        army* first = NULL;
        bool multiple_targets = false;
        // Retail bug: nothing leaves out the Magogs themselves. With the
        // Bow of the Sharpshooter they can shoot a stack next to them and
        // burn in their own fire. A target of one hex is hit last, only by
        // the ones that are left.
        for (i32 i = 0; i < COMBAT_DIRECTION_COUNT + 1; i++) {
            i32 hex = i == COMBAT_DIRECTION_COUNT
                           ? targetCellIndex
                           : GetAdjacentCellIndexNoArmy(targetCellIndex, ECombatDirection(i));
            hexcell* cell = &gpCombatManager->cell[hex];
            if (gpCombatManager->ValidHex(hex) && cell->HasArmy()) {
                const i32 index = cell->armyIndex;
                i32 group = cell->armyGroup;
                army* a = cell->get_army();
                i32 killed;
                i32 damage;
                if (gpCombatManager->ArmyEffected[group][index] == 0) {
                    gpCombatManager->ArmyEffected[group][index] = true;
                    if (first == NULL)
                        first = a;
                    else if (first->armyType != a->armyType)
                        multiple_targets = true;
                    DamageEnemy(a, &damage, &killed, true, a != armyToAttack, NULL,
                                a == armyToAttack ? &landed : NULL);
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
    } else if (blast) {
        TSpellEffectID effect = akSpellTraits[eSpellDeathCloud].m_effect;
        if (effect != eSpellEffectNone
            && !gpCombatManager->IsQuickCombat()) {
            launch_sample(akSpellTraits[eSpellDeathCloud].m_sample);
            CSprite* spr =
                ResourceManager::GetSprite(akSpellEffectTraits[effect]
                                               .m_name);
            i32 x = armyToAttack->MidX() - spr->GetWidth() / 2;
            i32 y = armyToAttack->MidY() - spr->GetHeight() / 2;
            for (i32 frame = 0; frame < spr->GetNumFrames(); frame++) {
                gpCombatManager->DrawFrame(false, false, false,
                    combatManager::DEFAULT_FRAME_DELAY, true, true);
                gpCombatManager->DrawSpellEffect(spr, frame, x, y, false, false);
                gpCombatManager->UpdateCombatArea();
            }
            gpCombatManager->DrawFrame();
            ResourceManager::Dispose(spr);
        }
        gpCombatManager->ClearEffects();
        i32 total_killed = 0;
        i32 total_damage = 0;
        army* first = NULL;
        bool multiple_targets = false;
        for (i32 i = 0; i < COMBAT_DIRECTION_COUNT + 1; i++) {
            i32 hex = i == COMBAT_DIRECTION_COUNT
                           ? targetCellIndex
                           : GetAdjacentCellIndexNoArmy(targetCellIndex, ECombatDirection(i));
            hexcell* cell = &gpCombatManager->cell[hex];
            if (gpCombatManager->ValidHex(hex) && cell->HasArmy()) {
                const i32 index = cell->armyIndex;
                const i32 group = cell->armyGroup;
                army* a = cell->get_army();
                i32 killed;
                i32 damage;
                if ((i == COMBAT_DIRECTION_COUNT || a->Is(creatureAlive))
                    && gpCombatManager->ArmyEffected[group][index] == 0) {
                    gpCombatManager->ArmyEffected[group][index] = true;
                    DamageEnemy(a, &damage, &killed, true, a != armyToAttack, NULL,
                                a == armyToAttack ? &landed : NULL);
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
        i32 iDamage;
        i32 iKilled;
        // Capture the shield and occupied hexes before a lethal hit can
        // tear down the front stack's spell influences and grid entry.
        army* rear = Era::piercingTarget(*gpCombatManager, *this, *armyToAttack);
        DamageEnemy(armyToAttack, &iDamage, &iKilled, true, false, NULL, &landed);
        if (landed && rear && rear->numTroops > 0) {
            i32 damage, killed;
            DamageEnemy(rear, &damage, &killed, true, true, NULL, NULL, max(1,landed/2));
            gpCombatManager->damage_message(GetName(), numTroops, damage, rear, killed);
        }
        gpCombatManager->PowEffect(eSpellEffectNone, 0);
        castAfterHit(true, armyToAttack);
        Era::talentHit(*this, armyToAttack);
        gpCombatManager->damage_message(GetName(), numTroops, iDamage,
                                        armyToAttack, iKilled);
    }
    if (landed)
        Era::instinctHit(*this, *armyToAttack, true, role != Era::StrikeOrdinary);
    if (!blast) {
        // Neither the fire of a Magog nor the cloud of a Lich gets here (0x43FAD9).
        Era::afterHit(this, armyToAttack, true);
        if (!gpCombatManager->IsQuickCombat())
            WaitSample(SHOOT_SAMPLE);
    }
    if (armyType!=eCreatureBallista)
        Era::machineShot(this,armyToAttack);
    if (Era::plugins())
        iLuckStatus = 0;
}

// Turn to face the target, fire, then restore the original facing.
void army::range_attack()
{
    yModify = NULL;
    if (groupToAttack < 0 || indexToAttack < 0)
        return;
    army* target = &gpCombatManager->Armies[groupToAttack][indexToAttack];
    if (armyType == eCreatureArrowTower) {
        // A Gold Tower Arrow adds volleys only while the target survives.
        // Rebirth still runs once, after the tower has finished firing.
        const i32 shots = Era::towerShots(*gpCombatManager);
        for (i32 shot = 0; shot < shots; ++shot) {
            gpCombatManager->KeepAttack(indexToAttack);
            if (target->numTroops <= 0 || target->Is(creatureDead))
                break;
        }
        return;
    }
    // In ERA only a stack that attacks in rage recovers from it. A rage
    // caused by the blow it strikes, or by the answer, stays.
    const bool berserk = spellInfluence[eSpellBerserk] != 0;
    i32 targetX = gpCombatManager->cell[target->gridIndex].refX;
    i32 ourHex = get_second_grid_index();
    i32 ourX = gpCombatManager->cell[ourHex].refX;
    const EFacing oldFacing = facing;
    if (targetX > ourX && facing != FACING_RIGHT) {
        SetupAnimation();
        Turn(true);
    }
    if (targetX < ourX && facing != FACING_LEFT) {
        SetupAnimation();
        Turn(true);
    }
    i32 ordinal = 0;
    range_attack(target, Era::StrikeOrdinary, ++ordinal);
    // Retail bug: The second volley does not ask for another shot, so a
    // stack with one shot left still shoots twice.
    // ERA asks for ammunition again before the second shot.
    if (!eraManeuver && target->numTroops>0 && Is(creatureTwoAttacks)
        && (!Era::plugins() || sMonInfo.numShots > 0))
        range_attack(target, Era::StrikeOrdinary, ++ordinal);
    if (armyType == eCreatureBallista && target->numTroops > 0 && get_controller()
        && get_controller()->SSLevel[eSecSkillBattlefieldBallistics] > eMasteryBasic
        && (!Era::plugins() || sMonInfo.numShots > 0))
        range_attack(target, Era::StrikeOrdinary, ++ordinal);
    while (Era::moreStrikes(this, target, true))
        range_attack(target, Era::StrikeOrdinary, ++ordinal);
    if (facing != oldFacing) {
        SetupAnimation();
        Turn(true);
    }
    if (berserk || !Era::plugins())
        CancelSpellType(ARMY_CANCEL_SPELLS_AFTER_ATTACK);
    if (Era::strikeResponse(this, target, true)) {
        // Option 350:68-75 and BattleStack_Shoot (9999 era:2818) aim a
        // single shot. The answer does not end the Lizard Warrior's turn.
        const bool twice = target->Is(creatureTwoAttacks);
        const i32 aim = target->targetCellIndex;
        target->sMonInfo.attributes &= ~creatureTwoAttacks;
        target->targetCellIndex = gridIndex;
        target->range_attack(this, Era::StrikeCounter);
        target->targetCellIndex = aim;
        if (!Era::siteRetaliations(*target))
            target->retaliationCount--;
        if (twice)
            target->sMonInfo.attributes |= creatureTwoAttacks;
    }
}

// Directions around the occupied hexes (#). The two extra neighbors
// lie between the ends of a wide stack, so use the tables to turn.
//
//      5   0           5   6   0
//    4   #   1       4   #   #   1
//      3   2           3   7   2
ECombatDirection army::get_clockwise(ECombatDirection direction) const
{
    if (Is(creatureDoubleWide)) {
        const i32 index = g_wideDirectionRingIndex[direction];
        return g_wideDirectionRingOrder[(index + 1) % COMBAT_DIRECTION_WIDE_COUNT];
    }
    return ECombatDirection((direction + 1) % COMBAT_DIRECTION_COUNT);
}

ECombatDirection army::get_counter_clockwise(ECombatDirection direction) const
{
    if (Is(creatureDoubleWide)) {
        const i32 index = g_wideDirectionRingIndex[direction];
        return g_wideDirectionRingOrder[(index + COMBAT_DIRECTION_WIDE_COUNT - 1)
                                        % COMBAT_DIRECTION_WIDE_COUNT];
    }
    return ECombatDirection((direction + COMBAT_DIRECTION_COUNT - 1) % COMBAT_DIRECTION_COUNT);
}

// A set bit skips a direction. The caller collects the damage,
// kills and fire shield damage across all targets.
void army::do_multi_head_attack(u32 attackMask, i32* damage, i32* killed,
                                i32* fire_damage, const army* primary, i32* devoured,
                                i32* landedBase)
{
    army* first_target = NULL;
    bool mixedTypes = false;
    for (ECombatDirection direction = COMBAT_DIRECTION_NORTHEAST;
         direction < COMBAT_DIRECTION_WIDE_COUNT; direction = ECombatDirection(direction + 1)) {
        if (!(attackMask & (1 << direction))) {
            i32 hex = get_adjacent_hex(direction);
            if (gpCombatManager->ValidHex(hex)) {
                army* target = gpCombatManager->cell[hex].get_army();
                if (!target)
                    continue;
                if (!target->hitByCreature) {
                    i32 iTempDamage;
                    i32 iTempKilled;
                    i32 fireShieldDamage = DamageEnemy(
                        target, &iTempDamage, &iTempKilled, false, target != primary, devoured,
                        target == primary ? landedBase : NULL);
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

// ERA: Sorceresses may cast a spell after each shot of their turn and
// Hell Steeds raise a Fire Wall after each strike of theirs.
void army::castAfterHit(bool shot, army* target)
{
    struct Choice { SpellID spell; i32 weight; };
    // By the size of the stack: below 10, below 20, below 50 and above.
    static const Choice spells[4][16] = {
        {{eSpellWeakness,25},{eSpellDisruptiveRay,25},{eSpellMisfortune,25},{eSpellDisease,25},
         {eSpellNone,0}},
        {{eSpellMuckAndMire,20},{eSpellCurse,20},{eSpellDispelHelpful,20},{eSpellMisfortune,10},
         {eSpellDisruptiveRay,10},{eSpellDisease,10},{eSpellWeakness,10},{eSpellNone,0}},
        {{eSpellPoison,15},{eSpellSorrow,15},{eSpellAcidBreathDefense,15},{eSpellForgetfulness,15},
         {eSpellMuckAndMire,8},{eSpellCurse,8},{eSpellDispelHelpful,8},{eSpellMisfortune,8},
         {eSpellDisruptiveRay,8},{eSpellDisease,8},{eSpellWeakness,8},{eSpellNone,0}},
        {{eSpellHypnotize,4},{eSpellBlind,4},{eSpellBerserk,4},{eSpellAge,4},{eSpellPoison,11},
         {eSpellSorrow,11},{eSpellAcidBreathDefense,11},{eSpellForgetfulness,11},{eSpellMuckAndMire,8},
         {eSpellCurse,8},{eSpellDispelHelpful,8},{eSpellMisfortune,8},{eSpellDisruptiveRay,8},
         {eSpellDisease,8},{eSpellWeakness,8},{eSpellNone,0}}
    };
    if (!Era::canCastAfterHit(*this, target))
        return;
    SpellID spell = eSpellNone;
    const i32 side = get_controlling_side();
    if (shot && armyType == eCreatureSorceress) {
        if (numTroops < 40 && Random(1, 100) >= numTroops * 2 + 20)
            return;
        const Choice* row = spells[numTroops < 10 ? 0 : numTroops < 20 ? 1 : numTroops < 50 ? 2 : 3];
        i32 total = 0;
        i32 i;
        for (i = 0; row[i].spell != eSpellNone; ++i)
            if (gpCombatManager->ValidSpellTargetArmy(row[i].spell, side, target, true,
                                                      combatManager::eCasterCreature))
                total += row[i].weight;
        if (!total)
            return;
        i32 roll = Random(0, total - 1);
        for (i = 0; row[i].spell != eSpellNone; ++i)
            if (gpCombatManager->ValidSpellTargetArmy(row[i].spell, side, target, true,
                                                      combatManager::eCasterCreature)) {
                if (roll < row[i].weight) {
                    spell = row[i].spell;
                    break;
                }
                roll -= row[i].weight;
            }
    } else if (!shot && armyType == eCreatureHellSteed) {
        spell = eSpellFireWall;
    }
    if (spell == eSpellNone
        || !gpCombatManager->SpellCastWorks(spell, side, target, true, combatManager::eCasterCreature))
        return;
    target->iPostPowSpellToCast = spell;
    gpCombatManager->PowEffect(eSpellEffectNone, shot ? 0 : 1);
}

// Queue a special attack for the impact animation. Return true for
// blindness, petrification or paralysis to prevent retaliation.
bool army::check_special_attack(army* target)
{
    if (Era::commanderParalyzes(this) && target->numTroops > 0
        && gpCombatManager->SpellCastWorks(eSpellParalyze,
                                           get_controlling_side(),
                                           target, true, combatManager::eCasterCreature)) {
        target->iPostPowSpellToCast = eSpellParalyze;
        return true;
    }
    switch (armyType) {
    case eCreatureGhostDragon:
    case eCreatureBloodDragon:
        // ERA patches GDMagic at 0x75DE31. The 1..40 draw for Blood Dragons
        // now survives to the comparison against 20 at 0x440262.
        if (target->Is(creatureAlive) && SRandom(1, armyType == eCreatureBloodDragon ? 40 : 100) <= 20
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
    case eCreatureDiamondDragon:
    case eCreatureUnicorn:
    case eCreatureWarUnicorn:
        // UnicornMagic (0x75DDD9): Diamond Dragons blind half of the time.
        if (SRandom(1, armyType == eCreatureDiamondDragon ? 40 : 100) <= 20 && target->numTroops > 0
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
    case eCreatureHellBaron:
    case eCreatureMedusa:
    case eCreatureMedusaQueen:
    case eCreatureBasilisk:
    case eCreatureGreaterBasilisk:
        // MedusaMagic (0x75DDFD): Hell Barons petrify half of the time.
        if (SRandom(1, armyType == eCreatureHellBaron ? 40 : 100) <= 20 && target->numTroops > 0
            && gpCombatManager->SpellCastWorks(eSpellStoneGaze,
                                               get_controlling_side(),
                                               target, true, combatManager::eCasterCreature)) {
            target->iPostPowSpellToCast = eSpellStoneGaze;
            return true;
        }
        break;
    case eCreatureHellHydra:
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
    default:
        // Other attacks queue no impact effect.
        break;
    }
    return false;
}

// Show all triggered fire shields together and deal the combined damage.
void army::do_fire_shield(i32 damage)
{
    i32 side;
    i32 i;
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
    Era::countDamage(*this, damage);
    i32 burned = Era::shieldBurn(this, damage);
    i32 killed = Era::strike(*this, burned);
    SAMPLE2 sample;
    if (!gpCombatManager->IsQuickCombat())
        sample = LoadPlaySample(akSpellTraits[eSpellFireShield].m_sample);
    gpCombatManager->PowEffect(eSpellEffectFireShield, 0);
    gpCombatManager->damage_message(akSpellTraits[eSpellFireShield].m_name, 1,
                                    burned, this, killed);
    if (!gpCombatManager->IsQuickCombat())
        WaitEndSample(sample);
}

// Kill the creatures that a gorgon's or a Commander's eyes have found.
void army::stare(army* target, i32 stares)
{
    i32 damage =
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
    Era::countDamage(*target, damage);
    Era::strike(*target, damage);
    gpCombatManager->PowEffect(eSpellEffectNone, 1);
    if (!gpCombatManager->IsQuickCombat())
        WaitEndSample(death_stare_sample);
}

// Resolve effects that depend on the result of the attack. Life drain
// cannot restore more than the victim's remaining life. Death stare
// kills at most one victim for every ten gorgons, rounded up.
//
// Unused.
// The rust dragon's local string.
void army::do_post_attack(army* target, i32 iDamage, i32 iKilled,
                          i32 total_life, bool special)
{
    if (target->Is(creatureAlive)) {
        const i32 stares = Era::commanderStare(this, target, special);
        if (stares > 0)
            stare(target, stares);
    }
    const bool ghosts = armyType == eCreatureGhost;
    switch (armyType) {
    case eCreatureBloodDragon:
        // Blood Dragons drain two times out of five.
        if (SRandom(1, 100) > 40)
            break;
        // fall through
    case eCreatureGhost:
    case eCreatureNosferatu: {
        if (!target->Is(creatureAlive) && !ghosts)
            break;
        if (Era::plugins() && target->Is(creatureClone))
            break;
        i32 damage_recovered = min(iDamage, total_life);
        i32 dead_vampires = 0;
        if (ghosts) {
            // ZGhost.txt sets these rates to zero. The remaining rate
            // is 100%, so the hit already has the desired scale.
            const TCreatureType kind = target->armyType;
            if (IsSiegeWeapon(kind) || kind == eCreatureGhost ||
                (kind >= eCreatureEmissaryOfWar && kind <= eCreatureEmissaryOfLore) ||
                damage_recovered <= 0 || sMonInfo.hitPoints <= 0)
                break;
            // Each kill opens room for at most one new Ghost. Both
            // the HP capacity and the rounded-up count can exceed a long.
            const i32 limit = min(iKilled, INT_MAX - numTroops);
            const i64 capacity = i64(limit) * sMonInfo.hitPoints + residualDamage;
            if (capacity < damage_recovered)
                damage_recovered = i32(capacity);
            residualDamage -= damage_recovered;
            if (residualDamage < 0) {
                dead_vampires = 1 + (-residualDamage - 1) / sMonInfo.hitPoints;
                residualDamage = i32(residualDamage + i64(dead_vampires) * sMonInfo.hitPoints);
                numTroops += dead_vampires;
            }
        } else {
            const i32 missingTroops = origNumTroops - numTroops;
            damage_recovered = min(damage_recovered,
                missingTroops * sMonInfo.hitPoints + residualDamage);
            residualDamage -= damage_recovered;
            if (residualDamage < 0) {
                dead_vampires = (-residualDamage + sMonInfo.hitPoints - 1)
                                / sMonInfo.hitPoints;
                residualDamage += dead_vampires * sMonInfo.hitPoints;
                numTroops += dead_vampires;
            }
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
                    "DrainLif.wav");
                gpCombatManager->SpellEffect(ghosts ? eSpellEffectGhost : eSpellEffectDrainLife, this,
                    combatManager::DEFAULT_FRAME_DELAY, false);
                WaitEndSample(sample);
            }
        }
        break;
    }

    case eCreatureNightmare:
    case eCreatureBronzeGorgon: {
        i32 stares = 0;
        if (!target->Is(creatureAlive))
            break;
        const i32 chance = Era::deathStare(this);
        for (i32 i = 0; i < numTroops; i++) {
            if (Random(1, 100) <= chance)
                stares++;
        }
        stares = min(stares, target->numTroops);
        stares = min(stares, (numTroops + 9) / 10);
        if (stares > 0)
            stare(target, stares);
        break;
    }

    case eCreatureLordOfThunder:
    case eCreatureThunderbird:
        // Lords of Thunder never miss with their lightning.
        if (target->numTroops > 0 && SRandom(1, armyType == eCreatureLordOfThunder ? 19 : 100) <= 20) {
            if (gpCombatManager->SpellCastWorks(eSpellLightningBolt,
                                                get_controlling_side(),
                                                target, true, combatManager::eCasterCreature)) {
                i32 damage = numTroops * 10;
                i32 killed;
                damage = gpCombatManager->ModifySpellDamage(
                    damage, eSpellLightningBolt, NULL, NULL, target, combatManager::SilentDamage);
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
                            "LightBlt.wav");
                        gpCombatManager->SpellEffect(eSpellEffectLightning_Bolt, target,
                            combatManager::LIGHTNING_BOLT_DELAY, false);
                    }
                    Era::countDamage(*target, damage);
                    killed = Era::strike(*target, damage);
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

    case eCreatureHellHydra:
    case eCreatureRustDragon:
        // The acid of Hell Hydras always burns.
        if (target->numTroops > 0 && SRandom(1, armyType == eCreatureHellHydra ? 19 : 100) <= 20) {
            i32 damage = numTroops * SRandom(sMonInfo.damageLowBound, sMonInfo.damageHighBound) / 2;
            i32 killed;
            if (damage > 0) {
                std::string text;
                SAMPLE2 sample;
                if (!gpCombatManager->IsQuickCombat())
                    sample = LoadPlaySample(
                        akSpellTraits[eSpellAcidBreathDefense]
                            .m_sample);
                Era::countDamage(*target, damage);
                killed = Era::strike(*target, damage);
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
    default:
        // Other stacks have no post-attack effect here.
        break;
    }
    if (ghosts)
        origNumTroops = numTroops;
}

// Resolve one melee strike. A hydra can hit every neighbor. Cerberus
// attacks the chosen hex and its two neighbors around the ring. Dragon
// breath can carry on through the target to a second stack.
// Return true if the defender cannot retaliate after this strike.
bool army::do_attack(army* armyToAttack, ECombatDirection direction, Era::StrikeRole role, i32 ordinal)
{
    Era::aimAt(armyToAttack);
    const Era::StrikeFrame blow(this, armyToAttack, false, role, ordinal);
    Era::instinctAim(*this);
    bool special = false;
    u32 attackMask;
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
            u32 mask = COMBAT_DIRECTION_WIDE_MASK;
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
            i32 hex = get_adjacent_hex(direction);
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
    i32 iDamage = 0;
    i32 iKilled = 0;
    i32 iNextDamage = 0;
    i32 iNextKilled = 0;
    i32 fire_damage = 0;
    i32 total_life = 0;
    i32 devoured = 0;
    i32 landed = 0;
    if (Is(creatureMultiHeaded)) {
        do_multi_head_attack(attackMask, &iDamage, &iKilled,
                             &fire_damage, armyToAttack, &devoured, &landed);
    } else {
        gpCombatManager->MarkCreatureEffect(armyToAttack->group,
                                            armyToAttack->index);
        if (behind)
            gpCombatManager->MarkCreatureEffect(behind->group, behind->index);
        if (armyType == eCreatureGhost && !armyToAttack->Is(creatureClone)) {
            const i64 life = i64(armyToAttack->numTroops) * armyToAttack->sMonInfo.hitPoints
                                 - armyToAttack->residualDamage;
            total_life = life > INT_MAX ? INT_MAX : i32(life);
        } else {
            total_life = armyToAttack->get_total_hit_points(false);
        }
        fire_damage = DamageEnemy(armyToAttack, &iDamage, &iKilled, false, false, &devoured, &landed);
        if (fire_damage > 0)
            armyToAttack->show_fire_shield = true;
        if (behind)
            DamageEnemy(behind, &iNextDamage, &iNextKilled, false, true, &devoured);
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
    castAfterHit(false, armyToAttack);
    Era::talentHit(*this, armyToAttack);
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
    if (!Era::plugins() || numTroops > 0) {
        do_post_attack(armyToAttack, iDamage, iKilled, total_life, special);
        Era::meleeHit(*this, *armyToAttack);
        Era::lycanthropy(*this, *armyToAttack);
        Era::talentCast(*this, *armyToAttack, true);
        if (landed && Era::instinctHit(*this, *armyToAttack, false, role != Era::StrikeOrdinary))
            special = true;
        Era::afterHit(this, armyToAttack, false, devoured);
        if (fire_damage > 0)
            do_fire_shield(fire_damage);
    }
    if (armyToAttack->residualBlindness && armyToAttack->blindFactor == 0.0)
        special = true;
    if (Era::plugins())
        iLuckStatus = 0;
    return special;
}

// Turn the defender toward the attacker for the exchange. Retaliation
// takes place between the attacker's first and second strikes.
void army::do_attack(ECombatDirection direction)
{
    army* armyToAttack = NULL;
    EFacing savedArmyToAttackFacing;
    const bool berserk = spellInfluence[eSpellBerserk] != 0;
    iDrawPriority = combatManager::DP_ATTACKING;
    i32 hex = get_adjacent_hex(direction);
    if (!gpCombatManager->ValidHex(hex))
        return;
    armyToAttack = gpCombatManager->cell[hex].get_army();
    if (!armyToAttack)
        return;
    savedArmyToAttackFacing = armyToAttack->facing;
    const ECombatDirection counter_direction = armyToAttack->get_attack_direction(this);
    if (armyToAttack->NeedToTurn(counter_direction)) {
        const ECombatSide savedSide = gpCombatManager->currArmyGroup;
        i32 savedSlot = gpCombatManager->currArmyIndex;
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
    i32 ordinal = 0;
    bool firstStrike = Era::strikeResponse(this, armyToAttack, false);
    SpellID pending = eSpellNone;
    if (firstStrike) {
        // Option 996:56-76 holds the spell meant for the Gnolls until
        // their attacker gets to strike, if it can still do so.
        const ECombatSide side = gpCombatManager->currControl;
        gpCombatManager->currControl = opposite_combat_side(side);
        pending = armyToAttack->iPostPowSpellToCast;
        armyToAttack->iPostPowSpellToCast = eSpellNone;
        armyToAttack->do_attack(this, counter_direction, Era::StrikePreemptive);
        gpCombatManager->currControl = side;
    }
    bool incapacitated = false;
    if (!firstStrike || (numTroops > 0 && !IsIncapacitated())) {
        if (firstStrike)
            armyToAttack->iPostPowSpellToCast = pending;
        incapacitated = do_attack(armyToAttack, direction, Era::StrikeOrdinary, ++ordinal);
        joustBonus = 0;
    }
    // A stun on the return blow can already have spent every response.
    if (firstStrike && armyToAttack->retaliationCount > 0 && !Era::siteRetaliations(*armyToAttack))
        armyToAttack->retaliationCount--;
    // Without ERA a stack that burned to death on a fire shield is
    // still struck back.
    if (!firstStrike && armyToAttack->numTroops > 0
        && (!Era::plugins() || numTroops > 0)
        // GEM: neither a war machine nor a stack that the blow left blind,
        // petrified or paralyzed strikes back.
        && !(Era::archRepairs() && (armyToAttack->Is(creatureSiegeWeapon)
                                    || armyToAttack->IsIncapacitated()))
        && (armyToAttack->can_retaliate(*this) || Era::answersAll(armyToAttack)) && !incapacitated) {
        // Game Bug Fixes Extended skips the animation delay at 0x441B25
        // in quick combat, just as it does for the second strike.
        if (!Era::plugins() || !gpCombatManager->IsQuickCombat())
            GameTime::Delay(static_cast<i32>(
                150.0f * combatManager::CombatSpeedMod[gConfig.iCombatSpeed]));
        gpCombatManager->currControl = opposite_combat_side(gpCombatManager->currControl);
        {
            const Era::Answer answer(*armyToAttack);
            armyToAttack->do_attack(this, counter_direction, Era::StrikeCounter);
        }
        gpCombatManager->currControl = opposite_combat_side(gpCombatManager->currControl);
        if (!Era::siteRetaliations(*armyToAttack))
            armyToAttack->retaliationCount--;
    }
    armyToAttack->residualBlindness = false;
    armyToAttack->residualParalyze = false;
    // In ERA a commander who shoots also strikes twice hand to hand.
    if (armyToAttack->numTroops > 0
        && (!Is(creatureShootingArmy) || (Era::plugins() && Era::commanderUnit(armyType)))
        && !IsIncapacitated()
        && numTroops>0 && Is(creatureTwoAttacks)) {
        // 0x441BD6 skips the animation delay in a quick battle. The
        // second strike still resolves, including its damage and effects.
        if (!Era::plugins() || !gpCombatManager->IsQuickCombat())
            GameTime::Delay(static_cast<i32>(
                150.0f * combatManager::CombatSpeedMod[gConfig.iCombatSpeed]));
        do_attack(armyToAttack, direction, Era::StrikeOrdinary, ++ordinal);
    }
    if (Era::extraBlow(this, armyToAttack)) {
        GameTime::Delay(static_cast<i32>(
            150.0f * combatManager::CombatSpeedMod[gConfig.iCombatSpeed]));
        do_attack(armyToAttack, direction, Era::StrikeOrdinary, ++ordinal);
    }
    while (Era::moreStrikes(this, armyToAttack, false)) {
        GameTime::Delay(static_cast<i32>(
            150.0f * combatManager::CombatSpeedMod[gConfig.iCombatSpeed]));
        do_attack(armyToAttack, direction, Era::StrikeOrdinary, ++ordinal);
    }
    if (!armyToAttack->Is(creatureDead)) {
        if (savedArmyToAttackFacing != armyToAttack->facing) {
            const ECombatSide savedSide = gpCombatManager->currArmyGroup;
            i32 savedSlot = gpCombatManager->currArmyIndex;
            gpCombatManager->currArmyGroup = armyToAttack->group;
            gpCombatManager->currArmyIndex = armyToAttack->index;
            armyToAttack->SetupAnimation();
            armyToAttack->Turn(true);
            gpCombatManager->currArmyGroup = savedSide;
            gpCombatManager->currArmyIndex = savedSlot;
        }
    }
    // WoG's ResetSpell (0x767379) skips Werewolves after a melee attack.
    // On a full moon a second bite renews even an existing Berserk spell.
    if (!Era::plugins() || (berserk && armyType != eCreatureWerewolf))
        CancelSpellType(ARMY_CANCEL_SPELLS_AFTER_ATTACK);
    groupToAttack = NO_COMBAT_STACK;
}

bool army::check_obstacle_attacks(bool is_walking)
{
    if (armyType == eCreatureArrowTower)
        return false;
    return gpCombatManager->check_obstacle_attacks(this, is_walking);
}

// Crossing a moat or quicksand ends the move. Check both halves of a
// wide stack and reveal quicksand before animating the step.
bool army::WalkTo(i32 destIndex, bool restore_facing)
{
    groupToAttack = indexToAttack = NO_COMBAT_STACK;
    if (!FindPath(destIndex, GetSpeed(), false, false))
        return false;
    const EFacing save_facing = facing;
    remove_aura();
    remove_binding();
    bool succeeded = true;
    i32 stop;
    if (gpCombatManager->InPlacementPhase) {
        stop = 0;
    } else {
        stop = gpSearchArray->get_path_steps() - GetSpeed();
        if (stop < 0)
            stop = 0;
    }
    i32 last = gpSearchArray->get_path_steps() - 1;
    bool initial_walk = true;
    joustBonus = last - stop + 1;
    IsMoving = true;
    for (i32 i = last; i >= stop; i--) {
        const ECombatDirection direction = gpSearchArray->get_combat_step(i);
        const i32 next_cell = GetAdjacentCellIndex(gridIndex, direction);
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
        if (gpSearchArray->is_moat(static_cast<i16>(next_cell))) {
            stop = i;
            succeeded = false;
        } else {
            u32 attributes = gpCombatManager->cell[next_cell].attributes;
            if (attributes & hexcell::IS_QUICKSAND) {
                stop = i;
                succeeded = false;
                gpCombatManager->GetObstacle(next_cell).is_visible = 1;
            }
        }
        if (Is(creatureDoubleWide)) {
            const i32 next_cell = GetAdjacentCellIndex(gridIndex, direction)
                                 + OffsetToFront();
            if (gpSearchArray
                    ->is_moat(static_cast<i16>(next_cell))) {
                stop = i;
                succeeded = false;
            } else {
                u32 attributes =
                    gpCombatManager->cell[next_cell].attributes;
                if (attributes & hexcell::IS_QUICKSAND) {
                    stop = i;
                    succeeded = false;
                    gpCombatManager->GetObstacle(next_cell).is_visible = 1;
                }
            }
        }
        Walk(gpSearchArray->get_combat_step(i), i == stop, initial_walk);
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

// The controller must be a hero. In ERA every stack rolls, and bad luck
// can halve the strike.
void army::CheckLuck()
{
    iLuckStatus = 0;
    if (!Era::plugins() && !get_controller())
        return;
    if (Era::plugins() && iLuck < 0 && SRandom(1, 12) <= -Era::luckLimit(iLuck)) {
        iLuckStatus = -1;
        if (!gpCombatManager->IsQuickCombat()) {
            launch_sample("badluck.82m");
            sprintf(gText, (*GameText)[GENERAL_TEXT_BAD_LUCK_FORMAT], GetName());
            gpCombatManager->mainWindow->combat_message(gText, true, false);
            gpCombatManager->SpellEffect(
                eSpellEffectMisfortune, this, combatManager::DEFAULT_FRAME_DELAY, false);
        }
    }
    if (iLuck > 0 && SRandom(1, GOOD_MORALE_LUCK_ROLL) <= Era::luckLimit(iLuck)) {
        iLuckStatus = 1;
        if (!gpCombatManager->IsQuickCombat()) {
            launch_sample("goodluck.82m");
            sprintf(gText, (*GameText)[GENERAL_TEXT_GOOD_LUCK_FORMAT], GetName());
            gpCombatManager->mainWindow->combat_message(gText, true, false);
            gpCombatManager->SpellEffect(
                eSpellEffectFortune, this, combatManager::DEFAULT_FRAME_DELAY, false);
        }
    }
}

i32 army::get_adjusted_attack(const army* enemy,
                              bool ranged_attack) const
{
    i32 attack = sMonInfo.attackSkill;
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
            const i32 slayerBonus = 8;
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
        i32 defense = get_adjusted_defense(enemy, false);
        attack = static_cast<i32>(attack + defense * frenzyAdjust);
    }
    return attack;
}

i32 army::get_attack_modifier(const army* enemy,
                              bool ranged_attack) const
{
    i32 adjusted = get_adjusted_attack(enemy, ranged_attack);
    return adjusted - akCreatureTypeTraits[armyType].attackSkill;
}

i32 army::get_adjusted_defense(const army* enemy,
                               bool frenzy_included) const
{
    // WoG's ReduceDefence wraps all seven callers, including the combat
    // value, Frenzy's attack bonus and both windows that show defense.
    if (frenzy_included && spellInfluence[eSpellFrenzy])
        return Era::armor(enemy, this, 0);
    i32 defense = sMonInfo.defenseSkill;
    if (enemy) {
        if (enemy->armyType == eCreatureYoungBehemoth)
            defense = static_cast<i32>(defense - defense * 0.4f);
        else if (enemy->armyType == eCreatureAncientBehemoth)
            defense = static_cast<i32>(defense - defense * 0.8f);
    }
    if (gpCombatManager->bMoatOn) {
        i32 secondHex = Is(creatureDoubleWide)
            ? gridIndex + OffsetToFront() : combatManager::INVALID_HEX_INDEX;
        if (gpCombatManager->IsInMoat(gridIndex, NULL)
            || gpCombatManager->IsInMoat(secondHex, NULL))
            defense -= 3;
    }
    return Era::armor(enemy, this, defense);
}

i32 army::get_defense_modifier() const
{
    i32 adjusted = get_adjusted_defense(NULL, true);
    return adjusted - akCreatureTypeTraits[armyType].defenseSkill;
}

// Never called. The baseline
// multiplier leaves damage unchanged.
inline double army::get_defense_damage_modifier(
    bool ranged_attack) const
{
    return 1.0;
}

// Hypnotize changes control while ownership stays with the original side.
hero* army::get_controller() const
{
    return gpCombatManager->Heroes[get_controlling_side()];
}

hero* army::get_owner() const
{
    return gpCombatManager->Heroes[get_owning_side()];
}

bool is_natural_enemy(TCreatureType attacker, TCreatureType defender)
{
    switch (attacker) {
    case eCreatureAngel:
    case eCreatureArchangel:
    case eCreatureSupremeArchangel:
        return Era::isDevil(defender);
    case eCreatureDevil:
    case eCreatureArchDevil:
    case eCreatureHellBaron:
        return defender == eCreatureAngel || defender == eCreatureArchangel
               || defender == eCreatureSupremeArchangel;
    case eCreatureEfreet:
    case eCreatureEfreetSultan:
        return defender == eCreatureGenie
               || defender == eCreatureCaliph;
    case eCreatureGenie:
    case eCreatureCaliph:
        return defender == eCreatureEfreet
               || defender == eCreatureEfreetSultan;
    case eCreatureBlackDragon:
    case eCreatureDarknessDragon:
        return defender == eCreatureGreaterTitan || defender == eCreatureLordOfThunder;
    case eCreatureGreaterTitan:
    case eCreatureLordOfThunder:
        return defender == eCreatureBlackDragon || defender == eCreatureDarknessDragon;
    default:
        return false;
    }
}

double army::get_average_damage() const
{
    if (spellInfluence[eSpellBless])
        return sMonInfo.damageHighBound + blessFactor;
    if (spellInfluence[eSpellCurse])
        return max(sMonInfo.damageLowBound - curseFactor, 1);
    return (sMonInfo.damageHighBound + sMonInfo.damageLowBound) / 2.0;
}

i32 army::get_average_damage(const army& enemy, bool ranged_attack, i32 amount, bool limit_damage, i32 distance) const
{
    // Retail bug: Forgetfulness halves the shots of a stack, but this
    // estimate still counts every shooter. The computer expects twice the
    // damage.
    i32 baseDamage = static_cast<i32>(amount * get_average_damage());
    army* target = const_cast<army*>(&enemy);
    i32 damage = adjust_damage(target, baseDamage, ranged_attack, true,
                               distance, NULL);
    i32 totalLife = enemy.get_total_hit_points(false);
    if (damage < 1)
        damage = 1;
    if (ranged_attack && Is(creatureTwoAttacks))
        damage *= 2;
    if (limit_damage && damage > totalLife)
        damage = totalLife;
    return damage;
}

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
bool army::can_shoot(const army* excluded) const
{
    // A field Catapult can shoot at close range but still needs ammunition.
    if (Era::fieldCatapult(this))
        return sMonInfo.numShots > 0;
    // A ballista never runs out of shots, although they are still counted.
    if (armyType == eCreatureBallista
        || armyType == eCreatureArrowTower)
        return true;
    if (!Is(creatureShootingArmy) || sMonInfo.numShots <= 0 ||
        (Era::attackChoice() == Era::MeleeAttack && gpCombatManager &&
         group == gpCombatManager->currArmyGroup && index == gpCombatManager->currArmyIndex))
        return false;
    hero* controller = gpCombatManager->Heroes[get_controlling_side()];
    return ((controller
             && controller->IsWieldingArtifact(eArtifactBowOfTheSharpshooter))
            || Era::closeShot(this) || Era::officerCloseShot(this) || !enemy_is_adjacent(excluded))
           && (spellInfluence[eSpellForgetfulness] == 0 || forgetfulness_level < eMasteryAdvanced);
}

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
double army::get_unit_combat_value(i32 lowest_attack, i32 lowest_defense,
                                   bool ranged,
                                   const army* excluded) const
{
    // Artillery multipliers by mastery.
    static const double skill_value[kNumMasteries + 1] = { 1.0, 1.5, 1.5, 2.0 };
    i32 attackDiff = get_attack_modifier(NULL, ranged) - lowest_attack;
    i32 defenseDiff = get_defense_modifier() - lowest_defense;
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
        i32 skill = get_controller()->get_secondary_skill(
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
        i32 total = get_total_hit_points(false);
        i32 sum = 0;
        i32 i;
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
i32 army::get_total_combat_value(i32 lowest_attack, i32 lowest_defense) const
{
    if (numTroops <= 0)
        return 0;
    bool ranged = can_shoot(NULL);
    double result = get_unit_combat_value(lowest_attack, lowest_defense,
                                         ranged, NULL);
    if (Is(creatureClone))
        return static_cast<i32>(numTroops * result / 5.0);
    return static_cast<i32>(get_total_hit_points(false)
                            * result / sMonInfo.hitPoints);
}

i32 army::get_loss_combat_value(i32 lowest_attack, i32 lowest_defense,
                                bool ranged, i32 damage,
                                bool kills_only) const
{
    double result = get_unit_combat_value(lowest_attack, lowest_defense,
                                         ranged, NULL);
    if (Is(creatureClone))
        return static_cast<i32>(numTroops * result / 5.0);
    if (kills_only)
        result = 1000.0;
    i32 lost = 0;
    if (damage % sMonInfo.hitPoints + residualDamage >= sMonInfo.hitPoints)
        lost = residualDamage;
    return static_cast<i32>((damage + lost) * result / sMonInfo.hitPoints);
}

i32 army::get_total_hit_points(bool simulated) const
{
    i32 total;
    if (Is(creatureClone))
        total = 1;
    else
        total = numTroops * sMonInfo.hitPoints - residualDamage;
    if (simulated) {
        total -= AI_expected_damage;
        total = max(total, 0);
    }
    return total;
}

void army::set_AI_expected_damage(i32 arg)
{
    AI_expected_damage = min(arg, get_total_hit_points(false));
}

float army::get_fire_shield_strength() const
{
    if (spellInfluence[eSpellFireShield])
        return fire_shield_strength;
    if (armyType == eCreatureEfreetSultan)
        return 0.2f;
    return 0.0f;
}

i32 army::ComputeBaseDamage(bool simulate_only) const
{
    // Retail bug: Forgetfulness should only make half the stack forget how to
    // shoot. It also halves the damage when the stack fights hand to hand.
    const i32 opening = armyType == eCreatureBallista ? Era::Rules::openingRank(*this) : 0;
    const i32 adjusted_numTroops = opening ? 1 :
        spellInfluence[eSpellForgetfulness] > 0 && Is(creatureShootingArmy)
            ? max(numTroops / 2, 1)
            : numTroops;

    i32 low;
    i32 high;
    if (armyType == eCreatureBallista) {
        const hero* const controller = get_controller();
        low = (controller->GetPrimarySkill(ePriSkillAttack) + 1) * sMonInfo.damageLowBound;
        high = (controller->GetPrimarySkill(ePriSkillAttack) + 1) * sMonInfo.damageHighBound;
    } else {
        low = sMonInfo.damageLowBound;
        high = sMonInfo.damageHighBound;
    }

    i32 damage;
    if (spellInfluence[eSpellBless]) {
        damage = (high + blessFactor) * adjusted_numTroops;
    } else if (spellInfluence[eSpellCurse]) {
        damage = max(low - curseFactor, 1) * adjusted_numTroops;
    } else if (simulate_only) {
        damage = adjusted_numTroops * (high + low) / 2;
    } else {
        damage = 0;
        i32 i;
        // Large stacks roll a sample and scale its sum before rounding.
        const i32 sampleSize = 10;
        if (adjusted_numTroops > sampleSize) {
            for (i = 0; i < sampleSize; i++)
                damage += SRandom(low, high);
            damage = damage * adjusted_numTroops / sampleSize;
        } else {
            for (i = 0; i < adjusted_numTroops; i++)
                damage += SRandom(low, high);
        }
    }
    if (opening > 1)
        return damage > INT_MAX / opening ? INT_MAX : damage * opening;
    return damage;
}

// The damage estimate and the actual attack share this calculation.
// Only the actual attack announces a bonus against a natural enemy.
i32 army::computeAttackerBonus(i32 baseDamage, bool isShooting,
                                 army* defender, bool announce,
                                 i32 distance) const
{
    i32 bonus = 0;
    // Jousting adds 5% per hex traveled. Pikemen and Halberdiers are immune.
    if ((armyType == eCreatureCavalier
         || armyType == eCreatureChampion || Era::chargeTalent(this)
         || Era::commanderCharge(this))
        && defender->armyType != eCreaturePikeman
        && defender->armyType != eCreatureHalberdier
        && !(Era::plugins() && Is(creatureFlyingArmy)))
        bonus += distance * 0.05 * baseDamage;
    if (iLuckStatus > 0 && !Era::plugins())
        bonus += baseDamage;

    i32 attack = get_adjusted_attack(defender, isShooting);
    i32 defense = defender->get_adjusted_defense(this, true);
    if (isShooting)
        defense = Era::shotDefense(*this, *defender, defense);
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
        default:
            // Other attackers get no elemental bonus.
            break;
        }

        const i32 hatred = Era::hatred(this, defender->armyType,
                                       is_natural_enemy(armyType, defender->armyType));
        // PersonalHate multiplies first. A fractional point rounds down
        // before the test for the combat message (WoG at 0x443195).
        const i32 hatredDamage = i32(i64(baseDamage) * hatred / 100);
        if (hatredDamage) {
            bonus += hatredDamage;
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
            bonus = static_cast<i32>(
                bonus + baseDamage * controller->GetArcheryFactor());
        else
            bonus = static_cast<i32>(
                bonus + baseDamage * controller->GetOffenseFactor());
        if (spellInfluence[eSpellBless])
            bonus += controller->GetHeroSpellBonus(eSpellBless,
                                                   sMonInfo.level,
                                                   baseDamage);
    }
    return bonus;
}

i32 army::ComputeAttackerDamageBonuses(i32 base_damage,
                                       bool is_shooting,
                                       army* defender,
                                       bool simulate_only,
                                       i32 distance) const
{
    // Chance of double damage with a ballista, by Artillery mastery.
    static const i32 double_chance[kNumMasteries + 1] = { 0, 50, 75, 100 };
    i32 bonus = computeAttackerBonus(base_damage, is_shooting, defender,
                                        simulate_only == 0, distance);
    switch (armyType) {
    case eCreatureBallista: {
        i32 mastery = get_controller()->get_secondary_skill(
            eSecSkillBattlefieldBallistics);
        if (!simulate_only && !Era::advancedClasses()
            && SRandom(1, 100) <= double_chance[mastery]) {
            // In ERA double damage includes the bonuses.
            if (Era::plugins())
                bonus *= 2;
            bonus += base_damage;
            if (!gpCombatManager->IsQuickCombat() && !Era::Rules::openingRank(*this)) {
                std::string text;
                text = format_string((*GameText)[GENERAL_TEXT_DOUBLE_DAMAGE_ONE_FORMAT],
                                     GetName());
                gpCombatManager->mainWindow->combat_message(
                    text.c_str(), true, false);
            }
        }
        break;
    }

    // In ERA other creatures learn the Death Blow with their experience.
    default: {
        const i32 chance = simulate_only || armyType == eCreatureBallista ? 0 : Era::deathBlow(this);
        if (chance > 0 && SRandom(1, 100) <= chance) {
            if (Era::plugins())
                bonus *= 2;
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
                    "Deathblo.wav");
                gpCombatManager->SpellEffect(
                    eSpellEffectDeathBlow, defender, combatManager::DEFAULT_FRAME_DELAY,
                    false);
                WaitEndSample(sample);
            }
        }
        break;
    }
    }
    return bonus;
}

i32 army::ComputeDefenderDamageBonuses(i32 base_damage) const
{
    return 0;
}

double army::ComputeAttackerDamageReduction(const army* defender,
                                            bool is_shooting) const
{
    double reduction = iLuckStatus < 0 ? 0.5 : 1.0;
    i32 attack = get_adjusted_attack(defender, is_shooting);
    i32 defense = defender->get_adjusted_defense(this, true);
    if (is_shooting)
        defense = Era::shotDefense(*this, *defender, defense);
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
                || defender->armyType == eCreatureBlackDragon
                || defender->armyType == eCreatureDiamondDragon
                || defender->armyType == eCreatureDarknessDragon))
        reduction *= 0.5;
    if (is_shooting) {
        i32 hex = gridIndex;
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
    if (castingHero) {
        double armor = castingHero->GetDefenseFactor();
        // ArchBugFixes.era (0x4E4580) returns a double directly to the
        // multiply. Rounding the floor to float would turn 100 damage into 3.
        if (Era::archRepairs() && castingHero->Level < 868 && armor <= 0.04)
            armor = 0.04;
        reduction *= armor;
    }
    return reduction;
}

// The tactical AI estimates damage without random bonuses or messages.
i32 army::getEstimatedDamage(const army* target, i32 amount,
                                bool ranged, i32 distance) const
{
    if (!target)
        return 0;
    i32 damage = amount;
    damage += computeAttackerBonus(
        amount, ranged, const_cast<army*>(target), false, distance);
    damage += target->ComputeDefenderDamageBonuses(amount);
    damage = static_cast<i32>(
        damage * ComputeAttackerDamageReduction(target, ranged));
    damage = static_cast<i32>(
        damage * target->ComputeDefenderDamageReduction(ranged));
    // The scripts of ERA have no say here, in what the computer expects of its
    // spells of attack and defense (0x443B50).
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
i32 army::adjust_damage(army* enemy, i32 base_damage, bool bIsShot,
                        bool simulated, i32 distance,
                        i32* fire_damage) const
{
    if (fire_damage)
        *fire_damage = 0;
    if (!enemy)
        return 0;
    i32 total_damage = base_damage;
    total_damage += ComputeAttackerDamageBonuses(
        base_damage, bIsShot, enemy, simulated, distance);
    total_damage += enemy->ComputeDefenderDamageBonuses(base_damage);
    // In ERA a lucky strike doubles the whole damage, bonuses included.
    if (iLuckStatus > 0 && Era::plugins())
        total_damage *= 2;
    if (fire_damage) {
        *fire_damage = gpCombatManager->compute_fire_shield_damage(
            total_damage, this, enemy, enemy->get_total_hit_points(false),
            simulated ? combatManager::EstimateDamage : combatManager::SilentDamage);
    }
    total_damage = static_cast<i32>(
        total_damage * ComputeAttackerDamageReduction(enemy, bIsShot));
    total_damage = static_cast<i32>(
        total_damage * enemy->ComputeDefenderDamageReduction(bIsShot));
    if (total_damage <= 0)
        total_damage = 1;
    total_damage = Era::stackDamage(this, enemy, total_damage, bIsShot, simulated);
    i32 delivered = Era::Rules::physical(*this, *enemy, total_damage, simulated);
    if (!delivered && total_damage > 0 && fire_damage)
        *fire_damage = 0;
    return delivered;
}

i32 army::DamageEnemy(army* enemy, i32* iDamage, i32* iKilled,
                      bool bIsShot, bool indirect, i32* devoured, i32* landedBase, i32 base)
{
    i32 fire_damage = 0;
    if (landedBase)
        *landedBase = 0;
    if (!enemy)
        return 0;
    i32 damage = base > 0 ? base : ComputeBaseDamage(false);
    i32 adjusted = adjust_damage(enemy, damage, bIsShot, false, joustBonus,
                                 &fire_damage);
    // The Fire Shield burns however the blow ends: its damage was worked out
    // before the scripts of ERA (0x44172E to 0x441752).
    bool lands, hypnotizedHit;
    i32 preyHp;
    adjusted = Era::physicalDamage(this, enemy, adjusted, bIsShot, indirect, lands, &preyHp, &hypnotizedHit);
    i32 dealt = adjusted;
    // A completely prevented hit cannot wake a victim or break its
    // mirror image. The original engine still processes ordinary zeroes.
    lands = lands && (dealt > 0 || !Era::ruleProfile()) && Era::landed(enemy, dealt);
    *iDamage = dealt;
    i32 blind = bIsShot && !indirect && lands && Era::keepBlind(*this,*enemy)
        ? enemy->spellInfluence[eSpellBlind] : 0;
    TSkillMastery savedMastery = blind ? enemy->spell_level[eSpellBlind] : eMasteryNone;
    // Snapshot the hit before spell cancellation changes the target's
    // health. Overkill, prevention and mirror-image removal pay no extra.
    const i32 before = Era::stackHealth(enemy->numTroops, enemy->sMonInfo.hitPoints, enemy->residualDamage);
    *iKilled = lands ? enemy->Damage(dealt) : 0;
    if (lands && dealt > 0) {
        const i32 after = Era::stackHealth(enemy->numTroops, enemy->sMonInfo.hitPoints, enemy->residualDamage);
        if (landedBase && before > after)
            *landedBase = damage;
        Era::Rules::contact(*this, *enemy, min(dealt, before - after), bIsShot, indirect);
    }
    // A block or a partial defense can save the predicted victim. Mark
    // only confirmed deaths before ProcessDeath decides whether to leave
    // a body. The caller collects healing for this blow, including cleaves.
    if (preyHp > 0 && *iKilled > 0 && !enemy->numTroops) {
        enemy->sMonInfo.attributes |= creatureSacrificed | creatureRedColoring;
        enemy->sMonInfo.m_numSpells = 0;
        if (devoured)
            *devoured += min(preyHp, INT_MAX - *devoured);
    }
    if (blind && enemy->numTroops>0)
        enemy->SetSpellInfluence(eSpellBlind,blind,savedMastery,NULL);
    // Damage cancels existing Blind before a hypnotized attacker can inflict it.
    if (hypnotizedHit && lands && enemy->numTroops > 0) {
        enemy->SetSpellInfluence(eSpellBlind, 2, eMasteryExpert, NULL);
        Era::hitSound("BLIND.wav");
        Era::hitPicture(6, enemy);
    }
    // In ERA the luck of a strike lasts for all its targets.
    if (!Era::plugins())
        iLuckStatus = 0;
    return fire_damage;
}

i32 army::Damage(i32 damage)
{
    const bool wounds = damage > 0;
    const bool firstWound = !bSomeUnitsDamaged;
    const i32 lostBefore = residualDamage;
    damage += residualDamage;
    i32 killed = damage / sMonInfo.hitPoints;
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
    if (killed > 0)
        Era::rankLoss(*this, killed);
    if (numTroops <= 0)
        bAllUnitsKilled = true;
    CancelSpellType(ARMY_CANCEL_SPELLS_AFTER_DAMAGE);
    if (wounds)
        Era::woundTaken(*this, firstWound, lostBefore);
    return killed;
}

// Never called.
// The stack's raw fighting strength before bonuses.
u32 army::Strength()
{
    return akCreatureTypeTraits[armyType].baseFightValue * numTroops;
}

// For a wide stack, save the body in both hexes only when both have room.
void army::ProcessDeath(i32 bFadeElementals)
{
    if (Is(creatureDead))
        return;

    remove_aura();
    remove_binding();

    if (!spellInfluence[eSpellHypnotize]) {
        if (Random(1, 100) < 60)
            gpCombatManager->PlayDoh[get_owning_side()] = 1;
        else if (Random(1, 100) < 80)
            gpCombatManager->PlayYeah[opposite_combat_side(get_owning_side())] = 1;
    }

    CancelAllSpells();

    sMonInfo.attributes |= creatureDead;
    bAllUnitsKilled = false;

    if (!gpCombatManager->ValidHex(gridIndex))
        return;

    hexcell* cell = &gpCombatManager->cell[gridIndex];
    i32 iGI2;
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

void army::CancelSpellType(i32 iSpellType)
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
void army::adjust_hitpoints()
{
    if (spellInfluence[eSpellAge])
        sMonInfo.hitPoints = static_cast<i32>(
            origHitPoints * poison_penalty * 0.5f + 0.95f);
    else
        sMonInfo.hitPoints = static_cast<i32>(
            origHitPoints * poison_penalty + 0.95f);
    residualDamage = min(residualDamage, sMonInfo.hitPoints - 1);
}

// Clear the duration before undoing the spell. When Age wears off,
// adjust_hitpoints sees the cleared entry and restores the full value
// subject to any poison penalty. Disrupting Ray is permanent.
void army::CancelIndividualSpell(i32 spell)
{
    if (spellInfluence[spell] <= 0)
        return;
    if (spell == eSpellDisruptiveRay || Era::keepsSpell(spell))
        return;
    Era::masterCanceled(*this, spell);
    Era::OfficerInfluence::change(*this,spell,false);
    numSpellInfluences--;
    spellInfluence[spell] = 0;
    switch (spell) {
    case eSpellBind: {
        u32 i = binders.size();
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

void army::CancelAllSpells()
{
    for (i32 i = 0; i < kNumSpellsAndCreatureEffects; i++) {
        if (spellInfluence[i] > 0)
            CancelIndividualSpell(i);
    }
}

// Recasting can extend a spell or raise its stored mastery. Apply the
// stat changes and queue the spell only on the first cast.
void army::SetSpellInfluence(i32 spell, i32 power, TSkillMastery mastery,
                             const hero* casting_hero)
{
    i32 rounds;
    power = Era::protectedDuration(this, spell, power);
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
    if (spellInfluence[spell]>0 && Era::recast(casting_hero,spell))
        CancelIndividualSpell(spell);
    Era::masterApplied(*this, spell, casting_hero);
    Era::OfficerInfluence::change(*this,spell,rounds>0);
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
    i32 amount = akSpellTraits[spell].m_mastery_bonus[mastery];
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
        for (i32 j = 0; j < kNumSpellsAndCreatureEffects; j++) {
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
            static_cast<i32>(origWalkCycleTime * 0.65);
        break;
    case eSpellMuckAndMire:
        if (Is(creatureSiegeWeapon))
            break;
        CancelIndividualSpell(eSpellTailWind);
        slowPenalty = amount / 100.0;
        sMonFrameInfo.iWalkCycleTime =
            static_cast<i32>(origWalkCycleTime * 1.5);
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
void army::DecrementSpellRounds()
{
    for (i32 spell = 0; spell < kNumSpellsAndCreatureEffects; spell++) {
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
void army::get_berserk_targets(army_array& armies) const
{
    i32 side;
    i32 count;
    army* target;
    i32 value;
    i32 closest = 0;
    bool canShootTarget = can_shoot(NULL);
    if (!canShootTarget)
        gpSearchArray->SeedCombatPosition(this, COMBAT_PATH_ANY_SIDE, COMBAT_PATH_SEARCH_LIMIT,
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

ECombatDirection army::get_attack_direction(i32 our_hex, const army* enemy,
                                i32 enemy_hex) const
{
    i32 hex;
    i32 secondHex = enemy_hex;
    if (enemy->Is(creatureDoubleWide))
        secondHex += enemy->OffsetToFront();
    const i32 count = attack_direction_count();
    for (ECombatDirection direction = COMBAT_DIRECTION_NORTHEAST; direction < count;
         direction = ECombatDirection(direction + 1)) {
        hex = get_adjacent_hex(our_hex, direction);
        if (hex == enemy_hex || hex == secondHex)
            return direction;
    }
    return COMBAT_DIRECTION_NONE;
}

ECombatDirection army::get_attack_direction(i32 our_hex, const army* enemy) const
{
    i32 hex;
    ECombatDirection best = COMBAT_DIRECTION_NONE;
    const i32 count = attack_direction_count();
    for (ECombatDirection direction = COMBAT_DIRECTION_NORTHEAST; direction < count;
         direction = ECombatDirection(direction + 1)) {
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

bool army::simple_move(i32 hex, bool restore_facing)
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
    } else if (Era::isDevil(armyType)
               || (armyType >= eCreatureEmissaryOfWar && armyType <= eCreatureEmissaryOfLore)) {
        // Emissaries appear elsewhere like Devils (0x44571B), but only where they
        // could have walked to.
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

bool army::attack_hex(i32 hex, bool restore_facing)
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
        const ECombatDirection direction = get_attack_direction(target);
        if (direction != COMBAT_DIRECTION_NONE) {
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

bool army::move_to(i32 hex, bool restore_facing)
{
    return simple_move(hex, restore_facing);
}

// Choose the nearest surviving target by wall segment number.
// A tie gives the later segment a one-in-two chance.
static TWallTargetId choose_wall_target(TWallTargetId wall,
                                        const TWallTargetId* targets,
                                        i32 count)
{
    TWallTargetId best = wall;
    i32 i;
    i32 bestDistance = 50;
    for (i = 0; i < count; i++) {
        if (targets[i] == wall)
            continue;
        if (!gpCombatManager->valid_wall_target(targets[i]))
            continue;
        // Retail bug: The main building comes last in the list, right after
        // the lower tower. A stray shot at it goes to the lower part of the
        // wall, although it stands higher than the gate.
        i32 distance = abs(targets[i] - wall);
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
void army::AttackWall(i32 iTargetGridIndex)
{
    static const TWallTargetId all_targets[kNumWallTargets] = {
        eTargetUpperTower, eTargetUpperWall, eTargetMidUpperWall, eTargetGate,
        eTargetMidLowerWall, eTargetLowerWall, eTargetLowerTower, eTargetMainBuilding
    };
    gpCombatManager->m_selectorArmy = NULL;
    gpCombatManager->TurnOffHighlighter(true);
    // Retail bug: A shot at a wall never lowers numShots, and the player's
    // pointer does not ask whether any are left. Cyclopes that have run out
    // can still batter the walls. Under computer control they stop.
    TWallTargetId wall = combatManager::GetTargetWallIndex(iTargetGridIndex);
    TSkillMastery level;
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
    default:
        // Only catapults and Cyclopes have the wall attack ability.
        gpCombatManager->m_selectorArmy = this;
        return;
    }
    const type_ballistics_traits& ballistics = const_ballistics_traits[level];
    i32 shots = ballistics.shots;
    for (i32 i = 0; i < shots; i++) {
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
void army::attack_wall(TWallTargetId wall,
                       const type_ballistics_traits& ballistics)
{
    static const TWallTargetId walls[] = {
        eTargetUpperWall, eTargetMidUpperWall, eTargetLowerWall, eTargetMidLowerWall
    };
    i32 roll = SRandom(1, 100);
    i32 levels;
    // The last damage column gets whatever is left of the roll.
    for (levels = 0; levels < MAX_BALLISTICS_DAMAGE; levels++) {
        roll -= ballistics.chance_to_inflict_damage[levels];
        if (roll <= 0)
            break;
    }
    i32 chance;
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
void army::attack_wall(TWallTargetId wall, i32 levelsDestroyed)
{
    // In ERA every shot at a wall costs ammunition.
    if (Era::plugins())
        sMonInfo.numShots--;
    if (gpCombatManager->IsQuickCombat()) {
        gpCombatManager->DamageWall(wall, levelsDestroyed);
        return;
    }

    // Retail bug: The stack never turns. A Cyclops that has walked past the
    // wall throws the rock over its shoulder.
    const i32 destX = combatManager::wallTargets[wall].hit_x;
    const i32 destY = combatManager::wallTargets[wall].hit_y;

    i32 startX;
    if (facing == FACING_RIGHT)
        startX = gpCombatManager->cell[gridIndex].refX
                 + sMonFrameInfo.iMissileOffset[MISSILE_POSE_LEVEL][0];
    else
        startX = gpCombatManager->cell[gridIndex].refX
                 - sMonFrameInfo.iMissileOffset[MISSILE_POSE_LEVEL][0];
    i32 startY = gpCombatManager->cell[gridIndex].refY
                 + sMonFrameInfo.iMissileOffset[MISSILE_POSE_LEVEL][1];

    i32 dx = destX - startX;
    if (dx < 0)
        dx = -dx;
    i32 dy = destY - startY;
    float angle;
    if (dx == 0) {
        angle = (dy > 0) ? -90 : 90;
    } else {
        // Retail bug: Screen y grows downward and dy is not negated. The
        // shooter aims up at a low wall and down at a high one.
        const float RADIANS_TO_DEGREES = 57.2957763671875f;
        angle = static_cast<float>(
            atan(static_cast<double>(dy) / dx) * RADIANS_TO_DEGREES);
    }
    i32 pose;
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
        levelsDestroyed == 0 ? "WallMiss.82m"
                             : "WallHit.82m");
    gpCombatManager->ResetLimitCreature();
    gpCombatManager->MarkCreatureEffect(group, index);
    gpCombatManager->ComputeMaxExtent();
    HSAMPLE shoot_sample =
        gpSoundManager->MemorySample(armySample[SHOOT_SAMPLE]);

    const i32 numFrames = sMonFrameInfo.iAttackFrames > 0
                           ? sMonFrameInfo.iAttackFrames
                           : stdIcon->GetNumFrames(currFrameType);
    i32 delay = sMonFrameInfo.iAttackStartCycleTime / numFrames;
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
            ? "CSGRCK.DEF"
            : "SGEXPL.DEF");
    gpCombatManager->Extent = SLimitData(
        destX - explosion->GetWidth() / 2,
        destY - explosion->GetHeight() / 2,
        destX - explosion->GetWidth() / 2 + explosion->GetWidth() - 1,
        destY - explosion->GetHeight() / 2 + explosion->GetHeight() - 1);
    gpCombatManager->Extent.Clip(combatManager::CombatAreaLimits);

    for (i32 frame = 0; frame < explosion->GetNumFrames(); frame++) {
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

void army::Cure(i32 level, i32 iSpellPower, const hero* casting_hero)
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
    i32 healed = traits.m_power_factor * iSpellPower +
        traits.m_mastery_bonus[level];
    if (casting_hero)
        healed += casting_hero->GetHeroSpellBonus(eSpellCure, sMonInfo.level,
                                                  healed);
    residualDamage -= healed;
    if (residualDamage < 0)
        residualDamage = 0;
}

i32 army::MidY() const
{
    return gpCombatManager->cell[gridIndex].refY - image_height / 2;
}

i32 army::TopY() const
{
    return gpCombatManager->cell[gridIndex].refY - image_height;
}

i32 army::BottomY() const
{
    return gpCombatManager->cell[gridIndex].refY;
}

i32 army::MidX() const
{
    i32 x = gpCombatManager->cell[gridIndex].refX;
    if (Is(creatureDoubleWide))
        x += facing ? COMBAT_HEX_WIDTH / 2 : -COMBAT_HEX_WIDTH / 2;
    return x;
}

i32 army::RightX() const
{
    i32 offset;
    if (facing == FACING_LEFT)
        offset = OFFSET_X - stdIcon->GetCroppedX(cs_wait, 0);
    else
        offset = stdIcon->GetCroppedX(cs_wait, 0)
                 + stdIcon->GetCroppedWidth(cs_wait, 0) - OFFSET_X;
    return gpCombatManager->cell[gridIndex].refX + offset;
}

i32 army::LeftX() const
{
    i32 offset;
    if (facing == FACING_LEFT)
        offset = OFFSET_X - stdIcon->GetCroppedX(cs_wait, 0)
                 - stdIcon->GetCroppedWidth(cs_wait, 0);
    else
        offset = stdIcon->GetCroppedX(cs_wait, 0) - OFFSET_X;
    return gpCombatManager->cell[gridIndex].refX + offset;
}

i32 army::FrontX() const
{
    i32 offset = stdIcon->GetCroppedX(cs_wait, 0)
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
i32 army::get_second_grid_index() const
{
    if (!Is(creatureDoubleWide))
        return gridIndex;
    return gridIndex + OffsetToFront();
}

bool army::is_adjacent(i32 arg) const
{
    if (gpCombatManager->is_adjacent(gridIndex, arg))
        return true;
    if (Is(creatureDoubleWide))
        return gpCombatManager->is_adjacent(get_second_grid_index(), arg);
    return false;
}

bool army::is_adjacent(const army& other_army) const
{
    if (is_adjacent(other_army.gridIndex))
        return true;
    if (other_army.Is(creatureDoubleWide))
        return is_adjacent(other_army.get_second_grid_index());
    return false;
}

i32 army::OtherArmyAdjacent(i32 OAgroup, i32 OAindex)
{
    return is_adjacent(gpCombatManager->Armies[OAgroup][OAindex]);
}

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
void army::PlayAnimation(i32 sequence, i32 nframes, i32 start_frame)
{
    if (gpCombatManager->IsQuickCombat())
        return;
    if (nframes < 0)
        nframes = stdIcon->GetNumFrames(sequence) - start_frame;
    currFrameType = sequence;
    i32 period;
    if (sequence == cs_walk)
        period = static_cast<i32>(
            static_cast<float>(sMonFrameInfo.iWalkCycleTime)
            * combatManager::CombatSpeedMod[gConfig.iCombatSpeed]
            / static_cast<float>(stdIcon->GetNumFrames(sequence)));
    else
        period = static_cast<i32>(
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
i32 army::CanFit(i32 destIndex, i32 bAllowShifting, i32* iNewDestIndex) const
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

    i32 otherIndex = GetAdjacentCellIndex(destIndex, facing ? COMBAT_DIRECTION_EAST : COMBAT_DIRECTION_WEST);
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
    Era::rewardAction(false);
    Era::battleAction(*gpCombatManager, Era::ReadyStack, this);
    Era::commanderTurn(*this);
    Era::battlemageCast(*gpCombatManager, group);
    Era::battleAction(*gpCombatManager, Era::ActivateStack, this);
    Era::masterTurn(*this);
    if (residualDamage > 0) {
        // Retail bug: A Troll with the Elixir of Life has more than 50
        // hit points, so its top creature may not heal completely.
        const i32 regenLimit = Era::healing(this);
        if (regenLimit > 0) {
            residualDamage -= residualDamage > regenLimit ? regenLimit : residualDamage;
            if (!gpCombatManager->IsQuickCombat()) {
                SAMPLE2 sample = LoadPlaySample(
                    "Regener.wav");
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
    // A Troll returns wounded after the surviving creatures regenerate.
    Era::instinctActivation(*this);
    if (spellInfluence[eSpellFrenzy] != 0) {
        if (spellInfluence[eSpellFrenzy] > 1)
            spellInfluence[eSpellFrenzy]--;
        else
            CancelIndividualSpell(eSpellFrenzy);
    }
}

// Poison and summoned stack lifetimes start counting down after placement.
void army::ResetRound()
{
    if (numTroops <= 0)
        return;

    sMonInfo.attributes &= ~(creatureMorale | creatureWaiting | creatureDone);
    reset_this_round = false;
    Era::resetRoundMarks(*this);
    eraManeuver = false;
    set_retaliation_count();

    if (!gpCombatManager->InPlacementPhase) {
        DecrementSpellRounds();

        if (spellInfluence[eSpellPoison] > 0) {
            i32 oldHitPoints = sMonInfo.hitPoints;
            poison_penalty = max(poison_penalty - 0.1f, 0.5);
            adjust_hitpoints();
            i32 lost = oldHitPoints - sMonInfo.hitPoints;
            if (lost > 0) {
                bShowPowEffect = true;
                bSomeUnitsDamaged = true;
                SAMPLE2 poison_sample;
                if (!gpCombatManager->IsQuickCombat()) {
                    poison_sample = LoadPlaySample(
                        "Poison.wav");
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

i32 army::get_resurrection_size(const army* target) const
{
    i32 power = numTroops * PIT_LORD_RESURRECTION_HP;
    if (armyType == eCreatureArchangel || armyType == eCreatureSupremeArchangel) {
        power = numTroops * ARCHANGEL_RESURRECTION_HP;
        power /= target->sMonInfo.hitPoints;
        power = min(power, target->origNumTroops - target->numTroops);
        return power;
    }
    i32 max_hits = target->origNumTroops * target->sMonInfo.hitPoints;
    power = min(max_hits, power);
    power /= akCreatureTypeTraits[eCreatureSingleHornedDemon].hitPoints;
    power = min(power, target->origNumTroops);
    return power;
}

bool army::can_cast_resurrect(i32 hex) const
{
    if (!can_cast_resurrect())
        return false;
    const ECombatSide side = get_controlling_side();
    // Redundant. can_cast_resurrect() has already required a cast left.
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
static const i32 g_faerieDragonSpells[] = {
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

void army::set_dragon_spell()
{
    i32 total = 0;
    const i32* p = g_faerieDragonSpells;
    if (sMonInfo.m_numSpells == 0)
        return;
    while (*p >= 0) {
        total += *++p;
        ++p;
    }
    total = GameRand() % total;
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
        if (Era::plugins())
            fmt = Era::wogText(numTroops == 1 ? 35 : 34);
        else if (numTroops == 1)
            fmt = "The %s readies %s (press F to cast)";
        else
            fmt = "The %s ready %s (press F to cast)";
        gpCombatManager->mainWindow->combat_message(
            format_string(fmt, GetName(),
                          akSpellTraits[m_faerieDragonSpell].m_name)
                .c_str(),
            true, false);
    }
}

bool army::can_cast_spell(i32 hex) const
{
    if (Era::Rules::silenced(*this))
        return false;
    if (Era::commanderSpell(*this) >= 0)
        return Era::commanderCanCast(*this,hex);
    if (sMonInfo.m_numSpells == 0)
        return false;
    if (!gpCombatManager->can_cast_spells(get_controlling_side(), false))
        return false;
    if (!combatManager::ValidHex(hex))
        return false;
    army* target = gpCombatManager->cell[hex].get_army();
    switch (armyType) {
    case eCreatureArchangel:
    case eCreatureSupremeArchangel:
    case eCreaturePitFoe:
        return can_cast_resurrect(hex);
    case eCreatureCaliph:
        return target && get_valid_caliph_spells(target) > 0;
    case eCreatureSantaGremlin:
        if (!Era::plugins())
            return false;
        // They cast like a Faerie Dragon.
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
    default:
        return false;
    }
}

void army::cast_resurrect(i32 hex)
{
    army* target = gpCombatManager->find_resurrection_target(
        get_controlling_side(), hex, combatManager::eCasterCreature);
    if (!target)
        return;
    SAMPLE2 sound;
    if (!gpCombatManager->IsQuickCombat())
        sound = LoadPlaySample("Resurect.wav");
    gpCombatManager->Resurrect(target, numTroops * ARCHANGEL_RESURRECTION_HP,
                               false);
    if (!gpCombatManager->IsQuickCombat())
        WaitEndSample(sound);
}

void army::cast_demonic_resurrect(i32 hex)
{
    army* target = gpCombatManager->find_demonic_resurrection_target(
        get_controlling_side(), hex);
    if (!target)
        return;
    gpCombatManager->demonic_resurrection(this, target);
}

static bool group_has_melee(ECombatSide group)
{
    i32 i = gpCombatManager->numArmies[group];
    while (i-- > 0) {
        army* enemy = &gpCombatManager->Armies[group][i];
        if (!enemy->cannot_attack() && !enemy->can_shoot(NULL))
            return true;
    }
    return false;
}

static bool group_has_shooters(ECombatSide group)
{
    i32 i = gpCombatManager->numArmies[group];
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
static bool group_has_dragons(ECombatSide group)
{
    i32 i = gpCombatManager->numArmies[group];
    while (i-- > 0) {
        army* enemy = &gpCombatManager->Armies[group][i];
        if (enemy->Is(creatureKing1))
            return true;
    }
    return false;
}

// Master Genies and Enchanters share the same usefulness checks.
static bool isCreatureSpellUsefulOnTarget(i32 spell, const army* target)
{
    if (target->get_spell_time(SpellID(spell)))
        return false;
    const ECombatSide side = gpCombatManager->currControl;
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
        hero* enemyHero = gpCombatManager->Heroes[opposite_combat_side(side)];
        return enemyHero
               && enemyHero->IsWieldingArtifact(eArtifactSpellbook);
    }
    case eSpellCure:
        return target->residualDamage > 0;
    case eSpellPrayer:
        return !target->Is(creatureDone);
    case eSpellSlayer:
        return group_has_dragons(opposite_combat_side(side));
    case eSpellShield:
    case eSpellFireShield:
        return group_has_melee(opposite_combat_side(side));
    case eSpellAirShield:
        return group_has_shooters(opposite_combat_side(side));
    case eSpellPrecision:
        return target->can_shoot(NULL);
    case eSpellBloodLust:
        return !target->can_shoot(NULL);
    }
    return true;
}

// Retail bug: targets never advances. Every iteration checks the first
// stack on the chosen side. ERA repairs it.
static bool enchanterSpellHasTarget(i32 spell)
{
    const TSpellTraits& traits = akSpellTraits[spell];
    ECombatSide side = gpCombatManager->currControl;
    if (traits.m_karma < 0)
        side = opposite_combat_side(side);
    army* targets = gpCombatManager->Armies[side];
    i32 n = gpCombatManager->numArmies[side];
    while (n-- != 0) {
        if (isCreatureSpellUsefulOnTarget(spell, targets + (Era::plugins() ? n : 0)))
            return true;
    }
    return false;
}

bool is_valid_caliph_spell(SpellID spell, const army* target)
{
    const TSpellTraits& traits = akSpellTraits[spell];
    if (!(traits.m_flags & SPELL_FLAG_CALIPH_SPELL))
        return false;
    return isCreatureSpellUsefulOnTarget(spell, target);
}

i32 army::get_valid_caliph_spells(const army* target) const
{
    SpellID spell;
    i32 count = 0;
    for (spell = eSpellFirstCombatSpell; spell < kNumSpells;
         spell = SpellID(spell + 1)) {
        if (is_valid_caliph_spell(spell, target))
            count++;
    }
    return count;
}

void army::cast_caliph_spell(i32 hex)
{
    if (!combatManager::ValidHex(hex))
        return;
    army* target = gpCombatManager->cell[hex].get_army();
    if (!target)
        return;
    SpellID spell;
    i32 count = get_valid_caliph_spells(target);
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

army::SpellStrength army::get_creature_spell_strength() const
{
    SpellStrength strength;
    if (armyType == eCreatureSantaGremlin) {
        // Each Santa after the first contributes half a point of power.
        strength.mastery = eMasteryNone;
        strength.minimum = (numTroops - 1) / 2;
        strength.maximum = numTroops / 2;
    } else {
        strength.mastery = eMasteryAdvanced;
        strength.minimum = strength.maximum = Era::commanderUnit(armyType)
            ? Era::commanderPower(*this) : numTroops * FAERIE_DRAGON_SPELL_POWER;
    }
    return strength;
}

void army::cast_dragon_spell(i32 hex)
{
    if (!combatManager::ValidHex(hex))
        return;
    const SpellStrength strength = get_creature_spell_strength();
    const i32 power = strength.minimum == strength.maximum ? strength.minimum
        : strength.minimum + SRandom(0, 1);
    gpCombatManager->CastSpell(
        SpellID(m_faerieDragonSpell), hex, combatManager::eCasterCreature,
        combatManager::INVALID_HEX_INDEX, strength.mastery, power);
}

// Mass spells and their weights, terminated by -1.
static i32 g_enchanterSpells[] = {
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
bool army::cast_enchanter_spell()
{
    if (!gpCombatManager->can_cast_spells(gpCombatManager->currControl,
                                          false))
        return false;

    i32 total = 0;
    const i32* p = g_enchanterSpells;
    i32 spell;
    while (*p >= 0) {
        spell = *p++;
        if (enchanterSpellHasTarget(spell))
            total += *p;
        p++;
    }
    if (total == 0)
        return false;

    total = GameRand() % total;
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
        const ECombatSide side = get_controlling_side();
        i32 i;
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

void army::cast_spell(i32 hex)
{
    if (Era::commanderUnit(armyType) && !Era::commanderCanCast(*this, hex))
        return;
    const EFacing saved_facing = facing;
    if (!gpCombatManager->IsQuickCombat()) {
        i32 dest_x = gpCombatManager->cell[hex].refX;
        i32 dest_y = gpCombatManager->cell[hex].refY;
        i32 myX = MidX();
        i32 source_y = MidY();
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
        i32 dx = dest_x - myX;
        i32 dy = dest_y - source_y;
        if (dx < 0)
            dx = -dx;
        float angle;
        if (dx == 0) {
            angle = (dy > 0) ? -90 : 90;
        } else {
            // Retail bug: Screen y grows downward and dy is not negated. The
            // caster points up at a target below it and down at one above.
            const float RADIANS_TO_DEGREES = 57.2957763671875f;
            angle = static_cast<float>(
                atan(static_cast<double>(dy) / dx) * RADIANS_TO_DEGREES);
        }
        if (angle > 25.0f)
            currFrameType = cs_special_ur;
        else if (angle > -25.0f)
            currFrameType = cs_special_r;
        else
            currFrameType = cs_special_dr;
        i32 frames = stdIcon->GetNumFrames(currFrameType);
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
        i32 animation_delay = sMonFrameInfo.iAttackStartCycleTime / frames;
        for (currFrameIndex = 0; currFrameIndex < frames;
             currFrameIndex++) {
            gpCombatManager->DrawFrame(true, true, false, animation_delay, true, true);
        }
        currFrameIndex = frames - 1;
    }
    sMonInfo.m_numSpells--;
    switch (armyType) {
    case eCreatureArchangel:
    case eCreatureSupremeArchangel:
        cast_resurrect(hex);
        break;
    case eCreaturePitFoe:
        cast_demonic_resurrect(hex);
        break;
    case eCreatureCaliph:
        cast_caliph_spell(hex);
        break;
    case eCreatureFaerieDragon:
    case eCreatureSantaGremlin:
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
    default:
        // MoJumper2 (0x44825F) dispatches a Commander after the cast
        // animation and spell debit, just like a Faerie Dragon.
        if (Era::commanderUnit(armyType))
            Era::commanderCast(*this, hex);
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

i32 army::get_backlash_chance() const
{
    i32 effect = 0;
    if (spellInfluence[eSpellBacklash] > 0)
        effect = backlash_chance;
    if (armyType == eCreatureFaerieDragon)
        effect = max(effect, akSpellTraits[eSpellBacklash].m_mastery_bonus[eMasteryNone]);
    return effect;
}

void army::consider_attack(const army* enemy, i32 value, i32 attack_distance)
{
    i32 turns;
    if (!GetSpeed())
        turns = AI_ATTACK_THIS_TURN;
    else
        turns = (attack_distance + GetSpeed() - 1) / GetSpeed();
    if (turns < AI_ATTACK_THIS_TURN)
        turns = AI_ATTACK_THIS_TURN;
    if (turns == AI_ATTACK_THIS_TURN)
        AI_possible_targets |= 1 << enemy->index;
    if (AI_target) {
        i32 current = get_AI_target_time();
        if (turns > current)
            return;
        if (turns == current && value <= AI_target_value)
            return;
    }
    AI_target = enemy;
    AI_target_value = value;
    AI_target_distance = attack_distance;
}

i32 army::get_multi_head_directions(i32 our_hex, const army* enemy,
                                    i32 enemy_hex) const
{
    i32 mask = COMBAT_DIRECTION_WIDE_MASK;
    if (!Is(creatureDoubleWide))
        mask = COMBAT_DIRECTION_MASK;
    if (armyType == eCreatureCerberus) {
        const ECombatDirection direction = get_attack_direction(our_hex, enemy, enemy_hex);

        mask = 1 << direction;
        mask |= 1 << get_counter_clockwise(direction);
        mask |= 1 << get_clockwise(direction);
    }
    return mask;
}

i32 army::get_AI_target_time(i32 speed) const
{
    if (can_shoot(NULL) || !speed)
        return AI_ATTACK_THIS_TURN;
    i32 turns = (AI_target_distance + speed - 1) / speed;
    if (turns < AI_ATTACK_THIS_TURN)
        turns = AI_ATTACK_THIS_TURN;
    return turns;
}

i32 army::GetSpeed() const
{
    i32 speed = Era::instinctSpeed(*this);
    if (spellInfluence[eSpellMuckAndMire]) {
        if (Is(creatureSiegeWeapon))
            return 0;
        speed = static_cast<i32>(speed * slowPenalty);
        if (speed <= 0)
            speed = 1;
    }
    return speed;
}
