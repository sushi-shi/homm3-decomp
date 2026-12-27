// The map editor's dialogs, converted from its
// original Win32 resource script (MapEditor.rc) and edited by hand from now on.
// Positions and sizes are in dialog units (Dialogs/Resources.h); all dialogs
// were made for the font MS Sans Serif in 8 points. The captions come at run
// time from the editor's text file, so most rows have none.
#include "Editor/Resources.h"
#include "Editor/resource.h"
#include "Dialogs/StandardIds.h"

using namespace dialogs;

namespace {

const ControlTemplate kAboutbox[] = {
    { Kind::Picture, IDC_STATIC, { 7, 7, 20, 20 }, 0, "" },
    { Kind::Text, IDC_ABOUT_TITLE_STATIC, { 35, 7, 188, 8 }, 0, "" },
    { Kind::Text, IDC_ABOUT_VERSION_STATIC, { 35, 15, 188, 8 }, 0, "" },
    { Kind::Text, IDC_ABOUT_BUILD_STATIC, { 35, 31, 188, 8 }, 0, "" },
    { Kind::Text, IDC_ABOUT_COPYRIGHT_STATIC, { 35, 47, 188, 72 }, 0, "" },
    { Kind::Line, IDC_STATIC, { 7, 126, 216, 1 }, 0, "" },
    { Kind::PushButton, IDOK, { 159, 131, 64, 14 }, kDefault, "" },
};

const ControlTemplate kTerrainToolkit[] = {
    { Kind::Text, IDC_TOOLKIT_STATIC, { 7, 7, 106, 8 }, 0, "" },
    { Kind::Text, IDC_TERRAIN_TYPE_STATIC, { 7, 15, 106, 8 }, 0, "" },
};

const ControlTemplate kRoadToolkit[] = {
    { Kind::Text, IDC_ROAD_TYPE_STATIC, { 7, 7, 106, 8 }, 0, "" },
};

const ControlTemplate kRiverToolkit[] = {
    { Kind::Text, IDC_RIVER_TYPE_STATIC, { 7, 7, 106, 8 }, 0, "" },
};

const ControlTemplate kEraseToolkit[] = {
    { Kind::Text, IDC_TOOLKIT_STATIC, { 7, 7, 106, 8 }, 0, "" },
};

const ControlTemplate kNewMap[] = {
    { Kind::Group, IDC_VERSION_STATIC, { 7, 7, 141, 51 }, kGroupStart, "" },
    { Kind::RadioButton, IDC_VERSION_ROE_RADIO, { 15, 18, 125, 10 }, kGroupStart, "" },
    { Kind::RadioButton, IDC_VERSION_AB_RADIO, { 15, 30, 125, 10 }, 0, "" },
    { Kind::RadioButton, IDC_VERSION_SOD_RADIO, { 15, 42, 125, 10 }, 0, "" },
    { Kind::Group, IDC_MAP_SIZE_STATIC, { 7, 62, 141, 39 }, kGroupStart, "" },
    { Kind::RadioButton, IDC_SIZE_36X36_RADIO, { 15, 73, 59, 10 }, kGroupStart, "" },
    { Kind::RadioButton, IDC_SIZE_72X72_RADIO, { 15, 85, 59, 10 }, 0, "" },
    { Kind::RadioButton, IDC_SIZE_108X108_RADIO, { 81, 73, 59, 10 }, 0, "" },
    { Kind::RadioButton, IDC_SIZE_144X144_RADIO, { 81, 85, 59, 10 }, 0, "" },
    { Kind::CheckBox, IDC_TWO_LEVEL_MAP_CHECK, { 7, 105, 212, 10 }, kGroupStart | kTabStop, "" },
    { Kind::CheckBox, IDC_GENERATE_RANDOM_MAP_CHECK, { 7, 117, 212, 10 }, kTabStop, "" },
    { Kind::Line, IDC_STATIC, { 7, 131, 297, 1 }, kHidden, "" },
    { Kind::Group, IDC_NUMBER_OF_PLAYERS_STATIC, { 7, 136, 297, 31 }, kHidden | kGroupStart, "" },
    { Kind::Text, IDC_HUMAN_PLAYERS_STATIC, { 15, 149, 80, 8 }, kHidden, "" },
    { Kind::Combo, IDC_HUMAN_PLAYERS_COMBO, { 102, 147, 50, 96 }, kHidden, "" },
    { Kind::Text, IDC_COMPUTER_PLAYERS_STATIC, { 159, 149, 80, 8 }, kHidden, "" },
    { Kind::Combo, IDC_COMPUTER_PLAYERS_COMBO, { 246, 147, 50, 95 }, kHidden, "" },
    { Kind::Group, IDC_NUM_TEAMS_STATIC, { 7, 171, 297, 31 }, kHidden | kGroupStart, "" },
    { Kind::Text, IDC_HUMAN_TEAMS_STATIC, { 15, 184, 80, 8 }, kHidden, "" },
    { Kind::Combo, IDC_HUMAN_TEAMS_COMBO, { 102, 182, 50, 96 }, kHidden, "" },
    { Kind::Text, IDC_COMPUTER_TEAMS_STATIC, { 159, 184, 80, 8 }, kHidden, "" },
    { Kind::Combo, IDC_COMPUTER_TEAMS_COMBO, { 246, 182, 50, 95 }, kHidden, "" },
    { Kind::Group, IDC_WATER_CONTENT_STATIC, { 7, 206, 297, 27 }, kHidden | kGroupStart, "" },
    { Kind::RadioButton, IDC_WATER_RANDOM_RADIO, { 15, 217, 65, 10 }, kHidden | kGroupStart, "" },
    { Kind::RadioButton, IDC_WATER_NONE_RADIO, { 87, 217, 65, 10 }, kHidden, "" },
    { Kind::RadioButton, IDC_WATER_NORMAL_RADIO, { 159, 217, 65, 10 }, kHidden, "" },
    { Kind::RadioButton, IDC_WATER_ISLANDS_RADIO, { 231, 217, 65, 10 }, kHidden, "" },
    { Kind::Group, IDC_MONSTER_STRENGTH_STATIC, { 7, 237, 297, 27 }, kHidden | kGroupStart, "" },
    { Kind::RadioButton, IDC_MONSTER_RANDOM_RADIO, { 15, 248, 65, 10 }, kHidden | kGroupStart, "" },
    { Kind::RadioButton, IDC_MONSTER_WEAK_RADIO, { 87, 248, 65, 10 }, kHidden, "" },
    { Kind::RadioButton, IDC_MONSTER_NORMAL_RADIO, { 159, 248, 65, 10 }, kHidden, "" },
    { Kind::RadioButton, IDC_MONSTER_STRONG_RADIO, { 231, 248, 65, 10 }, kHidden, "" },
    { Kind::PushButton, IDOK, { 155, 7, 64, 14 }, kDefault | kGroupStart, "" },
    { Kind::PushButton, IDCANCEL, { 155, 24, 64, 14 }, 0, "" },
    { Kind::PushButton, ID_HELP, { 155, 41, 64, 14 }, 0, "" },
};

const ControlTemplate kMapSpecsGeneral[] = {
    { Kind::Group, IDC_VERSION_STATIC, { 7, 7, 246, 39 }, 0, "Map version" },
    { Kind::RadioButton, IDC_VERSION_ROE_RADIO, { 15, 18, 111, 10 }, kGroupStart, "The Restoration of Erathia" },
    { Kind::RadioButton, IDC_VERSION_AB_RADIO, { 15, 30, 111, 10 }, 0, "Armageddon's Blade" },
    { Kind::RadioButton, IDC_VERSION_SOD_RADIO, { 133, 18, 111, 10 }, 0, "Expansion 2" },
    { Kind::Group, IDC_DIFFICULTY_STATIC, { 7, 49, 246, 39 }, kGroupStart, "" },
    { Kind::RadioButton, IDC_DIFFICULTY_EASY_RADIO, { 15, 60, 72, 10 }, kGroupStart, "" },
    { Kind::RadioButton, IDC_DIFFICULTY_NORMAL_RADIO, { 15, 72, 72, 10 }, 0, "" },
    { Kind::RadioButton, IDC_DIFFICULTY_TOUGH_RADIO, { 94, 60, 72, 10 }, 0, "" },
    { Kind::RadioButton, IDC_DIFFICULTY_EXPERT_RADIO, { 94, 72, 72, 10 }, 0, "" },
    { Kind::RadioButton, IDC_DIFFICULTY_IMPOSSIBLE_RADIO, { 174, 60, 72, 10 }, 0, "" },
    { Kind::CheckBox, IDC_TWO_LEVEL_MAP_CHECK, { 7, 92, 246, 10 }, kGroupStart | kTabStop, "" },
    { Kind::CheckBox, IDC_LIMIT_HERO_LEVEL_CHECK, { 7, 107, 150, 10 }, kTabStop, "" },
    { Kind::Edit, IDC_HERO_LEVEL_EDIT, { 164, 105, 25, 14 }, kDigits, "" },
    { Kind::Spin, IDC_HERO_LEVEL_SPIN, { 179, 105, 9, 14 }, kInsideEdit, "" },
    { Kind::Text, IDC_MAP_NAME_STATIC, { 7, 122, 246, 8 }, 0, "" },
    { Kind::Edit, IDC_MAP_NAME_EDIT, { 7, 132, 246, 14 }, 0, "" },
    { Kind::Text, IDC_MAP_DESCRIPTION_STATIC, { 7, 149, 246, 8 }, 0, "" },
    { Kind::Edit, IDC_MAP_DESCRIPTION_EDIT, { 7, 160, 246, 62 }, kLines | kEnterIsText, "" },
};

const ControlTemplate kMapSpecsPlayerSpecs[] = {
    { Kind::Text, IDC_PLAYER_STATIC, { 7, 9, 50, 8 }, 0, "" },
    { Kind::Combo, IDC_PLAYER_COMBO, { 64, 7, 100, 80 }, 0, "" },
    { Kind::Line, IDC_STATIC, { 7, 24, 246, 1 }, 0, "" },
    { Kind::CheckBox, IDC_HAS_MAIN_TOWN_CHECK, { 7, 31, 101, 10 }, kTabStop, "" },
    { Kind::Combo, IDC_MAIN_TOWN_COMBO, { 115, 30, 138, 96 }, 0, "" },
    { Kind::CheckBox, IDC_GENERATE_HERO_CHECK, { 7, 45, 246, 10 }, kTabStop, "" },
    { Kind::Group, IDC_PLAYABILITY_STATIC, { 7, 58, 246, 56 }, 0, "" },
    { Kind::CheckBox, IDC_HUMAN_PLAYABLE_CHECK, { 15, 69, 100, 10 }, kTabStop, "" },
    { Kind::CheckBox, IDC_COMPUTER_PLAYABLE_CHECK, { 15, 82, 100, 10 }, kThreeStates | kTabStop, "" },
    { Kind::Text, IDC_BEHAVIOR_STATIC, { 15, 97, 60, 8 }, 0, "" },
    { Kind::Combo, IDC_BEHAVIOR_COMBO, { 82, 95, 100, 48 }, 0, "" },
    { Kind::Group, IDC_ALLOWED_ALIGNMENTS_STATIC, { 7, 117, 246, 89 }, 0, "" },
    { Kind::CheckBox, IDC_CUSTOMIZE_CHECK, { 15, 128, 230, 10 }, kTabStop, "" },
    { Kind::CheckBox, IDC_RANDOM_TOWN_CHECK, { 15, 142, 111, 10 }, kTabStop, "" },
    { Kind::CheckBox, IDC_CASTLE_CHECK, { 15, 154, 111, 10 }, kTabStop, "" },
    { Kind::CheckBox, IDC_RAMPART_CHECK, { 15, 166, 111, 10 }, kTabStop, "" },
    { Kind::CheckBox, IDC_TOWER_CHECK, { 15, 178, 111, 10 }, kTabStop, "" },
    { Kind::CheckBox, IDC_INFERNO_CHECK, { 15, 190, 111, 10 }, kTabStop, "" },
    { Kind::CheckBox, IDC_NECROPOLIS_CHECK, { 134, 142, 111, 10 }, kTabStop, "" },
    { Kind::CheckBox, IDC_DUNGEON_CHECK, { 134, 154, 111, 10 }, kTabStop, "" },
    { Kind::CheckBox, IDC_STRONGHOLD_CHECK, { 134, 166, 111, 10 }, kTabStop, "" },
    { Kind::CheckBox, IDC_FORTRESS_CHECK, { 134, 178, 111, 10 }, kTabStop, "" },
    { Kind::CheckBox, IDC_CONFLUX_CHECK, { 134, 190, 111, 10 }, kTabStop, "" },
};

const ControlTemplate kMapSpecsRumors[] = {
    { Kind::Text, IDC_RUMORS_STATIC, { 7, 7, 246, 8 }, 0, "" },
    { Kind::List, IDC_RUMORS_LIST, { 7, 18, 246, 182 }, kSorted, "" },
    { Kind::PushButton, IDC_RUMORS_ADD_BUTTON, { 7, 208, 57, 14 }, 0, "" },
    { Kind::PushButton, IDC_RUMORS_EDIT_BUTTON, { 70, 208, 57, 14 }, 0, "" },
    { Kind::PushButton, IDC_RUMORS_REMOVE_BUTTON, { 133, 208, 57, 14 }, 0, "" },
    { Kind::PushButton, IDC_RUMORS_REMOVE_ALL_BUTTON, { 196, 208, 57, 14 }, 0, "" },
};

const ControlTemplate kEditRumor[] = {
    { Kind::Text, IDC_RUMOR_NAME_STATIC, { 7, 7, 200, 8 }, 0, "" },
    { Kind::Edit, IDC_RUMOR_NAME_EDIT, { 7, 18, 200, 14 }, 0, "" },
    { Kind::Text, IDC_RUMOR_TEXT_STATIC, { 7, 39, 200, 8 }, 0, "" },
    { Kind::Edit, IDC_RUMOR_TEXT_EDIT, { 7, 50, 200, 54 }, kLines, "" },
    { Kind::PushButton, IDOK, { 7, 112, 64, 14 }, kDefault, "" },
    { Kind::PushButton, IDCANCEL, { 75, 112, 64, 14 }, 0, "" },
    { Kind::PushButton, ID_HELP, { 143, 112, 64, 14 }, 0, "" },
};

const ControlTemplate kMapSpecsTimedEvents[] = {
    { Kind::Text, IDC_EVENTS_STATIC, { 7, 7, 246, 8 }, 0, "" },
    { Kind::List, IDC_EVENTS_LIST, { 7, 18, 246, 164 }, 0, "" },
    { Kind::PushButton, IDC_EVENTS_ADD_BUTTON, { 7, 189, 57, 14 }, 0, "" },
    { Kind::PushButton, IDC_EVENTS_EDIT_BUTTON, { 70, 189, 57, 14 }, 0, "" },
    { Kind::PushButton, IDC_EVENTS_REMOVE_BUTTON, { 133, 189, 57, 14 }, 0, "" },
    { Kind::PushButton, IDC_EVENTS_REMOVE_ALL_BUTTON, { 196, 189, 57, 14 }, 0, "" },
    { Kind::PushButton, IDC_EVENTS_MOVE_UP_BUTTON, { 7, 207, 120, 14 }, 0, "" },
    { Kind::PushButton, IDC_EVENTS_MOVE_DOWN_BUTTON, { 133, 207, 120, 14 }, 0, "" },
};

const ControlTemplate kSignProps[] = {
    { Kind::Edit, IDC_SIGN_MESSAGE_EDIT, { 7, 18, 200, 54 }, kLines | kEnterIsText, "" },
    { Kind::Text, IDC_MESSAGE_STATIC, { 7, 7, 200, 8 }, 0, "" },
    { Kind::PushButton, IDOK, { 7, 80, 64, 14 }, kDefault, "" },
    { Kind::PushButton, IDCANCEL, { 75, 80, 64, 14 }, 0, "" },
    { Kind::PushButton, ID_HELP, { 143, 80, 64, 14 }, 0, "" },
};

const ControlTemplate kHeroPropsGeneral[] = {
    { Kind::Text, IDC_CLASS_STATIC, { 7, 7, 65, 8 }, 0, "" },
    { Kind::Text, IDC_CLASS_NAME_STATIC, { 79, 7, 174, 8 }, 0, "" },
    { Kind::Text, IDC_PLAYER_STATIC, { 7, 21, 65, 8 }, 0, "" },
    { Kind::Combo, IDC_PLAYER_COMBO, { 79, 18, 100, 81 }, 0, "" },
    { Kind::Text, IDC_IDENTITY_STATIC, { 7, 35, 65, 8 }, 0, "" },
    { Kind::Combo, IDC_IDENTITY_COMBO, { 79, 33, 100, 81 }, 0, "" },
    { Kind::Text, IDC_NAME_STATIC, { 7, 51, 65, 8 }, 0, "" },
    { Kind::Edit, IDC_NAME_EDIT, { 79, 48, 100, 14 }, 0, "" },
    { Kind::CheckBox, IDC_CUSTOMIZE_NAME_CHECK, { 186, 50, 67, 10 }, kTabStop, "" },
    { Kind::Text, IDC_EXPERIENCE_STATIC, { 7, 67, 65, 8 }, 0, "" },
    { Kind::Combo, IDC_EXPERIENCE_COMBO, { 79, 65, 50, 80 }, kTyped | kRightAligned, "" },
    { Kind::CheckBox, IDC_CUSTOMIZE_EXPERIENCE_CHECK, { 137, 66, 116, 10 }, kTabStop, "" },
    { Kind::Text, IDC_PORTRAIT_STATIC, { 7, 81, 65, 8 }, 0, "" },
    { Kind::Picture, IDC_PORTRAIT, { 79, 81, 17, 15 }, kFrame, "" },
    { Kind::Spin, IDC_PORTRAIT_SPIN, { 120, 81, 9, 42 }, 0, "" },
    { Kind::CheckBox, IDC_CUSTOMIZE_PORTRAIT_CHECK, { 137, 81, 116, 10 }, kTabStop, "" },
    { Kind::Text, IDC_GENDER_STATIC, { 7, 128, 65, 8 }, 0, "" },
    { Kind::RadioButton, IDC_DEFAULT_GENDER_RADIO, { 79, 127, 174, 10 }, kGroupStart, "" },
    { Kind::RadioButton, IDC_MALE_RADIO, { 79, 139, 174, 10 }, 0, "" },
    { Kind::RadioButton, IDC_FEMALE_RADIO, { 79, 151, 174, 10 }, 0, "" },
    { Kind::Text, IDC_PATROL_STATIC, { 7, 166, 65, 8 }, 0, "" },
    { Kind::Combo, IDC_PATROL_COMBO, { 79, 164, 100, 112 }, 0, "" },
};

const ControlTemplate kHeroPropsCreatures[] = {
    { Kind::CheckBox, IDC_CUSTOMIZE_CHECK, { 7, 7, 98, 10 }, kTabStop, "" },
    { Kind::Group, IDC_FORMATION_STATIC, { 112, 7, 141, 24 }, 0, "" },
    { Kind::RadioButton, IDC_SPREAD_RADIO, { 119, 16, 60, 10 }, kGroupStart, "" },
    { Kind::RadioButton, IDC_GROUPED_RADIO, { 186, 16, 60, 10 }, 0, "" },
    { Kind::Text, IDC_FRAME, { 7, 36, 246, 121 }, kFrame, "" },
};

const ControlTemplate kHeroPropsArtifacts[] = {
    { Kind::CheckBox, IDC_CUSTOMIZE_CHECK, { 7, 7, 246, 10 }, kTabStop, "" },
    { Kind::Text, IDC_FRAME, { 7, 20, 246, 143 }, kFrame, "" },
};

const ControlTemplate kEditArtifact[] = {
    { Kind::Text, IDC_EQUIP_WHERE_STATIC, { 7, 9, 70, 8 }, 0, "" },
    { Kind::Combo, IDC_WHERE_COMBO, { 84, 7, 139, 96 }, 0, "" },
    { Kind::Text, IDC_ARTIFACT_STATIC, { 7, 24, 70, 8 }, 0, "" },
    { Kind::Combo, IDC_ARTIFACT_COMBO, { 84, 22, 139, 96 }, kSorted, "" },
    { Kind::PushButton, IDOK, { 14, 42, 64, 14 }, kDefault, "" },
    { Kind::PushButton, IDCANCEL, { 82, 42, 64, 14 }, 0, "" },
    { Kind::PushButton, ID_HELP, { 150, 42, 64, 14 }, 0, "" },
};

const ControlTemplate kHeroPropsSecSkills[] = {
    { Kind::CheckBox, IDC_CUSTOMIZE_CHECK, { 7, 7, 246, 10 }, kTabStop, "" },
    { Kind::Text, IDC_FRAME, { 7, 21, 246, 137 }, kFrame, "" },
};

const ControlTemplate kTownPropsGeneral[] = {
    { Kind::Text, IDC_TOWN_TYPE_STATIC, { 7, 7, 50, 8 }, 0, "" },
    { Kind::Text, IDC_TYPE_STATIC, { 64, 7, 100, 8 }, 0, "" },
    { Kind::Text, IDC_PLAYER_STATIC, { 7, 20, 50, 8 }, 0, "" },
    { Kind::Combo, IDC_PLAYER_COMBO, { 64, 18, 100, 96 }, 0, "" },
    { Kind::Text, IDC_TOWN_NAME_STATIC, { 7, 36, 50, 8 }, 0, "" },
    { Kind::Edit, IDC_NAME_EDIT, { 64, 33, 100, 14 }, 0, "" },
    { Kind::CheckBox, IDC_CUSTOMIZE_CHECK, { 171, 35, 82, 10 }, kTabStop, "" },
    { Kind::Group, IDC_VISITING_HERO_STATIC, { 7, 52, 246, 55 }, 0, "" },
    { Kind::Text, IDC_HERO_NAME_STATIC, { 15, 62, 50, 8 }, 0, "" },
    { Kind::Text, IDC_VISITING_HERO_NAME_STATIC, { 72, 62, 173, 8 }, 0, "" },
    { Kind::Text, IDC_HERO_CLASS_STATIC, { 15, 73, 50, 8 }, 0, "" },
    { Kind::Text, IDC_VISITING_HERO_CLASS_STATIC, { 72, 73, 173, 8 }, 0, "" },
    { Kind::PushButton, IDC_ADD_HERO_BUTTON, { 29, 86, 64, 14 }, 0, "" },
    { Kind::PushButton, IDC_EDIT_HERO_BUTTON, { 98, 86, 64, 14 }, 0, "" },
    { Kind::PushButton, IDC_REMOVE_HERO_BUTTON, { 167, 86, 64, 14 }, 0, "" },
    { Kind::Text, IDC_ALIGNMENT_STATIC, { 7, 112, 50, 8 }, 0, "" },
    { Kind::Combo, IDC_ALIGNMENT_COMBO, { 64, 110, 100, 96 }, 0, "" },
};

const ControlTemplate kTownPropsBuildings[] = {
    { Kind::CheckBox, IDC_CUSTOMIZE_CHECK, { 7, 7, 75, 10 }, kTabStop, "" },
    { Kind::CheckBox, IDC_HAS_FORT_CHECK, { 89, 7, 164, 10 }, kTabStop, "" },
    { Kind::Line, IDC_STATIC, { 7, 21, 246, 1 }, 0, "" },
    { Kind::Text, IDC_BUILDING_TREE_STATIC, { 7, 26, 246, 8 }, 0, "" },
    { Kind::Tree, IDC_BUILDING_TREE, { 7, 36, 175, 92 }, kTabStop, "" },
    { Kind::CheckBox, IDC_ENABLED_CHECK, { 189, 36, 64, 10 }, kTabStop, "" },
    { Kind::CheckBox, IDC_BUILT_CHECK, { 189, 48, 64, 10 }, kTabStop, "" },
    { Kind::PushButton, IDC_BUILD_ALL_BUTTON, { 189, 62, 64, 14 }, 0, "" },
    { Kind::PushButton, IDC_DEMOLISH_ALL_BUTTON, { 189, 79, 64, 14 }, 0, "" },
    { Kind::Text, IDC_BUILDING_DESCRIPTION_STATIC, { 7, 132, 246, 40 }, 0, "" },
};

const ControlTemplate kMonsterPropsGeneral[] = {
    { Kind::Text, IDC_TYPE_STATIC, { 7, 7, 50, 8 }, 0, "" },
    { Kind::Text, IDC_CREATURE_TYPE_STATIC, { 64, 7, 189, 8 }, 0, "" },
    { Kind::Group, IDC_QUANTITY_STATIC, { 7, 18, 246, 41 }, 0, "" },
    { Kind::RadioButton, IDC_RANDOM_QTY_RADIO, { 15, 30, 70, 10 }, kGroupStart, "" },
    { Kind::RadioButton, IDC_CUSTOM_QTY_RADIO, { 92, 30, 70, 10 }, 0, "" },
    { Kind::Edit, IDC_QUANTITY_EDIT, { 166, 28, 40, 14 }, kDigits | kGroupStart, "" },
    { Kind::Spin, IDC_QUANTITY_SPIN, { 196, 28, 9, 14 }, kInsideEdit, "" },
    { Kind::CheckBox, IDC_NEVER_GROWS_CHECK, { 15, 44, 230, 10 }, kTabStop, "" },
    { Kind::Group, IDC_DISPOSITION_STATIC, { 7, 62, 246, 69 }, 0, "" },
    { Kind::RadioButton, IDC_COMPLIANT_RADIO, { 15, 72, 111, 16 }, kLines | kGroupStart, "" },
    { Kind::RadioButton, IDC_FRIENDLY_RADIO, { 15, 90, 111, 16 }, kLines, "" },
    { Kind::RadioButton, IDC_AGGRESSIVE_RADIO, { 15, 108, 111, 16 }, kLines, "" },
    { Kind::RadioButton, IDC_HOSTILE_RADIO, { 133, 72, 111, 16 }, kLines, "" },
    { Kind::RadioButton, IDC_SAVAGE_RADIO, { 133, 90, 111, 16 }, kLines, "" },
    { Kind::CheckBox, IDC_NEVER_FLEES_CHECK, { 7, 134, 246, 10 }, kTabStop, "" },
    { Kind::Text, IDC_MESSAGE_STATIC, { 7, 147, 246, 8 }, 0, "" },
    { Kind::Edit, IDC_MESSAGE_EDIT, { 7, 157, 246, 62 }, kLines | kEnterIsText, "" },
};

const ControlTemplate kSelectHeroClass[] = {
    { Kind::List, IDC_HERO_CLASS_LIST, { 7, 7, 115, 140 }, 0, "" },
    { Kind::PushButton, IDOK, { 129, 7, 64, 14 }, kDefault, "" },
    { Kind::PushButton, IDCANCEL, { 129, 24, 64, 14 }, 0, "" },
    { Kind::PushButton, ID_HELP, { 129, 41, 64, 14 }, 0, "" },
};

const ControlTemplate kMapSpecsVictoryCond[] = {
    { Kind::Text, IDC_SELECT_VICTORY_CONDITION_STATIC, { 7, 7, 246, 8 }, 0, "" },
    { Kind::RadioButton, IDC_NONE_RADIO, { 7, 17, 119, 10 }, kGroupStart, "" },
    { Kind::RadioButton, IDC_AQUIRE_ARTIFACT_RADIO, { 7, 29, 119, 10 }, 0, "" },
    { Kind::RadioButton, IDC_ACCUMULATE_CREATURES_RADIO, { 7, 41, 119, 10 }, 0, "" },
    { Kind::RadioButton, IDC_ACCUMULATE_RESOURCES_RADIO, { 7, 53, 119, 10 }, 0, "" },
    { Kind::RadioButton, IDC_UPGRADE_TOWN_RADIO, { 7, 65, 119, 10 }, 0, "" },
    { Kind::RadioButton, IDC_BUILD_GRAIL_RADIO, { 7, 77, 119, 10 }, 0, "" },
    { Kind::RadioButton, IDC_DEFEAT_HERO_RADIO, { 133, 17, 120, 10 }, 0, "" },
    { Kind::RadioButton, IDC_CAPTURE_TOWN_RADIO, { 133, 29, 120, 10 }, 0, "" },
    { Kind::RadioButton, IDC_DEFEAT_MONSTER_RADIO, { 133, 41, 120, 10 }, 0, "" },
    { Kind::RadioButton, IDC_FLAG_GENERATORS_RADIO, { 133, 53, 120, 10 }, 0, "" },
    { Kind::RadioButton, IDC_FLAG_MINES_RADIO, { 133, 65, 120, 10 }, 0, "" },
    { Kind::RadioButton, IDC_TRANSPORT_ARTIFACT_RADIO, { 133, 77, 120, 10 }, 0, "" },
    { Kind::Line, IDC_STATIC, { 7, 91, 246, 1 }, 0, "" },
    { Kind::Text, IDC_FRAME, { 7, 96, 246, 79 }, kFrame, "" },
};

const ControlTemplate kTownPropsGarrison[] = {
    { Kind::CheckBox, IDC_CUSTOMIZE_CHECK, { 7, 7, 98, 10 }, kTabStop, "" },
    { Kind::Group, IDC_FORMATION_STATIC, { 112, 7, 141, 24 }, 0, "" },
    { Kind::RadioButton, IDC_SPREAD_RADIO, { 119, 16, 60, 10 }, kGroupStart, "" },
    { Kind::RadioButton, IDC_GROUPED_RADIO, { 186, 16, 60, 10 }, 0, "" },
    { Kind::Text, IDC_FRAME, { 7, 36, 246, 121 }, kFrame, "" },
};

const ControlTemplate kScholarProps[] = {
    { Kind::Group, IDC_REWARD_GROUP, { 7, 7, 246, 74 }, 0, "" },
    { Kind::RadioButton, IDC_RANDOM_REWARD_RADIO, { 15, 17, 100, 10 }, kGroupStart, "" },
    { Kind::RadioButton, IDC_PRI_SKILL_REWARD_RADIO, { 15, 32, 100, 10 }, 0, "" },
    { Kind::RadioButton, IDC_SEC_SKILL_REWARD_RADIO, { 15, 47, 100, 10 }, 0, "" },
    { Kind::RadioButton, IDC_SPELL_REWARD_RADIO, { 15, 62, 100, 10 }, 0, "" },
    { Kind::Combo, IDC_PRI_SKILL_REWARD_COMBO, { 122, 31, 123, 96 }, kGroupStart, "" },
    { Kind::Combo, IDC_SEC_SKILL_REWARD_COMBO, { 122, 46, 123, 96 }, 0, "" },
    { Kind::Combo, IDC_SPELL_REWARD_COMBO, { 122, 61, 123, 96 }, kSorted, "" },
    { Kind::PushButton, IDOK, { 28, 88, 64, 14 }, kDefault, "" },
    { Kind::PushButton, IDCANCEL, { 97, 88, 64, 14 }, 0, "" },
    { Kind::PushButton, ID_HELP, { 166, 88, 64, 14 }, 0, "" },
};

const ControlTemplate kSeersHutProps[] = {
    { Kind::Group, IDC_QUEST_GROUP, { 7, 7, 246, 82 }, 0, "" },
    { Kind::Edit, IDC_QUEST_EDIT, { 15, 19, 159, 32 }, kLines | kReadOnly | kNoFrame | kNoTabStop, "" },
    { Kind::PushButton, IDC_EDIT_QUEST_BUTTON, { 181, 19, 64, 14 }, 0, "" },
    { Kind::CheckBox, IDC_DEADLINE_CHECK, { 15, 55, 230, 10 }, kTabStop, "" },
    { Kind::Text, IDC_MONTH_STATIC, { 15, 70, 40, 8 }, 0, "" },
    { Kind::Edit, IDC_MONTH_EDIT, { 62, 67, 25, 14 }, kDigits, "" },
    { Kind::Spin, IDC_MONTH_SPIN, { 78, 67, 9, 14 }, kInsideEdit, "" },
    { Kind::Text, IDC_WEEK_STATIC, { 94, 70, 40, 8 }, 0, "" },
    { Kind::Edit, IDC_WEEK_EDIT, { 141, 67, 25, 14 }, kDigits, "" },
    { Kind::Spin, IDC_WEEK_SPIN, { 157, 67, 9, 14 }, kInsideEdit, "" },
    { Kind::Text, IDC_DAY_STATIC, { 173, 70, 40, 8 }, 0, "" },
    { Kind::Edit, IDC_DAY_EDIT, { 220, 67, 25, 14 }, kDigits, "" },
    { Kind::Spin, IDC_DAY_SPIN, { 236, 67, 9, 14 }, kInsideEdit, "" },
    { Kind::Group, IDC_QUEST_REWARD_GROUP, { 7, 91, 246, 34 }, 0, "" },
    { Kind::Text, IDC_QUEST_REWARD_STATIC, { 15, 103, 159, 8 }, 0, "" },
    { Kind::PushButton, IDC_EDIT_REWARD_BUTTON, { 181, 103, 64, 14 }, 0, "" },
    { Kind::TabStrip, IDC_MESSAGE_TAB, { 7, 130, 246, 102 }, 0, "" },
    { Kind::CheckBox, IDC_CUSTOMIZE_MESSAGE_CHECK, { 15, 149, 230, 10 }, kTabStop, "" },
    { Kind::Edit, IDC_MESSAGE_EDIT, { 15, 161, 230, 62 }, kLines | kEnterIsText, "" },
    { Kind::PushButton, IDOK, { 28, 239, 64, 14 }, kDefault, "" },
    { Kind::PushButton, IDCANCEL, { 98, 239, 64, 14 }, 0, "" },
    { Kind::PushButton, ID_HELP, { 166, 239, 64, 14 }, 0, "" },
};

const ControlTemplate kMapSpecsLossCond[] = {
    { Kind::Text, IDC_SELECT_LOSS_CONDITION_STATIC, { 7, 7, 246, 8 }, 0, "" },
    { Kind::RadioButton, IDC_NONE_RADIO, { 7, 17, 246, 10 }, kGroupStart, "" },
    { Kind::RadioButton, IDC_LOSE_TOWN_RADIO, { 7, 29, 246, 10 }, 0, "" },
    { Kind::RadioButton, IDC_LOSE_HERO_RADIO, { 7, 41, 246, 10 }, 0, "" },
    { Kind::RadioButton, IDC_TIME_EXPIRES_RADIO, { 7, 53, 246, 10 }, 0, "" },
    { Kind::Line, IDC_STATIC, { 7, 67, 246, 1 }, 0, "" },
    { Kind::Text, IDC_FRAME, { 7, 72, 246, 13 }, kFrame, "" },
};

const ControlTemplate kHolyGrailProps[] = {
    { Kind::Text, IDC_RADIUS_STATIC, { 7, 10, 153, 8 }, 0, "" },
    { Kind::Edit, IDC_RADIUS_EDIT, { 167, 7, 40, 14 }, kDigits, "" },
    { Kind::Spin, IDC_RADIUS_SPIN, { 197, 7, 9, 14 }, kInsideEdit, "" },
    { Kind::PushButton, IDOK, { 7, 29, 64, 14 }, kDefault, "" },
    { Kind::PushButton, IDCANCEL, { 75, 29, 64, 14 }, 0, "" },
    { Kind::PushButton, ID_HELP, { 143, 29, 64, 14 }, 0, "" },
};

const ControlTemplate kFlaggableProps[] = {
    { Kind::Group, IDC_OWNER_STATIC, { 7, 7, 107, 121 }, 0, "" },
    { Kind::RadioButton, IDC_NONE_RADIO, { 15, 16, 90, 10 }, kGroupStart, "" },
    { Kind::RadioButton, IDC_OWNER_PLAYER1_RADIO, { 15, 28, 90, 10 }, 0, "" },
    { Kind::RadioButton, IDC_OWNER_PLAYER2_RADIO, { 15, 40, 90, 10 }, 0, "" },
    { Kind::RadioButton, IDC_OWNER_PLAYER3_RADIO, { 15, 52, 90, 10 }, 0, "" },
    { Kind::RadioButton, IDC_OWNER_PLAYER4_RADIO, { 15, 64, 90, 10 }, 0, "" },
    { Kind::RadioButton, IDC_OWNER_PLAYER5_RADIO, { 15, 76, 90, 10 }, 0, "" },
    { Kind::RadioButton, IDC_OWNER_PLAYER6_RADIO, { 15, 88, 90, 10 }, 0, "" },
    { Kind::RadioButton, IDC_OWNER_PLAYER7_RADIO, { 15, 100, 90, 10 }, 0, "" },
    { Kind::RadioButton, IDC_OWNER_PLAYER8_RADIO, { 15, 112, 90, 10 }, 0, "" },
    { Kind::PushButton, IDOK, { 121, 7, 64, 14 }, kDefault | kGroupStart, "" },
    { Kind::PushButton, IDCANCEL, { 121, 24, 64, 14 }, 0, "" },
    { Kind::PushButton, ID_HELP, { 121, 41, 64, 14 }, 0, "" },
};

const ControlTemplate kGarrisonProps[] = {
    { Kind::Group, IDC_OWNER_STATIC, { 7, 7, 107, 121 }, 0, "" },
    { Kind::RadioButton, IDC_NONE_RADIO, { 15, 16, 90, 10 }, kGroupStart, "" },
    { Kind::RadioButton, IDC_OWNER_PLAYER1_RADIO, { 15, 28, 90, 10 }, 0, "" },
    { Kind::RadioButton, IDC_OWNER_PLAYER2_RADIO, { 15, 40, 90, 10 }, 0, "" },
    { Kind::RadioButton, IDC_OWNER_PLAYER3_RADIO, { 15, 52, 90, 10 }, 0, "" },
    { Kind::RadioButton, IDC_OWNER_PLAYER4_RADIO, { 15, 64, 90, 10 }, 0, "" },
    { Kind::RadioButton, IDC_OWNER_PLAYER5_RADIO, { 15, 76, 90, 10 }, 0, "" },
    { Kind::RadioButton, IDC_OWNER_PLAYER6_RADIO, { 15, 88, 90, 10 }, 0, "" },
    { Kind::RadioButton, IDC_OWNER_PLAYER7_RADIO, { 15, 100, 90, 10 }, 0, "" },
    { Kind::RadioButton, IDC_OWNER_PLAYER8_RADIO, { 15, 112, 90, 10 }, 0, "" },
    { Kind::CheckBox, IDC_REMOVABLE_CHECK, { 7, 135, 107, 10 }, kTabStop, "" },
    { Kind::Group, IDC_CREATURES_STATIC, { 121, 7, 261, 138 }, kGroupStart, "" },
    { Kind::Text, IDC_FRAME, { 128, 16, 246, 121 }, kFrame, "" },
    { Kind::PushButton, IDOK, { 89, 149, 64, 14 }, kDefault, "" },
    { Kind::PushButton, IDCANCEL, { 157, 149, 64, 14 }, 0, "" },
    { Kind::PushButton, ID_HELP, { 225, 149, 64, 14 }, 0, "" },
};

const ControlTemplate kRandomHeroPropsGeneral[] = {
    { Kind::Text, IDC_PLAYER_STATIC, { 7, 9, 65, 8 }, 0, "" },
    { Kind::Combo, IDC_PLAYER_COMBO, { 79, 7, 100, 81 }, 0, "" },
    { Kind::Text, IDC_EXPERIENCE_STATIC, { 7, 24, 65, 8 }, 0, "" },
    { Kind::Combo, IDC_EXPERIENCE_COMBO, { 79, 22, 50, 80 }, kTyped | kRightAligned, "" },
    { Kind::CheckBox, IDC_CUSTOMIZE_EXPERIENCE_CHECK, { 137, 23, 116, 10 }, kTabStop, "" },
    { Kind::Text, IDC_PATROL_STATIC, { 7, 40, 65, 8 }, 0, "" },
    { Kind::Combo, IDC_PATROL_COMBO, { 79, 38, 100, 112 }, 0, "" },
};

const ControlTemplate kPrisonPropsGeneral[] = {
    { Kind::Text, IDC_CLASS_STATIC, { 7, 9, 65, 8 }, 0, "" },
    { Kind::Combo, IDC_CLASS_COMBO, { 79, 7, 100, 81 }, 0, "" },
    { Kind::Text, IDC_IDENTITY_STATIC, { 7, 23, 65, 8 }, 0, "" },
    { Kind::Combo, IDC_IDENTITY_COMBO, { 79, 20, 100, 81 }, 0, "" },
    { Kind::Text, IDC_NAME_STATIC, { 7, 38, 65, 8 }, 0, "" },
    { Kind::Edit, IDC_NAME_EDIT, { 79, 34, 100, 14 }, 0, "" },
    { Kind::CheckBox, IDC_CUSTOMIZE_NAME_CHECK, { 187, 36, 66, 10 }, kTabStop, "" },
    { Kind::Text, IDC_EXPERIENCE_STATIC, { 7, 52, 65, 8 }, 0, "" },
    { Kind::Combo, IDC_EXPERIENCE_COMBO, { 79, 50, 50, 80 }, kTyped | kRightAligned, "" },
    { Kind::CheckBox, IDC_CUSTOMIZE_EXPERIENCE_CHECK, { 137, 51, 116, 10 }, kTabStop, "" },
    { Kind::Text, IDC_PORTRAIT_STATIC, { 7, 66, 65, 8 }, 0, "" },
    { Kind::Picture, IDC_PORTRAIT, { 79, 66, 17, 15 }, kFrame, "" },
    { Kind::Spin, IDC_PORTRAIT_SPIN, { 121, 66, 9, 42 }, 0, "" },
    { Kind::CheckBox, IDC_CUSTOMIZE_PORTRAIT_CHECK, { 137, 66, 116, 10 }, kTabStop, "" },
    { Kind::Text, IDC_GENDER_STATIC, { 7, 112, 65, 8 }, 0, "" },
    { Kind::RadioButton, IDC_DEFAULT_GENDER_RADIO, { 79, 111, 174, 10 }, kGroupStart, "" },
    { Kind::RadioButton, IDC_MALE_RADIO, { 79, 123, 174, 10 }, 0, "" },
    { Kind::RadioButton, IDC_FEMALE_RADIO, { 79, 135, 174, 10 }, 0, "" },
    { Kind::Text, IDC_PATROL_STATIC, { 7, 150, 65, 8 }, 0, "" },
    { Kind::Combo, IDC_PATROL_COMBO, { 79, 148, 100, 112 }, 0, "" },
};

const ControlTemplate kMapSpecsTeams[] = {
    { Kind::CheckBox, IDC_ENABLE_TEAMS_CHECK, { 7, 7, 246, 10 }, kGroupStart | kTabStop, "" },
    { Kind::Group, IDC_NUM_TEAMS_STATIC, { 7, 21, 144, 25 }, 0, "" },
    { Kind::RadioButton, IDC_NUM_TEAMS2_RADIO, { 15, 31, 20, 10 }, kGroupStart, "2" },
    { Kind::RadioButton, IDC_NUM_TEAMS3_RADIO, { 37, 31, 20, 10 }, 0, "3" },
    { Kind::RadioButton, IDC_NUM_TEAMS4_RADIO, { 59, 31, 20, 10 }, 0, "4" },
    { Kind::RadioButton, IDC_NUM_TEAMS5_RADIO, { 81, 31, 20, 10 }, 0, "5" },
    { Kind::RadioButton, IDC_NUM_TEAMS6_RADIO, { 103, 31, 20, 10 }, 0, "6" },
    { Kind::RadioButton, IDC_NUM_TEAMS7_RADIO, { 125, 31, 20, 10 }, 0, "7" },
    { Kind::Group, IDC_TEAM_ASSIGNMENTS_STATIC, { 7, 50, 217, 112 }, 0, "" },
    { Kind::Text, IDC_TEAM_NUMBER_STATIC, { 15, 60, 80, 8 }, 0, "" },
    { Kind::Text, IDC_STATIC, { 103, 60, 8, 8 }, kCentered, "1" },
    { Kind::Text, IDC_STATIC, { 120, 60, 8, 8 }, kCentered, "2" },
    { Kind::Text, IDC_STATIC, { 137, 60, 8, 8 }, kCentered, "3" },
    { Kind::Text, IDC_STATIC, { 154, 60, 8, 8 }, kCentered, "4" },
    { Kind::Text, IDC_STATIC, { 171, 60, 8, 8 }, kCentered, "5" },
    { Kind::Text, IDC_STATIC, { 188, 60, 8, 8 }, kCentered, "6" },
    { Kind::Text, IDC_STATIC, { 205, 60, 8, 8 }, kCentered, "7" },
    { Kind::Text, IDC_PLAYER1_STATIC, { 15, 70, 80, 10 }, kClickable, "" },
    { Kind::RadioButton, IDC_PLAYER1_TEAM1_RADIO, { 102, 70, 10, 10 }, kGroupStart, "" },
    { Kind::RadioButton, IDC_PLAYER1_TEAM2_RADIO, { 119, 70, 10, 10 }, 0, "" },
    { Kind::RadioButton, IDC_PLAYER1_TEAM3_RADIO, { 136, 70, 10, 10 }, 0, "" },
    { Kind::RadioButton, IDC_PLAYER1_TEAM4_RADIO, { 153, 70, 10, 10 }, 0, "" },
    { Kind::RadioButton, IDC_PLAYER1_TEAM5_RADIO, { 170, 70, 10, 10 }, 0, "" },
    { Kind::RadioButton, IDC_PLAYER1_TEAM6_RADIO, { 187, 70, 10, 10 }, 0, "" },
    { Kind::RadioButton, IDC_PLAYER1_TEAM7_RADIO, { 204, 70, 10, 10 }, 0, "" },
    { Kind::Text, IDC_PLAYER2_STATIC, { 15, 81, 80, 10 }, kClickable, "" },
    { Kind::RadioButton, IDC_PLAYER2_TEAM1_RADIO, { 102, 81, 10, 10 }, kGroupStart, "" },
    { Kind::RadioButton, IDC_PLAYER2_TEAM2_RADIO, { 119, 81, 10, 10 }, 0, "" },
    { Kind::RadioButton, IDC_PLAYER2_TEAM3_RADIO, { 136, 81, 10, 10 }, 0, "" },
    { Kind::RadioButton, IDC_PLAYER2_TEAM4_RADIO, { 153, 81, 10, 10 }, 0, "" },
    { Kind::RadioButton, IDC_PLAYER2_TEAM5_RADIO, { 170, 81, 10, 10 }, 0, "" },
    { Kind::RadioButton, IDC_PLAYER2_TEAM6_RADIO, { 187, 81, 10, 10 }, 0, "" },
    { Kind::RadioButton, IDC_PLAYER2_TEAM7_RADIO, { 204, 81, 10, 10 }, 0, "" },
    { Kind::Text, IDC_PLAYER3_STATIC, { 15, 92, 80, 10 }, kClickable, "" },
    { Kind::RadioButton, IDC_PLAYER3_TEAM1_RADIO, { 102, 92, 10, 10 }, kGroupStart, "" },
    { Kind::RadioButton, IDC_PLAYER3_TEAM2_RADIO, { 119, 92, 10, 10 }, 0, "" },
    { Kind::RadioButton, IDC_PLAYER3_TEAM3_RADIO, { 136, 92, 10, 10 }, 0, "" },
    { Kind::RadioButton, IDC_PLAYER3_TEAM4_RADIO, { 153, 92, 10, 10 }, 0, "" },
    { Kind::RadioButton, IDC_PLAYER3_TEAM5_RADIO, { 170, 92, 10, 10 }, 0, "" },
    { Kind::RadioButton, IDC_PLAYER3_TEAM6_RADIO, { 187, 92, 10, 10 }, 0, "" },
    { Kind::RadioButton, IDC_PLAYER3_TEAM7_RADIO, { 204, 92, 10, 10 }, 0, "" },
    { Kind::Text, IDC_PLAYER4_STATIC, { 15, 103, 80, 10 }, kClickable, "" },
    { Kind::RadioButton, IDC_PLAYER4_TEAM1_RADIO, { 102, 103, 10, 10 }, kGroupStart, "" },
    { Kind::RadioButton, IDC_PLAYER4_TEAM2_RADIO, { 119, 103, 10, 10 }, 0, "" },
    { Kind::RadioButton, IDC_PLAYER4_TEAM3_RADIO, { 136, 103, 10, 10 }, 0, "" },
    { Kind::RadioButton, IDC_PLAYER4_TEAM4_RADIO, { 153, 103, 10, 10 }, 0, "" },
    { Kind::RadioButton, IDC_PLAYER4_TEAM5_RADIO, { 170, 103, 10, 10 }, 0, "" },
    { Kind::RadioButton, IDC_PLAYER4_TEAM6_RADIO, { 187, 103, 10, 10 }, 0, "" },
    { Kind::RadioButton, IDC_PLAYER4_TEAM7_RADIO, { 204, 103, 10, 10 }, 0, "" },
    { Kind::Text, IDC_PLAYER5_STATIC, { 15, 114, 80, 10 }, kClickable, "" },
    { Kind::RadioButton, IDC_PLAYER5_TEAM1_RADIO, { 102, 114, 10, 10 }, kGroupStart, "" },
    { Kind::RadioButton, IDC_PLAYER5_TEAM2_RADIO, { 119, 114, 10, 10 }, 0, "" },
    { Kind::RadioButton, IDC_PLAYER5_TEAM3_RADIO, { 136, 114, 10, 10 }, 0, "" },
    { Kind::RadioButton, IDC_PLAYER5_TEAM4_RADIO, { 153, 114, 10, 10 }, 0, "" },
    { Kind::RadioButton, IDC_PLAYER5_TEAM5_RADIO, { 170, 114, 10, 10 }, 0, "" },
    { Kind::RadioButton, IDC_PLAYER5_TEAM6_RADIO, { 187, 114, 10, 10 }, 0, "" },
    { Kind::RadioButton, IDC_PLAYER5_TEAM7_RADIO, { 204, 114, 10, 10 }, 0, "" },
    { Kind::Text, IDC_PLAYER6_STATIC, { 15, 125, 80, 10 }, kClickable, "" },
    { Kind::RadioButton, IDC_PLAYER6_TEAM1_RADIO, { 102, 125, 10, 10 }, kGroupStart, "" },
    { Kind::RadioButton, IDC_PLAYER6_TEAM2_RADIO, { 119, 125, 10, 10 }, 0, "" },
    { Kind::RadioButton, IDC_PLAYER6_TEAM3_RADIO, { 136, 125, 10, 10 }, 0, "" },
    { Kind::RadioButton, IDC_PLAYER6_TEAM4_RADIO, { 153, 125, 10, 10 }, 0, "" },
    { Kind::RadioButton, IDC_PLAYER6_TEAM5_RADIO, { 170, 125, 10, 10 }, 0, "" },
    { Kind::RadioButton, IDC_PLAYER6_TEAM6_RADIO, { 187, 125, 10, 10 }, 0, "" },
    { Kind::RadioButton, IDC_PLAYER6_TEAM7_RADIO, { 204, 125, 10, 10 }, 0, "" },
    { Kind::Text, IDC_PLAYER7_STATIC, { 15, 136, 80, 10 }, kClickable, "" },
    { Kind::RadioButton, IDC_PLAYER7_TEAM1_RADIO, { 102, 136, 10, 10 }, kGroupStart, "" },
    { Kind::RadioButton, IDC_PLAYER7_TEAM2_RADIO, { 119, 136, 10, 10 }, 0, "" },
    { Kind::RadioButton, IDC_PLAYER7_TEAM3_RADIO, { 136, 136, 10, 10 }, 0, "" },
    { Kind::RadioButton, IDC_PLAYER7_TEAM4_RADIO, { 153, 136, 10, 10 }, 0, "" },
    { Kind::RadioButton, IDC_PLAYER7_TEAM5_RADIO, { 170, 136, 10, 10 }, 0, "" },
    { Kind::RadioButton, IDC_PLAYER7_TEAM6_RADIO, { 187, 136, 10, 10 }, 0, "" },
    { Kind::RadioButton, IDC_PLAYER7_TEAM7_RADIO, { 204, 136, 10, 10 }, 0, "" },
    { Kind::Text, IDC_PLAYER8_STATIC, { 15, 147, 80, 10 }, kClickable, "" },
    { Kind::RadioButton, IDC_PLAYER8_TEAM1_RADIO, { 102, 147, 10, 10 }, kGroupStart, "" },
    { Kind::RadioButton, IDC_PLAYER8_TEAM2_RADIO, { 119, 147, 10, 10 }, 0, "" },
    { Kind::RadioButton, IDC_PLAYER8_TEAM3_RADIO, { 136, 147, 10, 10 }, 0, "" },
    { Kind::RadioButton, IDC_PLAYER8_TEAM4_RADIO, { 153, 147, 10, 10 }, 0, "" },
    { Kind::RadioButton, IDC_PLAYER8_TEAM5_RADIO, { 170, 147, 10, 10 }, 0, "" },
    { Kind::RadioButton, IDC_PLAYER8_TEAM6_RADIO, { 187, 147, 10, 10 }, 0, "" },
    { Kind::RadioButton, IDC_PLAYER8_TEAM7_RADIO, { 204, 147, 10, 10 }, 0, "" },
};

const ControlTemplate kTownPropsSpells[] = {
    { Kind::Text, IDC_SPELL_LEVEL_STATIC, { 7, 10, 60, 8 }, 0, "" },
    { Kind::Combo, IDC_SPELL_LEVEL_COMBO, { 74, 7, 25, 70 }, 0, "" },
    { Kind::Line, IDC_STATIC, { 7, 25, 246, 1 }, 0, "" },
    { Kind::Text, IDC_OBLIGATORY_SPELLS_STATIC, { 7, 30, 115, 16 }, 0, "" },
    { Kind::CheckList, IDC_OBLIGATORY_SPELLS_LIST, { 7, 48, 115, 123 }, kSorted, "" },
    { Kind::Line, IDC_STATIC, { 129, 30, 1, 141 }, 0, "" },
    { Kind::Text, IDC_DISABLED_SPELLS_STATIC, { 137, 30, 116, 16 }, 0, "" },
    { Kind::CheckList, IDC_DISABLED_SPELLS_LIST, { 137, 48, 115, 123 }, kSorted, "" },
};

const ControlTemplate kMonsterPropsTreasure[] = {
    { Kind::Group, IDC_RESOURCES_STATIC, { 7, 7, 246, 84 }, 0, "" },
    { Kind::Text, IDC_RESOURCE1_STATIC, { 15, 20, 64, 8 }, 0, "" },
    { Kind::Edit, IDC_RESOURCE1_EDIT, { 86, 18, 40, 14 }, kDigits, "" },
    { Kind::Spin, IDC_RESOURCE1_SPIN, { 116, 18, 9, 14 }, kInsideEdit, "" },
    { Kind::Text, IDC_RESOURCE2_STATIC, { 15, 37, 64, 8 }, 0, "" },
    { Kind::Edit, IDC_RESOURCE2_EDIT, { 86, 35, 40, 14 }, kDigits, "" },
    { Kind::Spin, IDC_RESOURCE2_SPIN, { 116, 35, 9, 14 }, kInsideEdit, "" },
    { Kind::Text, IDC_RESOURCE3_STATIC, { 15, 54, 64, 8 }, 0, "" },
    { Kind::Edit, IDC_RESOURCE3_EDIT, { 86, 52, 40, 14 }, kDigits, "" },
    { Kind::Spin, IDC_RESOURCE3_SPIN, { 116, 52, 9, 14 }, kInsideEdit, "" },
    { Kind::Text, IDC_RESOURCE4_STATIC, { 15, 71, 64, 8 }, 0, "" },
    { Kind::Edit, IDC_RESOURCE4_EDIT, { 86, 69, 40, 14 }, kDigits, "" },
    { Kind::Spin, IDC_RESOURCE4_SPIN, { 116, 69, 9, 14 }, kInsideEdit, "" },
    { Kind::Text, IDC_RESOURCE5_STATIC, { 133, 20, 64, 8 }, 0, "" },
    { Kind::Edit, IDC_RESOURCE5_EDIT, { 204, 18, 40, 14 }, kDigits, "" },
    { Kind::Spin, IDC_RESOURCE5_SPIN, { 234, 18, 9, 14 }, kInsideEdit, "" },
    { Kind::Text, IDC_RESOURCE6_STATIC, { 133, 37, 64, 8 }, 0, "" },
    { Kind::Edit, IDC_RESOURCE6_EDIT, { 204, 35, 40, 14 }, kDigits, "" },
    { Kind::Spin, IDC_RESOURCE6_SPIN, { 234, 35, 9, 14 }, kInsideEdit, "" },
    { Kind::Text, IDC_RESOURCE7_STATIC, { 133, 54, 64, 8 }, 0, "" },
    { Kind::Edit, IDC_RESOURCE7_EDIT, { 204, 52, 40, 14 }, kDigits, "" },
    { Kind::Spin, IDC_RESOURCE7_SPIN, { 234, 52, 9, 14 }, kInsideEdit, "" },
    { Kind::Text, IDC_ARTIFACT_STATIC, { 7, 99, 50, 8 }, 0, "" },
    { Kind::Combo, IDC_ARTIFACT_COMBO, { 64, 97, 189, 96 }, kSorted, "" },
};

const ControlTemplate kArmy[] = {
    { Kind::Text, IDC_TYPE_STATIC, { 48, 0, 141, 8 }, 0, "" },
    { Kind::Text, IDC_QUANTITY_STATIC, { 196, 0, 50, 8 }, 0, "" },
    { Kind::Text, IDC_SLOT1_STATIC, { 0, 13, 41, 9 }, 0, "" },
    { Kind::Combo, IDC_TYPE_COMBO1, { 48, 12, 141, 96 }, 0, "" },
    { Kind::Edit, IDC_QTY_EDIT1, { 196, 13, 50, 12 }, kDigits, "" },
    { Kind::Spin, IDC_QTY_SPIN1, { 236, 12, 9, 12 }, kInsideEdit, "" },
    { Kind::Text, IDC_SLOT2_STATIC, { 0, 29, 41, 9 }, 0, "" },
    { Kind::Combo, IDC_TYPE_COMBO2, { 48, 28, 141, 96 }, 0, "" },
    { Kind::Edit, IDC_QTY_EDIT2, { 196, 29, 50, 12 }, kDigits, "" },
    { Kind::Spin, IDC_QTY_SPIN2, { 236, 28, 9, 12 }, kInsideEdit, "" },
    { Kind::Text, IDC_SLOT3_STATIC, { 0, 45, 41, 9 }, 0, "" },
    { Kind::Combo, IDC_TYPE_COMBO3, { 48, 44, 141, 96 }, 0, "" },
    { Kind::Edit, IDC_QTY_EDIT3, { 196, 45, 50, 12 }, kDigits, "" },
    { Kind::Spin, IDC_QTY_SPIN3, { 236, 44, 9, 12 }, kInsideEdit, "" },
    { Kind::Text, IDC_SLOT4_STATIC, { 0, 61, 41, 9 }, 0, "" },
    { Kind::Combo, IDC_TYPE_COMBO4, { 48, 60, 141, 96 }, 0, "" },
    { Kind::Edit, IDC_QTY_EDIT4, { 196, 61, 50, 12 }, kDigits, "" },
    { Kind::Spin, IDC_QTY_SPIN4, { 236, 60, 9, 12 }, kInsideEdit, "" },
    { Kind::Text, IDC_SLOT5_STATIC, { 0, 77, 41, 9 }, 0, "" },
    { Kind::Combo, IDC_TYPE_COMBO5, { 48, 76, 141, 96 }, 0, "" },
    { Kind::Edit, IDC_QTY_EDIT5, { 196, 77, 50, 12 }, kDigits, "" },
    { Kind::Spin, IDC_QTY_SPIN5, { 236, 76, 9, 12 }, kInsideEdit, "" },
    { Kind::Text, IDC_SLOT6_STATIC, { 0, 93, 41, 9 }, 0, "" },
    { Kind::Combo, IDC_TYPE_COMBO6, { 48, 92, 141, 96 }, 0, "" },
    { Kind::Edit, IDC_QTY_EDIT6, { 196, 93, 50, 12 }, kDigits, "" },
    { Kind::Spin, IDC_QTY_SPIN6, { 236, 92, 9, 12 }, kInsideEdit, "" },
    { Kind::Text, IDC_SLOT7_STATIC, { 0, 109, 41, 9 }, 0, "" },
    { Kind::Combo, IDC_TYPE_COMBO7, { 48, 108, 141, 96 }, 0, "" },
    { Kind::Edit, IDC_QTY_EDIT7, { 196, 109, 50, 12 }, kDigits, "" },
    { Kind::Spin, IDC_QTY_SPIN7, { 236, 108, 9, 12 }, kInsideEdit, "" },
};

const ControlTemplate kTreasurePropsGuardians[] = {
    { Kind::CheckBox, IDC_CUSTOMIZE_CHECK, { 7, 7, 246, 10 }, kTabStop, "" },
    { Kind::Text, IDC_FRAME, { 7, 22, 246, 121 }, kFrame, "" },
};

const ControlTemplate kArtifactPropsGeneral[] = {
    { Kind::Text, IDC_TYPE_STATIC, { 7, 7, 40, 8 }, 0, "" },
    { Kind::Text, IDC_ARTIFACT_TYPE_STATIC, { 54, 7, 199, 8 }, 0, "" },
    { Kind::Text, IDC_MESSAGE_STATIC, { 7, 18, 246, 8 }, 0, "" },
    { Kind::Edit, IDC_MESSAGE_EDIT, { 7, 28, 246, 62 }, kLines | kEnterIsText, "" },
    { Kind::Text, IDC_NOTE_STATIC, { 7, 94, 246, 40 }, 0, "" },
};

const ControlTemplate kSpellScrollPropsGeneral[] = {
    { Kind::Text, IDC_TYPE_STATIC, { 7, 7, 40, 8 }, 0, "" },
    { Kind::Text, IDC_ARTIFACT_TYPE_STATIC, { 54, 7, 199, 8 }, 0, "" },
    { Kind::Text, IDC_SPELL_STATIC, { 7, 20, 40, 8 }, 0, "" },
    { Kind::Combo, IDC_SCROLL_SPELL_COMBO, { 54, 18, 160, 96 }, kSorted, "" },
    { Kind::Text, IDC_MESSAGE_STATIC, { 7, 33, 246, 8 }, 0, "" },
    { Kind::Edit, IDC_MESSAGE_EDIT, { 7, 43, 246, 62 }, kLines | kEnterIsText, "" },
    { Kind::Text, IDC_NOTE_STATIC, { 7, 110, 246, 40 }, 0, "" },
};

const ControlTemplate kResourcePropsGeneral[] = {
    { Kind::Text, IDC_TYPE_STATIC, { 7, 7, 50, 8 }, 0, "" },
    { Kind::Text, IDC_RESOURCE_TYPE_STATIC, { 64, 7, 189, 8 }, 0, "" },
    { Kind::Group, IDC_QUANTITY_STATIC, { 7, 18, 246, 47 }, 0, "" },
    { Kind::RadioButton, IDC_RANDOM_QTY_RADIO, { 15, 30, 70, 10 }, kGroupStart, "" },
    { Kind::RadioButton, IDC_CUSTOM_QTY_RADIO, { 92, 30, 70, 10 }, 0, "" },
    { Kind::Edit, IDC_QUANTITY_EDIT, { 166, 28, 40, 14 }, kDigits | kGroupStart, "" },
    { Kind::Spin, IDC_QUANTITY_SPIN, { 196, 28, 9, 14 }, kInsideEdit, "" },
    { Kind::Text, IDC_QUANTITY_NOTE_STATIC, { 14, 44, 230, 16 }, 0, "" },
    { Kind::Text, IDC_MESSAGE_STATIC, { 7, 68, 246, 8 }, 0, "" },
    { Kind::Edit, IDC_MESSAGE_EDIT, { 7, 78, 246, 62 }, kLines | kEnterIsText, "" },
    { Kind::Text, IDC_NOTE_STATIC, { 7, 144, 246, 40 }, 0, "" },
};

const ControlTemplate kBlackBoxPropsGeneral[] = {
    { Kind::Text, IDC_MESSAGE_STATIC, { 7, 7, 246, 8 }, 0, "" },
    { Kind::Edit, IDC_MESSAGE_EDIT, { 7, 18, 246, 62 }, kLines | kEnterIsText, "" },
};

const ControlTemplate kBlackBoxPropsContents[] = {
    { Kind::Text, IDC_CATEGORY_STATIC, { 7, 9, 60, 8 }, 0, "" },
    { Kind::Combo, IDC_CATEGORY_COMBO, { 74, 7, 140, 96 }, 0, "" },
    { Kind::Line, IDC_STATIC, { 7, 24, 246, 1 }, 0, "" },
    { Kind::Text, IDC_FRAME, { 7, 30, 246, 126 }, kFrame, "" },
};

const ControlTemplate kExperienceBonus[] = {
    { Kind::Text, IDC_EXPERIENCE_BONUS_STATIC, { 0, 3, 100, 8 }, 0, "" },
    { Kind::Edit, IDC_EXPERIENCE_BONUS_EDIT, { 107, 0, 50, 14 }, kDigits, "" },
    { Kind::Spin, IDC_EXPERIENCE_BONUS_SPIN, { 147, 0, 10, 14 }, kInsideEdit, "" },
};

const ControlTemplate kManaBonus[] = {
    { Kind::Text, IDC_MANA_BONUS_STATIC, { 0, 3, 90, 8 }, 0, "" },
    { Kind::Edit, IDC_MANA_BONUS_EDIT, { 97, 0, 40, 14 }, kDigits, "" },
    { Kind::Spin, IDC_MANA_BONUS_SPIN, { 127, 0, 9, 14 }, kInsideEdit, "" },
    { Kind::RadioButton, IDC_GIVE_MANA_RADIO, { 144, 2, 50, 10 }, kGroupStart, "" },
    { Kind::RadioButton, IDC_TAKE_MANA_RADIO, { 196, 1, 50, 10 }, 0, "" },
};

const ControlTemplate kMoraleBonus[] = {
    { Kind::Group, IDC_MORALE_BONUS_STATIC, { 0, 0, 70, 100 }, kGroupStart, "" },
    { Kind::RadioButton, IDC_NONE_RADIO, { 8, 12, 53, 8 }, kGroupStart, "" },
    { Kind::RadioButton, IDC_PLUS_ONE_RADIO, { 8, 24, 53, 8 }, 0, "" },
    { Kind::RadioButton, IDC_PLUS_TWO_RADIO, { 8, 36, 53, 8 }, 0, "" },
    { Kind::RadioButton, IDC_PLUS_THREE_RADIO, { 8, 48, 53, 8 }, 0, "" },
    { Kind::RadioButton, IDC_MINUS_ONE_RADIO, { 8, 60, 53, 8 }, 0, "" },
    { Kind::RadioButton, IDC_MINUS_TWO_RADIO, { 8, 72, 53, 8 }, 0, "" },
    { Kind::RadioButton, IDC_MINUS_THREE_RADIO, { 8, 84, 53, 8 }, 0, "" },
};

const ControlTemplate kLuckBonus[] = {
    { Kind::Group, IDC_LUCK_BONUS_STATIC, { 0, 0, 70, 100 }, kGroupStart, "" },
    { Kind::RadioButton, IDC_NONE_RADIO, { 8, 12, 53, 8 }, kGroupStart, "" },
    { Kind::RadioButton, IDC_PLUS_ONE_RADIO, { 8, 24, 53, 8 }, 0, "" },
    { Kind::RadioButton, IDC_PLUS_TWO_RADIO, { 8, 36, 53, 8 }, 0, "" },
    { Kind::RadioButton, IDC_PLUS_THREE_RADIO, { 8, 48, 53, 8 }, 0, "" },
    { Kind::RadioButton, IDC_MINUS_ONE_RADIO, { 8, 60, 53, 8 }, 0, "" },
    { Kind::RadioButton, IDC_MINUS_TWO_RADIO, { 8, 72, 53, 8 }, 0, "" },
    { Kind::RadioButton, IDC_MINUS_THREE_RADIO, { 8, 84, 53, 8 }, 0, "" },
};

const ControlTemplate kResourceQuantities[] = {
    { Kind::Text, IDC_RESOURCE1_STATIC, { 0, 2, 50, 8 }, 0, "" },
    { Kind::Edit, IDC_RESOURCE1_EDIT, { 58, 0, 40, 14 }, kDigits, "" },
    { Kind::Spin, IDC_RESOURCE1_SPIN, { 88, 0, 9, 14 }, kInsideEdit, "" },
    { Kind::RadioButton, IDC_RESOURCE1_GIVE_RADIO, { 104, 2, 50, 10 }, kGroupStart, "" },
    { Kind::RadioButton, IDC_RESOURCE1_TAKE_RADIO, { 156, 2, 50, 10 }, 0, "" },
    { Kind::Text, IDC_RESOURCE2_STATIC, { 0, 18, 50, 8 }, 0, "" },
    { Kind::Edit, IDC_RESOURCE2_EDIT, { 58, 16, 40, 14 }, kDigits, "" },
    { Kind::Spin, IDC_RESOURCE2_SPIN, { 88, 16, 9, 14 }, kInsideEdit, "" },
    { Kind::RadioButton, IDC_RESOURCE2_GIVE_RADIO, { 104, 18, 50, 10 }, kGroupStart, "" },
    { Kind::RadioButton, IDC_RESOURCE2_TAKE_RADIO, { 156, 18, 50, 10 }, 0, "" },
    { Kind::Text, IDC_RESOURCE3_STATIC, { 0, 34, 50, 8 }, 0, "" },
    { Kind::Edit, IDC_RESOURCE3_EDIT, { 58, 32, 40, 14 }, kDigits, "" },
    { Kind::Spin, IDC_RESOURCE3_SPIN, { 88, 32, 9, 14 }, kInsideEdit, "" },
    { Kind::RadioButton, IDC_RESOURCE3_GIVE_RADIO, { 104, 34, 50, 10 }, kGroupStart, "" },
    { Kind::RadioButton, IDC_RESOURCE3_TAKE_RADIO, { 156, 34, 50, 10 }, 0, "" },
    { Kind::Text, IDC_RESOURCE4_STATIC, { 0, 50, 50, 8 }, 0, "" },
    { Kind::Edit, IDC_RESOURCE4_EDIT, { 58, 48, 40, 14 }, kDigits, "" },
    { Kind::Spin, IDC_RESOURCE4_SPIN, { 88, 48, 9, 14 }, kInsideEdit, "" },
    { Kind::RadioButton, IDC_RESOURCE4_GIVE_RADIO, { 104, 50, 50, 10 }, kGroupStart, "" },
    { Kind::RadioButton, IDC_RESOURCE4_TAKE_RADIO, { 156, 50, 50, 10 }, 0, "" },
    { Kind::Text, IDC_RESOURCE5_STATIC, { 0, 66, 50, 8 }, 0, "" },
    { Kind::Edit, IDC_RESOURCE5_EDIT, { 58, 64, 40, 14 }, kDigits, "" },
    { Kind::Spin, IDC_RESOURCE5_SPIN, { 88, 64, 9, 14 }, kInsideEdit, "" },
    { Kind::RadioButton, IDC_RESOURCE5_GIVE_RADIO, { 104, 66, 50, 10 }, kGroupStart, "" },
    { Kind::RadioButton, IDC_RESOURCE5_TAKE_RADIO, { 156, 66, 50, 10 }, 0, "" },
    { Kind::Text, IDC_RESOURCE6_STATIC, { 0, 82, 50, 8 }, 0, "" },
    { Kind::Edit, IDC_RESOURCE6_EDIT, { 58, 80, 40, 14 }, kDigits, "" },
    { Kind::Spin, IDC_RESOURCE6_SPIN, { 88, 80, 9, 14 }, kInsideEdit, "" },
    { Kind::RadioButton, IDC_RESOURCE6_GIVE_RADIO, { 104, 82, 50, 10 }, kGroupStart, "" },
    { Kind::RadioButton, IDC_RESOURCE6_TAKE_RADIO, { 156, 82, 50, 10 }, 0, "" },
    { Kind::Text, IDC_RESOURCE7_STATIC, { 0, 98, 50, 8 }, 0, "" },
    { Kind::Edit, IDC_RESOURCE7_EDIT, { 58, 96, 40, 14 }, kDigits, "" },
    { Kind::Spin, IDC_RESOURCE7_SPIN, { 88, 96, 9, 14 }, kInsideEdit, "" },
    { Kind::RadioButton, IDC_RESOURCE7_GIVE_RADIO, { 104, 98, 50, 10 }, kGroupStart, "" },
    { Kind::RadioButton, IDC_RESOURCE7_TAKE_RADIO, { 156, 98, 50, 10 }, 0, "" },
};

const ControlTemplate kPrimarySkillBonuses[] = {
    { Kind::Text, IDC_ATTACK_BONUS_STATIC, { 0, 2, 71, 8 }, 0, "" },
    { Kind::Edit, IDC_ATTACK_EDIT, { 79, 0, 40, 14 }, kDigits, "" },
    { Kind::Spin, IDC_ATTACK_SPIN, { 109, 0, 9, 14 }, kInsideEdit, "" },
    { Kind::Text, IDC_DEFENSE_BONUS_STATIC, { 0, 18, 71, 8 }, 0, "" },
    { Kind::Edit, IDC_DEFENSE_EDIT, { 79, 16, 40, 14 }, kDigits, "" },
    { Kind::Spin, IDC_DEFENSE_SPIN, { 109, 16, 9, 14 }, kInsideEdit, "" },
    { Kind::Text, IDC_SPELL_POWER_BONUS_STATIC, { 126, 2, 71, 8 }, 0, "" },
    { Kind::Edit, IDC_SPELL_POWER_EDIT, { 204, 0, 40, 14 }, kDigits, "" },
    { Kind::Spin, IDC_SPELL_POWER_SPIN, { 234, 0, 9, 14 }, kInsideEdit, "" },
    { Kind::Text, IDC_KNOWLEDGE_BONUS_STATIC, { 126, 18, 71, 8 }, 0, "" },
    { Kind::Edit, IDC_KNOWLEDGE_EDIT, { 204, 16, 40, 14 }, kDigits, "" },
    { Kind::Spin, IDC_KNOWLEDGE_SPIN, { 234, 16, 9, 14 }, kInsideEdit, "" },
};

const ControlTemplate kSecondarySkillsContents[] = {
    { Kind::Text, IDC_SECONDARY_SKILL_STATIC, { 0, 0, 171, 10 }, kFrame, "" },
    { Kind::Text, IDC_MASTERY_STATIC, { 171, 0, 74, 10 }, kFrame, "" },
    { Kind::List, IDC_SEC_SKILLS_LIST, { 0, 10, 246, 95 }, 0, "" },
    { Kind::PushButton, IDC_SEC_SKILLS_ADD_BUTTON, { 0, 112, 57, 14 }, 0, "" },
    { Kind::PushButton, IDC_SEC_SKILLS_EDIT_BUTTON, { 63, 112, 57, 14 }, 0, "" },
    { Kind::PushButton, IDC_SEC_SKILLS_REMOVE_BUTTON, { 126, 112, 57, 14 }, 0, "" },
    { Kind::PushButton, IDC_SEC_SKILLS_REMOVE_ALL_BUTTON, { 188, 112, 57, 14 }, 0, "" },
};

const ControlTemplate kEditSecondarySkill[] = {
    { Kind::Text, IDC_TYPE_STATIC, { 7, 9, 47, 8 }, 0, "" },
    { Kind::Combo, IDC_TYPE_COMBO, { 61, 7, 146, 96 }, 0, "" },
    { Kind::Group, IDC_MASTERY_STATIC, { 7, 22, 200, 29 }, 0, "" },
    { Kind::RadioButton, IDC_BASIC_RADIO, { 15, 34, 57, 10 }, kGroupStart, "" },
    { Kind::RadioButton, IDC_ADVANCED_RADIO, { 79, 34, 57, 10 }, 0, "" },
    { Kind::RadioButton, IDC_EXPERT_RADIO, { 143, 34, 57, 10 }, 0, "" },
    { Kind::PushButton, IDOK, { 7, 58, 64, 14 }, kDefault, "" },
    { Kind::PushButton, IDCANCEL, { 75, 58, 64, 14 }, 0, "" },
    { Kind::PushButton, ID_HELP, { 143, 58, 64, 14 }, 0, "" },
};

const ControlTemplate kArtifactsContents[] = {
    { Kind::Text, IDC_ARTIFACTS_STATIC, { 0, 0, 246, 10 }, kFrame, "" },
    { Kind::List, IDC_ARTIFACT_LIST, { 0, 10, 246, 95 }, kColumns, "" },
    { Kind::PushButton, IDC_ARTIFACTS_ADD_BUTTON, { 0, 112, 57, 14 }, 0, "" },
    { Kind::PushButton, IDC_ARTIFACTS_EDIT_BUTTON, { 63, 112, 57, 14 }, 0, "" },
    { Kind::PushButton, IDC_ARTIFACTS_REMOVE_BUTTON, { 126, 112, 57, 14 }, 0, "" },
    { Kind::PushButton, IDC_ARTIFACTS_REMOVE_ALL_BUTTON, { 188, 112, 57, 14 }, 0, "" },
};

const ControlTemplate kSelectArtifact[] = {
    { Kind::List, IDC_ARTIFACT_LIST, { 7, 7, 115, 92 }, kSorted, "" },
    { Kind::PushButton, IDOK, { 129, 7, 64, 14 }, kDefault, "" },
    { Kind::PushButton, IDCANCEL, { 129, 24, 64, 14 }, 0, "" },
    { Kind::PushButton, ID_HELP, { 129, 41, 64, 14 }, 0, "" },
};

const ControlTemplate kSpellsContents[] = {
    { Kind::Text, IDC_CONTENTS_SPELLS_STATIC, { 0, 0, 246, 10 }, kFrame, "" },
    { Kind::List, IDC_SPELL_LIST, { 0, 10, 246, 95 }, kColumns, "" },
    { Kind::PushButton, IDC_SPELLS_ADD_BUTTON, { 0, 112, 57, 14 }, 0, "" },
    { Kind::PushButton, IDC_SPELLS_EDIT_BUTTON, { 63, 112, 57, 14 }, 0, "" },
    { Kind::PushButton, IDC_SPELLS_REMOVE_BUTTON, { 126, 112, 57, 14 }, 0, "" },
    { Kind::PushButton, IDC_SPELLS_REMOVE_ALL_BUTTON, { 188, 112, 57, 14 }, 0, "" },
};

const ControlTemplate kSelectSpell[] = {
    { Kind::List, IDC_SPELL_LIST, { 7, 7, 115, 92 }, kSorted, "" },
    { Kind::PushButton, IDOK, { 129, 7, 64, 14 }, kDefault, "" },
    { Kind::PushButton, IDCANCEL, { 129, 24, 64, 14 }, 0, "" },
    { Kind::PushButton, ID_HELP, { 129, 41, 64, 14 }, 0, "" },
};

const ControlTemplate kEditCreatureStack[] = {
    { Kind::Text, IDC_TYPE_STATIC, { 7, 9, 50, 8 }, 0, "" },
    { Kind::Combo, IDC_TYPE_COMBO, { 64, 7, 143, 96 }, 0, "" },
    { Kind::Text, IDC_QUANTITY_STATIC, { 7, 25, 50, 8 }, 0, "" },
    { Kind::Edit, IDC_STACK_QUANTITY_EDIT, { 64, 22, 40, 14 }, kDigits, "" },
    { Kind::Spin, IDC_STACK_QUANTITY_SPIN, { 95, 22, 9, 14 }, kInsideEdit, "" },
    { Kind::PushButton, IDOK, { 7, 42, 64, 14 }, kDefault, "" },
    { Kind::PushButton, IDCANCEL, { 75, 42, 64, 14 }, 0, "" },
    { Kind::PushButton, ID_HELP, { 143, 42, 64, 14 }, 0, "" },
};

const ControlTemplate kCreaturesContents[] = {
    { Kind::Text, IDC_CREATURE_TYPE_STATIC, { 0, 0, 171, 10 }, kFrame, "" },
    { Kind::Text, IDC_QUANTITY_STATIC, { 171, 0, 74, 10 }, kFrame, "" },
    { Kind::List, IDC_CREATURES_LIST, { 0, 10, 246, 95 }, 0, "" },
    { Kind::PushButton, IDC_CREATURES_ADD_BUTTON, { 0, 112, 57, 14 }, 0, "" },
    { Kind::PushButton, IDC_CREATURES_EDIT_BUTTON, { 63, 112, 57, 14 }, 0, "" },
    { Kind::PushButton, IDC_CREATURES_REMOVE_BUTTON, { 126, 112, 57, 14 }, 0, "" },
    { Kind::PushButton, IDC_CREATURES_REMOVE_ALL_BUTTON, { 188, 112, 57, 14 }, 0, "" },
};

const ControlTemplate kEventPropsGeneral[] = {
    { Kind::Text, IDC_MESSAGE_STATIC, { 7, 7, 246, 8 }, 0, "" },
    { Kind::Edit, IDC_MESSAGE_EDIT, { 7, 17, 246, 62 }, kLines | kEnterIsText, "" },
    { Kind::Group, IDC_EVENT_ALLOWED_PLAYERS_STATIC, { 7, 82, 246, 38 }, 0, "" },
    { Kind::CheckBox, IDC_EVENT_PLAYER1_CHECK, { 15, 92, 52, 10 }, kTabStop, "" },
    { Kind::CheckBox, IDC_EVENT_PLAYER2_CHECK, { 15, 104, 52, 10 }, kTabStop, "" },
    { Kind::CheckBox, IDC_EVENT_PLAYER3_CHECK, { 74, 92, 52, 10 }, kTabStop, "" },
    { Kind::CheckBox, IDC_EVENT_PLAYER4_CHECK, { 74, 104, 52, 10 }, kTabStop, "" },
    { Kind::CheckBox, IDC_EVENT_PLAYER5_CHECK, { 133, 92, 52, 10 }, kTabStop, "" },
    { Kind::CheckBox, IDC_EVENT_PLAYER6_CHECK, { 133, 104, 52, 10 }, kTabStop, "" },
    { Kind::CheckBox, IDC_EVENT_PLAYER7_CHECK, { 192, 92, 52, 10 }, kTabStop, "" },
    { Kind::CheckBox, IDC_EVENT_PLAYER8_CHECK, { 192, 104, 52, 10 }, kTabStop, "" },
    { Kind::CheckBox, IDC_EVENT_COMPUTER_CHECK, { 7, 123, 246, 10 }, kTabStop, "" },
    { Kind::CheckBox, IDC_EVENT_CANCEL_CHECK, { 7, 135, 246, 10 }, kTabStop, "" },
};

const ControlTemplate kEditTimedEventGeneral[] = {
    { Kind::Text, IDC_EVENT_NAME_STATIC, { 7, 7, 246, 8 }, 0, "" },
    { Kind::Edit, IDC_EVENT_NAME_EDIT, { 7, 17, 246, 14 }, 0, "" },
    { Kind::Text, IDC_MESSAGE_STATIC, { 7, 34, 246, 8 }, 0, "" },
    { Kind::Edit, IDC_MESSAGE_EDIT, { 7, 44, 246, 62 }, kLines | kEnterIsText, "" },
    { Kind::Group, IDC_EVENT_ALLOWED_PLAYERS_STATIC, { 7, 109, 246, 38 }, 0, "" },
    { Kind::CheckBox, IDC_EVENT_PLAYER1_CHECK, { 15, 119, 52, 10 }, kTabStop, "" },
    { Kind::CheckBox, IDC_EVENT_PLAYER2_CHECK, { 15, 131, 52, 10 }, kTabStop, "" },
    { Kind::CheckBox, IDC_EVENT_PLAYER3_CHECK, { 74, 119, 52, 10 }, kTabStop, "" },
    { Kind::CheckBox, IDC_EVENT_PLAYER4_CHECK, { 74, 131, 52, 10 }, kTabStop, "" },
    { Kind::CheckBox, IDC_EVENT_PLAYER5_CHECK, { 133, 119, 52, 10 }, kTabStop, "" },
    { Kind::CheckBox, IDC_EVENT_PLAYER6_CHECK, { 133, 131, 52, 10 }, kTabStop, "" },
    { Kind::CheckBox, IDC_EVENT_PLAYER7_CHECK, { 192, 119, 52, 10 }, kTabStop, "" },
    { Kind::CheckBox, IDC_EVENT_PLAYER8_CHECK, { 192, 131, 52, 10 }, kTabStop, "" },
    { Kind::CheckBox, IDC_EVENT_HUMAN_CHECK, { 7, 150, 246, 10 }, kTabStop, "" },
    { Kind::CheckBox, IDC_EVENT_COMPUTER_CHECK, { 7, 162, 246, 10 }, kTabStop, "" },
    { Kind::Text, IDC_EVENT_FIRST_OCCURENCE_STATIC, { 7, 177, 116, 8 }, 0, "" },
    { Kind::Edit, IDC_EVENT_FIRST_OCCURENCE_EDIT, { 130, 175, 40, 14 }, kDigits, "" },
    { Kind::Spin, IDC_EVENT_FIRST_OCCURENCE_SPIN, { 160, 175, 9, 14 }, kInsideEdit, "" },
    { Kind::Text, IDC_EVENT_SUBSEQUENT_STATIC, { 7, 193, 116, 8 }, 0, "" },
    { Kind::Combo, IDC_EVENT_SUBSEQUENT_COMBO, { 130, 191, 123, 104 }, 0, "" },
};

const ControlTemplate kResourcesContents[] = {
    { Kind::Text, IDC_FRAME, { 0, 0, 206, 110 }, kFrame, "" },
};

const ControlTemplate kEditTimedEventResources[] = {
    { Kind::Text, IDC_FRAME, { 7, 7, 206, 110 }, kFrame, "" },
};

const ControlTemplate kTownPropsTimedEvents[] = {
    { Kind::Text, IDC_EVENTS_STATIC, { 7, 7, 246, 8 }, 0, "" },
    { Kind::List, IDC_TOWN_EVENTS_LIST, { 7, 17, 246, 115 }, 0, "" },
    { Kind::PushButton, IDC_EVENTS_ADD_BUTTON, { 7, 139, 57, 14 }, 0, "" },
    { Kind::PushButton, IDC_EVENTS_EDIT_BUTTON, { 70, 139, 57, 14 }, 0, "" },
    { Kind::PushButton, IDC_EVENTS_REMOVE_BUTTON, { 133, 139, 57, 14 }, 0, "" },
    { Kind::PushButton, IDC_EVENTS_REMOVE_ALL_BUTTON, { 196, 139, 57, 14 }, 0, "" },
    { Kind::PushButton, IDC_EVENTS_MOVE_UP_BUTTON, { 7, 157, 120, 14 }, 0, "" },
    { Kind::PushButton, IDC_EVENTS_MOVE_DOWN_BUTTON, { 133, 157, 120, 14 }, 0, "" },
};

const ControlTemplate kEditTownEventBuildings[] = {
    { Kind::Text, IDC_BUILDING_TREE_STATIC, { 7, 7, 173, 8 }, 0, "" },
    { Kind::Tree, IDC_BUILDING_TREE, { 7, 18, 173, 185 }, kTabStop, "" },
    { Kind::CheckBox, IDC_BUILD_CHECK, { 187, 18, 66, 10 }, kTabStop, "" },
};

const ControlTemplate kEditTownEventCreatures[] = {
    { Kind::Text, IDC_GENERATOR_NO_STATIC, { 7, 7, 187, 8 }, 0, "" },
    { Kind::Text, IDC_GENERATOR1_STATIC, { 7, 22, 169, 8 }, 0, "&1 (%s/%s):" },
    { Kind::Edit, IDC_QTY_EDIT1, { 203, 19, 50, 14 }, kDigits, "" },
    { Kind::Spin, IDC_QTY_SPIN1, { 243, 19, 10, 14 }, kInsideEdit, "" },
    { Kind::Text, IDC_QUANTITY_STATIC, { 203, 7, 50, 8 }, 0, "" },
    { Kind::Text, IDC_GENERATOR2_STATIC, { 7, 40, 169, 8 }, 0, "&2 (%s/%s):" },
    { Kind::Edit, IDC_QTY_EDIT2, { 203, 37, 50, 14 }, kDigits, "" },
    { Kind::Spin, IDC_QTY_SPIN2, { 243, 37, 10, 14 }, kInsideEdit, "" },
    { Kind::Text, IDC_GENERATOR3_STATIC, { 7, 58, 169, 8 }, 0, "&3 (%s/%s):" },
    { Kind::Edit, IDC_QTY_EDIT3, { 203, 55, 50, 14 }, kDigits, "" },
    { Kind::Spin, IDC_QTY_SPIN3, { 243, 55, 10, 14 }, kInsideEdit, "" },
    { Kind::Text, IDC_GENERATOR4_STATIC, { 7, 76, 169, 8 }, 0, "&4 (%s/%s):" },
    { Kind::Edit, IDC_QTY_EDIT4, { 203, 73, 50, 14 }, kDigits, "" },
    { Kind::Spin, IDC_QTY_SPIN4, { 243, 73, 10, 14 }, kInsideEdit, "" },
    { Kind::Text, IDC_GENERATOR5_STATIC, { 7, 94, 169, 8 }, 0, "&5 (%s/%s):" },
    { Kind::Edit, IDC_QTY_EDIT5, { 203, 91, 50, 14 }, kDigits, "" },
    { Kind::Spin, IDC_QTY_SPIN5, { 243, 91, 10, 14 }, kInsideEdit, "" },
    { Kind::Text, IDC_GENERATOR6_STATIC, { 7, 112, 169, 8 }, 0, "&6 (%s/%s):" },
    { Kind::Edit, IDC_QTY_EDIT6, { 203, 109, 50, 14 }, kDigits, "" },
    { Kind::Spin, IDC_QTY_SPIN6, { 243, 109, 10, 14 }, kInsideEdit, "" },
    { Kind::Text, IDC_GENERATOR7_STATIC, { 7, 130, 169, 8 }, 0, "&7 (%s/%s):" },
    { Kind::Edit, IDC_QTY_EDIT7, { 203, 127, 50, 14 }, kDigits, "" },
    { Kind::Spin, IDC_QTY_SPIN7, { 243, 127, 10, 14 }, kInsideEdit, "" },
    { Kind::Text, IDC_NOTE_STATIC, { 7, 144, 246, 40 }, 0, "" },
};

const ControlTemplate kRewardExperience[] = {
    { Kind::Text, IDC_REWARD_EXPERIENCE_STATIC, { 0, 3, 82, 8 }, 0, "" },
    { Kind::Edit, IDC_EXPERIENCE_BONUS_EDIT, { 89, 0, 40, 14 }, kDigits, "" },
    { Kind::Spin, IDC_EXPERIENCE_BONUS_SPIN, { 119, 0, 9, 14 }, kInsideEdit, "" },
};

const ControlTemplate kRewardMana[] = {
    { Kind::Text, IDC_REWARD_MANA_STATIC, { 0, 3, 82, 8 }, 0, "" },
    { Kind::Edit, IDC_MANA_BONUS_EDIT, { 89, 0, 40, 14 }, kDigits, "" },
    { Kind::Spin, IDC_MANA_BONUS_SPIN, { 119, 0, 9, 14 }, kInsideEdit, "" },
};

const ControlTemplate kRewardMorale[] = {
    { Kind::Text, IDC_REWARD_MORALE_STATIC, { 0, 1, 82, 8 }, 0, "" },
    { Kind::RadioButton, IDC_PLUS_ONE_RADIO, { 89, 0, 24, 10 }, kGroupStart, "+1" },
    { Kind::RadioButton, IDC_PLUS_TWO_RADIO, { 117, 0, 24, 10 }, 0, "+2" },
    { Kind::RadioButton, IDC_PLUS_THREE_RADIO, { 145, 0, 24, 10 }, 0, "+3" },
};

const ControlTemplate kRewardLuck[] = {
    { Kind::Text, IDC_REWARD_LUCK_STATIC, { 0, 1, 82, 8 }, 0, "" },
    { Kind::RadioButton, IDC_PLUS_ONE_RADIO, { 89, 0, 24, 10 }, kGroupStart, "+1" },
    { Kind::RadioButton, IDC_PLUS_TWO_RADIO, { 117, 0, 24, 10 }, 0, "+2" },
    { Kind::RadioButton, IDC_PLUS_THREE_RADIO, { 145, 0, 24, 10 }, 0, "+3" },
};

const ControlTemplate kRewardResource[] = {
    { Kind::Text, IDC_REWARD_RESOURCE_TYPE_STATIC, { 0, 2, 82, 8 }, 0, "" },
    { Kind::Combo, IDC_RESOURCE_COMBO, { 89, 0, 157, 72 }, 0, "" },
    { Kind::Text, IDC_QUEST_QUANTITY_STATIC, { 0, 18, 82, 8 }, 0, "" },
    { Kind::Edit, IDC_REWARD_QUANTITY_EDIT, { 89, 15, 40, 14 }, kDigits, "" },
    { Kind::Spin, IDC_REWARD_QUANTITY_SPIN, { 119, 15, 10, 14 }, kInsideEdit, "" },
};

const ControlTemplate kRewardPrimarySkill[] = {
    { Kind::Text, IDC_REWARD_PRIMARY_SKILL_STATIC, { 0, 2, 82, 8 }, 0, "" },
    { Kind::Combo, IDC_REWARD_PRIMARY_SKILL_COMBO, { 89, 0, 157, 48 }, 0, "" },
    { Kind::Text, IDC_REWARD_BONUS_STATIC, { 0, 18, 82, 8 }, 0, "" },
    { Kind::Edit, IDC_REWARD_BONUS_EDIT, { 89, 15, 40, 14 }, kDigits, "" },
    { Kind::Spin, IDC_REWARD_BONUS_SPIN, { 119, 15, 10, 14 }, kInsideEdit, "" },
};

const ControlTemplate kRewardSecondarySkill[] = {
    { Kind::Text, IDC_REWARD_SECONDARY_SKILL_STATIC, { 0, 2, 82, 8 }, 0, "" },
    { Kind::Combo, IDC_REWARD_SECONDARY_SKILL_COMBO, { 89, 0, 157, 96 }, 0, "" },
    { Kind::Text, IDC_REWARD_MASTERY_STATIC, { 0, 17, 82, 8 }, 0, "" },
    { Kind::Combo, IDC_REWARD_MASTERY_COMBO, { 89, 15, 157, 40 }, 0, "" },
};

const ControlTemplate kRewardArtifact[] = {
    { Kind::Text, IDC_REWARD_ARTIFACT_STATIC, { 0, 2, 82, 8 }, 0, "" },
    { Kind::Combo, IDC_ARTIFACT_COMBO, { 89, 0, 157, 96 }, kSorted, "" },
};

const ControlTemplate kRewardSpell[] = {
    { Kind::Text, IDC_REWARD_SPELL_STATIC, { 0, 2, 82, 8 }, 0, "" },
    { Kind::Combo, IDC_SCROLL_SPELL_COMBO, { 89, 0, 157, 96 }, kSorted, "" },
};

const ControlTemplate kRewardCreature[] = {
    { Kind::Text, IDC_QUEST_CREATURE_TYPE_STATIC, { 0, 2, 80, 8 }, 0, "" },
    { Kind::Combo, IDC_CREATURE_COMBO, { 89, 0, 157, 96 }, 0, "" },
    { Kind::Text, IDC_QUEST_QUANTITY_STATIC, { 0, 18, 80, 8 }, 0, "" },
    { Kind::Edit, IDC_STACK_QUANTITY_EDIT, { 89, 15, 40, 14 }, kDigits, "" },
    { Kind::Spin, IDC_STACK_QUANTITY_SPIN, { 119, 15, 10, 14 }, kInsideEdit, "" },
};

const ControlTemplate kObjectProps[] = {
    { Kind::Text, IDC_NO_PROPERTIES_STATIC, { 7, 7, 172, 16 }, kCentered, "" },
    { Kind::PushButton, IDOK, { 26, 32, 64, 14 }, kDefault, "" },
    { Kind::PushButton, ID_HELP, { 94, 32, 64, 14 }, 0, "" },
};

const ControlTemplate kVictoryConditionGeneral[] = {
    { Kind::CheckBox, IDC_ALLOW_NORMAL_VICTORY_CHECK, { 0, 0, 245, 10 }, kGroupStart | kTabStop, "" },
    { Kind::CheckBox, IDC_APPLIES_TO_COMPUTER_CHECK, { 0, 12, 245, 10 }, kTabStop, "" },
};

const ControlTemplate kAquireArtifact[] = {
    { Kind::Text, IDC_ARTIFACT_STATIC, { 0, 15, 60, 8 }, 0, "" },
    { Kind::Combo, IDC_ARTIFACT_COMBO, { 67, 13, 179, 96 }, kSorted, "" },
    { Kind::Text, IDC_FRAME, { 0, 0, 246, 10 }, kFrame, "" },
};

const ControlTemplate kAccumulateCreatures[] = {
    { Kind::Text, IDC_FRAME, { 0, 0, 246, 22 }, kFrame, "" },
    { Kind::Text, IDC_CREATURE_TYPE_STATIC, { 0, 28, 60, 8 }, 0, "" },
    { Kind::Combo, IDC_CREATURE_COMBO, { 67, 26, 179, 96 }, 0, "" },
    { Kind::Text, IDC_QUANTITY_STATIC, { 0, 44, 60, 8 }, 0, "" },
    { Kind::Edit, IDC_QUANTITY_EDIT, { 67, 41, 40, 14 }, kDigits, "" },
    { Kind::Spin, IDC_QUANTITY_SPIN, { 97, 41, 10, 14 }, kInsideEdit, "" },
};

const ControlTemplate kAccumulateResources[] = {
    { Kind::Text, IDC_FRAME, { 0, 0, 246, 22 }, kFrame, "" },
    { Kind::Text, IDC_RESOURCE_TYPE_STATIC, { 0, 28, 60, 8 }, 0, "" },
    { Kind::Combo, IDC_RESOURCE_COMBO, { 67, 26, 100, 72 }, 0, "" },
    { Kind::Text, IDC_QUANTITY_STATIC, { 0, 44, 60, 8 }, 0, "" },
    { Kind::Edit, IDC_QUANTITY_EDIT, { 67, 41, 50, 14 }, 0, "" },
    { Kind::Spin, IDC_QUANTITY_SPIN, { 107, 41, 10, 14 }, kInsideEdit, "" },
};

const ControlTemplate kCaptureTown[] = {
    { Kind::Text, IDC_FRAME, { 0, 0, 246, 22 }, kFrame, "" },
    { Kind::Text, IDC_TOWN_STATIC, { 0, 28, 41, 8 }, 0, "" },
    { Kind::Combo, IDC_TOWN_COMBO, { 48, 26, 198, 96 }, 0, "" },
};

const ControlTemplate kDefeatHero[] = {
    { Kind::Text, IDC_HERO_STATIC, { 0, 2, 41, 8 }, 0, "" },
    { Kind::Combo, IDC_HERO_COMBO, { 48, 0, 198, 96 }, 0, "" },
};

const ControlTemplate kDefeatMonster[] = {
    { Kind::Text, IDC_FRAME, { 0, 0, 246, 10 }, kFrame, "" },
    { Kind::Text, IDC_MONSTER_STATIC, { 0, 16, 41, 8 }, 0, "" },
    { Kind::Combo, IDC_MONSTER_COMBO, { 48, 14, 198, 96 }, 0, "" },
};

const ControlTemplate kFlagAll[] = {
    { Kind::Text, IDC_FRAME, { 0, 0, 216, 22 }, kFrame, "" },
};

const ControlTemplate kTransportArtifact[] = {
    { Kind::Text, IDC_FRAME, { 0, 0, 246, 10 }, kFrame, "" },
    { Kind::Text, IDC_ARTIFACT_STATIC, { 0, 16, 60, 8 }, 0, "" },
    { Kind::Combo, IDC_ARTIFACT_COMBO, { 67, 14, 179, 96 }, kSorted, "" },
    { Kind::Text, IDC_DESTINATION_STATIC, { 0, 31, 60, 8 }, 0, "" },
    { Kind::Combo, IDC_TOWN_COMBO, { 67, 29, 179, 96 }, 0, "" },
};

const ControlTemplate kUpgradeTown[] = {
    { Kind::Text, IDC_FRAME, { 0, 0, 246, 10 }, kFrame, "" },
    { Kind::Text, IDC_TOWN_STATIC, { 0, 16, 41, 8 }, 0, "" },
    { Kind::Combo, IDC_TOWN_COMBO, { 48, 14, 198, 96 }, 0, "" },
    { Kind::Group, IDC_HALL_LEVEL_STATIC, { 0, 29, 119, 49 }, kGroupStart, "" },
    { Kind::RadioButton, IDC_TOWN_HALL_RADIO, { 8, 39, 103, 10 }, kGroupStart, "" },
    { Kind::RadioButton, IDC_CITY_HALL_RADIO, { 8, 51, 103, 10 }, 0, "" },
    { Kind::RadioButton, IDC_CAPITOL_RADIO, { 8, 63, 103, 10 }, 0, "" },
    { Kind::Group, IDC_CASTLE_LEVEL_STATIC, { 126, 29, 119, 49 }, kGroupStart, "" },
    { Kind::RadioButton, IDC_FORT_RADIO, { 134, 39, 103, 10 }, kGroupStart, "" },
    { Kind::RadioButton, IDC_CITADEL_RADIO, { 134, 51, 103, 10 }, 0, "" },
    { Kind::RadioButton, IDC_CASTLE_RADIO, { 134, 63, 103, 10 }, 0, "" },
};

const ControlTemplate kLoseTown[] = {
    { Kind::Text, IDC_TOWN_STATIC, { 0, 2, 41, 8 }, 0, "" },
    { Kind::Combo, IDC_TOWN_COMBO, { 48, 0, 198, 96 }, 0, "" },
};

const ControlTemplate kLoseHero[] = {
    { Kind::Text, IDC_HERO_STATIC, { 0, 2, 41, 8 }, 0, "" },
    { Kind::Combo, IDC_HERO_COMBO, { 48, 0, 198, 96 }, 0, "" },
};

const ControlTemplate kTimeExpires[] = {
    { Kind::Text, IDC_TIME_LIMIT_STATIC, { 0, 2, 60, 8 }, 0, "" },
    { Kind::Combo, IDC_TIME_LIMIT_COMBO, { 67, 0, 179, 96 }, 0, "" },
};

const ControlTemplate kMapValidation[] = {
    { Kind::Text, IDC_PROBLEMS_STATIC, { 7, 7, 216, 8 }, 0, "" },
    { Kind::Edit, IDC_PROBLEMS_EDIT, { 7, 17, 216, 85 }, kLines | kReadOnly, "" },
    { Kind::PushButton, IDOK, { 48, 109, 64, 14 }, kDefault, "" },
    { Kind::PushButton, ID_HELP, { 116, 109, 64, 14 }, 0, "" },
};

const ControlTemplate kBuildGrail[] = {
    { Kind::Text, IDC_TOWN_STATIC, { 0, 2, 41, 8 }, 0, "" },
    { Kind::Combo, IDC_TOWN_COMBO, { 48, 0, 198, 96 }, 0, "" },
};

const ControlTemplate kOptions[] = {
    { Kind::Group, IDC_TILE_FREQUENCY_STATIC, { 7, 7, 202, 55 }, 0, "" },
    { Kind::Text, IDC_TILE_FREQUENCY_NONE_STATIC, { 15, 17, 89, 8 }, 0, "" },
    { Kind::Text, IDC_TILE_FREQUENCY_LOTS_STATIC, { 112, 17, 89, 8 }, kRightAligned, "" },
    { Kind::Slider, IDC_TILE_FREQUENCY_SLIDER, { 15, 27, 186, 15 }, kTicks | kTabStop, "" },
    { Kind::CheckBox, IDC_REPAINT_CHECK, { 15, 46, 186, 10 }, kTabStop, "" },
    { Kind::Group, IDC_AUTOSAVE_OPTIONS_STATIC, { 7, 65, 202, 41 }, 0, "" },
    { Kind::CheckBox, IDC_AUTOSAVE_CHECK, { 15, 75, 186, 10 }, kTabStop, "" },
    { Kind::Text, IDC_AUTOSAVE_EVERY_STATIC, { 15, 90, 85, 8 }, 0, "" },
    { Kind::Edit, IDC_AUTOSAVE_MINUTES_EDIT, { 107, 87, 40, 14 }, kDigits, "" },
    { Kind::Spin, IDC_AUTOSAVE_MINUTES_SPIN, { 137, 87, 9, 14 }, kInsideEdit, "" },
    { Kind::Text, IDC_AUTOSAVE_MINUTES_STATIC, { 151, 90, 50, 8 }, 0, "" },
    { Kind::PushButton, IDOK, { 7, 114, 64, 14 }, kDefault, "" },
    { Kind::PushButton, IDCANCEL, { 76, 114, 64, 14 }, 0, "" },
    { Kind::PushButton, ID_HELP, { 145, 114, 64, 14 }, 0, "" },
};

const ControlTemplate kShrineProps[] = {
    { Kind::Group, IDC_SPELL_STATIC, { 7, 7, 131, 132 }, 0, "" },
    { Kind::RadioButton, IDC_RANDOM_SPELL_RADIO, { 15, 17, 115, 10 }, kGroupStart, "" },
    { Kind::RadioButton, IDC_CUSTOM_SPELL_RADIO, { 15, 29, 115, 10 }, 0, "" },
    { Kind::List, IDC_SPELL_LIST, { 15, 40, 115, 91 }, kSorted | kGroupStart, "" },
    { Kind::PushButton, IDOK, { 145, 7, 64, 14 }, kDefault, "" },
    { Kind::PushButton, IDCANCEL, { 145, 24, 64, 14 }, 0, "" },
    { Kind::PushButton, ID_HELP, { 145, 41, 64, 14 }, 0, "" },
};

// Nothing in the editor opens this one, and resource.h has no name for it.
const ControlTemplate kDialog306[] = {
    { Kind::Progress, 1603, { 7, 18, 172, 14 }, 0, "" },
    { Kind::Text, 1604, { 7, 7, 172, 8 }, 0, "Converting %s..." },
};

const ControlTemplate kAbandonedMineProps[] = {
    { Kind::Group, IDC_POTENTIAL_RESOURCES_GROUP, { 7, 7, 129, 50 }, 0, "" },
    { Kind::CheckBox, IDC_RES2_CHECK, { 15, 17, 53, 10 }, kTabStop, "" },
    { Kind::CheckBox, IDC_RES3_CHECK, { 15, 29, 53, 10 }, kTabStop, "" },
    { Kind::CheckBox, IDC_RES4_CHECK, { 15, 41, 53, 10 }, kTabStop, "" },
    { Kind::CheckBox, IDC_RES5_CHECK, { 76, 17, 53, 10 }, kTabStop, "" },
    { Kind::CheckBox, IDC_RES6_CHECK, { 76, 29, 53, 10 }, kTabStop, "" },
    { Kind::CheckBox, IDC_RES7_CHECK, { 76, 41, 53, 10 }, kTabStop, "" },
    { Kind::PushButton, IDOK, { 143, 7, 64, 14 }, kDefault, "" },
    { Kind::PushButton, IDCANCEL, { 143, 24, 64, 14 }, 0, "" },
    { Kind::PushButton, ID_HELP, { 143, 41, 64, 14 }, 0, "" },
};

const ControlTemplate kFind[] = {
    { Kind::Text, IDC_FIND_WHAT_STATIC, { 7, 7, 129, 8 }, 0, "" },
    { Kind::List, IDC_FIND_WHAT_LIST, { 7, 18, 129, 140 }, kSorted, "" },
    { Kind::PushButton, IDC_FIND_NEXT_BUTTON, { 143, 7, 64, 14 }, kDefault, "" },
    { Kind::PushButton, IDC_FIND_PREV_BUTTON, { 143, 24, 64, 14 }, 0, "" },
    { Kind::PushButton, IDCANCEL, { 143, 41, 64, 14 }, 0, "" },
};

const ControlTemplate kRandomGeneratorProps[] = {
    { Kind::Text, IDC_FRAME, { 7, 7, 216, 13 }, kFrame, "" },
    { Kind::Text, IDC_SECOND_FRAME, { 7, 23, 216, 35 }, kFrame, "" },
    { Kind::Text, IDC_THIRD_FRAME, { 7, 62, 216, 170 }, kFrame, "" },
    { Kind::PushButton, IDOK, { 15, 239, 64, 14 }, kDefault, "" },
    { Kind::PushButton, IDCANCEL, { 83, 239, 64, 14 }, 0, "" },
    { Kind::PushButton, ID_HELP, { 151, 239, 64, 14 }, 0, "" },
};

const ControlTemplate kRandomlyAlignedGeneratorProps[] = {
    { Kind::Text, IDC_FRAME, { 7, 7, 216, 13 }, kFrame, "" },
    { Kind::Text, IDC_SECOND_FRAME, { 7, 23, 216, 170 }, kFrame, "" },
    { Kind::PushButton, IDOK, { 15, 200, 64, 14 }, kDefault, "" },
    { Kind::PushButton, IDCANCEL, { 83, 200, 64, 14 }, 0, "" },
    { Kind::PushButton, ID_HELP, { 151, 200, 64, 14 }, 0, "" },
};

const ControlTemplate kRandomlyLeveledGeneratorProps[] = {
    { Kind::Text, IDC_FRAME, { 7, 7, 216, 13 }, kFrame, "" },
    { Kind::Text, IDC_SECOND_FRAME, { 7, 23, 216, 35 }, kFrame, "" },
    { Kind::PushButton, IDOK, { 15, 66, 64, 14 }, kDefault, "" },
    { Kind::PushButton, IDCANCEL, { 83, 66, 64, 14 }, 0, "" },
    { Kind::PushButton, ID_HELP, { 151, 66, 64, 14 }, 0, "" },
};

const ControlTemplate kRandomGeneratorOwner[] = {
    { Kind::Text, IDC_OWNER_COMBO_STATIC, { 0, 2, 65, 8 }, 0, "" },
    { Kind::Combo, IDC_OWNER_COMBO, { 72, 0, 100, 89 }, 0, "" },
};

const ControlTemplate kRandomGeneratorLevel[] = {
    { Kind::Group, IDC_CREATURE_LEVEL_STATIC, { 0, 0, 216, 35 }, 0, "" },
    { Kind::Text, IDC_MIN_LEVEL_STATIC, { 8, 15, 50, 8 }, 0, "" },
    { Kind::Edit, IDC_MIN_LEVEL_EDIT, { 65, 12, 25, 14 }, kDigits, "" },
    { Kind::Spin, IDC_MIN_LEVEL_SPIN, { 80, 12, 9, 14 }, kInsideEdit, "" },
    { Kind::Text, IDC_MAX_LEVEL_STATIC, { 110, 15, 50, 8 }, 0, "" },
    { Kind::Edit, IDC_MAX_LEVEL_EDIT, { 167, 12, 25, 14 }, kDigits, "" },
    { Kind::Spin, IDC_MAX_LEVEL_SPIN, { 182, 12, 9, 14 }, kInsideEdit, "" },
};

const ControlTemplate kRandomGeneratorAlignment[] = {
    { Kind::Group, IDC_ALIGNMENT_STATIC, { 0, 0, 216, 170 }, 0, "" },
    { Kind::Line, IDC_STATIC, { 8, 86, 200, 1 }, 0, "" },
    { Kind::RadioButton, IDC_ANY_ALIGNMENT_RADIO, { 8, 12, 200, 10 }, kGroupStart, "" },
    { Kind::RadioButton, IDC_SAME_AS_TOWN_RADIO, { 8, 91, 200, 10 }, 0, "" },
    { Kind::CheckBox, IDC_ALIGNMENT_CASTLE_CHECK, { 15, 24, 93, 10 }, kGroupStart | kTabStop, "" },
    { Kind::CheckBox, IDC_ALIGNMENT_RAMPART_CHECK, { 15, 36, 93, 10 }, kTabStop, "" },
    { Kind::CheckBox, IDC_ALIGNMENT_TOWER_CHECK, { 15, 48, 93, 10 }, kTabStop, "" },
    { Kind::CheckBox, IDC_ALIGNMENT_INFERNO_CHECK, { 15, 60, 93, 10 }, kTabStop, "" },
    { Kind::CheckBox, IDC_ALIGNMENT_NECROPOLIS_CHECK, { 15, 72, 93, 10 }, kTabStop, "" },
    { Kind::CheckBox, IDC_ALIGNMENT_DUNGEON_CHECK, { 115, 24, 93, 10 }, kTabStop, "" },
    { Kind::CheckBox, IDC_ALIGNMENT_STRONGHOLD_CHECK, { 115, 36, 93, 10 }, kTabStop, "" },
    { Kind::CheckBox, IDC_ALIGNMENT_FORTRESS_CHECK, { 115, 48, 93, 10 }, kTabStop, "" },
    { Kind::CheckBox, IDC_ALIGNMENT_CONFLUX_CHECK, { 115, 60, 93, 10 }, kTabStop, "" },
    { Kind::List, IDC_TOWN_LIST, { 8, 103, 200, 59 }, 0, "" },
};

const ControlTemplate kEditQuest[] = {
    { Kind::Text, IDC_SELECT_QUEST_TYPE_STATIC, { 7, 7, 246, 8 }, 0, "" },
    { Kind::RadioButton, IDC_NONE_RADIO, { 7, 17, 119, 10 }, kGroupStart, "" },
    { Kind::RadioButton, IDC_EXPERIENCE_LEVEL_RADIO, { 7, 29, 119, 10 }, 0, "" },
    { Kind::RadioButton, IDC_PRIMARY_SKILL_LEVEL_RADIO, { 7, 41, 119, 10 }, 0, "" },
    { Kind::RadioButton, IDC_DEFEAT_HERO_RADIO, { 7, 53, 119, 10 }, 0, "" },
    { Kind::RadioButton, IDC_DEFEAT_MONSTER_RADIO, { 7, 65, 119, 10 }, 0, "" },
    { Kind::RadioButton, IDC_BRING_ARTIFACTS_RADIO, { 134, 17, 119, 10 }, 0, "" },
    { Kind::RadioButton, IDC_BRING_CREATURES_RADIO, { 134, 29, 119, 10 }, 0, "" },
    { Kind::RadioButton, IDC_BRING_RESOURCES_RADIO, { 134, 41, 119, 10 }, 0, "" },
    { Kind::RadioButton, IDC_BE_A_SPECIFIC_HERO_RADIO, { 134, 53, 119, 10 }, 0, "" },
    { Kind::RadioButton, IDC_BELONG_TO_A_SPECIFIC_PLAYER_RADIO, { 134, 65, 119, 10 }, 0, "" },
    { Kind::Line, IDC_STATIC, { 7, 79, 246, 1 }, 0, "" },
    { Kind::Text, IDC_FRAME, { 7, 84, 246, 91 }, kFrame, "" },
    { Kind::Line, IDC_STATIC, { 7, 178, 246, 1 }, 0, "" },
    { Kind::PushButton, IDOK, { 30, 184, 64, 14 }, kDefault | kGroupStart, "" },
    { Kind::PushButton, IDCANCEL, { 98, 184, 64, 14 }, 0, "" },
    { Kind::PushButton, ID_HELP, { 166, 184, 64, 14 }, 0, "" },
};

const ControlTemplate kQuestExperienceLevel[] = {
    { Kind::Text, IDC_EXPERIENCE_LEVEL_STATIC, { 0, 3, 82, 8 }, 0, "" },
    { Kind::Edit, IDC_EXPERIENCE_LEVEL_EDIT, { 89, 0, 25, 14 }, kDigits, "" },
    { Kind::Spin, IDC_EXPERIENCE_LEVEL_SPIN, { 104, 0, 10, 14 }, kInsideEdit, "" },
};

const ControlTemplate kQuestPrimarySkillLevel[] = {
    { Kind::Text, IDC_ATTACK_STATIC, { 0, 3, 82, 8 }, 0, "" },
    { Kind::Edit, IDC_ATTACK_EDIT, { 89, 0, 40, 14 }, kDigits, "" },
    { Kind::Spin, IDC_ATTACK_SPIN, { 119, 0, 10, 14 }, kInsideEdit, "" },
    { Kind::Text, IDC_DEFENSE_STATIC, { 0, 19, 82, 8 }, 0, "" },
    { Kind::Edit, IDC_DEFENSE_EDIT, { 89, 16, 40, 14 }, kDigits, "" },
    { Kind::Spin, IDC_DEFENSE_SPIN, { 119, 16, 10, 14 }, kInsideEdit, "" },
    { Kind::Text, IDC_SPELL_POWER_STATIC, { 0, 35, 82, 8 }, 0, "" },
    { Kind::Edit, IDC_SPELL_POWER_EDIT, { 89, 32, 40, 14 }, kDigits, "" },
    { Kind::Spin, IDC_SPELL_POWER_SPIN, { 119, 32, 10, 14 }, kInsideEdit, "" },
    { Kind::Text, IDC_KNOWLEDGE_STATIC, { 0, 51, 82, 8 }, 0, "" },
    { Kind::Edit, IDC_KNOWLEDGE_EDIT, { 89, 48, 40, 14 }, kDigits, "" },
    { Kind::Spin, IDC_KNOWLEDGE_SPIN, { 119, 48, 10, 14 }, kInsideEdit, "" },
};

const ControlTemplate kQuestDefeatHero[] = {
    { Kind::Text, IDC_QUEST_HERO_STATIC, { 0, 2, 41, 8 }, 0, "" },
    { Kind::Combo, IDC_HERO_COMBO, { 48, 0, 198, 96 }, 0, "" },
};

const ControlTemplate kQuestDefeatMonster[] = {
    { Kind::Text, IDC_QUEST_MONSTER_STATIC, { 0, 2, 41, 8 }, 0, "" },
    { Kind::Combo, IDC_MONSTER_COMBO, { 48, 0, 198, 96 }, 0, "" },
};

const ControlTemplate kQuestBringArtifacts[] = {
    { Kind::Text, IDC_QUEST_ARTIFACTS_STATIC, { 0, 0, 246, 10 }, kFrame, "" },
    { Kind::List, IDC_ARTIFACT_LIST, { 0, 10, 246, 36 }, kColumns, "" },
    { Kind::PushButton, IDC_QUEST_ADD_BUTTON, { 0, 53, 57, 14 }, 0, "" },
    { Kind::PushButton, IDC_QUEST_EDIT_BUTTON, { 64, 53, 57, 14 }, 0, "" },
    { Kind::PushButton, IDC_QUEST_REMOVE_BUTTON, { 126, 53, 57, 14 }, 0, "" },
    { Kind::PushButton, IDC_QUEST_REMOVE_ALL_BUTTON, { 188, 53, 57, 14 }, 0, "" },
};

const ControlTemplate kQuestBringCreatures[] = {
    { Kind::Text, IDC_QUEST_CREATURE_TYPE_STATIC, { 0, 0, 171, 10 }, kFrame, "" },
    { Kind::Text, IDC_QUEST_QUANTITY_STATIC, { 171, 0, 74, 10 }, kFrame, "" },
    { Kind::List, IDC_QUEST_CREATURE_LIST, { 0, 10, 246, 60 }, 0, "" },
    { Kind::PushButton, IDC_QUEST_ADD_BUTTON, { 0, 77, 57, 14 }, 0, "" },
    { Kind::PushButton, IDC_QUEST_EDIT_BUTTON, { 64, 77, 57, 14 }, 0, "" },
    { Kind::PushButton, IDC_QUEST_REMOVE_BUTTON, { 126, 77, 57, 14 }, 0, "" },
    { Kind::PushButton, IDC_QUEST_REMOVE_ALL_BUTTON, { 188, 77, 57, 14 }, 0, "" },
};

const ControlTemplate kQuestBringResources[] = {
    { Kind::Text, IDC_QUEST_RES1_STATIC, { 0, 2, 50, 8 }, 0, "" },
    { Kind::Edit, IDC_RESOURCE1_EDIT, { 58, 0, 40, 14 }, kDigits, "" },
    { Kind::Spin, IDC_RESOURCE1_SPIN, { 88, 0, 9, 14 }, kInsideEdit, "" },
    { Kind::Text, IDC_QUEST_RES2_STATIC, { 0, 18, 50, 8 }, 0, "" },
    { Kind::Edit, IDC_RESOURCE2_EDIT, { 58, 16, 40, 14 }, kDigits, "" },
    { Kind::Spin, IDC_RESOURCE2_SPIN, { 88, 16, 9, 14 }, kInsideEdit, "" },
    { Kind::Text, IDC_QUEST_RES3_STATIC, { 0, 34, 50, 8 }, 0, "" },
    { Kind::Edit, IDC_RESOURCE3_EDIT, { 58, 32, 40, 14 }, kDigits, "" },
    { Kind::Spin, IDC_RESOURCE3_SPIN, { 88, 32, 9, 14 }, kInsideEdit, "" },
    { Kind::Text, IDC_QUEST_RES4_STATIC, { 0, 50, 50, 8 }, 0, "" },
    { Kind::Edit, IDC_RESOURCE4_EDIT, { 58, 48, 40, 14 }, kDigits, "" },
    { Kind::Spin, IDC_RESOURCE4_SPIN, { 88, 48, 9, 14 }, kInsideEdit, "" },
    { Kind::Text, IDC_QUEST_RES5_STATIC, { 127, 2, 50, 8 }, 0, "" },
    { Kind::Edit, IDC_RESOURCE5_EDIT, { 185, 0, 40, 14 }, kDigits, "" },
    { Kind::Spin, IDC_RESOURCE5_SPIN, { 215, 0, 9, 14 }, kInsideEdit, "" },
    { Kind::Text, IDC_QUEST_RES6_STATIC, { 127, 18, 50, 8 }, 0, "" },
    { Kind::Edit, IDC_RESOURCE6_EDIT, { 185, 16, 40, 14 }, kDigits, "" },
    { Kind::Spin, IDC_RESOURCE6_SPIN, { 215, 16, 9, 14 }, kInsideEdit, "" },
    { Kind::Text, IDC_QUEST_RES7_STATIC, { 127, 34, 50, 8 }, 0, "" },
    { Kind::Edit, IDC_RESOURCE7_EDIT, { 185, 32, 40, 14 }, kDigits, "" },
    { Kind::Spin, IDC_RESOURCE7_SPIN, { 215, 32, 9, 14 }, kInsideEdit, "" },
};

const ControlTemplate kEditReward[] = {
    { Kind::Text, IDC_SELECT_REWARD_TYPE_STATIC, { 7, 7, 246, 8 }, 0, "" },
    { Kind::RadioButton, IDC_NONE_RADIO, { 7, 17, 77, 10 }, kGroupStart, "" },
    { Kind::RadioButton, IDC_EXPERIENCE_RADIO, { 7, 29, 77, 10 }, 0, "" },
    { Kind::RadioButton, IDC_MANA_RADIO, { 7, 41, 77, 10 }, 0, "" },
    { Kind::RadioButton, IDC_MORALE_RADIO, { 7, 53, 77, 10 }, 0, "" },
    { Kind::RadioButton, IDC_LUCK_RADIO, { 91, 17, 77, 10 }, 0, "" },
    { Kind::RadioButton, IDC_RESOURCE_RADIO, { 91, 29, 77, 10 }, 0, "" },
    { Kind::RadioButton, IDC_PRIMARY_SKILL_RADIO, { 91, 41, 77, 10 }, 0, "" },
    { Kind::RadioButton, IDC_SECONDARY_SKILL_RADIO, { 91, 53, 77, 10 }, 0, "" },
    { Kind::RadioButton, IDC_ARTIFACT_RADIO, { 176, 17, 77, 10 }, 0, "" },
    { Kind::RadioButton, IDC_SPELL_RADIO, { 176, 29, 77, 10 }, 0, "" },
    { Kind::RadioButton, IDC_CREATURES_RADIO, { 176, 41, 77, 10 }, 0, "" },
    { Kind::Line, IDC_STATIC, { 7, 67, 246, 1 }, 0, "" },
    { Kind::Text, IDC_FRAME, { 7, 72, 246, 29 }, kFrame, "" },
    { Kind::Line, IDC_STATIC, { 7, 105, 246, 1 }, 0, "" },
    { Kind::PushButton, IDOK, { 30, 110, 64, 14 }, kDefault | kGroupStart, "" },
    { Kind::PushButton, IDCANCEL, { 98, 110, 64, 14 }, 0, "" },
    { Kind::PushButton, ID_HELP, { 166, 110, 64, 14 }, 0, "" },
};

const ControlTemplate kQuestGuardProps[] = {
    { Kind::Group, IDC_QUEST_GROUP, { 7, 7, 246, 82 }, 0, "" },
    { Kind::Edit, IDC_QUEST_EDIT, { 15, 19, 159, 32 }, kLines | kReadOnly | kNoFrame | kNoTabStop, "" },
    { Kind::PushButton, IDC_EDIT_QUEST_BUTTON, { 181, 19, 64, 14 }, 0, "" },
    { Kind::CheckBox, IDC_DEADLINE_CHECK, { 15, 55, 230, 8 }, kTabStop, "" },
    { Kind::Text, IDC_MONTH_STATIC, { 15, 70, 40, 8 }, 0, "" },
    { Kind::Edit, IDC_MONTH_EDIT, { 62, 67, 25, 14 }, kDigits, "" },
    { Kind::Spin, IDC_MONTH_SPIN, { 78, 67, 9, 14 }, kInsideEdit, "" },
    { Kind::Text, IDC_WEEK_STATIC, { 94, 70, 40, 8 }, 0, "" },
    { Kind::Edit, IDC_WEEK_EDIT, { 141, 67, 25, 14 }, kDigits, "" },
    { Kind::Spin, IDC_WEEK_SPIN, { 157, 67, 9, 14 }, kInsideEdit, "" },
    { Kind::Text, IDC_DAY_STATIC, { 173, 70, 40, 8 }, 0, "" },
    { Kind::Edit, IDC_DAY_EDIT, { 220, 67, 25, 14 }, kDigits, "" },
    { Kind::Spin, IDC_DAY_SPIN, { 236, 67, 9, 14 }, kInsideEdit, "" },
    { Kind::TabStrip, IDC_MESSAGE_TAB, { 7, 94, 246, 102 }, 0, "" },
    { Kind::CheckBox, IDC_CUSTOMIZE_MESSAGE_CHECK, { 15, 113, 230, 10 }, kTabStop, "" },
    { Kind::Edit, IDC_MESSAGE_EDIT, { 15, 126, 230, 62 }, kLines | kEnterIsText, "" },
    { Kind::PushButton, IDOK, { 28, 203, 64, 14 }, kDefault, "" },
    { Kind::PushButton, IDCANCEL, { 98, 203, 64, 14 }, 0, "" },
    { Kind::PushButton, ID_HELP, { 166, 203, 64, 14 }, 0, "" },
};

const ControlTemplate kHeroPlaceholderProps[] = {
    { Kind::Text, IDC_OWNER_COMBO_STATIC, { 7, 9, 68, 8 }, 0, "" },
    { Kind::Combo, IDC_OWNER_COMBO, { 82, 7, 100, 89 }, 0, "" },
    { Kind::Group, IDC_PLACEHOLDER_IDENTITY_STATIC, { 7, 23, 200, 95 }, 0, "" },
    { Kind::RadioButton, IDC_ANY_HERO_RADIO, { 15, 34, 184, 10 }, kGroupStart, "" },
    { Kind::RadioButton, IDC_SPECIFIC_HERO_RADIO, { 15, 69, 184, 10 }, 0, "" },
    { Kind::Text, IDC_POWER_RATING_STATIC, { 15, 50, 60, 8 }, 0, "" },
    { Kind::Edit, IDC_POWER_RATING_EDIT, { 82, 47, 25, 14 }, kDigits, "" },
    { Kind::Spin, IDC_POWER_RATING_SPIN, { 98, 47, 9, 14 }, kInsideEdit, "" },
    { Kind::Line, IDC_STATIC, { 15, 64, 184, 1 }, 0, "" },
    { Kind::Text, IDC_PLACEHOLDER_CLASS_STATIC, { 16, 85, 60, 8 }, 0, "" },
    { Kind::Combo, IDC_CLASS_COMBO, { 82, 82, 100, 81 }, 0, "" },
    { Kind::Text, IDC_HERO_IDENTITY_STATIC, { 16, 99, 60, 8 }, 0, "" },
    { Kind::Combo, IDC_IDENTITY_COMBO, { 82, 98, 100, 81 }, 0, "" },
    { Kind::PushButton, IDOK, { 7, 125, 64, 14 }, kDefault | kGroupStart, "" },
    { Kind::PushButton, IDCANCEL, { 75, 125, 64, 14 }, 0, "" },
    { Kind::PushButton, ID_HELP, { 143, 125, 64, 14 }, 0, "" },
};

const ControlTemplate kHeroPropsBiography[] = {
    { Kind::CheckBox, IDC_CUSTOM_BIOGRAPHY_CHECK, { 7, 7, 246, 10 }, kTabStop, "" },
    { Kind::Edit, IDC_BIOGRAPHY_EDIT, { 7, 24, 246, 62 }, kLines | kEnterIsText, "" },
};

const ControlTemplate kMapSpecsAvailableHeroes[] = {
    { Kind::Text, IDC_AVAILABLE_HEROES_STATIC, { 7, 7, 246, 8 }, 0, "" },
    { Kind::CheckList, IDC_HERO_LIST, { 7, 17, 246, 187 }, kColumns, "" },
    { Kind::PushButton, IDC_PROPERTIES_BUTTON, { 189, 208, 64, 14 }, 0, "" },
};

const ControlTemplate kWitchHutProps[] = {
    { Kind::Text, IDC_POTENTIAL_SKILLS_STATIC, { 7, 7, 115, 8 }, 0, "" },
    { Kind::CheckList, IDC_POTENTIAL_SKILLS_LIST, { 7, 17, 115, 92 }, kSorted, "" },
    { Kind::PushButton, IDOK, { 129, 7, 64, 14 }, kDefault, "" },
    { Kind::PushButton, IDCANCEL, { 129, 24, 64, 14 }, 0, "" },
    { Kind::PushButton, ID_HELP, { 129, 41, 64, 14 }, 0, "" },
};

const ControlTemplate kMapSpecsArtifacts[] = {
    { Kind::Text, IDC_ENABLED_ARTIFACTS_STATIC, { 7, 7, 246, 8 }, 0, "" },
    { Kind::CheckList, IDC_ENABLED_ARTIFACTS_LIST, { 7, 17, 246, 205 }, kSorted | kColumns, "" },
};

const ControlTemplate kMapGenerationProgress[] = {
    { Kind::Text, IDC_GENERATING_MAP_STATIC, { 7, 7, 172, 8 }, 0, "" },
    { Kind::Progress, IDC_GENERATION_PROGRESS, { 7, 18, 172, 14 }, 0, "" },
};

const ControlTemplate kHeroPropsSpells[] = {
    { Kind::CheckBox, IDC_CUSTOM_SPELLS_CHECK, { 7, 7, 246, 10 }, kTabStop, "&Customize" },
    { Kind::Text, IDC_FRAME, { 7, 24, 246, 152 }, kFrame, "" },
};

const ControlTemplate kHeroPropsPriSkills[] = {
    { Kind::CheckBox, IDC_CUSTOMIZE_CHECK, { 7, 7, 246, 10 }, kTabStop, "" },
    { Kind::Text, IDC_FRAME, { 7, 24, 246, 66 }, kFrame, "" },
};

const ControlTemplate kMapSpecsSpells[] = {
    { Kind::Text, IDC_AVAILABLE_SPELLS_STATIC, { 7, 7, 246, 8 }, 0, "" },
    { Kind::CheckList, IDC_AVAILABLE_SPELLS_LIST, { 7, 17, 246, 205 }, kSorted | kColumns, "" },
};

const ControlTemplate kMapSpecsSecSkills[] = {
    { Kind::Text, IDC_AVAILABLE_SEC_SKILLS_STATIC, { 7, 7, 246, 8 }, 0, "" },
    { Kind::CheckList, IDC_AVAILABLE_SEC_SKILLS_LIST, { 7, 17, 246, 205 }, kSorted | kColumns, "" },
};

const ControlTemplate kObstacleToolkit[] = {
    { Kind::Text, IDC_TOOLKIT_STATIC, { 7, 7, 106, 8 }, 0, "" },
};

const ControlTemplate kHeroPrototypePropsGeneral[] = {
    { Kind::Text, IDC_CLASS_STATIC, { 7, 7, 65, 8 }, 0, "" },
    { Kind::Text, IDC_CLASS_NAME_STATIC, { 79, 7, 174, 8 }, 0, "" },
    { Kind::Text, IDC_NAME_STATIC, { 7, 21, 65, 8 }, 0, "" },
    { Kind::Edit, IDC_NAME_EDIT, { 79, 18, 100, 14 }, 0, "" },
    { Kind::Text, IDC_EXPERIENCE_STATIC, { 7, 37, 65, 8 }, 0, "" },
    { Kind::Combo, IDC_EXPERIENCE_COMBO, { 79, 35, 50, 80 }, kTyped | kRightAligned, "" },
    { Kind::Text, IDC_PORTRAIT_STATIC, { 7, 51, 65, 8 }, 0, "" },
    { Kind::Picture, IDC_PORTRAIT, { 79, 51, 17, 15 }, kFrame, "" },
    { Kind::Spin, IDC_PORTRAIT_SPIN, { 120, 51, 9, 42 }, 0, "" },
    { Kind::Text, IDC_GENDER_STATIC, { 7, 96, 65, 8 }, 0, "" },
    { Kind::RadioButton, IDC_MALE_RADIO, { 79, 96, 174, 10 }, kGroupStart, "" },
    { Kind::RadioButton, IDC_FEMALE_RADIO, { 79, 108, 174, 10 }, 0, "" },
    { Kind::Group, IDC_MAY_BE_HIRED_BY_STATIC, { 7, 121, 246, 37 }, 0, "" },
    { Kind::CheckBox, IDC_EVENT_PLAYER1_CHECK, { 15, 132, 52, 10 }, kTabStop, "" },
    { Kind::CheckBox, IDC_EVENT_PLAYER2_CHECK, { 15, 143, 52, 10 }, kTabStop, "" },
    { Kind::CheckBox, IDC_EVENT_PLAYER3_CHECK, { 74, 132, 52, 10 }, kTabStop, "" },
    { Kind::CheckBox, IDC_EVENT_PLAYER4_CHECK, { 74, 143, 52, 10 }, kTabStop, "" },
    { Kind::CheckBox, IDC_EVENT_PLAYER5_CHECK, { 133, 132, 52, 10 }, kTabStop, "" },
    { Kind::CheckBox, IDC_EVENT_PLAYER6_CHECK, { 133, 143, 52, 10 }, kTabStop, "" },
    { Kind::CheckBox, IDC_EVENT_PLAYER7_CHECK, { 192, 132, 52, 10 }, kTabStop, "" },
    { Kind::CheckBox, IDC_EVENT_PLAYER8_CHECK, { 192, 143, 52, 10 }, kTabStop, "" },
};

const ControlTemplate kHeroPrototypePropsBiography[] = {
    { Kind::Edit, IDC_BIOGRAPHY_EDIT, { 7, 7, 246, 62 }, kLines | kEnterIsText, "" },
};

const ControlTemplate kHeroPrototypePropsPriSkills[] = {
    { Kind::Text, IDC_FRAME, { 7, 7, 246, 66 }, kFrame, "" },
};

const ControlTemplate kPrimarySkills[] = {
    { Kind::Text, IDC_ATTACK_STATIC, { 0, 3, 82, 8 }, 0, "" },
    { Kind::Edit, IDC_ATTACK_EDIT, { 89, 0, 25, 14 }, kDigits, "" },
    { Kind::Spin, IDC_ATTACK_SPIN, { 104, 0, 9, 14 }, kInsideEdit, "" },
    { Kind::Text, IDC_DEFENSE_STATIC, { 0, 20, 82, 8 }, 0, "" },
    { Kind::Edit, IDC_DEFENSE_EDIT, { 89, 17, 25, 14 }, kDigits, "" },
    { Kind::Spin, IDC_DEFENSE_SPIN, { 104, 17, 9, 14 }, kInsideEdit, "" },
    { Kind::Text, IDC_SPELL_POWER_STATIC, { 0, 37, 82, 8 }, 0, "" },
    { Kind::Edit, IDC_SPELL_POWER_EDIT, { 89, 34, 25, 14 }, kDigits, "" },
    { Kind::Spin, IDC_SPELL_POWER_SPIN, { 104, 34, 9, 14 }, kInsideEdit, "" },
    { Kind::Text, IDC_KNOWLEDGE_STATIC, { 0, 54, 82, 8 }, 0, "" },
    { Kind::Edit, IDC_KNOWLEDGE_EDIT, { 89, 51, 25, 14 }, kDigits, "" },
    { Kind::Spin, IDC_KNOWLEDGE_SPIN, { 104, 51, 9, 14 }, kInsideEdit, "" },
};

const ControlTemplate kSecondarySkills[] = {
    { Kind::Text, IDC_TYPE_STATIC, { 48, 0, 126, 8 }, 0, "" },
    { Kind::Text, IDC_MASTERY_STATIC, { 180, 0, 65, 8 }, 0, "" },
    { Kind::Text, IDC_SLOT1_SKILL_STATIC, { 0, 14, 41, 8 }, 0, "" },
    { Kind::Combo, IDC_SKILL_COMBO1, { 48, 12, 126, 96 }, 0, "" },
    { Kind::Combo, IDC_MASTERY_COMBO1, { 180, 12, 65, 40 }, 0, "" },
    { Kind::Text, IDC_SLOT2_SKILL_STATIC, { 0, 30, 41, 8 }, 0, "" },
    { Kind::Combo, IDC_SKILL_COMBO2, { 48, 28, 126, 96 }, 0, "" },
    { Kind::Combo, IDC_MASTERY_COMBO2, { 180, 28, 65, 40 }, 0, "" },
    { Kind::Text, IDC_SLOT3_SKILL_STATIC, { 0, 46, 41, 8 }, 0, "" },
    { Kind::Combo, IDC_SKILL_COMBO3, { 48, 44, 126, 96 }, 0, "" },
    { Kind::Combo, IDC_MASTERY_COMBO3, { 180, 44, 65, 40 }, 0, "" },
    { Kind::Text, IDC_SLOT4_SKILL_STATIC, { 0, 62, 41, 8 }, 0, "" },
    { Kind::Combo, IDC_SKILL_COMBO4, { 48, 60, 126, 96 }, 0, "" },
    { Kind::Combo, IDC_MASTERY_COMBO4, { 180, 60, 65, 40 }, 0, "" },
    { Kind::Text, IDC_SLOT5_SKILL_STATIC, { 0, 78, 41, 8 }, 0, "" },
    { Kind::Combo, IDC_SKILL_COMBO5, { 48, 76, 126, 96 }, 0, "" },
    { Kind::Combo, IDC_MASTERY_COMBO5, { 181, 76, 65, 40 }, 0, "" },
    { Kind::Text, IDC_SLOT6_SKILL_STATIC, { 0, 94, 41, 8 }, 0, "" },
    { Kind::Combo, IDC_SKILL_COMBO6, { 48, 92, 126, 96 }, 0, "" },
    { Kind::Combo, IDC_MASTERY_COMBO6, { 181, 92, 65, 40 }, 0, "" },
    { Kind::Text, IDC_SLOT7_SKILL_STATIC, { 0, 110, 41, 8 }, 0, "" },
    { Kind::Combo, IDC_SKILL_COMBO7, { 48, 108, 126, 96 }, 0, "" },
    { Kind::Combo, IDC_MASTERY_COMBO7, { 181, 108, 65, 40 }, 0, "" },
    { Kind::Text, IDC_SLOT8_SKILL_STATIC, { 0, 126, 41, 8 }, 0, "" },
    { Kind::Combo, IDC_SKILL_COMBO8, { 48, 124, 126, 96 }, 0, "" },
    { Kind::Combo, IDC_MASTERY_COMBO8, { 181, 124, 65, 40 }, 0, "" },
};

const ControlTemplate kHeroPrototypePropsSecSkills[] = {
    { Kind::Text, IDC_FRAME, { 7, 7, 246, 137 }, kFrame, "" },
};

const ControlTemplate kArtifacts[] = {
    { Kind::CheckBox, IDC_HAS_SPELLBOOK_CHECK, { 0, 0, 246, 10 }, kTabStop, "" },
    { Kind::Text, IDC_ARTIFACTS_STATIC, { 0, 13, 246, 8 }, 0, "" },
    { Kind::Table, IDC_ARTIFACTS_LIST, { 0, 24, 246, 97 }, kTabStop, "" },
    { Kind::PushButton, IDC_ARTIFACTS_ADD_BUTTON, { 0, 128, 57, 14 }, 0, "" },
    { Kind::PushButton, IDC_ARTIFACTS_EDIT_BUTTON, { 63, 128, 57, 14 }, 0, "" },
    { Kind::PushButton, IDC_ARTIFACTS_REMOVE_BUTTON, { 126, 128, 57, 14 }, 0, "" },
    { Kind::PushButton, IDC_ARTIFACTS_REMOVE_ALL_BUTTON, { 189, 128, 57, 14 }, 0, "" },
};

const ControlTemplate kHeroPrototypePropsArtifacts[] = {
    { Kind::Text, IDC_FRAME, { 7, 7, 246, 143 }, kFrame, "" },
};

const ControlTemplate kSpells[] = {
    { Kind::Text, IDC_SPELLS_STATIC, { 0, 0, 246, 8 }, 0, "Spells:" },
    { Kind::CheckList, IDC_SPELLS_LIST, { 0, 10, 246, 142 }, kSorted | kColumns, "" },
};

const ControlTemplate kHeroPrototypePropsSpells[] = {
    { Kind::Text, IDC_FRAME, { 7, 7, 246, 152 }, kFrame, "" },
};

const ControlTemplate kQuestBeASpecificHero[] = {
    { Kind::Text, IDC_PLACEHOLDER_CLASS_STATIC, { 0, 3, 60, 8 }, 0, "" },
    { Kind::Combo, IDC_CLASS_COMBO, { 66, 0, 100, 81 }, 0, "" },
    { Kind::Text, IDC_HERO_IDENTITY_STATIC, { 0, 17, 60, 8 }, 0, "" },
    { Kind::Combo, IDC_IDENTITY_COMBO, { 66, 16, 100, 81 }, 0, "" },
};

const ControlTemplate kQuestBelongToASpecificPlayer[] = {
    { Kind::Text, IDC_QUEST_PLAYER_STATIC, { 0, 2, 60, 8 }, 0, "" },
    { Kind::Combo, IDC_PLAYER_COMBO, { 67, 0, 100, 82 }, 0, "" },
};

}

