// CampaignEditorText.cpp - the campaign editor's text strings: CmpEditr.txt's
// general strings, then one group per dialog, page and menu, each after its
// heading line.
#include "CampaignEditor/stdafx.h"
#include "CampaignEditor/common.h"

#include <string.h>

#include "exceptions.h"
#include "ownership.h"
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
const char* const& kDisplayDepthErrorStr = akGeneralStringImp[5];
const char* const& kDebugBuildStr = akGeneralStringImp[6];
const char* const& kReleaseBuildStr = akGeneralStringImp[7];
const char* const& kOKStr = akGeneralStringImp[8];
const char* const& kAboutCaptionStr = akGeneralStringImp[9];
const char* const& kPlayerNameFmtStr = akGeneralStringImp[10];
const char* const& kRandomTownStr = akGeneralStringImp[11];
const char* const& kMapInvalidFmtStr = akGeneralStringImp[12];
const char* const& kMapUnplayableFmtStr = akGeneralStringImp[13];
const char* const& kMapInvalidVersionFmtStr = akGeneralStringImp[14];
const char* const& kMapOldVersionFmtStr = akGeneralStringImp[15];
const char* const& kInvalidCampaignVersionFmtStr = akGeneralStringImp[16];
const char* const& kInvalidCampaignFileStr = akGeneralStringImp[17];
const char* const& kFileExistsFmtStr = akGeneralStringImp[18];
const char* const& kPropertiesStr = akGeneralStringImp[19];
const char* const& kMostPowerfulHeroStr = akGeneralStringImp[20];
const char* const& kGeneratedHeroStr = akGeneralStringImp[21];
const char* const& kAndStr = akGeneralStringImp[22];
const char* const& kRandomHeroStr = akGeneralStringImp[23];
const char* const& kNoneStr = akGeneralStringImp[24];
const char* const& kEasyStr = akGeneralStringImp[25];
const char* const& kNormalStr = akGeneralStringImp[26];
const char* const& kHardStr = akGeneralStringImp[27];
const char* const& kExpertStr = akGeneralStringImp[28];
const char* const& kImpossibleStr = akGeneralStringImp[29];
const char* const& kMapFileFilterStr = akGeneralStringImp[30];
const char* const& kPrologueStr = akGeneralStringImp[31];
const char* const& kHasPrologueStr = akGeneralStringImp[32];
const char* const& kEpilogueStr = akGeneralStringImp[33];
const char* const& kHasEpilogueStr = akGeneralStringImp[34];
const char* const& kScenarioPropsSheetCaptionStr = akGeneralStringImp[35];
const char* const& kSpellBonusFmtStr = akGeneralStringImp[36];
const char* const& kGiveBonusFmtStr = akGeneralStringImp[37];
const char* const& kBuildBonusFmtStr = akGeneralStringImp[38];
const char* const& kReceiveBonusFmtStr = akGeneralStringImp[39];
const char* const& kCancelStr = akGeneralStringImp[40];
const char* const& kHelpStr = akGeneralStringImp[41];
const char* const& kTextFileFilterStr = akGeneralStringImp[42];
const char* const& kImportFailedFmtStr = akGeneralStringImp[43];
const char* const& kImportSucceededFmtStr = akGeneralStringImp[44];
const char* const& kNameStr = akGeneralStringImp[45];
const char* const& kDescriptionStr = akGeneralStringImp[46];
const char* const& kRightClickTextStr = akGeneralStringImp[47];
const char* const& kPrologueTextStr = akGeneralStringImp[48];
const char* const& kEpilogueTextStr = akGeneralStringImp[49];

namespace SCampaignPropsDlgText {
namespace {
const char* akStringImp[kNumStrings];
}
const char* const& kCaptionStr = akStringImp[0];
const char* const& kMapStaticStr = akStringImp[1];
const char* const& kNameStaticStr = akStringImp[2];
const char* const& kDescriptionStaticStr = akStringImp[3];
const char* const& kDifficultyChoiceCheckStr = akStringImp[4];
const char* const& kMusicStaticStr = akStringImp[5];
const char* const& kVersionGroupStr = akStringImp[6];
const char* const& kArmageddonsBladeRadioStr = akStringImp[7];
const char* const& kShadowOfDeathRadioStr = akStringImp[8];
}

namespace SEditCrossoverScenarioOptionDlgText {
namespace {
const char* akStringImp[kNumStrings];
}
const char* const& kCaptionStr = akStringImp[0];
const char* const& kScenarioStaticStr = akStringImp[1];
const char* const& kPlayerStaticStr = akStringImp[2];
}

