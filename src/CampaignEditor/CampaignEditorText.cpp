// CampaignEditorText.cpp - the campaign editor's text strings: CmpEditr.txt's
// general strings, then one group per dialog, page and menu, each after its
// heading line. SText::initialize copies every group into a buffer of its
// own once, spelling each ellipsis character out as three periods, and
// points the group's strings into it.
// No stdafx.h: the text reads no MFC. Retail compiled this file without the
// precompiled header, and its two SText::initialize guards fit $S459 and
// $S468 (both placed in .bss); MFC's headers would put 198 more compiler
// names ahead of them.
#include "CampaignEditor/common.h"

#include <string.h>

#include "va.h"
#include "exceptions.h"
#include "autoarrayptr.h"
#include "resourceptr.h"
#include "resourcemanager.h"
#include "textresource.h"
#include "CampaignEditor/CampaignEditorText.h"

namespace {

// The length of a text once each ellipsis is spelled out.
VA(0x00416ea0, 0x3e)
int getTextLength(const char* pText)
{
    int length = strcspn(pText, "\x85");
    const char* p = pText + length;
    while (*p != '\0') {
        p++;
        int span = strcspn(p, "\x85");
        p += span;
        length += span + 3;
    }
    return length;
}

// Copies a text, spelling each ellipsis out as three periods.
VA(0x00416ee0, 0x2f)
void copyText(char* pDest, const char* pSource)
{
    for (; *pSource != '\0'; pSource++) {
        if (*pSource == '\x85') {
            *pDest++ = '.';
            *pDest++ = '.';
            *pDest = '.';
        } else {
            *pDest = *pSource;
        }
        pDest++;
    }
    *pDest = '\0';
}

DATA(0x004c71f0) const char* akGeneralStringImp[kNumGeneralStrings];

}

