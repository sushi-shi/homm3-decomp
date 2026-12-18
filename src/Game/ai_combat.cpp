#include "va.h"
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

// Retail uniquely proves artifact 0x53 (eArtifactRecantersCloak)
// suppresses level-3+ magic on either side. Familiar's 0x2b identity is
// shared through TCreatureType: CastSpell and this AI projection
// independently prove it.

float value_of_experience(const hero* current_hero, const armyGroup& current_army);

VA(0x00423c80, 0x79)
DC_ADDRESS(0x029978, 0xb8)
MAC_ADDRESS(0x025ea0, 0xcc)
OD_ADDRESS(0x451620, 0x9a)
DC_LOC(36, 14)
long type_monster_data::get_enchantment_value(type_spell_choice& choice, const hero* casting_hero, const hero* target_hero) const
{
    if (total_value == 0)
        return 0;
    long turns = choice.duration;
    if (turns > 5)
        turns = 5;
    long spellValue = akSpellTraits[choice.spell].m_AI_value[choice.mastery];
    float chance = get_spell_work_chance(choice.spell, type, casting_hero, target_hero);
    return static_cast<long>(total_value * spellValue * turns * chance / 500.0);
}

// Reconstructed from its two inlined copies inside cast_enchantment: the
// pre-image old_hits is taken BEFORE the update, the per-creature delta
// is a 64-bit division, and combat_value_per_hit is rewritten as the new
// total over that pre-image.
// Retail bug: old_hits (the Dreamcast name) should be the stack's hit
// points, total_value / combat_value_per_hit, which would rescale the
// per-hit value in proportion. Dreamcast and retail both multiply, so
// after an enchantment combat_value_per_hit becomes roughly
// hit_points / value, the inverse of what initialize_creatures stores,
// and later spell-damage and resurrection estimates use it.
DC_ADDRESS(0x029a30, 0x162)
MAC_ADDRESS(0x025f6c, 0x10c)
DC_LOC(56, 22)
void type_monster_data::cast_enchantment(long spell_value, bool increase)
{
    // 64-bit local, not a long: retail spills the __alldiv result's
    // HIGH dword to a slot nothing ever reads (0x4258fa / 0x425a2c)
    // while consuming the low half straight out of eax.
    __int64 perCreature;
    double old_hits = total_value * combat_value_per_hit;
    perCreature = spell_value;
    perCreature *= value;
    perCreature /= total_value;
    if (increase) {
        total_value += spell_value;
        value += static_cast<long>(perCreature);
    } else {
        total_value -= spell_value;
        value -= static_cast<long>(perCreature);
    }
    combat_value_per_hit = total_value / old_hits;
}

VA(0x00423d00, 0xDA)
DC_ADDRESS(0x029b94, 0x116)
MAC_ADDRESS(0x026078, 0x15c)
OD_ADDRESS(0x4517e0, 0xfe)
DC_LOC(84, 19)
long type_monster_data::get_resurrection_value(type_spell_choice& choice, const hero* casting_hero) const
{
    if (original_number <= number)
        return 0;
    if (get_spell_work_chance(choice.spell, type, casting_hero, casting_hero) == 0.0)
        return 0;
    long hitPoints = akSpellTraits[choice.spell].m_power_factor * choice.power
                     + choice.get_mastery_value();
    long hits;
    long resurrected;
    if (casting_hero)
        hitPoints += const_cast<hero*>(casting_hero)->GetHeroSpellBonus(
            choice.spell, akCreatureTypeTraits[type].level, hitPoints);
    hits = static_cast<long>(hitPoints * combat_value_per_hit);
    resurrected = hits / value;
    resurrected = min(resurrected, original_number - number);
    return resurrected * value;
}

// Inlined at cast_spell's selected target; the Dreamcast supplies the
// helper boundary/name.
DC_ADDRESS(0x029cac, 0x32)
MAC_ADDRESS(0x0261d4, 0x54)
DC_LOC(110, 6)
void type_monster_data::cast_resurrection(
    type_spell_choice& choice,
    const hero* casting_hero)
{
    long resurrected = get_resurrection_value(choice, casting_hero)
                       / value;
    number += resurrected;
    total_value += resurrected * value;
}

