// CampaignEditorText.h - the campaign editor's text strings
// (CampaignEditorText.cpp). The loader reads CmpEditr.txt once: the general
// strings, then one group per dialog, page and menu, each after its heading
// line. Every string is exported as a reference to its loaded pointer, as the
// map editor's text is (MapEditorText.h); each reference's dynamic
// initializer (0x416f20..0x418180) stores the address of its group's array
// element, which gives every group's members in index order. The names are
// read from the texts and headings: no symbol survives. Retail's .bss walk
// of CampaignEditorText.obj (docs/vc6/data-layout.md) orders them by name
// hash: the group namespaces, the map editor's spellings (kAboutBoxCaptionStr,
// kRecentFileStr, the difficulty levels' Tough) and most member names fall
// in it; the rest were respelled to fit (CampaignEditorText.cpp marks them).
#ifndef HOMM3_CAMPAIGN_EDITOR_CAMPAIGNEDITORTEXT_H
#define HOMM3_CAMPAIGN_EDITOR_CAMPAIGNEDITORTEXT_H

enum { kNumGeneralStrings = 50 };
extern const char* const& kAppTitleStr;
extern const char* const& kCopyrightStr;
extern const char* const& kVersionFmtStr;
extern const char* const& kCampaignFileFilterStr;
extern const char* const& kCampaignFileRegNameStr;
extern const char* const& kDisplayBitDepthErrorStr;
extern const char* const& kDebugBuildStr;
extern const char* const& kReleaseBuildStr;
extern const char* const& kOKStr;
extern const char* const& kAboutBoxCaptionStr;
extern const char* const& kPlayerNameFmtStr;
extern const char* const& kRandomTownStr;
extern const char* const& kMapBadFmtStr;
extern const char* const& kScenarioNoHumanPlayerFmtStr;
extern const char* const& kMapInvalidVersionFmtStr;
extern const char* const& kOlderVersionFmtStr;
extern const char* const& kInvalidCampaignVersionFmtStr;
extern const char* const& kInvalidCampaignFileStr;
extern const char* const& kFileExistsFmtStr;
extern const char* const& kPropertiesStr;
extern const char* const& kMostPowerfulHeroStr;
extern const char* const& kGeneratedHeroStr;
extern const char* const& kAndStr;
extern const char* const& kRandomHeroStr;
extern const char* const& kNoneStr;
extern const char* const& kEasyDifficultyStr;
extern const char* const& kNormalDifficultyStr;
extern const char* const& kToughDifficultyStr;
extern const char* const& kExpertDifficultyStr;
extern const char* const& kImpossibleDifficultyStr;
extern const char* const& kMapFileFilterStr;
extern const char* const& kProloguePageTitleStr;
extern const char* const& kWithPrologueStr;
extern const char* const& kEpiloguePageTitleStr;
extern const char* const& kWithEpiloguePresentStr;
extern const char* const& kScenarioPropsSheetCaptionStr;
extern const char* const& kBonusSpellFmtStr;
extern const char* const& kGiveBonusToFormatStr;
extern const char* const& kBuildingBonusFmtStr;
extern const char* const& kRecipientBonusFmtStr;
extern const char* const& kCancelStr;
extern const char* const& kHelpStr;
extern const char* const& kTextFileFilterStr;
extern const char* const& kImportFailFmtStr;
extern const char* const& kTextImportDoneFormatStr;
extern const char* const& kNameStr;
extern const char* const& kDescriptionStr;
extern const char* const& kRightClickTextStr;
extern const char* const& kPrologueStr;
extern const char* const& kEpilogueStr;

namespace SCampaignPropsDlgText {
enum { kNumStrings = 9 };
extern const char* const& kCaptionStr;
extern const char* const& kRegionMapStaticStr;
extern const char* const& kNameStaticStr;
extern const char* const& kDescriptionStaticStr;
extern const char* const& kAllowDifficultyChoiceCheckStr;
extern const char* const& kSoundtrackStaticStr;
extern const char* const& kVersionGroupStr;
extern const char* const& kABVersionButtonStr;
extern const char* const& kSoDVersionButtonStr;
}

namespace SEditCrossoverScenarioOptionDlgText {
enum { kNumStrings = 3 };
extern const char* const& kCaptionStr;
extern const char* const& kScenarioStaticStr;
extern const char* const& kHumanPlayerStaticStr;
}

