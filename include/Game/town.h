#ifndef HOMM3_TOWN_H
#define HOMM3_TOWN_H

#include "town_type.h"

#include <bitset>
#include <string>
#include <vector>

#include "armygrp.h"

class TownExtra;

// The town-event building tables contain 41 entries per faction.
enum { TOWN_EVENT_BUILDING_SLOTS = 41 };

// Building ids.
enum type_building_id {
    MAGE_GUILD_ID = 0,
    MAGE_GUILD2_ID = 1,
    MAGE_GUILD3_ID = 2,
    MAGE_GUILD4_ID = 3,
    MAGE_GUILD5_ID = 4,
    TAVERN_ID = 5,
    DOCK_ID = 6,
    CASTLE_FORT_ID = 7,
    CASTLE_CITADEL_ID = 8,
    CASTLE_CASTLE_ID = 9,
    HALL_VILLAGE_ID = 10,
    HALL_TOWN_ID = 11,
    HALL_CITY_ID = 12,
    HALL_CAPITOL_ID = 13,
    MARKETPLACE_ID = 14,
    MARKETPLACE_SILO_ID = 15,
    BLACKSMITH_ID = 16,
    SPECIAL_BUILDING_ID = 17,
    HORDE_ID = 18,
    HORDE_UPG_ID = 19,
    DOCK_WITH_BOAT_ID = 20,
    EXTRA_0_ID = 21,
    EXTRA_1_ID = 22,
    EXTRA_2_ID = 23,
    HORDE_2_ID = 24,
    HORDE_2_UPG_ID = 25,
    HOLY_GRAIL_ID = 26,
    EXTRA_3_ID = 27,
    EXTRA_4_ID = 28,
    EXTRA_5_ID = 29,
    DWELLING_0_ID = 30,
    DWELLING_1_ID = 31,
    DWELLING_2_ID = 32,
    DWELLING_3_ID = 33,
    DWELLING_4_ID = 34,
    DWELLING_5_ID = 35,
    DWELLING_6_ID = 36,
    DWELLING_0_UPG_ID = 37,
    DWELLING_1_UPG_ID = 38,
    DWELLING_2_UPG_ID = 39,
    DWELLING_3_UPG_ID = 40,
    DWELLING_4_UPG_ID = 41,
    DWELLING_5_UPG_ID = 42,
    DWELLING_6_UPG_ID = 43,
    MAX_BUILDING_TYPE = 44,
    const_village_hall = 10,
    const_town_hall = 11,
    const_city_hall = 12,
    const_capitol_hall = 13,
    const_fort = 7,
    const_citadel = 8,
    const_castle = 9,
    const_tavern = 5,
    const_blacksmith = 16,
    const_market = 14,
    const_resource_silo = 15,
    const_mage_guild_1 = 0,
    const_mage_guild_2 = 1,
    const_mage_guild_3 = 2,
    const_mage_guild_4 = 3,
    const_mage_guild_5 = 4,
    const_shipyard = 6,
    LIGHTHOUSE_ID = 17,
    STABLES_ID = 21,
    TAVERN_UPG_ID = 22,
    const_colossus = 26,
    const_lighthouse = 17,
    const_brotherhood_of_the_sword = 22,
    const_horse_stable = 21,
    const_pikeman_generator = 30,
    const_halberdier_generator = 37,
    const_light_crossbowman_generator = 31,
    const_heavy_crossbowman_generator = 38,
    const_griffin_generator = 32,
    const_royal_griffin_generator = 39,
    const_griffin_horde = 18,
    const_royal_griffin_horde = 19,
    const_swordsman_generator = 33,
    const_crusader_generator = 40,
    const_monk_generator = 34,
    const_zealot_generator = 41,
    const_cavalier_generator = 35,
    const_champion_generator = 42,
    const_angel_generator = 36,
    const_archangel_generator = 43,
    const_storytelling_flora = 26,
    const_mystic_garden = 17,
    const_rainbow = 21,
    const_treasury = 22,
    const_house_1 = 23,
    const_house_2 = 27,
    const_house_3 = 28,
    const_house_4 = 29,
    const_centaur_generator = 30,
    const_elite_centaur_generator = 37,
    const_dwarf_generator = 31,
    const_battle_dwarf_generator = 38,
    const_dwarf_horde = 18,
    const_battle_dwarf_horde = 19,
    const_wood_elf_generator = 32,
    const_grand_elf_generator = 39,
    const_pegasus_generator = 33,
    const_silver_pegasus_generator = 40,
    const_treefolk_generator = 34,
    const_briar_treefolk_generator = 41,
    const_treefolk_horde = 24,
    const_briar_treefolk_horde = 25,
    const_unicorn_generator = 35,
    const_war_unicorn_generator = 42,
    const_green_dragon_generator = 36,
    const_gold_dragon_generator = 43,
    ARTIFACT_MERCHANTS_ID = 17,
    WATCHTOWER_ID = 21,
    LIBRARY_ID = 22,
    WALL_OF_GLYPHIC_KNOWLEDGE_ID = 23,
    const_skyship = 26,
    const_artifact_merchants = 17,
    const_library = 22,
    const_watchtower = 21,
    const_wall_of_glyphic_knowledge = 23,
    const_apprentice_gremlin_generator = 30,
    const_master_gremlin_generator = 37,
    const_stone_gargoyle_generator = 31,
    const_obsidian_gargoyle_generator = 38,
    const_gargoyle_horde = 18,
    const_obsidian_gargoyle_horde = 19,
    const_stone_golem_generator = 32,
    const_iron_golem_generator = 39,
    const_mage_generator = 33,
    const_archmage_generator = 40,
    const_genie_generator = 34,
    const_caliph_generator = 41,
    const_naga_sentinel_generator = 35,
    const_naga_guardian_generator = 42,
    const_lesser_titan_generator = 36,
    const_greater_titan_generator = 43,
    BRIMSTONE_STORMCLOUDS_ID = 21,
    CASTLE_GATE_ID = 22,
    ORDER_OF_PAIN_ID = 23,
    const_eternal_effigy = 26,
    const_brimstone_stormclouds = 21,
    const_castle_gate = 22,
    const_order_of_pain = 23,
    const_imp_generator = 30,
    const_familiar_generator = 37,
    const_imp_horde = 18,
    const_familiar_horde = 19,
    const_gog_generator = 31,
    const_magog_generator = 38,
    const_hellhound_generator = 32,
    const_cerberus_generator = 39,
    const_hellhound_horde = 24,
    const_cerberus_horde = 25,
    const_single_horned_demon_generator = 33,
    const_dual_horned_demon_generator = 40,
    const_pit_fiend_generator = 34,
    const_pit_foe_generator = 41,
    const_efreet_generator = 35,
    const_efreet_sultan_generator = 42,
    const_devil_generator = 36,
    const_arch_devil_generator = 43,
    const_king_of_terror = 26,
    const_shroud_generator = 17,
    const_necromancy_amplifier = 21,
    const_skeleton_transformer = 22,
    const_skeleton_generator = 30,
    const_skeleton_warrior_generator = 37,
    const_skeleton_horde = 18,
    const_skeleton_warrior_horde = 19,
    const_zombie_generator = 31,
    const_zombie_lord_generator = 38,
    const_wight_generator = 32,
    const_wraith_generator = 39,
    const_vampire_generator = 33,
    const_nosferatu_generator = 40,
    const_lich_generator = 34,
    const_power_lich_generator = 41,
    const_black_knight_generator = 35,
    const_black_lord_generator = 42,
    const_bone_dragon_generator = 36,
    const_ghost_dragon_generator = 43,
    const_river_of_blood = 26,
    const_mana_vortex = 21,
    const_portal_of_summoning = 22,
    const_academy_of_battle_scholars = 23,
    const_troglodyte_generator = 30,
    const_infernal_troglodyte_generator = 37,
    const_troglodyte_horde = 18,
    const_infernal_troglodyte_horde = 19,
    const_harpy_generator = 31,
    const_harpy_hag_generator = 38,
    const_beholder_generator = 32,
    const_evil_eye_generator = 39,
    const_medusa_generator = 33,
    const_medusa_queen_generator = 40,
    const_minotaur_generator = 34,
    const_minotaur_king_generator = 41,
    const_manticore_generator = 35,
    const_scorpicore_generator = 42,
    const_red_dragon_generator = 36,
    const_black_dragon_generator = 43,
    const_weapon_array = 26,
    const_escape_tunnel = 17,
    const_freelancers_guild = 21,
    const_ballista_works = 22,
    const_hall_of_valhalla = 23,
    const_goblin_generator = 30,
    const_hobgoblin_generator = 37,
    const_goblin_horde = 18,
    const_hobgoblin_horde = 19,
    const_goblin_wolf_rider_generator = 31,
    const_hobgoblin_wolf_rider_generator = 38,
    const_orc_generator = 32,
    const_orc_chieftan_generator = 39,
    const_ogre_generator = 33,
    const_ogre_mage_generator = 40,
    const_roc_generator = 34,
    const_thunderbird_generator = 41,
    const_cyclops_generator = 35,
    const_cyclops_lord_generator = 42,
    const_young_behemoth_generator = 36,
    const_ancient_behemoth_generator = 43,
    DEFENSE_CAGE_ID = 17,
    SIEGE_DEFENSE_ID = 21,
    SIEGE_ATTACK_ID = 22,
    const_carnivorous_plant = 26,
    const_blood_obelisk = 21,
    const_glyphs_of_fear = 22,
    const_defense_cage = 17,
    const_gnoll_generator = 30,
    const_gnoll_marauder_generator = 37,
    const_gnoll_horde = 18,
    const_gnoll_marauder_horde = 19,
    const_primitive_lizardman_generator = 31,
    const_advanced_lizardman_generator = 38,
    const_dragonfly_generator = 32,
    const_fire_dragonfly_generator = 39,
    const_basilisk_generator = 33,
    const_greater_basilisk_generator = 40,
    const_copper_gorgon_generator = 34,
    const_bronze_gorgon_generator = 41,
    const_wyvern_generator = 35,
    const_wyvern_monarch_generator = 42,
    const_hydra_generator = 36,
    const_chaos_hydra_generator = 43
};

