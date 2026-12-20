// CampaignEditorText.cpp - the campaign editor's text strings: CmpEditr.txt's
// general strings, then one group per dialog, page and menu, each after its
// heading line. No stdafx.h: the text reads no MFC.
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

const char* akGeneralStringImp[kNumGeneralStrings];
}

const char* const& kAppTitleStr = akGeneralStringImp[0];
const char* const& kCopyrightStr = akGeneralStringImp[1];
const char* const& kVersionFmtStr = akGeneralStringImp[2];
const char* const& kCampaignFileFilterStr = akGeneralStringImp[3];
const char* const& kCampaignFileRegNameStr = akGeneralStringImp[4];
const char* const& kDisplayBitDepthErrorStr = akGeneralStringImp[5];
const char* const& kDebugBuildStr = akGeneralStringImp[6];
const char* const& kReleaseBuildStr = akGeneralStringImp[7];
const char* const& kOKStr = akGeneralStringImp[8];
const char* const& kAboutBoxCaptionStr = akGeneralStringImp[9];
const char* const& kPlayerNameFmtStr = akGeneralStringImp[10];
const char* const& kRandomTownStr = akGeneralStringImp[11];
const char* const& kMapBadFmtStr = akGeneralStringImp[12];
const char* const& kScenarioNoHumanPlayerFmtStr = akGeneralStringImp[13];
const char* const& kMapInvalidVersionFmtStr = akGeneralStringImp[14];
const char* const& kOlderVersionFmtStr = akGeneralStringImp[15];
const char* const& kInvalidCampaignVersionFmtStr = akGeneralStringImp[16];
const char* const& kInvalidCampaignFileStr = akGeneralStringImp[17];
const char* const& kFileExistsFmtStr = akGeneralStringImp[18];
const char* const& kPropertiesStr = akGeneralStringImp[19];
const char* const& kMostPowerfulHeroStr = akGeneralStringImp[20];
const char* const& kGeneratedHeroStr = akGeneralStringImp[21];
const char* const& kAndStr = akGeneralStringImp[22];
const char* const& kRandomHeroStr = akGeneralStringImp[23];
const char* const& kNoneStr = akGeneralStringImp[24];
// The difficulty levels as the map editor names them (kToughRadioStr).
const char* const& kEasyDifficultyStr = akGeneralStringImp[25];
// The difficulty levels as the map editor names them (kToughRadioStr).
const char* const& kNormalDifficultyStr = akGeneralStringImp[26];
// The difficulty levels as the map editor names them (kToughRadioStr).
const char* const& kToughDifficultyStr = akGeneralStringImp[27];
// The difficulty levels as the map editor names them (kToughRadioStr).
const char* const& kExpertDifficultyStr = akGeneralStringImp[28];
// The difficulty levels as the map editor names them (kToughRadioStr).
const char* const& kImpossibleDifficultyStr = akGeneralStringImp[29];
const char* const& kMapFileFilterStr = akGeneralStringImp[30];
const char* const& kProloguePageTitleStr = akGeneralStringImp[31];
const char* const& kWithPrologueStr = akGeneralStringImp[32];
const char* const& kEpiloguePageTitleStr = akGeneralStringImp[33];
const char* const& kWithEpiloguePresentStr = akGeneralStringImp[34];
const char* const& kScenarioPropsSheetCaptionStr = akGeneralStringImp[35];
const char* const& kBonusSpellFmtStr = akGeneralStringImp[36];
const char* const& kGiveBonusToFormatStr = akGeneralStringImp[37];
const char* const& kBuildingBonusFmtStr = akGeneralStringImp[38];
const char* const& kRecipientBonusFmtStr = akGeneralStringImp[39];
const char* const& kCancelStr = akGeneralStringImp[40];
const char* const& kHelpStr = akGeneralStringImp[41];
const char* const& kTextFileFilterStr = akGeneralStringImp[42];
const char* const& kImportFailFmtStr = akGeneralStringImp[43];
const char* const& kTextImportDoneFormatStr = akGeneralStringImp[44];
const char* const& kNameStr = akGeneralStringImp[45];
const char* const& kDescriptionStr = akGeneralStringImp[46];
const char* const& kRightClickTextStr = akGeneralStringImp[47];
const char* const& kPrologueStr = akGeneralStringImp[48];
const char* const& kEpilogueStr = akGeneralStringImp[49];