VA_COMPGEN(0x00416f20, 0xb, STATIC_CTOR, kAppTitleStr)
DATA(0x004c70fc) const char* const& kAppTitleStr = akGeneralStringImp[0];
VA_COMPGEN(0x00416f40, 0xb, STATIC_CTOR, kCopyrightStr)
DATA(0x004c6f68) const char* const& kCopyrightStr = akGeneralStringImp[1];
VA_COMPGEN(0x00416f60, 0xb, STATIC_CTOR, kVersionFmtStr)
DATA(0x004c7048) const char* const& kVersionFmtStr = akGeneralStringImp[2];
VA_COMPGEN(0x00416f80, 0xb, STATIC_CTOR, kCampaignFileFilterStr)
DATA(0x004c7054) const char* const& kCampaignFileFilterStr = akGeneralStringImp[3];
VA_COMPGEN(0x00416fa0, 0xb, STATIC_CTOR, kCampaignFileRegNameStr)
DATA(0x004c72d8) const char* const& kCampaignFileRegNameStr = akGeneralStringImp[4];
// Name fits retail's .bss order; no native spelling.
VA_COMPGEN(0x00416fc0, 0xb, STATIC_CTOR, kDisplayBitDepthErrorStr)
DATA(0x004c746c) const char* const& kDisplayBitDepthErrorStr = akGeneralStringImp[5];
VA_COMPGEN(0x00416fe0, 0xb, STATIC_CTOR, kDebugBuildStr)
DATA(0x004c7154) const char* const& kDebugBuildStr = akGeneralStringImp[6];
VA_COMPGEN(0x00417000, 0xb, STATIC_CTOR, kReleaseBuildStr)
DATA(0x004c70f8) const char* const& kReleaseBuildStr = akGeneralStringImp[7];
VA_COMPGEN(0x00417020, 0xb, STATIC_CTOR, kOKStr)
DATA(0x004c7060) const char* const& kOKStr = akGeneralStringImp[8];
// The map editor's spelling (kAboutBoxCaptionStr); retail's .bss walk takes it.
VA_COMPGEN(0x00417040, 0xb, STATIC_CTOR, kAboutBoxCaptionStr)
DATA(0x004c7108) const char* const& kAboutBoxCaptionStr = akGeneralStringImp[9];
VA_COMPGEN(0x00417060, 0xb, STATIC_CTOR, kPlayerNameFmtStr)
DATA(0x004c7454) const char* const& kPlayerNameFmtStr = akGeneralStringImp[10];
VA_COMPGEN(0x00417080, 0xb, STATIC_CTOR, kRandomTownStr)
DATA(0x004c7160) const char* const& kRandomTownStr = akGeneralStringImp[11];
// Name fits retail's .bss order; no native spelling.
VA_COMPGEN(0x004170a0, 0xb, STATIC_CTOR, kMapBadFmtStr)
DATA(0x004c7080) const char* const& kMapBadFmtStr = akGeneralStringImp[12];
// Name fits retail's .bss order; no native spelling.
VA_COMPGEN(0x004170c0, 0xb, STATIC_CTOR, kScenarioNoHumanPlayerFmtStr)
DATA(0x004c7458) const char* const& kScenarioNoHumanPlayerFmtStr = akGeneralStringImp[13];
VA_COMPGEN(0x004170e0, 0xb, STATIC_CTOR, kMapInvalidVersionFmtStr)
DATA(0x004c7088) const char* const& kMapInvalidVersionFmtStr = akGeneralStringImp[14];
// Name fits retail's .bss order; no native spelling.
VA_COMPGEN(0x00417100, 0xb, STATIC_CTOR, kOlderVersionFmtStr)
DATA(0x004c7028) const char* const& kOlderVersionFmtStr = akGeneralStringImp[15];
VA_COMPGEN(0x00417120, 0xb, STATIC_CTOR, kInvalidCampaignVersionFmtStr)
DATA(0x004c7050) const char* const& kInvalidCampaignVersionFmtStr = akGeneralStringImp[16];
VA_COMPGEN(0x00417140, 0xb, STATIC_CTOR, kInvalidCampaignFileStr)
DATA(0x004c732c) const char* const& kInvalidCampaignFileStr = akGeneralStringImp[17];
VA_COMPGEN(0x00417160, 0xb, STATIC_CTOR, kFileExistsFmtStr)
DATA(0x004c710c) const char* const& kFileExistsFmtStr = akGeneralStringImp[18];
VA_COMPGEN(0x00417180, 0xb, STATIC_CTOR, kPropertiesStr)
DATA(0x004c71b8) const char* const& kPropertiesStr = akGeneralStringImp[19];
VA_COMPGEN(0x004171a0, 0xb, STATIC_CTOR, kMostPowerfulHeroStr)
DATA(0x004c7114) const char* const& kMostPowerfulHeroStr = akGeneralStringImp[20];
VA_COMPGEN(0x004171c0, 0xb, STATIC_CTOR, kGeneratedHeroStr)
DATA(0x004c6fbc) const char* const& kGeneratedHeroStr = akGeneralStringImp[21];
VA_COMPGEN(0x004171e0, 0xb, STATIC_CTOR, kAndStr)
DATA(0x004c7390) const char* const& kAndStr = akGeneralStringImp[22];
VA_COMPGEN(0x00417200, 0xb, STATIC_CTOR, kRandomHeroStr)
DATA(0x004c7470) const char* const& kRandomHeroStr = akGeneralStringImp[23];
VA_COMPGEN(0x00417220, 0xb, STATIC_CTOR, kNoneStr)
DATA(0x004c702c) const char* const& kNoneStr = akGeneralStringImp[24];
// The difficulty levels as the map editor names them (kToughRadioStr); retail's .bss walk takes the five.
VA_COMPGEN(0x00417240, 0xb, STATIC_CTOR, kEasyDifficultyStr)
DATA(0x004c7198) const char* const& kEasyDifficultyStr = akGeneralStringImp[25];
// The difficulty levels as the map editor names them (kToughRadioStr); retail's .bss walk takes the five.
VA_COMPGEN(0x00417260, 0xb, STATIC_CTOR, kNormalDifficultyStr)
DATA(0x004c7194) const char* const& kNormalDifficultyStr = akGeneralStringImp[26];
// The difficulty levels as the map editor names them (kToughRadioStr); retail's .bss walk takes the five.
VA_COMPGEN(0x00417280, 0xb, STATIC_CTOR, kToughDifficultyStr)
DATA(0x004c6fcc) const char* const& kToughDifficultyStr = akGeneralStringImp[27];
// The difficulty levels as the map editor names them (kToughRadioStr); retail's .bss walk takes the five.
VA_COMPGEN(0x004172a0, 0xb, STATIC_CTOR, kExpertDifficultyStr)
DATA(0x004c7394) const char* const& kExpertDifficultyStr = akGeneralStringImp[28];
// The difficulty levels as the map editor names them (kToughRadioStr); retail's .bss walk takes the five.
VA_COMPGEN(0x004172c0, 0xb, STATIC_CTOR, kImpossibleDifficultyStr)
DATA(0x004c7084) const char* const& kImpossibleDifficultyStr = akGeneralStringImp[29];
VA_COMPGEN(0x004172e0, 0xb, STATIC_CTOR, kMapFileFilterStr)
DATA(0x004c715c) const char* const& kMapFileFilterStr = akGeneralStringImp[30];
// Name fits retail's .bss order; no native spelling.
VA_COMPGEN(0x00417300, 0xb, STATIC_CTOR, kProloguePageTitleStr)
DATA(0x004c6fc8) const char* const& kProloguePageTitleStr = akGeneralStringImp[31];
// Name fits retail's .bss order; no native spelling.
VA_COMPGEN(0x00417320, 0xb, STATIC_CTOR, kWithPrologueStr)
DATA(0x004c704c) const char* const& kWithPrologueStr = akGeneralStringImp[32];
// Name fits retail's .bss order; no native spelling.
VA_COMPGEN(0x00417340, 0xb, STATIC_CTOR, kEpiloguePageTitleStr)
DATA(0x004c7168) const char* const& kEpiloguePageTitleStr = akGeneralStringImp[33];
// Name fits retail's .bss order; no native spelling.
VA_COMPGEN(0x00417360, 0xb, STATIC_CTOR, kWithEpiloguePresentStr)
DATA(0x004c7164) const char* const& kWithEpiloguePresentStr = akGeneralStringImp[34];
VA_COMPGEN(0x00417380, 0xb, STATIC_CTOR, kScenarioPropsSheetCaptionStr)
DATA(0x004c6f64) const char* const& kScenarioPropsSheetCaptionStr = akGeneralStringImp[35];
// Name fits retail's .bss order; no native spelling.
VA_COMPGEN(0x004173a0, 0xb, STATIC_CTOR, kBonusSpellFmtStr)
DATA(0x004c6f70) const char* const& kBonusSpellFmtStr = akGeneralStringImp[36];
// Name fits retail's .bss order; no native spelling.
VA_COMPGEN(0x004173c0, 0xb, STATIC_CTOR, kGiveBonusToFormatStr)
DATA(0x004c7190) const char* const& kGiveBonusToFormatStr = akGeneralStringImp[37];
// Name fits retail's .bss order; no native spelling.
VA_COMPGEN(0x004173e0, 0xb, STATIC_CTOR, kBuildingBonusFmtStr)
DATA(0x004c7158) const char* const& kBuildingBonusFmtStr = akGeneralStringImp[38];
// Name fits retail's .bss order; no native spelling.
VA_COMPGEN(0x00417400, 0xb, STATIC_CTOR, kRecipientBonusFmtStr)
DATA(0x004c6fc4) const char* const& kRecipientBonusFmtStr = akGeneralStringImp[39];
VA_COMPGEN(0x00417420, 0xb, STATIC_CTOR, kCancelStr)
DATA(0x004c705c) const char* const& kCancelStr = akGeneralStringImp[40];
VA_COMPGEN(0x00417440, 0xb, STATIC_CTOR, kHelpStr)
DATA(0x004c7110) const char* const& kHelpStr = akGeneralStringImp[41];
VA_COMPGEN(0x00417460, 0xb, STATIC_CTOR, kTextFileFilterStr)
DATA(0x004c7474) const char* const& kTextFileFilterStr = akGeneralStringImp[42];
// Name fits retail's .bss order; no native spelling.
VA_COMPGEN(0x00417480, 0xb, STATIC_CTOR, kImportFailFmtStr)
DATA(0x004c6f6c) const char* const& kImportFailFmtStr = akGeneralStringImp[43];
// Name fits retail's .bss order; no native spelling.
VA_COMPGEN(0x004174a0, 0xb, STATIC_CTOR, kTextImportDoneFormatStr)
DATA(0x004c7140) const char* const& kTextImportDoneFormatStr = akGeneralStringImp[44];
VA_COMPGEN(0x004174c0, 0xb, STATIC_CTOR, kNameStr)
DATA(0x004c7450) const char* const& kNameStr = akGeneralStringImp[45];
VA_COMPGEN(0x004174e0, 0xb, STATIC_CTOR, kDescriptionStr)
DATA(0x004c6f60) const char* const& kDescriptionStr = akGeneralStringImp[46];
VA_COMPGEN(0x00417500, 0xb, STATIC_CTOR, kRightClickTextStr)
DATA(0x004c7150) const char* const& kRightClickTextStr = akGeneralStringImp[47];
// Name fits retail's .bss order; no native spelling.
VA_COMPGEN(0x00417520, 0xb, STATIC_CTOR, kPrologueStr)
DATA(0x004c7058) const char* const& kPrologueStr = akGeneralStringImp[48];
// Name fits retail's .bss order; no native spelling.
VA_COMPGEN(0x00417540, 0xb, STATIC_CTOR, kEpilogueStr)
DATA(0x004c6fc0) const char* const& kEpilogueStr = akGeneralStringImp[49];

