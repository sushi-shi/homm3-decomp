#include "va.h"

#include "initialize.h"

#include "terrain.h"
#include "town.h"

// Building lists use the same format for prerequisites and upgrades.
// Start a row with a building ID, end its list of related buildings
// with -1, then begin the next row. A final -100 ends the table.
//
//   Castle town, direct requirements
//   [13, 12, 9, -1]       Capitol
//                            +---- City Hall (12)
//                            +---- Castle (9)
//
//   Upgrades count as their predecessors
//   [13, 12, -1]           Capitol (13)
//                            +---- City Hall (12)
//                                    +---- Town Hall (11)
//                                            +---- Village Hall (10)
//
// The builder copies previously computed masks, so a prerequisite
// must appear before the building that needs it.
//
// Evidence: Dreamcast type_building_id (0x1c8d) supplies general slots
// and aliases for eight towns. Which equivalent name appeared in each
// row is uncertain. Windows adds the Conflux.
DATA(0x0063ec80)
static const int g_castleBuildingRequirements[] = {
    const_mage_guild_1, -1,
    const_mage_guild_2, const_mage_guild_1, -1,
    const_mage_guild_3, const_mage_guild_2, -1,
    const_mage_guild_4, const_mage_guild_3, -1,
    const_shipyard, -1,
    const_tavern, -1,
    const_brotherhood_of_the_sword, const_tavern, -1,
    const_market, -1,
    const_resource_silo, const_market, -1,
    const_blacksmith, -1,
    const_lighthouse, const_shipyard, -1,
    const_fort, -1,
    const_citadel, const_fort, -1,
    const_castle, const_citadel, -1,
    const_town_hall, const_tavern, -1,
    const_city_hall, const_town_hall, const_blacksmith, const_mage_guild_1, const_market, -1,
    const_capitol_hall, const_city_hall, const_castle, -1,
    const_pikeman_generator, const_fort, -1,
    const_halberdier_generator, const_pikeman_generator, -1,
    const_light_crossbowman_generator, const_pikeman_generator, -1,
    const_heavy_crossbowman_generator, const_light_crossbowman_generator, -1,
    const_swordsman_generator, const_pikeman_generator, const_blacksmith, -1,
    const_crusader_generator, const_swordsman_generator, -1,
    const_griffin_generator, const_swordsman_generator, -1,
    const_griffin_horde, const_griffin_generator, -1,
    const_royal_griffin_generator, const_griffin_generator, -1,
    const_royal_griffin_horde, const_royal_griffin_generator, -1,
    const_horse_stable, const_swordsman_generator, -1,
    const_cavalier_generator, const_horse_stable, -1,
    const_champion_generator, const_cavalier_generator, -1,
    const_monk_generator, const_swordsman_generator, const_mage_guild_1, -1,
    const_zealot_generator, const_monk_generator, -1,
    const_angel_generator, const_monk_generator, -1,
    const_archangel_generator, const_angel_generator, -1,
    const_colossus, -1,
    -100,
};

DATA(0x0063ee24)
static const int g_rampartBuildingRequirements[] = {
    const_fort, -1,
    const_citadel, const_fort, -1,
    const_castle, const_citadel, -1,
    const_tavern, -1,
    const_blacksmith, -1,
    const_market, -1,
    const_resource_silo, const_market, -1,
    const_mage_guild_1, -1,
    const_mage_guild_2, const_mage_guild_1, -1,
    const_mage_guild_3, const_mage_guild_2, -1,
    const_mage_guild_4, const_mage_guild_3, -1,
    const_mage_guild_5, const_mage_guild_4, -1,
    const_mystic_garden, -1,
    const_rainbow, const_mystic_garden, -1,
    const_town_hall, const_tavern, -1,
    const_city_hall, const_town_hall, const_mage_guild_1, const_blacksmith, const_market, -1,
    const_capitol_hall, const_city_hall, const_castle, -1,
    const_centaur_generator, const_fort, -1,
    const_elite_centaur_generator, const_centaur_generator, -1,
    const_dwarf_generator, const_centaur_generator, -1,
    const_dwarf_horde, const_dwarf_generator, -1,
    const_treasury, const_dwarf_horde, -1,
    const_battle_dwarf_generator, const_dwarf_generator, -1,
    const_battle_dwarf_horde, const_battle_dwarf_generator, -1,
    const_wood_elf_generator, const_centaur_generator, -1,
    const_grand_elf_generator, const_wood_elf_generator, -1,
    const_treefolk_generator, const_wood_elf_generator, -1,
    const_treefolk_horde, const_treefolk_generator, -1,
    const_briar_treefolk_generator, const_treefolk_generator, -1,
    const_briar_treefolk_horde, const_briar_treefolk_generator, -1,
    const_pegasus_generator, const_wood_elf_generator, -1,
    const_silver_pegasus_generator, const_pegasus_generator, -1,
    const_unicorn_generator, const_pegasus_generator, const_treefolk_generator, -1,
    const_war_unicorn_generator, const_unicorn_generator, -1,
    const_green_dragon_generator, const_unicorn_generator, const_mage_guild_2, -1,
    const_gold_dragon_generator, const_green_dragon_generator, const_mage_guild_3, -1,
    const_storytelling_flora, -1,
    -100,
};