namespace SEditStartingBonusDlgText {
namespace {
const char* akStringImp[kNumStrings];
}
const char* const& kCaptionStr = akStringImp[0];
const char* const& kTypeStaticStr = akStringImp[1];
const char* const& kSpellRadioStr = akStringImp[2];
const char* const& kCreatureRadioStr = akStringImp[3];
const char* const& kBuildingRadioStr = akStringImp[4];
const char* const& kArtifactRadioStr = akStringImp[5];
const char* const& kSpellScrollRadioStr = akStringImp[6];
const char* const& kPrimarySkillRadioStr = akStringImp[7];
const char* const& kSecondarySkillRadioStr = akStringImp[8];
const char* const& kResourceRadioStr = akStringImp[9];
const char* const& kRecipientStaticStr = akStringImp[10];
const char* const& kArtifactStaticStr = akStringImp[11];
const char* const& kCreatureStaticStr = akStringImp[12];
const char* const& kQuantityStaticStr = akStringImp[13];
const char* const& kBuildingStaticStr = akStringImp[14];
const char* const& kSpellStaticStr = akStringImp[15];
const char* const& kAttackStaticStr = akStringImp[16];
const char* const& kDefenseStaticStr = akStringImp[17];
const char* const& kSpellPowerStaticStr = akStringImp[18];
const char* const& kKnowledgeStaticStr = akStringImp[19];
const char* const& kSecondarySkillStaticStr = akStringImp[20];
const char* const& kMasteryStaticStr = akStringImp[21];
const char* const& kResourceStaticStr = akStringImp[22];
}

namespace SEditStartingHeroOptionDlgText {
namespace {
const char* akStringImp[kNumStrings];
}
const char* const& kCaptionStr = akStringImp[0];
const char* const& kHeroStaticStr = akStringImp[1];
const char* const& kPlayerStaticStr = akStringImp[2];
}

namespace SNewCampaignDlgText {
namespace {
const char* akStringImp[kNumStrings];
}
const char* const& kCaptionStr = akStringImp[0];
const char* const& kMapStaticStr = akStringImp[1];
const char* const& kVersionGroupStr = akStringImp[2];
const char* const& kArmageddonsBladeRadioStr = akStringImp[3];
const char* const& kShadowOfDeathRadioStr = akStringImp[4];
}

namespace SScenarioPropsCrossoverPageText {
namespace {
const char* akStringImp[kNumStrings];
}
const char* const& kCaptionStr = akStringImp[0];
const char* const& kRetainStaticStr = akStringImp[1];
const char* const& kExperienceCheckStr = akStringImp[2];
const char* const& kPrimarySkillsCheckStr = akStringImp[3];
const char* const& kSecondarySkillsCheckStr = akStringImp[4];
const char* const& kSpellsCheckStr = akStringImp[5];
const char* const& kArtifactsCheckStr = akStringImp[6];
const char* const& kCreaturesStaticStr = akStringImp[7];
const char* const& kAllButtonStr = akStringImp[8];
const char* const& kNoneButtonStr = akStringImp[9];
const char* const& kArtifactsStaticStr = akStringImp[10];
}

namespace SScenarioPropsGeneralPageText {
namespace {
const char* akStringImp[kNumStrings];
}
const char* const& kCaptionStr = akStringImp[0];
const char* const& kRegionNameStaticStr = akStringImp[1];
const char* const& kRegionColorStaticStr = akStringImp[2];
const char* const& kScenarioNameStaticStr = akStringImp[3];
const char* const& kMapFileGroupStr = akStringImp[4];
const char* const& kImportButtonStr = akStringImp[5];
const char* const& kRefreshButtonStr = akStringImp[6];
const char* const& kExportButtonStr = akStringImp[7];
const char* const& kRemoveButtonStr = akStringImp[8];
const char* const& kDifficultyStaticStr = akStringImp[9];
const char* const& kPrerequisitesStaticStr = akStringImp[10];
const char* const& kRegionTextStaticStr = akStringImp[11];
}

namespace SScenarioPropsProloguePageText {
namespace {
const char* akStringImp[kNumStrings];
}
const char* const& kMovieStaticStr = akStringImp[0];
const char* const& kMusicStaticStr = akStringImp[1];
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
const char* const& kPlayerStaticStr = akStringImp[5];
const char* const& kOptionsStaticStr = akStringImp[6];
const char* const& kAddButtonStr = akStringImp[7];
const char* const& kEditButtonStr = akStringImp[8];
const char* const& kRemoveButtonStr = akStringImp[9];
const char* const& kScenarioColumnStr = akStringImp[10];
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
const char* const& kExportMapsStr = akStringImp[7];
const char* const& kRecentFilesStr = akStringImp[8];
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
const char* const& kAboutStr = akStringImp[1];
}

