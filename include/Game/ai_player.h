#ifndef HOMM3_AI_PLAYER_H
#define HOMM3_AI_PLAYER_H

#include "playercount.h"

#include <vector>

#include "ai_creature_value.h"
#include "armygrp.h"
#include "netmsg.h"
#include "turn_update_msg.h"

class hero;
class playerData;
class searchArray;
class town;
class generator;
struct type_artifact;

void AI_mark_danger_zones(hero* current_hero, long* danger_zones);

long AI_get_value_of_artifact(type_artifact artifact, const hero* owner,
                              bool equipped, bool exact);
long AI_get_value_of_artifact(const type_artifact& artifact, long player_id);
void AI_swap_artifacts(hero* source, hero* dest);
long AI_get_equip_value(type_artifact artifact, const hero* our_hero,
                        bool exact);
// This overload values the artifact across a player's heroes.
long AI_get_value_of_artifact(const type_artifact& artifact, long player_id);
long AI_get_ship_cost(const hero* our_hero, type_point point);

// They are DEFINED by philai.cpp, not here.
class type_AI_player {
public:
    void init(short new_team) { team = new_team; }

    void calculate_demand();

    void clear_magus_hut_value();
    void end_turn();

    long get_magus_hut_value() const { return magus_hut_value; }
    static float get_attack_bonus(short player);

protected:
    short team;
    long magus_hut_value;
    long reserved_funds[NUM_RESOURCES];
    long resource_supply[NUM_RESOURCES];
    long resource_demand[NUM_RESOURCES];
    double resource_value[NUM_RESOURCES];

public:
    long get_resource_value(int* const resources) const;

    void buy_creatures(hero* current_hero, town* current_town);
    void buy_mage_guild(hero* current_hero, town* current_town);

    double get_resource_value(enum EGameResource resource) const;
    bool hire_heroes();
    void start_turn();
    void reset_magus_hut_value();
    void trade_resources(const int* cost, long number);

    static void set_attack_bonuses(float computer_bonus,
                                   float human_bonus);

protected:
    bool build_markets(int* supply);
    void calculate_reserve();
    bool can_trade_resources(const int* const cost, int* const supply,
                             std::vector<long>& trade_qty);
    bool check_trade_supply(const int* const cost, long number, int* const supply,
                            std::vector<long>& trade_qty);
    void do_resource_trade(int* supply);
    long get_total_value(long basic_value, int* const cost);

    void make_gift(long player_id);
    bool purchase_building(bool* prohibited_creatures);
    // Ordinary protected helper; the prohibited-creature array belongs to its body.
    void purchase_buildings();
    static float attack_human_bonus;
    static float attack_computer_bonus;
};

// Clear the cached value.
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

// Defined in ai_player.cpp.
extern type_AI_player AI_player[kNumPlayers];

struct type_creature_source {
public:
    type_creature_source(TCreatureType new_type, short* new_amount,
                         bool _is_free)
        : type(new_type), ptr(new_amount), is_free(_is_free)
    {
        number = *new_amount;
    }
    TCreatureType type;
    short* ptr;
    short number;
    unsigned char is_free;
};

class type_AI_creature_swapper {
protected:
    armyGroup* army;
    armyGroup* adjacent_army;
    unsigned char m_hasAngelicAlliance;
    short morale;
    short alignment_count;
    unsigned char alignments[kNumTownTypes + 1];
    long army_value_increase;
    short improvement;
    int normalizeAlignment(int alignment) const;
    void getAlignments();

public:
    type_AI_creature_swapper();

protected:
    void add_creatures(TCreatureType type, short amount, short slot);
    long choose_weakest_army(bool is_shooter, bool check_alignments);
    long do_best_swap(bool can_take_all);
    void dump_extra_creature();
    long value_of_adding_army(TCreatureType type, short count,
                              short& slot, bool must_replace_creature);

public:
    void do_swap(hero* current_hero, armyGroup* source_army,
                 hero* second_hero,
                 unsigned char newHasAngelicAlliance);
    long get_swap_value(const hero* current_hero,
                        const armyGroup* source_army,
                        const hero* second_hero,
                        unsigned char newHasAngelicAlliance);

