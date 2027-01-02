// MapEditorText.cpp - the editor's text strings: editor.txt's general
// strings, then one group per dialog, page and menu, each after its heading
// line. Each reference's dynamic initializer stores the address of its
// group's array element, so the definitions follow every group's index
// order.
#include "Editor/common.h"

#include "exceptions.h"
#include "resourceptr.h"
#include "resourcemanager.h"
#include "textresource.h"
#include "Editor/MapEditorText.h"

namespace {
utf8::Text akGeneralStringImp[kNumGeneralStrings];
}

const utf8::Text& kAppTitleStr = akGeneralStringImp[0];
const utf8::Text& kCopyrightStr = akGeneralStringImp[1];
const utf8::Text& kVersionFmtStr = akGeneralStringImp[2];
const utf8::Text& kMapFileFilterStr = akGeneralStringImp[3];
const utf8::Text& kMapFileRegNameStr = akGeneralStringImp[4];
const utf8::Text& kMapSpecsSheetCaptionStr = akGeneralStringImp[5];
const utf8::Text& kObjectPropertiesCaptionFmtStr = akGeneralStringImp[6];
const utf8::Text& kEditTimedEventSheetCaptionStr = akGeneralStringImp[7];
const utf8::Text& kSelNoneStr = akGeneralStringImp[8];
const utf8::Text& kRandomStr = akGeneralStringImp[9];
const utf8::Text& kUnknownStr = akGeneralStringImp[10];
const utf8::Text& kBackpackStr = akGeneralStringImp[11];
const utf8::Text& kExperienceStr = akGeneralStringImp[12];
const utf8::Text& kManaStr = akGeneralStringImp[13];
const utf8::Text& kMoraleStr = akGeneralStringImp[14];
const utf8::Text& kLuckStr = akGeneralStringImp[15];
const utf8::Text& kResourceStr = akGeneralStringImp[16];
const utf8::Text& kResourcesStr = akGeneralStringImp[17];
const utf8::Text& kPrimarySkillStr = akGeneralStringImp[18];
const utf8::Text& kPrimarySkillsStr = akGeneralStringImp[19];
const utf8::Text& kArtifactStr = akGeneralStringImp[20];
const utf8::Text& kArtifactsStr = akGeneralStringImp[21];
const utf8::Text& kSpellStr = akGeneralStringImp[22];
const utf8::Text& kSpellsStr = akGeneralStringImp[23];
const utf8::Text& kCreatureStr = akGeneralStringImp[24];
const utf8::Text& kCreaturesStr = akGeneralStringImp[25];
const utf8::Text& kSecondarySkillStr = akGeneralStringImp[26];
const utf8::Text& kSecondarySkillsStr = akGeneralStringImp[27];
const utf8::Text& kPlayerNameFmtStr = akGeneralStringImp[28];
const utf8::Text& kPlayerNoneStr = akGeneralStringImp[29];
const utf8::Text& kNeverStr = akGeneralStringImp[30];
const utf8::Text& kEveryDayStr = akGeneralStringImp[31];
const utf8::Text& kEvery2DaysStr = akGeneralStringImp[32];
const utf8::Text& kEvery3DaysStr = akGeneralStringImp[33];
const utf8::Text& kEvery4DaysStr = akGeneralStringImp[34];
const utf8::Text& kEvery5DaysStr = akGeneralStringImp[35];
const utf8::Text& kEvery6DaysStr = akGeneralStringImp[36];
const utf8::Text& kEvery7DaysStr = akGeneralStringImp[37];
const utf8::Text& kEvery14DaysStr = akGeneralStringImp[38];
const utf8::Text& kEvery21DaysStr = akGeneralStringImp[39];
const utf8::Text& kEvery28DaysStr = akGeneralStringImp[40];
const utf8::Text& kMaxObjectsOfTypeFmtStr = akGeneralStringImp[41];
const utf8::Text& kNoMoreClassHeroesStr = akGeneralStringImp[42];
const utf8::Text& kSelectPlayerBeforePlacingHeroStr = akGeneralStringImp[43];
const utf8::Text& kMaxHeroesPerPlayerFmtStr = akGeneralStringImp[44];
const utf8::Text& kGrailAlreadyPlacedStr = akGeneralStringImp[45];
const utf8::Text& kGrailPlacedTooCloseToEdgeFmtStr = akGeneralStringImp[46];
const utf8::Text& kNowhereToPasteStr = akGeneralStringImp[47];
const utf8::Text& kDebugBuildStr = akGeneralStringImp[48];
const utf8::Text& kReleaseBuildStr = akGeneralStringImp[49];
const utf8::Text& kNeed16BitColorStr = akGeneralStringImp[50];
const utf8::Text& kInvalidMapVersionFmtStr = akGeneralStringImp[51];
const utf8::Text& kInvalidMapFileStr = akGeneralStringImp[52];
const utf8::Text& k2DaysStr = akGeneralStringImp[53];
const utf8::Text& k3DaysStr = akGeneralStringImp[54];
const utf8::Text& k4DaysStr = akGeneralStringImp[55];
const utf8::Text& k5DaysStr = akGeneralStringImp[56];
const utf8::Text& k6DaysStr = akGeneralStringImp[57];
const utf8::Text& k1WeekStr = akGeneralStringImp[58];
const utf8::Text& k2WeeksStr = akGeneralStringImp[59];
const utf8::Text& k3WeeksStr = akGeneralStringImp[60];
const utf8::Text& k4WeeksStr = akGeneralStringImp[61];
const utf8::Text& k5WeeksStr = akGeneralStringImp[62];
const utf8::Text& k6WeeksStr = akGeneralStringImp[63];
const utf8::Text& k7WeeksStr = akGeneralStringImp[64];
const utf8::Text& k2MonthsStr = akGeneralStringImp[65];
const utf8::Text& k3MonthsStr = akGeneralStringImp[66];
const utf8::Text& k4MonthsStr = akGeneralStringImp[67];
const utf8::Text& k5MonthsStr = akGeneralStringImp[68];
const utf8::Text& k6MonthsStr = akGeneralStringImp[69];
const utf8::Text& k7MonthsStr = akGeneralStringImp[70];
const utf8::Text& k8MonthsStr = akGeneralStringImp[71];
const utf8::Text& k9MonthsStr = akGeneralStringImp[72];
const utf8::Text& k10MonthsStr = akGeneralStringImp[73];
const utf8::Text& k11MonthsStr = akGeneralStringImp[74];
const utf8::Text& k12MonthsStr = akGeneralStringImp[75];
const utf8::Text& kAnyTownStr = akGeneralStringImp[76];
const utf8::Text& kObjectAtLocationFmtStr = akGeneralStringImp[77];
const utf8::Text& kSpecificHeroAndClassFmtStr = akGeneralStringImp[78];
const utf8::Text& kRandomMonsterStr = akGeneralStringImp[79];
const utf8::Text& kRandomMonstersStr = akGeneralStringImp[80];
const utf8::Text& kWarriorStr = akGeneralStringImp[81];
const utf8::Text& kBuilderStr = akGeneralStringImp[82];
const utf8::Text& kExplorerStr = akGeneralStringImp[83];
const utf8::Text& kWarningStr = akGeneralStringImp[84];
const utf8::Text& kHeroesNeedOwnerStr = akGeneralStringImp[85];
const utf8::Text& kPlayerHasMaxHeroesStr = akGeneralStringImp[86];
const utf8::Text& kContinuingWillDeleteHeroFmtStr = akGeneralStringImp[87];
const utf8::Text& kNoMoreHeroesStr = akGeneralStringImp[88];
const utf8::Text& kNoPlayersOnMapStr = akGeneralStringImp[89];
const utf8::Text& kRandomTownStr = akGeneralStringImp[90];
const utf8::Text& kTeamFmtStr = akGeneralStringImp[91];
const utf8::Text& kThereAreNoPlayersOnMapStr = akGeneralStringImp[92];
const utf8::Text& kThereAreNoTownsOnMapStr = akGeneralStringImp[93];
const utf8::Text& kMapHasNoNameStr = akGeneralStringImp[94];
const utf8::Text& kMapHasNoDescStr = akGeneralStringImp[95];
const utf8::Text& kGrailPlacedButNoObelisksStr = akGeneralStringImp[96];
const utf8::Text& kPlayerOwnsObjectsButNotPresentFmtStr = akGeneralStringImp[97];
const utf8::Text& kTownHasShipyardButIsLandlockedFmtStr = akGeneralStringImp[98];
const utf8::Text& kOnlyOneMonolithOnMapFmtStr = akGeneralStringImp[99];
const utf8::Text& kMonolithEntranceButNoExitFmtStr = akGeneralStringImp[100];
const utf8::Text& kMonolithExitButNoEntranceFmtStr = akGeneralStringImp[101];
const utf8::Text& kSubterraneanGatesOnOneLayerMapStr = akGeneralStringImp[102];
const utf8::Text& kMoreSubterraneanGatesAboveThanBelowStr = akGeneralStringImp[103];
const utf8::Text& kMoreSubterraneanGatesBelowThanAboveStr = akGeneralStringImp[104];
const utf8::Text& kSeersHutQuestArtifactNotOnMapFmtStr = akGeneralStringImp[105];
const utf8::Text& kOnePlayerPresentButNoSpecialVictoryConditionStr = akGeneralStringImp[106];
const utf8::Text& kOnePlayerPresentButNormalVictoryNotDisabledStr = akGeneralStringImp[107];
const utf8::Text& kThereAreNoProblemsWithMapStr = akGeneralStringImp[108];
const utf8::Text& kSVCAquireArtifactButArtifactNotPresentFmtStr = akGeneralStringImp[109];
const utf8::Text& kSVCAquireArtifactButHeroHasArtifactFmtStr = akGeneralStringImp[110];
const utf8::Text& kSVCAccumCreaturePlayerAlreadyHasEnoughCreaturesFmtStr = akGeneralStringImp[111];
const utf8::Text& kSVCUpgradeTownBuildingsAlreadyBuiltFmtStr = akGeneralStringImp[112];
const utf8::Text& kSVCUpgradeTownBuildingsDisabledFmtStr = akGeneralStringImp[113];
const utf8::Text& kSVCBuildGrailStructAlreadyBuiltFmtStr = akGeneralStringImp[114];
const utf8::Text& kSVCBuildGrailStructDisabledFmtStr = akGeneralStringImp[115];
const utf8::Text& kSVCBuildGrailStructNowhereToBuildStr = akGeneralStringImp[116];
const utf8::Text& kSVCDefeatHeroBelongsToHumanFmtStr = akGeneralStringImp[117];
const utf8::Text& kSVCCaptureTownAlreadyOwnedFmtStr = akGeneralStringImp[118];
const utf8::Text& kSVCCaptureTownOwnedByHumanFmtStr = akGeneralStringImp[119];
const utf8::Text& kSVCFlagGeneratorsNoGeneratorsOnMapStr = akGeneralStringImp[120];
const utf8::Text& kSVCFlagGeneratorsPlayerOwnsAllGeneratorsFmtStr = akGeneralStringImp[121];
const utf8::Text& kSVCFlagMinesNoMinesOnMapStr = akGeneralStringImp[122];
const utf8::Text& kSVCFlagMinesPlayerAlreadyOwnsAllMinesFmtStr = akGeneralStringImp[123];
const utf8::Text& kSVCTransportArtifactNotPresentFmtStr = akGeneralStringImp[124];
const utf8::Text& kSLCLoseTownNotOwnedFmtStr = akGeneralStringImp[125];
const utf8::Text& kSLCLoseTownTeamNotHumanFmtStr = akGeneralStringImp[126];
const utf8::Text& kSLCLoseTownMultipleHumanTeamsFmtStr = akGeneralStringImp[127];
const utf8::Text& kSLCLoseTownPlayerNotHumanFmtStr = akGeneralStringImp[128];
const utf8::Text& kSLCLoseTownMultipleHumanPlayersFmtStr = akGeneralStringImp[129];
const utf8::Text& kSLCLoseHeroNotOwnedFmtStr = akGeneralStringImp[130];
const utf8::Text& kSLCLoseHeroTeamNotHumanFmtStr = akGeneralStringImp[131];
const utf8::Text& kSLCLoseHeroMultipleHumanTeamsFmtStr = akGeneralStringImp[132];
const utf8::Text& kSLCLoseHeroPlayerNotHumanFmtStr = akGeneralStringImp[133];
const utf8::Text& kSLCLoseHeroMultipleHumanPlayersFmtStr = akGeneralStringImp[134];
const utf8::Text& kRecoverAutosavedMapStr = akGeneralStringImp[135];
const utf8::Text& kTextFileFilterStr = akGeneralStringImp[136];
const utf8::Text& kUnableToImportTextFmtStr = akGeneralStringImp[137];
const utf8::Text& kTextImportedSuccessfullyFmtStr = akGeneralStringImp[138];
const utf8::Text& kMapNameStr = akGeneralStringImp[139];
const utf8::Text& kMapDescriptionStr = akGeneralStringImp[140];
const utf8::Text& kRumorsStr = akGeneralStringImp[141];
const utf8::Text& kTimedEventsStr = akGeneralStringImp[142];
const utf8::Text& kObjectsStr = akGeneralStringImp[143];
const utf8::Text& kNameStr = akGeneralStringImp[144];
const utf8::Text& kMessageStr = akGeneralStringImp[145];
const utf8::Text& kTextStr = akGeneralStringImp[146];
const utf8::Text& kVisitingHeroFmtStr = akGeneralStringImp[147];
const utf8::Text& kEndOfFileStr = akGeneralStringImp[148];
const utf8::Text& kTimedEventNameFmtStr = akGeneralStringImp[149];
const utf8::Text& kObjectNotFoundStr = akGeneralStringImp[150];
const utf8::Text& kToolbarCaptionStr = akGeneralStringImp[151];
const utf8::Text& kModeBarCaptionStr = akGeneralStringImp[152];
const utf8::Text& kOneWhirlpoolStr = akGeneralStringImp[153];
const utf8::Text& kObjectIsUnreachableFmtStr = akGeneralStringImp[154];
const utf8::Text& kOKStr = akGeneralStringImp[155];
const utf8::Text& kCancelStr = akGeneralStringImp[156];
const utf8::Text& kHelpStr = akGeneralStringImp[157];
const utf8::Text& kGeneralPageCaptionStr = akGeneralStringImp[158];
const utf8::Text& kContentsPageCaptionStr = akGeneralStringImp[159];
const utf8::Text& kResourcesPageCaptionStr = akGeneralStringImp[160];
const utf8::Text& kBuildingsPageCaptionStr = akGeneralStringImp[161];
const utf8::Text& kCreaturesPageCaptionStr = akGeneralStringImp[162];
const utf8::Text& kSecondarySkillsPageCaptionStr = akGeneralStringImp[163];
const utf8::Text& kSpecialLossConditionPageCaptionStr = akGeneralStringImp[164];
const utf8::Text& kPlayerSpecsPageCaptionStr = akGeneralStringImp[165];
const utf8::Text& kRumorsPageCaptionStr = akGeneralStringImp[166];
const utf8::Text& kTeamsPageCaptionStr = akGeneralStringImp[167];
const utf8::Text& kTimedEventsPageCaptionStr = akGeneralStringImp[168];
const utf8::Text& kSpecialVictoryConditionPageCaptionStr = akGeneralStringImp[169];
const utf8::Text& kTreasurePageCaptionStr = akGeneralStringImp[170];
const utf8::Text& kGarrisonPageCaptionStr = akGeneralStringImp[171];
const utf8::Text& kSpellsPageCaptionStr = akGeneralStringImp[172];
const utf8::Text& kGuardiansPageCaptionStr = akGeneralStringImp[173];
const utf8::Text& kArtifactsPageCaptionStr = akGeneralStringImp[174];
const utf8::Text& kAboutBoxCaptionStr = akGeneralStringImp[175];
const utf8::Text& kEditArtifactCaptionStr = akGeneralStringImp[176];
const utf8::Text& kEditCreatureStackCaptionStr = akGeneralStringImp[177];
const utf8::Text& kEditRumorCaptionStr = akGeneralStringImp[178];
const utf8::Text& kEditSecondarySkillCaptionStr = akGeneralStringImp[179];
const utf8::Text& kFindCaptionStr = akGeneralStringImp[180];
const utf8::Text& kMapValidationCaptionStr = akGeneralStringImp[181];
const utf8::Text& kNewMapCaptionStr = akGeneralStringImp[182];
const utf8::Text& kOptionsCaptionStr = akGeneralStringImp[183];
const utf8::Text& kSelectArtifactCaptionStr = akGeneralStringImp[184];
const utf8::Text& kSelectHeroClassCaptionStr = akGeneralStringImp[185];
const utf8::Text& kSelectSpellCaptionStr = akGeneralStringImp[186];
const utf8::Text& kCustomizeCheckStr = akGeneralStringImp[187];
const utf8::Text& kBrushStr = akGeneralStringImp[188];
const utf8::Text& kTerrainTypeStr = akGeneralStringImp[189];
const utf8::Text& kRiverTypeStr = akGeneralStringImp[190];
const utf8::Text& kRoadTypeStr = akGeneralStringImp[191];
const utf8::Text& kPlacementRadiusStaticStr = akGeneralStringImp[192];
const utf8::Text& kStandStillStr = akGeneralStringImp[193];
const utf8::Text& kRadiusOneSquareStr = akGeneralStringImp[194];
const utf8::Text& kRadiusTwoSquaresStr = akGeneralStringImp[195];
const utf8::Text& kRadiusThreeSquaresStr = akGeneralStringImp[196];
const utf8::Text& kRadiusFourSquaresStr = akGeneralStringImp[197];
const utf8::Text& kRadiusFiveSquaresStr = akGeneralStringImp[198];
const utf8::Text& kRadiusSixSquaresStr = akGeneralStringImp[199];
const utf8::Text& kRadiusSevenSquaresStr = akGeneralStringImp[200];
const utf8::Text& kRadiusEightSquaresStr = akGeneralStringImp[201];
const utf8::Text& kRadiusNineSquaresStr = akGeneralStringImp[202];
const utf8::Text& kRadiusTenSquaresStr = akGeneralStringImp[203];
const utf8::Text& kProblemsStaticStr = akGeneralStringImp[204];
const utf8::Text& kNoPropertiesStr = akGeneralStringImp[205];
const utf8::Text& kContinuingWillDeleteUndergroundLayerStr = akGeneralStringImp[206];
const utf8::Text& kRandomDwellingFmtStr = akGeneralStringImp[207];
const utf8::Text& kRandomTownDwellingFmtStr = akGeneralStringImp[208];
const utf8::Text& kBiographyStr = akGeneralStringImp[209];
const utf8::Text& kMapGenerationProgressCaptionStr = akGeneralStringImp[210];
const utf8::Text& kGeneratingMapStr = akGeneralStringImp[211];
const utf8::Text& kUnableToGenerateRandomMapStr = akGeneralStringImp[212];
const utf8::Text& kHeroesStr = akGeneralStringImp[213];
const utf8::Text& kQuestObjectHasNoQuestFmtStr = akGeneralStringImp[214];
const utf8::Text& kObjectNeedsABOrSoDStr = akGeneralStringImp[215];
const utf8::Text& kNoQuestStr = akGeneralStringImp[216];
const utf8::Text& kQuestExperienceLevelFmtStr = akGeneralStringImp[217];
const utf8::Text& kQuestPrimarySkillLevelFmtStr = akGeneralStringImp[218];
const utf8::Text& kQuestAchieveFmtStr = akGeneralStringImp[219];
const utf8::Text& kQuestAchieveTheFollowingStr = akGeneralStringImp[220];
const utf8::Text& kQuestDefeatHeroFmtStr = akGeneralStringImp[221];
const utf8::Text& kQuestDefeatMonsterFmtStr = akGeneralStringImp[222];
const utf8::Text& kQuestReturnWithTheFollowingStr = akGeneralStringImp[223];
const utf8::Text& kQuestReturnWithArtifactFmtStr = akGeneralStringImp[224];
const utf8::Text& kQuestReturnWithCreaturesFmtStr = akGeneralStringImp[225];
const utf8::Text& kQuestReturnWithResourcesFmtStr = akGeneralStringImp[226];
const utf8::Text& kProposalMessageStr = akGeneralStringImp[227];
const utf8::Text& kProgressMessageStr = akGeneralStringImp[228];
const utf8::Text& kCompletionMessageStr = akGeneralStringImp[229];
const utf8::Text& kAndStr = akGeneralStringImp[230];
const utf8::Text& kUndergroundStr = akGeneralStringImp[231];
const utf8::Text& kNoRewardStr = akGeneralStringImp[232];
const utf8::Text& kRewardExperienceFmtStr = akGeneralStringImp[233];
const utf8::Text& kRewardManaFmtStr = akGeneralStringImp[234];
const utf8::Text& kRewardMoraleFmtStr = akGeneralStringImp[235];
const utf8::Text& kRewardLuckFmtStr = akGeneralStringImp[236];
const utf8::Text& kRewardSpellFmtStr = akGeneralStringImp[237];
const utf8::Text& kKeymastersTentButNoBorderFmtStr = akGeneralStringImp[238];
const utf8::Text& kBorderGuardButNoKeymastersTentFmtStr = akGeneralStringImp[239];
const utf8::Text& kBorderGateButNoKeymastersTentFmtStr = akGeneralStringImp[240];
const utf8::Text& kHutOfTheMagiButNoEyeStr = akGeneralStringImp[241];
const utf8::Text& kEyeOfTheMagiButNoHutStr = akGeneralStringImp[242];
const utf8::Text& kTooFewAvailableHeroesFmtStr = akGeneralStringImp[243];
const utf8::Text& kAllArtifactsDisabledOrReservedStr = akGeneralStringImp[244];
const utf8::Text& kObjectNeedsSoDStr = akGeneralStringImp[245];
const utf8::Text& kObjectNeedsABInstalledStr = akGeneralStringImp[246];
const utf8::Text& kHeroesPageCaptionStr = akGeneralStringImp[247];