DATA(0x0063efe4)
static const int g_towerBuildingRequirements[] = {
    const_fort, -1,
    const_watchtower, const_fort, -1,
    const_citadel, const_fort, -1,
    const_castle, const_citadel, -1,
    const_mage_guild_1, -1,
    const_library, const_mage_guild_1, -1,
    const_wall_of_glyphic_knowledge, const_mage_guild_1, -1,
    const_mage_guild_2, const_mage_guild_1, -1,
    const_mage_guild_3, const_mage_guild_2, -1,
    const_mage_guild_4, const_mage_guild_3, -1,
    const_mage_guild_5, const_mage_guild_4, -1,
    const_tavern, -1,
    const_blacksmith, -1,
    const_market, -1,
    const_resource_silo, const_market, -1,
    const_artifact_merchants, const_market, -1,
    const_town_hall, const_tavern, -1,
    const_city_hall, const_town_hall, const_market, const_blacksmith, const_mage_guild_1, -1,
    const_capitol_hall, const_city_hall, const_castle, -1,
    const_apprentice_gremlin_generator, const_fort, -1,
    const_master_gremlin_generator, const_apprentice_gremlin_generator, -1,
    const_stone_gargoyle_generator, const_apprentice_gremlin_generator, -1,
    const_gargoyle_horde, const_stone_gargoyle_generator, -1,
    const_obsidian_gargoyle_generator, const_stone_gargoyle_generator, -1,
    const_obsidian_gargoyle_horde, const_obsidian_gargoyle_generator, -1,
    const_stone_golem_generator, const_apprentice_gremlin_generator, -1,
    const_iron_golem_generator, const_stone_golem_generator, -1,
    const_mage_generator, const_stone_gargoyle_generator, const_stone_golem_generator,
        const_mage_guild_1, -1,
    const_archmage_generator, const_mage_generator, const_library, -1,
    const_genie_generator, const_mage_generator, -1,
    const_caliph_generator, const_genie_generator, -1,
    const_naga_sentinel_generator, const_mage_generator, -1,
    const_naga_guardian_generator, const_naga_sentinel_generator, -1,
    const_lesser_titan_generator, const_genie_generator, const_naga_sentinel_generator, -1,
    const_greater_titan_generator, const_lesser_titan_generator, -1,
    const_skyship, -1,
    -100,
};

DATA(0x0063f1a0)
static const int g_infernoBuildingRequirements[] = {
    const_fort, -1,
    const_brimstone_stormclouds, const_fort, -1,
    const_citadel, const_fort, -1,
    const_castle_gate, const_citadel, -1,
    const_castle, const_citadel, -1,
    const_tavern, -1,
    const_blacksmith, -1,
    const_market, -1,
    const_resource_silo, const_market, -1,
    const_mage_guild_1, -1,
    const_order_of_pain, const_mage_guild_1, -1,
    const_mage_guild_2, const_mage_guild_1, -1,
    const_mage_guild_3, const_mage_guild_2, -1,
    const_mage_guild_4, const_mage_guild_3, -1,
    const_mage_guild_5, const_mage_guild_4, -1,
    const_town_hall, const_tavern, -1,
    const_city_hall, const_town_hall, const_blacksmith, const_market, const_mage_guild_1, -1,
    const_capitol_hall, const_city_hall, const_castle, -1,
    const_imp_generator, const_fort, -1,
    const_imp_horde, const_imp_generator, -1,
    const_familiar_generator, const_imp_generator, -1,
    const_familiar_horde, const_familiar_generator, -1,
    const_hellhound_generator, const_imp_generator, -1,
    const_hellhound_horde, const_hellhound_generator, -1,
    const_cerberus_generator, const_hellhound_generator, -1,
    const_cerberus_horde, const_cerberus_generator, -1,
    const_gog_generator, const_imp_generator, -1,
    const_magog_generator, const_gog_generator, -1,
    const_single_horned_demon_generator, const_gog_generator, -1,
    const_dual_horned_demon_generator, const_single_horned_demon_generator, -1,
    const_efreet_generator, const_single_horned_demon_generator, const_mage_guild_1, -1,
    const_efreet_sultan_generator, const_efreet_generator, -1,
    const_pit_fiend_generator, const_single_horned_demon_generator, -1,
    const_pit_foe_generator, const_pit_fiend_generator, const_mage_guild_2, -1,
    const_devil_generator, const_pit_fiend_generator, const_efreet_generator, -1,
    const_arch_devil_generator, const_devil_generator, -1,
    const_eternal_effigy, -1,
    -100,
};

