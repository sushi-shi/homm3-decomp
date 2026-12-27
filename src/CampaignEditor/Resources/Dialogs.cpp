// The campaign editor's dialogs, converted from its
// original Win32 resource script (CampaignEditor.rc) and edited by hand from now on.
// Positions and sizes are in dialog units (Dialogs/Resources.h); all dialogs
// were made for the font MS Sans Serif in 8 points. The captions come at run
// time from the editor's text file, so most rows have none.
#include "CampaignEditor/Resources.h"
#include "CampaignEditor/resource.h"
#include "Dialogs/StandardIds.h"

using namespace dialogs;

namespace {

const ControlTemplate kAboutbox[] = {
    { Kind::Picture, IDC_STATIC, { 7, 7, 21, 20 }, 0, "" },
    { Kind::Text, IDC_ABOUT_TITLE_STATIC, { 35, 7, 188, 8 }, 0, "" },
    { Kind::Text, IDC_ABOUT_VERSION_STATIC, { 35, 15, 188, 8 }, 0, "" },
    { Kind::Text, IDC_ABOUT_BUILD_STATIC, { 35, 31, 188, 8 }, 0, "" },
    { Kind::Text, IDC_ABOUT_COPYRIGHT_STATIC, { 35, 47, 188, 72 }, 0, "" },
    { Kind::Line, IDC_STATIC, { 7, 126, 216, 1 }, 0, "" },
    { Kind::PushButton, IDOK, { 159, 131, 64, 14 }, kDefault, "" },
};

const ControlTemplate kCampaignProps[] = {
    { Kind::Group, IDC_VERSION_GROUP, { 7, 7, 172, 39 }, 0, "" },
    { Kind::RadioButton, IDC_ARMAGEDDONS_BLADE_RADIO, { 15, 18, 156, 10 }, kGroupStart, "" },
    { Kind::RadioButton, IDC_SHADOW_OF_DEATH_RADIO, { 15, 30, 156, 10 }, 0, "" },
    { Kind::Text, IDC_CAMPAIGN_MAP_LABEL_STATIC, { 7, 51, 30, 8 }, 0, "" },
    { Kind::Text, IDC_CAMPAIGN_MAP_STATIC, { 44, 51, 135, 8 }, 0, "" },
    { Kind::Text, IDC_CAMPAIGN_NAME_STATIC, { 7, 65, 172, 8 }, 0, "" },
    { Kind::Edit, IDC_CAMPAIGN_NAME_EDIT, { 7, 74, 172, 14 }, 0, "" },
    { Kind::Text, IDC_CAMPAIGN_DESCRIPTION_STATIC, { 7, 94, 172, 8 }, 0, "" },
    { Kind::Edit, IDC_CAMPAIGN_DESCRIPTION_EDIT, { 7, 102, 172, 62 }, kLines, "" },
    { Kind::Text, IDC_MUSIC_STATIC, { 7, 171, 60, 8 }, 0, "" },
    { Kind::Combo, IDC_MUSIC_COMBO, { 74, 169, 105, 92 }, kSorted, "" },
    { Kind::CheckBox, IDC_DIFFICULTY_CHOICE_CHECK, { 7, 186, 243, 10 }, kTabStop, "" },
    { Kind::PushButton, IDOK, { 186, 7, 64, 14 }, kDefault, "" },
    { Kind::PushButton, IDCANCEL, { 186, 24, 64, 14 }, 0, "" },
    { Kind::PushButton, ID_HELP, { 186, 41, 64, 14 }, 0, "" },
};

const ControlTemplate kNewCampaign[] = {
    { Kind::Group, IDC_VERSION_GROUP, { 7, 7, 141, 39 }, 0, "" },
    { Kind::RadioButton, IDC_ARMAGEDDONS_BLADE_RADIO, { 15, 18, 125, 10 }, kGroupStart, "" },
    { Kind::RadioButton, IDC_SHADOW_OF_DEATH_RADIO, { 15, 30, 125, 10 }, 0, "" },
    { Kind::Text, IDC_NEW_CAMPAIGN_MAP_STATIC, { 7, 49, 141, 8 }, 0, "" },
    { Kind::List, IDC_MAP_LIST, { 7, 60, 141, 108 }, 0, "" },
    { Kind::PushButton, IDOK, { 155, 7, 64, 14 }, kDefault, "" },
    { Kind::PushButton, IDCANCEL, { 155, 24, 64, 14 }, 0, "" },
    { Kind::PushButton, ID_HELP, { 155, 41, 64, 14 }, 0, "" },
};

const ControlTemplate kScenarioPropsGeneral[] = {
    { Kind::Text, IDC_REGION_NAME_STATIC, { 7, 7, 65, 8 }, 0, "" },
    { Kind::Text, IDC_REGION_NAME_VALUE_STATIC, { 79, 7, 174, 8 }, 0, "" },
    { Kind::Text, IDC_REGION_COLOR_STATIC, { 7, 20, 65, 8 }, 0, "" },
    { Kind::Combo, IDC_REGION_COLOR_COMBO, { 79, 18, 100, 96 }, 0, "" },
    { Kind::Text, IDC_SCENARIO_NAME_STATIC, { 7, 33, 65, 8 }, 0, "" },
    { Kind::Text, IDC_SCENARIO_NAME_VALUE_STATIC, { 79, 33, 174, 8 }, 0, "" },
    { Kind::Group, IDC_MAP_FILE_GROUP, { 7, 45, 246, 43 }, 0, "" },
    { Kind::Text, IDC_MAP_FILE_STATIC, { 15, 55, 230, 8 }, 0, "" },
    { Kind::PushButton, IDC_IMPORT_BUTTON, { 28, 67, 64, 14 }, 0, "" },
    { Kind::PushButton, IDC_REFRESH_BUTTON, { 28, 67, 64, 14 }, 0, "" },
    { Kind::PushButton, IDC_EXPORT_BUTTON, { 97, 67, 64, 14 }, 0, "" },
    { Kind::PushButton, IDC_REMOVE_BUTTON, { 166, 67, 64, 14 }, 0, "" },
    { Kind::Text, IDC_DIFFICULTY_STATIC, { 7, 94, 65, 8 }, 0, "" },
    { Kind::Combo, IDC_DIFFICULTY_COMBO, { 79, 92, 100, 58 }, 0, "" },
    { Kind::Text, IDC_PREREQUISITES_STATIC, { 7, 110, 246, 8 }, 0, "" },
    { Kind::CheckList, IDC_PREREQUISITE_LIST, { 7, 120, 246, 42 }, kSorted, "" },
    { Kind::Text, IDC_REGION_TEXT_STATIC, { 7, 166, 246, 8 }, 0, "" },
    { Kind::Edit, IDC_MESSAGE_EDIT, { 7, 176, 246, 62 }, kLines | kEnterIsText, "" },
};

const ControlTemplate kScenarioPropsCrossover[] = {
    { Kind::Group, IDC_RETAIN_STATIC, { 7, 7, 246, 128 }, 0, "" },
    { Kind::CheckBox, IDC_EXPERIENCE_CHECK, { 15, 18, 111, 10 }, kTabStop, "" },
    { Kind::CheckBox, IDC_PRIMARY_SKILLS_CHECK, { 15, 30, 111, 10 }, kTabStop, "" },
    { Kind::CheckBox, IDC_SECONDARY_SKILLS_CHECK, { 15, 42, 111, 10 }, kTabStop, "" },
    { Kind::CheckBox, IDC_SPELLS_CHECK, { 133, 18, 111, 10 }, kTabStop, "" },
    { Kind::CheckBox, IDC_ARTIFACTS_CHECK, { 133, 30, 111, 10 }, kTabStop, "" },
    { Kind::Text, IDC_CREATURES_STATIC, { 15, 56, 230, 8 }, 0, "" },
    { Kind::CheckList, IDC_CREATURE_LIST, { 15, 66, 193, 60 }, kColumns, "" },
    { Kind::PushButton, IDC_ALL_BUTTON, { 215, 66, 30, 14 }, 0, "" },
    { Kind::PushButton, IDC_NONE_BUTTON, { 215, 82, 30, 14 }, 0, "" },
    { Kind::Text, IDC_ARTIFACTS_STATIC, { 7, 139, 246, 8 }, 0, "" },
    { Kind::CheckList, IDC_ARTIFACT_LIST, { 7, 149, 246, 60 }, kSorted | kColumns, "" },
};

const ControlTemplate kScenarioPropsPrologue[] = {
    { Kind::CheckBox, IDC_HAS_PROLOGUE_CHECK, { 7, 7, 246, 10 }, kTabStop, "" },
    { Kind::Line, IDC_STATIC, { 7, 21, 246, 1 }, 0, "" },
    { Kind::Text, IDC_MOVIE_STATIC, { 7, 26, 136, 8 }, 0, "" },
    { Kind::Picture, IDC_PREVIEW_STATIC, { 7, 36, 136, 74 }, kFrame, "" },
    { Kind::Combo, IDC_MOVIE_COMBO, { 7, 112, 136, 96 }, kSorted, "" },
    { Kind::Line, IDC_STATIC, { 150, 26, 1, 98 }, 0, "" },
    { Kind::Text, IDC_MUSIC_LIST_STATIC, { 158, 26, 95, 8 }, 0, "" },
    { Kind::List, IDC_MUSIC_LIST, { 158, 36, 95, 88 }, kSorted, "" },
    { Kind::Text, IDC_MESSAGE_STATIC, { 7, 128, 246, 8 }, 0, "" },
    { Kind::Edit, IDC_MESSAGE_EDIT, { 7, 138, 246, 62 }, kLines | kEnterIsText, "" },
};

const ControlTemplate kEditStartingBonus[] = {
    { Kind::Text, IDC_TYPE_STATIC, { 7, 7, 246, 8 }, 0, "" },
    { Kind::RadioButton, IDC_SPELL_RADIO, { 7, 17, 119, 10 }, kGroupStart, "" },
    { Kind::RadioButton, IDC_CREATURE_RADIO, { 7, 29, 119, 10 }, 0, "" },
    { Kind::RadioButton, IDC_BUILDING_RADIO, { 7, 41, 119, 10 }, 0, "" },
    { Kind::RadioButton, IDC_ARTIFACT_RADIO, { 7, 53, 119, 10 }, 0, "" },
    { Kind::RadioButton, IDC_SPELL_SCROLL_RADIO, { 134, 17, 119, 10 }, 0, "" },
    { Kind::RadioButton, IDC_PRIMARY_SKILL_RADIO, { 134, 29, 119, 10 }, 0, "" },
    { Kind::RadioButton, IDC_SECONDARY_SKILL_RADIO, { 134, 41, 119, 10 }, 0, "" },
    { Kind::RadioButton, IDC_RESOURCE_RADIO, { 134, 53, 119, 10 }, 0, "" },
    { Kind::Line, IDC_STATIC, { 7, 67, 246, 1 }, 0, "" },
    { Kind::Text, IDC_BONUS_FRAME, { 7, 72, 246, 78 }, kFrame, "" },
    { Kind::Line, IDC_STATIC, { 7, 153, 246, 1 }, 0, "" },
    { Kind::PushButton, IDOK, { 30, 159, 64, 14 }, kDefault | kGroupStart, "" },
    { Kind::PushButton, IDCANCEL, { 98, 159, 64, 14 }, 0, "" },
    { Kind::PushButton, ID_HELP, { 166, 159, 64, 14 }, 0, "" },
};

const ControlTemplate kStartingBonusSpell[] = {
    { Kind::Text, IDC_RECIPIENT_STATIC, { 0, 2, 82, 8 }, 0, "" },
    { Kind::Combo, IDC_RECIPIENT_COMBO, { 89, 0, 157, 96 }, 0, "" },
    { Kind::Text, IDC_SPELL_STATIC, { 0, 17, 82, 8 }, 0, "" },
    { Kind::Combo, IDC_SCROLL_SPELL_COMBO, { 89, 15, 157, 96 }, kSorted, "" },
};

const ControlTemplate kStartingBonusCreature[] = {
    { Kind::Text, IDC_RECIPIENT_STATIC, { 0, 2, 82, 8 }, 0, "" },
    { Kind::Combo, IDC_RECIPIENT_COMBO, { 89, 0, 157, 96 }, 0, "" },
    { Kind::Text, IDC_CREATURE_TYPE_STATIC, { 0, 17, 80, 8 }, 0, "" },
    { Kind::Combo, IDC_CREATURE_COMBO, { 89, 15, 157, 96 }, 0, "" },
    { Kind::Text, IDC_QUANTITY_STATIC, { 0, 33, 80, 8 }, 0, "" },
    { Kind::Edit, IDC_STACK_QUANTITY_EDIT, { 89, 30, 40, 14 }, kDigits, "" },
    { Kind::Spin, IDC_STACK_QUANTITY_SPIN, { 119, 30, 10, 14 }, kInsideEdit, "" },
};

const ControlTemplate kStartingBonusBuilding[] = {
    { Kind::Text, IDC_BUILDING_STATIC, { 0, 2, 82, 8 }, 0, "" },
    { Kind::Combo, IDC_BUILDING_COMBO, { 89, 0, 157, 96 }, 0, "" },
};

const ControlTemplate kStartingBonusPrimarySkill[] = {
    { Kind::Text, IDC_RECIPIENT_STATIC, { 0, 2, 82, 8 }, 0, "" },
    { Kind::Combo, IDC_RECIPIENT_COMBO, { 89, 0, 157, 96 }, 0, "" },
    { Kind::Text, IDC_ATTACK_STATIC, { 0, 18, 82, 8 }, 0, "" },
    { Kind::Edit, IDC_ATTACK_EDIT, { 89, 15, 40, 14 }, kDigits, "" },
    { Kind::Spin, IDC_ATTACK_SPIN, { 119, 15, 10, 14 }, kInsideEdit, "" },
    { Kind::Text, IDC_DEFENSE_STATIC, { 0, 34, 82, 8 }, 0, "" },
    { Kind::Edit, IDC_DEFENSE_EDIT, { 89, 31, 40, 14 }, kDigits, "" },
    { Kind::Spin, IDC_DEFENSE_SPIN, { 119, 31, 10, 14 }, kInsideEdit, "" },
    { Kind::Text, IDC_SPELL_POWER_STATIC, { 0, 50, 82, 8 }, 0, "" },
    { Kind::Edit, IDC_SPELL_POWER_EDIT, { 89, 47, 40, 14 }, kDigits, "" },
    { Kind::Spin, IDC_SPELL_POWER_SPIN, { 119, 47, 10, 14 }, kInsideEdit, "" },
    { Kind::Text, IDC_KNOWLEDGE_STATIC, { 0, 66, 82, 8 }, 0, "" },
    { Kind::Edit, IDC_KNOWLEDGE_EDIT, { 89, 63, 40, 14 }, kDigits, "" },
    { Kind::Spin, IDC_KNOWLEDGE_SPIN, { 119, 63, 10, 14 }, kInsideEdit, "" },
};

const ControlTemplate kStartingBonusSecondarySkill[] = {
    { Kind::Text, IDC_RECIPIENT_STATIC, { 0, 2, 82, 8 }, 0, "" },
    { Kind::Combo, IDC_RECIPIENT_COMBO, { 89, 0, 157, 96 }, 0, "" },
    { Kind::Text, IDC_SECONDARY_SKILL_STATIC, { 0, 17, 82, 8 }, 0, "" },
    { Kind::Combo, IDC_SECONDARY_SKILL_COMBO, { 89, 15, 157, 96 }, 0, "" },
    { Kind::Text, IDC_MASTERY_STATIC, { 0, 32, 82, 8 }, 0, "" },
    { Kind::Combo, IDC_MASTERY_COMBO, { 89, 30, 157, 40 }, 0, "" },
};

const ControlTemplate kStartingBonusArtifact[] = {
    { Kind::Text, IDC_RECIPIENT_STATIC, { 0, 2, 82, 8 }, 0, "" },
    { Kind::Combo, IDC_RECIPIENT_COMBO, { 89, 0, 157, 96 }, 0, "" },
    { Kind::Text, IDC_ARTIFACT_STATIC, { 0, 17, 82, 8 }, 0, "" },
    { Kind::Combo, IDC_ARTIFACT_COMBO, { 89, 15, 157, 96 }, kSorted, "" },
};

const ControlTemplate kScenarioPropsStartingOptions[] = {
    { Kind::Text, IDC_OPTIONS_TYPE_STATIC, { 7, 7, 246, 8 }, 0, "" },
    { Kind::RadioButton, IDC_BONUS_OPTIONS_RADIO, { 7, 17, 246, 10 }, kGroupStart, "" },
    { Kind::RadioButton, IDC_CROSSOVER_OPTIONS_RADIO, { 7, 29, 246, 10 }, 0, "" },
    { Kind::RadioButton, IDC_STARTING_HERO_OPTIONS_RADIO, { 7, 41, 246, 10 }, 0, "" },
    { Kind::Line, IDC_STATIC, { 7, 55, 246, 1 }, 0, "" },
    { Kind::Text, IDC_BONUS_FRAME, { 7, 60, 246, 72 }, kFrame, "" },
};

const ControlTemplate kEditCrossoverScenarioOption[] = {
    { Kind::Text, IDC_SCENARIO_STATIC, { 7, 9, 70, 8 }, 0, "" },
    { Kind::Combo, IDC_SCENARIO_COMBO, { 84, 7, 139, 96 }, 0, "" },
    { Kind::Text, IDC_PLAYER_STATIC, { 7, 25, 70, 8 }, 0, "" },
    { Kind::Combo, IDC_PLAYER_COMBO, { 84, 23, 139, 96 }, 0, "" },
    { Kind::PushButton, IDOK, { 14, 41, 64, 14 }, kDefault, "" },
    { Kind::PushButton, IDCANCEL, { 82, 41, 64, 14 }, 0, "" },
    { Kind::PushButton, ID_HELP, { 150, 41, 64, 14 }, 0, "" },
};

const ControlTemplate kStartingOptionsBonus[] = {
    { Kind::Text, IDC_PLAYER_STATIC, { 0, 2, 70, 8 }, 0, "" },
    { Kind::Combo, IDC_PLAYER_COMBO, { 77, 0, 169, 96 }, 0, "" },
    { Kind::Text, IDC_OPTIONS_STATIC, { 0, 16, 246, 10 }, kFrame, "" },
    { Kind::List, IDC_BONUS_LIST, { 0, 26, 246, 27 }, 0, "" },
    { Kind::PushButton, IDC_ADD_BUTTON, { 0, 57, 78, 14 }, 0, "" },
    { Kind::PushButton, IDC_EDIT_BUTTON, { 83, 57, 78, 14 }, 0, "" },
    { Kind::PushButton, IDC_DELETE_BUTTON, { 166, 57, 79, 14 }, 0, "" },
};

const ControlTemplate kStartingOptionsCrossoverScenario[] = {
    { Kind::Text, IDC_SCENARIO_STATIC, { 0, 0, 146, 10 }, kFrame, "" },
    { Kind::Text, IDC_PLAYER_STATIC, { 146, 0, 100, 10 }, kFrame, "" },
    { Kind::List, IDC_CROSSOVER_SCENARIO_LIST, { 0, 10, 246, 27 }, 0, "" },
    { Kind::PushButton, IDC_ADD_BUTTON, { 0, 41, 78, 14 }, 0, "" },
    { Kind::PushButton, IDC_EDIT_BUTTON, { 83, 41, 78, 14 }, 0, "" },
    { Kind::PushButton, IDC_DELETE_BUTTON, { 166, 41, 79, 14 }, 0, "" },
};

const ControlTemplate kStartingOptionsStartingHero[] = {
    { Kind::Text, IDC_HERO_COLUMN_STATIC, { 0, 0, 146, 10 }, kFrame, "" },
    { Kind::Text, IDC_PLAYER_STATIC, { 146, 0, 100, 10 }, kFrame, "" },
    { Kind::List, IDC_STARTING_HERO_LIST, { 0, 10, 246, 27 }, 0, "" },
    { Kind::PushButton, IDC_ADD_BUTTON, { 0, 41, 78, 14 }, 0, "" },
    { Kind::PushButton, IDC_EDIT_BUTTON, { 83, 41, 78, 14 }, 0, "" },
    { Kind::PushButton, IDC_DELETE_BUTTON, { 166, 41, 79, 14 }, 0, "" },
};

const ControlTemplate kEditStartingHeroOption[] = {
    { Kind::Text, IDC_HERO_STATIC, { 7, 9, 70, 8 }, 0, "" },
    { Kind::Combo, IDC_HERO_COMBO, { 84, 7, 139, 96 }, 0, "" },
    { Kind::Text, IDC_PLAYER_STATIC, { 7, 25, 70, 8 }, 0, "" },
    { Kind::Combo, IDC_PLAYER_COMBO, { 84, 23, 139, 96 }, 0, "" },
    { Kind::PushButton, IDOK, { 14, 41, 64, 14 }, kDefault, "" },
    { Kind::PushButton, IDCANCEL, { 82, 41, 64, 14 }, 0, "" },
    { Kind::PushButton, ID_HELP, { 150, 41, 64, 14 }, 0, "" },
};

const ControlTemplate kStartingBonusResource[] = {
    { Kind::Text, IDC_RESOURCE_STATIC, { 0, 2, 82, 8 }, 0, "" },
    { Kind::Combo, IDC_RESOURCE_COMBO, { 89, 0, 157, 96 }, 0, "" },
    { Kind::Text, IDC_QUANTITY_STATIC, { 0, 18, 82, 8 }, 0, "" },
    { Kind::Edit, IDC_AMOUNT_EDIT, { 89, 15, 40, 14 }, kDigits, "" },
    { Kind::Spin, IDC_AMOUNT_SPIN, { 120, 15, 9, 14 }, kInsideEdit, "" },
};

}

