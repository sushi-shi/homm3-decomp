// Each entry refers to its slot in the text table loaded from editor.txt.
#ifndef HOMM3_EDITOR_MAPEDITORTEXT_H
#define HOMM3_EDITOR_MAPEDITORTEXT_H

#include "Platform/Utf8.h"

enum { kNumGeneralStrings = 248 };
extern const utf8::Text& kAppTitleStr;
extern const utf8::Text& kCopyrightStr;
extern const utf8::Text& kVersionFmtStr;
extern const utf8::Text& kMapFileFilterStr;
extern const utf8::Text& kMapFileRegNameStr;
extern const utf8::Text& kMapSpecsSheetCaptionStr;
extern const utf8::Text& kObjectPropertiesCaptionFmtStr;
extern const utf8::Text& kEditTimedEventSheetCaptionStr;
extern const utf8::Text& kSelNoneStr;
extern const utf8::Text& kRandomStr;
extern const utf8::Text& kUnknownStr;
extern const utf8::Text& kBackpackStr;
extern const utf8::Text& kExperienceStr;
extern const utf8::Text& kManaStr;
extern const utf8::Text& kMoraleStr;
extern const utf8::Text& kLuckStr;
extern const utf8::Text& kResourceStr;
extern const utf8::Text& kResourcesStr;
extern const utf8::Text& kPrimarySkillStr;
extern const utf8::Text& kPrimarySkillsStr;
extern const utf8::Text& kArtifactStr;
extern const utf8::Text& kArtifactsStr;
extern const utf8::Text& kSpellStr;
extern const utf8::Text& kSpellsStr;
extern const utf8::Text& kCreatureStr;
extern const utf8::Text& kCreaturesStr;
extern const utf8::Text& kSecondarySkillStr;
extern const utf8::Text& kSecondarySkillsStr;
extern const utf8::Text& kPlayerNameFmtStr;
extern const utf8::Text& kPlayerNoneStr;
extern const utf8::Text& kNeverStr;
extern const utf8::Text& kEveryDayStr;
extern const utf8::Text& kEvery2DaysStr;
extern const utf8::Text& kEvery3DaysStr;
extern const utf8::Text& kEvery4DaysStr;
extern const utf8::Text& kEvery5DaysStr;
extern const utf8::Text& kEvery6DaysStr;
extern const utf8::Text& kEvery7DaysStr;
extern const utf8::Text& kEvery14DaysStr;
extern const utf8::Text& kEvery21DaysStr;
extern const utf8::Text& kEvery28DaysStr;
extern const utf8::Text& kMaxObjectsOfTypeFmtStr;
extern const utf8::Text& kNoMoreClassHeroesStr;
extern const utf8::Text& kSelectPlayerBeforePlacingHeroStr;
extern const utf8::Text& kMaxHeroesPerPlayerFmtStr;
extern const utf8::Text& kGrailAlreadyPlacedStr;
extern const utf8::Text& kGrailPlacedTooCloseToEdgeFmtStr;
extern const utf8::Text& kNowhereToPasteStr;
extern const utf8::Text& kDebugBuildStr;
extern const utf8::Text& kReleaseBuildStr;
extern const utf8::Text& kNeed16BitColorStr;
extern const utf8::Text& kInvalidMapVersionFmtStr;
extern const utf8::Text& kInvalidMapFileStr;
extern const utf8::Text& k2DaysStr;
extern const utf8::Text& k3DaysStr;
extern const utf8::Text& k4DaysStr;
extern const utf8::Text& k5DaysStr;
extern const utf8::Text& k6DaysStr;
extern const utf8::Text& k1WeekStr;
extern const utf8::Text& k2WeeksStr;
extern const utf8::Text& k3WeeksStr;
extern const utf8::Text& k4WeeksStr;
extern const utf8::Text& k5WeeksStr;
extern const utf8::Text& k6WeeksStr;
extern const utf8::Text& k7WeeksStr;
extern const utf8::Text& k2MonthsStr;
extern const utf8::Text& k3MonthsStr;
extern const utf8::Text& k4MonthsStr;
extern const utf8::Text& k5MonthsStr;
extern const utf8::Text& k6MonthsStr;
extern const utf8::Text& k7MonthsStr;
extern const utf8::Text& k8MonthsStr;
extern const utf8::Text& k9MonthsStr;
extern const utf8::Text& k10MonthsStr;
extern const utf8::Text& k11MonthsStr;
extern const utf8::Text& k12MonthsStr;
extern const utf8::Text& kAnyTownStr;
extern const utf8::Text& kObjectAtLocationFmtStr;
extern const utf8::Text& kSpecificHeroAndClassFmtStr;
extern const utf8::Text& kRandomMonsterStr;
extern const utf8::Text& kRandomMonstersStr;
extern const utf8::Text& kWarriorStr;
extern const utf8::Text& kBuilderStr;
extern const utf8::Text& kExplorerStr;
extern const utf8::Text& kWarningStr;
extern const utf8::Text& kHeroesNeedOwnerStr;
extern const utf8::Text& kPlayerHasMaxHeroesStr;
extern const utf8::Text& kContinuingWillDeleteHeroFmtStr;
extern const utf8::Text& kNoMoreHeroesStr;
extern const utf8::Text& kNoPlayersOnMapStr;
extern const utf8::Text& kRandomTownStr;
extern const utf8::Text& kTeamFmtStr;
extern const utf8::Text& kThereAreNoPlayersOnMapStr;
extern const utf8::Text& kThereAreNoTownsOnMapStr;
extern const utf8::Text& kMapHasNoNameStr;
extern const utf8::Text& kMapHasNoDescStr;
extern const utf8::Text& kGrailPlacedButNoObelisksStr;
extern const utf8::Text& kPlayerOwnsObjectsButNotPresentFmtStr;
extern const utf8::Text& kTownHasShipyardButIsLandlockedFmtStr;
extern const utf8::Text& kOnlyOneMonolithOnMapFmtStr;
extern const utf8::Text& kMonolithEntranceButNoExitFmtStr;
extern const utf8::Text& kMonolithExitButNoEntranceFmtStr;
extern const utf8::Text& kSubterraneanGatesOnOneLayerMapStr;
extern const utf8::Text& kMoreSubterraneanGatesAboveThanBelowStr;
extern const utf8::Text& kMoreSubterraneanGatesBelowThanAboveStr;
extern const utf8::Text& kSeersHutQuestArtifactNotOnMapFmtStr;
extern const utf8::Text& kOnePlayerPresentButNoSpecialVictoryConditionStr;
extern const utf8::Text& kOnePlayerPresentButNormalVictoryNotDisabledStr;
extern const utf8::Text& kThereAreNoProblemsWithMapStr;
extern const utf8::Text& kSVCAquireArtifactButArtifactNotPresentFmtStr;
extern const utf8::Text& kSVCAquireArtifactButHeroHasArtifactFmtStr;
extern const utf8::Text& kSVCAccumCreaturePlayerAlreadyHasEnoughCreaturesFmtStr;
extern const utf8::Text& kSVCUpgradeTownBuildingsAlreadyBuiltFmtStr;
extern const utf8::Text& kSVCUpgradeTownBuildingsDisabledFmtStr;
extern const utf8::Text& kSVCBuildGrailStructAlreadyBuiltFmtStr;
extern const utf8::Text& kSVCBuildGrailStructDisabledFmtStr;
extern const utf8::Text& kSVCBuildGrailStructNowhereToBuildStr;
extern const utf8::Text& kSVCDefeatHeroBelongsToHumanFmtStr;
extern const utf8::Text& kSVCCaptureTownAlreadyOwnedFmtStr;
extern const utf8::Text& kSVCCaptureTownOwnedByHumanFmtStr;
extern const utf8::Text& kSVCFlagGeneratorsNoGeneratorsOnMapStr;
extern const utf8::Text& kSVCFlagGeneratorsPlayerOwnsAllGeneratorsFmtStr;
extern const utf8::Text& kSVCFlagMinesNoMinesOnMapStr;
extern const utf8::Text& kSVCFlagMinesPlayerAlreadyOwnsAllMinesFmtStr;
extern const utf8::Text& kSVCTransportArtifactNotPresentFmtStr;
extern const utf8::Text& kSLCLoseTownNotOwnedFmtStr;
extern const utf8::Text& kSLCLoseTownTeamNotHumanFmtStr;
extern const utf8::Text& kSLCLoseTownMultipleHumanTeamsFmtStr;
extern const utf8::Text& kSLCLoseTownPlayerNotHumanFmtStr;
extern const utf8::Text& kSLCLoseTownMultipleHumanPlayersFmtStr;
extern const utf8::Text& kSLCLoseHeroNotOwnedFmtStr;
extern const utf8::Text& kSLCLoseHeroTeamNotHumanFmtStr;
extern const utf8::Text& kSLCLoseHeroMultipleHumanTeamsFmtStr;
extern const utf8::Text& kSLCLoseHeroPlayerNotHumanFmtStr;
extern const utf8::Text& kSLCLoseHeroMultipleHumanPlayersFmtStr;
extern const utf8::Text& kRecoverAutosavedMapStr;
extern const utf8::Text& kTextFileFilterStr;
extern const utf8::Text& kUnableToImportTextFmtStr;
extern const utf8::Text& kTextImportedSuccessfullyFmtStr;
extern const utf8::Text& kMapNameStr;
extern const utf8::Text& kMapDescriptionStr;
extern const utf8::Text& kRumorsStr;
extern const utf8::Text& kTimedEventsStr;
extern const utf8::Text& kObjectsStr;
extern const utf8::Text& kNameStr;
extern const utf8::Text& kMessageStr;
extern const utf8::Text& kTextStr;
extern const utf8::Text& kVisitingHeroFmtStr;
extern const utf8::Text& kEndOfFileStr;
extern const utf8::Text& kTimedEventNameFmtStr;
extern const utf8::Text& kObjectNotFoundStr;
extern const utf8::Text& kToolbarCaptionStr;
extern const utf8::Text& kModeBarCaptionStr;
extern const utf8::Text& kOneWhirlpoolStr;
extern const utf8::Text& kObjectIsUnreachableFmtStr;
extern const utf8::Text& kOKStr;
extern const utf8::Text& kCancelStr;
extern const utf8::Text& kHelpStr;
extern const utf8::Text& kGeneralPageCaptionStr;
extern const utf8::Text& kContentsPageCaptionStr;
extern const utf8::Text& kResourcesPageCaptionStr;
extern const utf8::Text& kBuildingsPageCaptionStr;
extern const utf8::Text& kCreaturesPageCaptionStr;
extern const utf8::Text& kSecondarySkillsPageCaptionStr;
extern const utf8::Text& kSpecialLossConditionPageCaptionStr;
extern const utf8::Text& kPlayerSpecsPageCaptionStr;
extern const utf8::Text& kRumorsPageCaptionStr;
extern const utf8::Text& kTeamsPageCaptionStr;
extern const utf8::Text& kTimedEventsPageCaptionStr;
extern const utf8::Text& kSpecialVictoryConditionPageCaptionStr;
extern const utf8::Text& kTreasurePageCaptionStr;
extern const utf8::Text& kGarrisonPageCaptionStr;
extern const utf8::Text& kSpellsPageCaptionStr;
extern const utf8::Text& kGuardiansPageCaptionStr;
extern const utf8::Text& kArtifactsPageCaptionStr;
extern const utf8::Text& kAboutBoxCaptionStr;
extern const utf8::Text& kEditArtifactCaptionStr;
extern const utf8::Text& kEditCreatureStackCaptionStr;
extern const utf8::Text& kEditRumorCaptionStr;
extern const utf8::Text& kEditSecondarySkillCaptionStr;
extern const utf8::Text& kFindCaptionStr;
extern const utf8::Text& kMapValidationCaptionStr;
extern const utf8::Text& kNewMapCaptionStr;
extern const utf8::Text& kOptionsCaptionStr;
extern const utf8::Text& kSelectArtifactCaptionStr;
extern const utf8::Text& kSelectHeroClassCaptionStr;
extern const utf8::Text& kSelectSpellCaptionStr;
extern const utf8::Text& kCustomizeCheckStr;
extern const utf8::Text& kBrushStr;
extern const utf8::Text& kTerrainTypeStr;
extern const utf8::Text& kRiverTypeStr;
extern const utf8::Text& kRoadTypeStr;
extern const utf8::Text& kPlacementRadiusStaticStr;
extern const utf8::Text& kStandStillStr;
extern const utf8::Text& kRadiusOneSquareStr;
extern const utf8::Text& kRadiusTwoSquaresStr;
extern const utf8::Text& kRadiusThreeSquaresStr;
extern const utf8::Text& kRadiusFourSquaresStr;
extern const utf8::Text& kRadiusFiveSquaresStr;
extern const utf8::Text& kRadiusSixSquaresStr;
extern const utf8::Text& kRadiusSevenSquaresStr;
extern const utf8::Text& kRadiusEightSquaresStr;
extern const utf8::Text& kRadiusNineSquaresStr;
extern const utf8::Text& kRadiusTenSquaresStr;
extern const utf8::Text& kProblemsStaticStr;
extern const utf8::Text& kNoPropertiesStr;
extern const utf8::Text& kContinuingWillDeleteUndergroundLayerStr;
extern const utf8::Text& kRandomDwellingFmtStr;
extern const utf8::Text& kRandomTownDwellingFmtStr;
extern const utf8::Text& kBiographyStr;
extern const utf8::Text& kMapGenerationProgressCaptionStr;
extern const utf8::Text& kGeneratingMapStr;
extern const utf8::Text& kUnableToGenerateRandomMapStr;
extern const utf8::Text& kHeroesStr;
extern const utf8::Text& kQuestObjectHasNoQuestFmtStr;
extern const utf8::Text& kObjectNeedsABOrSoDStr;
extern const utf8::Text& kNoQuestStr;
extern const utf8::Text& kQuestExperienceLevelFmtStr;
extern const utf8::Text& kQuestPrimarySkillLevelFmtStr;
extern const utf8::Text& kQuestAchieveFmtStr;
extern const utf8::Text& kQuestAchieveTheFollowingStr;
extern const utf8::Text& kQuestDefeatHeroFmtStr;
extern const utf8::Text& kQuestDefeatMonsterFmtStr;
extern const utf8::Text& kQuestReturnWithTheFollowingStr;
extern const utf8::Text& kQuestReturnWithArtifactFmtStr;
extern const utf8::Text& kQuestReturnWithCreaturesFmtStr;
extern const utf8::Text& kQuestReturnWithResourcesFmtStr;
extern const utf8::Text& kProposalMessageStr;
extern const utf8::Text& kProgressMessageStr;
extern const utf8::Text& kCompletionMessageStr;
extern const utf8::Text& kAndStr;
extern const utf8::Text& kUndergroundStr;
extern const utf8::Text& kNoRewardStr;
extern const utf8::Text& kRewardExperienceFmtStr;
extern const utf8::Text& kRewardManaFmtStr;
extern const utf8::Text& kRewardMoraleFmtStr;
extern const utf8::Text& kRewardLuckFmtStr;
extern const utf8::Text& kRewardSpellFmtStr;
extern const utf8::Text& kKeymastersTentButNoBorderFmtStr;
extern const utf8::Text& kBorderGuardButNoKeymastersTentFmtStr;
extern const utf8::Text& kBorderGateButNoKeymastersTentFmtStr;
extern const utf8::Text& kHutOfTheMagiButNoEyeStr;
extern const utf8::Text& kEyeOfTheMagiButNoHutStr;
extern const utf8::Text& kTooFewAvailableHeroesFmtStr;
extern const utf8::Text& kAllArtifactsDisabledOrReservedStr;
extern const utf8::Text& kObjectNeedsSoDStr;
extern const utf8::Text& kObjectNeedsABInstalledStr;
extern const utf8::Text& kHeroesPageCaptionStr;

