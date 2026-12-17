#ifndef HOMM3_AI_PLAYER_H
#define HOMM3_AI_PLAYER_H

#include "playercount.h"
#include "va.h"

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

// ai_player.cpp:2952, dc 0x3285c.
// The public wrapper consolidates, splits and arranges before DoCombat.
void AI_arrange_army_for_combat(hero* current_hero, const hero* enemy_hero,
                                const armyGroup& enemy);

// E:\gamedcs\ai_player.cpp:3013
void AI_mark_danger_zones(hero* current_hero, long* danger_zones);

long AI_get_value_of_artifact(type_artifact artifact, const hero* owner,
                              bool equipped, bool exact);
void AI_equip_artifacts(hero* our_hero);
void AI_swap_artifacts(hero* source, hero* dest);
long AI_get_equip_value(type_artifact artifact, const hero* our_hero,
                        bool exact);
// This overload values the artifact across a player's heroes. CodeView
// proves the const reference and long player id; retail retains 0x433aa0.
// E:\gamedcs\ai_player.cpp:5684
long AI_get_value_of_artifact(const type_artifact& artifact, long player_id);
long AI_get_ship_cost(const hero* our_hero, type_point point);

// Full DC layout (classes.csv: 152 B, 6 members, 2 statics) and every
// offset is corroborated by a retail reader: reset_magus_hut_value
// (0x429ab0) reads the short at +0 and writes the long at +4, and
// get_total_value (0x42a150) walks the seven doubles from +0x60 with
// `add esi, 8` after biasing `this` by 0x60.

// The two statics carry their DC public names verbatim
// (?attack_computer_bonus@type_AI_player@@1MA at DC seg3 0x26c0,
// ?attack_human_bonus@ at 0x26c4); retail holds the same adjacent pair
// at 0x6604f8 / 0x6604fc, both initialised to 0.5f, and philai.obj's
// set_attack_bonuses(float computer_bonus, float human_bonus) names the
// order. They are DEFINED by philai.cpp, not here.
class type_AI_player {
public:
    // DC ai_player.h:263; inlined into AI_initialize (the team-word store).
    DC_ADDRESS(0x037dec, 0x4)
    DC_LOC(263, 2)  // DC stub
    void init(short new_team) { team = new_team; }

    void calculate_demand();  // 0x428740

    void clear_magus_hut_value();
    void end_turn();  // 0x428dd0

    DC_ADDRESS(0x114bc0, 0x4)
    DC_LOC(268, 2)  // DC stub
    long get_magus_hut_value() const { return magus_hut_value; }
    static float get_attack_bonus(short player);  // 0x428710

protected:
    short team;
    long magus_hut_value;
    long reserved_funds[NUM_RESOURCES];
    long resource_supply[NUM_RESOURCES];
    long resource_demand[NUM_RESOURCES];
    double resource_value[NUM_RESOURCES];

public:
    long get_resource_value(int* const resources) const;

    void buy_creatures(hero* current_hero, town* current_town);  // 0x42ba60
    void buy_mage_guild(hero* current_hero, town* current_town);  // 0x42beb0

    double get_resource_value(enum EGameResource resource) const;
    bool hire_heroes();
    void start_turn();  // 0x4297c0
    void reset_magus_hut_value();  // 0x429ab0
    void trade_resources(const int* cost, long number);

    static void set_attack_bonuses(float computer_bonus,
                                   float human_bonus);

protected:
    bool build_markets(int* supply);
    void calculate_reserve();  // 0x429ad0
    bool can_trade_resources(const int* const cost, int* const supply,
                             std::vector<long>& trade_qty);
    bool check_trade_supply(const int* const cost, long number, int* const supply,
                            std::vector<long>& trade_qty);
    void do_resource_trade(int* supply);
    long get_total_value(long basic_value, int* const cost);  // 0x42a150

    void make_gift(long player_id);  // 0x429110
    // DC LF_ONEMETHOD protected; retail 0x42ae00 (the per-town pricing
    // pass purchase_buildings drives).
    bool purchase_building(bool* prohibited_creatures);
    // Ordinary protected helper; the prohibited-creature array belongs to its body.
    void purchase_buildings();
    DATA(0x006604fc) static float attack_human_bonus;
    DATA(0x006604f8) static float attack_computer_bonus;
};

// DC ai_player.h:273-274: clear the cached value.
DC_ADDRESS(0x037df0, 0x6)
DC_LOC(273, 2)
inline void type_AI_player::clear_magus_hut_value()
{
    magus_hut_value = 0;
}

