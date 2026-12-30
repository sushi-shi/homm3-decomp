#ifndef HOMM3_AI_PLAYER_H
#define HOMM3_AI_PLAYER_H

#include "fixed_ints.h"
#include "playercount.h"

#include <vector>

#include "ai_creature_value.h"
#include "armygrp.h"
#include "netmsg.h"

class hero;
class playerData;
class searchArray;
class town;
class generator;
struct type_artifact;

void AI_initialize();

// Consolidate, split and arrange the stacks before DoCombat.
void AI_arrange_army_for_combat(hero* current_hero, const hero* enemy_hero,
                                const armyGroup& enemy);

void AI_mark_danger_zones(hero* current_hero, i32* danger_zones);

i32 AI_get_value_of_artifact(type_artifact artifact, const hero* owner,
                             bool equipped, bool exact);
void AI_equip_artifacts(hero* our_hero);
void AI_swap_artifacts(hero* source, hero* dest);
i32 AI_get_equip_value(type_artifact artifact, const hero* our_hero,
                       bool exact);
// Value the artifact across this player's heroes.
i32 AI_get_value_of_artifact(const type_artifact& artifact, i32 player_id);
i32 AI_get_ship_cost(const hero* our_hero, type_point point);

// The AI keeps a resource budget and seven exchange values per player.
class type_AI_player {
public:
    void init(i16 new_team) { team = new_team; }

    void calculate_demand();

    void clear_magus_hut_value();
    void end_turn();

    i32 get_magus_hut_value() const { return magus_hut_value; }
    static float get_attack_bonus(i16 player);

protected:
    i16 team;
    i32 magus_hut_value;
    i32 reserved_funds[NUM_RESOURCES];
    i32 resource_supply[NUM_RESOURCES];
    i32 resource_demand[NUM_RESOURCES];
    double resource_value[NUM_RESOURCES];

public:
    i32 get_resource_value(i32* const resources) const;

    void buy_creatures(hero* current_hero, town* current_town);
    void buy_mage_guild(hero* current_hero, town* current_town);

    double get_resource_value(enum EGameResource resource) const;
    bool hire_heroes();
    void start_turn();
    void reset_magus_hut_value();
    void trade_resources(const i32 cost[], i32 number);

    static void set_attack_bonuses(float computer_bonus,
                                   float human_bonus);

protected:
    bool build_markets(i32 supply[]);
    void calculate_reserve();
    bool can_trade_resources(const i32* const cost, i32* const supply,
                             std::vector<i32>& trade_qty);
    bool check_trade_supply(const i32* const cost, i32 number, i32* const supply,
                            std::vector<i32>& trade_qty);
    void do_resource_trade(i32* supply);
    i32 get_total_value(i32 basic_value, i32* const cost);

    void make_gift(i32 player_id);
    bool purchase_building(bool* prohibited_creatures);
    void purchase_buildings();
    static float attack_human_bonus;
    static float attack_computer_bonus;
};

inline void type_AI_player::clear_magus_hut_value()
{
    magus_hut_value = 0;
}

inline double type_AI_player::get_resource_value(enum EGameResource resource) const
{
    return resource_value[resource];
}

inline void type_AI_player::set_attack_bonuses(float computer_bonus,
                                               float human_bonus)
{
    attack_computer_bonus = computer_bonus;
    attack_human_bonus = human_bonus;
}

// Resource gifts use the recipient's current demand.
extern type_AI_player AI_player[kNumPlayers];

// Keep a pointer to the available stock and a copy of the amount.
struct type_creature_source {
public:
    type_creature_source(TCreatureType new_type, i16* new_amount,
                         bool _is_free)
        : type(new_type), ptr(new_amount), is_free(_is_free)
    {
        number = *new_amount;
    }
    TCreatureType type;
    i16* ptr;
    i16 number;
    bool is_free;
};

// For a hero wearing Angelic Alliance, troops from Castle, Rampart,
// Tower, Fortress and Stronghold count as one alignment.
class type_AI_creature_swapper {
protected:
    armyGroup* army;
    armyGroup* adjacent_army;
    bool m_hasAngelicAlliance;
    i16 morale;
    i16 alignment_count;
    u8 alignments[kNumTownTypes + 1];
    type_AI_troop_value army_value_increase;
    i16 improvement;
    TTownType normalizeAlignment(TTownType alignment) const;
    void compute_alignments();

public:
    type_AI_creature_swapper();

protected:
    void add_creatures(TCreatureType type, type_AI_troop_count amount, i16 slot);
    i32 choose_weakest_army(bool is_shooter, bool check_alignments);
    type_AI_troop_value do_best_swap(bool can_take_all);
    void dump_extra_creature();
    type_AI_troop_value value_of_adding_army(TCreatureType type,
                                             type_AI_troop_count count,
                                             i16& slot,
                                             bool must_replace_creature);

public:
    void do_swap(hero* current_hero, armyGroup* source_army,
                 hero* second_hero,
                 bool newHasAngelicAlliance);
    i32 get_swap_value(const hero* current_hero,
                       const armyGroup* source_army,
                       const hero* second_hero,
                       bool newHasAngelicAlliance);

