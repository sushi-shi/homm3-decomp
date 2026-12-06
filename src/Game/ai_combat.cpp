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
#include "game.h"
#include "hero.h"
#include "magicterrain.h"
#include "misc.h"
#include "terrain.h"
#include "town.h"

// Familiar's 0x2b identity is shared through TCreatureType.

float value_of_experience(const hero* current_hero, const armyGroup& current_army);

long type_monster_data::get_enchantment_value(type_spell_choice& choice, const hero* casting_hero, const hero* target_hero) const
{
    if (total_value == 0)
        return 0;
    long turns = choice.duration;
    if (turns > 5)
        turns = 5;
    long spellValue = akSpellTraits[choice.spell].m_AI_value[choice.mastery];
    float chance = get_spell_work_chance(choice.spell, type, casting_hero, target_hero);
    return static_cast<long>(spellValue * turns * total_value * chance / 500.0);
}

void type_monster_data::cast_enchantment(long spell_value, bool increase)
{
    double previous = total_value * combat_value_per_hit;
    __int64 perCreature =
        static_cast<__int64>(value) * spell_value / total_value;
    if (increase) {
        total_value += spell_value;
        value += static_cast<long>(perCreature);
    } else {
        total_value -= spell_value;
        value -= static_cast<long>(perCreature);
    }
    combat_value_per_hit = total_value / previous;
}

long type_monster_data::get_resurrection_value(type_spell_choice& choice, const hero* casting_hero) const
{
    if (original_number <= number)
        return 0;
    if (get_spell_work_chance(choice.spell, type, casting_hero, casting_hero) == 0.0)
        return 0;
    long hitPoints = choice.get_mastery_value()
                 + akSpellTraits[choice.spell].m_power_factor * choice.power;
    if (casting_hero)
        hitPoints += const_cast<hero*>(casting_hero)->GetHeroSpellBonus(
            choice.spell, akCreatureTypeTraits[type].level, hitPoints);
    long resurrected = min(static_cast<long>(hitPoints * combat_value_per_hit) / value,
                           original_number - number);
    return resurrected * value;
}

void type_monster_data::cast_resurrection(
    type_spell_choice& choice,
    const hero* casting_hero)
{
    long resurrected = get_resurrection_value(choice, casting_hero)
                       / value;
    number += resurrected;
    total_value += resurrected * value;
}

long type_monster_data::get_spell_damage(SpellID spell, const hero* casting_hero, const hero* target_hero, long damage) const
{
    if (total_value == 0)
        return 0;
    damage = static_cast<long>(get_spell_work_chance(spell, type, casting_hero, target_hero) * damage);
    if (damage == 0)
        return 0;
    damage = modify_spell_damage(damage, spell, type);
    if (damage == 0)
        return 0;
    damage = const_cast<hero*>(casting_hero)->modify_spell_damage(spell, damage, NULL);
    if (damage == 0)
        return 0;
    damage *= combat_value_per_hit;
    return min(damage, total_value);
}

long type_monster_data::take_damage(long damage)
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

    can_cast_spells = true;
    if (current_hero == NULL
        || !current_hero->IsWieldingArtifact(eArtifactSpellbook))
        can_cast_spells = false;
    if (current_hero != NULL
        && current_hero->IsWieldingArtifact(eArtifactOrbOfInhibition))
        can_cast_spells = false;

    m_magicTerrain = MAGIC_TERRAIN_INVALID;
    if (map_cell != NULL) {
        switch (map_cell->get_special_terrain()) {
        case MAGIC_PLAINS:
            m_magicTerrain = MAGIC_TERRAIN_MAGIC_PLAINS;
            break;
        case LUCID_POOLS:
            m_magicTerrain = MAGIC_TERRAIN_LUCID_POOLS;
            break;
        case FIERY_FIELDS:
            m_magicTerrain = MAGIC_TERRAIN_FIERY_FIELDS;
            break;
        case ROCKLANDS:
            m_magicTerrain = MAGIC_TERRAIN_ROCKLANDS;
            break;
        case MAGIC_CLOUDS:
            m_magicTerrain = MAGIC_TERRAIN_MAGIC_CLOUDS;
            break;
        case CURSED_GROUND:
            m_magicTerrain = MAGIC_TERRAIN_CURSED_GROUND;
            if (gpGame->m_gameVersion >= 2)
                break;
            // fall through: older versions forbid spells on cursed ground
        case GARRISON:
            can_cast_spells = false;
            break;
        }
    }

    if (enemy_hero != NULL
        && enemy_hero->IsWieldingArtifact(eArtifactOrbOfInhibition))
        can_cast_spells = false;
    initialize_creatures(base_modifier, enemy_hero);
}