DATA(0x0063f364)
static const int g_necropolisBuildingRequirements[] = {
    const_fort, -1,
    const_shroud_generator, const_fort, -1,
    const_citadel, const_fort, -1,
    const_castle, const_citadel, -1,
    const_tavern, -1,
    const_blacksmith, -1,
    const_market, -1,
    const_resource_silo, const_market, -1,
    const_shipyard, -1,
    const_mage_guild_1, -1,
    const_necromancy_amplifier, const_mage_guild_1, -1,
    const_mage_guild_2, const_mage_guild_1, -1,
    const_mage_guild_3, const_mage_guild_2, -1,
    const_mage_guild_4, const_mage_guild_3, -1,
    const_mage_guild_5, const_mage_guild_4, -1,
    const_town_hall, const_tavern, -1,
    const_city_hall, const_town_hall, const_market, const_blacksmith, const_mage_guild_1, -1,
    const_capitol_hall, const_city_hall, const_castle, -1,
    const_skeleton_generator, const_fort, -1,
    const_skeleton_transformer, const_skeleton_generator, -1,
    const_skeleton_horde, const_skeleton_transformer, -1,
    const_skeleton_warrior_generator, const_skeleton_generator, -1,
    const_skeleton_warrior_horde, const_skeleton_warrior_generator, const_skeleton_transformer, -1,
    const_wight_generator, const_skeleton_generator, -1,
    const_wraith_generator, const_wight_generator, -1,
    const_zombie_generator, const_skeleton_generator, -1,
    const_zombie_lord_generator, const_zombie_generator, -1,
    const_vampire_generator, const_zombie_generator, -1,
    const_nosferatu_generator, const_vampire_generator, const_necromancy_amplifier, -1,
    const_lich_generator, const_zombie_generator, const_mage_guild_1, -1,
    const_power_lich_generator, const_lich_generator, -1,
    const_black_knight_generator, const_vampire_generator, const_lich_generator, -1,
    const_black_lord_generator, const_black_knight_generator, -1,
    const_bone_dragon_generator, const_black_knight_generator, -1,
    const_ghost_dragon_generator, const_bone_dragon_generator, -1,
    const_king_of_terror, -1,
    -100,
};

// Tower, Dungeon and Conflux share the artifact merchant slot.
// townManager dispatches SPECIAL_BUILDING_ID to DoArtifactMerchants
// for all three towns.
DATA(0x0063f51c)
static const int g_dungeonBuildingRequirements[] = {
    const_fort, -1,
    const_citadel, const_fort, -1,
    const_castle, const_citadel, -1,
    const_portal_of_summoning, -1,
    const_academy_of_battle_scholars, -1,
    const_tavern, -1,
    const_blacksmith, -1,
    const_market, -1,
    const_resource_silo, const_market, -1,
    const_artifact_merchants, const_market, -1,
    const_mage_guild_1, -1,
    const_mana_vortex, const_mage_guild_1, -1,
    const_mage_guild_2, const_mage_guild_1, -1,
    const_mage_guild_3, const_mage_guild_2, -1,
    const_mage_guild_4, const_mage_guild_3, -1,
    const_mage_guild_5, const_mage_guild_4, -1,
    const_town_hall, const_tavern, -1,
    const_city_hall, const_town_hall, const_blacksmith, const_market, const_mage_guild_1, -1,
    const_capitol_hall, const_city_hall, const_castle, -1,
    const_troglodyte_generator, const_fort, -1,
    const_troglodyte_horde, const_troglodyte_generator, -1,
    const_infernal_troglodyte_generator, const_troglodyte_generator, -1,
    const_infernal_troglodyte_horde, const_infernal_troglodyte_generator, -1,
    const_beholder_generator, const_troglodyte_generator, -1,
    const_evil_eye_generator, const_beholder_generator, -1,
    const_harpy_generator, const_troglodyte_generator, -1,
    const_harpy_hag_generator, const_harpy_generator, -1,
    const_medusa_generator, const_beholder_generator, const_harpy_generator, -1,
    const_medusa_queen_generator, const_medusa_generator, -1,
    const_minotaur_generator, const_medusa_generator, -1,
    const_minotaur_king_generator, const_minotaur_generator, -1,
    const_manticore_generator, const_medusa_generator, -1,
    const_scorpicore_generator, const_manticore_generator, -1,
    const_red_dragon_generator, const_minotaur_generator, const_manticore_generator,
        const_mage_guild_2, -1,
    const_black_dragon_generator, const_red_dragon_generator, const_mage_guild_3, -1,
    const_river_of_blood, -1,
    -100,
};

