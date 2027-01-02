// CampaignEditorText.cpp - the campaign editor's text strings: CmpEditr.txt's
// general strings, then one group per dialog, page and menu, each after its
// heading line.
#include "CampaignEditor/common.h"

#include "exceptions.h"
#include "resourceptr.h"
#include "resourcemanager.h"
#include "textresource.h"
#include "CampaignEditor/CampaignEditorText.h"

namespace {
utf8::Text akGeneralStringImp[kNumGeneralStrings];
}

const utf8::Text& kAppTitleStr = akGeneralStringImp[0];
const utf8::Text& kCopyrightStr = akGeneralStringImp[1];
const utf8::Text& kVersionFmtStr = akGeneralStringImp[2];
const utf8::Text& kCampaignFileFilterStr = akGeneralStringImp[3];
const utf8::Text& kCampaignFileRegNameStr = akGeneralStringImp[4];
const utf8::Text& kDisplayBitDepthErrorStr = akGeneralStringImp[5];
const utf8::Text& kDebugBuildStr = akGeneralStringImp[6];
const utf8::Text& kReleaseBuildStr = akGeneralStringImp[7];
const utf8::Text& kOKStr = akGeneralStringImp[8];
const utf8::Text& kAboutBoxCaptionStr = akGeneralStringImp[9];
const utf8::Text& kPlayerNameFmtStr = akGeneralStringImp[10];
const utf8::Text& kRandomTownStr = akGeneralStringImp[11];
const utf8::Text& kMapBadFmtStr = akGeneralStringImp[12];
const utf8::Text& kScenarioNoHumanPlayerFmtStr = akGeneralStringImp[13];
const utf8::Text& kMapInvalidVersionFmtStr = akGeneralStringImp[14];
const utf8::Text& kOlderVersionFmtStr = akGeneralStringImp[15];
const utf8::Text& kInvalidCampaignVersionFmtStr = akGeneralStringImp[16];
const utf8::Text& kInvalidCampaignFileStr = akGeneralStringImp[17];
const utf8::Text& kFileExistsFmtStr = akGeneralStringImp[18];
const utf8::Text& kPropertiesStr = akGeneralStringImp[19];
const utf8::Text& kMostPowerfulHeroStr = akGeneralStringImp[20];
const utf8::Text& kGeneratedHeroStr = akGeneralStringImp[21];
const utf8::Text& kAndStr = akGeneralStringImp[22];
const utf8::Text& kRandomHeroStr = akGeneralStringImp[23];
const utf8::Text& kNoneStr = akGeneralStringImp[24];
// The difficulty levels as the map editor names them (kToughRadioStr).
const utf8::Text& kEasyDifficultyStr = akGeneralStringImp[25];
// The difficulty levels as the map editor names them (kToughRadioStr).
const utf8::Text& kNormalDifficultyStr = akGeneralStringImp[26];
// The difficulty levels as the map editor names them (kToughRadioStr).
const utf8::Text& kToughDifficultyStr = akGeneralStringImp[27];
// The difficulty levels as the map editor names them (kToughRadioStr).
const utf8::Text& kExpertDifficultyStr = akGeneralStringImp[28];
// The difficulty levels as the map editor names them (kToughRadioStr).
const utf8::Text& kImpossibleDifficultyStr = akGeneralStringImp[29];
const utf8::Text& kMapFileFilterStr = akGeneralStringImp[30];
const utf8::Text& kProloguePageTitleStr = akGeneralStringImp[31];
const utf8::Text& kWithPrologueStr = akGeneralStringImp[32];
const utf8::Text& kEpiloguePageTitleStr = akGeneralStringImp[33];
const utf8::Text& kWithEpiloguePresentStr = akGeneralStringImp[34];
const utf8::Text& kScenarioPropsSheetCaptionStr = akGeneralStringImp[35];
const utf8::Text& kBonusSpellFmtStr = akGeneralStringImp[36];
const utf8::Text& kGiveBonusToFormatStr = akGeneralStringImp[37];
const utf8::Text& kBuildingBonusFmtStr = akGeneralStringImp[38];
const utf8::Text& kRecipientBonusFmtStr = akGeneralStringImp[39];
const utf8::Text& kCancelStr = akGeneralStringImp[40];
const utf8::Text& kHelpStr = akGeneralStringImp[41];
const utf8::Text& kTextFileFilterStr = akGeneralStringImp[42];
const utf8::Text& kImportFailFmtStr = akGeneralStringImp[43];
const utf8::Text& kTextImportDoneFormatStr = akGeneralStringImp[44];
const utf8::Text& kNameStr = akGeneralStringImp[45];
const utf8::Text& kDescriptionStr = akGeneralStringImp[46];
const utf8::Text& kRightClickTextStr = akGeneralStringImp[47];
const utf8::Text& kPrologueStr = akGeneralStringImp[48];
const utf8::Text& kEpilogueStr = akGeneralStringImp[49];

