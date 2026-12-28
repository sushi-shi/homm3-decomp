// The teams page of the map specifications sheet: whether the map has teams,
// how many, and a row of team radios per player. The focused row's player
// label draws a focus rectangle.
//
//     [x] enable teams
//     +- number of teams -------------+
//     | (o)2 ( )3 ( )4 ( )5 ( )6 ( )7 |
//     +-------------------------------+
//     +- team assignments ---------------------------+
//     | team number      1   2   3   4   5   6   7   |
//     | player 1 label  (o) ( ) ( ) ( ) ( ) ( ) ( )  |
//     | player 2 label  ( ) (o) ( ) ( ) ( ) ( ) ( )  |
//     | ...                                          |
//     | player 8 label  ( ) ( ) ( ) ( ) ( ) ( ) ( )  |
//     +----------------------------------------------+
#ifndef HOMM3_EDITOR_MAPSPECSTEAMSPAGE_H
#define HOMM3_EDITOR_MAPSPECSTEAMSPAGE_H

#include "fixed_ints.h"
#include "Dialogs/Dialog.h"
#include "Editor/GameMap.h"
#include "Editor/resource.h"

class TMapSpecsTeamsPage : public dialogs::Page {
public:
    enum { s_kNumNumTeamsRadios = TTeamInfo::s_kMaxTeams - TTeamInfo::s_kMinTeams + 1 };

    TMapSpecsTeamsPage(const TGameMap& oldMap, TGameMap& newMap);

    bool wasModified() const { return _m_bModified; }

    enum { IDD = IDD_MAP_SPECS_TEAMS };
    dialogs::Text& _m_teamNumberStatic = get<dialogs::Text>(IDC_TEAM_NUMBER_STATIC);
    dialogs::Control& _m_teamAssignmentsGroup = control(IDC_TEAM_ASSIGNMENTS_STATIC);
    dialogs::Control& _m_numTeamsGroup = control(IDC_NUM_TEAMS_STATIC);
    dialogs::Button& _m_enableTeamsCheck = get<dialogs::Button>(IDC_ENABLE_TEAMS_CHECK);
    // The radio data: each player's team, and the number of teams less two
    // (the first number radio is two teams); -1 checks no radio.
    i32 _m_aPlayerTeam[kNumPlayers];
    i32 _m_numTeams;

    void onInit() override;
    void onOK() override;

protected:
    void OnEnableTeamsCheck();
    void OnNumTeamsRadio();

private:
    void _onPlayerTeamRadio(u32 player);
    void _onSetFocusPlayerTeamRadio(u32 player);
    void _onKillFocusPlayerTeamRadio(u32 player);
    void _onPlayerStatic(u32 player);
    void _disableTeamControls();

    // The controls of a player's row: the label and the radio of each team.
    dialogs::Text& _playerStatic(u32 player);
    dialogs::Button& _teamRadio(u32 player, u32 team);

    const TGameMap& _m_oldMap;
    TGameMap& _m_newMap;
    bool _m_bModified;
};

#endif