DATA(0x0063f6d0)
static const int g_strongholdBuildingRequirements[] = {
    const_fort, -1,
    const_escape_tunnel, const_fort, -1,
    const_hall_of_valhalla, const_fort, -1,
    const_citadel, const_fort, -1,
    const_castle, const_citadel, -1,
    const_tavern, -1,
    const_blacksmith, -1,
    const_ballista_works, const_blacksmith, -1,
    const_market, -1,
    const_resource_silo, const_market, -1,
    const_freelancers_guild, const_market, -1,
    const_mage_guild_1, -1,
    const_mage_guild_2, const_mage_guild_1, -1,
    const_mage_guild_3, const_mage_guild_2, -1,
    const_town_hall, const_tavern, -1,
    const_city_hall, const_town_hall, const_mage_guild_1, const_market, const_blacksmith, -1,
    const_capitol_hall, const_city_hall, const_castle, -1,
    const_goblin_generator, const_fort, -1,
    const_goblin_horde, const_goblin_generator, -1,
    const_hobgoblin_generator, const_goblin_generator, -1,
    const_hobgoblin_horde, const_hobgoblin_generator, -1,
    const_goblin_wolf_rider_generator, const_goblin_generator, -1,
    const_hobgoblin_wolf_rider_generator, const_goblin_wolf_rider_generator,
        const_hobgoblin_generator, -1,
    const_roc_generator, const_goblin_wolf_rider_generator, -1,
    const_thunderbird_generator, const_roc_generator, -1,
    const_young_behemoth_generator, const_roc_generator, -1,
    const_ancient_behemoth_generator, const_young_behemoth_generator, -1,
    const_orc_generator, const_goblin_generator, -1,
    const_orc_chieftan_generator, const_orc_generator, const_blacksmith, -1,
    const_ogre_generator, const_orc_generator, -1,
    const_ogre_mage_generator, const_ogre_generator, const_mage_guild_1, -1,
    const_cyclops_generator, const_ogre_generator, -1,
    const_cyclops_lord_generator, const_cyclops_generator, -1,
    const_weapon_array, -1,
    -100,
};

DATA(0x0063f870)
static const int g_fortressBuildingRequirements[] = {
    const_fort, -1,
    const_blood_obelisk, const_fort, -1,
    const_glyphs_of_fear, const_blood_obelisk, -1,
    const_citadel, const_fort, -1,
    const_castle, const_citadel, -1,
    const_tavern, -1,
    const_blacksmith, -1,
    const_market, -1,
    const_resource_silo, const_market, -1,
    const_mage_guild_1, -1,
    const_mage_guild_2, const_mage_guild_1, -1,
    const_mage_guild_3, const_mage_guild_2, -1,
    const_town_hall, const_tavern, -1,
    const_defense_cage, const_town_hall, const_blood_obelisk, -1,
    const_city_hall, const_town_hall, const_market, const_blacksmith, const_mage_guild_1, -1,
    const_shipyard, -1,
    const_capitol_hall, const_city_hall, const_castle, -1,
    const_gnoll_generator, const_fort, -1,
    const_gnoll_horde, const_gnoll_generator, -1,
    const_gnoll_marauder_generator, const_gnoll_generator, const_tavern, -1,
    const_gnoll_marauder_horde, const_gnoll_marauder_generator, -1,
    const_primitive_lizardman_generator, const_gnoll_generator, -1,
    const_advanced_lizardman_generator, const_primitive_lizardman_generator, -1,
    const_wyvern_generator, const_primitive_lizardman_generator, -1,
    const_wyvern_monarch_generator, const_wyvern_generator, -1,
    const_dragonfly_generator, const_gnoll_generator, -1,
    const_fire_dragonfly_generator, const_dragonfly_generator, -1,
    const_basilisk_generator, const_dragonfly_generator, -1,
    const_greater_basilisk_generator, const_basilisk_generator, -1,
    const_copper_gorgon_generator, const_dragonfly_generator, const_primitive_lizardman_generator,
        -1,
    const_bronze_gorgon_generator, const_copper_gorgon_generator, const_resource_silo, -1,
    const_hydra_generator, const_wyvern_generator, const_basilisk_generator, -1,
    const_chaos_hydra_generator, const_hydra_generator, -1,
    const_carnivorous_plant, -1,
    -100,
};