namespace SCampaignPropsDlgText {
namespace {
DATA(0x004c6f74) const char* akStringImp[kNumStrings];
}
VA_COMPGEN(0x00417560, 0xb, STATIC_CTOR, SCampaignPropsDlgText::kCaptionStr)
DATA(0x004c6fb4) const char* const& kCaptionStr = akStringImp[0];
// Name fits retail's .bss order; no native spelling.
VA_COMPGEN(0x00417580, 0xb, STATIC_CTOR, SCampaignPropsDlgText::kRegionMapStaticStr)
DATA(0x004c6fb0) const char* const& kRegionMapStaticStr = akStringImp[1];
VA_COMPGEN(0x004175a0, 0xb, STATIC_CTOR, SCampaignPropsDlgText::kNameStaticStr)
DATA(0x004c6fa8) const char* const& kNameStaticStr = akStringImp[2];
VA_COMPGEN(0x004175c0, 0xb, STATIC_CTOR, SCampaignPropsDlgText::kDescriptionStaticStr)
DATA(0x004c6f98) const char* const& kDescriptionStaticStr = akStringImp[3];
// Name fits retail's .bss order; no native spelling.
VA_COMPGEN(0x004175e0, 0xb, STATIC_CTOR, SCampaignPropsDlgText::kAllowDifficultyChoiceCheckStr)
DATA(0x004c6fa4) const char* const& kAllowDifficultyChoiceCheckStr = akStringImp[4];
// Name fits retail's .bss order; no native spelling.
VA_COMPGEN(0x00417600, 0xb, STATIC_CTOR, SCampaignPropsDlgText::kSoundtrackStaticStr)
DATA(0x004c6fa0) const char* const& kSoundtrackStaticStr = akStringImp[5];
VA_COMPGEN(0x00417620, 0xb, STATIC_CTOR, SCampaignPropsDlgText::kVersionGroupStr)
DATA(0x004c6fb8) const char* const& kVersionGroupStr = akStringImp[6];
// Name fits retail's .bss order; no native spelling.
VA_COMPGEN(0x00417640, 0xb, STATIC_CTOR, SCampaignPropsDlgText::kABVersionButtonStr)
DATA(0x004c6f9c) const char* const& kABVersionButtonStr = akStringImp[7];
// Name fits retail's .bss order; no native spelling.
VA_COMPGEN(0x00417660, 0xb, STATIC_CTOR, SCampaignPropsDlgText::kSoDVersionButtonStr)
DATA(0x004c6fac) const char* const& kSoDVersionButtonStr = akStringImp[8];
}

namespace SEditCrossoverScenarioOptionDlgText {
namespace {
DATA(0x004c72c0) const char* akStringImp[kNumStrings];
}
VA_COMPGEN(0x00417680, 0xb, STATIC_CTOR, SEditCrossoverScenarioOptionDlgText::kCaptionStr)
DATA(0x004c72d0) const char* const& kCaptionStr = akStringImp[0];
VA_COMPGEN(0x004176a0, 0xb, STATIC_CTOR, SEditCrossoverScenarioOptionDlgText::kScenarioStaticStr)
DATA(0x004c72cc) const char* const& kScenarioStaticStr = akStringImp[1];
// Name fits retail's .bss order; no native spelling.
VA_COMPGEN(0x004176c0, 0xb, STATIC_CTOR, SEditCrossoverScenarioOptionDlgText::kHumanPlayerStaticStr)
DATA(0x004c72d4) const char* const& kHumanPlayerStaticStr = akStringImp[2];
}