// DC ai_player.h:278: one resource's value to this player.
DC_ADDRESS(0x037df8, 0xe)
DC_LOC(278, 2)
inline double type_AI_player::get_resource_value(enum EGameResource resource) const
{
    return resource_value[resource];
}

DC_ADDRESS(0x114bc4, 0x14)
DC_LOC(284, 3)
inline void type_AI_player::set_attack_bonuses(float computer_bonus,
                                               float human_bonus)
{
    attack_computer_bonus = computer_bonus;
    attack_human_bonus = human_bonus;
}

// Retail .bss 0x692950, eight adjacent 152-byte AI records. make_gift
// recalculates the recipient's demand through this array before giving
// resources to another computer player. Defined in ai_player.cpp.
DATA(0x00692950)
extern type_AI_player AI_player[kNumPlayers];

// Dreamcast records this exact 12-byte value object, and retail's
// constructor at 0x4286b0 writes the same four fields at 0/4/8/10.
struct type_creature_source {
public:
    VA(0x004286b0, 0x21)  // DC signature/layout + retail stores;
    DC_ADDRESS(0x037e08, 0x16)
    DC_LOC(299, 3)
    type_creature_source(TCreatureType new_type, short* new_amount,
                         bool _is_free)
        : type(new_type), ptr(new_amount), is_free(_is_free)
    {
        number = *new_amount;
    }
    TCreatureType type;
    short* ptr;
    short number;
    bool is_free;
};
SIZE(type_creature_source, 12);

// The DC field roster proves the seven base members and the purchaser's
// four-member tail. Retail adds the byte at +8 (do_purchase writes the
// Angelic-Alliance result there), which moves morale/alignment_count to
// +0xa/+0xc while leaving the 32-byte base extent unchanged. GetAlignments
// proves the ten-byte array at +0xe; the gap after the alliance byte and the
// base's tail are ordinary VC6 alignment and remain implicit.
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
    void update_alignments();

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
    // Evidence: the SoD jumps fit a bool alliance flag in both. Complete
    // keeps the byte: as bool, the callers' byte arguments are normalized
    // and they drop (do_swap: AI_enter_garrison 84.55%, value_of_hiring
    // 96.97%; get_swap_value: value_of_reinforcing 96.39%).
    void do_swap(hero* current_hero, armyGroup* source_army,
                 hero* second_hero,
                 unsigned char newHasAngelicAlliance);
    long get_swap_value(const hero* current_hero,
                        const armyGroup* source_army,
                        const hero* second_hero,
                        unsigned char newHasAngelicAlliance);

    DC_ADDRESS(0x114bd8, 0x4)
    DC_LOC(307, 2)  // DC stub
    long get_army_increase() const { return army_value_increase; }
};
SIZE(type_AI_creature_swapper, 0x20);

class type_AI_creature_purchaser : public type_AI_creature_swapper {
public:
    type_AI_creature_purchaser(long player,
                               generator* current_generator);
    type_AI_creature_purchaser(long player, town* current_town);
    type_AI_creature_purchaser(long player, TCreatureType type,
                               short* amount, bool is_free);
    void set(town* current_town);
    // DC 0x31ffc (ai_player.cpp:2524): the single-candidate overload.
    // No retail out-of-line body (set(town) ends 0x42d418, next row
    // 0x42d420); every caller inlines its clear + one push_back.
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
    // Evidence: the SoD jump fits a bool alliance flag. Complete keeps the
    // byte: as bool, ValueOfGenerator (98.34%) and value_of_recruiting
    // (97.73%) drop.
    long get_purchase_value(const armyGroup* new_army, short new_morale,
                            const armyGroup* new_adjacent_army,
                            const long* const new_funds,
                            unsigned char newHasAngelicAlliance);

    DC_ADDRESS(0x037e20, 0x6)
    DC_LOC(313, 2)
    void set_subtract_mode(bool arg) { subtract_cost_mode = arg; }
};
SIZE(type_AI_creature_purchaser, 0x3c);

void AI_consolidate_army(armyGroup& current_army);
// 0x42d8e0 - do_swap's tail call (0x42c485), also reached from
// buy_creatures (0x42bbae), split_armies (0x42dd47/5b) and 0x431d9d.
void AI_arrange_army(armyGroup& current_army);