// EXTRA_0_ID opens the Conflux magic university. The town manager
// dispatches this slot to doUniversity.
DATA(0x0063fa14)
static const int g_confluxBuildingRequirements[] = {
    const_fort, -1,
    const_citadel, const_fort, -1,
    const_castle, const_citadel, -1,
    const_shipyard, -1,
    const_tavern, -1,
    const_blacksmith, -1,
    const_market, -1,
    const_resource_silo, const_market, -1,
    const_artifact_merchants, const_market, -1,
    const_mage_guild_1, -1,
    const_mage_guild_2, const_mage_guild_1, -1,
    const_mage_guild_3, const_mage_guild_2, -1,
    const_mage_guild_4, const_mage_guild_3, -1,
    const_mage_guild_5, const_mage_guild_4, -1,
    EXTRA_0_ID, const_mage_guild_1, -1,
    const_town_hall, const_tavern, -1,
    const_city_hall, const_town_hall, const_market, const_blacksmith, const_mage_guild_1, -1,
    const_capitol_hall, const_city_hall, const_castle, -1,
    DWELLING_0_ID, const_fort, -1,
    HORDE_ID, DWELLING_0_ID, -1,
    DWELLING_0_UPG_ID, DWELLING_0_ID, -1,
    HORDE_UPG_ID, DWELLING_0_UPG_ID, -1,
    DWELLING_1_ID, DWELLING_0_ID, const_mage_guild_1, -1,
    DWELLING_1_UPG_ID, DWELLING_1_ID, -1,
    DWELLING_2_ID, DWELLING_0_ID, const_mage_guild_1, -1,
    DWELLING_2_UPG_ID, DWELLING_2_ID, -1,
    DWELLING_3_ID, DWELLING_1_ID, -1,
    DWELLING_3_UPG_ID, DWELLING_3_ID, DWELLING_1_UPG_ID, -1,
    DWELLING_4_ID, DWELLING_2_ID, -1,
    DWELLING_4_UPG_ID, DWELLING_4_ID, -1,
    DWELLING_5_ID, DWELLING_3_ID, DWELLING_4_ID, -1,
    DWELLING_5_UPG_ID, DWELLING_5_ID, const_mage_guild_2, -1,
    DWELLING_6_ID, DWELLING_5_ID, -1,
    DWELLING_6_UPG_ID, DWELLING_6_ID, -1,
    HOLY_GRAIL_ID, -1,
    -100,
};

// All towns share these upgrades. Town-specific entries then add
// the horde buildings and other replacements.
DATA(0x0063fbc4)
static const int g_commonBuildingInclusions[] = {
    const_mage_guild_2, const_mage_guild_1, -1,
    const_mage_guild_3, const_mage_guild_2, -1,
    const_mage_guild_4, const_mage_guild_3, -1,
    const_mage_guild_5, const_mage_guild_4, -1,
    const_citadel, const_fort, -1,
    const_castle, const_citadel, -1,
    const_town_hall, const_village_hall, -1,
    const_city_hall, const_town_hall, -1,
    const_capitol_hall, const_city_hall, -1,
    HORDE_UPG_ID, HORDE_ID, -1,
    HORDE_2_UPG_ID, HORDE_2_ID, -1,
    DWELLING_0_UPG_ID, DWELLING_0_ID, -1,
    DWELLING_1_UPG_ID, DWELLING_1_ID, -1,
    DWELLING_2_UPG_ID, DWELLING_2_ID, -1,
    DWELLING_3_UPG_ID, DWELLING_3_ID, -1,
    DWELLING_4_UPG_ID, DWELLING_4_ID, -1,
    DWELLING_5_UPG_ID, DWELLING_5_ID, -1,
    DWELLING_6_UPG_ID, DWELLING_6_ID, -1,
    -100,
};