#define LOAD_TEXT_GROUP(apStrings, numStrings, pBuffer, bufferDeclaration)               \
    {                                                                                    \
        size_t size = 0;                                                                 \
        unsigned int i;                                                                  \
        for (i = 0; i < numStrings; i++)                                                 \
            size += getTextLength(pText->GetText(baseID + i)) + 1;                       \
        bufferDeclaration                                                                \
        char* p = pBuffer.get();                                                         \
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

void SText::initialize()
{
    TResourcePtr<TTextResource> pText(ResourceManager::GetText("CmpEditr.txt"));
    if (pText.get() == NULL)
        throw TRuntimeError();
    unsigned int baseID = 2;
    LOAD_TEXT_GROUP(akGeneralStringImp, kNumGeneralStrings, pGeneralTexts,
        static TAutoArrayPtr<char> pGeneralTexts(new char[size]);)
    LOAD_TEXT_GROUP(SCampaignPropsDlgText::akStringImp, SCampaignPropsDlgText::kNumStrings, pCampaignPropsDlgTexts,
        static TAutoArrayPtr<char> pCampaignPropsDlgTexts(new char[size]);)
    LOAD_TEXT_GROUP(SEditCrossoverScenarioOptionDlgText::akStringImp, SEditCrossoverScenarioOptionDlgText::kNumStrings, pEditCrossoverScenarioOptionDlgTexts,
        static TAutoArrayPtr<char> pEditCrossoverScenarioOptionDlgTexts(new char[size]);)
    LOAD_TEXT_GROUP(SEditStartingBonusDlgText::akStringImp, SEditStartingBonusDlgText::kNumStrings, pEditStartingBonusDlgTexts,
        static TAutoArrayPtr<char> pEditStartingBonusDlgTexts(new char[size]);)
    LOAD_TEXT_GROUP(SEditStartingHeroOptionDlgText::akStringImp, SEditStartingHeroOptionDlgText::kNumStrings, pEditStartingHeroOptionDlgTexts,
        static TAutoArrayPtr<char> pEditStartingHeroOptionDlgTexts(new char[size]);)
    LOAD_TEXT_GROUP(SNewCampaignDlgText::akStringImp, SNewCampaignDlgText::kNumStrings, pNewCampaignDlgTexts,
        static TAutoArrayPtr<char> pNewCampaignDlgTexts(new char[size]);)
    LOAD_TEXT_GROUP(SScenarioPropsCrossoverPageText::akStringImp, SScenarioPropsCrossoverPageText::kNumStrings, pScenarioPropsCrossoverPageTexts,
        static TAutoArrayPtr<char> pScenarioPropsCrossoverPageTexts(new char[size]);)
    LOAD_TEXT_GROUP(SScenarioPropsGeneralPageText::akStringImp, SScenarioPropsGeneralPageText::kNumStrings, pScenarioPropsGeneralPageTexts,
        static TAutoArrayPtr<char> pScenarioPropsGeneralPageTexts(new char[size]);)
    LOAD_TEXT_GROUP(SScenarioPropsProloguePageText::akStringImp, SScenarioPropsProloguePageText::kNumStrings, pScenarioPropsProloguePageTexts,
        static TAutoArrayPtr<char> pScenarioPropsProloguePageTexts(new char[size]);)
    LOAD_TEXT_GROUP(SScenarioPropsStartingOptionsPageText::akStringImp, SScenarioPropsStartingOptionsPageText::kNumStrings, pScenarioPropsStartingOptionsPageTexts,
        static TAutoArrayPtr<char> pScenarioPropsStartingOptionsPageTexts(new char[size]);)
    LOAD_TEXT_GROUP(SMainMenuText::akStringImp, SMainMenuText::kNumStrings, pMainMenuTexts,
        static TAutoArrayPtr<char> pMainMenuTexts(new char[size]);)
    LOAD_TEXT_GROUP(SFileMenuText::akStringImp, SFileMenuText::kNumStrings, pFileMenuTexts,
        static TAutoArrayPtr<char> pFileMenuTexts(new char[size]);)
    LOAD_TEXT_GROUP(SEditMenuText::akStringImp, SEditMenuText::kNumStrings, pEditMenuTexts,
        static TAutoArrayPtr<char> pEditMenuTexts(new char[size]);)
    LOAD_TEXT_GROUP(SHelpMenuText::akStringImp, SHelpMenuText::kNumStrings, pHelpMenuTexts,
        static TAutoArrayPtr<char> pHelpMenuTexts(new char[size]);)
}

#undef LOAD_TEXT_GROUP

// Each cleanup tests its buffer's ownership byte and deletes its pointer at +4.