VA(0x00423de0, 0xB1)
DC_ADDRESS(0x029ce0, 0x10a)
MAC_ADDRESS(0x026228, 0x140)
OD_ADDRESS(0x451990, 0xc2)
DC_LOC(123, 15)
long type_monster_data::get_spell_damage(SpellID spell, const hero* casting_hero, const hero* target_hero, long damage) const
{
    if (total_value == 0)
        return 0;
    damage = static_cast<long>(damage * get_spell_work_chance(spell, type, casting_hero, target_hero));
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

VA(0x00423ea0, 0x36)
DC_ADDRESS(0x029dec, 0x40)
MAC_ADDRESS(0x026368, 0x48)
OD_ADDRESS(0x451a90, 0x6e)
DC_LOC(148, 13)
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

// Dead in retail (never read; SoD 3.1 /Od 0x451b20, unconfirmed in Complete):
// the special terrain's zero before the map cell is asked.
VA(0x00423ee0, 0x233)
DC_ADDRESS(0x029e2c, 0x12c)
MAC_ADDRESS(0x0263b0, 0x218)
OD_ADDRESS(0x451b20, 0x2d2)
DC_LOC(172, 43)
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

    TAdventureObjectType specialTerrain = NOTHING;
    m_magicTerrain = MAGIC_TERRAIN_INVALID;
    if (map_cell != NULL) {
        specialTerrain = map_cell->get_special_terrain();
        switch (specialTerrain) {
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
            // older versions forbid spells on cursed ground
            if (gpGame->iGameType < 2)
                can_cast_spells = false;
            break;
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

// DC places these named locals in the outer scope; the /Od SoD 3.1 frame
// gives their declaration order. Line 222 copies base_modifier before
// the tactics stores. The sort takes the vector's begin/end.
// Evidence: the tactics levels are read from SSLevel directly; neither the
// /Od body, Dreamcast nor Mac keeps a get_secondary_skill call here.
VA(0x00424120, 0x66E)
DC_ADDRESS(0x029f58, 0x518)
MAC_ADDRESS(0x02662c, 0x48c)  // dc-callgraph unique
OD_ADDRESS(0x451eb0, 0x380)
DC_LOC(221, 106)
void type_AI_combat_data::initialize_creatures(double base_modifier, const hero* enemy_hero)
{
    double force_modifier = base_modifier;
    long attack;
    long defense;
    double archery_modifier;
    long speed_bonus;
    type_monster_data unit;
    double hit_points;
    long speed;
    long i;
    TCreatureType creature;
    const TCreatureTypeTraits* traits;
    unsigned int attributes;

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
        archery_modifier = current_hero->GetArcheryFactor() / 5.0;
    else
        archery_modifier = 0.2;

    speed_bonus = 0;
    if (current_hero)
        speed_bonus = current_hero->get_combat_speed_bonus();

    // DC263's nullary hit-point bonus precedes DC264's speed bonus; Complete
    // calls GetCombatSpeedBonus before this loop and the newer
    // GetHitPointBonus(int) per creature.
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
            unit.value = static_cast<long>(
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
                if (wall_archery_penalty && creature != eCreatureArchMage)
                    unit.ranged_modifier /= 2.0;
            }

            total_combat_value += unit.total_value;
            creatures.push_back(unit);
        }
    }

    std::sort(creatures.begin(), creatures.end());
}

// Evidence: the skill levels are read from SSLevel directly; neither the
// SoD 3.1 /Od body, Dreamcast nor Mac keeps a get_secondary_skill call here.
VA(0x00424790, 0xE5)
DC_ADDRESS(0x02a470, 0xba)
MAC_ADDRESS(0x026ab8, 0x138)
OD_ADDRESS(0x452390, 0x121)
DC_LOC(332, 41)
void type_AI_combat_data::check_wall_archery_penalty(const town* enemy_town)
{
    wall_archery_penalty = false;
    wall_speed_limit = 0;
    if (enemy_town != NULL) {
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
                wall_speed_limit -= current_hero->SSLevel[eSecSkillSiegeBallistics];
                if (wall_speed_limit < 2)
                    wall_speed_limit = 2;
            }
        }
        if (wall_speed_limit > 4)
            wall_speed_limit = 4;
    }
}

// DC proves the const receiver and this source position; inlined in
// initialize_creatures.
DC_ADDRESS(0x02a52c, 0x5c)
MAC_ADDRESS(0x026bf0, 0x64)
DC_LOC(381, 17)
type_speed_catagory type_AI_combat_data::get_catagory(
    TCreatureType creature,
    long speed) const
{
    const TCreatureTypeTraits* traits = &akCreatureTypeTraits[creature];
    if (traits->attributes & creatureShootingArmy)
        return const_ranged;

    long tacticsDelay = 14 - 2 * tactics_advantage;
    speed = (tacticsDelay + speed) / speed;
    if (speed > const_slow)
        speed = const_slow;
    if (wall_speed_limit > speed && !(traits->attributes & creatureFlyingArmy))
        speed = wall_speed_limit;
    return H3_ENUM_DECODE(type_speed_catagory, speed);
}

VA(0x00424880, 0xDB)
DC_ADDRESS(0x02a588, 0xba)
MAC_ADDRESS(0x026c54, 0x130)
OD_ADDRESS(0x4525b0, 0xe5)
DC_LOC(404, 26)
void type_AI_combat_data::adjust_army(bool dismiss_hero)
{
    short i;
    if (total_combat_value == 0) {
        for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; i++)
            current_army->Dismiss(i);
        if (current_hero && dismiss_hero)
            gpAdvManager->HeroLoses(current_hero, 0);
        return;
    }
    for (i = static_cast<short>(creatures.size()); i-- > 0; ) {
        type_monster_data unit = creatures[i];
        if (unit.index < 0)
            continue;
        if (unit.number == 0)
            current_army->Dismiss(unit.index);
        else
            current_army->numTroops[unit.index] = unit.number;
    }
}