// editor.txt "Abandoned Mine Properties Dialog"
namespace SAbandonedMinePropsDlgText {
enum { kNumStrings = 7 };
extern const utf8::Text& kPotentialResourcesStaticStr;
extern const utf8::Text& kRes2CheckStr;
extern const utf8::Text& kRes3CheckStr;
extern const utf8::Text& kRes4CheckStr;
extern const utf8::Text& kRes5CheckStr;
extern const utf8::Text& kRes6CheckStr;
extern const utf8::Text& kRes7CheckStr;
}

// editor.txt "Army Dialog"
namespace SArmyDlgText {
enum { kNumStrings = 3 };
extern const utf8::Text& kTypeStaticStr;
extern const utf8::Text& kQuantityStaticStr;
extern const utf8::Text& kSlotStaticFmtStr;
}

// editor.txt "Garrison Properties Dialog"
namespace SGarrisonPropertiesDlgText {
enum { kNumStrings = 5 };
extern const utf8::Text& kOwnerStaticStr;
extern const utf8::Text& kNoneRadioStr;
extern const utf8::Text& kPlayerRadioFmtStr;
extern const utf8::Text& kCreaturesStaticStr;
extern const utf8::Text& kRemovableCheckStr;
}

// editor.txt "Artifact Properties General Page"
namespace SArtifactPropsGeneralPageText {
enum { kNumStrings = 4 };
extern const utf8::Text& kTypeStaticStr;
extern const utf8::Text& kMessageStaticStr;
extern const utf8::Text& kNoteStaticStr;
extern const utf8::Text& kSpellStaticStr;
}