namespace SCampaignPropsDlgText {
namespace {
const char* akStringImp[kNumStrings];
}
const char* const& kCaptionStr = akStringImp[0];
const char* const& kRegionMapStaticStr = akStringImp[1];
const char* const& kNameStaticStr = akStringImp[2];
const char* const& kDescriptionStaticStr = akStringImp[3];
const char* const& kAllowDifficultyChoiceCheckStr = akStringImp[4];
const char* const& kSoundtrackStaticStr = akStringImp[5];
const char* const& kVersionGroupStr = akStringImp[6];
const char* const& kABVersionButtonStr = akStringImp[7];
const char* const& kSoDVersionButtonStr = akStringImp[8];
}

namespace SEditCrossoverScenarioOptionDlgText {
namespace {
const char* akStringImp[kNumStrings];
}
const char* const& kCaptionStr = akStringImp[0];
const char* const& kScenarioStaticStr = akStringImp[1];
const char* const& kHumanPlayerStaticStr = akStringImp[2];
}

namespace SAddStartingBonusDlgText {
namespace {
const char* akStringImp[kNumStrings];
}
const char* const& kCaptionStr = akStringImp[0];
const char* const& kSelectBonusTypeStaticStr = akStringImp[1];
const char* const& kSpellRadioStr = akStringImp[2];
const char* const& kCreatureRadioStr = akStringImp[3];
const char* const& kBuildingRadioStr = akStringImp[4];
const char* const& kArtifactRadioStr = akStringImp[5];
const char* const& kSpellScrollRadioStr = akStringImp[6];
const char* const& kPriSkillRadioStr = akStringImp[7];
const char* const& kSecSkillRadioStr = akStringImp[8];
const char* const& kResourceRadioStr = akStringImp[9];
const char* const& kRecipientHeroStaticStr = akStringImp[10];
const char* const& kSelectArtifactsStaticStr = akStringImp[11];
const char* const& kHeroCreaturesStaticStr = akStringImp[12];
const char* const& kNumCreaturesStaticStr = akStringImp[13];
const char* const& kTownBuildingStr = akStringImp[14];
const char* const& kSpellStaticStr = akStringImp[15];
const char* const& kStartingAttackSkillStaticStr = akStringImp[16];
const char* const& kStartingDefenseSkillStaticStr = akStringImp[17];
const char* const& kStartingSpellPowerSkillStr = akStringImp[18];
const char* const& kStartingKnowledgeStaticStr = akStringImp[19];
const char* const& kSecondarySkillStr = akStringImp[20];
const char* const& kSkillMasteryStaticStr = akStringImp[21];
const char* const& kResourceStaticStr = akStringImp[22];
}

namespace SEditStartingHeroOptionDlgText {
namespace {
const char* akStringImp[kNumStrings];
}
const char* const& kCaptionStr = akStringImp[0];
const char* const& kStartingHeroNameStaticStr = akStringImp[1];
const char* const& kHumanPlayerStaticStr = akStringImp[2];
}

namespace SNewCampaignDlgText {
namespace {
const char* akStringImp[kNumStrings];
}
const char* const& kCaptionStr = akStringImp[0];
const char* const& kMapStaticStr = akStringImp[1];
const char* const& kVersionGroupStr = akStringImp[2];
const char* const& kABVersionButtonStr = akStringImp[3];
const char* const& kSoDVersionButtonStr = akStringImp[4];
}