VA(0x00424960, 0x65)
DC_ADDRESS(0x02a644, 0x4e)
MAC_ADDRESS(0x026d84, 0x64)
OD_ADDRESS(0x4526d0, 0x6b)
DC_LOC(437, 10)
long type_AI_combat_data::get_fastest_speed() const
{
    long i;
    long fastest = 0;
    for (i = creatures.size(); i-- > 0; )
        if (creatures[i].number > 0)
            fastest = max(fastest, creatures[i].speed);
    return fastest;
}

VA(0x004249d0, 0x218)
DC_ADDRESS(0x02a694, 0xce)
MAC_ADDRESS(0x026de8, 0x110)
OD_ADDRESS(0x452760, 0xfd)
DC_LOC(456, 34)
long type_AI_combat_data::get_next_chain_lightning_target(long excluded, const type_AI_combat_data& defender, long start, long damage) const
{
    long i = start;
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
    for (i = start; (unsigned)++i < defender.creatures.size(); ) {
        if (excluded & (1 << i))
            continue;
        if (defender.creatures[i].get_spell_damage(eSpellChainLightning, current_hero,
                                                  defender.current_hero, damage) > 0)
            break;
    }
    if ((unsigned)i >= defender.creatures.size())
        return -1;
    return i;
}

// Reconstructed from its one inlined copy in get_damage_spell_value; the
// value-side mirror of cast_chain_lightning.
DC_ADDRESS(0x02a764, 0x80)
MAC_ADDRESS(0x026ef8, 0xb4)
DC_LOC(498, 18)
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

VA(0x00424bf0, 0x123)
DC_ADDRESS(0x02a7e4, 0x82)
MAC_ADDRESS(0x026fac, 0xb8)  // MAC_ABSTRACTION_FROM(tokens1:71f41d05fd02,38.8298): DC 0x2a83c/0x2a83e reads both heroes directly; the getHero facade was inferred from an indistinguishable Mac load.
OD_ADDRESS(0x4529a0, 0xc0)
DC_LOC(525, 18)
void type_AI_combat_data::get_area_value(type_spell_choice& choice, const type_AI_combat_data& defender, long damage, long extra_targets) const
{
    unsigned i;
    long target_index = defender.creatures[choice.target_hex].index;
    for (i = 0; i < defender.creatures.size(); i++) {
        if (abs(target_index - defender.creatures[i].index) == 1) {
            long value = defender.creatures[i].get_spell_damage(choice.spell, current_hero,
                                                               defender.current_hero, damage);
            if (value > 0) {
                choice.value += value;
                if (--extra_targets == 0)
                    break;
            }
        }
    }
}