// editor.txt "Black Box Properties General Page"
namespace SBlackBoxPropsGeneralPageText {
enum { kNumStrings = 1 };
extern const utf8::Text& kMessageStaticStr;
}

// editor.txt "Event Properties General Page"
namespace SEventPropsGeneralPageText {
enum { kNumStrings = 4 };
extern const utf8::Text& kAllowedPlayersStaticStr;
extern const utf8::Text& kPlayerCheckFmtStr;
extern const utf8::Text& kAllowComputerCheckStr;
extern const utf8::Text& kCancelCheckStr;
}

// editor.txt "Black Box Properties Contents Page"
namespace SBlackBoxPropsContentsPageText {
enum { kNumStrings = 28 };
extern const utf8::Text& kCategoryStaticStr;
extern const utf8::Text& kAddButtonStr;
extern const utf8::Text& kEditButtonStr;
extern const utf8::Text& kRemoveButtonStr;
extern const utf8::Text& kRemoveAllButtonStr;
extern const utf8::Text& kArtifactsStaticStr;
extern const utf8::Text& kCreatureTypeStaticStr;
extern const utf8::Text& kQuantityStaticStr;
extern const utf8::Text& kExperienceBonusStaticStr;
extern const utf8::Text& kLuckBonusStaticStr;
extern const utf8::Text& kNoneRadioStr;
extern const utf8::Text& kPlusOneRadioStr;
extern const utf8::Text& kPlusTwoRadioStr;
extern const utf8::Text& kPlusThreeRadioStr;
extern const utf8::Text& kMinusOneRadioStr;
extern const utf8::Text& kMinusTwoRadioStr;
extern const utf8::Text& kMinusThreeRadioStr;
extern const utf8::Text& kManaBonusStaticStr;
extern const utf8::Text& kGiveRadioStr;
extern const utf8::Text& kTakeRadioStr;
extern const utf8::Text& kMoraleBonusStaticStr;
extern const utf8::Text& kAttackSkillStaticStr;
extern const utf8::Text& kDefenseSkillStaticStr;
extern const utf8::Text& kSpellPowerStaticStr;
extern const utf8::Text& kKnowledgeStaticStr;
extern const utf8::Text& kSecondarySkillStaticStr;
extern const utf8::Text& kMasteryStaticStr;
extern const utf8::Text& kSpellsStaticStr;
}

// editor.txt "Resource Quantities Dialog"
namespace SResourceQuantitiesDlgText {
enum { kNumStrings = 9 };
extern const utf8::Text& kRes1StaticStr;
extern const utf8::Text& kRes2StaticStr;
extern const utf8::Text& kRes3StaticStr;
extern const utf8::Text& kRes4StaticStr;
extern const utf8::Text& kRes5StaticStr;
extern const utf8::Text& kRes6StaticStr;
extern const utf8::Text& kRes7StaticStr;
extern const utf8::Text& kGiveRadioStr;
extern const utf8::Text& kTakeRadioStr;
}

// editor.txt "Edit Secondary Skill Dialog"
namespace SEditSecondarySkillDlgText {
enum { kNumStrings = 5 };
extern const utf8::Text& kTypeStaticStr;
extern const utf8::Text& kMasteryStaticStr;
extern const utf8::Text& kBasicRadioStr;
extern const utf8::Text& kAdvancedRadioStr;
extern const utf8::Text& kExpertRadioStr;
}

// editor.txt "Edit Creature Stack Dialog"
namespace SEditCreatureStackDlgText {
enum { kNumStrings = 2 };
extern const utf8::Text& kTypeStaticStr;
extern const utf8::Text& kQuantityStaticStr;
}

// editor.txt "Edit Timed Event General Page"
namespace SEditTimedEventGeneralPageText {
enum { kNumStrings = 8 };
extern const utf8::Text& kEventNameStaticStr;
extern const utf8::Text& kMessageStaticStr;
extern const utf8::Text& kAllowedPlayersStaticStr;
extern const utf8::Text& kPlayerCheckFmtStr;
extern const utf8::Text& kAllowComputerCheckStr;
extern const utf8::Text& kFirstOccurenceStaticStr;
extern const utf8::Text& kSubsequentOccurenceStaticStr;
extern const utf8::Text& kAllowHumanCheckStr;
}