enum EGameResource {
    const_no_resource = -1,
    WOOD = 0,
    MERCURY = 1,
    ORE = 2,
    SULFUR = 3,
    CRYSTAL = 4,
    GEMS = 5,
    GOLD = 6,
    ABANDONED = 7,
    RES_ARTIFACT = 8,
    RES_SPELL = 9,
    RES_COLOR = 10,
    RES_GOOD_LUCK = 11,
    RES_NEUTRAL_LUCK = 12,
    RES_BAD_LUCK = 13,
    RES_GOOD_MORALE = 14,
    RES_NEUTRAL_MORALE = 15,
    RES_BAD_MORALE = 16,
    RES_EXPERIENCE = 17,
    RES_HERO = 18,
    RES_ARTIFACT_W_TEXT = 19,
    RES_SECONDARY_SKILL = 20,
    RES_MONSTER = 21,
    RES_BUILDING_TT_0 = 22,
    RES_BUILDING_TT_1 = 23,
    RES_BUILDING_TT_2 = 24,
    RES_BUILDING_TT_3 = 25,
    RES_BUILDING_TT_4 = 26,
    RES_BUILDING_TT_5 = 27,
    RES_BUILDING_TT_6 = 28,
    RES_BUILDING_TT_7 = 29,
    RES_BUILDING_TT_8 = 30,
    RES_PRIMARY_SKILL_ATTACK = 31,
    RES_PRIMARY_SKILL_DEFENSE = 32,
    RES_PRIMARY_SKILL_POWER = 33,
    RES_PRIMARY_SKILL_KNOWLEDGE = 34,
    RES_MANA = 35,
    RES_SMALL_GOLD = 36
};

