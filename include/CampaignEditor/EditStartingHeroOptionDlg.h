// The dialog that picks one starting hero choice of a scenario's starting
// options: the hero, among the heroes the caller allows or a random one
// when allowed, and the player who starts with it, among the players whose
// part of the map can start with a hero.
#ifndef HOMM3_CAMPAIGN_EDITOR_EDITSTARTINGHEROOPTIONDLG_H
#define HOMM3_CAMPAIGN_EDITOR_EDITSTARTINGHEROOPTIONDLG_H

#include <bitset>

#include "fixed_ints.h"
#include "Editor/Player.h"
#include "CampaignEditor/Campaign.h"
#include "CampaignEditor/resource.h"
#include "Dialogs/Dialog.h"

class TEditStartingHeroOptionDlg : public dialogs::Dialog {
public:
    typedef std::bitset<TCampaignScenarioMap::kNumHeroes> THeroMask;

    // A new choice: the random hero when allowed, else the first allowed
    // hero, for the first player that can start with one.
    TEditStartingHeroOptionDlg(const TScenario* pScenario, const THeroMask& heroes, bool bRandomHeroAllowed);
    // An existing choice, whose hero the list offers besides the allowed ones.
    TEditStartingHeroOptionDlg(const TScenario* pScenario, const THeroMask& heroes, bool bRandomHeroAllowed,
                               const TScenarioOptionsStartingHero::TChoice& choice);

    i32 getHero() const { return _m_choice.getHero(); }
    i32 getPlayer() const { return _m_choice.getPlayer(); }

    enum { IDD = IDD_EDIT_STARTING_HERO_OPTION };
    dialogs::Combo& _m_playerCombo = get<dialogs::Combo>(IDC_PLAYER_COMBO);
    dialogs::Combo& _m_heroCombo = get<dialogs::Combo>(IDC_HERO_COMBO);

protected:
    void onInit() override;
    void onOK() override;

private:
    void _initPlayers();

    const TScenario* _m_pScenario;
    THeroMask _m_heroes;
    bool _m_bRandomHeroAllowed;
    TScenarioOptionsStartingHero::TChoice _m_choice;
    TPlayerMask _m_players;
};

#endif