// editor.txt "Edit Town Event Buildings Page"
namespace SEditTownEventBuildingsPageText {
enum { kNumStrings = 2 };
extern const utf8::Text& kBuildingTreeStaticStr;
extern const utf8::Text& kBuildCheckStr;
}

// editor.txt "Edit Town Event Creatures Page"
namespace SEditTownEventCreaturesPageText {
enum { kNumStrings = 3 };
extern const utf8::Text& kGeneratorNoStaticStr;
extern const utf8::Text& kQuantityStaticStr;
extern const utf8::Text& kNoteStaticStr;
}

// editor.txt "Edit Artifact Dialog"
namespace SEditArtifactDlgText {
enum { kNumStrings = 2 };
extern const utf8::Text& kEquipWhereStaticStr;
extern const utf8::Text& kArtifactStaticStr;
}

// editor.txt "Edit Rumor Dialog"
namespace SEditRumorDlgText {
enum { kNumStrings = 2 };
extern const utf8::Text& kNameStaticStr;
extern const utf8::Text& kTextStaticStr;
}

// editor.txt "Find Dialog"
namespace SFindDlgText {
enum { kNumStrings = 3 };
extern const utf8::Text& kFindWhatStaticStr;
extern const utf8::Text& kFindNextButtonStr;
extern const utf8::Text& kFindPrevButtonStr;
}

// editor.txt "Flaggable Properties Dialog"
namespace SFlaggablePropsDlgText {
enum { kNumStrings = 3 };
extern const utf8::Text& kOwnerStaticStr;
extern const utf8::Text& kNoneRadioStr;
extern const utf8::Text& kPlayerRadioFmtStr;
}

// editor.txt "Hero Properties General Page"
namespace SHeroPropsGeneralPageText {
enum { kNumStrings = 16 };
extern const utf8::Text& kClassStaticStr;
extern const utf8::Text& kPlayerStaticStr;
extern const utf8::Text& kIdentityStaticStr;
extern const utf8::Text& kNameStaticStr;
extern const utf8::Text& kExperienceStaticStr;
extern const utf8::Text& kPortraitStaticStr;
extern const utf8::Text& kPatrolStaticStr;
extern const utf8::Text& kCustomizeNameCheckStr;
extern const utf8::Text& kCustomizePortraitCheckStr;
extern const utf8::Text& kGenderStaticStr;
extern const utf8::Text& kDefaultGenderRadioFmtStr;
extern const utf8::Text& kMaleStr;
extern const utf8::Text& kFemaleStr;
extern const utf8::Text& kMaleRadioStr;
extern const utf8::Text& kFemaleRadioStr;
extern const utf8::Text& kCustomizeGenderCheckStr;
}

// editor.txt "Hero Properties Creatures Page"
namespace SHeroPropsCreaturesPageText {
enum { kNumStrings = 3 };
extern const utf8::Text& kFormationStaticStr;
extern const utf8::Text& kSpreadRadioStr;
extern const utf8::Text& kGroupedRadioStr;
}

// editor.txt "Secondary Skills Dialog"
namespace SHeroPropsSecSkillsPageText {
enum { kNumStrings = 3 };
extern const utf8::Text& kTypeStaticStr;
extern const utf8::Text& kMasteryStaticStr;
extern const utf8::Text& kSkillStaticFmtStr;
}

// editor.txt "Hero Properties Artifacts Page"
namespace SHeroPropsArtifactsPageText {
enum { kNumStrings = 8 };
extern const utf8::Text& kHasSpellbookCheckStr;
extern const utf8::Text& kArtifactsStaticStr;
extern const utf8::Text& kNameColumnStr;
extern const utf8::Text& kLocationColumnStr;
extern const utf8::Text& kAddButtonStr;
extern const utf8::Text& kEditButtonStr;
extern const utf8::Text& kRemoveButtonStr;
extern const utf8::Text& kRemoveAllButtonStr;
}

// editor.txt "Map Specs General Page"
namespace SMapSpecsGeneralPageText {
enum { kNumStrings = 14 };
extern const utf8::Text& kDifficultyStaticStr;
extern const utf8::Text& kEasyRadioStr;
extern const utf8::Text& kNormalRadioStr;
extern const utf8::Text& kToughRadioStr;
extern const utf8::Text& kExpertRadioStr;
extern const utf8::Text& kImpossibleRadioStr;
extern const utf8::Text& kTwoLevelMapCheckStr;
extern const utf8::Text& kMapNameStaticStr;
extern const utf8::Text& kDescriptionStaticStr;
extern const utf8::Text& kLimitHeroLevelCheckStr;
extern const utf8::Text& kMapVersionStaticStr;
extern const utf8::Text& kRoERadioStr;
extern const utf8::Text& kABRadioStr;
extern const utf8::Text& kSoDRadioStr;
}

// editor.txt "Map Specs Player Specs Page"
namespace SMapSpecsPlayerSpecsPageText {
enum { kNumStrings = 19 };
extern const utf8::Text& kPlayerStaticStr;
extern const utf8::Text& kGenerateHeroCheckStr;
extern const utf8::Text& kPlayabilityStaticStr;
extern const utf8::Text& kHumanPlayableCheckStr;
extern const utf8::Text& kComputerPlayableCheckStr;
extern const utf8::Text& kBehaviorStaticStr;
extern const utf8::Text& kHasMainTownCheckStr;
extern const utf8::Text& kAllowedAlignmentsStaticStr;
extern const utf8::Text& kCustomizeCheckStr;
extern const utf8::Text& kRandomTownCheckStr;
extern const utf8::Text& kCastleCheckStr;
extern const utf8::Text& kRampartCheckStr;
extern const utf8::Text& kTowerCheckStr;
extern const utf8::Text& kInfernoCheckStr;
extern const utf8::Text& kNecropolisCheckStr;
extern const utf8::Text& kDungeonCheckStr;
extern const utf8::Text& kStrongholdCheckStr;
extern const utf8::Text& kFortressCheckStr;
extern const utf8::Text& kConfluxCheckStr;
}

// editor.txt "Map Specs Teams Page"
namespace SMapSpecsTeamsPageText {
enum { kNumStrings = 5 };
extern const utf8::Text& kEnableTeamsCheckStr;
extern const utf8::Text& kNumberOfTeamsStaticStr;
extern const utf8::Text& kTeamAssignmentsStaticStr;
extern const utf8::Text& kTeamNumberStaticStr;
extern const utf8::Text& kPlayerStaticFmtStr;
}

// editor.txt "Map Specs Rumors Page"
namespace SMapSpecsRumorsPageText {
enum { kNumStrings = 5 };
extern const utf8::Text& kRumorsStaticStr;
extern const utf8::Text& kAddButtonStr;
extern const utf8::Text& kEditButtonStr;
extern const utf8::Text& kRemoveButtonStr;
extern const utf8::Text& kRemoveAllButtonStr;
}