extern const char* townBuildingSpriteNames[kNumTownTypes];

// Exactly two dwords. make_gift's vector advances by eight bytes and
// writes the resource id followed by the displayed quantity before
// inserting an entry.
struct type_dialog_resource {
public:
    int resource;
    // long. show_creature_rewards splits the packed count|creature
    // dword with HIWORD/LOWORD.
    long qualifier;
};

struct type_horde_effect {
public:
    TCreatureType creature;
    short bonus;
    short dwelling;
};

// Head model. sizeof(town) == 360 from BOTH ends - exactly 0x168.
class TTownEvent;

extern __int64 bitNumber[];

class town {
public:
    enum { TOWN_DOCK_SITE_NONE = 0xff };
    // Index of this town in gpGame->towns (byte, sign-extended).
    signed char id;
    // Owning player, -1 when unowned (Deallocate stores -1 here).
    signed char playerOwner;
    // can_build's first gate: nonzero in gpGame->towns[id] refuses every
    // build.
    unsigned char builtThisTurn;
    unsigned char threatening_heroes;
    // Faction id (armyGroup::GetLuck gates the Fountain of Fortune on
    // type == 1, Rampart).
    signed char townType;
    // +5..+7, the town's map cell. can_take_town widens all three with
    // movzx from these bytes and packs them into a type_point (x
    // &0x3ff, y &0x3ff, z &0xf) before asking game::get_cell for the
    // tile.
    unsigned char mapX;
    unsigned char mapY;
    unsigned char mapZ;
    // The shipyard's boat square. TOWN_DOCK_SITE_NONE (0xff) in boatX is
    // the "no dock square" sentinel the CanBuildDock family tests.
    unsigned char boatX;
    unsigned char boatY;
    int garrisonHero;
    // The hero on the town's map tile, -1 for none. HasGarrison
    // short-circuits to "defended" on this one alone.
    int occupyingHero;
    // Mage guild level.
    signed char mageLevel;
    short population[14];
    signed char bIsGrouped;
    unsigned char ManaVortexFull;
    unsigned char pond_amount;
    int pond_resource;
    TCreatureType summoningType;
    short summoningPopulation;
    SpellID townSpells[5][6];
    signed char maxTownSpellAvailable[5];
    std::string cName;
    // The spells this town's mage guild may never offer, copied from the
    // map's TownExtra::SpellDisabledMask; the guild roll skips these and
    // the game-wide disabled spells.
    std::bitset<kNumSpells> SpellDisabledMask;