DATA(0x0063fca0)
static const int g_castleBuildingInclusions[] = {
    const_brotherhood_of_the_sword, const_tavern, -1,
    const_griffin_horde, const_griffin_generator, -1,
    const_royal_griffin_horde, const_royal_griffin_generator, const_griffin_horde, -1,
    -100,
};

DATA(0x0063fccc)
static const int g_rampartBuildingInclusions[] = {
    const_dwarf_horde, const_dwarf_generator, -1,
    const_battle_dwarf_horde, const_battle_dwarf_generator, const_dwarf_horde, -1,
    const_treefolk_horde, const_treefolk_generator, -1,
    const_briar_treefolk_horde, const_briar_treefolk_generator, const_treefolk_horde, -1,
    const_rainbow, const_mystic_garden, -1,
    -100,
};

DATA(0x0063fd14)
static const int g_towerBuildingInclusions[] = {
    const_gargoyle_horde, const_stone_gargoyle_generator, -1,
    const_obsidian_gargoyle_horde, const_obsidian_gargoyle_generator, const_gargoyle_horde, -1,
    -100,
};

DATA(0x0063fd34)
static const int g_infernoBuildingInclusions[] = {
    const_imp_horde, const_imp_generator, -1,
    const_familiar_horde, const_familiar_generator, const_imp_horde, -1,
    const_hellhound_horde, const_hellhound_generator, -1,
    const_cerberus_horde, const_cerberus_generator, const_hellhound_horde, -1,
    -100,
};

DATA(0x0063fd70)
static const int g_necropolisBuildingInclusions[] = {
    const_skeleton_horde, const_skeleton_generator, -1,
    const_skeleton_warrior_horde, const_skeleton_warrior_generator, const_skeleton_horde, -1,
    -100,
};

DATA(0x0063fd90)
static const int g_dungeonBuildingInclusions[] = {
    const_troglodyte_horde, const_troglodyte_generator, -1,
    const_infernal_troglodyte_horde, const_infernal_troglodyte_generator, const_troglodyte_horde,
        -1,
    -100,
};

DATA(0x0063fdb0)
static const int g_strongholdBuildingInclusions[] = {
    const_goblin_horde, const_goblin_generator, -1,
    const_hobgoblin_horde, const_hobgoblin_generator, const_goblin_horde, -1,
    -100,
};

DATA(0x0063fdd0)
static const int g_fortressBuildingInclusions[] = {
    const_gnoll_horde, const_gnoll_generator, -1,
    const_gnoll_marauder_horde, const_gnoll_marauder_generator, const_gnoll_horde, -1,
    -100,
};

DATA(0x0063fdf0)
static const int g_confluxBuildingInclusions[] = {
    HORDE_ID, DWELLING_0_ID, -1,
    HORDE_UPG_ID, DWELLING_0_UPG_ID, HORDE_ID, -1,
    -100,
};

// Each included building also contributes every building it replaces.
VA(0x004ebb10, 0x5A)
DC_ADDRESS(0x0dc368, 0x64)
MAC_ADDRESS(0x10d630, 0x88)
DC_LOC(496, 22)
static void add_to_included_mask(const int* include_list, __int64* included_buildings)
{
    do {
        int building = *include_list++;
        while (*include_list >= 0) {
            int included = *include_list++;
            included_buildings[building] |= bitNumber[included];
            included_buildings[building] |= included_buildings[included];
        }
    } while (*++include_list >= 0);
}

// Apply the common list first so the town-specific rows can inherit
// its upgrade chains.
//
// Evidence: Chinese SoD 0x588270 passes the common list directly.
// The inferred counter type follows the same range in TownQuickView.
// An int expands a fifth row in initialize_game_data instead of four.
VA(0x004ebb70, 0xD8)
DC_ADDRESS(0x0dc3cc, 0x7c)
MAC_ADDRESS(0x10d6b8, 0xdc)
DC_LOC(524, 9)
static void create_included_mask(const int* include_list, __int64* included_buildings)
{
    for (type_building_id building = MAGE_GUILD_ID; building < MAX_BUILDING_TYPE;
         building = type_building_id(building + 1))
        included_buildings[building] = 0;
    add_to_included_mask(g_commonBuildingInclusions, included_buildings);
    add_to_included_mask(include_list, included_buildings);
}