// editor.txt "Map Specs Timed Events Page"
namespace SMapSpecsTimedEventsPageText {
enum { kNumStrings = 7 };
extern const utf8::Text& kEventsStaticStr;
extern const utf8::Text& kAddButtonStr;
extern const utf8::Text& kEditButtonStr;
extern const utf8::Text& kRemoveButtonStr;
extern const utf8::Text& kRemoveAllButtonStr;
extern const utf8::Text& kMoveUpButtonStr;
extern const utf8::Text& kMoveDownButtonStr;
}

// editor.txt "Map Specs Special Victory Condition Page"
namespace SMapSpecsVictoryCondPageText {
enum { kNumStrings = 31 };
extern const utf8::Text& kSelectVictoryConditionStaticStr;
extern const utf8::Text& kNoneRadioStr;
extern const utf8::Text& kAquireArtifactRadioStr;
extern const utf8::Text& kAccumCreaturesRadioStr;
extern const utf8::Text& kAccumResourcesRadioStr;
extern const utf8::Text& kUpgradeTownRadioStr;
extern const utf8::Text& kBuildGrailRadioStr;
extern const utf8::Text& kDefeatHeroRadioStr;
extern const utf8::Text& kCaptureTownRadioStr;
extern const utf8::Text& kDefeatMonsterRadioStr;
extern const utf8::Text& kFlagGeneratorsRadioStr;
extern const utf8::Text& kFlagMinesRadioStr;
extern const utf8::Text& kTransportArtifactRadioStr;
extern const utf8::Text& kNormalVictoryCheckStr;
extern const utf8::Text& kComputerAlsoCheckStr;
extern const utf8::Text& kArtifactStaticStr;
extern const utf8::Text& kCreatureTypeStaticStr;
extern const utf8::Text& kQuantityStaticStr;
extern const utf8::Text& kResourceTypeStaticStr;
extern const utf8::Text& kTownStaticStr;
extern const utf8::Text& kHallLevelStaticStr;
extern const utf8::Text& kTownHallRadioStr;
extern const utf8::Text& kCityHallRadioStr;
extern const utf8::Text& kCapitolHallRadioStr;
extern const utf8::Text& kCastleLevelStaticStr;
extern const utf8::Text& kFortCastleRadioStr;
extern const utf8::Text& kCitadelCastleRadioStr;
extern const utf8::Text& kCastleCastleRadioStr;
extern const utf8::Text& kHeroStaticStr;
extern const utf8::Text& kMonsterStaticStr;
extern const utf8::Text& kDestinationStaticStr;
}

// editor.txt "Map Specs Special Loss Condition Page"
namespace SMapSpecsLossCondPageText {
enum { kNumStrings = 8 };
extern const utf8::Text& kSelectLossConditionStaticStr;
extern const utf8::Text& kNoneRadioStr;
extern const utf8::Text& kLoseTownRadioStr;
extern const utf8::Text& kLoseHeroRadioStr;
extern const utf8::Text& kTimeExpiresRadioStr;
extern const utf8::Text& kTownStaticStr;
extern const utf8::Text& kHeroStaticStr;
extern const utf8::Text& kTimeLimitStaticStr;
}

// editor.txt "Monster Properties General Page"
namespace SMonsterPropsGeneralPageText {
enum { kNumStrings = 13 };
extern const utf8::Text& kTypeStaticStr;
extern const utf8::Text& kQuantityStaticStr;
extern const utf8::Text& kRandomQtyRadioStr;
extern const utf8::Text& kCustomQtyRadioStr;
extern const utf8::Text& kNeverGrowsCheckStr;
extern const utf8::Text& kDispositionStaticStr;
extern const utf8::Text& kDispositionCompliantRadioStr;
extern const utf8::Text& kDispositionFriendlyRadioStr;
extern const utf8::Text& kDispositionAggressiveRadioStr;
extern const utf8::Text& kDispositionHostileRadioStr;
extern const utf8::Text& kDispositionSavageRadioStr;
extern const utf8::Text& kNeverFleesCheckStr;
extern const utf8::Text& kMessageStaticStr;
}

// editor.txt "Monster Properties Treasure Page"
namespace SMonsterPropsTreasurePageText {
enum { kNumStrings = 9 };
extern const utf8::Text& kResourcesStaticStr;
extern const utf8::Text& kRes1StaticStr;
extern const utf8::Text& kRes2StaticStr;
extern const utf8::Text& kRes3StaticStr;
extern const utf8::Text& kRes4StaticStr;
extern const utf8::Text& kRes5StaticStr;
extern const utf8::Text& kRes6StaticStr;
extern const utf8::Text& kRes7StaticStr;
extern const utf8::Text& kArtifactStaticStr;
}

// editor.txt "New Map Dialog"
namespace SNewMapDlgText {
enum { kNumStrings = 25 };
extern const utf8::Text& kMapSizeStaticStr;
extern const utf8::Text& k36x36RadioStr;
extern const utf8::Text& k72x72RadioStr;
extern const utf8::Text& k108x108RadioStr;
extern const utf8::Text& k144x144RadioStr;
extern const utf8::Text& kTwoLevelMapCheckStr;
extern const utf8::Text& kMapVersionStaticStr;
extern const utf8::Text& kRoERadioStr;
extern const utf8::Text& kABRadioStr;
extern const utf8::Text& kGenerateRandomMapCheckStr;
extern const utf8::Text& kNumberOfPlayersStaticStr;
extern const utf8::Text& kHumanOrComputerStaticStr;
extern const utf8::Text& kComputerOnlyStaticStr;
extern const utf8::Text& kNumberOfTeamsStaticStr;
extern const utf8::Text& kWaterContentStaticStr;
extern const utf8::Text& kWaterRandomRadioStr;
extern const utf8::Text& kWaterNoneRadioStr;
extern const utf8::Text& kWaterNormalRadioStr;
extern const utf8::Text& kWaterIslandsRadioStr;
extern const utf8::Text& kMonsterStrengthStaticStr;
extern const utf8::Text& kMonsterRandomRadioStr;
extern const utf8::Text& kMonsterWeakRadioStr;
extern const utf8::Text& kMonsterNormalRadioStr;
extern const utf8::Text& kMonsterStrongRadioStr;
extern const utf8::Text& kSoDRadioStr;
}

// editor.txt "Options Dialog"
namespace SOptionsDlgText {
enum { kNumStrings = 8 };
extern const utf8::Text& kTileFrequencyStaticStr;
extern const utf8::Text& kNoneStaticStr;
extern const utf8::Text& kLotsStaticStr;
extern const utf8::Text& kRepaintCheckStr;
extern const utf8::Text& kAutosaveOptionsStaticStr;
extern const utf8::Text& kEnableAutosaveCheckStr;
extern const utf8::Text& kAutosaveEveryStaticStr;
extern const utf8::Text& kMinutesStaticStr;
}

// editor.txt "Resource Properties General Page"
namespace SResourcePropsGeneralPageText {
enum { kNumStrings = 7 };
extern const utf8::Text& kTypeStaticStr;
extern const utf8::Text& kQuantityStaticStr;
extern const utf8::Text& kRandomQtyRadioStr;
extern const utf8::Text& kCustomQtyRadioStr;
extern const utf8::Text& kQuantityNoteStaticStr;
extern const utf8::Text& kMessageStaticStr;
extern const utf8::Text& kNoteStaticStr;
}