    void ApplySpecialBuildingEffect(hero* townHero);
    bool CanBuildDock() const;

    __int64 get_building_mask() const { return full_building_mask; }
    long get_castle_growth_bonus(TCreatureType creature) const;

    // set_bonus_display calls this header helper.
    long get_generator_bonus(long dwelling) const { return generator_bonus[dwelling]; }
    short get_gold_income(bool include_silo) const;
    type_building_id get_horde(long dwelling) const;
    long get_horde_bonus(long dwelling) const;

protected:
    // The town's own troops.

    armyGroup town_army;

    long generator_bonus[14];

    __int64 populationMask;
    __int64 full_building_mask;
    __int64 legal_buildings;

public:
    long getAssembledLegionBonus(long dwelling) const;
    town();
    // Native can_ever_build used an older short.
    bool can_build(short building_id) const;
    bool can_ever_build(int building_id) const;
    void change_generator_bonus(TCreatureType creature, long change);
    // Installs the requested building and returns the resulting ID.
    type_building_id create_building(type_building_id building);
    bool buy_building(type_building_id building);
    void destroy_extra_capitol();
    void get_build_cost(type_building_id building, int* resources) const;
    short get_build_cost(type_building_id building, EGameResource* types,
                         int* amounts) const;
    int* get_build_cost_array(type_building_id building) const;
    __int64 get_buildable_mask() const;
    // Weekly base, castle, artifact, horde, generator, and Grail growth
    // for one dwelling slot.
    short get_growth_rate(short dwelling) const;
    type_horde_effect* get_horde_effect(type_building_id building) const;
    // Per-tier artifact growth contributed by the two heroes associated
    // with this town.
    long get_legion_bonus(long dwelling) const;