// Line 222 copies base_modifier before the tactics stores. The sort takes
// the vector's begin/end.
void type_AI_combat_data::initialize_creatures(double base_modifier, const hero* enemy_hero)
{
    type_monster_data unit;
    long speed_bonus;
    double hit_points;
    double force_modifier = base_modifier;
    double archery_modifier;
    long hit_bonus;

    tactics_advantage = 0;
    if (current_hero)
        tactics_advantage = current_hero->get_secondary_skill(eSecSkillBattleTactics);
    if (enemy_hero) {
        tactics_advantage -= enemy_hero->get_secondary_skill(eSecSkillBattleTactics);
        if (tactics_advantage < 0)
            tactics_advantage = 0;
    }

    if (current_hero) {
        long attack = current_hero->GetPrimarySkill(ePriSkillAttack);
        long defense = current_hero->GetPrimarySkill(ePriSkillDefense);
        if (enemy_hero) {
            long enemyDefense = enemy_hero->GetPrimarySkill(ePriSkillDefense);
            attack -= min(attack, enemyDefense);
            long enemyAttack = enemy_hero->GetPrimarySkill(ePriSkillAttack);
            defense -= min(defense, enemyAttack);
        }
        force_modifier = sqrt(attack * 0.05 + 1.0)
                         * sqrt(defense * 0.05 + 1.0)
                         * base_modifier;
    }

    if (current_hero)
        archery_modifier = current_hero->GetArcheryFactor() / 5.0;
    else
        archery_modifier = 0.2;

    speed_bonus = 0;
    if (current_hero)
        speed_bonus = current_hero->get_combat_speed_bonus();

    total_combat_value = 0;
    for (long i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; i++) {
        TCreatureType creature = current_army->armies[i];
        if (creature == eCreatureNone)
            continue;

        int creatureId = creature;
        const TCreatureTypeTraits& traits = akCreatureTypeTraits[creatureId];
        hit_points = traits.hitPoints;
        if (current_hero) {
            hit_bonus = current_hero->get_hit_point_bonus(creatureId);
            hit_points += hit_bonus;
        }

        long speed = traits.speed + speed_bonus;
        unsigned int attributes = traits.attributes;

        unit.index = i;
        unit.type = creature;
        unit.number = current_army->numTroops[i];
        unit.original_number = unit.number;
        unit.speed = speed;
        unit.value = static_cast<long>(
            sqrt(hit_points / traits.hitPoints)
            * traits.baseFightValue * force_modifier);
        unit.total_value = unit.value * unit.number;
        unit.catagory = get_catagory(creature, speed);
        unit.combat_value_per_hit = static_cast<double>(unit.value)
                               / hit_points;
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
            if (wall_archery_penalty && creature != eCreatureArchMage)
                unit.ranged_modifier /= 2.0;
        }

        total_combat_value += unit.total_value;
        creatures.push_back(unit);
    }

    std::sort(creatures.begin(), creatures.end());
}

void type_AI_combat_data::check_wall_archery_penalty(const town* enemy_town)
{
    wall_archery_penalty = false;
    wall_speed_limit = 0;
    if (enemy_town == NULL)
        return;
    if (enemy_town->HasBuilding(CASTLE_FORT_ID, false)) {
        wall_archery_penalty = true;
        wall_speed_limit = 4;
    }
    if (enemy_town->HasBuilding(CASTLE_CITADEL_ID, false)) {
        wall_archery_penalty = true;
        wall_speed_limit = 5;
    }
    if (enemy_town->HasBuilding(CASTLE_CASTLE_ID, false)) {
        wall_archery_penalty = true;
        wall_speed_limit = 6;
    }
    if (current_hero) {
        if (current_hero->SpellIsAvailable(eSpellEarthquake)) {
            wall_archery_penalty = false;
            wall_speed_limit = 0;
        }
        if (wall_speed_limit > 0) {
            wall_speed_limit = static_cast<short>(
                wall_speed_limit
                - current_hero->get_secondary_skill(eSecSkillSiegeBallistics));
            if (wall_speed_limit < 2)
                wall_speed_limit = 2;
        }
    }
    if (wall_speed_limit > 4)
        wall_speed_limit = 4;
}

type_speed_catagory type_AI_combat_data::get_catagory(
    TCreatureType creature,
    long speed) const
{
    unsigned int attributes = akCreatureTypeTraits[creature].attributes;
    if (attributes & creatureShootingArmy)
        return const_ranged;

    long catagory = (speed + 2 * (7 - tactics_advantage)) / speed;
    if (catagory > const_slow)
        catagory = const_slow;
    if (wall_speed_limit > catagory && !(attributes & creatureFlyingArmy))
        catagory = wall_speed_limit;
    return (type_speed_catagory)catagory;
}