namespace SAddStartingBonusDlgText {
namespace {
DATA(0x004c73a4) const char* akStringImp[kNumStrings];
}
VA_COMPGEN(0x004176e0, 0xb, STATIC_CTOR, SAddStartingBonusDlgText::kCaptionStr)
DATA(0x004c7434) const char* const& kCaptionStr = akStringImp[0];
// Name fits retail's .bss order; no native spelling.
VA_COMPGEN(0x00417700, 0xb, STATIC_CTOR, SAddStartingBonusDlgText::kSelectBonusTypeStaticStr)
DATA(0x004c7410) const char* const& kSelectBonusTypeStaticStr = akStringImp[1];
VA_COMPGEN(0x00417720, 0xb, STATIC_CTOR, SAddStartingBonusDlgText::kSpellRadioStr)
DATA(0x004c7424) const char* const& kSpellRadioStr = akStringImp[2];
VA_COMPGEN(0x00417740, 0xb, STATIC_CTOR, SAddStartingBonusDlgText::kCreatureRadioStr)
DATA(0x004c7404) const char* const& kCreatureRadioStr = akStringImp[3];
VA_COMPGEN(0x00417760, 0xb, STATIC_CTOR, SAddStartingBonusDlgText::kBuildingRadioStr)
DATA(0x004c73a0) const char* const& kBuildingRadioStr = akStringImp[4];
VA_COMPGEN(0x00417780, 0xb, STATIC_CTOR, SAddStartingBonusDlgText::kArtifactRadioStr)
DATA(0x004c7440) const char* const& kArtifactRadioStr = akStringImp[5];
VA_COMPGEN(0x004177a0, 0xb, STATIC_CTOR, SAddStartingBonusDlgText::kSpellScrollRadioStr)
DATA(0x004c7420) const char* const& kSpellScrollRadioStr = akStringImp[6];
// Name fits retail's .bss order; no native spelling.
VA_COMPGEN(0x004177c0, 0xb, STATIC_CTOR, SAddStartingBonusDlgText::kPriSkillRadioStr)
DATA(0x004c7400) const char* const& kPriSkillRadioStr = akStringImp[7];
// Name fits retail's .bss order; no native spelling.
VA_COMPGEN(0x004177e0, 0xb, STATIC_CTOR, SAddStartingBonusDlgText::kSecSkillRadioStr)
DATA(0x004c7438) const char* const& kSecSkillRadioStr = akStringImp[8];
VA_COMPGEN(0x00417800, 0xb, STATIC_CTOR, SAddStartingBonusDlgText::kResourceRadioStr)
DATA(0x004c743c) const char* const& kResourceRadioStr = akStringImp[9];
// Name fits retail's .bss order; no native spelling.
VA_COMPGEN(0x00417820, 0xb, STATIC_CTOR, SAddStartingBonusDlgText::kRecipientHeroStaticStr)
DATA(0x004c7414) const char* const& kRecipientHeroStaticStr = akStringImp[10];
// Name fits retail's .bss order; no native spelling.
VA_COMPGEN(0x00417840, 0xb, STATIC_CTOR, SAddStartingBonusDlgText::kSelectArtifactsStaticStr)
DATA(0x004c7444) const char* const& kSelectArtifactsStaticStr = akStringImp[11];
// Name fits retail's .bss order; no native spelling.
VA_COMPGEN(0x00417860, 0xb, STATIC_CTOR, SAddStartingBonusDlgText::kHeroCreaturesStaticStr)
DATA(0x004c7398) const char* const& kHeroCreaturesStaticStr = akStringImp[12];
// Name fits retail's .bss order; no native spelling.
VA_COMPGEN(0x00417880, 0xb, STATIC_CTOR, SAddStartingBonusDlgText::kNumCreaturesStaticStr)
DATA(0x004c739c) const char* const& kNumCreaturesStaticStr = akStringImp[13];
// Name fits retail's .bss order; no native spelling.
VA_COMPGEN(0x004178a0, 0xb, STATIC_CTOR, SAddStartingBonusDlgText::kTownBuildingStr)
DATA(0x004c7448) const char* const& kTownBuildingStr = akStringImp[14];
VA_COMPGEN(0x004178c0, 0xb, STATIC_CTOR, SAddStartingBonusDlgText::kSpellStaticStr)
DATA(0x004c7428) const char* const& kSpellStaticStr = akStringImp[15];
// Name fits retail's .bss order; no native spelling.
VA_COMPGEN(0x004178e0, 0xb, STATIC_CTOR, SAddStartingBonusDlgText::kStartingAttackSkillStaticStr)
DATA(0x004c7430) const char* const& kStartingAttackSkillStaticStr = akStringImp[16];
// Name fits retail's .bss order; no native spelling.
VA_COMPGEN(0x00417900, 0xb, STATIC_CTOR, SAddStartingBonusDlgText::kStartingDefenseSkillStaticStr)
DATA(0x004c744c) const char* const& kStartingDefenseSkillStaticStr = akStringImp[17];
// Name fits retail's .bss order; no native spelling.
VA_COMPGEN(0x00417920, 0xb, STATIC_CTOR, SAddStartingBonusDlgText::kStartingSpellPowerSkillStr)
DATA(0x004c7418) const char* const& kStartingSpellPowerSkillStr = akStringImp[18];
// Name fits retail's .bss order; no native spelling.
VA_COMPGEN(0x00417940, 0xb, STATIC_CTOR, SAddStartingBonusDlgText::kStartingKnowledgeStaticStr)
DATA(0x004c740c) const char* const& kStartingKnowledgeStaticStr = akStringImp[19];
// Name fits retail's .bss order; no native spelling.
VA_COMPGEN(0x00417960, 0xb, STATIC_CTOR, SAddStartingBonusDlgText::kSecondarySkillStr)
DATA(0x004c7408) const char* const& kSecondarySkillStr = akStringImp[20];
// Name fits retail's .bss order; no native spelling.
VA_COMPGEN(0x00417980, 0xb, STATIC_CTOR, SAddStartingBonusDlgText::kSkillMasteryStaticStr)
DATA(0x004c742c) const char* const& kSkillMasteryStaticStr = akStringImp[21];
VA_COMPGEN(0x004179a0, 0xb, STATIC_CTOR, SAddStartingBonusDlgText::kResourceStaticStr)
DATA(0x004c741c) const char* const& kResourceStaticStr = akStringImp[22];
}

namespace SEditStartingHeroOptionDlgText {
namespace {
DATA(0x004c71c0) const char* akStringImp[kNumStrings];
}
VA_COMPGEN(0x004179c0, 0xb, STATIC_CTOR, SEditStartingHeroOptionDlgText::kCaptionStr)
DATA(0x004c71cc) const char* const& kCaptionStr = akStringImp[0];
// Name fits retail's .bss order; no native spelling.
VA_COMPGEN(0x004179e0, 0xb, STATIC_CTOR, SEditStartingHeroOptionDlgText::kStartingHeroNameStaticStr)
DATA(0x004c71bc) const char* const& kStartingHeroNameStaticStr = akStringImp[1];
// Name fits retail's .bss order; no native spelling.
VA_COMPGEN(0x00417a00, 0xb, STATIC_CTOR, SEditStartingHeroOptionDlgText::kHumanPlayerStaticStr)
DATA(0x004c71d0) const char* const& kHumanPlayerStaticStr = akStringImp[2];
}

