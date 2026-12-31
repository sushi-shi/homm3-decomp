#include "era_hooks.h"
#include "era_relics.h"
#include "era.h"
#include "era_rematch.h"
#include "era_creatures.h"
#include <limits.h>
#include "includes.h"

#include <algorithm>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "ai_combat.h"

#include "advmgr.h"
#include "ai_player.h"
#include "ai_tactical.h"
#include "armygrp.h"
#include "difficulty.h"
#include "game.h"
#include "hdoptions.h"
#include "hero.h"
#include "misc.h"
#include "philai.h"
#include "terrain.h"
#include "town.h"

i32 type_monster_data::get_enchantment_value(type_spell_choice& choice, const hero* casting_hero, const hero* target_hero) const
{
    if (total_value == 0)
        return 0;
    const i32 roundsPerStack = 5;
    i32 turns = choice.duration;
    if (turns > roundsPerStack)
        turns = roundsPerStack;
    i32 spellValue = akSpellTraits[choice.spell].m_AI_value[choice.mastery];
    float chance = get_spell_work_chance(choice.spell, type, casting_hero, target_hero);
    return static_cast<i32>(total_value * spellValue * turns * chance
        / (roundsPerStack * 100.0));
}

// Retail bug: old_hits multiplies by combat_value_per_hit. The
// resulting per-hit value distorts the later estimates of damage and
// resurrection.
void type_monster_data::cast_enchantment(i32 spell_value, bool increase)
{
    i64 change;
    double old_hits = total_value * combat_value_per_hit;
    change = spell_value;
    change *= value;
    change /= total_value;
    if (increase) {
        total_value += spell_value;
        value += static_cast<i32>(change);
    } else {
        total_value -= spell_value;
        value -= static_cast<i32>(change);
    }
    combat_value_per_hit = total_value / old_hits;
}

i32 type_monster_data::get_resurrection_value(type_spell_choice& choice, const hero* casting_hero) const
{
    if (original_number <= number)
        return 0;
    if (get_spell_work_chance(choice.spell, type, casting_hero, casting_hero) == 0.0)
        return 0;
    i32 hitPoints = akSpellTraits[choice.spell].m_power_factor * choice.power
                     + choice.get_mastery_value();
    i32 hits;
    i32 resurrected;
    if (casting_hero)
        hitPoints += casting_hero->GetHeroSpellBonus(
            choice.spell, akCreatureTypeTraits[type].level, hitPoints);
    hits = static_cast<i32>(hitPoints * combat_value_per_hit);
    resurrected = hits / value;
    resurrected = min(resurrected, original_number - number);
    return resurrected * value;
}

void type_monster_data::cast_resurrection(
    type_spell_choice& choice,
    const hero* casting_hero)
{
    i32 resurrected = get_resurrection_value(choice, casting_hero)
                       / value;
    number += resurrected;
    total_value += resurrected * value;
}

i32 type_monster_data::get_spell_damage(SpellID spell, const hero* casting_hero, const hero* target_hero, i32 damage) const
{
    if (total_value == 0)
        return 0;
    damage = static_cast<i32>(damage * get_spell_work_chance(spell, type, casting_hero, target_hero));
    if (damage == 0)
        return 0;
    damage = modify_spell_damage(damage, spell, type);
    if (damage == 0)
        return 0;
    damage = casting_hero->modify_spell_damage(spell, damage, NULL);
    if (damage == 0)
        return 0;
    damage *= combat_value_per_hit;
    return min(damage, total_value);
}

i32 type_monster_data::take_damage(i32 damage)
{
    if (total_value < damage) {
        damage = total_value;
        total_value = 0;
        number = 0;
    } else {
        total_value -= damage;
        number = (total_value + value - 1) / value;
    }
    return damage;
}

type_AI_combat_data::type_AI_combat_data(const hero* new_hero, const armyGroup* new_army, double base_modifier, const hero* _enemy_hero, const town* enemy_town, NewmapCell* map_cell)
{
    current_hero = const_cast<hero*>(new_hero);
    current_army = const_cast<armyGroup*>(new_army);
    check_wall_archery_penalty(enemy_town);
    enemy_hero = _enemy_hero;

    if (new_hero == NULL)
        mana = 0;
    else
        mana = current_hero->mana;

    // "game bug fixes extended.dll" (0x423F4A): the computer counts no spells
    // when it estimates a battle.
    can_cast_spells = !Era::plugins();
    if (current_hero == NULL
        || !current_hero->IsWieldingArtifact(eArtifactSpellbook))
        can_cast_spells = false;
    if (current_hero != NULL
        && current_hero->IsWieldingArtifact(eArtifactOrbOfInhibition))
        can_cast_spells = false;

    m_magicTerrain = MAGIC_TERRAIN_INVALID;
    if (map_cell != NULL) {
        const TAdventureObjectType specialTerrain = map_cell->get_special_terrain();
        if (specialTerrain == CURSED_GROUND) {
            m_magicTerrain = MAGIC_TERRAIN_CURSED_GROUND;
            // Earlier maps prohibit all spells on cursed ground.
            if (gpGame->iGameType < GAME_TYPE_SOD)
                can_cast_spells = false;
        } else if (specialTerrain == GARRISON) {
            can_cast_spells = false;
        } else {
            m_magicTerrain = NewmapCell::spellMasteryTerrain(specialTerrain);
        }
    }

    if (enemy_hero != NULL
        && enemy_hero->IsWieldingArtifact(eArtifactOrbOfInhibition))
        can_cast_spells = false;
    initialize_creatures(base_modifier, enemy_hero);
}

