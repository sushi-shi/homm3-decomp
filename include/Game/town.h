#ifndef HOMM3_TOWN_H
#define HOMM3_TOWN_H

#include "fixed_ints.h"
#include "town_type.h"

#include <bitset>
#include <string>
#include <vector>

#include "armygrp.h"
#include "heroid.h"
#include "maptext.h"

struct TownExtra;

// This is an index into townPool, independent of the town's faction.
#define NO_TOWN_ID (-1)

#define MAGE_GUILD_COLUMNS 6

// Building ids are also bit positions in the town's building masks.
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
    // Common and faction-specific names for the same building slots.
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

// Conflux uses the first extra building slot for its Magic University.
#define MAGIC_UNIVERSITY_ID EXTRA_0_ID
#define SPELLBOOK_GOLD_COST 500

extern const char* townBuildingSpriteNames[kNumTownTypes];

struct type_dialog_resource {
public:
    enum { RESOURCE_LOSS_OFFSET = 100000 };

    EGameResource resource;
    // A creature reward packs the count and creature id into one long.
    // For wood through gold and RES_SMALL_GOLD, q is the qualifier.
    //
    //     qualifier    < -100000  | -100000 .. -1 |   0    | > 0
    //     display      q + 100000 |    -q/day     |  icon  |  q
    //                     loss    |    income     |  only  | gain
    i32 qualifier;
};

struct type_horde_effect {
public:
    TCreatureType creature;
    i16 bonus;
    i16 dwelling;
};

class TTownEvent;

// One entry for each bit in a building mask.
extern i64 bitNumber[64];

class town {
public:
    enum { TOWN_DOCK_SITE_NONE = 0xff };
    // Index in gpGame->townPool.
    i8 id;
    // -1 for an unowned town.
    i8 playerOwner;
    u8 builtThisTurn;
    u8 threatening_heroes;
    i8 townType;           // Faction stored as one byte in saves.
    u8 mapX;
    u8 mapY;
    u8 mapZ;
    // A boatX of 0xff means the shipyard has no dock square.
    u8 boatX;
    u8 boatY;
    THeroID garrisonHero;
    // A visiting hero can defend the town even without a garrison.
    THeroID occupyingHero;
    i8 mageLevel;
    i16 population[TOWN_DWELLING_SLOTS];
    i8 bIsGrouped;
    bool ManaVortexFull;
    u8 pond_amount;
    EGameResource pond_resource;
    // Portal of Summoning.
    TCreatureType summoningType;
    i16 summoningPopulation;
    // Each level has room for one extra spell from the Tower library.
    SpellID townSpells[MAGE_GUILD_LEVELS][MAGE_GUILD_COLUMNS];
    i8 maxTownSpellAvailable[MAGE_GUILD_LEVELS];
    MapText cName;
    // The map can disable individual spells at this town's guild.
    std::bitset<kNumSpells> SpellDisabledMask;

    static i64 included_buildings[kNumTownTypes][MAX_BUILDING_TYPE];

    i32 load(TAbstractFile* infile, i32 saveVersion);
    i32 save(TAbstractFile* outfile);
    town();

    void ApplySpecialBuildingEffect(hero* townHero);
    bool CanBuildDock() const;
    bool can_build(i16 building_id) const;
    bool can_ever_build(type_building_id building_id) const;
    void change_generator_bonus(TCreatureType creature, i32 change);
    type_building_id create_building(type_building_id building);
    bool buy_building(type_building_id building);
    void finishBuildingPurchase(type_building_id building);
    void destroy_extra_capitol();
    void get_build_cost(type_building_id building, i32 resources[]) const;
    i16 get_build_cost(type_building_id building, EGameResource types[],
                       i32 amounts[]) const;
    i32* get_build_cost_array(type_building_id building) const;
    i64 get_buildable_mask() const;
    i64 get_building_mask() const;
    i32 get_castle_growth_bonus(TCreatureType creature) const;
    i32 get_generator_bonus(i32 dwelling) const;
    i32 baseGoldIncome() const;
    i32 get_gold_income(bool include_silo) const;
    i16 get_growth_rate(i16 dwelling) const;
    // The same without what the rules add.
    i16 baseGrowth(i16 dwelling) const;
    type_building_id get_horde(i32 dwelling) const;
    i32 get_horde_bonus(i32 dwelling) const;
    type_horde_effect* get_horde_effect(type_building_id building) const;
    i32 get_legion_bonus(i32 dwelling) const;
    i32 get_statue_of_legion_bonus(i32 dwelling) const;
    type_point get_location() const;
    const class armyGroup& get_army() const;
    class armyGroup& get_army();
    class armyGroup& defenders();
    // The troops of the town itself, also while a hero defends it.
    class armyGroup& ownTroops() { return town_army; }
    i32* get_silo_income() const;
    void give_event_reward(const TTownEvent& thisEvent);
    void hire(hero* new_hero, i32 player_id);
    void increase_population(TCreatureType bonus_creature,
                             TCreatureType alternate_bonus, i32 bonus_amount);
    void initialize(const TownExtra* town_setup);
    void initialize_spells(const TownExtra* townSetup);
    bool is_disabled(type_building_id building) const;
    bool is_legal_building(type_building_id building) const;
    void allow_building(type_building_id building) { legal_buildings |= i64(1) << building; }
    // Put a building up, or take it away, with nothing else that belongs to it.
    void raise(type_building_id building) { create_building(building); update_full_building_mask(); }
    void demolish(type_building_id building)
    {
        populationMask &= ~(i64(1) << building);
        full_building_mask &= ~(i64(1) << building);
    }
    // The bit alone, without what belongs to the building.
    void mark(type_building_id building)
    {
        populationMask |= i64(1) << building;
        full_building_mask |= i64(1) << building;
    }
    void clearBuildings() { populationMask = full_building_mask = 0; }
    void permit(i64 kept, i64 added) { legal_buildings = (legal_buildings & kept) | added; }
    void set_legal_buildings(i64 disabled_buildings);
    void set_mask(i64 new_mask);
    void set_spells_available();
    void update_full_building_mask();
    // Synchronize the shipyard display with the boat on the dock square.
    void update_shipyard();