    long get_army_increase() const { return army_value_increase; }
};

class type_AI_creature_purchaser : public type_AI_creature_swapper {
public:
    type_AI_creature_purchaser(long player,
                               generator* current_generator);
    type_AI_creature_purchaser(long player, town* current_town);
    type_AI_creature_purchaser(long player, TCreatureType type,
                               short* amount, bool is_free);
    void set(town* current_town);
    void set(TCreatureType type, short* amount);

protected:
    long do_best_purchase(bool trade_allowed);
    long player_id;
    long* funds;
    bool subtract_cost_mode;
    std::vector<type_creature_source> creatures;

public:
    void do_purchase(armyGroup* new_army, short new_morale,
                     armyGroup* new_adjacent_army, long* const new_funds,
                     bool allow_trade,
                     unsigned char newHasAngelicAlliance);
    long get_purchase_value(const armyGroup* new_army, short new_morale,
                            const armyGroup* new_adjacent_army,
                            const long* const new_funds,
                            unsigned char newHasAngelicAlliance);

    void set_subtract_mode(bool arg) { subtract_cost_mode = arg; }
};

void AI_consolidate_army(armyGroup& current_army);
void AI_arrange_army(armyGroup& current_army);

struct HeroDestination : public type_point {
public:
    long value;
    long move_cost;
    bool is_nearby;
    bool is_critical;

    // The type_point base supplies its implicit construction.
};

int AI_choose_destination(hero* current_hero, long max_distance,
                          HeroDestination& best_point,
                          long& best_raw_value,
                          bool allow_spells,
                          bool explore_mode);

// find_all_destinations tests it for each trigger destination and, when
// set, requires the friendly-distance map to cover the cell at least as
// cheaply - a "wait for backup" class of objects.
extern unsigned char g_oneUseEvents[];

extern long AI_event_visibility_values[];

long AI_value_of_observatory(struct type_point origin, long player_id, long range);

// --- type_antimorale_artifact ---

class type_artifact_effect {
public:
    type_artifact_effect();
    virtual ~type_artifact_effect();
    virtual long get_value(const hero* owner, bool equipped,
                           bool exact) const = 0;
};

extern std::vector<type_artifact_effect*> const_artifact_effects[kNumArtifacts];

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

extern const int g_aiArtifactEffectDefinitions[];

class type_scouting_artifact : public type_artifact_effect {
public:
    type_scouting_artifact(long new_bonus);
    virtual long get_value(const hero* owner, bool equipped,
                           bool exact) const;
    long m_bonus;
};

class type_combat_artifact : public type_artifact_effect {
public:
    type_combat_artifact(long new_bonus);
    virtual long get_value(const hero* owner, bool equipped,
                           bool exact) const;
    long m_bonus;
};

class type_might_artifact : public type_combat_artifact {
public:
    type_might_artifact(long new_bonus);
    virtual long get_value(const hero* owner, bool equipped,
                           bool exact) const;
};

class type_power_artifact : public type_combat_artifact {
public:
    type_power_artifact(long new_bonus);
    virtual long get_value(const hero* owner, bool equipped,
                           bool exact) const;
};

class type_knowledge_artifact : public type_combat_artifact {
public:
    type_knowledge_artifact(long new_bonus);
    virtual long get_value(const hero* owner, bool equipped,
                           bool exact) const;
};

// The Complete type inventory names this no-data base.
class type_base_necromancy_artifact : public type_combat_artifact {
public:
    type_base_necromancy_artifact(long newBonus);
    virtual long get_value(const hero* owner, bool equipped,
                          bool exact) const;
};

class type_necromancy_artifact : public type_base_necromancy_artifact {
public:
    type_necromancy_artifact(long new_bonus);
    virtual long get_value(const hero* owner, bool equipped,
                           bool __formal) const;
};

class type_movement_artifact : public type_combat_artifact {
public:
    type_movement_artifact(long new_bonus);
    virtual long get_value(const hero* owner, bool equipped,
                           bool exact) const;
};

