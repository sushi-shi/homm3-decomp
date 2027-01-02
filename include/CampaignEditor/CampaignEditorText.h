// Each entry refers to its slot in the text table loaded from CmpEditr.txt.
#ifndef HOMM3_CAMPAIGN_EDITOR_CAMPAIGNEDITORTEXT_H
#define HOMM3_CAMPAIGN_EDITOR_CAMPAIGNEDITORTEXT_H

#include "Platform/Utf8.h"

enum { kNumGeneralStrings = 50 };
extern const utf8::Text& kAppTitleStr;
extern const utf8::Text& kCopyrightStr;
extern const utf8::Text& kVersionFmtStr;
extern const utf8::Text& kCampaignFileFilterStr;
extern const utf8::Text& kCampaignFileRegNameStr;
extern const utf8::Text& kDisplayBitDepthErrorStr;
extern const utf8::Text& kDebugBuildStr;
extern const utf8::Text& kReleaseBuildStr;
extern const utf8::Text& kOKStr;
extern const utf8::Text& kAboutBoxCaptionStr;
extern const utf8::Text& kPlayerNameFmtStr;
extern const utf8::Text& kRandomTownStr;
extern const utf8::Text& kMapBadFmtStr;
extern const utf8::Text& kScenarioNoHumanPlayerFmtStr;
extern const utf8::Text& kMapInvalidVersionFmtStr;
extern const utf8::Text& kOlderVersionFmtStr;
extern const utf8::Text& kInvalidCampaignVersionFmtStr;
extern const utf8::Text& kInvalidCampaignFileStr;
extern const utf8::Text& kFileExistsFmtStr;
extern const utf8::Text& kPropertiesStr;
extern const utf8::Text& kMostPowerfulHeroStr;
extern const utf8::Text& kGeneratedHeroStr;
extern const utf8::Text& kAndStr;
extern const utf8::Text& kRandomHeroStr;
extern const utf8::Text& kNoneStr;
extern const utf8::Text& kEasyDifficultyStr;
extern const utf8::Text& kNormalDifficultyStr;
extern const utf8::Text& kToughDifficultyStr;
extern const utf8::Text& kExpertDifficultyStr;
extern const utf8::Text& kImpossibleDifficultyStr;
extern const utf8::Text& kMapFileFilterStr;
extern const utf8::Text& kProloguePageTitleStr;
extern const utf8::Text& kWithPrologueStr;
extern const utf8::Text& kEpiloguePageTitleStr;
extern const utf8::Text& kWithEpiloguePresentStr;
extern const utf8::Text& kScenarioPropsSheetCaptionStr;
extern const utf8::Text& kBonusSpellFmtStr;
extern const utf8::Text& kGiveBonusToFormatStr;
extern const utf8::Text& kBuildingBonusFmtStr;
extern const utf8::Text& kRecipientBonusFmtStr;
extern const utf8::Text& kCancelStr;
extern const utf8::Text& kHelpStr;
extern const utf8::Text& kTextFileFilterStr;
extern const utf8::Text& kImportFailFmtStr;
extern const utf8::Text& kTextImportDoneFormatStr;
extern const utf8::Text& kNameStr;
extern const utf8::Text& kDescriptionStr;
extern const utf8::Text& kRightClickTextStr;
extern const utf8::Text& kPrologueStr;
extern const utf8::Text& kEpilogueStr;

namespace SCampaignPropsDlgText {
enum { kNumStrings = 9 };
extern const utf8::Text& kCaptionStr;
extern const utf8::Text& kRegionMapStaticStr;
extern const utf8::Text& kNameStaticStr;
extern const utf8::Text& kDescriptionStaticStr;
extern const utf8::Text& kAllowDifficultyChoiceCheckStr;
extern const utf8::Text& kSoundtrackStaticStr;
extern const utf8::Text& kVersionGroupStr;
extern const utf8::Text& kABVersionButtonStr;
extern const utf8::Text& kSoDVersionButtonStr;
}

namespace SEditCrossoverScenarioOptionDlgText {
enum { kNumStrings = 3 };
extern const utf8::Text& kCaptionStr;
extern const utf8::Text& kScenarioStaticStr;
extern const utf8::Text& kHumanPlayerStaticStr;
}

namespace SAddStartingBonusDlgText {
enum { kNumStrings = 23 };
extern const utf8::Text& kCaptionStr;
extern const utf8::Text& kSelectBonusTypeStaticStr;
extern const utf8::Text& kSpellRadioStr;
extern const utf8::Text& kCreatureRadioStr;
extern const utf8::Text& kBuildingRadioStr;
extern const utf8::Text& kArtifactRadioStr;
extern const utf8::Text& kSpellScrollRadioStr;
extern const utf8::Text& kPriSkillRadioStr;
extern const utf8::Text& kSecSkillRadioStr;
extern const utf8::Text& kResourceRadioStr;
extern const utf8::Text& kRecipientHeroStaticStr;
extern const utf8::Text& kSelectArtifactsStaticStr;
extern const utf8::Text& kHeroCreaturesStaticStr;
extern const utf8::Text& kNumCreaturesStaticStr;
extern const utf8::Text& kTownBuildingStr;
extern const utf8::Text& kSpellStaticStr;
extern const utf8::Text& kStartingAttackSkillStaticStr;
extern const utf8::Text& kStartingDefenseSkillStaticStr;
extern const utf8::Text& kStartingSpellPowerSkillStr;
extern const utf8::Text& kStartingKnowledgeStaticStr;
extern const utf8::Text& kSecondarySkillStr;
extern const utf8::Text& kSkillMasteryStaticStr;
extern const utf8::Text& kResourceStaticStr;
}