void type_AI_combat_data::adjust_army(bool dismiss_hero)
{
    if (total_combat_value == 0) {
        for (short i = 0; i != armyGroup::ARMY_GROUP_SLOT_COUNT; i++)
            current_army->Dismiss(i);
        if (current_hero && dismiss_hero)
            gpAdvManager->HeroLoses(current_hero, 0);
        return;
    }
    for (short i = static_cast<short>(creatures.size()); i-- > 0; ) {
        type_monster_data unit = creatures[i];
        if (unit.index < 0)
            continue;
        if (unit.number == 0)
            current_army->Dismiss(unit.index);
        else
            current_army->numTroops[unit.index] = unit.number;
    }
}

long type_AI_combat_data::get_fastest_speed() const
{
    long fastest = 0;
    for (long i = creatures.size(); i-- > 0; )
        if (creatures[i].number > 0)
            fastest = max(fastest, creatures[i].speed);
    return fastest;
}

long type_AI_combat_data::get_next_chain_lightning_target(long excluded, const type_AI_combat_data& defender, long start, long damage) const
{
    if (damage == 0)
        return -1;
    long i;
    for (i = start; i-- > 0; ) {
        if (excluded & (1 << i))
            continue;
        if (defender.creatures[i].get_spell_damage(eSpellChainLightning, current_hero,
                                                  defender.current_hero, damage) > 0)
            break;
    }
    if (i >= 0)
        return i;
    for (i = start; (unsigned)++i < defender.creatures.size(); ) {
        if (excluded & (1 << i))
            continue;
        if (defender.creatures[i].get_spell_damage(eSpellChainLightning, current_hero,
                                                  defender.current_hero, damage) > 0)
            break;
    }
    if ((unsigned)i < defender.creatures.size())
        return i;
    return -1;
}

void type_AI_combat_data::get_chain_lightning_value(type_spell_choice& choice, const type_AI_combat_data& defender, long damage) const
{
    long excluded = 1 << choice.target_hex;
    long target = choice.target_hex;
    for (long i = 0; i < 3; i++) {
        damage /= 2;
        target = get_next_chain_lightning_target(excluded, defender, target, damage);
        if (target < 0)
            break;
        choice.value += defender.creatures[target].get_spell_damage(
            choice.spell, current_hero, defender.current_hero, damage);
        excluded |= 1 << target;
    }
}

void type_AI_combat_data::get_area_value(type_spell_choice& choice, const type_AI_combat_data& defender, long damage, long extra_targets) const
{
    long target_index = defender.creatures[choice.target_hex].index;
    for (unsigned i = 0; i < defender.creatures.size(); i++) {
        if (abs(target_index - defender.creatures[i].index) != 1)
            continue;
        long value = defender.creatures[i].get_spell_damage(choice.spell, current_hero,
                                                           defender.current_hero, damage);
        if (value <= 0)
            continue;
        choice.value += value;
        if (--extra_targets == 0)
            break;
    }
}

// Target is stored before value, with the reverse postdecrement
// traversal.
void type_AI_combat_data::get_damage_spell_value(type_spell_choice& choice, const type_AI_combat_data& defender) const
{
    long damage = choice.get_mastery_value()
                  + akSpellTraits[choice.spell].m_power_factor * choice.power;
    for (long i = defender.creatures.size(); i-- > 0; ) {
        long value = defender.creatures[i].get_spell_damage(choice.spell, current_hero,
                                                           defender.current_hero, damage);
        if (value > choice.value) {
            choice.target_hex = i;
            choice.value = value;
        }
    }
    if (choice.value <= 0)
        return;
    switch (choice.spell) {
    case eSpellChainLightning:
        get_chain_lightning_value(choice, defender, damage);
        break;
    case eSpellFrostRing:
    case eSpellFireball:
    case eSpellMeteorShower:
        get_area_value(choice, defender, damage, 1);
        break;
    case eSpellInferno:
        get_area_value(choice, defender, damage, 2);
        break;
    }
}

void type_AI_combat_data::cast_chain_lightning(type_spell_choice& choice, type_AI_combat_data& defender, long damage) const
{
    type_AI_combat_data& targetData = defender;
    long excluded = 1 << choice.target_hex;
    long target = choice.target_hex;
    for (long i = 0; i < 3; i++) {
        damage /= 2;
        target = get_next_chain_lightning_target(
            excluded, targetData, target, damage);
        if (target < 0)
            break;
        long value = targetData.creatures[target].get_spell_damage(
            choice.spell, current_hero, targetData.current_hero, damage);
        value = targetData.creatures[target].take_damage(value);
        targetData.total_combat_value -= value;
        excluded |= 1 << target;
    }
}

