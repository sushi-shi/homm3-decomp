// The dialog for one crossover choice of a scenario's starting options.
#include "CampaignEditor/common.h"

#include "campaignmap.h"
#include "Editor/FormattedStdString.h"
#include "Editor/Player.h"
#include "CampaignEditor/Campaign.h"
#include "CampaignEditor/CampaignEditorText.h"
#include "CampaignEditor/EditCrossoverScenarioOptionDlg.h"

TEditCrossoverScenarioOptionDlg::TEditCrossoverScenarioOptionDlg(const TCampaign* pCampaign,
                                                                 const vector<bool>& abScenarioAllowed,
                                                                 const TPlayerMask& players)
    : Dialog(TEditCrossoverScenarioOptionDlg::IDD), _m_pCampaign(pCampaign),
      _m_abScenarioAllowed(abScenarioAllowed), _m_players(players)
{
    i32 scenario = 0;
    while (!_m_abScenarioAllowed[scenario])
        scenario++;
    i32 player = 0;
    while (!_m_players[player])
        player++;
    _m_choice = TScenarioOptionsCrossoverScenario::TChoice(scenario, player);
}

TEditCrossoverScenarioOptionDlg::TEditCrossoverScenarioOptionDlg(
    const TCampaign* pCampaign, const vector<bool>& abScenarioAllowed, const TPlayerMask& players,
    const TScenarioOptionsCrossoverScenario::TChoice& choice)
    : Dialog(TEditCrossoverScenarioOptionDlg::IDD), _m_pCampaign(pCampaign),
      _m_abScenarioAllowed(abScenarioAllowed), _m_players(players), _m_choice(choice)
{
    _m_abScenarioAllowed[_m_choice.getScenario()] = true;
    _m_players[_m_choice.getPlayer()] = true;
}

// List the allowed scenarios as "map - region" and the allowed players, and
// select the choice's.
void TEditCrossoverScenarioOptionDlg::onInit()
{
    setText(SEditCrossoverScenarioOptionDlgText::kCaptionStr);
    control(IDOK).setText(kOKStr);
    control(IDCANCEL).setText(kCancelStr);
    control(IDC_SCENARIO_STATIC).setText(SEditCrossoverScenarioOptionDlgText::kScenarioStaticStr);
    control(IDC_PLAYER_STATIC).setText(SEditCrossoverScenarioOptionDlgText::kHumanPlayerStaticStr);
    Dialog::onInit();
    for (i32 scenario = 0; scenario < getNumRegions(_m_pCampaign->getMapTraits()); scenario++) {
        if (_m_abScenarioAllowed[scenario]) {
            const TCampaignScenarioMap* pMap = _m_pCampaign->getScenario(scenario).getMap();
            i32 item = _m_scenarioCombo.add(
                TFormattedStdString("%s - %s", pMap->m_name.c_str(),
                                    _m_pCampaign->getMapTraits().m_akRegionTraits[scenario].m_name));
            _m_scenarioCombo.setItemData(item, scenario);
        }
    }
    _m_scenarioCombo.select(_m_scenarioCombo.itemWith(getScenario()));
    for (u32 player = 0; player < kNumPlayers; player++) {
        if (_m_players[player])
            _m_playerCombo.setItemData(_m_playerCombo.add(akPlayerTraits[player].m_pName), player);
    }
    _m_playerCombo.select(_m_playerCombo.itemWith(getPlayer()));
}

void TEditCrossoverScenarioOptionDlg::onOK()
{
    Dialog::onOK();
    i32 scenario = _m_scenarioCombo.itemData(_m_scenarioCombo.selected());
    i32 player = _m_playerCombo.itemData(_m_playerCombo.selected());
    _m_choice = TScenarioOptionsCrossoverScenario::TChoice(scenario, player);
}