namespace SNewCampaignDlgText {
namespace {
DATA(0x004c7118) const char* akStringImp[kNumStrings];
}
VA_COMPGEN(0x00417a20, 0xb, STATIC_CTOR, SNewCampaignDlgText::kCaptionStr)
DATA(0x004c7138) const char* const& kCaptionStr = akStringImp[0];
VA_COMPGEN(0x00417a40, 0xb, STATIC_CTOR, SNewCampaignDlgText::kMapStaticStr)
DATA(0x004c712c) const char* const& kMapStaticStr = akStringImp[1];
VA_COMPGEN(0x00417a60, 0xb, STATIC_CTOR, SNewCampaignDlgText::kVersionGroupStr)
DATA(0x004c713c) const char* const& kVersionGroupStr = akStringImp[2];
// Name fits retail's .bss order; no native spelling.
VA_COMPGEN(0x00417a80, 0xb, STATIC_CTOR, SNewCampaignDlgText::kABVersionButtonStr)
DATA(0x004c7130) const char* const& kABVersionButtonStr = akStringImp[3];
// Name fits retail's .bss order; no native spelling.
VA_COMPGEN(0x00417aa0, 0xb, STATIC_CTOR, SNewCampaignDlgText::kSoDVersionButtonStr)
DATA(0x004c7134) const char* const& kSoDVersionButtonStr = akStringImp[4];
}

namespace SScenarioPropsCrossoverPageText {
namespace {
DATA(0x004c6fd8) const char* akStringImp[kNumStrings];
}
VA_COMPGEN(0x00417ac0, 0xb, STATIC_CTOR, SScenarioPropsCrossoverPageText::kCaptionStr)
DATA(0x004c7018) const char* const& kCaptionStr = akStringImp[0];
// Name fits retail's .bss order; no native spelling.
VA_COMPGEN(0x00417ae0, 0xb, STATIC_CTOR, SScenarioPropsCrossoverPageText::kKeepStaticStr)
DATA(0x004c6fd4) const char* const& kKeepStaticStr = akStringImp[1];
VA_COMPGEN(0x00417b00, 0xb, STATIC_CTOR, SScenarioPropsCrossoverPageText::kExperienceCheckStr)
DATA(0x004c701c) const char* const& kExperienceCheckStr = akStringImp[2];
// Name fits retail's .bss order; no native spelling.
VA_COMPGEN(0x00417b20, 0xb, STATIC_CTOR, SScenarioPropsCrossoverPageText::kPriSkillsCheckStr)
DATA(0x004c700c) const char* const& kPriSkillsCheckStr = akStringImp[3];
// Name fits retail's .bss order; no native spelling.
VA_COMPGEN(0x00417b40, 0xb, STATIC_CTOR, SScenarioPropsCrossoverPageText::kSecSkillsCheckStr)
DATA(0x004c7008) const char* const& kSecSkillsCheckStr = akStringImp[4];
VA_COMPGEN(0x00417b60, 0xb, STATIC_CTOR, SScenarioPropsCrossoverPageText::kSpellsCheckStr)
DATA(0x004c7010) const char* const& kSpellsCheckStr = akStringImp[5];
VA_COMPGEN(0x00417b80, 0xb, STATIC_CTOR, SScenarioPropsCrossoverPageText::kArtifactsCheckStr)
DATA(0x004c6fd0) const char* const& kArtifactsCheckStr = akStringImp[6];
VA_COMPGEN(0x00417ba0, 0xb, STATIC_CTOR, SScenarioPropsCrossoverPageText::kCreaturesStaticStr)
DATA(0x004c7024) const char* const& kCreaturesStaticStr = akStringImp[7];
// Name fits retail's .bss order; no native spelling.
VA_COMPGEN(0x00417bc0, 0xb, STATIC_CTOR, SScenarioPropsCrossoverPageText::kAllCreaturesButtonStr)
DATA(0x004c7020) const char* const& kAllCreaturesButtonStr = akStringImp[8];
// Name fits retail's .bss order; no native spelling.
VA_COMPGEN(0x00417be0, 0xb, STATIC_CTOR, SScenarioPropsCrossoverPageText::kNoCreaturesButtonStr)
DATA(0x004c7014) const char* const& kNoCreaturesButtonStr = akStringImp[9];
// Name fits retail's .bss order; no native spelling.
VA_COMPGEN(0x00417c00, 0xb, STATIC_CTOR, SScenarioPropsCrossoverPageText::kKeepArtifactsStaticStr)
DATA(0x004c7004) const char* const& kKeepArtifactsStaticStr = akStringImp[10];
}