void type_AI_combat_data::cast_area_effect(type_spell_choice& choice, type_AI_combat_data& defender, long damage, long extra_targets) const
{
    long target_index = defender.creatures[choice.target_hex].index;
    for (unsigned i = 0; i < defender.creatures.size(); i++) {
        if (abs(target_index - defender.creatures[i].index) != 1)
            continue;
        long value = defender.creatures[i].get_spell_damage(
            choice.spell, current_hero, defender.current_hero, damage);
        if (value <= 0)
            continue;
        defender.total_combat_value -= defender.creatures[i].take_damage(value);
        if (--extra_targets == 0)
            break;
    }
}

void type_AI_combat_data::cast_damage_spell(type_spell_choice& choice, type_AI_combat_data& defender) const
{
    long damage = choice.get_mastery_value()
                  + akSpellTraits[choice.spell].m_power_factor * choice.power;
    long value = defender.creatures[choice.target_hex].get_spell_damage(
        choice.spell, current_hero, defender.current_hero, damage);
    defender.total_combat_value -= defender.creatures[choice.target_hex].take_damage(value);
    switch (choice.spell) {
    case eSpellChainLightning:
        cast_chain_lightning(choice, defender, damage);
        break;
    case eSpellFrostRing:
    case eSpellFireball:
    case eSpellMeteorShower:
        cast_area_effect(choice, defender, damage, 1);
        break;
    case eSpellInferno:
        cast_area_effect(choice, defender, damage, 2);
        break;
    }
}

bool type_AI_combat_data::has_creature(TCreatureType creature) const
{
    for (long i = creatures.size(); i-- > 0; ) {
        if (creatures[i].type == creature && creatures[i].number > 0)
            return true;
    }
    return false;
}

long type_AI_combat_data::get_mass_damage_value(type_spell_choice& choice, const hero* casting_hero) const
{
    long value = 0;
    long damage = choice.get_mastery_value()
                  + akSpellTraits[choice.spell].m_power_factor * choice.power;
    for (long i = creatures.size(); i-- > 0; )
        value += creatures[i].get_spell_damage(choice.spell, casting_hero, current_hero, damage);
    return value;
}

void type_AI_combat_data::get_mass_damage_value(
    type_spell_choice& choice,
    type_AI_combat_data& defender) const
{
    long ownDamage = get_mass_damage_value(choice, current_hero);
    long defenderDamage = defender.get_mass_damage_value(choice, current_hero);
    if (ownDamage < total_combat_value && ownDamage < defenderDamage)
        choice.value = defenderDamage - ownDamage;
}

// One ordinary helper, two cast_spell calls.
// Line 758 assigns take_damage's return to the running value, which then
// subtracts that capped value. Separate subscripts across get_spell_damage.
// Retail bug: `value` is never reset per creature, so each stack takes
// its own damage plus what the previous stack took.
void type_AI_combat_data::cast_mass_damage_spell(
    type_spell_choice& choice,
    const hero* casting_hero)
{
    long value = 0;
    long damage = choice.get_mastery_value()
                  + akSpellTraits[choice.spell].m_power_factor * choice.power;
    for (long i = creatures.size(); i-- > 0; ) {
        value += creatures[i].get_spell_damage(
            choice.spell, casting_hero, current_hero, damage);
        value = creatures[i].take_damage(value);
        total_combat_value -= value;
    }
}

void type_AI_combat_data::get_enchantment_value(type_spell_choice& choice, const hero* casting_hero) const
{
    bool mass = !SpellTargetsASingleArmy(choice.spell, choice.mastery);
    for (long i = creatures.size(); i-- > 0; ) {
        const type_monster_data& monster = creatures[i];
        long value = monster.get_enchantment_value(choice, casting_hero, current_hero);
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
            || choice.spell == eSpellMagicMirror
            || choice.spell == eSpellCure)
            return;
    }
    if (choice.spell == eSpellDispel) {
        get_enchantment_value(choice, current_hero);
        if (choice.mastery < eMasteryAdvanced)
            return;
        // The whole 0x24-byte record is copied, and the ourChoice value is
        // compared after the second pass.
        type_spell_choice our_choice = choice;
        defender.get_enchantment_value(choice, current_hero);
        if (choice.mastery != eMasteryAdvanced)
            return;
        if (our_choice.value >= choice.value)
            return;
        choice.second_target_hex = choice.target_hex;
        choice.target_hex = -1;
        return;
    }
    if (akSpellTraits[choice.spell].m_karma > 0)
        get_enchantment_value(choice, current_hero);
    else
        defender.get_enchantment_value(choice, current_hero);
}