class type_spellcaster_artifact : public type_combat_artifact {
public:
    type_spellcaster_artifact(long new_bonus);
    virtual long get_value(const hero* owner, bool equipped,
                           bool exact) const;
};

class type_morale_artifact : public type_combat_artifact {
public:
    type_morale_artifact(long new_bonus);
    virtual long get_value(const hero* owner, bool equipped,
                           bool exact) const;
};

class type_luck_artifact : public type_combat_artifact {
public:
    type_luck_artifact(long new_bonus);
    virtual long get_value(const hero* owner, bool equipped,
                           bool exact) const;
};

class type_antimorale_artifact : public type_artifact_effect {
public:
    type_antimorale_artifact();
    virtual long get_value(const hero* owner, bool equipped,
                           bool exact) const;
};

class type_antiluck_artifact : public type_artifact_effect {
public:
    type_antiluck_artifact();
    virtual long get_value(const hero* owner, bool equipped,
                           bool exact) const;
};

class type_creature_growth_artifact : public type_artifact_effect {
public:
    type_creature_growth_artifact(long new_level, long new_bonus);
    virtual long get_value(const hero* owner, bool equipped,
                           bool exact) const;
    // This concrete type's +4 word is its dwelling level; its growth bonus
    // is the second constructor argument stored at +8.
    long m_bonus;
    long m_growthBonus;
};

class type_undead_king_cloak_artifact
    : public type_base_necromancy_artifact {
public:
    type_undead_king_cloak_artifact();
    virtual long get_value(const hero* owner, bool equipped,
                           bool exact) const;
};

class type_duration_artifact : public type_power_artifact {
public:
    type_duration_artifact(long new_bonus);
    virtual long get_value(const hero* owner, bool equipped,
                           bool exact) const;
};

class type_school_artifact : public type_power_artifact {
public:
    type_school_artifact(TSpellSchool new_school, long new_bonus);
    virtual long get_value(const hero* owner, bool equipped,
                           bool exact) const;
    TSpellSchool m_school;
};

class type_antimagic_artifact : public type_artifact_effect {
public:
    type_antimagic_artifact(long _max_level);
    virtual long get_value(const hero* owner, bool equipped,
                           bool exact) const;
    long m_bonus;
};

class type_spell_artifact : public type_artifact_effect {
public:
    type_spell_artifact(SpellID newSpell);
    virtual long get_value(const hero* owner, bool equipped,
                           bool exact) const;
    SpellID m_spell;
};

class type_shooter_bonus_artifact : public type_combat_artifact {
public:
    type_shooter_bonus_artifact(long newBonus);
    virtual long get_value(const hero* owner, bool equipped,
                           bool exact) const;
};

class type_angelic_alliance_artifact : public type_might_artifact {
public:
    type_angelic_alliance_artifact();
    virtual long get_value(const hero* owner, bool equipped,
                           bool exact) const;
};

class type_elixir_of_life_artifact : public type_artifact_effect {
public:
    type_elixir_of_life_artifact();
    virtual long get_value(const hero* owner, bool equipped,
                           bool exact) const;
};

class type_statue_of_legion_artifact : public type_artifact_effect {
public:
    type_statue_of_legion_artifact();
    virtual long get_value(const hero* owner, bool equipped,
                           bool exact) const;
};

class type_tome_artifact : public type_combat_artifact {
public:
    type_tome_artifact(TSpellSchool new_school);
    virtual long get_value(const hero* owner, bool equipped,
                           bool exact) const;
    TSpellSchool m_school;
};

// EGameResource is town.h's enum, seen here through the elaborated
// specifier (the advmgr.h pattern) because every consumer includes
// ai_player.h before town.h.
class type_income_artifact : public type_artifact_effect {
public:
    type_income_artifact(long new_amount, enum EGameResource new_resource);
    virtual long get_value(const hero* owner, bool equipped,
                           bool exact) const;
    long m_amount;
    enum EGameResource m_resource;
};

#endif