namespace SAbandonedMinePropsDlgText {
namespace {
utf8::Text akStringImp[kNumStrings];
}
const utf8::Text& kPotentialResourcesStaticStr = akStringImp[0];
const utf8::Text& kRes2CheckStr = akStringImp[1];
const utf8::Text& kRes3CheckStr = akStringImp[2];
const utf8::Text& kRes4CheckStr = akStringImp[3];
const utf8::Text& kRes5CheckStr = akStringImp[4];
const utf8::Text& kRes6CheckStr = akStringImp[5];
const utf8::Text& kRes7CheckStr = akStringImp[6];
}

namespace SArmyDlgText {
namespace {
utf8::Text akStringImp[kNumStrings];
}
const utf8::Text& kTypeStaticStr = akStringImp[0];
const utf8::Text& kQuantityStaticStr = akStringImp[1];
const utf8::Text& kSlotStaticFmtStr = akStringImp[2];
}

namespace SGarrisonPropertiesDlgText {
namespace {
utf8::Text akStringImp[kNumStrings];
}
const utf8::Text& kOwnerStaticStr = akStringImp[0];
const utf8::Text& kNoneRadioStr = akStringImp[1];
const utf8::Text& kPlayerRadioFmtStr = akStringImp[2];
const utf8::Text& kCreaturesStaticStr = akStringImp[3];
const utf8::Text& kRemovableCheckStr = akStringImp[4];
}