namespace SScenarioPropsGeneralPageText {
namespace {
DATA(0x004c7098) const char* akStringImp[kNumStrings];
}
VA_COMPGEN(0x00417c20, 0xb, STATIC_CTOR, SScenarioPropsGeneralPageText::kCaptionStr)
DATA(0x004c70e4) const char* const& kCaptionStr = akStringImp[0];
// Name fits retail's .bss order; no native spelling.
VA_COMPGEN(0x00417c40, 0xb, STATIC_CTOR, SScenarioPropsGeneralPageText::kMapRegionNameStr)
DATA(0x004c70c8) const char* const& kMapRegionNameStr = akStringImp[1];
// Name fits retail's .bss order; no native spelling.
VA_COMPGEN(0x00417c60, 0xb, STATIC_CTOR, SScenarioPropsGeneralPageText::kRegionFlagColorLabelStr)
DATA(0x004c70d8) const char* const& kRegionFlagColorLabelStr = akStringImp[2];
// Name fits retail's .bss order; no native spelling.
VA_COMPGEN(0x00417c80, 0xb, STATIC_CTOR, SScenarioPropsGeneralPageText::kNameStaticStr)
DATA(0x004c70e0) const char* const& kNameStaticStr = akStringImp[3];
// Name fits retail's .bss order; no native spelling.
VA_COMPGEN(0x00417ca0, 0xb, STATIC_CTOR, SScenarioPropsGeneralPageText::kMapFileStaticStr)
DATA(0x004c70ec) const char* const& kMapFileStaticStr = akStringImp[4];
// Name fits retail's .bss order; no native spelling.
VA_COMPGEN(0x00417cc0, 0xb, STATIC_CTOR, SScenarioPropsGeneralPageText::kImportMapFileButtonStr)
DATA(0x004c70dc) const char* const& kImportMapFileButtonStr = akStringImp[5];
// Name fits retail's .bss order; no native spelling.
VA_COMPGEN(0x00417ce0, 0xb, STATIC_CTOR, SScenarioPropsGeneralPageText::kRefreshMapFileButtonStr)
DATA(0x004c70f0) const char* const& kRefreshMapFileButtonStr = akStringImp[6];
// Name fits retail's .bss order; no native spelling.
VA_COMPGEN(0x00417d00, 0xb, STATIC_CTOR, SScenarioPropsGeneralPageText::kExportMapFileButtonStr)
DATA(0x004c70e8) const char* const& kExportMapFileButtonStr = akStringImp[7];
// Name fits retail's .bss order; no native spelling.
VA_COMPGEN(0x00417d20, 0xb, STATIC_CTOR, SScenarioPropsGeneralPageText::kRemoveMapFileButtonStr)
DATA(0x004c70cc) const char* const& kRemoveMapFileButtonStr = akStringImp[8];
// Name fits retail's .bss order; no native spelling.
VA_COMPGEN(0x00417d40, 0xb, STATIC_CTOR, SScenarioPropsGeneralPageText::kDifficultyTextStr)
DATA(0x004c70f4) const char* const& kDifficultyTextStr = akStringImp[9];
// Name fits retail's .bss order; no native spelling.
VA_COMPGEN(0x00417d60, 0xb, STATIC_CTOR, SScenarioPropsGeneralPageText::kPrereqsStaticStr)
DATA(0x004c70d0) const char* const& kPrereqsStaticStr = akStringImp[10];
VA_COMPGEN(0x00417d80, 0xb, STATIC_CTOR, SScenarioPropsGeneralPageText::kRegionTextStaticStr)
DATA(0x004c70d4) const char* const& kRegionTextStaticStr = akStringImp[11];
}

namespace SScenarioPropsProloguePageText {
namespace {
DATA(0x004c71d8) const char* akStringImp[kNumStrings];
}
// Name fits retail's .bss order; no native spelling.
VA_COMPGEN(0x00417da0, 0xb, STATIC_CTOR, SScenarioPropsProloguePageText::kMoviesStaticStr)
DATA(0x004c71e4) const char* const& kMoviesStaticStr = akStringImp[0];
// Name fits retail's .bss order; no native spelling.
VA_COMPGEN(0x00417dc0, 0xb, STATIC_CTOR, SScenarioPropsProloguePageText::kSoundtrackStaticStr)
DATA(0x004c71e8) const char* const& kSoundtrackStaticStr = akStringImp[1];
VA_COMPGEN(0x00417de0, 0xb, STATIC_CTOR, SScenarioPropsProloguePageText::kMessageStaticStr)
DATA(0x004c71ec) const char* const& kMessageStaticStr = akStringImp[2];
}

namespace SScenarioPropsStartingOptionsPageText {
namespace {
DATA(0x004c7330) const char* akStringImp[kNumStrings];
}
VA_COMPGEN(0x00417e00, 0xb, STATIC_CTOR, SScenarioPropsStartingOptionsPageText::kCaptionStr)
DATA(0x004c7380) const char* const& kCaptionStr = akStringImp[0];
VA_COMPGEN(0x00417e20, 0xb, STATIC_CTOR, SScenarioPropsStartingOptionsPageText::kTypeStaticStr)
DATA(0x004c7370) const char* const& kTypeStaticStr = akStringImp[1];
VA_COMPGEN(0x00417e40, 0xb, STATIC_CTOR, SScenarioPropsStartingOptionsPageText::kBonusRadioStr)
DATA(0x004c7388) const char* const& kBonusRadioStr = akStringImp[2];
VA_COMPGEN(0x00417e60, 0xb, STATIC_CTOR, SScenarioPropsStartingOptionsPageText::kCrossoverRadioStr)
DATA(0x004c7374) const char* const& kCrossoverRadioStr = akStringImp[3];
VA_COMPGEN(0x00417e80, 0xb, STATIC_CTOR, SScenarioPropsStartingOptionsPageText::kStartingHeroRadioStr)
DATA(0x004c736c) const char* const& kStartingHeroRadioStr = akStringImp[4];
// Name fits retail's .bss order; no native spelling.
VA_COMPGEN(0x00417ea0, 0xb, STATIC_CTOR, SScenarioPropsStartingOptionsPageText::kHumanPlayerStaticStr)
DATA(0x004c7384) const char* const& kHumanPlayerStaticStr = akStringImp[5];
// Name fits retail's .bss order; no native spelling.
VA_COMPGEN(0x00417ec0, 0xb, STATIC_CTOR, SScenarioPropsStartingOptionsPageText::kBonusOptionsStaticStr)
DATA(0x004c737c) const char* const& kBonusOptionsStaticStr = akStringImp[6];
VA_COMPGEN(0x00417ee0, 0xb, STATIC_CTOR, SScenarioPropsStartingOptionsPageText::kAddButtonStr)
DATA(0x004c7364) const char* const& kAddButtonStr = akStringImp[7];
VA_COMPGEN(0x00417f00, 0xb, STATIC_CTOR, SScenarioPropsStartingOptionsPageText::kEditButtonStr)
DATA(0x004c738c) const char* const& kEditButtonStr = akStringImp[8];
VA_COMPGEN(0x00417f20, 0xb, STATIC_CTOR, SScenarioPropsStartingOptionsPageText::kRemoveButtonStr)
DATA(0x004c7378) const char* const& kRemoveButtonStr = akStringImp[9];
// Name fits retail's .bss order; no native spelling.
VA_COMPGEN(0x00417f40, 0xb, STATIC_CTOR, SScenarioPropsStartingOptionsPageText::kSourceScenarioStr)
DATA(0x004c7360) const char* const& kSourceScenarioStr = akStringImp[10];
VA_COMPGEN(0x00417f60, 0xb, STATIC_CTOR, SScenarioPropsStartingOptionsPageText::kHeroColumnStr)
DATA(0x004c7368) const char* const& kHeroColumnStr = akStringImp[11];
}