// Tactics determines when melee stacks can join the fight. Each hero's
// attack and defense cancel the opposing defense and attack before the
// remaining advantage scales the value of every creature.
void type_AI_combat_data::initialize_creatures(double base_modifier, const hero* enemy_hero)
{
    double force_modifier = base_modifier;
    i32 attack;
    i32 defense;
    double archery_modifier;
    i32 speed_bonus;
    type_monster_data unit;
    double hit_points;
    i32 speed;
    i32 i;
    TCreatureType creature;
    const TCreatureTypeTraits* traits;
    u32 attributes;

    tactics_advantage = 0;
    if (current_hero)
        tactics_advantage += current_hero->SSLevel[eSecSkillBattleTactics];
    if (enemy_hero) {
        tactics_advantage -= enemy_hero->SSLevel[eSecSkillBattleTactics];
        if (tactics_advantage < 0)
            tactics_advantage = 0;
    }

    if (current_hero) {
        attack = current_hero->GetPrimarySkill(ePriSkillAttack);
        defense = current_hero->GetPrimarySkill(ePriSkillDefense);
        if (enemy_hero) {
            attack -= min(attack, enemy_hero->GetPrimarySkill(ePriSkillDefense));
            defense -= min(defense, enemy_hero->GetPrimarySkill(ePriSkillAttack));
        }
        force_modifier = sqrt(attack * 0.05 + 1.0)
                         * sqrt(defense * 0.05 + 1.0)
                         * force_modifier;
    }

    if (current_hero)
        // The game takes only the bonus of Archery here, so the shooters of a
        // hero without the skill do nothing. ERA adds the shot itself
        // ("game bug fixes extended.dll", 0x42426D).
        archery_modifier = (current_hero->GetArcheryFactor() + (Era::plugins() ? 1.0f : 0.0f)) / 5.0;
    else
        archery_modifier = 0.2;

    speed_bonus = 0;
    if (current_hero)
        speed_bonus = current_hero->get_combat_speed_bonus();

    total_combat_value = 0;
    for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; i++) {
        creature = current_army->armies[i];
        if (creature != eCreatureNone) {
            traits = &akCreatureTypeTraits[creature];
            hit_points = traits->hitPoints;
            if (current_hero)
                hit_points += current_hero->get_hit_point_bonus(creature);
            speed = traits->speed + speed_bonus;
            attributes = traits->attributes;

            unit.index = i;
            unit.type = creature;
            unit.number = current_army->numTroops[i];
            unit.original_number = unit.number;
            unit.speed = speed;
            unit.value = static_cast<i32>(
                traits->baseFightValue * force_modifier
                * sqrt(hit_points / traits->hitPoints));
            unit.total_value = unit.value * unit.number;
            unit.catagory = get_catagory(creature, speed);
            unit.combat_value_per_hit = unit.value / hit_points;
            unit.melee_modifier = 0.2;
            unit.final_melee_modifier = 1.0;
            unit.ranged_modifier = 0.0;

            if (unit.catagory == const_ranged) {
                if (!(attributes & creatureNoMeleePenalty)) {
                    unit.melee_modifier = 0.1;
                    unit.final_melee_modifier = 0.7;
                }
                unit.ranged_modifier = archery_modifier;
                if (attributes & creatureTwoAttacks)
                    unit.ranged_modifier *= 2.0;
                if (wall_archery_penalty && creature != eCreatureArchMage && !shootsOverWalls(creature))
                    unit.ranged_modifier /= 2.0;
            }

            total_combat_value += unit.total_value;
            creatures.push_back(unit);
        }
    }

    std::sort(creatures.begin(), creatures.end());
}

// Knowing Earthquake removes both wall penalties. Ballistics reduces
// only the delay for ground troops. A Citadel absorbs the first level
// of Ballistics and a Castle absorbs the first two before the speed
// band drops below const_slow.
void type_AI_combat_data::check_wall_archery_penalty(const town* enemy_town)
{
    wall_archery_penalty = false;
    wall_speed_limit = 0;
    if (enemy_town != NULL) {
        if (enemy_town->HasBuilding(CASTLE_FORT_ID, false)) {
            wall_archery_penalty = true;
            wall_speed_limit = const_slow;
        }
        if (enemy_town->HasBuilding(CASTLE_CITADEL_ID, false)) {
            wall_archery_penalty = true;
            wall_speed_limit = const_slow + 1;
        }
        if (enemy_town->HasBuilding(CASTLE_CASTLE_ID, false)) {
            wall_archery_penalty = true;
            wall_speed_limit = const_slow + 2;
        }
        if (current_hero) {
            if (current_hero->SpellIsAvailable(eSpellEarthquake)) {
                wall_archery_penalty = false;
                wall_speed_limit = 0;
            }
            if (wall_speed_limit > 0) {
                wall_speed_limit -= current_hero->SSLevel[eSecSkillSiegeBallistics];
                if (wall_speed_limit < const_fast)
                    wall_speed_limit = const_fast;
            }
        }
        if (wall_speed_limit > const_slow)
            wall_speed_limit = const_slow;
    }
}

// A shooter can act at range from the start. Tactics shortens the
// approach for other stacks by two hexes per level of advantage.
// With no walls or Tactics, a speed-7 stack spends two full rounds
// covering 14 hexes and joins the charge in round 3. At speed 8
// it joins in round 2.
type_speed_catagory type_AI_combat_data::get_catagory(
    TCreatureType creature,
    i32 speed) const
{
    const TCreatureTypeTraits* traits = &akCreatureTypeTraits[creature];
    if (traits->attributes & creatureShootingArmy)
        return const_ranged;

    i32 tacticsDelay = COMBAT_GRID_LAST_PLAYABLE_COLUMN
        - COMBAT_GRID_FIRST_PLAYABLE_COLUMN
        - TACTICS_COLUMNS_PER_LEVEL * tactics_advantage;
    if (!speed && Era::plugins())
        speed = 1;
    speed = (tacticsDelay + speed) / speed;
    if (speed > const_slow)
        speed = const_slow;
    if (wall_speed_limit > speed && !(traits->attributes & creatureFlyingArmy))
        speed = wall_speed_limit;
    return static_cast<type_speed_catagory>(speed);
}

// ERA also spares the shooters without a wall penalty and the heroes with one
// of the two bows (0x424120, 0x424412).
bool type_AI_combat_data::shootsOverWalls(TCreatureType creature) const
{
    if (!Era::plugins())
        return false;
    if (current_hero && (current_hero->IsWieldingArtifact(eArtifactGoldenBow)
                         || current_hero->IsWieldingArtifact(eArtifactBowOfTheSharpshooter)))
        return true;
    return creature == eCreatureMage || creature == eCreatureEnchanter
        || creature == eCreatureArrowTower || Era::sharpshooter(creature);
}

