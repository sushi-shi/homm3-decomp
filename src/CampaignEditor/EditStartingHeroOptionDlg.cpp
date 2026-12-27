// The dialog for one starting hero choice of a scenario's starting options.
#include "CampaignEditor/common.h"

#include "Editor/Player.h"
#include "CampaignEditor/Campaign.h"
#include "CampaignEditor/CampaignEditorText.h"
#include "CampaignEditor/DialogUtil.h"
#include "CampaignEditor/EditStartingHeroOptionDlg.h"

TEditStartingHeroOptionDlg::TEditStartingHeroOptionDlg(const TScenario* pScenario, const THeroMask& heroes,
                                                       bool bRandomHeroAllowed)
    : Dialog(TEditStartingHeroOptionDlg::IDD), _m_pScenario(pScenario), _m_heroes(heroes),
      _m_bRandomHeroAllowed(bRandomHeroAllowed)
{
    _initPlayers();
    i32 player = 0;
    while (!_m_players[player])
        player++;
    i32 hero;
    if (_m_bRandomHeroAllowed) {
        hero = TScenarioOptionsStartingHero::kRandomHero;
    } else {
        hero = 0;
        while (!_m_heroes[hero])
            hero++;
    }
    _m_choice = TScenarioOptionsStartingHero::TChoice(hero, player);
}

TEditStartingHeroOptionDlg::TEditStartingHeroOptionDlg(const TScenario* pScenario, const THeroMask& heroes,
                                                       bool bRandomHeroAllowed,
                                                       const TScenarioOptionsStartingHero::TChoice& choice)
    : Dialog(TEditStartingHeroOptionDlg::IDD), _m_pScenario(pScenario), _m_heroes(heroes),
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
    for (u32 player = 0; player < kNumPlayers; player++) {
        const TCampaignScenarioMap::TPlayerInfo& info = _m_pScenario->getMap()->getPlayer(player);
        _m_players[player] = info.isHumanPlayable() && (info.getBGenerateHeroAtMainTown() || info.getBHasRandomHero());
    }
}

void TEditStartingHeroOptionDlg::onInit()
{
    setText(SEditStartingHeroOptionDlgText::kCaptionStr);
    control(IDOK).setText(kOKStr);
    control(IDCANCEL).setText(kCancelStr);
    control(IDC_HERO_STATIC).setText(SEditStartingHeroOptionDlgText::kStartingHeroNameStaticStr);
    control(IDC_PLAYER_STATIC).setText(SEditStartingHeroOptionDlgText::kHumanPlayerStaticStr);
    Dialog::onInit();
    if (_m_bRandomHeroAllowed)
        _m_heroCombo.setItemData(_m_heroCombo.add(kRandomHeroStr), TScenarioOptionsStartingHero::kRandomHero);
    for (i32 hero = 0; hero < TCampaignScenarioMap::kNumHeroes; hero++) {
        if (_m_heroes[hero]) {
            i32 item = _m_heroCombo.add(_m_pScenario->getMap()->getHeroName(hero));
            _m_heroCombo.setItemData(item, hero);
        }
    }
    _m_heroCombo.select(_m_heroCombo.itemWith(getHero()));
    for (u32 player = 0; player < kNumPlayers; player++) {
        if (_m_players[player])
            _m_playerCombo.setItemData(_m_playerCombo.add(akPlayerTraits[player].m_pName), player);
    }
    _m_playerCombo.select(_m_playerCombo.itemWith(getPlayer()));
}

void TEditStartingHeroOptionDlg::onOK()
{
    Dialog::onOK();
    i32 hero = _m_heroCombo.itemData(_m_heroCombo.selected());
    i32 player = _m_playerCombo.selectedData(getPlayer());
    _m_choice = TScenarioOptionsStartingHero::TChoice(hero, player);
}