// editor.txt "Scholar Properties Dialog"
namespace SScholarPropsDlgText {
enum { kNumStrings = 5 };
extern const utf8::Text& kRewardStaticStr;
extern const utf8::Text& kRandomRewardRadioStr;
extern const utf8::Text& kPriSkillRewardRadioStr;
extern const utf8::Text& kSecSkillRewardRadioStr;
extern const utf8::Text& kSpellRewardRadioStr;
}

// editor.txt "Seer's Hut Properties Dialog"
namespace SSeersHutPropsDlgText {
enum { kNumStrings = 11 };
extern const utf8::Text& kQuestStaticStr;
extern const utf8::Text& kEditQuestButtonStr;
extern const utf8::Text& kHasDeadlineCheckStr;
extern const utf8::Text& kMonthStaticStr;
extern const utf8::Text& kWeekStaticStr;
extern const utf8::Text& kDayStaticStr;
extern const utf8::Text& kCustomizeCheckStr;
extern const utf8::Text& kRewardStaticStr;
extern const utf8::Text& kEditRewardButtonStr;
extern const utf8::Text& kBeHeroFmtStr;
extern const utf8::Text& kBelongToPlayerFmtStr;
}

// editor.txt "Shrine Properties Dialog"
namespace SShrinePropsDlgText {
enum { kNumStrings = 3 };
extern const utf8::Text& kSpellStaticFmtStr;
extern const utf8::Text& kRandomSpellRadioStr;
extern const utf8::Text& kCustomSpellRadioStr;
}

// editor.txt "Sign Properties Dialog"
namespace SSignPropsDlgText {
enum { kNumStrings = 1 };
extern const utf8::Text& kMessageStaticStr;
}

// editor.txt "Town Properties General Page"
namespace STownPropsGeneralPageText {
enum { kNumStrings = 13 };
extern const utf8::Text& kTownTypeStaticStr;
extern const utf8::Text& kPlayerStaticStr;
extern const utf8::Text& kTownNameStaticStr;
extern const utf8::Text& kCustomizeCheckStr;
extern const utf8::Text& kVisitingHeroStaticStr;
extern const utf8::Text& kHeroNameStaticStr;
extern const utf8::Text& kHeroClassStaticStr;
extern const utf8::Text& kAddButtonStr;
extern const utf8::Text& kEditButtonStr;
extern const utf8::Text& kRemoveButtonStr;
extern const utf8::Text& kAlignmentStaticStr;
extern const utf8::Text& kSameAsTownFmtStr;
extern const utf8::Text& kSameAsOwnerOrRandomStr;
}

// editor.txt "Town Properties Garrison Page"
namespace STownPropsGarrisonPageText {
enum { kNumStrings = 3 };
extern const utf8::Text& kFormationStaticStr;
extern const utf8::Text& kSpreadRadioStr;
extern const utf8::Text& kGroupedRadioStr;
}

// editor.txt "Town Properties Buildings Page"
namespace STownPropsBuildingsPageText {
enum { kNumStrings = 6 };
extern const utf8::Text& kHasFortCheckStr;
extern const utf8::Text& kBuildingTreeStaticStr;
extern const utf8::Text& kEnabledCheckStr;
extern const utf8::Text& kBuiltCheckStr;
extern const utf8::Text& kBuildAllButtonStr;
extern const utf8::Text& kDemolishAllButtonStr;
}

// editor.txt "Town Properties Spells Page"
namespace STownPropsSpellsPageText {
enum { kNumStrings = 3 };
extern const utf8::Text& kSpellLevelStaticStr;
extern const utf8::Text& kMustAppearStaticStr;
extern const utf8::Text& kMayAppearStaticStr;
}

// editor.txt "Town Properties Timed Events Page"
namespace STownPropsTimedEventsPageText {
enum { kNumStrings = 7 };
extern const utf8::Text& kEventsStaticStr;
extern const utf8::Text& kAddButtonStr;
extern const utf8::Text& kEditButtonStr;
extern const utf8::Text& kRemoveButtonStr;
extern const utf8::Text& kRemoveAllButtonStr;
extern const utf8::Text& kMoveUpButtonStr;
extern const utf8::Text& kMoveDownButtonStr;
}

// editor.txt "Edit Quest Dialog"
namespace SEditQuestDlgText {
enum { kNumStrings = 36 };
extern const utf8::Text& kCaptionStr;
extern const utf8::Text& kSelectQuestTypeStaticStr;
extern const utf8::Text& kNoneRadioStr;
extern const utf8::Text& kExperienceLevelRadioStr;
extern const utf8::Text& kPrimarySkillLevelRadioStr;
extern const utf8::Text& kDefeatHeroRadioStr;
extern const utf8::Text& kDefeatMonsterRadioStr;
extern const utf8::Text& kArtifactsRadioStr;
extern const utf8::Text& kCreaturesRadioStr;
extern const utf8::Text& kResourcesRadioStr;
extern const utf8::Text& kExperienceLevelStaticStr;
extern const utf8::Text& kAttackSkillStaticStr;
extern const utf8::Text& kDefenseSkillStaticStr;
extern const utf8::Text& kSpellPowerStaticStr;
extern const utf8::Text& kKnowledgeStaticStr;
extern const utf8::Text& kHeroStaticStr;
extern const utf8::Text& kMonsterStaticStr;
extern const utf8::Text& kArtifactsStaticStr;
extern const utf8::Text& kAddButtonStr;
extern const utf8::Text& kEditButtonStr;
extern const utf8::Text& kRemoveButtonStr;
extern const utf8::Text& kRemoveAllButtonStr;
extern const utf8::Text& kCreatureTypeStaticStr;
extern const utf8::Text& kQuantityStaticStr;
extern const utf8::Text& kRes0StaticStr;
extern const utf8::Text& kRes1StaticStr;
extern const utf8::Text& kRes2StaticStr;
extern const utf8::Text& kRes3StaticStr;
extern const utf8::Text& kRes4StaticStr;
extern const utf8::Text& kRes5StaticStr;
extern const utf8::Text& kRes6StaticStr;
extern const utf8::Text& kBeHeroRadioStr;
extern const utf8::Text& kBelongToPlayerRadioStr;
extern const utf8::Text& kClassStaticStr;
extern const utf8::Text& kIdentityStaticStr;
extern const utf8::Text& kPlayerStaticStr;
}

// editor.txt "Edit Reward Dialog"
namespace SEditRewardDlgText {
enum { kNumStrings = 26 };
extern const utf8::Text& kCaptionStr;
extern const utf8::Text& kSelectRewardTypeStaticStr;
extern const utf8::Text& kNoneRadioStr;
extern const utf8::Text& kExperienceRadioStr;
extern const utf8::Text& kManaRadioStr;
extern const utf8::Text& kMoraleRadioStr;
extern const utf8::Text& kLuckRadioStr;
extern const utf8::Text& kResourceRadioStr;
extern const utf8::Text& kPrimarySkillRadioStr;
extern const utf8::Text& kSecondarySkillRadioStr;
extern const utf8::Text& kArtifactRadioStr;
extern const utf8::Text& kSpellRadioStr;
extern const utf8::Text& kCreaturesRadioStr;
extern const utf8::Text& kExperienceBonusStaticStr;
extern const utf8::Text& kManaBonusStaticStr;
extern const utf8::Text& kMoraleBonusStaticStr;
extern const utf8::Text& kLuckBonusStaticStr;
extern const utf8::Text& kResourceTypeStaticStr;
extern const utf8::Text& kQuantityStaticStr;
extern const utf8::Text& kPrimarySkillStaticStr;
extern const utf8::Text& kBonusStaticStr;
extern const utf8::Text& kSecondarySkillStaticStr;
extern const utf8::Text& kMasteryStaticStr;
extern const utf8::Text& kArtifactStaticStr;
extern const utf8::Text& kSpellStaticStr;
extern const utf8::Text& kCreatureTypeStaticStr;
}