    type_AI_troop_value get_army_increase() const { return army_value_increase; }
};

class type_AI_creature_purchaser : public type_AI_creature_swapper {
public:
    type_AI_creature_purchaser(i32 player,
                               generator* current_generator);
    type_AI_creature_purchaser(i32 player, town* current_town);
    type_AI_creature_purchaser(i32 player, TCreatureType type,
                               i16* amount, bool is_free);
    void set(town* current_town);
    void set(TCreatureType type, i16* amount);

protected:
    type_AI_troop_value do_best_purchase(bool trade_allowed);
    i32 player_id;
    i32* funds;
    bool subtract_cost_mode;
    std::vector<type_creature_source> creatures;

public:
    void do_purchase(armyGroup* new_army, i16 new_morale,
                     armyGroup* new_adjacent_army, i32* const new_funds,
                     bool allow_trade,
                     bool newHasAngelicAlliance);
    i32 get_purchase_value(const armyGroup* new_army, i16 new_morale,
                           const armyGroup* new_adjacent_army,
                           const i32* const new_funds,
                           bool newHasAngelicAlliance);

    void set_subtract_mode(bool arg) { subtract_cost_mode = arg; }
};

void AI_consolidate_army(armyGroup& current_army);
void AI_arrange_army(armyGroup& current_army);

// The AI stores the cost and urgency of each destination along with
// its coordinates. net_value_of_location updates both fields.
struct HeroDestination : public type_point {
public:
    i32 value;
    i32 move_cost;
    bool is_nearby;
    bool is_critical;
};

void AI_AttemptMove(hero* current_hero, HeroDestination& best_point,
                    i32& best_raw_value, bool explore_mode);
i32 AI_choose_destination(hero* current_hero, i32 max_distance,
                          HeroDestination& best_point,
                          i32& best_raw_value,
                          bool allow_spells,
                          bool explore_mode);

// AI_value_of_observatory adds the visibility value of each newly
// revealed trigger.
extern i32 AI_event_visibility_values[];

i32 AI_value_of_observatory(struct type_point origin, i32 player_id, i32 range);

// Each artifact can contribute several effects to the same hero.
class type_artifact_effect {
public:
    type_artifact_effect();
    virtual ~type_artifact_effect();
    virtual i32 get_value(const hero* owner, bool equipped,
                          bool exact) const = 0;
};

extern std::vector<type_artifact_effect*> const_artifact_effects[kNumArtifacts];

// The effect kind tells the initializer how many arguments to consume.
enum EArtifactEffectKind {
    ARTIFACT_EFFECT_MIGHT,
    ARTIFACT_EFFECT_POWER,
    ARTIFACT_EFFECT_KNOWLEDGE,
    ARTIFACT_EFFECT_MORALE,
    ARTIFACT_EFFECT_LUCK,
    ARTIFACT_EFFECT_SCOUTING,
    ARTIFACT_EFFECT_NECROMANCY,
    ARTIFACT_EFFECT_COMBAT,
    ARTIFACT_EFFECT_MOVEMENT,
    ARTIFACT_EFFECT_SPELLCASTER,
    ARTIFACT_EFFECT_DURATION,
    ARTIFACT_EFFECT_SCHOOL,
    ARTIFACT_EFFECT_TOME,
    ARTIFACT_EFFECT_ANTIMAGIC,
    ARTIFACT_EFFECT_ANTIMORALE,
    ARTIFACT_EFFECT_ANTILUCK,
    ARTIFACT_EFFECT_INCOME,
    ARTIFACT_EFFECT_CREATURE_GROWTH,
    ARTIFACT_EFFECT_SPELL,
    ARTIFACT_EFFECT_SHOOTER_BONUS,
    ARTIFACT_EFFECT_ANGELIC_ALLIANCE,
    ARTIFACT_EFFECT_UNDEAD_KING_CLOAK,
    ARTIFACT_EFFECT_ELIXIR_OF_LIFE,
    ARTIFACT_EFFECT_STATUE_OF_LEGION
};

class type_scouting_artifact : public type_artifact_effect {
public:
    type_scouting_artifact(i32 new_bonus);
    virtual i32 get_value(const hero* owner, bool equipped,
                          bool exact) const;
    i32 m_bonus;
};

class type_combat_artifact : public type_artifact_effect {
public:
    type_combat_artifact(i32 new_bonus);
    virtual i32 get_value(const hero* owner, bool equipped,
                          bool exact) const;
    i32 m_bonus;
};

class type_might_artifact : public type_combat_artifact {
public:
    type_might_artifact(i32 new_bonus);
    virtual i32 get_value(const hero* owner, bool equipped,
                          bool exact) const;
};