void type_AI_combat_data::cast_enchantment(type_spell_choice& choice, const hero* casting_hero, bool increase)
{
    long value;
    if (SpellTargetsASingleArmy(choice.spell, choice.mastery)) {
        value = creatures[choice.target_hex].get_enchantment_value(choice, casting_hero, current_hero);
        creatures[choice.target_hex].cast_enchantment(value, increase);
        return;
    }
    for (long i = creatures.size(); i-- > 0; ) {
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
                if (choice.second_target_hex >= 0) {
                    choice.target_hex = choice.second_target_hex;
                    defender.cast_enchantment(choice, current_hero, false);
                }
            } else {
                cast_enchantment(choice, current_hero, true);
            }
        } else {
            cast_enchantment(choice, current_hero, true);
            defender.cast_enchantment(choice, current_hero, false);
        }
    } else if (akSpellTraits[choice.spell].m_karma > 0) {
        cast_enchantment(choice, current_hero, true);
    } else {
        defender.cast_enchantment(choice, current_hero, false);
    }
}

void type_AI_combat_data::get_summoning_value(type_spell_choice& choice) const
{
    switch (choice.spell) {
    case eSpellHypnotize:
    case eSpellSummonFireElemental:
    case eSpellSummonEarthElemental:
    case eSpellSummonWaterElemental:
    case eSpellSummonAirElemental:
        break;
    case eSpellResurrection:
    case eSpellAnimateDead:
        for (long i = creatures.size(); i-- > 0; ) {
            const type_monster_data& monster = creatures[i];
            long value = monster.get_resurrection_value(choice, current_hero);
            if (value > choice.value) {
                choice.value = value;
                choice.target_hex = i;
            }
        }
        break;
    }
}

void type_AI_combat_data::cast_summoning(type_spell_choice& choice)
{
    switch (choice.spell) {
    case eSpellHypnotize:
    case eSpellSummonFireElemental:
    case eSpellSummonEarthElemental:
    case eSpellSummonWaterElemental:
    case eSpellSummonAirElemental:
        break;
    case eSpellResurrection:
    case eSpellAnimateDead:
        creatures[choice.target_hex].cast_resurrection(choice, current_hero);
        break;
    }
}