const DialogTemplate kCampaignEditorDialogs[20] = {
    { IDD_ABOUTBOX, "IDD_ABOUTBOX", 230, 151, 0, "", kAboutbox },
    { IDD_CAMPAIGN_PROPS, "IDD_CAMPAIGN_PROPS", 257, 204, 0, "", kCampaignProps },
    { IDD_NEW_CAMPAIGN, "IDD_NEW_CAMPAIGN", 226, 175, 0, "", kNewCampaign },
    { IDD_SCENARIO_PROPS_GENERAL, "IDD_SCENARIO_PROPS_GENERAL", 260, 246, 0, "", kScenarioPropsGeneral },
    { IDD_SCENARIO_PROPS_CROSSOVER, "IDD_SCENARIO_PROPS_CROSSOVER", 260, 217, 0, "", kScenarioPropsCrossover },
    { IDD_SCENARIO_PROPS_PROLOGUE, "IDD_SCENARIO_PROPS_PROLOGUE", 260, 207, 0, "", kScenarioPropsPrologue },
    { IDD_EDIT_STARTING_BONUS, "IDD_EDIT_STARTING_BONUS", 260, 180, 0, "", kEditStartingBonus },
    { IDD_STARTING_BONUS_SPELL, "IDD_STARTING_BONUS_SPELL", 246, 28, kInside | kHidden, "", kStartingBonusSpell },
    { IDD_STARTING_BONUS_CREATURE, "IDD_STARTING_BONUS_CREATURE", 246, 45, kInside | kHidden, "", kStartingBonusCreature },
    { IDD_STARTING_BONUS_BUILDING, "IDD_STARTING_BONUS_BUILDING", 246, 13, kInside | kHidden, "", kStartingBonusBuilding },
    { IDD_STARTING_BONUS_PRIMARY_SKILL, "IDD_STARTING_BONUS_PRIMARY_SKILL", 246, 78, kInside | kHidden, "", kStartingBonusPrimarySkill },
    { IDD_STARTING_BONUS_SECONDARY_SKILL, "IDD_STARTING_BONUS_SECONDARY_SKILL", 246, 44, kInside | kHidden, "", kStartingBonusSecondarySkill },
    { IDD_STARTING_BONUS_ARTIFACT, "IDD_STARTING_BONUS_ARTIFACT", 246, 28, kInside | kHidden, "", kStartingBonusArtifact },
    { IDD_SCENARIO_PROPS_STARTING_OPTIONS, "IDD_SCENARIO_PROPS_STARTING_OPTIONS", 260, 138, 0, "", kScenarioPropsStartingOptions },
    { IDD_EDIT_CROSSOVER_SCENARIO_OPTION, "IDD_EDIT_CROSSOVER_SCENARIO_OPTION", 230, 62, 0, "", kEditCrossoverScenarioOption },
    { IDD_STARTING_OPTIONS_BONUS, "IDD_STARTING_OPTIONS_BONUS", 246, 72, kInside | kHidden, "", kStartingOptionsBonus },
    { IDD_STARTING_OPTIONS_CROSSOVER_SCENARIO, "IDD_STARTING_OPTIONS_CROSSOVER_SCENARIO", 246, 56, kInside | kHidden, "", kStartingOptionsCrossoverScenario },
    { IDD_STARTING_OPTIONS_STARTING_HERO, "IDD_STARTING_OPTIONS_STARTING_HERO", 246, 56, kInside | kHidden, "", kStartingOptionsStartingHero },
    { IDD_EDIT_STARTING_HERO_OPTION, "IDD_EDIT_STARTING_HERO_OPTION", 230, 62, 0, "", kEditStartingHeroOption },
    { IDD_STARTING_BONUS_RESOURCE, "IDD_STARTING_BONUS_RESOURCE", 246, 30, kInside | kHidden, "", kStartingBonusResource },
};