namespace SArtifactPropsGeneralPageText {
namespace {
utf8::Text akStringImp[kNumStrings];
}
const utf8::Text& kTypeStaticStr = akStringImp[0];
const utf8::Text& kMessageStaticStr = akStringImp[1];
const utf8::Text& kNoteStaticStr = akStringImp[2];
const utf8::Text& kSpellStaticStr = akStringImp[3];
}

namespace SBlackBoxPropsGeneralPageText {
namespace {
utf8::Text akStringImp[kNumStrings];
}
const utf8::Text& kMessageStaticStr = akStringImp[0];
}

namespace SEventPropsGeneralPageText {
namespace {
utf8::Text akStringImp[kNumStrings];
}
const utf8::Text& kAllowedPlayersStaticStr = akStringImp[0];
const utf8::Text& kPlayerCheckFmtStr = akStringImp[1];
const utf8::Text& kAllowComputerCheckStr = akStringImp[2];
const utf8::Text& kCancelCheckStr = akStringImp[3];
}

namespace SBlackBoxPropsContentsPageText {
namespace {
utf8::Text akStringImp[kNumStrings];
}
const utf8::Text& kCategoryStaticStr = akStringImp[0];
const utf8::Text& kAddButtonStr = akStringImp[1];
const utf8::Text& kEditButtonStr = akStringImp[2];
const utf8::Text& kRemoveButtonStr = akStringImp[3];
const utf8::Text& kRemoveAllButtonStr = akStringImp[4];
const utf8::Text& kArtifactsStaticStr = akStringImp[5];
const utf8::Text& kCreatureTypeStaticStr = akStringImp[6];
const utf8::Text& kQuantityStaticStr = akStringImp[7];
const utf8::Text& kExperienceBonusStaticStr = akStringImp[8];
const utf8::Text& kLuckBonusStaticStr = akStringImp[9];
const utf8::Text& kNoneRadioStr = akStringImp[10];
const utf8::Text& kPlusOneRadioStr = akStringImp[11];
const utf8::Text& kPlusTwoRadioStr = akStringImp[12];
const utf8::Text& kPlusThreeRadioStr = akStringImp[13];
const utf8::Text& kMinusOneRadioStr = akStringImp[14];
const utf8::Text& kMinusTwoRadioStr = akStringImp[15];
const utf8::Text& kMinusThreeRadioStr = akStringImp[16];
const utf8::Text& kManaBonusStaticStr = akStringImp[17];
const utf8::Text& kGiveRadioStr = akStringImp[18];
const utf8::Text& kTakeRadioStr = akStringImp[19];
const utf8::Text& kMoraleBonusStaticStr = akStringImp[20];
const utf8::Text& kAttackSkillStaticStr = akStringImp[21];
const utf8::Text& kDefenseSkillStaticStr = akStringImp[22];
const utf8::Text& kSpellPowerStaticStr = akStringImp[23];
const utf8::Text& kKnowledgeStaticStr = akStringImp[24];
const utf8::Text& kSecondarySkillStaticStr = akStringImp[25];
const utf8::Text& kMasteryStaticStr = akStringImp[26];
const utf8::Text& kSpellsStaticStr = akStringImp[27];
}

namespace SResourceQuantitiesDlgText {
namespace {
utf8::Text akStringImp[kNumStrings];
}
const utf8::Text& kRes1StaticStr = akStringImp[0];
const utf8::Text& kRes2StaticStr = akStringImp[1];
const utf8::Text& kRes3StaticStr = akStringImp[2];
const utf8::Text& kRes4StaticStr = akStringImp[3];
const utf8::Text& kRes5StaticStr = akStringImp[4];
const utf8::Text& kRes6StaticStr = akStringImp[5];
const utf8::Text& kRes7StaticStr = akStringImp[6];
const utf8::Text& kGiveRadioStr = akStringImp[7];
const utf8::Text& kTakeRadioStr = akStringImp[8];
}

namespace SEditSecondarySkillDlgText {
namespace {
utf8::Text akStringImp[kNumStrings];
}
const utf8::Text& kTypeStaticStr = akStringImp[0];
const utf8::Text& kMasteryStaticStr = akStringImp[1];
const utf8::Text& kBasicRadioStr = akStringImp[2];
const utf8::Text& kAdvancedRadioStr = akStringImp[3];
const utf8::Text& kExpertRadioStr = akStringImp[4];
}

namespace SEditCreatureStackDlgText {
namespace {
utf8::Text akStringImp[kNumStrings];
}
const utf8::Text& kTypeStaticStr = akStringImp[0];
const utf8::Text& kQuantityStaticStr = akStringImp[1];
}

namespace SEditTimedEventGeneralPageText {
namespace {
utf8::Text akStringImp[kNumStrings];
}
const utf8::Text& kEventNameStaticStr = akStringImp[0];
const utf8::Text& kMessageStaticStr = akStringImp[1];
const utf8::Text& kAllowedPlayersStaticStr = akStringImp[2];
const utf8::Text& kPlayerCheckFmtStr = akStringImp[3];
const utf8::Text& kAllowComputerCheckStr = akStringImp[4];
const utf8::Text& kFirstOccurenceStaticStr = akStringImp[5];
const utf8::Text& kSubsequentOccurenceStaticStr = akStringImp[6];
const utf8::Text& kAllowHumanCheckStr = akStringImp[7];
}