namespace SEditStartingHeroOptionDlgText {
enum { kNumStrings = 3 };
extern const utf8::Text& kCaptionStr;
extern const utf8::Text& kStartingHeroNameStaticStr;
extern const utf8::Text& kHumanPlayerStaticStr;
}

namespace SNewCampaignDlgText {
enum { kNumStrings = 5 };
extern const utf8::Text& kCaptionStr;
extern const utf8::Text& kMapStaticStr;
extern const utf8::Text& kVersionGroupStr;
extern const utf8::Text& kABVersionButtonStr;
extern const utf8::Text& kSoDVersionButtonStr;
}

namespace SScenarioPropsCrossoverPageText {
enum { kNumStrings = 11 };
extern const utf8::Text& kCaptionStr;
extern const utf8::Text& kKeepStaticStr;
extern const utf8::Text& kExperienceCheckStr;
extern const utf8::Text& kPriSkillsCheckStr;
extern const utf8::Text& kSecSkillsCheckStr;
extern const utf8::Text& kSpellsCheckStr;
extern const utf8::Text& kArtifactsCheckStr;
extern const utf8::Text& kCreaturesStaticStr;
extern const utf8::Text& kAllCreaturesButtonStr;
extern const utf8::Text& kNoCreaturesButtonStr;
extern const utf8::Text& kKeepArtifactsStaticStr;
}

namespace SScenarioPropsGeneralPageText {
enum { kNumStrings = 12 };
extern const utf8::Text& kCaptionStr;
extern const utf8::Text& kMapRegionNameStr;
extern const utf8::Text& kRegionFlagColorLabelStr;
extern const utf8::Text& kNameStaticStr;
extern const utf8::Text& kMapFileStaticStr;
extern const utf8::Text& kImportMapFileButtonStr;
extern const utf8::Text& kRefreshMapFileButtonStr;
extern const utf8::Text& kExportMapFileButtonStr;
extern const utf8::Text& kRemoveMapFileButtonStr;
extern const utf8::Text& kDifficultyTextStr;
extern const utf8::Text& kPrereqsStaticStr;
extern const utf8::Text& kRegionTextStaticStr;
}

namespace SScenarioPropsProloguePageText {
enum { kNumStrings = 3 };
extern const utf8::Text& kMoviesStaticStr;
extern const utf8::Text& kSoundtrackStaticStr;
extern const utf8::Text& kMessageStaticStr;
}

namespace SScenarioPropsStartingOptionsPageText {
enum { kNumStrings = 12 };
extern const utf8::Text& kCaptionStr;
extern const utf8::Text& kTypeStaticStr;
extern const utf8::Text& kBonusRadioStr;
extern const utf8::Text& kCrossoverRadioStr;
extern const utf8::Text& kStartingHeroRadioStr;
extern const utf8::Text& kHumanPlayerStaticStr;
extern const utf8::Text& kBonusOptionsStaticStr;
extern const utf8::Text& kAddButtonStr;
extern const utf8::Text& kEditButtonStr;
extern const utf8::Text& kRemoveButtonStr;
extern const utf8::Text& kSourceScenarioStr;
extern const utf8::Text& kHeroColumnStr;
}

namespace SMainMenuText {
enum { kNumStrings = 3 };
extern const utf8::Text& kFileStr;
extern const utf8::Text& kEditStr;
extern const utf8::Text& kHelpStr;
}

namespace SFileMenuText {
enum { kNumStrings = 10 };
extern const utf8::Text& kNewStr;
extern const utf8::Text& kOpenStr;
extern const utf8::Text& kSaveStr;
extern const utf8::Text& kSaveAsStr;
extern const utf8::Text& kExportTextStr;
extern const utf8::Text& kImportTextStr;
extern const utf8::Text& kRefreshMapsStr;
extern const utf8::Text& kExportScenarioMapsStr;
extern const utf8::Text& kRecentFileStr;
extern const utf8::Text& kExitStr;
}

namespace SEditMenuText {
enum { kNumStrings = 2 };
extern const utf8::Text& kCampaignPropertiesStr;
extern const utf8::Text& kScenarioPropertiesStr;
}

namespace SHelpMenuText {
enum { kNumStrings = 2 };
extern const utf8::Text& kHelpTopicsStr;
extern const utf8::Text& kAboutCampaignEditorStr;
}

namespace SText {
void initialize();
}

#endif
