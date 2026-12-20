// The dialog for one starting hero choice of a scenario's starting options.
#include "CampaignEditor/stdafx.h"
#include "CampaignEditor/common.h"

#include "va.h"
#include "Editor/Player.h"
#include "CampaignEditor/Campaign.h"
#include "CampaignEditor/CampaignEditorText.h"
#include "CampaignEditor/EditStartingHeroOptionDlg.h"

TEditStartingHeroOptionDlg::TEditStartingHeroOptionDlg(CWnd* pParent, const TScenario* pScenario,
                                                       const THeroMask& heroes, bool bRandomHeroAllowed)
    : CDialog(TEditStartingHeroOptionDlg::IDD, pParent), _m_pScenario(pScenario), _m_heroes(heroes),
      _m_bRandomHeroAllowed(bRandomHeroAllowed)
{
    _initPlayers();
    int player = 0;
    while (!_m_players[player])
        player++;
    int hero;
    if (_m_bRandomHeroAllowed) {
        hero = TScenarioOptionsStartingHero::kRandomHero;
    } else {
        hero = 0;
        while (!_m_heroes[hero])
            hero++;
    }
    _m_choice = TScenarioOptionsStartingHero::TChoice(hero, player);
}

TEditStartingHeroOptionDlg::TEditStartingHeroOptionDlg(CWnd* pParent, const TScenario* pScenario,
                                                       const THeroMask& heroes, bool bRandomHeroAllowed,
                                                       const TScenarioOptionsStartingHero::TChoice& choice)
    : CDialog(TEditStartingHeroOptionDlg::IDD, pParent), _m_pScenario(pScenario), _m_heroes(heroes),
      _m_bRandomHeroAllowed(bRandomHeroAllowed), _m_choice(choice)
{
    _initPlayers();
    if (_m_choice.getHero() == TScenarioOptionsStartingHero::kRandomHero)
        _m_bRandomHeroAllowed = true;
    else
        _m_heroes[_m_choice.getHero()] = true;
}

// The players whose part of the map is human-playable and gets a hero: one
// generated at the main town or a random one.
void TEditStartingHeroOptionDlg::_initPlayers()
{
    for (unsigned int player = 0; player < kNumPlayers; player++) {
        const TCampaignScenarioMap::TPlayerInfo& info = _m_pScenario->getMap()->getPlayer(player);
        _m_players[player] = info.isHumanPlayable() && (info.getBGenerateHeroAtMainTown() || info.getBHasRandomHero());
    }
}

void TEditStartingHeroOptionDlg::DoDataExchange(CDataExchange* pDX)
{
    DDX_Control(pDX, IDC_PLAYER_COMBO, _m_playerCombo);
    DDX_Control(pDX, IDC_HERO_COMBO, _m_heroCombo);
}

BEGIN_MESSAGE_MAP(TEditStartingHeroOptionDlg, CDialog)
    ON_WM_CREATE()
END_MESSAGE_MAP()

int TEditStartingHeroOptionDlg::OnCreate(LPCREATESTRUCT lpCreateStruct)
{
    if (CDialog::OnCreate(lpCreateStruct) == -1)
        return -1;
    SetWindowText(SEditStartingHeroOptionDlgText::kCaptionStr);
    return 0;
}

BOOL TEditStartingHeroOptionDlg::OnInitDialog()
{
    GetDlgItem(IDOK)->SetWindowText(kOKStr);
    GetDlgItem(IDCANCEL)->SetWindowText(kCancelStr);
    GetDlgItem(ID_HELP)->SetWindowText(kHelpStr);
    GetDlgItem(IDC_HERO_STATIC)->SetWindowText(SEditStartingHeroOptionDlgText::kStartingHeroNameStaticStr);
    GetDlgItem(IDC_PLAYER_STATIC)->SetWindowText(SEditStartingHeroOptionDlgText::kHumanPlayerStaticStr);
    CDialog::OnInitDialog();
    if (_m_bRandomHeroAllowed)
        _m_heroCombo.SetItemData(_m_heroCombo.AddString(kRandomHeroStr), TScenarioOptionsStartingHero::kRandomHero);
    for (int hero = 0; hero < TCampaignScenarioMap::kNumHeroes; hero++) {
        if (_m_heroes[hero]) {
            int item = _m_heroCombo.AddString(_m_pScenario->getMap()->getHeroName(hero).c_str());
            _m_heroCombo.SetItemData(item, hero);
        }
    }
    int item;
    for (item = 0; _m_heroCombo.GetItemData(item) != getHero(); item++)
        ;
    _m_heroCombo.SetCurSel(item);
    for (unsigned int player = 0; player < kNumPlayers; player++) {
        if (_m_players[player])
            _m_playerCombo.SetItemData(_m_playerCombo.AddString(akPlayerTraits[player].m_pName), player);
    }
    for (item = 0; _m_playerCombo.GetItemData(item) != getPlayer(); item++)
        ;
    _m_playerCombo.SetCurSel(item);
    return TRUE;
}

void TEditStartingHeroOptionDlg::OnOK()
{
    CDialog::OnOK();
    int hero = _m_heroCombo.GetItemData(_m_heroCombo.GetCurSel());
    int player = _m_playerCombo.GetItemData(_m_playerCombo.GetCurSel());
    _m_choice = TScenarioOptionsStartingHero::TChoice(hero, player);
}