namespace SEditTownEventBuildingsPageText {
namespace {
utf8::Text akStringImp[kNumStrings];
}
const utf8::Text& kBuildingTreeStaticStr = akStringImp[0];
const utf8::Text& kBuildCheckStr = akStringImp[1];
}

namespace SEditTownEventCreaturesPageText {
namespace {
utf8::Text akStringImp[kNumStrings];
}
const utf8::Text& kGeneratorNoStaticStr = akStringImp[0];
const utf8::Text& kQuantityStaticStr = akStringImp[1];
const utf8::Text& kNoteStaticStr = akStringImp[2];
}

namespace SEditArtifactDlgText {
namespace {
utf8::Text akStringImp[kNumStrings];
}
const utf8::Text& kEquipWhereStaticStr = akStringImp[0];
const utf8::Text& kArtifactStaticStr = akStringImp[1];
}

namespace SEditRumorDlgText {
namespace {
utf8::Text akStringImp[kNumStrings];
}
const utf8::Text& kNameStaticStr = akStringImp[0];
const utf8::Text& kTextStaticStr = akStringImp[1];
}

namespace SFindDlgText {
namespace {
utf8::Text akStringImp[kNumStrings];
}
const utf8::Text& kFindWhatStaticStr = akStringImp[0];
const utf8::Text& kFindNextButtonStr = akStringImp[1];
const utf8::Text& kFindPrevButtonStr = akStringImp[2];
}

namespace SFlaggablePropsDlgText {
namespace {
utf8::Text akStringImp[kNumStrings];
}
const utf8::Text& kOwnerStaticStr = akStringImp[0];
const utf8::Text& kNoneRadioStr = akStringImp[1];
const utf8::Text& kPlayerRadioFmtStr = akStringImp[2];
}

namespace SHeroPropsGeneralPageText {
namespace {
utf8::Text akStringImp[kNumStrings];
}
const utf8::Text& kClassStaticStr = akStringImp[0];
const utf8::Text& kPlayerStaticStr = akStringImp[1];
const utf8::Text& kIdentityStaticStr = akStringImp[2];
const utf8::Text& kNameStaticStr = akStringImp[3];
const utf8::Text& kExperienceStaticStr = akStringImp[4];
const utf8::Text& kPortraitStaticStr = akStringImp[5];
const utf8::Text& kPatrolStaticStr = akStringImp[6];
const utf8::Text& kCustomizeNameCheckStr = akStringImp[7];
const utf8::Text& kCustomizePortraitCheckStr = akStringImp[8];
const utf8::Text& kGenderStaticStr = akStringImp[9];
const utf8::Text& kDefaultGenderRadioFmtStr = akStringImp[10];
const utf8::Text& kMaleStr = akStringImp[11];
const utf8::Text& kFemaleStr = akStringImp[12];
const utf8::Text& kMaleRadioStr = akStringImp[13];
const utf8::Text& kFemaleRadioStr = akStringImp[14];
// Row 15 labels IDC_CUSTOMIZE_EXPERIENCE_CHECK (gender is the
// Default/Male/Female radios), so the name says "gender" for the
// experience check.
const utf8::Text& kCustomizeGenderCheckStr = akStringImp[15];
}

namespace SHeroPropsCreaturesPageText {
namespace {
utf8::Text akStringImp[kNumStrings];
}
const utf8::Text& kFormationStaticStr = akStringImp[0];
const utf8::Text& kSpreadRadioStr = akStringImp[1];
const utf8::Text& kGroupedRadioStr = akStringImp[2];
}

namespace SHeroPropsSecSkillsPageText {
namespace {
utf8::Text akStringImp[kNumStrings];
}
const utf8::Text& kTypeStaticStr = akStringImp[0];
const utf8::Text& kMasteryStaticStr = akStringImp[1];
const utf8::Text& kSkillStaticFmtStr = akStringImp[2];
}

namespace SHeroPropsArtifactsPageText {
namespace {
utf8::Text akStringImp[kNumStrings];
}
const utf8::Text& kHasSpellbookCheckStr = akStringImp[0];
const utf8::Text& kArtifactsStaticStr = akStringImp[1];
const utf8::Text& kNameColumnStr = akStringImp[2];
const utf8::Text& kLocationColumnStr = akStringImp[3];
const utf8::Text& kAddButtonStr = akStringImp[4];
const utf8::Text& kEditButtonStr = akStringImp[5];
const utf8::Text& kRemoveButtonStr = akStringImp[6];
const utf8::Text& kRemoveAllButtonStr = akStringImp[7];
}

namespace SMapSpecsGeneralPageText {
namespace {
utf8::Text akStringImp[kNumStrings];
}
const utf8::Text& kDifficultyStaticStr = akStringImp[0];
const utf8::Text& kEasyRadioStr = akStringImp[1];
const utf8::Text& kNormalRadioStr = akStringImp[2];
const utf8::Text& kToughRadioStr = akStringImp[3];
const utf8::Text& kExpertRadioStr = akStringImp[4];
const utf8::Text& kImpossibleRadioStr = akStringImp[5];
const utf8::Text& kTwoLevelMapCheckStr = akStringImp[6];
const utf8::Text& kMapNameStaticStr = akStringImp[7];
const utf8::Text& kDescriptionStaticStr = akStringImp[8];
const utf8::Text& kLimitHeroLevelCheckStr = akStringImp[9];
const utf8::Text& kMapVersionStaticStr = akStringImp[10];
const utf8::Text& kRoERadioStr = akStringImp[11];
const utf8::Text& kABRadioStr = akStringImp[12];
const utf8::Text& kSoDRadioStr = akStringImp[13];
}

namespace SMapSpecsPlayerSpecsPageText {
namespace {
utf8::Text akStringImp[kNumStrings];
}
const utf8::Text& kPlayerStaticStr = akStringImp[0];
const utf8::Text& kGenerateHeroCheckStr = akStringImp[1];
const utf8::Text& kPlayabilityStaticStr = akStringImp[2];
const utf8::Text& kHumanPlayableCheckStr = akStringImp[3];
const utf8::Text& kComputerPlayableCheckStr = akStringImp[4];
const utf8::Text& kBehaviorStaticStr = akStringImp[5];
const utf8::Text& kHasMainTownCheckStr = akStringImp[6];
const utf8::Text& kAllowedAlignmentsStaticStr = akStringImp[7];
const utf8::Text& kCustomizeCheckStr = akStringImp[8];
const utf8::Text& kRandomTownCheckStr = akStringImp[9];
const utf8::Text& kCastleCheckStr = akStringImp[10];
const utf8::Text& kRampartCheckStr = akStringImp[11];
const utf8::Text& kTowerCheckStr = akStringImp[12];
const utf8::Text& kInfernoCheckStr = akStringImp[13];
const utf8::Text& kNecropolisCheckStr = akStringImp[14];
const utf8::Text& kDungeonCheckStr = akStringImp[15];
const utf8::Text& kStrongholdCheckStr = akStringImp[16];
const utf8::Text& kFortressCheckStr = akStringImp[17];
const utf8::Text& kConfluxCheckStr = akStringImp[18];
}

namespace SMapSpecsTeamsPageText {
namespace {
utf8::Text akStringImp[kNumStrings];
}
const utf8::Text& kEnableTeamsCheckStr = akStringImp[0];
const utf8::Text& kNumberOfTeamsStaticStr = akStringImp[1];
const utf8::Text& kTeamAssignmentsStaticStr = akStringImp[2];
const utf8::Text& kTeamNumberStaticStr = akStringImp[3];
const utf8::Text& kPlayerStaticFmtStr = akStringImp[4];
}

namespace SMapSpecsRumorsPageText {
namespace {
utf8::Text akStringImp[kNumStrings];
}
const utf8::Text& kRumorsStaticStr = akStringImp[0];
const utf8::Text& kAddButtonStr = akStringImp[1];
const utf8::Text& kEditButtonStr = akStringImp[2];
const utf8::Text& kRemoveButtonStr = akStringImp[3];
const utf8::Text& kRemoveAllButtonStr = akStringImp[4];
}

namespace SMapSpecsTimedEventsPageText {
namespace {
utf8::Text akStringImp[kNumStrings];
}
const utf8::Text& kEventsStaticStr = akStringImp[0];
const utf8::Text& kAddButtonStr = akStringImp[1];
const utf8::Text& kEditButtonStr = akStringImp[2];
const utf8::Text& kRemoveButtonStr = akStringImp[3];
const utf8::Text& kRemoveAllButtonStr = akStringImp[4];
const utf8::Text& kMoveUpButtonStr = akStringImp[5];
const utf8::Text& kMoveDownButtonStr = akStringImp[6];
}