void type_AI_combat_data::adjust_army(bool dismiss_hero)
{
    i16 i;
    if (total_combat_value == 0) {
        for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; i++)
            current_army->Dismiss(i);
        if (current_hero && dismiss_hero)
            gpAdvManager->HeroLoses(current_hero, advManager::FIZZLE_SOUND_KILL_FADE);
        return;
    }
    for (i = static_cast<i16>(creatures.size()); i-- > 0; ) {
        type_monster_data unit = creatures[i];
        if (unit.index < 0)
            continue;
        if (unit.number == 0)
            current_army->Dismiss(unit.index);
        else
            current_army->numTroops[unit.index] = unit.number;
    }
}

i32 type_AI_combat_data::get_fastest_speed() const
{
    i32 i;
    i32 fastest = 0;
    for (i = creatures.size(); i-- > 0; )
        if (creatures[i].number > 0)
            fastest = max(fastest, creatures[i].speed);
    return fastest;
}

i32 type_AI_combat_data::get_next_chain_lightning_target(i32 excluded, const type_AI_combat_data& defender, i32 start, i32 damage) const
{
    i32 i = start;
    if (damage == 0)
        return -1;
    while (i-- > 0) {
        if (excluded & (1 << i))
            continue;
        if (defender.creatures[i].get_spell_damage(eSpellChainLightning, current_hero,
                                                  defender.current_hero, damage) > 0)
            break;
    }
    if (i >= 0)
        return i;
    for (i = start; (u32)++i < defender.creatures.size(); ) {
        if (excluded & (1 << i))
            continue;
        if (defender.creatures[i].get_spell_damage(eSpellChainLightning, current_hero,
                                                  defender.current_hero, damage) > 0)
            break;
    }
    if ((u32)i >= defender.creatures.size())
        return -1;
    return i;
}

// Quick combat allows three jumps at every mastery, halving damage on
// each jump. On the battlefield, Advanced and Expert add a fourth jump.
void type_AI_combat_data::get_chain_lightning_value(type_spell_choice& choice, const type_AI_combat_data& defender, i32 damage) const
{
    i32 excluded = 1 << choice.target_hex;
    i32 target = choice.target_hex;
    for (i32 i = 0; i < 3; i++) {
        damage /= 2;
        target = get_next_chain_lightning_target(excluded, defender, target, damage);
        if (target < 0)
            break;
        choice.value += defender.creatures[target].get_spell_damage(
            choice.spell, current_hero, defender.current_hero, damage);
        excluded |= 1 << target;
    }
}

void type_AI_combat_data::get_area_value(type_spell_choice& choice, const type_AI_combat_data& defender, i32 damage, i32 extra_targets) const
{
    u32 i;
    // Area spells test adjacent army slots in order of increasing
    // creature value. For example, take four stacks A through D.
    //
    //     army slot          0  1  2  3  4  5  6
    //                        A  .  B  C  D  .  .
    //     sorted position    0  1  2  3
    //                        D  B  C  A
    //
    // Target 2 is C in slot 3. Its neighbors are D and B, in that order.
    i32 target_index = defender.creatures[choice.target_hex].index;
    for (i = 0; i < defender.creatures.size(); i++) {
        if (abs(target_index - defender.creatures[i].index) == 1) {
            i32 value = defender.creatures[i].get_spell_damage(choice.spell, current_hero,
                                                               defender.current_hero, damage);
            if (value > 0) {
                choice.value += value;
                if (--extra_targets == 0)
                    break;
            }
        }
    }
}

// The selected hex is an index in the sorted list of stacks.
void type_AI_combat_data::get_damage_spell_value(type_spell_choice& choice, const type_AI_combat_data& defender) const
{
    i32 damage = akSpellTraits[choice.spell].m_power_factor * choice.power
                  + choice.get_mastery_value();
    for (i32 i = defender.creatures.size(); i-- > 0; ) {
        i32 value = defender.creatures[i].get_spell_damage(choice.spell, current_hero,
                                                           defender.current_hero, damage);
        if (value > choice.value) {
            choice.target_hex = i;
            choice.value = value;
        }
    }
    if (choice.value > 0) {
        switch (choice.spell) {
        case eSpellChainLightning:
            get_chain_lightning_value(choice, defender, damage);
            break;
        case eSpellFrostRing:
        case eSpellSpontaneousCombustion:
        case eSpellMeteorShower:
            get_area_value(choice, defender, damage, 1);
            break;
        case eSpellFireblast:
            get_area_value(choice, defender, damage, 2);
            break;
        default:
            // Only the primary target contributes to the estimate.
            break;
        }
    }
}

void type_AI_combat_data::cast_chain_lightning(type_spell_choice& choice, type_AI_combat_data& defender, i32 damage) const
{
    i32 excluded = 1 << choice.target_hex;
    i32 target = choice.target_hex;
    i32 value;
    for (i32 i = 0; i < 3; i++) {
        damage /= 2;
        target = get_next_chain_lightning_target(
            excluded, defender, target, damage);
        if (target < 0)
            break;
        value = defender.creatures[target].get_spell_damage(
            choice.spell, current_hero, defender.current_hero, damage);
        value = defender.creatures[target].take_damage(value);
        defender.total_combat_value -= value;
        excluded |= 1 << target;
    }
}

void type_AI_combat_data::cast_area_effect(type_spell_choice& choice, type_AI_combat_data& defender, i32 damage, i32 extra_targets) const
{
    u32 i;
    i32 target_index = defender.creatures[choice.target_hex].index;
    for (i = 0; i < defender.creatures.size(); i++) {
        if (abs(target_index - defender.creatures[i].index) == 1) {
            i32 value = defender.creatures[i].get_spell_damage(
                choice.spell, current_hero, defender.current_hero, damage);
            if (value > 0) {
                value = defender.creatures[i].take_damage(value);
                defender.total_combat_value -= value;
                if (--extra_targets == 0)
                    break;
            }
        }
    }
}

void type_AI_combat_data::cast_damage_spell(type_spell_choice& choice, type_AI_combat_data& defender) const
{
    i32 damage = akSpellTraits[choice.spell].m_power_factor * choice.power
                  + choice.get_mastery_value();
    i32 value = defender.creatures[choice.target_hex].get_spell_damage(
        choice.spell, current_hero, defender.current_hero, damage);
    value = defender.creatures[choice.target_hex].take_damage(value);
    defender.total_combat_value -= value;
    switch (choice.spell) {
    case eSpellChainLightning:
        cast_chain_lightning(choice, defender, damage);
        break;
    case eSpellFrostRing:
    case eSpellSpontaneousCombustion:
    case eSpellMeteorShower:
        cast_area_effect(choice, defender, damage, 1);
        break;
    case eSpellFireblast:
        cast_area_effect(choice, defender, damage, 2);
        break;
    default:
        // The primary target already took the full hit.
        break;
    }
}