namespace SCampaignPropsDlgText {
namespace {
utf8::Text akStringImp[kNumStrings];
}
const utf8::Text& kCaptionStr = akStringImp[0];
const utf8::Text& kRegionMapStaticStr = akStringImp[1];
const utf8::Text& kNameStaticStr = akStringImp[2];
const utf8::Text& kDescriptionStaticStr = akStringImp[3];
const utf8::Text& kAllowDifficultyChoiceCheckStr = akStringImp[4];
const utf8::Text& kSoundtrackStaticStr = akStringImp[5];
const utf8::Text& kVersionGroupStr = akStringImp[6];
const utf8::Text& kABVersionButtonStr = akStringImp[7];
const utf8::Text& kSoDVersionButtonStr = akStringImp[8];
}

namespace SEditCrossoverScenarioOptionDlgText {
namespace {
utf8::Text akStringImp[kNumStrings];
}
const utf8::Text& kCaptionStr = akStringImp[0];
const utf8::Text& kScenarioStaticStr = akStringImp[1];
const utf8::Text& kHumanPlayerStaticStr = akStringImp[2];
}

namespace SAddStartingBonusDlgText {
namespace {
utf8::Text akStringImp[kNumStrings];
}
const utf8::Text& kCaptionStr = akStringImp[0];
const utf8::Text& kSelectBonusTypeStaticStr = akStringImp[1];
const utf8::Text& kSpellRadioStr = akStringImp[2];
const utf8::Text& kCreatureRadioStr = akStringImp[3];
const utf8::Text& kBuildingRadioStr = akStringImp[4];
const utf8::Text& kArtifactRadioStr = akStringImp[5];
const utf8::Text& kSpellScrollRadioStr = akStringImp[6];
const utf8::Text& kPriSkillRadioStr = akStringImp[7];
const utf8::Text& kSecSkillRadioStr = akStringImp[8];
const utf8::Text& kResourceRadioStr = akStringImp[9];
const utf8::Text& kRecipientHeroStaticStr = akStringImp[10];
const utf8::Text& kSelectArtifactsStaticStr = akStringImp[11];
const utf8::Text& kHeroCreaturesStaticStr = akStringImp[12];
const utf8::Text& kNumCreaturesStaticStr = akStringImp[13];
const utf8::Text& kTownBuildingStr = akStringImp[14];
const utf8::Text& kSpellStaticStr = akStringImp[15];
const utf8::Text& kStartingAttackSkillStaticStr = akStringImp[16];
const utf8::Text& kStartingDefenseSkillStaticStr = akStringImp[17];
const utf8::Text& kStartingSpellPowerSkillStr = akStringImp[18];
const utf8::Text& kStartingKnowledgeStaticStr = akStringImp[19];
const utf8::Text& kSecondarySkillStr = akStringImp[20];
const utf8::Text& kSkillMasteryStaticStr = akStringImp[21];
const utf8::Text& kResourceStaticStr = akStringImp[22];
}

namespace SEditStartingHeroOptionDlgText {
namespace {
utf8::Text akStringImp[kNumStrings];
}
const utf8::Text& kCaptionStr = akStringImp[0];
const utf8::Text& kStartingHeroNameStaticStr = akStringImp[1];
const utf8::Text& kHumanPlayerStaticStr = akStringImp[2];
}

namespace SNewCampaignDlgText {
namespace {
utf8::Text akStringImp[kNumStrings];
}
const utf8::Text& kCaptionStr = akStringImp[0];
const utf8::Text& kMapStaticStr = akStringImp[1];
const utf8::Text& kVersionGroupStr = akStringImp[2];
const utf8::Text& kABVersionButtonStr = akStringImp[3];
const utf8::Text& kSoDVersionButtonStr = akStringImp[4];
}

namespace SScenarioPropsCrossoverPageText {
namespace {
utf8::Text akStringImp[kNumStrings];
}
const utf8::Text& kCaptionStr = akStringImp[0];
const utf8::Text& kKeepStaticStr = akStringImp[1];
const utf8::Text& kExperienceCheckStr = akStringImp[2];
const utf8::Text& kPriSkillsCheckStr = akStringImp[3];
const utf8::Text& kSecSkillsCheckStr = akStringImp[4];
const utf8::Text& kSpellsCheckStr = akStringImp[5];
const utf8::Text& kArtifactsCheckStr = akStringImp[6];
const utf8::Text& kCreaturesStaticStr = akStringImp[7];
const utf8::Text& kAllCreaturesButtonStr = akStringImp[8];
const utf8::Text& kNoCreaturesButtonStr = akStringImp[9];
const utf8::Text& kKeepArtifactsStaticStr = akStringImp[10];
}