// editor.txt "Hero Placeholder Properties Dialog"
namespace SHeroPlaceholderPropsDlgText {
enum { kNumStrings = 7 };
extern const utf8::Text& kOwnerStaticStr;
extern const utf8::Text& kIdentityStaticStr;
extern const utf8::Text& kAnyHeroRadioStr;
extern const utf8::Text& kSpecificHeroRadioStr;
extern const utf8::Text& kPowerRatingStaticStr;
extern const utf8::Text& kClassStaticStr;
extern const utf8::Text& kHeroIdentityStaticStr;
}

// editor.txt "Hero Properties Biography Page"
namespace SHeroPropsBiographyPageText {
enum { kNumStrings = 2 };
extern const utf8::Text& kCaptionStr;
extern const utf8::Text& kCustomizeCheckStr;
}

// editor.txt "Map Specs Artifacts Page"
namespace SMapSpecsArtifactsPageText {
enum { kNumStrings = 1 };
extern const utf8::Text& kEnabledArtifactsStaticStr;
}

// editor.txt "Map Specs Available Heroes Page"
namespace SMapSpecsAvailableHeroesPageText {
enum { kNumStrings = 2 };
extern const utf8::Text& kAvailableHeroesStaticStr;
extern const utf8::Text& kPropertiesButtonStr;
}

// editor.txt "Random Generator Properties Dialog"
namespace SRandomGeneratorPropsDlgText {
enum { kNumStrings = 16 };
extern const utf8::Text& kOwnerStaticStr;
extern const utf8::Text& kCreatureLevelStaticStr;
extern const utf8::Text& kMinimumStaticStr;
extern const utf8::Text& kMaximumStaticStr;
extern const utf8::Text& kAlignmentStaticStr;
extern const utf8::Text& kSelectOneOfRadioStr;
extern const utf8::Text& kSameAsRadioStr;
extern const utf8::Text& kCastleCheckStr;
extern const utf8::Text& kRampartCheckStr;
extern const utf8::Text& kTowerCheckStr;
extern const utf8::Text& kInfernoCheckStr;
extern const utf8::Text& kNecropolisCheckStr;
extern const utf8::Text& kDungeonCheckStr;
extern const utf8::Text& kStrongholdCheckStr;
extern const utf8::Text& kFortressCheckStr;
extern const utf8::Text& kConfluxCheckStr;
}

// editor.txt "Witch Hut Properties Dialog"
namespace SWitchHutPropsDlgText {
enum { kNumStrings = 1 };
extern const utf8::Text& kPotentialSkillsStaticStr;
}

// editor.txt "Hero Properties Primary Skils Page"
namespace SHeroPropsPriSkillsPageText {
enum { kNumStrings = 2 };
extern const utf8::Text& kCaptionStr;
extern const utf8::Text& kCustomizeCheckStr;
}

// editor.txt "Hero Properties Spells Page"
namespace SHeroPropsSpellsPageText {
enum { kNumStrings = 2 };
extern const utf8::Text& kCaptionStr;
extern const utf8::Text& kCustomizeCheckStr;
}

// editor.txt "Hero Prototype Properties Artifacts Page"
namespace SHeroPrototypePropsArtifactsPageText {
enum { kNumStrings = 1 };
extern const utf8::Text& kCaptionStr;
}

// editor.txt "Hero Prototype Properties Biography Page"
namespace SHeroPrototypePropsBiographyPageText {
enum { kNumStrings = 1 };
extern const utf8::Text& kCaptionStr;
}

// editor.txt "Hero Prototype Properties General Page"
namespace SHeroPrototypePropsGeneralPageText {
enum { kNumStrings = 3 };
extern const utf8::Text& kCaptionStr;
extern const utf8::Text& kMayBeHiredByStaticStr;
extern const utf8::Text& kPlayerCheckFmtStr;
}

// editor.txt "Hero Prototype Properties Primary Skills Page"
namespace SHeroPrototypePropsPriSkillsPageText {
enum { kNumStrings = 1 };
extern const utf8::Text& kCaptionStr;
}

// editor.txt "Hero Prototype Properties Secondary Skills Page"
namespace SHeroPrototypePropsSecSkillsPageText {
enum { kNumStrings = 1 };
extern const utf8::Text& kCaptionStr;
}

// editor.txt "Hero Prototype Properties Sheet"
namespace SHeroPrototypePropsSheetText {
enum { kNumStrings = 1 };
extern const utf8::Text& kCaptionStr;
}

// editor.txt "Hero Prototype Properties Spells Page"
namespace SHeroPrototypePropsSpellsPageText {
enum { kNumStrings = 1 };
extern const utf8::Text& kCaptionStr;
}

// editor.txt "Primary Skills Dialog"
namespace SPrimarySkillsDlgText {
enum { kNumStrings = 4 };
extern const utf8::Text& kAttackSkillStaticStr;
extern const utf8::Text& kDefenseSkillStaticStr;
extern const utf8::Text& kSpellPowerStaticStr;
extern const utf8::Text& kKnowledgeStaticStr;
}

// editor.txt "Spells Dialog"
namespace SSpellsDlgText {
enum { kNumStrings = 1 };
extern const utf8::Text& kSpellsStaticStr;
}

// editor.txt "Map Specs Secondary Skills Page"
namespace SMapSpecsSecSkillsPageText {
enum { kNumStrings = 2 };
extern const utf8::Text& kCaptionStr;
extern const utf8::Text& kAvailableSecSkillsStaticStr;
}

// editor.txt "Map Specs Spells Page"
namespace SMapSpecsSpellsPageText {
enum { kNumStrings = 2 };
extern const utf8::Text& kCaptionStr;
extern const utf8::Text& kAvailableSpellsStaticStr;
}

// editor.txt "Main Menu"
namespace SMainMenuText {
enum { kNumStrings = 6 };
extern const utf8::Text& kFileStr;
extern const utf8::Text& kEditStr;
extern const utf8::Text& kViewStr;
extern const utf8::Text& kToolsStr;
extern const utf8::Text& kPlayerStr;
extern const utf8::Text& kHelpStr;
}

// editor.txt "File Menu"
namespace SFileMenuText {
enum { kNumStrings = 8 };
extern const utf8::Text& kNewStr;
extern const utf8::Text& kOpenStr;
extern const utf8::Text& kSaveStr;
extern const utf8::Text& kSaveAsStr;
extern const utf8::Text& kExportTextStr;
extern const utf8::Text& kImportTextStr;
extern const utf8::Text& kRecentFileStr;
extern const utf8::Text& kExitStr;
}