namespace SScenarioPropsCrossoverPageText {
namespace {
const char* akStringImp[kNumStrings];
}
const char* const& kCaptionStr = akStringImp[0];
const char* const& kKeepStaticStr = akStringImp[1];
const char* const& kExperienceCheckStr = akStringImp[2];
const char* const& kPriSkillsCheckStr = akStringImp[3];
const char* const& kSecSkillsCheckStr = akStringImp[4];
const char* const& kSpellsCheckStr = akStringImp[5];
const char* const& kArtifactsCheckStr = akStringImp[6];
const char* const& kCreaturesStaticStr = akStringImp[7];
const char* const& kAllCreaturesButtonStr = akStringImp[8];
const char* const& kNoCreaturesButtonStr = akStringImp[9];
const char* const& kKeepArtifactsStaticStr = akStringImp[10];
}

namespace SScenarioPropsGeneralPageText {
namespace {
const char* akStringImp[kNumStrings];
}
const char* const& kCaptionStr = akStringImp[0];
const char* const& kMapRegionNameStr = akStringImp[1];
const char* const& kRegionFlagColorLabelStr = akStringImp[2];
const char* const& kNameStaticStr = akStringImp[3];
const char* const& kMapFileStaticStr = akStringImp[4];
const char* const& kImportMapFileButtonStr = akStringImp[5];
const char* const& kRefreshMapFileButtonStr = akStringImp[6];
const char* const& kExportMapFileButtonStr = akStringImp[7];
const char* const& kRemoveMapFileButtonStr = akStringImp[8];
const char* const& kDifficultyTextStr = akStringImp[9];
const char* const& kPrereqsStaticStr = akStringImp[10];
const char* const& kRegionTextStaticStr = akStringImp[11];
}

namespace SScenarioPropsProloguePageText {
namespace {
const char* akStringImp[kNumStrings];
}
const char* const& kMoviesStaticStr = akStringImp[0];
const char* const& kSoundtrackStaticStr = akStringImp[1];
const char* const& kMessageStaticStr = akStringImp[2];
}

namespace SScenarioPropsStartingOptionsPageText {
namespace {
const char* akStringImp[kNumStrings];
}
const char* const& kCaptionStr = akStringImp[0];
const char* const& kTypeStaticStr = akStringImp[1];
const char* const& kBonusRadioStr = akStringImp[2];
const char* const& kCrossoverRadioStr = akStringImp[3];
const char* const& kStartingHeroRadioStr = akStringImp[4];
const char* const& kHumanPlayerStaticStr = akStringImp[5];
const char* const& kBonusOptionsStaticStr = akStringImp[6];
const char* const& kAddButtonStr = akStringImp[7];
const char* const& kEditButtonStr = akStringImp[8];
const char* const& kRemoveButtonStr = akStringImp[9];
const char* const& kSourceScenarioStr = akStringImp[10];
const char* const& kHeroColumnStr = akStringImp[11];
}

namespace SMainMenuText {
namespace {
const char* akStringImp[kNumStrings];
}
const char* const& kFileStr = akStringImp[0];
const char* const& kEditStr = akStringImp[1];
const char* const& kHelpStr = akStringImp[2];
}

namespace SFileMenuText {
namespace {
const char* akStringImp[kNumStrings];
}
const char* const& kNewStr = akStringImp[0];
const char* const& kOpenStr = akStringImp[1];
const char* const& kSaveStr = akStringImp[2];
const char* const& kSaveAsStr = akStringImp[3];
const char* const& kExportTextStr = akStringImp[4];
const char* const& kImportTextStr = akStringImp[5];
const char* const& kRefreshMapsStr = akStringImp[6];
const char* const& kExportScenarioMapsStr = akStringImp[7];
const char* const& kRecentFileStr = akStringImp[8];
const char* const& kExitStr = akStringImp[9];
}

namespace SEditMenuText {
namespace {
const char* akStringImp[kNumStrings];
}
const char* const& kCampaignPropertiesStr = akStringImp[0];
const char* const& kScenarioPropertiesStr = akStringImp[1];
}