bool type_AI_combat_data::has_creature(TCreatureType creature) const
{
    for (i32 i = creatures.size(); i-- > 0; ) {
        if (creatures[i].type == creature && creatures[i].number > 0)
            return true;
    }
    return false;
}

i32 type_AI_combat_data::get_mass_damage_value(type_spell_choice& choice, const hero* casting_hero) const
{
    i32 i;
    i32 damage;
    i32 value = 0;
    damage = akSpellTraits[choice.spell].m_power_factor * choice.power
             + choice.get_mastery_value();
    for (i = creatures.size(); i-- > 0; )
        value += creatures[i].get_spell_damage(choice.spell, casting_hero, current_hero, damage);
    return value;
}

// Reject a spell that would wipe out this army or hurt it at least
// as much as the enemy.
void type_AI_combat_data::get_mass_damage_value(
    type_spell_choice& choice,
    type_AI_combat_data& defender) const
{
    i32 ownDamage = get_mass_damage_value(choice, current_hero);
    i32 defenderDamage = defender.get_mass_damage_value(choice, current_hero);
    if (ownDamage >= total_combat_value || ownDamage >= defenderDamage)
        return;
    choice.value = defenderDamage - ownDamage;
}

// Retail bug: each stack takes its own damage plus the damage actually
// taken by the previous stack. The first stack starts at zero.
void type_AI_combat_data::cast_mass_damage_spell(
    type_spell_choice& choice,
    const hero* casting_hero)
{
    i32 i;
    i32 damage;
    i32 value = 0;
    damage = akSpellTraits[choice.spell].m_power_factor * choice.power
             + choice.get_mastery_value();
    for (i = creatures.size(); i-- > 0; ) {
        value += creatures[i].get_spell_damage(
            choice.spell, casting_hero, current_hero, damage);
        value = creatures[i].take_damage(value);
        total_combat_value -= value;
    }
}

void type_AI_combat_data::get_enchantment_value(type_spell_choice& choice, const hero* casting_hero) const
{
    i32 value;
    i32 i;
    bool mass = !SpellTargetsASingleArmy(choice.spell, choice.mastery);
    for (i = creatures.size(); i-- > 0; ) {
        value = creatures[i].get_enchantment_value(choice, casting_hero, current_hero);
        if (mass) {
            choice.value += value;
        } else if (choice.value < value) {
            choice.target_hex = i;
            choice.value = value;
        }
    }
}

void type_AI_combat_data::get_enchantment_value(type_spell_choice& choice, type_AI_combat_data& defender) const
{
    if (!defender.can_cast_spells) {
        if (choice.spell == eSpellDispel
            || choice.spell == eSpellAntiMagic
            || choice.spell == eSpellProtectionFromAir
            || choice.spell == eSpellProtectionFromFire
            || choice.spell == eSpellProtectionFromWater
            || choice.spell == eSpellProtectionFromEarth
            || choice.spell == eSpellBacklash
            || choice.spell == eSpellCure)
            return;
    }
    if (choice.spell == eSpellDispel) {
        get_enchantment_value(choice, current_hero);
        if (choice.mastery < eMasteryAdvanced)
            return;
        // At Advanced, compare the best enemy target with our own.
        type_spell_choice our_choice = choice;
        defender.get_enchantment_value(choice, current_hero);
        if (choice.mastery == eMasteryAdvanced && our_choice.value < choice.value) {
            choice.second_target_hex = choice.target_hex;
            choice.target_hex = -1;
        }
    } else if (akSpellTraits[choice.spell].m_karma > 0) {
        get_enchantment_value(choice, current_hero);
    } else {
        defender.get_enchantment_value(choice, current_hero);
    }
}

void type_AI_combat_data::cast_enchantment(type_spell_choice& choice, const hero* casting_hero, bool increase)
{
    // Retail bug: this changes the values of the stacks but not their
    // total. After a curse all stacks can die while some of the total is
    // left. An attacker then wins the calculated battle although its whole
    // army is lost. A beaten defending hero stays on the map without one.
    i32 value;
    if (SpellTargetsASingleArmy(choice.spell, choice.mastery)) {
        value = creatures[choice.target_hex].get_enchantment_value(choice, casting_hero, current_hero);
        creatures[choice.target_hex].cast_enchantment(value, increase);
        return;
    }
    for (i32 i = creatures.size(); i-- > 0; ) {
        value = creatures[i].get_enchantment_value(choice, casting_hero, current_hero);
        if (value > 0)
            creatures[i].cast_enchantment(value, increase);
    }
}

void type_AI_combat_data::cast_enchantment(type_spell_choice& choice, type_AI_combat_data& defender)
{
    if (choice.spell == eSpellDispel) {
        if (choice.mastery < eMasteryExpert) {
            if (choice.target_hex < 0) {
                if (choice.second_target_hex < 0)
                    return;
                choice.target_hex = choice.second_target_hex;
                defender.cast_enchantment(choice, current_hero, false);
            } else {
                cast_enchantment(choice, current_hero, true);
            }
            return;
        }
        cast_enchantment(choice, current_hero, true);
        defender.cast_enchantment(choice, current_hero, false);
    } else if (akSpellTraits[choice.spell].m_karma > 0) {
        cast_enchantment(choice, current_hero, true);
    } else {
        defender.cast_enchantment(choice, current_hero, false);
    }
}

// The simulation handles Resurrection and Animate Dead here. It gives
// no value to Hypnotize or the elemental summoning spells.
void type_AI_combat_data::get_summoning_value(type_spell_choice& choice) const
{
    if (choice.spell != eSpellResurrection && choice.spell != eSpellAnimateDead)
        return;

    for (i32 i = creatures.size(); i-- > 0; ) {
        i32 value = creatures[i].get_resurrection_value(choice, current_hero);
        if (value > choice.value) {
            choice.value = value;
            choice.target_hex = i;
        }
    }
}