    // Line 312 calls the three-short type_point constructor with mapX/Y/Z
    // and returns the value through the hidden UDT-result buffer.
    type_point get_location() const
    {
        return type_point(mapX, mapY, mapZ);
    }
    int* get_silo_income() const;
    void give_event_reward(const TTownEvent& thisEvent);
    void increase_population(TCreatureType bonus_creature,
                             TCreatureType alternate_bonus, long bonus_amount);
    void initialize(const TownExtra* town_setup);
    bool is_disabled(type_building_id building) const;
    bool is_legal_building(type_building_id building) const;
    void set_legal_buildings(__int64 disabled_buildings);

    void set_mask(__int64 new_mask);
    void set_spells_available();
    void update_full_building_mask();
    // Keeps the dock-with-boat pseudo-building synchronized with the
    // object occupying the town's dock square.
    void update_shipyard();
    int HasGarrison();
    type_building_id BuildBuilding(int buildingId, bool SetBuiltFlag,
                                   bool apply_special_effect);
    void CalcNumLevelArchers(int* numArchers, int* archerLevel);

    // Its scope depths are those of an unbraced arm. One conditional return
    // (54) lowers five exact callers there. In the seven units built for the
    // rest (townmgr, castle, bottomviewsubwindow, ai_player, hero, town,
    // philai): an if/else pair (64) and the AND operands swapped in either or
    // both arms move nothing; a local for the bit or for the mask and `0 !=
    // (...)` lower between nine and sixty exact callers.
    bool HasBuilding(int buildingId, bool check_included) const
    {
        if (check_included) {
            return (full_building_mask & bitNumber[buildingId]) != 0;
        }
        return (populationMask & bitNumber[buildingId]) != 0;
    }

    bool IsCastle() const;
    bool IsCapitol() const;
    void SetSummoningGenerator();
    int GetPortraitFrame(bool is_small) const;
    int load(TAbstractFile* infile, int saveVersion);
    // game::Save's town-pool loop is its only consumer.
    int save(TAbstractFile* outfile);
    // Charges and places one of the player's tavern offers.
    void hire(hero* new_hero, long player_id);
    // CreateTownHeroes closes each starting town with
    // `GiveSpells(NULL)` right after PlaceInMap; hire needs its direct
    // town-spell handoff, and advManager::TownEvent closes every
    // successful visit with it.
    void GiveSpells(hero* forceHero) const;
    // DoAdvCommand's two town arms call it, one on
    // gpGame->GetTown(currTownId) and one on the town the current hero
    // obscures. Enters the shared town manager and restores the visiting
    // hero as the adventure-map context on return.
    void View(int bAlreadyFaded);
    // Exchanges the garrison and visiting heroes.
    void SwapHeroes();
    // Rolls and publishes the five Mage Guild spell rows.
    void initialize_spells(const TownExtra* townSetup);
    static __int64 included_buildings[kNumTownTypes][MAX_BUILDING_TYPE];
    const class armyGroup& get_army() const;
    class armyGroup& get_army();
    void Deallocate();
    void PlaceInMap(int hero_id, long player_id, bool reset_flags);
    static void initialize_hordes();
    static bool InitializeBuildingCostsTables();
    const char* GetTypeName() const;
    TTerrainType GetNativeTerrain() const;
    // The garrisoned hero steps out onto the town tile.
    void remove_garrison_hero();
    static int UpgradedDwellingID(int id);

protected:
    static type_horde_effect const_horde_effects[kNumTownTypes][4];
    static int DwellingCosts[kNumTownTypes][14][NUM_RESOURCES];
    static int NeutralBuildingCosts[SPECIAL_BUILDING_ID][NUM_RESOURCES];
    static int SpecialBuildingCosts[kNumTownTypes][9][NUM_RESOURCES];
};

inline void town::set_mask(__int64 new_mask)
{
    populationMask = new_mask;
    update_full_building_mask();
}