class type_power_artifact : public type_combat_artifact {
public:
    type_power_artifact(i32 new_bonus);
    virtual i32 get_value(const hero* owner, bool equipped,
                          bool exact) const;
};

class type_knowledge_artifact : public type_combat_artifact {
public:
    type_knowledge_artifact(i32 new_bonus);
    virtual i32 get_value(const hero* owner, bool equipped,
                          bool exact) const;
};

// Both necromancy effects use the same calculation after checking mastery.
class type_base_necromancy_artifact : public type_combat_artifact {
protected:
    type_base_necromancy_artifact(i32 newBonus);
    i32 get_base_value(const hero* owner, bool equipped, bool exact) const;
};

class type_necromancy_artifact : public type_base_necromancy_artifact {
public:
    type_necromancy_artifact(i32 new_bonus);
    virtual i32 get_value(const hero* owner, bool equipped,
                          bool exact) const;
};

class type_movement_artifact : public type_combat_artifact {
public:
    type_movement_artifact(i32 new_bonus);
    virtual i32 get_value(const hero* owner, bool equipped,
                          bool exact) const;
};

class type_spellcaster_artifact : public type_combat_artifact {
public:
    type_spellcaster_artifact(i32 new_bonus);
    virtual i32 get_value(const hero* owner, bool equipped,
                          bool exact) const;
};

class type_morale_artifact : public type_combat_artifact {
public:
    type_morale_artifact(i32 new_bonus);
    virtual i32 get_value(const hero* owner, bool equipped,
                          bool exact) const;
};

class type_luck_artifact : public type_combat_artifact {
public:
    type_luck_artifact(i32 new_bonus);
    virtual i32 get_value(const hero* owner, bool equipped,
                          bool exact) const;
};

class type_antimorale_artifact : public type_artifact_effect {
public:
    type_antimorale_artifact();
    virtual i32 get_value(const hero* owner, bool equipped,
                          bool exact) const;
};

class type_antiluck_artifact : public type_artifact_effect {
public:
    type_antiluck_artifact();
    virtual i32 get_value(const hero* owner, bool equipped,
                          bool exact) const;
};

class type_creature_growth_artifact : public type_artifact_effect {
public:
    type_creature_growth_artifact(i32 new_level, i32 new_bonus);
    virtual i32 get_value(const hero* owner, bool equipped,
                          bool exact) const;
    i32 m_level;
    i32 m_bonus;
};

class type_undead_king_cloak_artifact
    : public type_base_necromancy_artifact {
public:
    type_undead_king_cloak_artifact();
    virtual i32 get_value(const hero* owner, bool equipped,
                          bool exact) const;
};

class type_duration_artifact : public type_power_artifact {
public:
    type_duration_artifact(i32 new_bonus);
    virtual i32 get_value(const hero* owner, bool equipped,
                          bool exact) const;
};

class type_school_artifact : public type_power_artifact {
public:
    type_school_artifact(TSpellSchool new_school, i32 new_bonus);
    virtual i32 get_value(const hero* owner, bool equipped,
                          bool exact) const;
    TSpellSchool m_school;
};

class type_antimagic_artifact : public type_artifact_effect {
public:
    type_antimagic_artifact(i32 _max_level);
    virtual i32 get_value(const hero* owner, bool equipped,
                          bool exact) const;
    // Recanter's Cloak blocks spell levels 3 and up. The Orb of
    // Inhibition blocks every level, represented here by zero.
    i32 m_maxLevel;
};

class type_spell_artifact : public type_artifact_effect {
public:
    type_spell_artifact(SpellID newSpell);
    virtual i32 get_value(const hero* owner, bool equipped,
                          bool exact) const;
    SpellID m_spell;
};

class type_shooter_bonus_artifact : public type_combat_artifact {
public:
    type_shooter_bonus_artifact(i32 newBonus);
    virtual i32 get_value(const hero* owner, bool equipped,
                          bool exact) const;
};

class type_angelic_alliance_artifact : public type_might_artifact {
public:
    type_angelic_alliance_artifact();
    virtual i32 get_value(const hero* owner, bool equipped,
                          bool exact) const;
};

class type_elixir_of_life_artifact : public type_artifact_effect {
public:
    virtual i32 get_value(const hero* owner, bool equipped,
                          bool exact) const;
};

class type_statue_of_legion_artifact : public type_artifact_effect {
public:
    virtual i32 get_value(const hero* owner, bool equipped,
                          bool exact) const;
};

class type_tome_artifact : public type_combat_artifact {
public:
    type_tome_artifact(TSpellSchool new_school);
    virtual i32 get_value(const hero* owner, bool equipped,
                          bool exact) const;
    TSpellSchool m_school;
};

// The AI values three days of income at its current resource prices.
class type_income_artifact : public type_artifact_effect {
public:
    type_income_artifact(i32 new_amount, enum EGameResource new_resource);
    virtual i32 get_value(const hero* owner, bool equipped,
                          bool exact) const;
    i32 m_amount;
    enum EGameResource m_resource;
};

#endif