namespace SAddStartingBonusDlgText {
enum { kNumStrings = 23 };
extern const char* const& kCaptionStr;
extern const char* const& kSelectBonusTypeStaticStr;
extern const char* const& kSpellRadioStr;
extern const char* const& kCreatureRadioStr;
extern const char* const& kBuildingRadioStr;
extern const char* const& kArtifactRadioStr;
extern const char* const& kSpellScrollRadioStr;
extern const char* const& kPriSkillRadioStr;
extern const char* const& kSecSkillRadioStr;
extern const char* const& kResourceRadioStr;
extern const char* const& kRecipientHeroStaticStr;
extern const char* const& kSelectArtifactsStaticStr;
extern const char* const& kHeroCreaturesStaticStr;
extern const char* const& kNumCreaturesStaticStr;
extern const char* const& kTownBuildingStr;
extern const char* const& kSpellStaticStr;
extern const char* const& kStartingAttackSkillStaticStr;
extern const char* const& kStartingDefenseSkillStaticStr;
extern const char* const& kStartingSpellPowerSkillStr;
extern const char* const& kStartingKnowledgeStaticStr;
extern const char* const& kSecondarySkillStr;
extern const char* const& kSkillMasteryStaticStr;
extern const char* const& kResourceStaticStr;
}

namespace SEditStartingHeroOptionDlgText {
enum { kNumStrings = 3 };
extern const char* const& kCaptionStr;
extern const char* const& kStartingHeroNameStaticStr;
extern const char* const& kHumanPlayerStaticStr;
}

namespace SNewCampaignDlgText {
enum { kNumStrings = 5 };
extern const char* const& kCaptionStr;
extern const char* const& kMapStaticStr;
extern const char* const& kVersionGroupStr;
extern const char* const& kABVersionButtonStr;
extern const char* const& kSoDVersionButtonStr;
}

namespace SScenarioPropsCrossoverPageText {
enum { kNumStrings = 11 };
extern const char* const& kCaptionStr;
extern const char* const& kKeepStaticStr;
extern const char* const& kExperienceCheckStr;
extern const char* const& kPriSkillsCheckStr;
extern const char* const& kSecSkillsCheckStr;
extern const char* const& kSpellsCheckStr;
extern const char* const& kArtifactsCheckStr;
extern const char* const& kCreaturesStaticStr;
extern const char* const& kAllCreaturesButtonStr;
extern const char* const& kNoCreaturesButtonStr;
extern const char* const& kKeepArtifactsStaticStr;
}

namespace SScenarioPropsGeneralPageText {
enum { kNumStrings = 12 };
extern const char* const& kCaptionStr;
extern const char* const& kMapRegionNameStr;
extern const char* const& kRegionFlagColorLabelStr;
extern const char* const& kNameStaticStr;
extern const char* const& kMapFileStaticStr;
extern const char* const& kImportMapFileButtonStr;
extern const char* const& kRefreshMapFileButtonStr;
extern const char* const& kExportMapFileButtonStr;
extern const char* const& kRemoveMapFileButtonStr;
extern const char* const& kDifficultyTextStr;
extern const char* const& kPrereqsStaticStr;
extern const char* const& kRegionTextStaticStr;
}

namespace SScenarioPropsProloguePageText {
enum { kNumStrings = 3 };
extern const char* const& kMoviesStaticStr;
extern const char* const& kSoundtrackStaticStr;
extern const char* const& kMessageStaticStr;
}

namespace SScenarioPropsStartingOptionsPageText {
enum { kNumStrings = 12 };
extern const char* const& kCaptionStr;
extern const char* const& kTypeStaticStr;
extern const char* const& kBonusRadioStr;
extern const char* const& kCrossoverRadioStr;
extern const char* const& kStartingHeroRadioStr;
extern const char* const& kHumanPlayerStaticStr;
extern const char* const& kBonusOptionsStaticStr;
extern const char* const& kAddButtonStr;
extern const char* const& kEditButtonStr;
extern const char* const& kRemoveButtonStr;
extern const char* const& kSourceScenarioStr;
extern const char* const& kHeroColumnStr;
}

namespace SMainMenuText {
enum { kNumStrings = 3 };
extern const char* const& kFileStr;
extern const char* const& kEditStr;
extern const char* const& kHelpStr;
}

namespace SFileMenuText {
enum { kNumStrings = 10 };
extern const char* const& kNewStr;
extern const char* const& kOpenStr;
extern const char* const& kSaveStr;
extern const char* const& kSaveAsStr;
extern const char* const& kExportTextStr;
extern const char* const& kImportTextStr;
extern const char* const& kRefreshMapsStr;
extern const char* const& kExportScenarioMapsStr;
extern const char* const& kRecentFileStr;
extern const char* const& kExitStr;
}

namespace SEditMenuText {
enum { kNumStrings = 2 };
extern const char* const& kCampaignPropertiesStr;
extern const char* const& kScenarioPropertiesStr;
}

namespace SHelpMenuText {
enum { kNumStrings = 2 };
extern const char* const& kHelpTopicsStr;
extern const char* const& kAboutCampaignEditorStr;
}

namespace SText {
void initialize();
}

#endif  /* HOMM3_CAMPAIGN_EDITOR_CAMPAIGNEDITORTEXT_H */