namespace SMainMenuText {
namespace {
DATA(0x004c7034) const char* akStringImp[kNumStrings];
}
VA_COMPGEN(0x00417f80, 0xb, STATIC_CTOR, SMainMenuText::kFileStr)
DATA(0x004c7040) const char* const& kFileStr = akStringImp[0];
VA_COMPGEN(0x00417fa0, 0xb, STATIC_CTOR, SMainMenuText::kEditStr)
DATA(0x004c7044) const char* const& kEditStr = akStringImp[1];
VA_COMPGEN(0x00417fc0, 0xb, STATIC_CTOR, SMainMenuText::kHelpStr)
DATA(0x004c7030) const char* const& kHelpStr = akStringImp[2];
}

namespace SFileMenuText {
namespace {
DATA(0x004c72dc) const char* akStringImp[kNumStrings];
}
VA_COMPGEN(0x00417fe0, 0xb, STATIC_CTOR, SFileMenuText::kNewStr)
DATA(0x004c730c) const char* const& kNewStr = akStringImp[0];
VA_COMPGEN(0x00418000, 0xb, STATIC_CTOR, SFileMenuText::kOpenStr)
DATA(0x004c7310) const char* const& kOpenStr = akStringImp[1];
VA_COMPGEN(0x00418020, 0xb, STATIC_CTOR, SFileMenuText::kSaveStr)
DATA(0x004c7320) const char* const& kSaveStr = akStringImp[2];
VA_COMPGEN(0x00418040, 0xb, STATIC_CTOR, SFileMenuText::kSaveAsStr)
DATA(0x004c7324) const char* const& kSaveAsStr = akStringImp[3];
VA_COMPGEN(0x00418060, 0xb, STATIC_CTOR, SFileMenuText::kExportTextStr)
DATA(0x004c731c) const char* const& kExportTextStr = akStringImp[4];
VA_COMPGEN(0x00418080, 0xb, STATIC_CTOR, SFileMenuText::kImportTextStr)
DATA(0x004c7328) const char* const& kImportTextStr = akStringImp[5];
VA_COMPGEN(0x004180a0, 0xb, STATIC_CTOR, SFileMenuText::kRefreshMapsStr)
DATA(0x004c7304) const char* const& kRefreshMapsStr = akStringImp[6];
// Name fits retail's .bss order; no native spelling.
VA_COMPGEN(0x004180c0, 0xb, STATIC_CTOR, SFileMenuText::kExportScenarioMapsStr)
DATA(0x004c7308) const char* const& kExportScenarioMapsStr = akStringImp[7];
// The map editor's spelling (SFileMenuText::kRecentFileStr); retail's .bss walk takes it.
VA_COMPGEN(0x004180e0, 0xb, STATIC_CTOR, SFileMenuText::kRecentFileStr)
DATA(0x004c7318) const char* const& kRecentFileStr = akStringImp[8];
VA_COMPGEN(0x00418100, 0xb, STATIC_CTOR, SFileMenuText::kExitStr)
DATA(0x004c7314) const char* const& kExitStr = akStringImp[9];
}

namespace SEditMenuText {
namespace {
DATA(0x004c745c) const char* akStringImp[kNumStrings];
}
VA_COMPGEN(0x00418120, 0xb, STATIC_CTOR, SEditMenuText::kCampaignPropertiesStr)
DATA(0x004c7468) const char* const& kCampaignPropertiesStr = akStringImp[0];
VA_COMPGEN(0x00418140, 0xb, STATIC_CTOR, SEditMenuText::kScenarioPropertiesStr)
DATA(0x004c7464) const char* const& kScenarioPropertiesStr = akStringImp[1];
}

namespace SHelpMenuText {
namespace {
DATA(0x004c6f50) const char* akStringImp[kNumStrings];
}
VA_COMPGEN(0x00418160, 0xb, STATIC_CTOR, SHelpMenuText::kHelpTopicsStr)
DATA(0x004c6f5c) const char* const& kHelpTopicsStr = akStringImp[0];
// After the map editor's kAboutMapEditorStr; retail's .bss walk takes it.
VA_COMPGEN(0x00418180, 0xb, STATIC_CTOR, SHelpMenuText::kAboutCampaignEditorStr)
DATA(0x004c6f58) const char* const& kAboutCampaignEditorStr = akStringImp[1];
}

// Each group's buffer is pAutoTextBuf, as the map editor's are (Dreamcast's
// name for the game's text buffer of the same shape): under it the 14 statics
// fall in retail's .bss order, every one of them (docs/vc6/data-layout.md).
// Loki MapEditorText.cpp uses a running baseID and one index for both passes.
// The campaign retail body follows the same group-copy algorithm; advancing
// past each following heading here recovers its address-calculation order.
#define LOAD_TEXT_GROUP(apStrings, numStrings, bufferDeclaration)                        \
    {                                                                                    \
        size_t size = 0;                                                                 \
        unsigned int i;                                                                  \
        for (i = 0; i < numStrings; i++)                                                 \
            size += getTextLength(pText->GetText(baseID + i)) + 1;                       \
        bufferDeclaration                                                                \
        char* p = pAutoTextBuf.get();                                                    \
        if (p == NULL)                                                                   \
            throw TAllocationFailure();                                                  \
        for (i = 0; i < numStrings; i++) {                                               \
            const char* pString = pText->GetText(baseID + i);                            \
            size_t length = getTextLength(pString) + 1;                                  \
            copyText(p, pString);                                                        \
            apStrings[i] = p;                                                            \
            p += length;                                                                 \
        }                                                                                \
        baseID += numStrings + 1;                                                        \
    }