namespace SScenarioPropsGeneralPageText {
namespace {
utf8::Text akStringImp[kNumStrings];
}
const utf8::Text& kCaptionStr = akStringImp[0];
const utf8::Text& kMapRegionNameStr = akStringImp[1];
const utf8::Text& kRegionFlagColorLabelStr = akStringImp[2];
const utf8::Text& kNameStaticStr = akStringImp[3];
const utf8::Text& kMapFileStaticStr = akStringImp[4];
const utf8::Text& kImportMapFileButtonStr = akStringImp[5];
const utf8::Text& kRefreshMapFileButtonStr = akStringImp[6];
const utf8::Text& kExportMapFileButtonStr = akStringImp[7];
const utf8::Text& kRemoveMapFileButtonStr = akStringImp[8];
const utf8::Text& kDifficultyTextStr = akStringImp[9];
const utf8::Text& kPrereqsStaticStr = akStringImp[10];
const utf8::Text& kRegionTextStaticStr = akStringImp[11];
}

namespace SScenarioPropsProloguePageText {
namespace {
utf8::Text akStringImp[kNumStrings];
}
const utf8::Text& kMoviesStaticStr = akStringImp[0];
const utf8::Text& kSoundtrackStaticStr = akStringImp[1];
const utf8::Text& kMessageStaticStr = akStringImp[2];
}

namespace SScenarioPropsStartingOptionsPageText {
namespace {
utf8::Text akStringImp[kNumStrings];
}
const utf8::Text& kCaptionStr = akStringImp[0];
const utf8::Text& kTypeStaticStr = akStringImp[1];
const utf8::Text& kBonusRadioStr = akStringImp[2];
const utf8::Text& kCrossoverRadioStr = akStringImp[3];
const utf8::Text& kStartingHeroRadioStr = akStringImp[4];
const utf8::Text& kHumanPlayerStaticStr = akStringImp[5];
const utf8::Text& kBonusOptionsStaticStr = akStringImp[6];
const utf8::Text& kAddButtonStr = akStringImp[7];
const utf8::Text& kEditButtonStr = akStringImp[8];
const utf8::Text& kRemoveButtonStr = akStringImp[9];
const utf8::Text& kSourceScenarioStr = akStringImp[10];
const utf8::Text& kHeroColumnStr = akStringImp[11];
}

namespace SMainMenuText {
namespace {
utf8::Text akStringImp[kNumStrings];
}
const utf8::Text& kFileStr = akStringImp[0];
const utf8::Text& kEditStr = akStringImp[1];
const utf8::Text& kHelpStr = akStringImp[2];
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
const utf8::Text& kRefreshMapsStr = akStringImp[6];
const utf8::Text& kExportScenarioMapsStr = akStringImp[7];
const utf8::Text& kRecentFileStr = akStringImp[8];
const utf8::Text& kExitStr = akStringImp[9];
}

namespace SEditMenuText {
namespace {
utf8::Text akStringImp[kNumStrings];
}
const utf8::Text& kCampaignPropertiesStr = akStringImp[0];
const utf8::Text& kScenarioPropertiesStr = akStringImp[1];
}

namespace SHelpMenuText {
namespace {
utf8::Text akStringImp[kNumStrings];
}
const utf8::Text& kHelpTopicsStr = akStringImp[0];
// After the map editor's kAboutMapEditorStr.
const utf8::Text& kAboutCampaignEditorStr = akStringImp[1];
}

void SText::initialize()
{
    TResourcePtr<TTextResource> text(ResourceManager::GetText("CmpEditr.txt"));
    if (!text.get())
        throw TRuntimeError();

    i32 row = 2;
    text->readGroup(row, akGeneralStringImp);
    text->readGroup(row, SCampaignPropsDlgText::akStringImp);
    text->readGroup(row, SEditCrossoverScenarioOptionDlgText::akStringImp);
    text->readGroup(row, SAddStartingBonusDlgText::akStringImp);
    text->readGroup(row, SEditStartingHeroOptionDlgText::akStringImp);
    text->readGroup(row, SNewCampaignDlgText::akStringImp);
    text->readGroup(row, SScenarioPropsCrossoverPageText::akStringImp);
    text->readGroup(row, SScenarioPropsGeneralPageText::akStringImp);
    text->readGroup(row, SScenarioPropsProloguePageText::akStringImp);
    text->readGroup(row, SScenarioPropsStartingOptionsPageText::akStringImp);
    text->readGroup(row, SMainMenuText::akStringImp);
    text->readGroup(row, SFileMenuText::akStringImp);
    text->readGroup(row, SEditMenuText::akStringImp);
    text->readGroup(row, SHelpMenuText::akStringImp);
}