// The defender's current_army and current_hero fields are read directly (not
// through getArmy/getHero).
void type_AI_combat_data::cast_spell(
    type_AI_combat_data& defender,
    type_speed_catagory round)
{
    if (total_combat_value == 0 || mana == 0 || !can_cast_spells)
        return;

    type_spell_choice best_choice;
    bool recantersCloak = false;
    if (current_hero->IsWieldingArtifact(eArtifactRecantersCloak))
        recantersCloak = true;
    if (enemy_hero
        && enemy_hero->IsWieldingArtifact(eArtifactRecantersCloak))
        recantersCloak = true;

    register long spell_power = current_hero->GetPrimarySkill(ePriSkillPower);
    long spell_duration = spell_power + current_hero->GetSpellDurationBonus();
    long bestManaCost;
    TSkillMastery mastery;

    for (SpellID spell = eSpellFirstCombatSpell; spell < kNumSpells;
         spell = SpellID(spell + 1)) {
        if (!current_hero->SpellIsAvailable(spell))
            continue;

        if (akSpellTraits[spell].m_level > 1
            && m_magicTerrain == MAGIC_TERRAIN_CURSED_GROUND)
            continue;
        if (akSpellTraits[spell].m_level > 2 && recantersCloak)
            continue;

        mastery = current_hero->get_spell_level(spell, m_magicTerrain);
        long manaCost = current_hero->GetManaCost(spell, defender.current_army, m_magicTerrain);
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
        defender.mana += bestManaCost / 5;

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

// The single-category operation is distinct from inflict_melee_damage's
// proportional distribution over a range.
long type_AI_combat_data::inflict_catagory_damage(long damage,
                                               type_speed_catagory catagory)
{
    for (unsigned i = 0; i < creatures.size(); i++) {
        if (creatures[i].catagory != catagory)
            continue;
        damage -= creatures[i].take_damage(damage);
        if (damage == 0)
            return 0;
    }
    return damage;
}

long type_AI_combat_data::inflict_melee_damage(long damage, long start, long speed_limit)
{
    long sum = 0;
    unsigned i;
    for (i = 0; i < creatures.size(); i++)
        if (creatures[i].catagory >= start && creatures[i].catagory <= speed_limit)
            sum += creatures[i].total_value;
    for (i = 0; i < creatures.size(); i++) {
        if (creatures[i].catagory < start)
            continue;
        if (creatures[i].catagory > speed_limit)
            continue;
        long hits = creatures[i].total_value;
        if (hits <= 0)
            continue;
        long share = static_cast<long>(static_cast<double>(hits) * damage / sum);
        sum -= hits;
        damage -= creatures[i].take_damage(share);
        if (damage <= 0)
            break;
        if (sum <= 0)
            break;
    }
    return damage;
}

void type_AI_combat_data::kill()
{
    total_combat_value = 0;
    for (long i = creatures.size(); i-- > 0; ) {
        creatures[i].number = 0;
        creatures[i].total_value = 0;
    }
}

void type_AI_combat_data::inflict_damage(long damage, long blocker_speed)
{
    total_combat_value -= damage;
    if (total_combat_value <= 0) {
        kill();
        return;
    }
    damage = inflict_melee_damage(damage, 1, blocker_speed);
    if (damage != 0)
        inflict_melee_damage(damage, 0, 4);
}

long type_AI_combat_data::get_attack(type_speed_catagory speed_limit, bool shooters_blocked) const
{
    long value = 0;
    for (long i = creatures.size(); i-- > 0; ) {
        if (creatures[i].catagory > speed_limit)
            continue;
        if (!shooters_blocked && creatures[i].catagory == const_ranged)
            value = static_cast<long>(creatures[i].number * creatures[i].value
                                      * creatures[i].ranged_modifier + value);
        else
            value = static_cast<long>(creatures[i].number * creatures[i].value
                                      * creatures[i].melee_modifier + value);
    }
    return value;
}

long type_AI_combat_data::get_final_melee_value() const
{
    long value = 0;
    for (long i = creatures.size(); i-- > 0; )
        value = static_cast<long>(creatures[i].total_value * creatures[i].final_melee_modifier + value);
    return value;
}

void type_AI_combat_data::do_ranged_combat(
    type_AI_combat_data& defender)
{
    long ourAttack = get_attack(const_ranged, false);
    long theirAttack = defender.get_attack(const_ranged, false);
    inflict_damage(theirAttack, 0);
    defender.inflict_damage(ourAttack, 0);
}

void type_AI_combat_data::do_melee_combat(
    type_speed_catagory attacker_speed,
    type_AI_combat_data& defender)
{
    long ourAttack = get_attack(attacker_speed, false);
    long theirAttack = defender.get_attack(const_slow, true);
    inflict_damage(theirAttack, attacker_speed);
    defender.inflict_damage(ourAttack, 0);
}

void type_AI_combat_data::do_melee_combat(
    type_AI_combat_data& defender)
{
    long ourAttack = get_attack(const_slow, true);
    long theirAttack = defender.get_attack(const_slow, true);
    inflict_damage(theirAttack, 0);
    defender.inflict_damage(ourAttack, 0);
}

// The vector member keeps its own copy constructor.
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
    if (attacker == 0.0)
        return;
    if (target == 0.0)
        return;
    float ratio;
    if (attacker > target) {
        defender.kill();
        ratio = target / attacker + 0.05;
        inflict_damage(static_cast<long>(ratio * target), 0);
    } else {
        kill();
        ratio = attacker / target + 0.05;
        defender.inflict_damage(static_cast<long>(ratio * attacker), 0);
    }
}

bool type_AI_combat_data::choose_melee(
    const type_AI_combat_data& enemy,
    type_speed_catagory current_round) const
{
    long index;
    for (index = creatures.size(); index-- > 0; ) {
        if (creatures[index].catagory > current_round)
            continue;
        if (creatures[index].catagory == const_ranged)
            continue;
        if (creatures[index].number > 0)
            break;
    }
    if (index < 0)
        return false;

    long best_value;
    long bestIndex;
    long meleeRound;
    for (meleeRound = const_slow;
         meleeRound >= current_round;
         meleeRound--) {
        type_AI_combat_data local_data(*this);
        type_AI_combat_data local_enemy(enemy);

        long round;
        for (round = current_round; round < meleeRound; round++) {
            if (local_data.get_total() <= 0)
                break;
            if (local_enemy.get_total() <= 0)
                break;
            local_data.cast_spells(
                local_enemy, (type_speed_catagory)round);
            local_data.do_ranged_combat(local_enemy);
        }

        for (round = meleeRound; round < const_slow; round++) {
            if (local_data.get_total() <= 0)
                break;
            if (local_enemy.get_total() <= 0)
                break;
            local_data.cast_spells(
                local_enemy, (type_speed_catagory)round);
            local_data.do_melee_combat(
                (type_speed_catagory)round, local_enemy);
        }

        local_data.do_general_melee(local_enemy);
        long value = local_data.get_total();
        if (value == 0)
            value = -local_enemy.get_total();
        if (meleeRound == const_slow || best_value < value) {
            best_value = value;
            bestIndex = meleeRound;
        }
    }
    return static_cast<short>(bestIndex) == current_round;
}

void type_AI_combat_data::simulate_combat(type_AI_combat_data& defender)
{
    for (long round = 1; round < 4; round++) {
        if (get_total() <= 0)
            break;
        if (defender.get_total() <= 0)
            break;
        bool weMelee = choose_melee(
            defender, (type_speed_catagory)round);
        bool theyMelee = defender.choose_melee(
            *this, (type_speed_catagory)round);
        cast_spells(defender, (type_speed_catagory)round);
        if (weMelee) {
            if (theyMelee)
                do_melee_combat(defender);
            else
                do_melee_combat(
                    (type_speed_catagory)round, defender);
        } else if (theyMelee) {
            defender.do_melee_combat(*this);
        } else {
            do_ranged_combat(defender);
        }
    }
    do_general_melee(defender);
}

static void do_eagle_eye(hero* winner, hero* loser)
{
    if (winner->get_secondary_skill(eSecSkillEagleEye) > 0
        && winner->IsWieldingArtifact(eArtifactSpellbook)) {
        for (short spell = 0; spell < kNumSpells; ++spell) {
            if (!loser->SpellIsAvailable(spell)
                || winner->SpellIsAvailable(spell))
                continue;
            const TSpellTraits& traits = akSpellTraits[spell];
            if (winner->get_secondary_skill(eSecSkillEagleEye) + 1
                < traits.m_level)
                continue;
            if (!(traits.m_flags & 1))
                continue;
            if (traits.m_level
                <= winner->get_secondary_skill(eSecSkillWisdom) + 2) {
                winner->AddSpell(spell);
                return;
            }
        }
    }
}

void create_skeletons(const hero* current_hero, const armyGroup* deadArmy, armyGroup& destination)
{
    float factor = current_hero->GetNecromancyFactor(true);
    if (factor <= 0.0f)
        return;
    factor += 0.02f;
    TCreatureType skeleton = const_cast<hero*>(current_hero)->getNecromancyCreature();
    long total = 0;
    long skeletonHitPoints = akCreatureTypeTraits[skeleton].hitPoints;
    float skeletonHitPointsF = static_cast<float>(skeletonHitPoints);
    for (long i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; i++) {
        TCreatureType creature = deadArmy->armies[i];
        long count = deadArmy->numTroops[i];
        long hitPoints = akCreatureTypeTraits[creature].hitPoints;
        if (hitPoints > skeletonHitPoints)
            hitPoints = skeletonHitPoints;
        long raised = static_cast<long>(static_cast<float>(hitPoints * count)
                                        * factor / skeletonHitPointsF);
        if (raised > count)
            raised = count;
        total += raised;
    }
    if (total < 1)
        total = 1;
    destination.Add(skeleton, total, -1);
}

void type_AI_combat_data::do_aftermath(type_AI_combat_data& defender, town* enemy_town)
{
    bool retreated = false;
    armyGroup* defeatedArmy = defender.get_army();
    hero* defeatedHero = defender.get_hero();

    if (current_hero)
        current_hero->mana = static_cast<short>(mana);
    if (defeatedHero)
        // The mana's low word is read directly here.
        defeatedHero->mana = static_cast<short>(defender.mana);

    if (total_combat_value > 0) {
        if (current_hero) {
            int experience;
            if (defeatedHero && Random(0, 100) < 60) {
                retreated = true;
                experience = gpGame->ExperienceValueOfStack(
                    defeatedArmy, NULL);
            } else {
                experience = gpGame->ExperienceValueOfStack(
                    defeatedArmy, defeatedHero);
            }
            experience = static_cast<int>(
                current_hero->GetExperienceBonusFactor() * experience);
            current_hero->GiveExperience(experience, 1, true);

            if (defeatedHero)
                defeatedHero->remove_artifact(eArtifactHolyGrail);
            if (!retreated && defeatedHero)
                defeatedHero->TransferArtifacts(current_hero);

            if (enemy_town)
                gpGame->ClaimTown(enemy_town->id, current_hero->playerOwner, false, true);
        }
    } else if (current_hero) {
        current_hero->remove_artifact(eArtifactHolyGrail);
    }

    adjust_army(true);
    defender.adjust_army(true);

    if (total_combat_value > 0 && current_hero) {
        create_skeletons(current_hero, defeatedArmy, *current_army);

        if (defeatedHero)
            do_eagle_eye(current_hero, defeatedHero);
    }

    if (current_hero)
        current_hero->ApplyBattleWinTemps();
    if (defeatedHero)
        defeatedHero->ApplyBattleLossTemps();
}

// The two stack-local type_AI_combat_data objects give the function its EH
// frame.
// DoCombat consumes the result as a win/loss predicate.
bool AI_quick_combat(hero* attacking_hero, hero* defending_hero, armyGroup& defending_army, town* defending_town, NewmapCell* cell)
{
    float attackerModifier = Random(75, 125) / 100.0f;
    float defenderModifier = Random(75, 125) / 100.0f;
    type_AI_combat_data attacker(attacking_hero, &attacking_hero->heroArmy,
                                 attackerModifier, defending_hero,
                                 defending_town, cell);
    type_AI_combat_data defender(defending_hero, &defending_army,
                                 defenderModifier, attacking_hero, NULL, cell);
    attacker.simulate_combat(defender);
    if (attacker.get_total() > 0) {
        attacker.do_aftermath(defender, defending_town);
        return true;
    }
    defender.do_aftermath(attacker, NULL);
    return false;
}

// Same EH shape as AI_quick_combat.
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
    attacking_hero->mana = static_cast<short>(attacker.get_mana());
    if (defending_hero)
        defending_hero->mana = static_cast<short>(defender.get_mana());
}

