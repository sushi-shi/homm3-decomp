// The new map dialog: the new map's version, size and levels, and the random
// map generator's settings, shown only while the generate check is set.
#ifndef HOMM3_EDITOR_NEWMAPDLG_H
#define HOMM3_EDITOR_NEWMAPDLG_H

#include "fixed_ints.h"
#include "Dialogs/Dialog.h"
#include "Editor/MapDoc.h"
#include "Editor/resource.h"

class TNewMapDlg : public dialogs::Dialog {
public:
    explicit TNewMapDlg(const TMapDoc::TNewMapParams& params);

    const TMapDoc::TNewMapParams& getParams() const { return _m_params; }

    enum { IDD = IDD_NEW_MAP };

protected:
    void onInit() override;
    void onOK() override;

private:
    void OnSelchangeHumanPlayersCombo();
    void OnSelchangeComputerPlayersCombo();
    void OnGenerateRandomMapCheck();

    i32 _getMaxComputerPlayerCount() const;

    dialogs::Button& _m_randomMapCheck = get<dialogs::Button>(IDC_GENERATE_RANDOM_MAP_CHECK);
    dialogs::Combo& _m_computerTeamsCombo = get<dialogs::Combo>(IDC_COMPUTER_TEAMS_COMBO);
    dialogs::Combo& _m_humanTeamsCombo = get<dialogs::Combo>(IDC_HUMAN_TEAMS_COMBO);
    dialogs::Combo& _m_computerPlayersCombo = get<dialogs::Combo>(IDC_COMPUTER_PLAYERS_COMBO);
    dialogs::Combo& _m_humanPlayersCombo = get<dialogs::Combo>(IDC_HUMAN_PLAYERS_COMBO);
    i32 _m_size;
    i32 _m_bTwoLevel;
    i32 _m_version;
    i32 _m_waterContent;
    i32 _m_monsterStrength;
    TMapDoc::TNewMapParams _m_params;
};

#endif