namespace SMapSpecsVictoryCondPageText {
namespace {
utf8::Text akStringImp[kNumStrings];
}
const utf8::Text& kSelectVictoryConditionStaticStr = akStringImp[0];
const utf8::Text& kNoneRadioStr = akStringImp[1];
const utf8::Text& kAquireArtifactRadioStr = akStringImp[2];
const utf8::Text& kAccumCreaturesRadioStr = akStringImp[3];
const utf8::Text& kAccumResourcesRadioStr = akStringImp[4];
const utf8::Text& kUpgradeTownRadioStr = akStringImp[5];
const utf8::Text& kBuildGrailRadioStr = akStringImp[6];
const utf8::Text& kDefeatHeroRadioStr = akStringImp[7];
const utf8::Text& kCaptureTownRadioStr = akStringImp[8];
const utf8::Text& kDefeatMonsterRadioStr = akStringImp[9];
const utf8::Text& kFlagGeneratorsRadioStr = akStringImp[10];
const utf8::Text& kFlagMinesRadioStr = akStringImp[11];
const utf8::Text& kTransportArtifactRadioStr = akStringImp[12];
const utf8::Text& kNormalVictoryCheckStr = akStringImp[13];
const utf8::Text& kComputerAlsoCheckStr = akStringImp[14];
const utf8::Text& kArtifactStaticStr = akStringImp[15];
const utf8::Text& kCreatureTypeStaticStr = akStringImp[16];
const utf8::Text& kQuantityStaticStr = akStringImp[17];
const utf8::Text& kResourceTypeStaticStr = akStringImp[18];
const utf8::Text& kTownStaticStr = akStringImp[19];
const utf8::Text& kHallLevelStaticStr = akStringImp[20];
const utf8::Text& kTownHallRadioStr = akStringImp[21];
const utf8::Text& kCityHallRadioStr = akStringImp[22];
const utf8::Text& kCapitolHallRadioStr = akStringImp[23];
const utf8::Text& kCastleLevelStaticStr = akStringImp[24];
const utf8::Text& kFortCastleRadioStr = akStringImp[25];
const utf8::Text& kCitadelCastleRadioStr = akStringImp[26];
const utf8::Text& kCastleCastleRadioStr = akStringImp[27];
const utf8::Text& kHeroStaticStr = akStringImp[28];
const utf8::Text& kMonsterStaticStr = akStringImp[29];
const utf8::Text& kDestinationStaticStr = akStringImp[30];
}

namespace SMapSpecsLossCondPageText {
namespace {
utf8::Text akStringImp[kNumStrings];
}
const utf8::Text& kSelectLossConditionStaticStr = akStringImp[0];
const utf8::Text& kNoneRadioStr = akStringImp[1];
const utf8::Text& kLoseTownRadioStr = akStringImp[2];
const utf8::Text& kLoseHeroRadioStr = akStringImp[3];
const utf8::Text& kTimeExpiresRadioStr = akStringImp[4];
const utf8::Text& kTownStaticStr = akStringImp[5];
const utf8::Text& kHeroStaticStr = akStringImp[6];
const utf8::Text& kTimeLimitStaticStr = akStringImp[7];
}

namespace SMonsterPropsGeneralPageText {
namespace {
utf8::Text akStringImp[kNumStrings];
}
const utf8::Text& kTypeStaticStr = akStringImp[0];
const utf8::Text& kQuantityStaticStr = akStringImp[1];
const utf8::Text& kRandomQtyRadioStr = akStringImp[2];
const utf8::Text& kCustomQtyRadioStr = akStringImp[3];
const utf8::Text& kNeverGrowsCheckStr = akStringImp[4];
const utf8::Text& kDispositionStaticStr = akStringImp[5];
const utf8::Text& kDispositionCompliantRadioStr = akStringImp[6];
const utf8::Text& kDispositionFriendlyRadioStr = akStringImp[7];
const utf8::Text& kDispositionAggressiveRadioStr = akStringImp[8];
const utf8::Text& kDispositionHostileRadioStr = akStringImp[9];
const utf8::Text& kDispositionSavageRadioStr = akStringImp[10];
const utf8::Text& kNeverFleesCheckStr = akStringImp[11];
const utf8::Text& kMessageStaticStr = akStringImp[12];
}

namespace SMonsterPropsTreasurePageText {
namespace {
utf8::Text akStringImp[kNumStrings];
}
const utf8::Text& kResourcesStaticStr = akStringImp[0];
const utf8::Text& kRes1StaticStr = akStringImp[1];
const utf8::Text& kRes2StaticStr = akStringImp[2];
const utf8::Text& kRes3StaticStr = akStringImp[3];
const utf8::Text& kRes4StaticStr = akStringImp[4];
const utf8::Text& kRes5StaticStr = akStringImp[5];
const utf8::Text& kRes6StaticStr = akStringImp[6];
const utf8::Text& kRes7StaticStr = akStringImp[7];
const utf8::Text& kArtifactStaticStr = akStringImp[8];
}

namespace SNewMapDlgText {
namespace {
utf8::Text akStringImp[kNumStrings];
}
const utf8::Text& kMapSizeStaticStr = akStringImp[0];
const utf8::Text& k36x36RadioStr = akStringImp[1];
const utf8::Text& k72x72RadioStr = akStringImp[2];
const utf8::Text& k108x108RadioStr = akStringImp[3];
const utf8::Text& k144x144RadioStr = akStringImp[4];
const utf8::Text& kTwoLevelMapCheckStr = akStringImp[5];
const utf8::Text& kMapVersionStaticStr = akStringImp[6];
const utf8::Text& kRoERadioStr = akStringImp[7];
const utf8::Text& kABRadioStr = akStringImp[8];
const utf8::Text& kGenerateRandomMapCheckStr = akStringImp[9];
const utf8::Text& kNumberOfPlayersStaticStr = akStringImp[10];
const utf8::Text& kHumanOrComputerStaticStr = akStringImp[11];
const utf8::Text& kComputerOnlyStaticStr = akStringImp[12];
const utf8::Text& kNumberOfTeamsStaticStr = akStringImp[13];
const utf8::Text& kWaterContentStaticStr = akStringImp[14];
const utf8::Text& kWaterRandomRadioStr = akStringImp[15];
const utf8::Text& kWaterNoneRadioStr = akStringImp[16];
const utf8::Text& kWaterNormalRadioStr = akStringImp[17];
const utf8::Text& kWaterIslandsRadioStr = akStringImp[18];
const utf8::Text& kMonsterStrengthStaticStr = akStringImp[19];
const utf8::Text& kMonsterRandomRadioStr = akStringImp[20];
const utf8::Text& kMonsterWeakRadioStr = akStringImp[21];
const utf8::Text& kMonsterNormalRadioStr = akStringImp[22];
const utf8::Text& kMonsterStrongRadioStr = akStringImp[23];
const utf8::Text& kSoDRadioStr = akStringImp[24];
}

namespace SOptionsDlgText {
namespace {
utf8::Text akStringImp[kNumStrings];
}
const utf8::Text& kTileFrequencyStaticStr = akStringImp[0];
const utf8::Text& kNoneStaticStr = akStringImp[1];
const utf8::Text& kLotsStaticStr = akStringImp[2];
const utf8::Text& kRepaintCheckStr = akStringImp[3];
const utf8::Text& kAutosaveOptionsStaticStr = akStringImp[4];
const utf8::Text& kEnableAutosaveCheckStr = akStringImp[5];
const utf8::Text& kAutosaveEveryStaticStr = akStringImp[6];
const utf8::Text& kMinutesStaticStr = akStringImp[7];
}

namespace SResourcePropsGeneralPageText {
namespace {
utf8::Text akStringImp[kNumStrings];
}
const utf8::Text& kTypeStaticStr = akStringImp[0];
const utf8::Text& kQuantityStaticStr = akStringImp[1];
const utf8::Text& kRandomQtyRadioStr = akStringImp[2];
const utf8::Text& kCustomQtyRadioStr = akStringImp[3];
const utf8::Text& kQuantityNoteStaticStr = akStringImp[4];
const utf8::Text& kMessageStaticStr = akStringImp[5];
const utf8::Text& kNoteStaticStr = akStringImp[6];
}

namespace SScholarPropsDlgText {
namespace {
utf8::Text akStringImp[kNumStrings];
}
const utf8::Text& kRewardStaticStr = akStringImp[0];
const utf8::Text& kRandomRewardRadioStr = akStringImp[1];
const utf8::Text& kPriSkillRewardRadioStr = akStringImp[2];
const utf8::Text& kSecSkillRewardRadioStr = akStringImp[3];
const utf8::Text& kSpellRewardRadioStr = akStringImp[4];
}

namespace SSeersHutPropsDlgText {
namespace {
utf8::Text akStringImp[kNumStrings];
}
const utf8::Text& kQuestStaticStr = akStringImp[0];
const utf8::Text& kEditQuestButtonStr = akStringImp[1];
const utf8::Text& kHasDeadlineCheckStr = akStringImp[2];
const utf8::Text& kMonthStaticStr = akStringImp[3];
const utf8::Text& kWeekStaticStr = akStringImp[4];
const utf8::Text& kDayStaticStr = akStringImp[5];
const utf8::Text& kCustomizeCheckStr = akStringImp[6];
const utf8::Text& kRewardStaticStr = akStringImp[7];
const utf8::Text& kEditRewardButtonStr = akStringImp[8];
const utf8::Text& kBeHeroFmtStr = akStringImp[9];
const utf8::Text& kBelongToPlayerFmtStr = akStringImp[10];
}

namespace SShrinePropsDlgText {
namespace {
utf8::Text akStringImp[kNumStrings];
}
const utf8::Text& kSpellStaticFmtStr = akStringImp[0];
const utf8::Text& kRandomSpellRadioStr = akStringImp[1];
const utf8::Text& kCustomSpellRadioStr = akStringImp[2];
}

namespace SSignPropsDlgText {
namespace {
utf8::Text akStringImp[kNumStrings];
}
const utf8::Text& kMessageStaticStr = akStringImp[0];
}