void type_AI_combat_data::cast_summoning(type_spell_choice& choice)
{
    if (choice.spell == eSpellResurrection || choice.spell == eSpellAnimateDead)
        creatures[choice.target_hex].cast_resurrection(choice, current_hero);
}

// The Recanter's Cloak on either side bars spells above level two.
// A surviving enemy Familiar returns a fifth of the cost to its hero.
void type_AI_combat_data::cast_spell(
    type_AI_combat_data& defender,
    type_speed_catagory round)
{
    SpellID spell;
    if (total_combat_value == 0 || mana == 0 || !can_cast_spells)
        return;

    type_spell_choice best_choice;
    i32 spell_power;
    i32 spell_duration;
    i32 manaCost;
    i32 bestManaCost;
    bool recantersCloak = false;
    TSkillMastery mastery;

    if (current_hero->IsWieldingArtifact(eArtifactRecantersCloak))
        recantersCloak = true;
    if (enemy_hero
        && enemy_hero->IsWieldingArtifact(eArtifactRecantersCloak))
        recantersCloak = true;

    spell_power = current_hero->GetPrimarySkill(ePriSkillPower);
    spell_duration = spell_power + current_hero->GetSpellDurationBonus();

    for (spell = eSpellFirstCombatSpell; spell < kNumSpells;
         spell = SpellID(spell + 1)) {
        if (!current_hero->SpellIsAvailable(spell))
            continue;

        if (akSpellTraits[spell].m_level > MAX_SPELL_LEVEL_ON_CURSED_GROUND
            && m_magicTerrain == MAGIC_TERRAIN_CURSED_GROUND)
            continue;
        if (akSpellTraits[spell].m_level > MAX_SPELL_LEVEL_WITH_RECANTERS_CLOAK
            && recantersCloak)
            continue;

        mastery = current_hero->get_spell_level(spell, m_magicTerrain);
        manaCost = current_hero->GetManaCost(spell, defender.current_army, m_magicTerrain);
        if (manaCost > mana)
            continue;

        type_spell_choice choice(spell,
                                  mastery, spell_power, spell_duration);
        switch (akSpellTraits[spell].m_flags & SPELL_FLAG_AI_CLASS_MASK) {
        case SPELL_FLAG_AI_DAMAGE:
            get_damage_spell_value(choice, defender);
            break;
        case SPELL_FLAG_AI_DAMAGE_ONCE:
            if (round == const_very_fast)
                get_damage_spell_value(choice, defender);
            break;
        case SPELL_FLAG_AI_MASS_DAMAGE:
            get_mass_damage_value(choice, defender);
            break;
        case SPELL_FLAG_AI_ENCHANTMENT:
            get_enchantment_value(choice, defender);
            break;
        case SPELL_FLAG_AI_SUMMONING:
            get_summoning_value(choice);
            break;
        }

        if (choice.value > best_choice.value) {
            best_choice = choice;
            bestManaCost = manaCost;
        }
    }

    if (best_choice.spell == eSpellNone)
        return;

    mana -= bestManaCost;
    if (defender.current_hero && defender.has_creature(eCreatureFamiliar))
        defender.mana += bestManaCost / FAMILIAR_MANA_DIVISOR;

    switch (akSpellTraits[best_choice.spell].m_flags
            & SPELL_FLAG_AI_CLASS_MASK) {
    case SPELL_FLAG_AI_DAMAGE:
    case SPELL_FLAG_AI_DAMAGE_ONCE:
        cast_damage_spell(best_choice, defender);
        return;
    case SPELL_FLAG_AI_MASS_DAMAGE:
        cast_mass_damage_spell(best_choice, current_hero);
        defender.cast_mass_damage_spell(
            best_choice, current_hero);
        return;
    case SPELL_FLAG_AI_ENCHANTMENT:
        cast_enchantment(best_choice, defender);
        return;
    case SPELL_FLAG_AI_SUMMONING:
        cast_summoning(best_choice);
        return;
    }
}

// The side with the fastest surviving stack casts first. Ties go to
// the side that initiated this exchange.
void type_AI_combat_data::cast_spells(
    type_AI_combat_data& defender,
    type_speed_catagory round)
{
    if (get_fastest_speed() < defender.get_fastest_speed()) {
        defender.cast_spell(*this, round);
        cast_spell(defender, round);
    } else {
        cast_spell(defender, round);
        defender.cast_spell(*this, round);
    }
}

// Never called. This helper spends damage on one speed band. The simulation
// distributes damage across a range with inflict_melee_damage.
i32 type_AI_combat_data::inflict_catagory_damage(i32 damage,
                                               type_speed_catagory catagory)
{
    for (u32 i = 0; i < creatures.size(); i++) {
        if (creatures[i].catagory == catagory) {
            damage -= creatures[i].take_damage(damage);
            if (damage == 0)
                return 0;
        }
    }
    return damage;
}

// Each stack takes its share of the remaining damage. Three stacks
// of equal value split 10 points as 10 / 3 = 3, then 7 / 2 = 3,
// leaving 4 for the last stack.
i32 type_AI_combat_data::inflict_melee_damage(i32 damage, i32 start, i32 speed_limit)
{
    u32 i;
    i32 sum = 0;
    i32 share;
    for (i = 0; i < creatures.size(); i++)
        if (creatures[i].catagory >= start && creatures[i].catagory <= speed_limit)
            sum += creatures[i].total_value;
    for (i = 0; i < creatures.size(); i++) {
        if (creatures[i].catagory >= start && creatures[i].catagory <= speed_limit
            && creatures[i].total_value > 0) {
            share = static_cast<i32>(static_cast<double>(damage)
                                     * creatures[i].total_value / sum);
            sum -= creatures[i].total_value;
            damage -= creatures[i].take_damage(share);
            if (damage <= 0 || sum <= 0)
                return damage;
        }
    }
    return damage;
}

void type_AI_combat_data::kill()
{
    total_combat_value = 0;
    for (i32 i = creatures.size(); i-- > 0; ) {
        creatures[i].number = 0;
        creatures[i].total_value = 0;
    }
}

void type_AI_combat_data::inflict_damage(i32 damage, i32 blocker_speed)
{
    total_combat_value -= damage;
    if (total_combat_value <= 0) {
        kill();
        return;
    }
    damage = inflict_melee_damage(damage, const_very_fast, blocker_speed);
    if (damage == 0)
        return;
    inflict_melee_damage(damage, const_ranged, const_slow);
}