// DC reads both heroes at +32 directly, as do the chain, area and cast
// siblings below, while DoAftermath in the same module calls get_hero and
// get_army. Target is stored before value (DC 569/570), with the reverse
// postdecrement traversal.
VA(0x00424d20, 0x290)
DC_ADDRESS(0x02a868, 0xce)
MAC_ADDRESS(0x027064, 0x12c)
OD_ADDRESS(0x452a90, 0x128)
DC_LOC(553, 40)
void type_AI_combat_data::get_damage_spell_value(type_spell_choice& choice, const type_AI_combat_data& defender) const
{
    long damage = akSpellTraits[choice.spell].m_power_factor * choice.power
                  + choice.get_mastery_value();
    for (long i = defender.creatures.size(); i-- > 0; ) {
        long value = defender.creatures[i].get_spell_damage(choice.spell, current_hero,
                                                           defender.current_hero, damage);
        if (value > choice.value) {
            choice.target_hex = i;  // Target before value, as in DC 569/570.
            choice.value = value;
        }
    }
    if (choice.value > 0) {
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
}

VA(0x00424fb0, 0x145)
DC_ADDRESS(0x02a938, 0xb0)
MAC_ADDRESS(0x027190, 0xc4)
OD_ADDRESS(0x452c10, 0xe6)
DC_LOC(599, 21)
void type_AI_combat_data::cast_chain_lightning(type_spell_choice& choice, type_AI_combat_data& defender, long damage) const
{
    long excluded = 1 << choice.target_hex;
    long target = choice.target_hex;
    long value;
    for (long i = 0; i < 3; i++) {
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

VA(0x00425100, 0x15A)
DC_ADDRESS(0x02a9e8, 0x94)
MAC_ADDRESS(0x027254, 0xc8)
OD_ADDRESS(0x452d30, 0xde)
DC_LOC(629, 19)
void type_AI_combat_data::cast_area_effect(type_spell_choice& choice, type_AI_combat_data& defender, long damage, long extra_targets) const
{
    unsigned i;
    long target_index = defender.creatures[choice.target_hex].index;
    for (i = 0; i < defender.creatures.size(); i++) {
        if (abs(target_index - defender.creatures[i].index) == 1) {
            long value = defender.creatures[i].get_spell_damage(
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

VA(0x00425260, 0x180)
DC_ADDRESS(0x02aa7c, 0xbe)
MAC_ADDRESS(0x02731c, 0x130)  // DC 0x2aaba/0x2aabc reads both heroes directly; the getHero facade was inferred from an indistinguishable Mac load.
OD_ADDRESS(0x452e50, 0x114)
DC_LOC(658, 31)
void type_AI_combat_data::cast_damage_spell(type_spell_choice& choice, type_AI_combat_data& defender) const
{
    long damage = akSpellTraits[choice.spell].m_power_factor * choice.power
                  + choice.get_mastery_value();
    long value = defender.creatures[choice.target_hex].get_spell_damage(
        choice.spell, current_hero, defender.current_hero, damage);
    value = defender.creatures[choice.target_hex].take_damage(value);
    defender.total_combat_value -= value;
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

// original has_creature
// Inlined before the one mana update.
DC_ADDRESS(0x02ab3c, 0x4c)
MAC_ADDRESS(0x02744c, 0x4c)
DC_LOC(694, 10)
bool type_AI_combat_data::has_creature(TCreatureType creature) const
{
    for (long i = creatures.size(); i-- > 0; ) {
        if (creatures[i].type == creature && creatures[i].number > 0)
            return true;
    }
    return false;
}

VA(0x004253e0, 0x12F)
DC_ADDRESS(0x02ab88, 0x90)
MAC_ADDRESS(0x027498, 0xa0)
OD_ADDRESS(0x453030, 0x95)
DC_LOC(711, 13)
long type_AI_combat_data::get_mass_damage_value(type_spell_choice& choice, const hero* casting_hero) const
{
    long i;
    long damage;
    long value = 0;
    damage = akSpellTraits[choice.spell].m_power_factor * choice.power
             + choice.get_mastery_value();
    for (i = creatures.size(); i-- > 0; )
        value += creatures[i].get_spell_damage(choice.spell, casting_hero, current_hero, damage);
    return value;
}

// Inlined inside cast_spell; DC proves the const receiver.
DC_ADDRESS(0x02ac18, 0x3e)
MAC_ADDRESS(0x027538, 0x84)
DC_LOC(731, 10)
void type_AI_combat_data::get_mass_damage_value(
    type_spell_choice& choice,
    type_AI_combat_data& defender) const
{
    long ownDamage = get_mass_damage_value(choice, current_hero);
    long defenderDamage = defender.get_mass_damage_value(choice, current_hero);
    if (ownDamage >= total_combat_value || ownDamage >= defenderDamage)
        return;
    choice.value = defenderDamage - ownDamage;
}

// One ordinary helper, two cast_spell calls.
// Line 758 assigns take_damage's return to the running value, which then
// subtracts that capped value. Separate subscripts across get_spell_damage.
// Retail bug: `value` is never reset per creature, so each stack takes
// its own damage plus what the previous stack took.
DC_ADDRESS(0x02ac58, 0x8a)
MAC_ADDRESS(0x0275bc, 0xbc)
DC_LOC(747, 14)
void type_AI_combat_data::cast_mass_damage_spell(
    type_spell_choice& choice,
    const hero* casting_hero)
{
    long i;
    long damage;
    long value = 0;
    damage = akSpellTraits[choice.spell].m_power_factor * choice.power
             + choice.get_mastery_value();
    for (i = creatures.size(); i-- > 0; ) {
        value += creatures[i].get_spell_damage(
            choice.spell, casting_hero, current_hero, damage);
        value = creatures[i].take_damage(value);
        total_combat_value -= value;
    }
}

// Reconstructed from its four inlined copies in the two-side overload
// below; the const signature is DC's.
DC_ADDRESS(0x02ace4, 0x72)
MAC_ADDRESS(0x027678, 0xa8)
DC_LOC(768, 17)
void type_AI_combat_data::get_enchantment_value(type_spell_choice& choice, const hero* casting_hero) const
{
    long value;
    long i;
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

// Dead in retail (never read; SoD 3.1 /Od 0x453350, unconfirmed in Complete):
// the dispel arm's unread zero. The single-if tail is /Od's form.
VA(0x00425510, 0x382)
DC_ADDRESS(0x02ad58, 0x108)
MAC_ADDRESS(0x027720, 0x160)
OD_ADDRESS(0x453350, 0x120)
DC_LOC(792, 45)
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
        long dispelValue = 0;
        get_enchantment_value(choice, current_hero);
        if (choice.mastery < eMasteryAdvanced)
            return;
        // The whole 0x24-byte record is copied, and the our_choice value is
        // compared after the second pass.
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

VA(0x004258a0, 0x269)
DC_ADDRESS(0x02ae60, 0xa2)
MAC_ADDRESS(0x027880, 0xd8)
OD_ADDRESS(0x4534c0, 0xde)
DC_LOC(844, 20)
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

// Dead in retail (never read; SoD 3.1 /Od 0x4535e0, unconfirmed in Complete):
// the dispel arm's unread zero. The early returns are /Od's form (the
// basic-mastery arm's jump goes to the function's end).
VA(0x00425b10, 0xB4)
DC_ADDRESS(0x02af04, 0xb2)
MAC_ADDRESS(0x027958, 0x114)
OD_ADDRESS(0x4535e0, 0xf0)
DC_LOC(871, 31)
void type_AI_combat_data::cast_enchantment(type_spell_choice& choice, type_AI_combat_data& defender)
{
    if (choice.spell == eSpellDispel) {
        long dispelValue = 0;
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

// The const receiver and reference choice are positive CodeView facts.
// DC912 dispatches 38/39 to resurrection and 60/66..69 to no-op exits;
// 924 scans downward, 926 gets the value, 927 compares strictly, and
// 929/930 store value before target. Inlined in cast_spell.
DC_ADDRESS(0x02afb8, 0x7e)
MAC_ADDRESS(0x027a6c, 0xb8)
DC_LOC(907, 29)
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
            long value = creatures[i].get_resurrection_value(choice, current_hero);
            if (value > choice.value) {
                choice.value = value;
                choice.target_hex = i;
            }
        }
        break;
    }
}

// DC943 has the same no-op/resurrection dispatch and 955 calls the selected
// monster's cast_resurrection; inlined.
DC_ADDRESS(0x02b038, 0x5a)
MAC_ADDRESS(0x027b24, 0x64)
DC_LOC(941, 18)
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

// The defender's current_army and current_hero fields are read directly
// (not through getArmy/getHero). Mac retains the same 18 direct game calls
// in the same order, including both get_damage_spell_value arms and the four
// cast helpers.
VA(0x00425bd0, 0x593)
DC_ADDRESS(0x02b094, 0x296)
MAC_ADDRESS(0x027b88, 0x3c0)  // anchor-global
OD_ADDRESS(0x453820, 0x34f)
DC_LOC(965, 111)
void type_AI_combat_data::cast_spell(
    type_AI_combat_data& defender,
    type_speed_catagory round)
{
    SpellID spell;
    if (total_combat_value == 0 || mana == 0 || !can_cast_spells)
        return;

    type_spell_choice best_choice;
    long spell_power;
    long spell_duration;
    long manaCost;
    long bestManaCost;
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

        if (akSpellTraits[spell].m_level > 1
            && m_magicTerrain == MAGIC_TERRAIN_CURSED_GROUND)
            continue;
        if (akSpellTraits[spell].m_level > 2 && recantersCloak)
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

// Reconstructed from its inlined uses; the Dreamcast contributes the
// helper's name/signature and keeps it out of line.
DC_ADDRESS(0x02b32c, 0x52)
MAC_ADDRESS(0x027f48, 0xa8)
DC_LOC(1082, 12)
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

// Dead in retail (never called; SoD 3.1 /Od 0x453ce0, unconfirmed in
// Complete): nothing calls it, so the linker drops its body.
// The single-category operation is distinct from inflict_melee_damage's
// proportional distribution over a range, which both DC inflict_damage and
// Complete use; no separate retail body.
DC_ADDRESS(0x02b380, 0x88)
OD_ADDRESS(0x453ce0, 0x76)
DC_LOC(1100, 13)
long type_AI_combat_data::inflict_catagory_damage(long damage,
                                               type_speed_catagory catagory)
{
    for (unsigned i = 0; i < creatures.size(); i++) {
        if (creatures[i].catagory == catagory) {
            damage -= creatures[i].take_damage(damage);
            if (damage == 0)
                return 0;
        }
    }
    return damage;
}

VA(0x00426170, 0x131)
DC_ADDRESS(0x02b408, 0x19a)
MAC_ADDRESS(0x027ff0, 0x140)
OD_ADDRESS(0x453d80, 0x14b)
DC_LOC(1122, 20)
long type_AI_combat_data::inflict_melee_damage(long damage, long start, long speed_limit)
{
    unsigned i;
    long sum = 0;
    long share;
    for (i = 0; i < creatures.size(); i++)
        if (creatures[i].catagory >= start && creatures[i].catagory <= speed_limit)
            sum += creatures[i].total_value;
    for (i = 0; i < creatures.size(); i++) {
        if (creatures[i].catagory >= start && creatures[i].catagory <= speed_limit
            && creatures[i].total_value > 0) {
            share = static_cast<long>(static_cast<double>(damage)
                                      * creatures[i].total_value / sum);
            sum -= creatures[i].total_value;
            damage -= creatures[i].take_damage(share);
            if (damage <= 0 || sum <= 0)
                return damage;
        }
    }
    return damage;
}

VA(0x004262b0, 0x4F)
DC_ADDRESS(0x02b5a4, 0x46)
MAC_ADDRESS(0x028130, 0x120)
OD_ADDRESS(0x453f20, 0x60)
DC_LOC(1150, 9)
void type_AI_combat_data::kill()
{
    total_combat_value = 0;
    for (long i = creatures.size(); i-- > 0; ) {
        creatures[i].number = 0;
        creatures[i].total_value = 0;
    }
}

VA(0x00426300, 0x8D)
DC_ADDRESS(0x02b5ec, 0x38)
MAC_ADDRESS(0x028250, 0x74)
OD_ADDRESS(0x453fa0, 0x64)
DC_LOC(1166, 12)
void type_AI_combat_data::inflict_damage(long damage, long blocker_speed)
{
    total_combat_value -= damage;
    if (total_combat_value <= 0) {
        kill();
        return;
    }
    damage = inflict_melee_damage(damage, 1, blocker_speed);
    if (damage == 0)
        return;
    inflict_melee_damage(damage, 0, 4);
}

VA(0x00426390, 0xBB)
DC_ADDRESS(0x02b624, 0x196)
MAC_ADDRESS(0x0282c4, 0xf4)
OD_ADDRESS(0x454020, 0xc1)
DC_LOC(1184, 19)
long type_AI_combat_data::get_attack(type_speed_catagory speed_limit, bool shooters_blocked) const
{
    long value = 0;
    for (long i = creatures.size(); i-- > 0; ) {
        const type_monster_data& monster = creatures[i];
        if (monster.catagory <= speed_limit) {
            if (!shooters_blocked && monster.catagory == const_ranged)
                value = static_cast<long>(value + monster.number * monster.value
                                          * monster.ranged_modifier);
            else
                value = static_cast<long>(value + monster.number * monster.value
                                          * monster.melee_modifier);
        }
    }
    return value;
}

VA(0x00426450, 0x71)
DC_ADDRESS(0x02b7bc, 0xd2)
MAC_ADDRESS(0x0283b8, 0x13c)
OD_ADDRESS(0x454120, 0x6f)
DC_LOC(1209, 9)
long type_AI_combat_data::get_final_melee_value() const
{
    long value = 0;
    for (long i = creatures.size(); i-- > 0; )
        value = static_cast<long>(value + creatures[i].total_value * creatures[i].final_melee_modifier);
    return value;
}

// Reconstructed from its inlined uses; the Dreamcast contributes the
// helper's name/signature and keeps it out of line.
DC_ADDRESS(0x02b890, 0x3a)
MAC_ADDRESS(0x0284f4, 0x84)
DC_LOC(1224, 9)
void type_AI_combat_data::do_ranged_combat(
    type_AI_combat_data& defender)
{
    long ourAttack = get_attack(const_ranged, false);
    long theirAttack = defender.get_attack(const_ranged, false);
    inflict_damage(theirAttack, 0);
    defender.inflict_damage(ourAttack, 0);
}

// Inlined at every use; the Dreamcast body survives out of line.
DC_ADDRESS(0x02b8cc, 0x3e)
MAC_ADDRESS(0x028578, 0x8c)
DC_LOC(1240, 10)
void type_AI_combat_data::do_melee_combat(
    type_speed_catagory attacker_speed,
    type_AI_combat_data& defender)
{
    long ourAttack = get_attack(attacker_speed, false);
    long theirAttack = defender.get_attack(const_slow, true);
    inflict_damage(theirAttack, attacker_speed);
    defender.inflict_damage(ourAttack, 0);
}

// Inlined at every use; the Dreamcast body survives out of line.
DC_ADDRESS(0x02b90c, 0x3a)
MAC_ADDRESS(0x028604, 0x84)
DC_LOC(1255, 10)
void type_AI_combat_data::do_melee_combat(
    type_AI_combat_data& defender)
{
    long ourAttack = get_attack(const_slow, true);
    long theirAttack = defender.get_attack(const_slow, true);
    inflict_damage(theirAttack, 0);
    defender.inflict_damage(ourAttack, 0);
}

// The single Dreamcast line is also choose_melee's closing line. Moving
// this body below choose_melee reverses the SoD copy and destructor
// (0x4546b0 and 0x454780), even though both still match individually.
// DC's class record marks the copy constructor explicit (attributes 0x003),
// unlike its compiler-generated assignment and destructor; a memberwise
// source boundary. The vector member keeps its own copy constructor.
DC_ADDRESS(0x02c6b4, 0x54)
DC_LOC(1356, 1)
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

VA(0x004264d0, 0x2ED)
DC_ADDRESS(0x02b948, 0x190)
MAC_ADDRESS(0x028688, 0x124)
OD_ADDRESS(0x454300, 0xc2)
DC_LOC(1270, 25)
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
        inflict_damage(static_cast<long>(target * ratio), 0);
    } else {
        kill();
        ratio = attacker / target + 0.05;
        defender.inflict_damage(static_cast<long>(attacker * ratio), 0);
    }
}

VA(0x004267c0, 0x3FD)
DC_ADDRESS(0x02bad8, 0x168)
MAC_ADDRESS(0x0287ac, 0x2d0)
OD_ADDRESS(0x454400, 0x20c)
DC_LOC(1301, 56)
bool type_AI_combat_data::choose_melee(
    const type_AI_combat_data& enemy,
    type_speed_catagory current_round) const
{
    short bestRound;
    long value;
    long best_value;
    long meleeRound;
    long round;
    long index;
    for (index = creatures.size(); index-- > 0; ) {
        if (creatures[index].catagory <= current_round
            && creatures[index].catagory != const_ranged
            && creatures[index].number > 0)
            break;
    }
    if (index < 0)
        return false;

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
            bestRound = static_cast<short>(meleeRound);
        }
    }
    return bestRound == current_round;
}

VA(0x00426bc0, 0x224)
DC_ADDRESS(0x02bc40, 0x96)
MAC_ADDRESS(0x028afc, 0xf4)
OD_ADDRESS(0x4547b0, 0xf5)
DC_LOC(1363, 30)
void type_AI_combat_data::simulate_combat(type_AI_combat_data& defender)
{
    for (long round = 1;
         round < 4 && total_combat_value > 0 && defender.get_total() > 0;
         round++) {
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

// Evidence: the skill levels are read from SSLevel directly; neither the
// SoD 3.1 /Od body, Dreamcast nor Mac keeps a get_secondary_skill call here.
DC_ADDRESS(0x02bcd8, 0x92)
MAC_ADDRESS(0x028bf0, 0xdc)
DC_LOC(1398, 16)
static void do_eagle_eye(hero* winner, hero* loser)
{
    if (winner->SSLevel[eSecSkillEagleEye] > 0
        && winner->IsWieldingArtifact(eArtifactSpellbook)) {
        for (short spell = 0; spell < kNumSpells; ++spell) {
            if (loser->SpellIsAvailable(spell)
                && !winner->SpellIsAvailable(spell)
                && winner->SSLevel[eSecSkillEagleEye] + 1 >= akSpellTraits[spell].m_level
                && (akSpellTraits[spell].m_flags & 1)
                && akSpellTraits[spell].m_level <= winner->SSLevel[eSecSkillWisdom] + 2) {
                winner->AddSpell(spell);
                return;
            }
        }
    }
}

// The DC `short amount` prototype does not survive: the second argument is
// an armyGroup the body walks slot by slot, i.e. the losing side's stacks.
VA(0x00426df0, 0xED)
DC_ADDRESS(0x02bd6c, 0xe8)
MAC_ADDRESS(0x028ccc, 0x130)  // corroborates (hd-crossbuild + ida)
OD_ADDRESS(0x4548f0, 0x101)
DC_LOC(1424, 10)
void create_skeletons(const hero* current_hero, const armyGroup* deadArmy, armyGroup& destination)
{
    float factor = current_hero->GetNecromancyFactor(true);
    if (factor > 0.0f) {
        factor += 0.02f;
        TCreatureType skeleton = const_cast<hero*>(current_hero)->getNecromancyCreature();
        long skeletonHitPoints = akCreatureTypeTraits[skeleton].hitPoints;
        long total = 0;
        for (long i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; i++) {
            long count = deadArmy->numTroops[i];
            long hitPoints = akCreatureTypeTraits[deadArmy->armies[i]].hitPoints;
            if (hitPoints > skeletonHitPoints)
                hitPoints = skeletonHitPoints;
            long deadHitPoints = hitPoints * count;
            long raised = static_cast<long>(deadHitPoints * factor / skeletonHitPoints);
            if (raised > count)
                raised = count;
            total += raised;
        }
        if (total < 1)
            total = 1;
        destination.Add(skeleton, total, -1);
    }
}

VA(0x00426ee0, 0x1D8)
DC_ADDRESS(0x02be54, 0x1b0)
MAC_ADDRESS(0x028dfc, 0x204)  // anchor-global
OD_ADDRESS(0x454a40, 0x1e6)
DC_LOC(1440, 64)
void type_AI_combat_data::do_aftermath(type_AI_combat_data& defender, town* enemy_town)
{
    armyGroup* defeatedArmy;
    hero* defeatedHero;
    bool retreated = false;
    defeatedArmy = defender.get_army();
    defeatedHero = defender.get_hero();

    if (current_hero)
        current_hero->mana = static_cast<short>(mana);
    if (defeatedHero)
        // The mana's low word is read directly here.
        defeatedHero->mana = static_cast<short>(defender.mana);

    if (total_combat_value > 0) {
        if (current_hero) {
            int experience;
            if (defeatedHero && Random(0, 100) < 60)
                retreated = true;
            if (retreated)
                experience = gpGame->ExperienceValueOfStack(
                    defeatedArmy, NULL);
            else
                experience = gpGame->ExperienceValueOfStack(
                    defeatedArmy, defeatedHero);
            experience = static_cast<int>(
                experience * current_hero->GetExperienceBonusFactor());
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
VA(0x004270c0, 0x149)
DC_ADDRESS(0x02c004, 0x13c)
MAC_ADDRESS(0x029000, 0x158)  // anchor-global
OD_ADDRESS(0x454e20, 0x14e)
DC_LOC(1511, 20)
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
VA(0x00427210, 0x113)
DC_ADDRESS(0x02c140, 0x13c)
MAC_ADDRESS(0x029158, 0x144)  // anchor-global
OD_ADDRESS(0x454fd0, 0x120)
DC_LOC(1539, 19)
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

VA(0x00427330, 0x318)
DC_ADDRESS(0x02c27c, 0x36c)
MAC_ADDRESS(0x02929c, 0x450)
DC_LOC(1565, 84)
long AI_value_of_combat(const hero* attacking_hero, const hero* defending_hero,
                        const armyGroup& defending_army,
                        const town* defending_town, NewmapCell* cell)
{
    // Retail .data 0x6604d0: five doubles selected by the game's signed
    // difficulty byte. AI_value_of_combat uses the row when either combat
    // side belongs to a human. Dreamcast's local static; retail fixes the
    // extent and every value before the next datum at +0x28.
    DATA(0x006604d0) static double defense_estimates[5] = {
        0.5, 0.5, 1.0, 1.25, 1.25
    };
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
    long value;
    long experience;
    long originalValue;
    long armyLoss;
    attacker.simulate_combat(defender);
    if (attacker.get_total() == 0)
        return -1000000000;

    attacker.adjust_army(true);
    experience = static_cast<long>(
        gpGame->ExperienceValueOfStack(&defending_army, NULL)
        * const_cast<hero*>(attacking_hero)->GetExperienceBonusFactor());
    value = static_cast<long>(
        experience * value_of_experience(attacking_hero, local_army));

    // DC1612 first computes get_creature_total for its short-amount helper.
    // Complete passes the whole defeated army to its species-aware helper.
    create_skeletons(attacking_hero, &defending_army, local_army);
    originalValue = attacking_hero->heroArmy.get_AI_value();
    armyLoss = originalValue - local_army.get_AI_value();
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
            value + defending_army.get_AI_value()
                    * type_AI_player::get_attack_bonus(defenderPlayer));
    }

    if (defending_hero) {
        if (gpGame->sMapHeader.m_victoryCondition.Type
                == eVCDefeatHero
            && gpGame->sMapHeader.m_victoryCondition.HeroID == defending_hero->id
            && gpGame->sMapHeader.m_victoryCondition
                .applies_to_player(giCurPlayer))
            value += 5000000;
        if (gpGame->sMapHeader.m_lossCondition.Type == eLCLoseHero
            && gpGame->sMapHeader.m_lossCondition.HeroID == defending_hero->id)
            value += 5000000;
    }
    return value;
}

// DC's ordinary convenience overload owns the one-stack group temporary.
// Complete's retained evaluator has the same five-argument interface; this
// overload has no independently identified retail body.
DC_ADDRESS(0x02c5e8, 0x2c)
DC_LOC(1656, 4)
long AI_value_of_combat(const hero* attacking_hero, TCreatureType type, long size,
                     NewmapCell* cell)
{
    armyGroup monsters(type, size);
    return AI_value_of_combat(attacking_hero, NULL, monsters, NULL, cell);
}

VA(0x00427650, 0x33)
DC_ADDRESS(0x02c614, 0x14)
MAC_ADDRESS(0x0296ec, 0x24)
OD_ADDRESS(0x455750, 0x25)
DC_LOC(1666, 2)
long AI_approximate_strength(const hero* current_hero)
{
    return AI_approximate_strength(current_hero, current_hero->heroArmy);
}

// Same body as DC's, with the group in edx.
VA(0x00427690, 0x2F)
DC_ADDRESS(0x02c628, 0x40)
MAC_ADDRESS(0x029710, 0x80)  // corroborates (hd-crossbuild + ida)
OD_ADDRESS(0x455780, 0x3d)
DC_LOC(1674, 7)
long AI_approximate_strength(const hero* current_hero, const armyGroup& current_army)
{
    long value = current_army.get_AI_value();
    if (current_hero != NULL)
        value = static_cast<long>(value * current_hero->get_combat_value_modifier());
    return value;
}

VA_COMPGEN(0x004276c0, 0x87, VECTOR_COPY_CTOR, type_monster_data)

VA_COMPGEN(0x00427750, 0x21, VECTOR_SIZE, type_monster_data)

// Dreamcast STLport instantiations have no retail counterpart: Complete
// links Dinkumware. Their exclusions live in config/source/dc_only_generated.tsv.

// push_back on the combat AI's monster table retains Dinkumware's
// three-argument vector::insert specialization in ai_combat.obj.
VA_COMPGEN(0x00427780, 0x2E4, VECTOR_INSERT, type_monster_data)

// COMDAT pairing: std::_Sort<type_monster_data>.
VA_COMPGEN(0x00427a90, 0x19B, STD_SORT, type_monster_data)

// COMDAT pairing: std::_Unguarded_partition<type_monster_data>.
VA_COMPGEN(0x00427c30, 0x64, STD_UNGUARDED_PARTITION, type_monster_data)