namespace STownPropsGeneralPageText {
namespace {
utf8::Text akStringImp[kNumStrings];
}
const utf8::Text& kTownTypeStaticStr = akStringImp[0];
const utf8::Text& kPlayerStaticStr = akStringImp[1];
const utf8::Text& kTownNameStaticStr = akStringImp[2];
const utf8::Text& kCustomizeCheckStr = akStringImp[3];
const utf8::Text& kVisitingHeroStaticStr = akStringImp[4];
const utf8::Text& kHeroNameStaticStr = akStringImp[5];
const utf8::Text& kHeroClassStaticStr = akStringImp[6];
const utf8::Text& kAddButtonStr = akStringImp[7];
const utf8::Text& kEditButtonStr = akStringImp[8];
const utf8::Text& kRemoveButtonStr = akStringImp[9];
const utf8::Text& kAlignmentStaticStr = akStringImp[10];
const utf8::Text& kSameAsTownFmtStr = akStringImp[11];
const utf8::Text& kSameAsOwnerOrRandomStr = akStringImp[12];
}

namespace STownPropsGarrisonPageText {
namespace {
utf8::Text akStringImp[kNumStrings];
}
const utf8::Text& kFormationStaticStr = akStringImp[0];
const utf8::Text& kSpreadRadioStr = akStringImp[1];
const utf8::Text& kGroupedRadioStr = akStringImp[2];
}

namespace STownPropsBuildingsPageText {
namespace {
utf8::Text akStringImp[kNumStrings];
}
const utf8::Text& kHasFortCheckStr = akStringImp[0];
const utf8::Text& kBuildingTreeStaticStr = akStringImp[1];
const utf8::Text& kEnabledCheckStr = akStringImp[2];
const utf8::Text& kBuiltCheckStr = akStringImp[3];
const utf8::Text& kBuildAllButtonStr = akStringImp[4];
const utf8::Text& kDemolishAllButtonStr = akStringImp[5];
}

namespace STownPropsSpellsPageText {
namespace {
utf8::Text akStringImp[kNumStrings];
}
const utf8::Text& kSpellLevelStaticStr = akStringImp[0];
const utf8::Text& kMustAppearStaticStr = akStringImp[1];
const utf8::Text& kMayAppearStaticStr = akStringImp[2];
}

namespace STownPropsTimedEventsPageText {
namespace {
utf8::Text akStringImp[kNumStrings];
}
const utf8::Text& kEventsStaticStr = akStringImp[0];
const utf8::Text& kAddButtonStr = akStringImp[1];
const utf8::Text& kEditButtonStr = akStringImp[2];
const utf8::Text& kRemoveButtonStr = akStringImp[3];
const utf8::Text& kRemoveAllButtonStr = akStringImp[4];
const utf8::Text& kMoveUpButtonStr = akStringImp[5];
const utf8::Text& kMoveDownButtonStr = akStringImp[6];
}

namespace SEditQuestDlgText {
namespace {
utf8::Text akStringImp[kNumStrings];
}
const utf8::Text& kCaptionStr = akStringImp[0];
const utf8::Text& kSelectQuestTypeStaticStr = akStringImp[1];
const utf8::Text& kNoneRadioStr = akStringImp[2];
const utf8::Text& kExperienceLevelRadioStr = akStringImp[3];
const utf8::Text& kPrimarySkillLevelRadioStr = akStringImp[4];
const utf8::Text& kDefeatHeroRadioStr = akStringImp[5];
const utf8::Text& kDefeatMonsterRadioStr = akStringImp[6];
const utf8::Text& kArtifactsRadioStr = akStringImp[7];
const utf8::Text& kCreaturesRadioStr = akStringImp[8];
const utf8::Text& kResourcesRadioStr = akStringImp[9];
const utf8::Text& kExperienceLevelStaticStr = akStringImp[10];
const utf8::Text& kAttackSkillStaticStr = akStringImp[11];
const utf8::Text& kDefenseSkillStaticStr = akStringImp[12];
const utf8::Text& kSpellPowerStaticStr = akStringImp[13];
const utf8::Text& kKnowledgeStaticStr = akStringImp[14];
const utf8::Text& kHeroStaticStr = akStringImp[15];
const utf8::Text& kMonsterStaticStr = akStringImp[16];
const utf8::Text& kArtifactsStaticStr = akStringImp[17];
const utf8::Text& kAddButtonStr = akStringImp[18];
const utf8::Text& kEditButtonStr = akStringImp[19];
const utf8::Text& kRemoveButtonStr = akStringImp[20];
const utf8::Text& kRemoveAllButtonStr = akStringImp[21];
const utf8::Text& kCreatureTypeStaticStr = akStringImp[22];
const utf8::Text& kQuantityStaticStr = akStringImp[23];
const utf8::Text& kRes0StaticStr = akStringImp[24];
const utf8::Text& kRes1StaticStr = akStringImp[25];
const utf8::Text& kRes2StaticStr = akStringImp[26];
const utf8::Text& kRes3StaticStr = akStringImp[27];
const utf8::Text& kRes4StaticStr = akStringImp[28];
const utf8::Text& kRes5StaticStr = akStringImp[29];
const utf8::Text& kRes6StaticStr = akStringImp[30];
const utf8::Text& kBeHeroRadioStr = akStringImp[31];
const utf8::Text& kBelongToPlayerRadioStr = akStringImp[32];
const utf8::Text& kClassStaticStr = akStringImp[33];
const utf8::Text& kIdentityStaticStr = akStringImp[34];
const utf8::Text& kPlayerStaticStr = akStringImp[35];
}

namespace SEditRewardDlgText {
namespace {
utf8::Text akStringImp[kNumStrings];
}
const utf8::Text& kCaptionStr = akStringImp[0];
const utf8::Text& kSelectRewardTypeStaticStr = akStringImp[1];
const utf8::Text& kNoneRadioStr = akStringImp[2];
const utf8::Text& kExperienceRadioStr = akStringImp[3];
const utf8::Text& kManaRadioStr = akStringImp[4];
const utf8::Text& kMoraleRadioStr = akStringImp[5];
const utf8::Text& kLuckRadioStr = akStringImp[6];
const utf8::Text& kResourceRadioStr = akStringImp[7];
const utf8::Text& kPrimarySkillRadioStr = akStringImp[8];
const utf8::Text& kSecondarySkillRadioStr = akStringImp[9];
const utf8::Text& kArtifactRadioStr = akStringImp[10];
const utf8::Text& kSpellRadioStr = akStringImp[11];
const utf8::Text& kCreaturesRadioStr = akStringImp[12];
const utf8::Text& kExperienceBonusStaticStr = akStringImp[13];
const utf8::Text& kManaBonusStaticStr = akStringImp[14];
const utf8::Text& kMoraleBonusStaticStr = akStringImp[15];
const utf8::Text& kLuckBonusStaticStr = akStringImp[16];
const utf8::Text& kResourceTypeStaticStr = akStringImp[17];
const utf8::Text& kQuantityStaticStr = akStringImp[18];
const utf8::Text& kPrimarySkillStaticStr = akStringImp[19];
const utf8::Text& kBonusStaticStr = akStringImp[20];
const utf8::Text& kSecondarySkillStaticStr = akStringImp[21];
const utf8::Text& kMasteryStaticStr = akStringImp[22];
const utf8::Text& kArtifactStaticStr = akStringImp[23];
const utf8::Text& kSpellStaticStr = akStringImp[24];
const utf8::Text& kCreatureTypeStaticStr = akStringImp[25];
}

namespace SHeroPlaceholderPropsDlgText {
namespace {
utf8::Text akStringImp[kNumStrings];
}
const utf8::Text& kOwnerStaticStr = akStringImp[0];
const utf8::Text& kIdentityStaticStr = akStringImp[1];
const utf8::Text& kAnyHeroRadioStr = akStringImp[2];
const utf8::Text& kSpecificHeroRadioStr = akStringImp[3];
const utf8::Text& kPowerRatingStaticStr = akStringImp[4];
const utf8::Text& kClassStaticStr = akStringImp[5];
const utf8::Text& kHeroIdentityStaticStr = akStringImp[6];
}

namespace SHeroPropsBiographyPageText {
namespace {
utf8::Text akStringImp[kNumStrings];
}
const utf8::Text& kCaptionStr = akStringImp[0];
const utf8::Text& kCustomizeCheckStr = akStringImp[1];
}

namespace SMapSpecsArtifactsPageText {
namespace {
utf8::Text akStringImp[kNumStrings];
}
const utf8::Text& kEnabledArtifactsStaticStr = akStringImp[0];
}

namespace SMapSpecsAvailableHeroesPageText {
namespace {
utf8::Text akStringImp[kNumStrings];
}
const utf8::Text& kAvailableHeroesStaticStr = akStringImp[0];
const utf8::Text& kPropertiesButtonStr = akStringImp[1];
}

namespace SRandomGeneratorPropsDlgText {
namespace {
utf8::Text akStringImp[kNumStrings];
}
const utf8::Text& kOwnerStaticStr = akStringImp[0];
const utf8::Text& kCreatureLevelStaticStr = akStringImp[1];
const utf8::Text& kMinimumStaticStr = akStringImp[2];
const utf8::Text& kMaximumStaticStr = akStringImp[3];
const utf8::Text& kAlignmentStaticStr = akStringImp[4];
const utf8::Text& kSelectOneOfRadioStr = akStringImp[5];
const utf8::Text& kSameAsRadioStr = akStringImp[6];
const utf8::Text& kCastleCheckStr = akStringImp[7];
const utf8::Text& kRampartCheckStr = akStringImp[8];
const utf8::Text& kTowerCheckStr = akStringImp[9];
const utf8::Text& kInfernoCheckStr = akStringImp[10];
const utf8::Text& kNecropolisCheckStr = akStringImp[11];
const utf8::Text& kDungeonCheckStr = akStringImp[12];
const utf8::Text& kStrongholdCheckStr = akStringImp[13];
const utf8::Text& kFortressCheckStr = akStringImp[14];
const utf8::Text& kConfluxCheckStr = akStringImp[15];
}

