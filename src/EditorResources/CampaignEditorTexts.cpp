// The blocks of CmpEditr.txt in the order in which SText::initialize of
// CampaignEditorText.cpp reads them.
#include "CampaignEditor/CampaignEditorText.h"
#include "EditorResources/EditorTexts.h"
#include "TextBlocks.h"

namespace editorresources {

const std::vector<TextBlock>& campaignEditorTextBlocks()
{
    static const std::vector<TextBlock> blocks = placed({
        { "General", kNumGeneralStrings },
        { "Campaign Properties Dialog", SCampaignPropsDlgText::kNumStrings },
        { "Edit Hero Crossover Option Dialog", SEditCrossoverScenarioOptionDlgText::kNumStrings },
        { "Edit Starting Bonus Type Dialog", SAddStartingBonusDlgText::kNumStrings },
        { "Edit Starting Hero Option Dialog", SEditStartingHeroOptionDlgText::kNumStrings },
        { "New Campaign Dialog", SNewCampaignDlgText::kNumStrings },
        { "Scenario Properties Crossover Page", SScenarioPropsCrossoverPageText::kNumStrings },
        { "Scenario Properties General Page", SScenarioPropsGeneralPageText::kNumStrings },
        { "Scenario Properties Prologue Page", SScenarioPropsProloguePageText::kNumStrings },
        { "Scenario Properties Starting Options Page", SScenarioPropsStartingOptionsPageText::kNumStrings },
        { "Main Menu Text", SMainMenuText::kNumStrings },
        { "File Menu", SFileMenuText::kNumStrings },
        { "Edit Menu", SEditMenuText::kNumStrings },
        { "Help Menu", SHelpMenuText::kNumStrings },
    });
    return blocks;
}

}