// DC fieldlist: 16 B - a public type_point base (LF_BCLASS at +0), then
// value(+4), move_cost(+8), is_nearby(+12), is_critical(+13).
// net_value_of_location (0x42f980) adjusts move_cost and sets is_critical;
// find_all_destinations vectors these records.
struct HeroDestination : public type_point {
public:
    long value;
    long move_cost;
    bool is_nearby;
    bool is_critical;

    // CodeView dc 0x380f0 marks this default constructor compiler-generated
    // (compgenx). The type_point base supplies its implicit construction.
};

int AI_choose_destination(hero* current_hero, long max_distance,
                          HeroDestination& best_point,
                          long& best_raw_value,
                          bool allow_spells,
                          bool explore_mode);

// Retail .bss 0x693718, one byte per TAdventureObjectType, filled by
// type_AI_initializer from the native const_one_use_events table (a
// retail bug there flags indices 0..36 rather than the listed types).
// find_all_destinations tests it for each trigger destination and, when
// set, skips the cell if another friendly hero reaches it more cheaply:
// a one-use object is left to the nearer hero.
DATA(0x00693718)
extern unsigned char g_oneUseFlags[];

// Dreamcast publishes this object-value table by name. Retail's
// AI_value_of_observatory indexes the same dword array with the trigger
// cell's adventure-object type.
DATA(0x006925ac)
extern long AI_event_visibility_values[];

long AI_value_of_observatory(struct type_point origin, long player_id, long range);

// Artifact-effect layout and virtual slot order are shared by the Dreamcast
// roster and the retail get_value bodies.
class type_artifact_effect {
public:
    type_artifact_effect();
    virtual ~type_artifact_effect();
    virtual long get_value(const hero* owner, bool equipped,
                           bool exact) const = 0;
};

// Dreamcast names this table `const_artifact_effects`; retail indexes the
// 144 vector objects directly with a 16-byte stride.
extern std::vector<type_artifact_effect*> const_artifact_effects[kNumArtifacts];

// Complete's 0x63ac7c sentinel stream selects the concrete effect class
// created for each artifact. The numeric order is retail's jump table at
// 0x434530: slots 12..15 are tome, antimagic, antimorale, antiluck.
// The source arm order differs from that numeric order; interchanging them
// makes artifact 83 consume the wrong number of operands. Dreamcast
// corroborates the shared class family, not Complete's effect-id ordering.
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

// The two necromancy effects share a calculation after checking the
// owner's mastery. This base inherits type_combat_artifact::get_value.
//
// SoD's vtable at 0x7b06b4 points to the combat evaluator at 0x464300.
// The protected constructor and get_base_value fit the two original
// jump positions. The helper's spelling and access remain inferred.
class type_base_necromancy_artifact : public type_combat_artifact {
protected:
    type_base_necromancy_artifact(long newBonus);
    long get_base_value(const hero* owner, bool equipped, bool exact) const;
};

class type_necromancy_artifact : public type_base_necromancy_artifact {
public:
    type_necromancy_artifact(long new_bonus);
    virtual long get_value(const hero* owner, bool equipped,
                           bool exact) const;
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
    // The dwelling level (+4) and the weekly growth it adds (+8).
    long m_level;
    long m_bonus;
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
    // The constructor's native _max_level: 3 for Recanter's Cloak (which
    // bars level 3 and up in combat), 0 for the Orb of Inhibition (no
    // spells). get_value only tests it for 0. Not a bonus.
    long m_maxLevel;
};

// Retail's vtable at 0x63b74c identifies the concrete spell-granting
// artifact. Its get_value body reads this SpellID at +4. This also proves
// that the common virtual base is only its vptr; effect data belongs to each
// concrete branch, as in the Dreamcast/NH3API hierarchy.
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
    virtual long get_value(const hero* owner, bool equipped,
                           bool exact) const;
};

class type_statue_of_legion_artifact : public type_artifact_effect {
public:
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

// Retail get_value (0x432d20) prices amount * the owning AI player's
// resource_value[resource] * 3; the DC ctor (0x36ee8) stores the amount
// at +4 and the resource id at +8.
class type_income_artifact : public type_artifact_effect {
public:
    type_income_artifact(long new_amount, enum EGameResource new_resource);
    virtual long get_value(const hero* owner, bool equipped,
                           bool exact) const;
    long m_amount;
    enum EGameResource m_resource;
};

#endif  /* HOMM3_AI_PLAYER_H */