const DialogTemplate kMapEditorDialogs[132] = {
    { IDD_ABOUTBOX, "IDD_ABOUTBOX", 230, 151, 0, "", kAboutbox },
    { IDD_TERRAIN_TOOLKIT, "IDD_TERRAIN_TOOLKIT", 120, 30, kInside | kHidden, "", kTerrainToolkit },
    { IDD_ROAD_TOOLKIT, "IDD_ROAD_TOOLKIT", 120, 22, kInside | kHidden, "", kRoadToolkit },
    { IDD_RIVER_TOOLKIT, "IDD_RIVER_TOOLKIT", 120, 22, kInside | kHidden, "", kRiverToolkit },
    { IDD_ERASE_TOOLKIT, "IDD_ERASE_TOOLKIT", 120, 22, kInside | kHidden, "", kEraseToolkit },
    { IDD_NEW_MAP, "IDD_NEW_MAP", 311, 271, 0, "", kNewMap },
    { IDD_MAP_SPECS_GENERAL, "IDD_MAP_SPECS_GENERAL", 260, 229, 0, "", kMapSpecsGeneral },
    { IDD_MAP_SPECS_PLAYER_SPECS, "IDD_MAP_SPECS_PLAYER_SPECS", 260, 214, 0, "", kMapSpecsPlayerSpecs },
    { IDD_MAP_SPECS_RUMORS, "IDD_MAP_SPECS_RUMORS", 260, 229, 0, "", kMapSpecsRumors },
    { IDD_EDIT_RUMOR, "IDD_EDIT_RUMOR", 214, 133, 0, "", kEditRumor },
    { IDD_MAP_SPECS_TIMED_EVENTS, "IDD_MAP_SPECS_TIMED_EVENTS", 260, 229, 0, "", kMapSpecsTimedEvents },
    { IDD_SIGN_PROPS, "IDD_SIGN_PROPS", 214, 101, 0, "", kSignProps },
    { IDD_HERO_PROPS_GENERAL, "IDD_HERO_PROPS_GENERAL", 260, 183, 0, "", kHeroPropsGeneral },
    { IDD_HERO_PROPS_CREATURES, "IDD_HERO_PROPS_CREATURES", 260, 165, 0, "", kHeroPropsCreatures },
    { IDD_HERO_PROPS_ARTIFACTS, "IDD_HERO_PROPS_ARTIFACTS", 260, 170, 0, "", kHeroPropsArtifacts },
    { IDD_EDIT_ARTIFACT, "IDD_EDIT_ARTIFACT", 230, 63, 0, "", kEditArtifact },
    { IDD_HERO_PROPS_SEC_SKILLS, "IDD_HERO_PROPS_SEC_SKILLS", 260, 165, 0, "", kHeroPropsSecSkills },
    { IDD_TOWN_PROPS_GENERAL, "IDD_TOWN_PROPS_GENERAL", 260, 130, 0, "", kTownPropsGeneral },
    { IDD_TOWN_PROPS_BUILDINGS, "IDD_TOWN_PROPS_BUILDINGS", 260, 178, 0, "", kTownPropsBuildings },
    { IDD_MONSTER_PROPS_GENERAL, "IDD_MONSTER_PROPS_GENERAL", 260, 226, 0, "", kMonsterPropsGeneral },
    { IDD_SELECT_HERO_CLASS, "IDD_SELECT_HERO_CLASS", 200, 154, 0, "", kSelectHeroClass },
    { IDD_MAP_SPECS_VICTORY_COND, "IDD_MAP_SPECS_VICTORY_COND", 260, 183, 0, "", kMapSpecsVictoryCond },
    { IDD_TOWN_PROPS_GARRISON, "IDD_TOWN_PROPS_GARRISON", 260, 165, 0, "", kTownPropsGarrison },
    { IDD_SCHOLAR_PROPS, "IDD_SCHOLAR_PROPS", 260, 109, 0, "", kScholarProps },
    { IDD_SEERS_HUT_PROPS, "IDD_SEERS_HUT_PROPS", 260, 260, 0, "", kSeersHutProps },
    { IDD_MAP_SPECS_LOSS_COND, "IDD_MAP_SPECS_LOSS_COND", 260, 183, 0, "", kMapSpecsLossCond },
    { IDD_HOLY_GRAIL_PROPS, "IDD_HOLY_GRAIL_PROPS", 214, 50, 0, "", kHolyGrailProps },
    { IDD_FLAGGABLE_PROPS, "IDD_FLAGGABLE_PROPS", 192, 135, 0, "", kFlaggableProps },
    { IDD_GARRISON_PROPS, "IDD_GARRISON_PROPS", 389, 170, 0, "", kGarrisonProps },
    { IDD_RANDOM_HERO_PROPS_GENERAL, "IDD_RANDOM_HERO_PROPS_GENERAL", 260, 57, 0, "", kRandomHeroPropsGeneral },
    { IDD_PRISON_PROPS_GENERAL, "IDD_PRISON_PROPS_GENERAL", 260, 167, 0, "", kPrisonPropsGeneral },
    { IDD_MAP_SPECS_TEAMS, "IDD_MAP_SPECS_TEAMS", 260, 183, 0, "", kMapSpecsTeams },
    { IDD_TOWN_PROPS_SPELLS, "IDD_TOWN_PROPS_SPELLS", 260, 178, 0, "", kTownPropsSpells },
    { IDD_MONSTER_PROPS_TREASURE, "IDD_MONSTER_PROPS_TREASURE", 260, 119, 0, "", kMonsterPropsTreasure },
    { IDD_ARMY, "IDD_ARMY", 246, 121, kInside, "", kArmy },
    { IDD_TREASURE_PROPS_GUARDIANS, "IDD_TREASURE_PROPS_GUARDIANS", 260, 151, 0, "", kTreasurePropsGuardians },
    { IDD_ARTIFACT_PROPS_GENERAL, "IDD_ARTIFACT_PROPS_GENERAL", 260, 142, 0, "", kArtifactPropsGeneral },
    { IDD_SPELL_SCROLL_PROPS_GENERAL, "IDD_SPELL_SCROLL_PROPS_GENERAL", 260, 157, 0, "", kSpellScrollPropsGeneral },
    { IDD_RESOURCE_PROPS_GENERAL, "IDD_RESOURCE_PROPS_GENERAL", 260, 191, 0, "", kResourcePropsGeneral },
    { IDD_BLACK_BOX_PROPS_GENERAL, "IDD_BLACK_BOX_PROPS_GENERAL", 260, 87, 0, "", kBlackBoxPropsGeneral },
    { IDD_BLACK_BOX_PROPS_CONTENTS, "IDD_BLACK_BOX_PROPS_CONTENTS", 260, 165, 0, "", kBlackBoxPropsContents },
    { IDD_EXPERIENCE_BONUS, "IDD_EXPERIENCE_BONUS", 157, 14, kInside | kHidden, "", kExperienceBonus },
    { IDD_MANA_BONUS, "IDD_MANA_BONUS", 246, 14, kInside | kHidden, "", kManaBonus },
    { IDD_MORALE_BONUS, "IDD_MORALE_BONUS", 70, 100, kInside | kHidden, "", kMoraleBonus },
    { IDD_LUCK_BONUS, "IDD_LUCK_BONUS", 70, 100, kInside | kHidden, "", kLuckBonus },
    { IDD_RESOURCE_QUANTITIES, "IDD_RESOURCE_QUANTITIES", 206, 110, kInside, "", kResourceQuantities },
    { IDD_PRIMARY_SKILL_BONUSES, "IDD_PRIMARY_SKILL_BONUSES", 246, 30, kInside | kHidden, "", kPrimarySkillBonuses },
    { IDD_SECONDARY_SKILLS_CONTENTS, "IDD_SECONDARY_SKILLS_CONTENTS", 246, 126, kInside | kHidden, "", kSecondarySkillsContents },
    { IDD_EDIT_SECONDARY_SKILL, "IDD_EDIT_SECONDARY_SKILL", 214, 79, 0, "", kEditSecondarySkill },
    { IDD_ARTIFACTS_CONTENTS, "IDD_ARTIFACTS_CONTENTS", 246, 126, kInside | kHidden, "", kArtifactsContents },
    { IDD_SELECT_ARTIFACT, "IDD_SELECT_ARTIFACT", 200, 106, 0, "", kSelectArtifact },
    { IDD_SPELLS_CONTENTS, "IDD_SPELLS_CONTENTS", 246, 126, kInside | kHidden, "", kSpellsContents },
    { IDD_SELECT_SPELL, "IDD_SELECT_SPELL", 200, 106, 0, "", kSelectSpell },
    { IDD_EDIT_CREATURE_STACK, "IDD_EDIT_CREATURE_STACK", 214, 63, 0, "", kEditCreatureStack },
    { IDD_CREATURES_CONTENTS, "IDD_CREATURES_CONTENTS", 246, 127, kInside | kHidden, "", kCreaturesContents },
    { IDD_EVENT_PROPS_GENERAL, "IDD_EVENT_PROPS_GENERAL", 260, 151, 0, "", kEventPropsGeneral },
    { IDD_EDIT_TIMED_EVENT_GENERAL, "IDD_EDIT_TIMED_EVENT_GENERAL", 260, 210, 0, "", kEditTimedEventGeneral },
    { IDD_RESOURCES_CONTENTS, "IDD_RESOURCES_CONTENTS", 246, 110, kInside | kHidden, "", kResourcesContents },
    { IDD_EDIT_TIMED_EVENT_RESOURCES, "IDD_EDIT_TIMED_EVENT_RESOURCES", 246, 125, 0, "", kEditTimedEventResources },
    { IDD_TOWN_PROPS_TIMED_EVENTS, "IDD_TOWN_PROPS_TIMED_EVENTS", 260, 178, 0, "", kTownPropsTimedEvents },
    { IDD_EDIT_TOWN_EVENT_BUILDINGS, "IDD_EDIT_TOWN_EVENT_BUILDINGS", 260, 210, 0, "", kEditTownEventBuildings },
    { IDD_EDIT_TOWN_EVENT_CREATURES, "IDD_EDIT_TOWN_EVENT_CREATURES", 260, 191, 0, "", kEditTownEventCreatures },
    { IDD_REWARD_EXPERIENCE, "IDD_REWARD_EXPERIENCE", 129, 14, kInside | kHidden, "", kRewardExperience },
    { IDD_REWARD_MANA, "IDD_REWARD_MANA", 129, 14, kInside | kHidden, "", kRewardMana },
    { IDD_REWARD_MORALE, "IDD_REWARD_MORALE", 169, 10, kInside | kHidden, "", kRewardMorale },
    { IDD_REWARD_LUCK, "IDD_REWARD_LUCK", 169, 10, kInside | kHidden, "", kRewardLuck },
    { IDD_REWARD_RESOURCE, "IDD_REWARD_RESOURCE", 246, 29, kInside | kHidden, "", kRewardResource },
    { IDD_REWARD_PRIMARY_SKILL, "IDD_REWARD_PRIMARY_SKILL", 246, 29, kInside | kHidden, "", kRewardPrimarySkill },
    { IDD_REWARD_SECONDARY_SKILL, "IDD_REWARD_SECONDARY_SKILL", 246, 28, kInside | kHidden, "", kRewardSecondarySkill },
    { IDD_REWARD_ARTIFACT, "IDD_REWARD_ARTIFACT", 246, 13, kInside | kHidden, "", kRewardArtifact },
    { IDD_REWARD_SPELL, "IDD_REWARD_SPELL", 246, 13, kInside | kHidden, "", kRewardSpell },
    { IDD_REWARD_CREATURE, "IDD_REWARD_CREATURE", 246, 29, kInside | kHidden, "", kRewardCreature },
    { IDD_OBJECT_PROPS, "IDD_OBJECT_PROPS", 186, 53, 0, "", kObjectProps },
    { IDD_VICTORY_CONDITION_GENERAL, "IDD_VICTORY_CONDITION_GENERAL", 246, 22, kInside | kHidden, "", kVictoryConditionGeneral },
    { IDD_AQUIRE_ARTIFACT, "IDD_AQUIRE_ARTIFACT", 246, 26, kInside | kHidden, "", kAquireArtifact },
    { IDD_ACCUMULATE_CREATURES, "IDD_ACCUMULATE_CREATURES", 246, 56, kInside | kHidden, "", kAccumulateCreatures },
    { IDD_ACCUMULATE_RESOURCES, "IDD_ACCUMULATE_RESOURCES", 246, 56, kInside | kHidden, "", kAccumulateResources },
    { IDD_CAPTURE_TOWN, "IDD_CAPTURE_TOWN", 246, 39, kInside | kHidden, "", kCaptureTown },
    { IDD_DEFEAT_HERO, "IDD_DEFEAT_HERO", 246, 13, kInside | kHidden, "", kDefeatHero },
    { IDD_DEFEAT_MONSTER, "IDD_DEFEAT_MONSTER", 246, 27, kInside | kHidden, "", kDefeatMonster },
    { IDD_FLAG_ALL, "IDD_FLAG_ALL", 216, 22, kInside | kHidden, "", kFlagAll },
    { IDD_TRANSPORT_ARTIFACT, "IDD_TRANSPORT_ARTIFACT", 246, 42, kInside | kHidden, "", kTransportArtifact },
    { IDD_UPGRADE_TOWN, "IDD_UPGRADE_TOWN", 246, 78, kInside | kHidden, "", kUpgradeTown },
    { IDD_LOSE_TOWN, "IDD_LOSE_TOWN", 246, 13, kInside | kHidden, "", kLoseTown },
    { IDD_LOSE_HERO, "IDD_LOSE_HERO", 246, 13, kInside | kHidden, "", kLoseHero },
    { IDD_TIME_EXPIRES, "IDD_TIME_EXPIRES", 246, 13, kInside | kHidden, "", kTimeExpires },
    { IDD_MAP_VALIDATION, "IDD_MAP_VALIDATION", 230, 130, 0, "", kMapValidation },
    { IDD_BUILD_GRAIL, "IDD_BUILD_GRAIL", 246, 15, kInside | kHidden, "", kBuildGrail },
    { IDD_OPTIONS, "IDD_OPTIONS", 216, 135, 0, "", kOptions },
    { IDD_SHRINE_PROPS, "IDD_SHRINE_PROPS", 216, 146, 0, "", kShrineProps },
    { 306, "306", 186, 39, kNoClose, "Batch Conversion Progress", kDialog306 },
    { IDD_ABANDONED_MINE_PROPS, "IDD_ABANDONED_MINE_PROPS", 214, 63, 0, "", kAbandonedMineProps },
    { IDD_FIND, "IDD_FIND", 214, 165, 0, "", kFind },
    { IDD_RANDOM_GENERATOR_PROPS, "IDD_RANDOM_GENERATOR_PROPS", 230, 260, 0, "", kRandomGeneratorProps },
    { IDD_RANDOMLY_ALIGNED_GENERATOR_PROPS, "IDD_RANDOMLY_ALIGNED_GENERATOR_PROPS", 230, 221, 0, "", kRandomlyAlignedGeneratorProps },
    { IDD_RANDOMLY_LEVELED_GENERATOR_PROPS, "IDD_RANDOMLY_LEVELED_GENERATOR_PROPS", 230, 87, 0, "", kRandomlyLeveledGeneratorProps },
    { IDD_RANDOM_GENERATOR_OWNER, "IDD_RANDOM_GENERATOR_OWNER", 216, 13, kInside, "", kRandomGeneratorOwner },
    { IDD_RANDOM_GENERATOR_LEVEL, "IDD_RANDOM_GENERATOR_LEVEL", 216, 35, kInside, "", kRandomGeneratorLevel },
    { IDD_RANDOM_GENERATOR_ALIGNMENT, "IDD_RANDOM_GENERATOR_ALIGNMENT", 216, 170, kInside, "", kRandomGeneratorAlignment },
    { IDD_EDIT_QUEST, "IDD_EDIT_QUEST", 260, 205, 0, "", kEditQuest },
    { IDD_QUEST_EXPERIENCE_LEVEL, "IDD_QUEST_EXPERIENCE_LEVEL", 115, 14, kInside | kHidden, "", kQuestExperienceLevel },
    { IDD_QUEST_PRIMARY_SKILL_LEVEL, "IDD_QUEST_PRIMARY_SKILL_LEVEL", 129, 62, kInside | kHidden, "", kQuestPrimarySkillLevel },
    { IDD_QUEST_DEFEAT_HERO, "IDD_QUEST_DEFEAT_HERO", 246, 13, kInside | kHidden, "", kQuestDefeatHero },
    { IDD_QUEST_DEFEAT_MONSTER, "IDD_QUEST_DEFEAT_MONSTER", 246, 13, kInside | kHidden, "", kQuestDefeatMonster },
    { IDD_QUEST_BRING_ARTIFACTS, "IDD_QUEST_BRING_ARTIFACTS", 246, 67, kInside | kHidden, "", kQuestBringArtifacts },
    { IDD_QUEST_BRING_CREATURES, "IDD_QUEST_BRING_CREATURES", 246, 91, kInside | kHidden, "", kQuestBringCreatures },
    { IDD_QUEST_BRING_RESOURCES, "IDD_QUEST_BRING_RESOURCES", 225, 62, kInside | kHidden, "", kQuestBringResources },
    { IDD_EDIT_REWARD, "IDD_EDIT_REWARD", 260, 132, 0, "", kEditReward },
    { IDD_QUEST_GUARD_PROPS, "IDD_QUEST_GUARD_PROPS", 260, 223, 0, "", kQuestGuardProps },
    { IDD_HERO_PLACEHOLDER_PROPS, "IDD_HERO_PLACEHOLDER_PROPS", 214, 146, 0, "", kHeroPlaceholderProps },
    { IDD_HERO_PROPS_BIOGRAPHY, "IDD_HERO_PROPS_BIOGRAPHY", 260, 95, 0, "", kHeroPropsBiography },
    { IDD_MAP_SPECS_AVAILABLE_HEROES, "IDD_MAP_SPECS_AVAILABLE_HEROES", 260, 229, 0, "", kMapSpecsAvailableHeroes },
    { IDD_WITCH_HUT_PROPS, "IDD_WITCH_HUT_PROPS", 200, 116, 0, "", kWitchHutProps },
    { IDD_MAP_SPECS_ARTIFACTS, "IDD_MAP_SPECS_ARTIFACTS", 260, 229, 0, "", kMapSpecsArtifacts },
    { IDD_MAP_GENERATION_PROGRESS, "IDD_MAP_GENERATION_PROGRESS", 186, 39, kNoClose, "", kMapGenerationProgress },
    { IDD_HERO_PROPS_SPELLS, "IDD_HERO_PROPS_SPELLS", 260, 183, 0, "", kHeroPropsSpells },
    { IDD_HERO_PROPS_PRI_SKILLS, "IDD_HERO_PROPS_PRI_SKILLS", 260, 98, 0, "", kHeroPropsPriSkills },
    { IDD_MAP_SPECS_SPELLS, "IDD_MAP_SPECS_SPELLS", 260, 229, 0, "", kMapSpecsSpells },
    { IDD_MAP_SPECS_SEC_SKILLS, "IDD_MAP_SPECS_SEC_SKILLS", 260, 229, 0, "", kMapSpecsSecSkills },
    { IDD_OBSTACLE_TOOLKIT, "IDD_OBSTACLE_TOOLKIT", 120, 22, kInside | kHidden, "", kObstacleToolkit },
    { IDD_HERO_PROTOTYPE_PROPS_GENERAL, "IDD_HERO_PROTOTYPE_PROPS_GENERAL", 260, 166, 0, "", kHeroPrototypePropsGeneral },
    { IDD_HERO_PROTOTYPE_PROPS_BIOGRAPHY, "IDD_HERO_PROTOTYPE_PROPS_BIOGRAPHY", 260, 77, 0, "", kHeroPrototypePropsBiography },
    { IDD_HERO_PROTOTYPE_PROPS_PRI_SKILLS, "IDD_HERO_PROTOTYPE_PROPS_PRI_SKILLS", 260, 79, 0, "", kHeroPrototypePropsPriSkills },
    { IDD_PRIMARY_SKILLS, "IDD_PRIMARY_SKILLS", 246, 66, kInside, "", kPrimarySkills },
    { IDD_SECONDARY_SKILLS, "IDD_SECONDARY_SKILLS", 246, 138, kInside, "", kSecondarySkills },
    { IDD_HERO_PROTOTYPE_PROPS_SEC_SKILLS, "IDD_HERO_PROTOTYPE_PROPS_SEC_SKILLS", 260, 151, 0, "", kHeroPrototypePropsSecSkills },
    { IDD_ARTIFACTS, "IDD_ARTIFACTS", 246, 142, kInside, "", kArtifacts },
    { IDD_HERO_PROTOTYPE_PROPS_ARTIFACTS, "IDD_HERO_PROTOTYPE_PROPS_ARTIFACTS", 260, 158, 0, "", kHeroPrototypePropsArtifacts },
    { IDD_SPELLS, "IDD_SPELLS", 246, 152, kInside, "", kSpells },
    { IDD_HERO_PROTOTYPE_PROPS_SPELLS, "IDD_HERO_PROTOTYPE_PROPS_SPELLS", 260, 166, 0, "", kHeroPrototypePropsSpells },
    { IDD_QUEST_BE_A_SPECIFIC_HERO, "IDD_QUEST_BE_A_SPECIFIC_HERO", 246, 32, kInside | kHidden, "", kQuestBeASpecificHero },
    { IDD_QUEST_BELONG_TO_A_SPECIFIC_PLAYER, "IDD_QUEST_BELONG_TO_A_SPECIFIC_PLAYER", 246, 15, kInside | kHidden, "", kQuestBelongToASpecificPlayer },
};