    i32 HasGarrison();
    void Deallocate();
    void GiveSpells(hero* forceHero) const;
    void View(i32 bAlreadyFaded);
    type_building_id BuildBuilding(i32 buildingId, bool SetBuiltFlag,
                                   bool apply_special_effect);
    void CalcNumLevelArchers(i32* numArchers, i32* archerLevel);
    void PlaceInMap(THeroID hero_id, i32 player_id, bool reset_flags);
    // An upgrade can include the effects of another building.
    bool HasBuilding(i32 buildingId, bool check_included) const;
    bool IsCastle() const;
    bool IsCapitol() const;
    static void initialize_hordes();
    static bool InitializeBuildingCostsTables();
    // The name on the screen. cName holds the map's bytes.
    const char* get_name() const;
    const char* GetTypeName() const;
    TTownType GetTownType() const { return TTownType(townType); }
    TTerrainType GetNativeTerrain() const;
    void remove_garrison_hero();
    void SwapHeroes();
    void SetSummoningGenerator();
    // The two frames of the small portraits (itpa.def) before those of the
    // towns: an empty row of a list and the mark round the selected town.
    enum EPortraitFrame {
        EMPTY_TOWN_FRAME = 0,
        SELECTED_TOWN_FRAME = 1
    };
    i32 GetPortraitFrame(bool is_small) const;
    static type_building_id UpgradedDwellingID(type_building_id id);

protected:
    armyGroup town_army;
    i32 generator_bonus[TOWN_DWELLING_SLOTS];
    // Built structures, built plus included structures, and permitted structures.
    i64 populationMask;
    i64 full_building_mask;
    i64 legal_buildings;

    // Two horde buildings and their upgrades per faction.
    enum { TOWN_HORDE_SLOTS = 4 };

    static type_horde_effect const_horde_effects[kNumTownTypes][TOWN_HORDE_SLOTS];
    static i32 DwellingCosts[kNumTownTypes][TOWN_DWELLING_SLOTS][NUM_RESOURCES];
    static i32 NeutralBuildingCosts[SPECIAL_BUILDING_ID][NUM_RESOURCES];

    // BUILDING.TXT gives each faction nine special cost rows.
    enum { TOWN_SPECIAL_BUILDING_COST_ROWS = 9 };
    static i32 SpecialBuildingCosts[kNumTownTypes][TOWN_SPECIAL_BUILDING_COST_ROWS][NUM_RESOURCES];
};

inline i64 town::get_building_mask() const { return full_building_mask; }

inline i32 town::get_generator_bonus(i32 dwelling) const { return generator_bonus[dwelling]; }

inline type_point town::get_location() const
{
    return type_point(mapX, mapY, mapZ);
}

inline bool town::HasBuilding(i32 buildingId, bool check_included) const
{
    if (check_included)
        return (full_building_mask & bitNumber[buildingId]) != 0;
    return (populationMask & bitNumber[buildingId]) != 0;
}

inline void town::set_mask(i64 new_mask)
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

extern const char* gTownSizeNames[HALL_FRAME_COUNT];
extern const char* gTownNames[kNumTownTypes][TOWN_NAMES_PER_FACTION];

enum { TOWN_EVENT_BUILDING_SLOTS = 41 };

// Convert the map editor's event building numbers to the ids for a faction.
extern i32 g_eventBuildingIds[kNumTownTypes][TOWN_EVENT_BUILDING_SLOTS];

// Buildings available to each faction.
extern i64 gTownEligibleBuildMask[kNumTownTypes];

// Each mask includes indirect prerequisites.
extern i64 gHierarchyMask[kNumTownTypes][MAX_BUILDING_TYPE];

// Each piece of the Statue of Legion affects one of these dwelling tiers.
enum ETownDwellingTier {
    TOWN_DWELLING_TIER_2 = 2,
    TOWN_DWELLING_TIER_3 = 3,
    TOWN_DWELLING_TIER_4 = 4,
    TOWN_DWELLING_TIER_5 = 5,
    TOWN_DWELLING_TIER_6 = 6
};

// Daily income from a Resource Silo.
extern i32 g_siloIncome[kNumTownTypes][NUM_RESOURCES];

extern TCreatureType gDwellingType[kNumTownTypes][TOWN_DWELLING_SLOTS];

// Normal spell counts for mage guild levels one through five.
extern i8 gSpellLimits[MAGE_GUILD_LEVELS];

#endif