i32 type_AI_combat_data::get_attack(type_speed_catagory speed_limit, bool shooters_blocked) const
{
    i32 value = 0;
    for (i32 i = creatures.size(); i-- > 0; ) {
        const type_monster_data& monster = creatures[i];
        if (monster.catagory <= speed_limit) {
            if (!shooters_blocked && monster.catagory == const_ranged)
                value = static_cast<i32>(value + monster.number * monster.value
                                         * monster.ranged_modifier);
            else
                value = static_cast<i32>(value + monster.number * monster.value
                                         * monster.melee_modifier);
        }
    }
    // A huge army runs over; ERA takes the largest number then (0x426390).
    if (value < 0 && total_combat_value && Era::plugins())
        value = INT_MAX;
    return value;
}

i32 type_AI_combat_data::get_final_melee_value() const
{
    i32 value = 0;
    for (i32 i = creatures.size(); i-- > 0; )
        value = static_cast<i32>(value + creatures[i].total_value * creatures[i].final_melee_modifier);
    return value;
}

// Both shots use the armies as they stood before either shot landed.
void type_AI_combat_data::do_ranged_combat(
    type_AI_combat_data& defender)
{
    i32 ourAttack = get_attack(const_ranged, false);
    i32 theirAttack = defender.get_attack(const_ranged, false);
    inflict_damage(theirAttack, 0);
    defender.inflict_damage(ourAttack, 0);
}

void type_AI_combat_data::do_melee_combat(
    type_speed_catagory attacker_speed,
    type_AI_combat_data& defender)
{
    i32 ourAttack = get_attack(attacker_speed, false);
    i32 theirAttack = defender.get_attack(const_slow, true);
    inflict_damage(theirAttack, attacker_speed);
    defender.inflict_damage(ourAttack, 0);
}

void type_AI_combat_data::do_melee_combat(
    type_AI_combat_data& defender)
{
    i32 ourAttack = get_attack(const_slow, true);
    i32 theirAttack = defender.get_attack(const_slow, true);
    inflict_damage(theirAttack, 0);
    defender.inflict_damage(ourAttack, 0);
}

inline type_AI_combat_data::type_AI_combat_data(
    const type_AI_combat_data& __that)
    : creatures(__that.creatures),
      m_magicTerrain(__that.m_magicTerrain),
      mana(__that.mana),
      can_cast_spells(__that.can_cast_spells),
      total_combat_value(__that.total_combat_value),
      tactics_advantage(__that.tactics_advantage),
      current_hero(__that.current_hero),
      current_army(__that.current_army),
      enemy_hero(__that.enemy_hero),
      wall_archery_penalty(__that.wall_archery_penalty),
      wall_speed_limit(__that.wall_speed_limit)
{
}

void type_AI_combat_data::do_general_melee(type_AI_combat_data& defender)
{
    float attacker = static_cast<float>(get_final_melee_value());
    float target = static_cast<float>(defender.get_final_melee_value());
    if (attacker == 0.0 || target == 0.0)
        return;
    float ratio;
    if (attacker > target) {
        defender.kill();
        ratio = target / attacker + 0.05;
        inflict_damage(static_cast<i32>(target * ratio), 0);
    } else {
        kill();
        ratio = attacker / target + 0.05;
        defender.inflict_damage(static_cast<i32>(attacker * ratio), 0);
    }
}

bool type_AI_combat_data::choose_melee(
    const type_AI_combat_data& enemy,
    type_speed_catagory current_round) const
{
    i16 bestRound;
    i32 value;
    i32 best_value;
    i32 meleeRound;
    i32 round;
    i32 index;
    for (index = creatures.size(); index-- > 0; ) {
        if (creatures[index].catagory <= current_round
            && creatures[index].catagory != const_ranged
            && creatures[index].number > 0)
            break;
    }
    if (index < 0)
        return false;

    // Try the latest start first, on fresh copies of both armies.
    // Each numbered round starts with spells.
    //
    //     first melee     round 1   round 2   round 3   finish
    //          4            shoot     shoot     shoot     melee
    //          3            shoot     shoot     melee     melee
    //          2            shoot     melee     melee     melee
    //          1            melee     melee     melee     melee
    //
    // Past rounds drop out of the trial. A tie favors waiting.
    for (meleeRound = const_slow;
         meleeRound >= current_round;
         meleeRound--) {
        type_AI_combat_data local_data(*this);
        type_AI_combat_data local_enemy(enemy);

        for (round = current_round;
             round < meleeRound && local_data.get_total() > 0
             && local_enemy.get_total() > 0;
             round++) {
            local_data.cast_spells(
                local_enemy, (type_speed_catagory)round);
            local_data.do_ranged_combat(local_enemy);
        }

        for (round = meleeRound;
             round < const_slow && local_data.get_total() > 0
             && local_enemy.get_total() > 0;
             round++) {
            local_data.cast_spells(
                local_enemy, (type_speed_catagory)round);
            local_data.do_melee_combat(
                (type_speed_catagory)round, local_enemy);
        }

        local_data.do_general_melee(local_enemy);
        value = local_data.get_total();
        if (value == 0)
            value = -local_enemy.get_total();
        if (meleeRound == const_slow || best_value < value) {
            best_value = value;
            bestRound = static_cast<i16>(meleeRound);
        }
    }
    return bestRound == current_round;
}

void type_AI_combat_data::simulate_combat(type_AI_combat_data& defender)
{
    for (i32 round = const_very_fast;
         round < const_slow && total_combat_value > 0 && defender.get_total() > 0;
         round++) {
        bool weMelee = choose_melee(
            defender, (type_speed_catagory)round);
        bool theyMelee = defender.choose_melee(
            *this, (type_speed_catagory)round);
        cast_spells(defender, (type_speed_catagory)round);
        // When only we charge, our slower stacks sit out and our shooters
        // still fire. If the defender charges, everyone fights in melee.
        if (weMelee) {
            if (theyMelee)
                do_melee_combat(defender);
            else
                do_melee_combat(
                    (type_speed_catagory)round, defender);
        } else if (theyMelee) {
            // ERA treats both sides alike (0x426D17, 0x426D4B).
            if (Era::plugins())
                defender.do_melee_combat((type_speed_catagory)round, *this);
            else
                defender.do_melee_combat(*this);
        } else {
            do_ranged_combat(defender);
        }
    }
    do_general_melee(defender);
}