// editor.txt "Edit Menu"
namespace SEditMenuText {
enum { kNumStrings = 10 };
extern const utf8::Text& kUndoStr;
extern const utf8::Text& kRedoStr;
extern const utf8::Text& kCutStr;
extern const utf8::Text& kCopyStr;
extern const utf8::Text& kPasteStr;
extern const utf8::Text& kDeleteStr;
extern const utf8::Text& kFindStr;
extern const utf8::Text& kFindNextStr;
extern const utf8::Text& kFindPrevStr;
extern const utf8::Text& kPropertiesStr;
}

// editor.txt "View Menu"
namespace SViewMenuText {
enum { kNumStrings = 10 };
extern const utf8::Text& kZoomInStr;
extern const utf8::Text& kZoomOutStr;
extern const utf8::Text& kUndergroundStr;
extern const utf8::Text& kGridStr;
extern const utf8::Text& kPassabilityStr;
extern const utf8::Text& kObjectAnimationStr;
extern const utf8::Text& kTerrainAnimationStr;
extern const utf8::Text& kToolbarStr;
extern const utf8::Text& kModeBarStr;
extern const utf8::Text& kStatusBarStr;
}

// editor.txt "Tools Menu"
namespace SToolsMenuText {
enum { kNumStrings = 9 };
extern const utf8::Text& kTerrainStr;
extern const utf8::Text& kRiversStr;
extern const utf8::Text& kRoadsStr;
extern const utf8::Text& kEraseStr;
extern const utf8::Text& kObjectsStr;
extern const utf8::Text& kMapSpecificationsStr;
extern const utf8::Text& kValidateMapStr;
extern const utf8::Text& kOptionsStr;
extern const utf8::Text& kObstaclesStr;
}

// editor.txt "Tools|Terrain Menu"
namespace SToolsTerrainMenuText {
enum { kNumStrings = 14 };
extern const utf8::Text& k1x1Str;
extern const utf8::Text& k2x2Str;
extern const utf8::Text& k4x4Str;
extern const utf8::Text& kFillStr;
extern const utf8::Text& kDirtStr;
extern const utf8::Text& kSandStr;
extern const utf8::Text& kGrassStr;
extern const utf8::Text& kSnowStr;
extern const utf8::Text& kSwampStr;
extern const utf8::Text& kRoughStr;
extern const utf8::Text& kSubterraneanStr;
extern const utf8::Text& kLavaStr;
extern const utf8::Text& kWaterStr;
extern const utf8::Text& kRockStr;
}

// editor.txt "Tools|Rivers Menu"
namespace SToolsRiversMenuText {
enum { kNumStrings = 5 };
extern const utf8::Text& kClearStr;
extern const utf8::Text& kIcyStr;
extern const utf8::Text& kMuddyStr;
extern const utf8::Text& kLavaStr;
extern const utf8::Text& kEraserStr;
}

// editor.txt "Tools|Roads Menu"
namespace SToolsRoadsMenuText {
enum { kNumStrings = 4 };
extern const utf8::Text& kDirtStr;
extern const utf8::Text& kGravelStr;
extern const utf8::Text& kCobblestoneStr;
extern const utf8::Text& kEraserStr;
}

// editor.txt "Tools|Erase Menu"
namespace SToolsEraseMenuText {
enum { kNumStrings = 4 };
extern const utf8::Text& k1x1Str;
extern const utf8::Text& k2x2Str;
extern const utf8::Text& k4x4Str;
extern const utf8::Text& kFillStr;
}

// editor.txt "Tools|Objects Menu"
namespace SToolsObjectsMenuText {
enum { kNumStrings = 15 };
extern const utf8::Text& kDirtObjectsStr;
extern const utf8::Text& kSandObjectsStr;
extern const utf8::Text& kGrassObjectsStr;
extern const utf8::Text& kSnowObjectsStr;
extern const utf8::Text& kSwampObjectsStr;
extern const utf8::Text& kRoughObjectsStr;
extern const utf8::Text& kSubterraneanObjectsStr;
extern const utf8::Text& kLavaObjectsStr;
extern const utf8::Text& kWaterObjectsStr;
extern const utf8::Text& kAllTerrainObjectsStr;
extern const utf8::Text& kTownsStr;
extern const utf8::Text& kMonstersStr;
extern const utf8::Text& kHeroesStr;
extern const utf8::Text& kArtifactsStr;
extern const utf8::Text& kTreasuresStr;
}

// editor.txt "Player Menu"
namespace SPlayerMenuText {
enum { kNumStrings = 9 };
extern const utf8::Text& kNoneStr;
extern const utf8::Text& kPlayer1FmtStr;
extern const utf8::Text& kPlayer2FmtStr;
extern const utf8::Text& kPlayer3FmtStr;
extern const utf8::Text& kPlayer4FmtStr;
extern const utf8::Text& kPlayer5FmtStr;
extern const utf8::Text& kPlayer6FmtStr;
extern const utf8::Text& kPlayer7FmtStr;
extern const utf8::Text& kPlayer8FmtStr;
}

// editor.txt "Help Menu"
namespace SHelpMenuText {
enum { kNumStrings = 2 };
extern const utf8::Text& kHelpTopicsStr;
extern const utf8::Text& kAboutMapEditorStr;
}

// editor.txt "Context Menu"
namespace SContextMenuText {
enum { kNumStrings = 12 };
extern const utf8::Text& kWhatsThisStr;
extern const utf8::Text& kUndoStr;
extern const utf8::Text& kRedoStr;
extern const utf8::Text& kCutStr;
extern const utf8::Text& kCopyStr;
extern const utf8::Text& kPasteStr;
extern const utf8::Text& kDeleteStr;
extern const utf8::Text& kFindStr;
extern const utf8::Text& kFindNextStr;
extern const utf8::Text& kFindPrevStr;
extern const utf8::Text& kPropertiesStr;
extern const utf8::Text& kPlaceObstaclesStr;
}

// editor.txt "Tools|Erase Menu" (its second heading of that name): the
// brushes and erasers of the Tools menu's obstacle mode.
namespace SToolsObstaclesMenuText {
enum { kNumStrings = 17 };
extern const utf8::Text& k1x1SolidBrushStr;
extern const utf8::Text& k2x2SolidBrushStr;
extern const utf8::Text& k4x4SolidBrushStr;
extern const utf8::Text& kSolidAreaBrushStr;
extern const utf8::Text& k1x1FuzzyBrushStr;
extern const utf8::Text& k2x2FuzzyBrushStr;
extern const utf8::Text& k4x4FuzzyBrushStr;
extern const utf8::Text& kFuzzyAreaBrushStr;
extern const utf8::Text& k1x1SolidEraserStr;
extern const utf8::Text& k2x2SolidEraserStr;
extern const utf8::Text& k4x4SolidEraserStr;
extern const utf8::Text& kSolidAreaEraserStr;
extern const utf8::Text& k1x1FuzzyEraserStr;
extern const utf8::Text& k2x2FuzzyEraserStr;
extern const utf8::Text& k4x4FuzzyEraserStr;
extern const utf8::Text& kFuzzyAreaEraserStr;
extern const utf8::Text& kPlaceObstaclesStr;
}

namespace SText {
void initialize();
}

#endif
