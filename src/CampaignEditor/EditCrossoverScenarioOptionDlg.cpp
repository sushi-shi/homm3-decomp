// EditCrossoverScenarioOptionDlg.cpp - one crossover choice of a scenario's
// starting options (h3ccmped 0x41d640..0x41e210).
#include "CampaignEditor/stdafx.h"
#include "CampaignEditor/common.h"

#include "va.h"
#include "campaignmap.h"
#include "Editor/FormattedString.h"
#include "Editor/Player.h"
#include "CampaignEditor/Campaign.h"
#include "CampaignEditor/CampaignEditorText.h"
#include "CampaignEditor/EditCrossoverScenarioOptionDlg.h"

VA(0x0041d680, 0x1a5)
TEditCrossoverScenarioOptionDlg::TEditCrossoverScenarioOptionDlg(CWnd* pParent, const TCampaign* pCampaign,
                                                                 const vector<bool>& abScenarioAllowed,
                                                                 const TPlayerMask& players)
    : CDialog(TEditCrossoverScenarioOptionDlg::IDD, pParent), _m_pCampaign(pCampaign),
      _m_abScenarioAllowed(abScenarioAllowed), _m_players(players)
{
    int scenario = 0;
    while (!_m_abScenarioAllowed[scenario])
        scenario++;
    int player = 0;
    while (!_m_players[player])
        player++;
    _m_choice = TScenarioOptionsCrossoverScenario::TChoice(scenario, player);
}

VA_COMPGEN(0x0041d9a0, 0x1e, SCALAR_DELETING_DTOR, TEditCrossoverScenarioOptionDlg)
VA_COMPGEN(0x0041d9c0, 0x86, IMPLICIT_DTOR, TEditCrossoverScenarioOptionDlg)

VA(0x0041da50, 0x1e6)
TEditCrossoverScenarioOptionDlg::TEditCrossoverScenarioOptionDlg(
    CWnd* pParent, const TCampaign* pCampaign, const vector<bool>& abScenarioAllowed, const TPlayerMask& players,
    const TScenarioOptionsCrossoverScenario::TChoice& choice)
    : CDialog(TEditCrossoverScenarioOptionDlg::IDD, pParent), _m_pCampaign(pCampaign),
      _m_abScenarioAllowed(abScenarioAllowed), _m_players(players), _m_choice(choice)
{
    _m_abScenarioAllowed[_m_choice.getScenario()] = true;
    _m_players[_m_choice.getPlayer()] = true;
}

VA(0x0041dc40, 0x2e)
void TEditCrossoverScenarioOptionDlg::DoDataExchange(CDataExchange* pDX)
{
    DDX_Control(pDX, IDC_PLAYER_COMBO, _m_playerCombo);
    DDX_Control(pDX, IDC_SCENARIO_COMBO, _m_scenarioCombo);
}

VA(0x0041dc70, 0x6)
BEGIN_MESSAGE_MAP(TEditCrossoverScenarioOptionDlg, CDialog)
    ON_WM_CREATE()
END_MESSAGE_MAP()

VA(0x0041dc80, 0x28)
int TEditCrossoverScenarioOptionDlg::OnCreate(LPCREATESTRUCT lpCreateStruct)
{
    if (CDialog::OnCreate(lpCreateStruct) == -1)
        return -1;
    SetWindowText(SEditCrossoverScenarioOptionDlgText::kCaptionStr);
    return 0;
}

// Retail checks the current map's region count on entry and after each
// iteration, re-reading the campaign type each time. The entry test loads the
// count into a register (`mov eax,[eax+4]; cmp eax,ebx`) where the count in
// the for condition compares memory (`cmp [eax+4],ebx`, 99.26%); the count
// named in the body and tested before the work gives retail's load (100%,
// the pre-cleanup form restored by lane HG 2026-12-05). The test written
// inline in the body (no local) or with its operands swapped (98.91%) does
// not. The campaign editor has no native record to decide the spelling.
// FLAGGED FOR CLEANUP (accepted for 100%): the region count named in the loop body and tested by a break.
VA(0x0041dcb0, 0x2c0)
BOOL TEditCrossoverScenarioOptionDlg::OnInitDialog()
{
    GetDlgItem(IDOK)->SetWindowText(kOKStr);
    GetDlgItem(IDCANCEL)->SetWindowText(kCancelStr);
    GetDlgItem(ID_HELP)->SetWindowText(kHelpStr);
    GetDlgItem(IDC_SCENARIO_STATIC)->SetWindowText(SEditCrossoverScenarioOptionDlgText::kScenarioStaticStr);
    GetDlgItem(IDC_PLAYER_STATIC)->SetWindowText(SEditCrossoverScenarioOptionDlgText::kHumanPlayerStaticStr);
    CDialog::OnInitDialog();
    for (unsigned int scenario = 0; ; scenario++) {
        unsigned int numRegions = getNumRegions(_m_pCampaign->getMapTraits());
        if (scenario >= numRegions)
            break;
        if (_m_abScenarioAllowed[scenario]) {
            const TCampaignScenarioMap* pMap = _m_pCampaign->getScenario(scenario).getMap();
            int item = _m_scenarioCombo.AddString(
                TFormattedString("%s - %s", pMap->m_name.c_str(),
                                 _m_pCampaign->getMapTraits().m_akRegionTraits[scenario].m_name));
            _m_scenarioCombo.SetItemData(item, scenario);
        }
    }
    int item;
    for (item = 0; _m_scenarioCombo.GetItemData(item) != getScenario(); item++)
        ;
    _m_scenarioCombo.SetCurSel(item);
    for (unsigned int player = 0; player < kNumPlayers; player++) {
        if (_m_players[player])
            _m_playerCombo.SetItemData(_m_playerCombo.AddString(akPlayerTraits[player].m_pName), player);
    }
    for (item = 0; _m_playerCombo.GetItemData(item) != getPlayer(); item++)
        ;
    _m_playerCombo.SetCurSel(item);
    return TRUE;
}

VA(0x0041e0e0, 0x62)
void TEditCrossoverScenarioOptionDlg::OnOK()
{
    CDialog::OnOK();
    int scenario = _m_scenarioCombo.GetItemData(_m_scenarioCombo.GetCurSel());
    int player = _m_playerCombo.GetItemData(_m_playerCombo.GetCurSel());
    _m_choice = TScenarioOptionsCrossoverScenario::TChoice(scenario, player);
}