// Eagle Eye learns the first eligible combat spell available to the loser.
static void do_eagle_eye(hero* winner, hero* loser)
{
    if (winner->SSLevel[eSecSkillEagleEye] <= eMasteryNone
        || !winner->IsWieldingArtifact(eArtifactSpellbook))
        return;

    for (i16 spell = 0; spell < kNumSpells; ++spell) {
        if (!loser->SpellIsAvailable(spell) || winner->SpellIsAvailable(spell))
            continue;

        const TSpellTraits& traits = akSpellTraits[spell];
        if (winner->SSLevel[eSecSkillEagleEye] + 1 >= traits.m_level
            && (traits.m_flags & SPELL_FLAG_COMBAT)
            && traits.m_level <= winner->SSLevel[eSecSkillWisdom]
                + MAX_SPELL_LEVEL_WITHOUT_WISDOM) {
            winner->AddSpell(spell);
            return;
        }
    }
}

void create_skeletons(const hero* current_hero, const armyGroup* deadArmy, armyGroup& destination)
{
    float factor = current_hero->GetNecromancyFactor(true);
    if (factor > 0.0f) {
        factor += 0.02f;
        TCreatureType skeleton = const_cast<hero*>(current_hero)->getNecromancyCreature();
        i32 skeletonHitPoints = akCreatureTypeTraits[skeleton].hitPoints;
        i32 total = 0;
        for (i32 i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; i++) {
            if (deadArmy->armies[i] == eCreatureNone)
                continue;
            i32 count = deadArmy->numTroops[i];
            i32 hitPoints = akCreatureTypeTraits[deadArmy->armies[i]].hitPoints;
            if (hitPoints > skeletonHitPoints)
                hitPoints = skeletonHitPoints;
            i32 deadHitPoints = hitPoints * count;
            i32 raised = static_cast<i32>(deadHitPoints * factor / skeletonHitPoints);
            if (raised > count)
                raised = count;
            total += raised;
        }
        if (total < 1)
            total = 1;
        // Retail bug: a played battle raises fewer of the upgraded creature
        // if the basic one finds no slot. Here all of the raised undead are
        // lost.
        destination.Add(skeleton, total);
    }
}

void type_AI_combat_data::do_aftermath(type_AI_combat_data& defender, town* city, i32 winningGroup)
{
    armyGroup* defeatedArmy;
    hero* defeatedHero;
    bool retreated = false;
    defeatedArmy = defender.get_army();
    defeatedHero = defender.get_hero();

    if (current_hero)
        current_hero->mana = static_cast<i16>(mana);
    if (defeatedHero)
        defeatedHero->mana = static_cast<i16>(defender.mana);

    if (total_combat_value > 0) {
        if (current_hero) {
            i32 experience;
            // ERA keeps the draw, but no loser gets away with the artifacts
            // (0x426F41).
            if (defeatedHero && Random(0, 100) < (Era::plugins() ? 0 : 60))
                retreated = true;
            if (retreated)
                experience = gpGame->ExperienceValueOfStack(
                    defeatedArmy, NULL);
            else
                experience = gpGame->ExperienceValueOfStack(
                    defeatedArmy, defeatedHero);
            experience = static_cast<i32>(
                static_cast<float>(experience) * current_hero->GetExperienceBonusFactor());
            Era::BattleOutcome outcome(winningGroup, winningGroup ? defeatedHero : current_hero,
                                       winningGroup ? current_hero : defeatedHero,
                                       city != NULL, true, retreated, false);
            current_hero->GiveExperience(outcome.experience(experience));

            if (defeatedHero)
                defeatedHero->remove_artifact(eArtifactHolyGrail);
            // Retail bug: the artifacts go the wrong way, from the winner to
            // the loser, who is then gone with them. With HD+ and in ERA
            // (0x426FA2) the winner takes the loser's.
            if (!retreated && defeatedHero) {
                if (gHDOptions.hdPlus || Era::plugins())
                    current_hero->TransferArtifacts(defeatedHero);
                else
                    defeatedHero->TransferArtifacts(current_hero);
            }

            if (city && winningGroup == COMBAT_WINNER_LEFT)
                gpGame->ClaimTown(city->id, current_hero->playerOwner, false, true);
        }
    } else if (current_hero) {
        current_hero->remove_artifact(eArtifactHolyGrail);
    }

    adjust_army(true);
    // ERA empties the beaten army last, so that Necromancy counts all of its
    // dead (0x426FE4, 0x426EE0).
    if (!Era::plugins())
        defender.adjust_army(true);

    if (total_combat_value > 0 && current_hero) {
        // Retail bug: defeatedArmy still points to the army just adjusted.
        // If it was wiped out, its seven counts are already zero. A hero
        // with Necromancy can then raise only the minimum of one.
        create_skeletons(current_hero, defeatedArmy, *current_army);

        if (defeatedHero)
            do_eagle_eye(current_hero, defeatedHero);
    }

    if (current_hero)
        current_hero->ApplyBattleWinTemps();
    if (defeatedHero)
        defeatedHero->ApplyBattleLossTemps();
    if (Era::plugins())
        defender.adjust_army(true);
}

// Quick combat applies the outcome and returns whether the attacker won.
bool AI_quick_combat(hero* attacking_hero, hero* defending_hero, armyGroup& defending_army, town* defending_town, NewmapCell* cell)
{
    float attackerModifier = Random(75, 125) / 100.0f;
    float defenderModifier = Random(75, 125) / 100.0f;
    type_AI_combat_data attacker(attacking_hero, &attacking_hero->heroArmy,
                                 attackerModifier, defending_hero,
                                 defending_town, cell);
    type_AI_combat_data defender(defending_hero, &defending_army,
                                 defenderModifier, attacking_hero, NULL, cell);
    {
        Era::BattleEquipment equipment(attacking_hero, defending_hero, NULL);
        attacker.simulate_combat(defender);
    }
    if (attacker.get_total() > 0) {
        attacker.do_aftermath(defender, defending_town, COMBAT_WINNER_LEFT);
        return true;
    }
    defender.do_aftermath(attacker, defending_town, COMBAT_WINNER_RIGHT);
    return false;
}