namespace SWitchHutPropsDlgText {
namespace {
utf8::Text akStringImp[kNumStrings];
}
const utf8::Text& kPotentialSkillsStaticStr = akStringImp[0];
}

namespace SHeroPropsPriSkillsPageText {
namespace {
utf8::Text akStringImp[kNumStrings];
}
const utf8::Text& kCaptionStr = akStringImp[0];
const utf8::Text& kCustomizeCheckStr = akStringImp[1];
}

namespace SHeroPropsSpellsPageText {
namespace {
utf8::Text akStringImp[kNumStrings];
}
const utf8::Text& kCaptionStr = akStringImp[0];
const utf8::Text& kCustomizeCheckStr = akStringImp[1];
}

namespace SHeroPrototypePropsArtifactsPageText {
namespace {
utf8::Text akStringImp[kNumStrings];
}
const utf8::Text& kCaptionStr = akStringImp[0];
}

namespace SHeroPrototypePropsBiographyPageText {
namespace {
utf8::Text akStringImp[kNumStrings];
}
const utf8::Text& kCaptionStr = akStringImp[0];
}

namespace SHeroPrototypePropsGeneralPageText {
namespace {
utf8::Text akStringImp[kNumStrings];
}
const utf8::Text& kCaptionStr = akStringImp[0];
const utf8::Text& kMayBeHiredByStaticStr = akStringImp[1];
const utf8::Text& kPlayerCheckFmtStr = akStringImp[2];
}

namespace SHeroPrototypePropsPriSkillsPageText {
namespace {
utf8::Text akStringImp[kNumStrings];
}
const utf8::Text& kCaptionStr = akStringImp[0];
}

namespace SHeroPrototypePropsSecSkillsPageText {
namespace {
utf8::Text akStringImp[kNumStrings];
}
const utf8::Text& kCaptionStr = akStringImp[0];
}

namespace SHeroPrototypePropsSheetText {
namespace {
utf8::Text akStringImp[kNumStrings];
}
const utf8::Text& kCaptionStr = akStringImp[0];
}

namespace SHeroPrototypePropsSpellsPageText {
namespace {
utf8::Text akStringImp[kNumStrings];
}
const utf8::Text& kCaptionStr = akStringImp[0];
}

namespace SPrimarySkillsDlgText {
namespace {
utf8::Text akStringImp[kNumStrings];
}
const utf8::Text& kAttackSkillStaticStr = akStringImp[0];
const utf8::Text& kDefenseSkillStaticStr = akStringImp[1];
const utf8::Text& kSpellPowerStaticStr = akStringImp[2];
const utf8::Text& kKnowledgeStaticStr = akStringImp[3];
}

namespace SSpellsDlgText {
namespace {
utf8::Text akStringImp[kNumStrings];
}
const utf8::Text& kSpellsStaticStr = akStringImp[0];
}

namespace SMapSpecsSecSkillsPageText {
namespace {
utf8::Text akStringImp[kNumStrings];
}
const utf8::Text& kCaptionStr = akStringImp[0];
const utf8::Text& kAvailableSecSkillsStaticStr = akStringImp[1];
}

namespace SMapSpecsSpellsPageText {
namespace {
utf8::Text akStringImp[kNumStrings];
}
const utf8::Text& kCaptionStr = akStringImp[0];
const utf8::Text& kAvailableSpellsStaticStr = akStringImp[1];
}

namespace SMainMenuText {
namespace {
utf8::Text akStringImp[kNumStrings];
}
const utf8::Text& kFileStr = akStringImp[0];
const utf8::Text& kEditStr = akStringImp[1];
const utf8::Text& kViewStr = akStringImp[2];
const utf8::Text& kToolsStr = akStringImp[3];
const utf8::Text& kPlayerStr = akStringImp[4];
const utf8::Text& kHelpStr = akStringImp[5];
}

namespace SFileMenuText {
namespace {
utf8::Text akStringImp[kNumStrings];
}
const utf8::Text& kNewStr = akStringImp[0];
const utf8::Text& kOpenStr = akStringImp[1];
const utf8::Text& kSaveStr = akStringImp[2];
const utf8::Text& kSaveAsStr = akStringImp[3];
const utf8::Text& kExportTextStr = akStringImp[4];
const utf8::Text& kImportTextStr = akStringImp[5];
const utf8::Text& kRecentFileStr = akStringImp[6];
const utf8::Text& kExitStr = akStringImp[7];
}

namespace SEditMenuText {
namespace {
utf8::Text akStringImp[kNumStrings];
}
const utf8::Text& kUndoStr = akStringImp[0];
const utf8::Text& kRedoStr = akStringImp[1];
const utf8::Text& kCutStr = akStringImp[2];
const utf8::Text& kCopyStr = akStringImp[3];
const utf8::Text& kPasteStr = akStringImp[4];
const utf8::Text& kDeleteStr = akStringImp[5];
const utf8::Text& kFindStr = akStringImp[6];
const utf8::Text& kFindNextStr = akStringImp[7];
const utf8::Text& kFindPrevStr = akStringImp[8];
const utf8::Text& kPropertiesStr = akStringImp[9];
}

namespace SViewMenuText {
namespace {
utf8::Text akStringImp[kNumStrings];
}
const utf8::Text& kZoomInStr = akStringImp[0];
const utf8::Text& kZoomOutStr = akStringImp[1];
const utf8::Text& kUndergroundStr = akStringImp[2];
const utf8::Text& kGridStr = akStringImp[3];
const utf8::Text& kPassabilityStr = akStringImp[4];
const utf8::Text& kObjectAnimationStr = akStringImp[5];
const utf8::Text& kTerrainAnimationStr = akStringImp[6];
const utf8::Text& kToolbarStr = akStringImp[7];
const utf8::Text& kModeBarStr = akStringImp[8];
const utf8::Text& kStatusBarStr = akStringImp[9];
}

namespace SToolsMenuText {
namespace {
utf8::Text akStringImp[kNumStrings];
}
const utf8::Text& kTerrainStr = akStringImp[0];
const utf8::Text& kRiversStr = akStringImp[1];
const utf8::Text& kRoadsStr = akStringImp[2];
const utf8::Text& kEraseStr = akStringImp[3];
const utf8::Text& kObjectsStr = akStringImp[4];
const utf8::Text& kMapSpecificationsStr = akStringImp[5];
const utf8::Text& kValidateMapStr = akStringImp[6];
const utf8::Text& kOptionsStr = akStringImp[7];
const utf8::Text& kObstaclesStr = akStringImp[8];
}

namespace SToolsTerrainMenuText {
namespace {
utf8::Text akStringImp[kNumStrings];
}
const utf8::Text& k1x1Str = akStringImp[0];
const utf8::Text& k2x2Str = akStringImp[1];
const utf8::Text& k4x4Str = akStringImp[2];
const utf8::Text& kFillStr = akStringImp[3];
const utf8::Text& kDirtStr = akStringImp[4];
const utf8::Text& kSandStr = akStringImp[5];
const utf8::Text& kGrassStr = akStringImp[6];
const utf8::Text& kSnowStr = akStringImp[7];
const utf8::Text& kSwampStr = akStringImp[8];
const utf8::Text& kRoughStr = akStringImp[9];
const utf8::Text& kSubterraneanStr = akStringImp[10];
const utf8::Text& kLavaStr = akStringImp[11];
const utf8::Text& kWaterStr = akStringImp[12];
const utf8::Text& kRockStr = akStringImp[13];
}

namespace SToolsRiversMenuText {
namespace {
utf8::Text akStringImp[kNumStrings];
}
const utf8::Text& kClearStr = akStringImp[0];
const utf8::Text& kIcyStr = akStringImp[1];
const utf8::Text& kMuddyStr = akStringImp[2];
const utf8::Text& kLavaStr = akStringImp[3];
const utf8::Text& kEraserStr = akStringImp[4];
}

namespace SToolsRoadsMenuText {
namespace {
utf8::Text akStringImp[kNumStrings];
}
const utf8::Text& kDirtStr = akStringImp[0];
const utf8::Text& kGravelStr = akStringImp[1];
const utf8::Text& kCobblestoneStr = akStringImp[2];
const utf8::Text& kEraserStr = akStringImp[3];
}

namespace SToolsEraseMenuText {
namespace {
utf8::Text akStringImp[kNumStrings];
}
const utf8::Text& k1x1Str = akStringImp[0];
const utf8::Text& k2x2Str = akStringImp[1];
const utf8::Text& k4x4Str = akStringImp[2];
const utf8::Text& kFillStr = akStringImp[3];
}

namespace SToolsObjectsMenuText {
namespace {
utf8::Text akStringImp[kNumStrings];
}
const utf8::Text& kDirtObjectsStr = akStringImp[0];
const utf8::Text& kSandObjectsStr = akStringImp[1];
const utf8::Text& kGrassObjectsStr = akStringImp[2];
const utf8::Text& kSnowObjectsStr = akStringImp[3];
const utf8::Text& kSwampObjectsStr = akStringImp[4];
const utf8::Text& kRoughObjectsStr = akStringImp[5];
const utf8::Text& kSubterraneanObjectsStr = akStringImp[6];
const utf8::Text& kLavaObjectsStr = akStringImp[7];
const utf8::Text& kWaterObjectsStr = akStringImp[8];
const utf8::Text& kAllTerrainObjectsStr = akStringImp[9];
const utf8::Text& kTownsStr = akStringImp[10];
const utf8::Text& kMonstersStr = akStringImp[11];
const utf8::Text& kHeroesStr = akStringImp[12];
const utf8::Text& kArtifactsStr = akStringImp[13];
const utf8::Text& kTreasuresStr = akStringImp[14];
}

