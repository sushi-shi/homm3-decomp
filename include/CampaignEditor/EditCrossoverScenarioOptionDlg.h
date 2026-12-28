// The dialog that picks one crossover choice of a scenario's starting
// options: the scenario a player's heroes come from, among the scenarios
// the caller allows, and that player, among the players the caller allows.
#ifndef HOMM3_CAMPAIGN_EDITOR_EDITCROSSOVERSCENARIOOPTIONDLG_H
#define HOMM3_CAMPAIGN_EDITOR_EDITCROSSOVERSCENARIOOPTIONDLG_H

#include <vector>

#include "fixed_ints.h"
#include "Editor/Player.h"
#include "CampaignEditor/Campaign.h"
#include "CampaignEditor/resource.h"
#include "Dialogs/Dialog.h"

class TEditCrossoverScenarioOptionDlg : public dialogs::Dialog {
public:
    // A new choice: the first allowed scenario and player.
    TEditCrossoverScenarioOptionDlg(const TCampaign* pCampaign, const std::vector<bool>& abScenarioAllowed,
                                    const TPlayerMask& players);
    // An existing choice, which the lists offer besides the allowed ones.
    TEditCrossoverScenarioOptionDlg(const TCampaign* pCampaign, const std::vector<bool>& abScenarioAllowed,
                                    const TPlayerMask& players,
                                    const TScenarioOptionsCrossoverScenario::TChoice& choice);

    i32 getScenario() const { return _m_choice.getScenario(); }
    i32 getPlayer() const { return _m_choice.getPlayer(); }

    enum { IDD = IDD_EDIT_CROSSOVER_SCENARIO_OPTION };
    dialogs::Combo& _m_playerCombo = get<dialogs::Combo>(IDC_PLAYER_COMBO);
    dialogs::Combo& _m_scenarioCombo = get<dialogs::Combo>(IDC_SCENARIO_COMBO);

protected:
    void onInit() override;
    void onOK() override;

private:
    const TCampaign* _m_pCampaign;
    std::vector<bool> _m_abScenarioAllowed;
    TPlayerMask _m_players;
    TScenarioOptionsCrossoverScenario::TChoice _m_choice;
};

#endif