long AI_value_of_combat(const hero* attacking_hero, const hero* defending_hero,
                        const armyGroup& defending_army,
                        const town* defending_town, NewmapCell* cell)
{
    // Five doubles selected by the game's signed difficulty byte.
    // AI_value_of_combat uses the row when either combat side belongs to
    // a human.
    static double defense_estimates[5] = {
        0.5, 0.5, 1.0, 1.25, 1.25
    };
    armyGroup local_army = attacking_hero->heroArmy;
    double aggression = attacking_hero->get_aggression();
    armyGroup local_defender = defending_army;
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
    if ((defending_town && defending_town->playerOwner >= 0
         && gpGame->IsHuman(defending_town->playerOwner))
        || humanCombat)
        defender_luck = defense_estimates[gpGame->sSetup.difficulty];

    type_AI_combat_data attacker(attacking_hero, &local_army, aggression,
                                 defending_hero, defending_town, cell);
    type_AI_combat_data defender(defending_hero, &local_defender,
                                 defender_luck, attacking_hero, NULL, cell);
    attacker.simulate_combat(defender);
    if (attacker.get_total() == 0)
        return -1000000000;

    attacker.adjust_army(true);
    long experience = gpGame->ExperienceValueOfStack(&defending_army, NULL);
    float experienceValue = static_cast<float>(experience);
    experience = static_cast<long>(
        experienceValue
        * const_cast<hero*>(attacking_hero)->GetExperienceBonusFactor());
    long value = static_cast<long>(
        value_of_experience(attacking_hero, local_army)
        * experience);

    create_skeletons(attacking_hero, &defending_army, local_army);
    long originalValue = attacking_hero->heroArmy.get_AI_value();
    long armyLoss = originalValue - local_army.get_AI_value();
    value -= armyLoss;
    if (value < 0 && armyLoss * 4 < originalValue)
        value = 0;

    if (defending_hero || defending_town) {
        short defenderPlayer = -1;
        if (defending_hero)
            defenderPlayer = defending_hero->playerOwner;
        if (defending_town)
            defenderPlayer = defending_town->playerOwner;
        value = static_cast<long>(
            static_cast<float>(defending_army.get_AI_value())
            * type_AI_player::get_attack_bonus(defenderPlayer)
            + static_cast<float>(value));

        if (defending_hero) {
            if (gpGame->sMapHeader.m_victoryCondition.Type
                    == eVCDefeatHero
                && gpGame->sMapHeader.m_victoryCondition.HeroID == defending_hero->id
                && static_cast<unsigned char>(gpGame->sMapHeader.m_victoryCondition
                    .applies_to_player(giCurPlayer)))
                value += 5000000;
            if (gpGame->sMapHeader.m_lossCondition.Type == eLCLoseHero
                && gpGame->sMapHeader.m_lossCondition.HeroID == defending_hero->id)
                value += 5000000;
        }
    }
    return value;
}

// Complete's evaluator has the same five-argument interface.
long AI_value_of_combat(const hero* attacking_hero, TCreatureType type, long size,
                     NewmapCell* cell)
{
    armyGroup monsters(type, size);
    return AI_value_of_combat(attacking_hero, NULL, monsters, NULL, cell);
}

long AI_approximate_strength(const hero* current_hero)
{
    return AI_approximate_strength(current_hero, current_hero->heroArmy);
}

long AI_approximate_strength(const hero* current_hero, const armyGroup& current_army)
{
    long value = current_army.get_AI_value();
    if (current_hero == NULL)
        return value;
    return static_cast<long>(current_hero->get_combat_value_modifier() * value);
}