namespace SPlayerMenuText {
namespace {
utf8::Text akStringImp[kNumStrings];
}
const utf8::Text& kNoneStr = akStringImp[0];
const utf8::Text& kPlayer1FmtStr = akStringImp[1];
const utf8::Text& kPlayer2FmtStr = akStringImp[2];
const utf8::Text& kPlayer3FmtStr = akStringImp[3];
const utf8::Text& kPlayer4FmtStr = akStringImp[4];
const utf8::Text& kPlayer5FmtStr = akStringImp[5];
const utf8::Text& kPlayer6FmtStr = akStringImp[6];
const utf8::Text& kPlayer7FmtStr = akStringImp[7];
const utf8::Text& kPlayer8FmtStr = akStringImp[8];
}

namespace SHelpMenuText {
namespace {
utf8::Text akStringImp[kNumStrings];
}
const utf8::Text& kHelpTopicsStr = akStringImp[0];
const utf8::Text& kAboutMapEditorStr = akStringImp[1];
}

namespace SContextMenuText {
namespace {
utf8::Text akStringImp[kNumStrings];
}
const utf8::Text& kWhatsThisStr = akStringImp[0];
const utf8::Text& kUndoStr = akStringImp[1];
const utf8::Text& kRedoStr = akStringImp[2];
const utf8::Text& kCutStr = akStringImp[3];
const utf8::Text& kCopyStr = akStringImp[4];
const utf8::Text& kPasteStr = akStringImp[5];
const utf8::Text& kDeleteStr = akStringImp[6];
const utf8::Text& kFindStr = akStringImp[7];
const utf8::Text& kFindNextStr = akStringImp[8];
const utf8::Text& kFindPrevStr = akStringImp[9];
const utf8::Text& kPropertiesStr = akStringImp[10];
const utf8::Text& kPlaceObstaclesStr = akStringImp[11];
}

namespace SToolsObstaclesMenuText {
namespace {
utf8::Text akStringImp[kNumStrings];
}
const utf8::Text& k1x1SolidBrushStr = akStringImp[0];
const utf8::Text& k2x2SolidBrushStr = akStringImp[1];
const utf8::Text& k4x4SolidBrushStr = akStringImp[2];
const utf8::Text& kSolidAreaBrushStr = akStringImp[3];
const utf8::Text& k1x1FuzzyBrushStr = akStringImp[4];
const utf8::Text& k2x2FuzzyBrushStr = akStringImp[5];
const utf8::Text& k4x4FuzzyBrushStr = akStringImp[6];
const utf8::Text& kFuzzyAreaBrushStr = akStringImp[7];
const utf8::Text& k1x1SolidEraserStr = akStringImp[8];
const utf8::Text& k2x2SolidEraserStr = akStringImp[9];
const utf8::Text& k4x4SolidEraserStr = akStringImp[10];
const utf8::Text& kSolidAreaEraserStr = akStringImp[11];
const utf8::Text& k1x1FuzzyEraserStr = akStringImp[12];
const utf8::Text& k2x2FuzzyEraserStr = akStringImp[13];
const utf8::Text& k4x4FuzzyEraserStr = akStringImp[14];
const utf8::Text& kFuzzyAreaEraserStr = akStringImp[15];
const utf8::Text& kPlaceObstaclesStr = akStringImp[16];
}

void SText::initialize()
{
    TResourcePtr<TTextResource> text(ResourceManager::GetText("editor.txt"));
    if (!text.get())
        throw TRuntimeError();

    i32 row = 2;
    text->readGroup(row, akGeneralStringImp);
    text->readGroup(row, SAbandonedMinePropsDlgText::akStringImp);
    text->readGroup(row, SArmyDlgText::akStringImp);
    text->readGroup(row, SGarrisonPropertiesDlgText::akStringImp);
    text->readGroup(row, SArtifactPropsGeneralPageText::akStringImp);
    text->readGroup(row, SBlackBoxPropsGeneralPageText::akStringImp);
    text->readGroup(row, SEventPropsGeneralPageText::akStringImp);
    text->readGroup(row, SBlackBoxPropsContentsPageText::akStringImp);
    text->readGroup(row, SResourceQuantitiesDlgText::akStringImp);
    text->readGroup(row, SEditSecondarySkillDlgText::akStringImp);
    text->readGroup(row, SEditCreatureStackDlgText::akStringImp);
    text->readGroup(row, SEditTimedEventGeneralPageText::akStringImp);
    text->readGroup(row, SEditTownEventBuildingsPageText::akStringImp);
    text->readGroup(row, SEditTownEventCreaturesPageText::akStringImp);
    text->readGroup(row, SEditArtifactDlgText::akStringImp);
    text->readGroup(row, SEditRumorDlgText::akStringImp);
    text->readGroup(row, SFindDlgText::akStringImp);
    text->readGroup(row, SFlaggablePropsDlgText::akStringImp);
    text->readGroup(row, SHeroPropsGeneralPageText::akStringImp);
    text->readGroup(row, SHeroPropsCreaturesPageText::akStringImp);
    text->readGroup(row, SHeroPropsSecSkillsPageText::akStringImp);
    text->readGroup(row, SHeroPropsArtifactsPageText::akStringImp);
    text->readGroup(row, SMapSpecsGeneralPageText::akStringImp);
    text->readGroup(row, SMapSpecsPlayerSpecsPageText::akStringImp);
    text->readGroup(row, SMapSpecsTeamsPageText::akStringImp);
    text->readGroup(row, SMapSpecsRumorsPageText::akStringImp);
    text->readGroup(row, SMapSpecsTimedEventsPageText::akStringImp);
    text->readGroup(row, SMapSpecsVictoryCondPageText::akStringImp);
    text->readGroup(row, SMapSpecsLossCondPageText::akStringImp);
    text->readGroup(row, SMonsterPropsGeneralPageText::akStringImp);
    text->readGroup(row, SMonsterPropsTreasurePageText::akStringImp);
    text->readGroup(row, SNewMapDlgText::akStringImp);
    text->readGroup(row, SOptionsDlgText::akStringImp);
    text->readGroup(row, SResourcePropsGeneralPageText::akStringImp);
    text->readGroup(row, SScholarPropsDlgText::akStringImp);
    text->readGroup(row, SSeersHutPropsDlgText::akStringImp);
    text->readGroup(row, SShrinePropsDlgText::akStringImp);
    text->readGroup(row, SSignPropsDlgText::akStringImp);
    text->readGroup(row, STownPropsGeneralPageText::akStringImp);
    text->readGroup(row, STownPropsGarrisonPageText::akStringImp);
    text->readGroup(row, STownPropsBuildingsPageText::akStringImp);
    text->readGroup(row, STownPropsSpellsPageText::akStringImp);
    text->readGroup(row, STownPropsTimedEventsPageText::akStringImp);
    text->readGroup(row, SEditQuestDlgText::akStringImp);
    text->readGroup(row, SEditRewardDlgText::akStringImp);
    text->readGroup(row, SHeroPlaceholderPropsDlgText::akStringImp);
    text->readGroup(row, SHeroPropsBiographyPageText::akStringImp);
    text->readGroup(row, SMapSpecsArtifactsPageText::akStringImp);
    text->readGroup(row, SMapSpecsAvailableHeroesPageText::akStringImp);
    text->readGroup(row, SRandomGeneratorPropsDlgText::akStringImp);
    text->readGroup(row, SWitchHutPropsDlgText::akStringImp);
    text->readGroup(row, SHeroPropsPriSkillsPageText::akStringImp);
    text->readGroup(row, SHeroPropsSpellsPageText::akStringImp);
    text->readGroup(row, SHeroPrototypePropsArtifactsPageText::akStringImp);
    text->readGroup(row, SHeroPrototypePropsBiographyPageText::akStringImp);
    text->readGroup(row, SHeroPrototypePropsGeneralPageText::akStringImp);
    text->readGroup(row, SHeroPrototypePropsPriSkillsPageText::akStringImp);
    text->readGroup(row, SHeroPrototypePropsSecSkillsPageText::akStringImp);
    text->readGroup(row, SHeroPrototypePropsSheetText::akStringImp);
    text->readGroup(row, SHeroPrototypePropsSpellsPageText::akStringImp);
    text->readGroup(row, SPrimarySkillsDlgText::akStringImp);
    text->readGroup(row, SSpellsDlgText::akStringImp);
    text->readGroup(row, SMapSpecsSecSkillsPageText::akStringImp);
    text->readGroup(row, SMapSpecsSpellsPageText::akStringImp);
    text->readGroup(row, SMainMenuText::akStringImp);
    text->readGroup(row, SFileMenuText::akStringImp);
    text->readGroup(row, SEditMenuText::akStringImp);
    text->readGroup(row, SViewMenuText::akStringImp);
    text->readGroup(row, SToolsMenuText::akStringImp);
    text->readGroup(row, SToolsTerrainMenuText::akStringImp);
    text->readGroup(row, SToolsRiversMenuText::akStringImp);
    text->readGroup(row, SToolsRoadsMenuText::akStringImp);
    text->readGroup(row, SToolsEraseMenuText::akStringImp);
    text->readGroup(row, SToolsObjectsMenuText::akStringImp);
    text->readGroup(row, SPlayerMenuText::akStringImp);
    text->readGroup(row, SHelpMenuText::akStringImp);
    text->readGroup(row, SContextMenuText::akStringImp);
    text->readGroup(row, SToolsObstaclesMenuText::akStringImp);
}