// Auto combat updates troops and mana. Its caller handles the aftermath.
void AI_auto_combat(hero* attacking_hero, hero* defending_hero, armyGroup& attacking_army, armyGroup& defending_army, const town* defending_town, NewmapCell* cell)
{
    float attacker_luck = Random(75, 125) / 100.0f;
    float defenderModifier = Random(75, 125) / 100.0f;
    type_AI_combat_data attacker(attacking_hero, &attacking_army,
                                 attacker_luck, defending_hero,
                                 defending_town, cell);
    type_AI_combat_data defender(defending_hero, &defending_army,
                                 defenderModifier, attacking_hero, NULL, cell);
    attacker.simulate_combat(defender);
    attacker.adjust_army(false);
    defender.adjust_army(false);
    attacking_hero->mana = static_cast<i16>(attacker.get_mana());
    if (defending_hero)
        defending_hero->mana = static_cast<i16>(defender.get_mana());
}

i32 AI_value_of_combat(const hero* attacking_hero, const hero* defending_hero,
                       const armyGroup& defending_army,
                       const town* defending_town, NewmapCell* cell)
{
    // When a human is involved, difficulty sets the strength the AI
    // assumes for the defending side. Otherwise it assumes 125%.
    static double defense_estimates[GAME_DIFFICULTY_COUNT] = {
        0.5, 0.5, 1.0, 1.25, 1.25
    };
    // A creature id past the last war machine (a map made for another
    // edition, or damaged data) has no traits to simulate: the computer
    // never attacks such an army. The original's estimate read past the
    // creature tables. ERA has creatures past the war machines.
    const TCreatureType lastCreature = Era::plugins() ? eCreatureDracolich : eCreatureArrowTower;
    for (i32 slot = 0; slot < armyGroup::ARMY_GROUP_SLOT_COUNT; slot++) {
        if (defending_army.armies[slot] > lastCreature)
            return AI_INVALID_ARMY_VALUE;
    }
    armyGroup local_army = attacking_hero->heroArmy;
    armyGroup local_defender = defending_army;
    double aggression = attacking_hero->get_aggression();
    double defender_luck = 1.25;
    bool humanCombat = false;

    if (gpGame->sMapHeader.m_victoryCondition.Type == eVCDefeatHero
        && gpGame->sMapHeader.m_victoryCondition.HeroID == attacking_hero->id)
        aggression *= 0.5;

    if (attacking_hero
        && attacking_hero->belongs_to_human())
        humanCombat = true;
    if (defending_hero
        && defending_hero->belongs_to_human())
        humanCombat = true;
    if (defending_town && defending_town->playerOwner >= 0
        && gpGame->IsHuman(defending_town->playerOwner))
        humanCombat = true;
    if (humanCombat)
        defender_luck = defense_estimates[gpGame->sSetup.difficulty];

    type_AI_combat_data attacker(attacking_hero, &local_army, aggression,
                                 defending_hero, defending_town, cell);
    type_AI_combat_data defender(defending_hero, &local_defender,
                                 defender_luck, attacking_hero, NULL, cell);
    i32 value;
    i32 experience;
    i32 originalValue;
    i32 armyLoss;
    attacker.simulate_combat(defender);
    if (attacker.get_total() == 0)
        return AI_DEFEAT_VALUE;

    const armyGroup before = local_army;
    attacker.adjust_army(true);
    // No stack can come out of the estimate larger than it went in (0x4274D4).
    if (Era::plugins())
        for (i32 slot = 0; slot < armyGroup::ARMY_GROUP_SLOT_COUNT; ++slot)
            if (local_army.armies[slot] != eCreatureNone
                && local_army.numTroops[slot] > before.numTroops[slot])
                local_army.numTroops[slot] = before.numTroops[slot];
    experience = static_cast<i32>(
        static_cast<float>(gpGame->ExperienceValueOfStack(&defending_army, NULL))
        * attacking_hero->GetExperienceBonusFactor());
    value = static_cast<i32>(
        static_cast<float>(experience) * value_of_experience(attacking_hero, local_army));

    create_skeletons(attacking_hero, &defending_army, local_army);
    originalValue = attacking_hero->heroArmy.get_AI_value();
    armyLoss = originalValue - local_army.get_AI_value();
    value -= armyLoss;
    if (value < 0 && armyLoss * 4 < originalValue)
        value = 0;

    if (defending_hero || defending_town) {
        i16 defenderPlayer = NO_PLAYER;
        if (defending_hero)
            defenderPlayer = defending_hero->playerOwner;
        if (defending_town)
            defenderPlayer = defending_town->playerOwner;
        value = static_cast<i32>(
            value + defending_army.get_creature_value()
                    * type_AI_player::get_attack_bonus(defenderPlayer));
    }

    if (defending_hero) {
        if (gpGame->sMapHeader.m_victoryCondition.Type
                == eVCDefeatHero
            && gpGame->sMapHeader.m_victoryCondition.HeroID == defending_hero->id
            && gpGame->sMapHeader.m_victoryCondition
                .applies_to_player(giCurPlayer))
            value += AI_OBJECTIVE_VALUE;
        if (gpGame->sMapHeader.m_lossCondition.Type == eLCLoseHero
            && gpGame->sMapHeader.m_lossCondition.HeroID == defending_hero->id)
            value += AI_OBJECTIVE_VALUE;
    }
    return value;
}

// Never called.
// Estimate a fight with one stack. The active callers build the defending
// army themselves and pass it to the full evaluator.
i32 AI_value_of_combat(const hero* attacking_hero, TCreatureType type, i32 size,
                     NewmapCell* cell)
{
    armyGroup monsters(type, size);
    return AI_value_of_combat(attacking_hero, NULL, monsters, NULL, cell);
}

i32 AI_approximate_strength(const hero* current_hero)
{
    return Era::renown(*current_hero, AI_approximate_strength(current_hero, current_hero->heroArmy));
}

i32 AI_approximate_strength(const hero* current_hero, const armyGroup& current_army)
{
    i32 value = current_army.get_AI_value();
    if (current_hero != NULL)
        value = static_cast<i32>(value * current_hero->get_combat_value_modifier());
    return value;
}