// Retail packs the first eight buffer-initialization flags at 0x004c719c
// and the remaining six at 0x004c71d4 (loads/stores at +0xc1/+0xcd and
// +0x731/+0x73d). Each claim names the shared byte through its first owner.
VA(0x00418190, 0xc04)
void SText::initialize()
{
    TResourcePtr<TTextResource> pText(ResourceManager::GetText("CmpEditr.txt"));
    if (pText.get() == NULL)
        throw TRuntimeError();
    unsigned int baseID = 2;
    LOAD_TEXT_GROUP(akGeneralStringImp, kNumGeneralStrings,
        DATA_COMPGEN_GUARD(0x004c719c, firstTextBuffersGuard, pAutoTextBuf)
        DATA(0x004c7100) static TAutoArrayPtr<char> pAutoTextBuf(new char[size]);)
    LOAD_TEXT_GROUP(SCampaignPropsDlgText::akStringImp, SCampaignPropsDlgText::kNumStrings,
        DATA(0x004c7148) static TAutoArrayPtr<char> pAutoTextBuf(new char[size]);)
    LOAD_TEXT_GROUP(SEditCrossoverScenarioOptionDlgText::akStringImp, SEditCrossoverScenarioOptionDlgText::kNumStrings,
        DATA(0x004c72b8) static TAutoArrayPtr<char> pAutoTextBuf(new char[size]);)
    LOAD_TEXT_GROUP(SAddStartingBonusDlgText::akStringImp, SAddStartingBonusDlgText::kNumStrings,
        DATA(0x004c7078) static TAutoArrayPtr<char> pAutoTextBuf(new char[size]);)
    LOAD_TEXT_GROUP(SEditStartingHeroOptionDlgText::akStringImp, SEditStartingHeroOptionDlgText::kNumStrings,
        DATA(0x004c7188) static TAutoArrayPtr<char> pAutoTextBuf(new char[size]);)
    LOAD_TEXT_GROUP(SNewCampaignDlgText::akStringImp, SNewCampaignDlgText::kNumStrings,
        DATA(0x004c7070) static TAutoArrayPtr<char> pAutoTextBuf(new char[size]);)
    LOAD_TEXT_GROUP(SScenarioPropsCrossoverPageText::akStringImp, SScenarioPropsCrossoverPageText::kNumStrings,
        DATA(0x004c7180) static TAutoArrayPtr<char> pAutoTextBuf(new char[size]);)
    LOAD_TEXT_GROUP(SScenarioPropsGeneralPageText::akStringImp, SScenarioPropsGeneralPageText::kNumStrings,
        DATA(0x004c7068) static TAutoArrayPtr<char> pAutoTextBuf(new char[size]);)
    LOAD_TEXT_GROUP(SScenarioPropsProloguePageText::akStringImp, SScenarioPropsProloguePageText::kNumStrings,
        DATA_COMPGEN_GUARD(0x004c71d4, remainingTextBuffersGuard, pAutoTextBuf)
        DATA(0x004c7178) static TAutoArrayPtr<char> pAutoTextBuf(new char[size]);)
    LOAD_TEXT_GROUP(SScenarioPropsStartingOptionsPageText::akStringImp, SScenarioPropsStartingOptionsPageText::kNumStrings,
        DATA(0x004c71b0) static TAutoArrayPtr<char> pAutoTextBuf(new char[size]);)
    LOAD_TEXT_GROUP(SMainMenuText::akStringImp, SMainMenuText::kNumStrings,
        DATA(0x004c7170) static TAutoArrayPtr<char> pAutoTextBuf(new char[size]);)
    LOAD_TEXT_GROUP(SFileMenuText::akStringImp, SFileMenuText::kNumStrings,
        DATA(0x004c71a8) static TAutoArrayPtr<char> pAutoTextBuf(new char[size]);)
    LOAD_TEXT_GROUP(SEditMenuText::akStringImp, SEditMenuText::kNumStrings,
        DATA(0x004c7090) static TAutoArrayPtr<char> pAutoTextBuf(new char[size]);)
    LOAD_TEXT_GROUP(SHelpMenuText::akStringImp, SHelpMenuText::kNumStrings,
        DATA(0x004c71a0) static TAutoArrayPtr<char> pAutoTextBuf(new char[size]);)
}

#undef LOAD_TEXT_GROUP

// Retail initialize() registers these cleanups in group order, from 0x4190b0
// down to 0x418f10. Each cleanup tests its buffer's ownership byte and deletes
// its pointer at +4; the DATA claims above identify the same initialization stores.
VA_COMPGEN(0x004190b0, 0x16, STATIC_DTOR, pAutoTextBuf)
VA_COMPGEN(0x00419090, 0x16, STATIC_DTOR, pAutoTextBuf)
VA_COMPGEN(0x00419070, 0x16, STATIC_DTOR, pAutoTextBuf)
VA_COMPGEN(0x00419050, 0x16, STATIC_DTOR, pAutoTextBuf)
VA_COMPGEN(0x00419030, 0x16, STATIC_DTOR, pAutoTextBuf)
VA_COMPGEN(0x00419010, 0x16, STATIC_DTOR, pAutoTextBuf)
VA_COMPGEN(0x00418ff0, 0x16, STATIC_DTOR, pAutoTextBuf)
VA_COMPGEN(0x00418fd0, 0x16, STATIC_DTOR, pAutoTextBuf)
VA_COMPGEN(0x00418fb0, 0x16, STATIC_DTOR, pAutoTextBuf)
VA_COMPGEN(0x00418f90, 0x16, STATIC_DTOR, pAutoTextBuf)
VA_COMPGEN(0x00418f70, 0x16, STATIC_DTOR, pAutoTextBuf)
VA_COMPGEN(0x00418f50, 0x16, STATIC_DTOR, pAutoTextBuf)
VA_COMPGEN(0x00418f30, 0x16, STATIC_DTOR, pAutoTextBuf)
VA_COMPGEN(0x00418f10, 0x16, STATIC_DTOR, pAutoTextBuf)