namespace SHelpMenuText {
namespace {
const char* akStringImp[kNumStrings];
}
const char* const& kHelpTopicsStr = akStringImp[0];
// After the map editor's kAboutMapEditorStr.
const char* const& kAboutCampaignEditorStr = akStringImp[1];
}

// Each group's buffer is pAutoTextBuf, as the map editor's are.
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

// Each claim names the shared byte through its first owner.
void SText::initialize()
{
    TResourcePtr<TTextResource> pText(ResourceManager::GetText("CmpEditr.txt"));
    if (pText.get() == NULL)
        throw TRuntimeError();
    unsigned int baseID = 2;
    LOAD_TEXT_GROUP(akGeneralStringImp, kNumGeneralStrings,
        static TAutoArrayPtr<char> pAutoTextBuf(new char[size]);)
    LOAD_TEXT_GROUP(SCampaignPropsDlgText::akStringImp, SCampaignPropsDlgText::kNumStrings,
        static TAutoArrayPtr<char> pAutoTextBuf(new char[size]);)
    LOAD_TEXT_GROUP(SEditCrossoverScenarioOptionDlgText::akStringImp, SEditCrossoverScenarioOptionDlgText::kNumStrings,
        static TAutoArrayPtr<char> pAutoTextBuf(new char[size]);)
    LOAD_TEXT_GROUP(SAddStartingBonusDlgText::akStringImp, SAddStartingBonusDlgText::kNumStrings,
        static TAutoArrayPtr<char> pAutoTextBuf(new char[size]);)
    LOAD_TEXT_GROUP(SEditStartingHeroOptionDlgText::akStringImp, SEditStartingHeroOptionDlgText::kNumStrings,
        static TAutoArrayPtr<char> pAutoTextBuf(new char[size]);)
    LOAD_TEXT_GROUP(SNewCampaignDlgText::akStringImp, SNewCampaignDlgText::kNumStrings,
        static TAutoArrayPtr<char> pAutoTextBuf(new char[size]);)
    LOAD_TEXT_GROUP(SScenarioPropsCrossoverPageText::akStringImp, SScenarioPropsCrossoverPageText::kNumStrings,
        static TAutoArrayPtr<char> pAutoTextBuf(new char[size]);)
    LOAD_TEXT_GROUP(SScenarioPropsGeneralPageText::akStringImp, SScenarioPropsGeneralPageText::kNumStrings,
        static TAutoArrayPtr<char> pAutoTextBuf(new char[size]);)
    LOAD_TEXT_GROUP(SScenarioPropsProloguePageText::akStringImp, SScenarioPropsProloguePageText::kNumStrings,
        static TAutoArrayPtr<char> pAutoTextBuf(new char[size]);)
    LOAD_TEXT_GROUP(SScenarioPropsStartingOptionsPageText::akStringImp, SScenarioPropsStartingOptionsPageText::kNumStrings,
        static TAutoArrayPtr<char> pAutoTextBuf(new char[size]);)
    LOAD_TEXT_GROUP(SMainMenuText::akStringImp, SMainMenuText::kNumStrings,
        static TAutoArrayPtr<char> pAutoTextBuf(new char[size]);)
    LOAD_TEXT_GROUP(SFileMenuText::akStringImp, SFileMenuText::kNumStrings,
        static TAutoArrayPtr<char> pAutoTextBuf(new char[size]);)
    LOAD_TEXT_GROUP(SEditMenuText::akStringImp, SEditMenuText::kNumStrings,
        static TAutoArrayPtr<char> pAutoTextBuf(new char[size]);)
    LOAD_TEXT_GROUP(SHelpMenuText::akStringImp, SHelpMenuText::kNumStrings,
        static TAutoArrayPtr<char> pAutoTextBuf(new char[size]);)
}

#undef LOAD_TEXT_GROUP

// Each cleanup tests its buffer's ownership byte and deletes its pointer at +4; the
// DATA claims above identify the same initialization stores.