inline bool town::IsCastle() const
{
    return HasBuilding(CASTLE_FORT_ID, false)
        || HasBuilding(CASTLE_CITADEL_ID, false)
        || HasBuilding(CASTLE_CASTLE_ID, false);
}

inline bool town::IsCapitol() const
{
    return HasBuilding(HALL_CAPITOL_ID, false);
}

extern const char* gTownSizeNames[4];

enum ETownConstants {
    // The "no dock site" sentinel CanBuildDock tests for.
    TOWN_DOCK_SITE_NONE = 0xff,
    // The town-type count is TTownType's kNumTownTypes and the building
    // row width type_building_id's MAX_BUILDING_TYPE. This second name of
    // the count stays only for tools/homm3-rmg-data, which exports it to
    // the Rust generator by name; the sources spell kNumTownTypes.
    TOWN_TYPE_COUNT = kNumTownTypes,
    // Restoration of Erathia has the first eight; Conflux came later.
    TOWN_TYPE_ROE_COUNT = TOWN_CONFLUX,
    // The four horde columns of a const_horde_effects row - also the
    // length of gHordeBuildings, which get_horde_effect scans.
    TOWN_HORDE_SLOTS = 4,
    // Base and upgraded dwelling slots per town - the width of a
    // DwellingCosts row and of a gTownDwellingCreatures row, and the
    // +7 UpgradedDwellingID adds.
    TOWN_DWELLING_COUNT = 7,
    // Both halves together - the row width of gTownDwellingCreatures
    // (initialize_hordes steps its creature base by 14 per town) and
    // the extent of town::generatorBonus (change_generator_bonus scans
    // 0..13 and stops at 14).
    TOWN_DWELLING_SLOTS = 2 * TOWN_DWELLING_COUNT
};

// The h3m editor's 41-slot building column order, one row per town type:
// row content maps the map-format event building index to this faction's
// engine type_building_id (row 0 opens 11,12,13,7,8,9,5,16,... - town
// hall, city hall, capitol, fort, citadel, castle, tavern, blacksmith).
// give_event_reward translates TTownEvent::BuildBuildings through it, and
// the campaign building bonus remaps its building index through it when
// the town is set.
extern int g_eventBuildingIds[kNumTownTypes][TOWN_EVENT_BUILDING_SLOTS];

// Per-town-type legal-building rollup create_requirement_masks
// accumulates, owned by global.cpp.
extern __int64 gTownEligibleBuildMask[kNumTownTypes];

// Transitive building-requirement masks, one 44-slot row per town type, owned
// by global.cpp.
extern __int64 gHierarchyMask[kNumTownTypes][MAX_BUILDING_TYPE];

// One-based dwelling tier used by the artifact-growth helper. Tier one
// has no corresponding growth artifact, so only the switch's populated
// domain is named here.
enum ETownDwellingTier {
    TOWN_DWELLING_TIER_2 = 2,
    TOWN_DWELLING_TIER_3 = 3,
    TOWN_DWELLING_TIER_4 = 4,
    TOWN_DWELLING_TIER_5 = 5,
    TOWN_DWELLING_TIER_6 = 6
};

// Nine 7-int rows (one per town type) that get_silo_income hands out
// whole and get_gold_income reads the GOLD column of. The bytes are the
// Resource Silo's weekly yield - wood+ore for
// Castle/Necropolis/Stronghold/Fortress, mercury for Inferno/Conflux,
// crystal for Rampart, gems for Tower, sulfur for Dungeon - and the
// gold column is zero in every row.
extern int g_siloIncome[kNumTownTypes][NUM_RESOURCES];

extern TCreatureType gDwellingType[kNumTownTypes][TOWN_DWELLING_SLOTS];

// Ordinary spell counts for guild levels one through five.
// initialize_spells generates one extra candidate per row so Tower's
// Library can expose it.
extern signed char gSpellLimits[5];

extern const type_building_id g_hordeBuildings[TOWN_HORDE_SLOTS];

#endif