// Evidence: The order here differs from the prerequisite list.
// Inferno precedes Tower at 0x4eba42 and 0x4eba7d.
DC_ADDRESS(0x0dc448, 0x5c)
MAC_ADDRESS(0x10d794, 0x94)
DC_LOC(538, 18)
static void create_included_masks()
{
    create_included_mask(g_castleBuildingInclusions, town::included_buildings[eTownCastle]);
    create_included_mask(g_rampartBuildingInclusions, town::included_buildings[eTownRampart]);
    create_included_mask(g_infernoBuildingInclusions, town::included_buildings[eTownInferno]);
    create_included_mask(g_towerBuildingInclusions, town::included_buildings[eTownTower]);
    create_included_mask(g_necropolisBuildingInclusions, town::included_buildings[eTownNecropolis]);
    create_included_mask(g_dungeonBuildingInclusions, town::included_buildings[eTownDungeon]);
    create_included_mask(g_strongholdBuildingInclusions, town::included_buildings[eTownStronghold]);
    create_included_mask(g_fortressBuildingInclusions, town::included_buildings[eTownFortress]);
    create_included_mask(g_confluxBuildingInclusions, town::included_buildings[eTownConflux]);
}

// Each row makes one building legal for the town. Its requirement
// mask includes the direct prerequisites and their full dependency
// chains.
VA(0x004ebc50, 0x99)
DC_ADDRESS(0x0dc4a4, 0x90)
MAC_ADDRESS(0x10d828, 0xc4)
OD_ADDRESS(0x5884e0, 0xe9)
DC_LOC(565, 24)
static void create_requirement_masks(const int* town_buildings, __int64* requirements, __int64& legal_buildings)
{
    legal_buildings = 0;
    do {
        int building = *town_buildings++;
        legal_buildings |= bitNumber[building];
        requirements[building] = 0;
        while (*town_buildings >= 0) {
            int required = *town_buildings++;
            requirements[building] |= bitNumber[required];
            requirements[building] |= requirements[required];
        }
    } while (*++town_buildings >= 0);
}

DC_ADDRESS(0x0dc534, 0xe0)
MAC_ADDRESS(0x10d8ec, 0xc4)
DC_LOC(594, 26)
static void create_building_masks()
{
    create_requirement_masks(g_castleBuildingRequirements, gHierarchyMask[eTownCastle],
                             gTownEligibleBuildMask[eTownCastle]);
    create_requirement_masks(g_rampartBuildingRequirements, gHierarchyMask[eTownRampart],
                             gTownEligibleBuildMask[eTownRampart]);
    create_requirement_masks(g_towerBuildingRequirements, gHierarchyMask[eTownTower],
                             gTownEligibleBuildMask[eTownTower]);
    create_requirement_masks(g_infernoBuildingRequirements, gHierarchyMask[eTownInferno],
                             gTownEligibleBuildMask[eTownInferno]);
    create_requirement_masks(g_necropolisBuildingRequirements, gHierarchyMask[eTownNecropolis],
                             gTownEligibleBuildMask[eTownNecropolis]);
    create_requirement_masks(g_dungeonBuildingRequirements, gHierarchyMask[eTownDungeon],
                             gTownEligibleBuildMask[eTownDungeon]);
    create_requirement_masks(g_strongholdBuildingRequirements, gHierarchyMask[eTownStronghold],
                             gTownEligibleBuildMask[eTownStronghold]);
    create_requirement_masks(g_fortressBuildingRequirements, gHierarchyMask[eTownFortress],
                             gTownEligibleBuildMask[eTownFortress]);
    create_requirement_masks(g_confluxBuildingRequirements, gHierarchyMask[eTownConflux],
                             gTownEligibleBuildMask[eTownConflux]);
}

VA(0x004eb730, 0x3D5)
DC_ADDRESS(0x0dc614, 0x20)
MAC_ADDRESS(0x10d9b0, 0x28)
OD_ADDRESS(0x588160, 0x1f)
DC_LOC(625, 5)
void initialize_game_data()
{
    create_building_masks();
    create_included_masks();
    town::initialize_hordes();
}
