// The teams page of the map specifications sheet. A team that loses its last
// player takes one from the largest team; enabling teams or changing their
// number deals the present players out evenly in order. Teams need at least
// three present players, and there are always fewer teams than players.
#include "Editor/common.h"

#include <assert.h>

#include "Editor/FormattedStdString.h"
#include "Editor/MapEditorText.h"
#include "Editor/MapSpecsTeamsPage.h"

// The control ids of the player labels, the player rows' team radios and the
// number-of-teams radios.
static const i32 g_playerLabelIds[kNumPlayers] = { IDC_PLAYER1_STATIC, IDC_PLAYER2_STATIC, IDC_PLAYER3_STATIC, IDC_PLAYER4_STATIC, IDC_PLAYER5_STATIC, IDC_PLAYER6_STATIC, IDC_PLAYER7_STATIC, IDC_PLAYER8_STATIC };

static const i32 g_teamRadioIds[kNumPlayers][TTeamInfo::s_kMaxTeams] = {
    { IDC_PLAYER1_TEAM1_RADIO, IDC_PLAYER1_TEAM2_RADIO, IDC_PLAYER1_TEAM3_RADIO, IDC_PLAYER1_TEAM4_RADIO, IDC_PLAYER1_TEAM5_RADIO, IDC_PLAYER1_TEAM6_RADIO, IDC_PLAYER1_TEAM7_RADIO },
    { IDC_PLAYER2_TEAM1_RADIO, IDC_PLAYER2_TEAM2_RADIO, IDC_PLAYER2_TEAM3_RADIO, IDC_PLAYER2_TEAM4_RADIO, IDC_PLAYER2_TEAM5_RADIO, IDC_PLAYER2_TEAM6_RADIO, IDC_PLAYER2_TEAM7_RADIO },
    { IDC_PLAYER3_TEAM1_RADIO, IDC_PLAYER3_TEAM2_RADIO, IDC_PLAYER3_TEAM3_RADIO, IDC_PLAYER3_TEAM4_RADIO, IDC_PLAYER3_TEAM5_RADIO, IDC_PLAYER3_TEAM6_RADIO, IDC_PLAYER3_TEAM7_RADIO },
    { IDC_PLAYER4_TEAM1_RADIO, IDC_PLAYER4_TEAM2_RADIO, IDC_PLAYER4_TEAM3_RADIO, IDC_PLAYER4_TEAM4_RADIO, IDC_PLAYER4_TEAM5_RADIO, IDC_PLAYER4_TEAM6_RADIO, IDC_PLAYER4_TEAM7_RADIO },
    { IDC_PLAYER5_TEAM1_RADIO, IDC_PLAYER5_TEAM2_RADIO, IDC_PLAYER5_TEAM3_RADIO, IDC_PLAYER5_TEAM4_RADIO, IDC_PLAYER5_TEAM5_RADIO, IDC_PLAYER5_TEAM6_RADIO, IDC_PLAYER5_TEAM7_RADIO },
    { IDC_PLAYER6_TEAM1_RADIO, IDC_PLAYER6_TEAM2_RADIO, IDC_PLAYER6_TEAM3_RADIO, IDC_PLAYER6_TEAM4_RADIO, IDC_PLAYER6_TEAM5_RADIO, IDC_PLAYER6_TEAM6_RADIO, IDC_PLAYER6_TEAM7_RADIO },
    { IDC_PLAYER7_TEAM1_RADIO, IDC_PLAYER7_TEAM2_RADIO, IDC_PLAYER7_TEAM3_RADIO, IDC_PLAYER7_TEAM4_RADIO, IDC_PLAYER7_TEAM5_RADIO, IDC_PLAYER7_TEAM6_RADIO, IDC_PLAYER7_TEAM7_RADIO },
    { IDC_PLAYER8_TEAM1_RADIO, IDC_PLAYER8_TEAM2_RADIO, IDC_PLAYER8_TEAM3_RADIO, IDC_PLAYER8_TEAM4_RADIO, IDC_PLAYER8_TEAM5_RADIO, IDC_PLAYER8_TEAM6_RADIO, IDC_PLAYER8_TEAM7_RADIO }
};

static const i32 g_teamCountRadioIds[TMapSpecsTeamsPage::s_kNumNumTeamsRadios] = { IDC_NUM_TEAMS2_RADIO, IDC_NUM_TEAMS3_RADIO, IDC_NUM_TEAMS4_RADIO, IDC_NUM_TEAMS5_RADIO, IDC_NUM_TEAMS6_RADIO, IDC_NUM_TEAMS7_RADIO };

TMapSpecsTeamsPage::TMapSpecsTeamsPage(const TGameMap& oldMap, TGameMap& newMap)
    : Page(TMapSpecsTeamsPage::IDD),
      _m_numTeams(-1),
      _m_oldMap(oldMap),
      _m_newMap(newMap),
      _m_bModified(false)
{
    setText(kTeamsPageCaptionStr);
    bindRadio(IDC_NUM_TEAMS2_RADIO, _m_numTeams);
    onClick(IDC_ENABLE_TEAMS_CHECK, &TMapSpecsTeamsPage::OnEnableTeamsCheck);
    for (i32 id : g_teamCountRadioIds)
        onClick(id, &TMapSpecsTeamsPage::OnNumTeamsRadio);
    const auto call = [this](void (TMapSpecsTeamsPage::*handler)(u32), u32 player) {
        return [this, handler, player](i32, i32) {
            (this->*handler)(player);
            return true;
        };
    };
    for (u32 player = 0; player < kNumPlayers; player++) {
        _m_aPlayerTeam[player] = -1;
        bindRadio(g_teamRadioIds[player][0], _m_aPlayerTeam[player]);
        on(dialogs::Event::Click, g_playerLabelIds[player], call(&TMapSpecsTeamsPage::_onPlayerStatic, player));
        for (i32 id : g_teamRadioIds[player]) {
            on(dialogs::Event::Click, id, call(&TMapSpecsTeamsPage::_onPlayerTeamRadio, player));
            on(dialogs::Event::Focus, id, call(&TMapSpecsTeamsPage::_onSetFocusPlayerTeamRadio, player));
            on(dialogs::Event::FocusLost, id, call(&TMapSpecsTeamsPage::_onKillFocusPlayerTeamRadio, player));
        }
    }
}

dialogs::Text& TMapSpecsTeamsPage::_playerStatic(u32 player)
{
    return get<dialogs::Text>(g_playerLabelIds[player]);
}

dialogs::Button& TMapSpecsTeamsPage::_teamRadio(u32 player, u32 team)
{
    return get<dialogs::Button>(g_teamRadioIds[player][team]);
}

// Move the player to the team of the clicked radio. When the player's old
// team is left without players, the next present player after this one
// (wrapping round) that is in a largest team moves to the old team.
void TMapSpecsTeamsPage::_onPlayerTeamRadio(u32 player)
{
    assert(player < kNumPlayers);
    assert(_m_newMap.getPlayers()[player].getBPresent());
    i32 oldTeam = _m_aPlayerTeam[player];
    takeValues();
    if (_m_aPlayerTeam[player] == oldTeam)
        return;
    const TArray<TPlayerInfo, kNumPlayers>& players = _m_newMap.getPlayers();
    bool bOldTeamUsed = false;
    u32 playerNum;
    for (playerNum = 0; playerNum < kNumPlayers; playerNum++) {
        if (players[playerNum].getBPresent() && _m_aPlayerTeam[playerNum] == oldTeam) {
            bOldTeamUsed = true;
            break;
        }
    }
    if (bOldTeamUsed)
        return;
    u32 aTeamSize[TTeamInfo::s_kMaxTeams];
    std::fill_n(aTeamSize, _m_numTeams + TTeamInfo::s_kMinTeams, 0U);
    for (playerNum = 0; playerNum < kNumPlayers; playerNum++) {
        if (players[playerNum].getBPresent())
            ++aTeamSize[_m_aPlayerTeam[playerNum]];
    }
    u32 largestTeamSize = aTeamSize[0];
    for (u32 team = 1; team < u32(_m_numTeams + TTeamInfo::s_kMinTeams); team++) {
        if (aTeamSize[team] > largestTeamSize)
            largestTeamSize = aTeamSize[team];
    }
    playerNum = player;
    do {
        if (++playerNum == kNumPlayers)
            playerNum = 0;
    } while (!players[playerNum].getBPresent() || aTeamSize[_m_aPlayerTeam[playerNum]] != largestTeamSize);
    _m_aPlayerTeam[playerNum] = oldTeam;
    showValues();
}

void TMapSpecsTeamsPage::_onSetFocusPlayerTeamRadio(u32 player)
{
    _playerStatic(player).showFocus(true);
}

void TMapSpecsTeamsPage::_onKillFocusPlayerTeamRadio(u32 player)
{
    _playerStatic(player).showFocus(false);
}

// A click on a player's label moves the focus to the control after it.
void TMapSpecsTeamsPage::_onPlayerStatic(u32 player)
{
    focusAfter(_playerStatic(player));
}

// Everything behind the enable check.
void TMapSpecsTeamsPage::_disableTeamControls()
{
    for (dialogs::Control* pControl = _m_enableTeamsCheck.next(); pControl != NULL; pControl = pControl->next())
        pControl->enable(false);
}

// Label the player rows, load the teams into the radios and disable what
// does not apply: without teams every control after the enable check (and
// the check itself with fewer than three players); with teams the number
// radios of as many teams as players or more, the team radios past the
// number of teams, and the rows of absent players.
void TMapSpecsTeamsPage::onInit()
{
    control(IDC_ENABLE_TEAMS_CHECK).setText(SMapSpecsTeamsPageText::kEnableTeamsCheckStr);
    control(IDC_NUM_TEAMS_STATIC).setText(SMapSpecsTeamsPageText::kNumberOfTeamsStaticStr);
    control(IDC_TEAM_ASSIGNMENTS_STATIC).setText(SMapSpecsTeamsPageText::kTeamAssignmentsStaticStr);
    control(IDC_TEAM_NUMBER_STATIC).setText(SMapSpecsTeamsPageText::kTeamNumberStaticStr);
    for (u32 player = 0; player < kNumPlayers; player++)
        _playerStatic(player).setText(TFormattedStdString(SMapSpecsTeamsPageText::kPlayerStaticFmtStr, player + 1,
                                                          akPlayerTraits[player].m_pColorName));
    _m_bModified = false;
    const TTeamInfo& teamInfo = _m_newMap.getTeamInfo();
    if (teamInfo.getBHasTeams()) {
        _m_numTeams = teamInfo.getNumTeams() - TTeamInfo::s_kMinTeams;
        for (u32 player = 0; player < kNumPlayers; player++) {
            const TArray<TPlayerInfo, kNumPlayers>& players = _m_newMap.getPlayers();
            if (players[player].getBPresent()) {
                _m_aPlayerTeam[player] = teamInfo.getPlayerTeam(TPlayer(player));
            } else {
                _m_aPlayerTeam[player] = -1;
            }
        }
    } else {
        _m_numTeams = -1;
        for (u32 player = 0; player < kNumPlayers; player++)
            _m_aPlayerTeam[player] = -1;
    }
    Page::onInit();
    _m_enableTeamsCheck.setCheck(teamInfo.getBHasTeams());
    if (!teamInfo.getBHasTeams()) {
        _disableTeamControls();
        if (_m_newMap.getNumPlayableSlots() <= TTeamInfo::s_kMinTeams)
            _m_enableTeamsCheck.enable(false);
    } else {
        for (u32 i = _m_newMap.getNumPlayableSlots() - TTeamInfo::s_kMinTeams; i < s_kNumNumTeamsRadios; i++)
            control(g_teamCountRadioIds[i]).enable(false);
        for (u32 player = 0; player < kNumPlayers; player++) {
            const TArray<TPlayerInfo, kNumPlayers>& players = _m_newMap.getPlayers();
            if (players[player].getBPresent()) {
                for (u32 team = _m_numTeams + TTeamInfo::s_kMinTeams; team < TTeamInfo::s_kMaxTeams; team++)
                    _teamRadio(player, team).enable(false);
            } else {
                _playerStatic(player).enable(false);
                for (u32 team = 0; team < TTeamInfo::s_kMaxTeams; team++)
                    _teamRadio(player, team).enable(false);
            }
        }
    }
}

// Give the map the teams; an absent player is put in the first team.
void TMapSpecsTeamsPage::onOK()
{
    Page::onOK();
    const TArray<TPlayerInfo, kNumPlayers>& players = _m_newMap.getPlayers();
    TTeamInfo teamInfo;
    teamInfo.setBHasTeams(_m_enableTeamsCheck.check() != 0);
    if (teamInfo.getBHasTeams()) {
        teamInfo.setNumTeams(_m_numTeams + TTeamInfo::s_kMinTeams);
        for (u32 player = 0; player < kNumPlayers; player++) {
            if (players[player].getBPresent())
                teamInfo.setPlayerTeam(TPlayer(player), _m_aPlayerTeam[player]);
            else
                teamInfo.setPlayerTeam(TPlayer(player), 0);
        }
    }
    _m_newMap.setTeamInfo(teamInfo);
    _m_bModified = _m_bModified || _m_newMap.getTeamInfo() != _m_oldMap.getTeamInfo();
}

// Enabling teams starts with two and deals the present players out in order,
// the earlier teams taking the larger share (five players make teams of
// three and two). The labels and group boxes come back, as do the number
// radios of fewer teams than players and each present player's first two
// team radios. Disabling clears the radios and every control after the
// check.
void TMapSpecsTeamsPage::OnEnableTeamsCheck()
{
    if (_m_enableTeamsCheck.check()) {
        _m_numTeamsGroup.enable();
        _m_teamAssignmentsGroup.enable();
        _m_teamNumberStatic.enable();
        _m_numTeams = 0;
        const TArray<TPlayerInfo, kNumPlayers>& players = _m_newMap.getPlayers();
        u32 playerNum = 0;
        u32 team = 0;
        u32 numTeamsLeft = TTeamInfo::s_kMinTeams;
        u32 numPlayersLeft = _m_newMap.getNumPlayableSlots();
        while (numTeamsLeft > 0) {
            u32 teamSize = (numPlayersLeft + numTeamsLeft - 1) / numTeamsLeft;
            numPlayersLeft -= teamSize;
            numTeamsLeft--;
            while (teamSize > 0) {
                if (players[playerNum].getBPresent()) {
                    assert(_m_aPlayerTeam[playerNum] < TTeamInfo::s_kMinTeams);
                    _m_aPlayerTeam[playerNum] = team;
                    teamSize--;
                }
                playerNum++;
            }
            team++;
        }
        // Only the numbers over the team radios come back here; the radios
        // follow the teams' and players' counts below.
        for (dialogs::Control* pControl : children()) {
            if (pControl->id() == IDC_STATIC)
                pControl->enable();
        }
        for (u32 i = 0; i < _m_newMap.getNumPlayableSlots() - TTeamInfo::s_kMinTeams; i++)
            control(g_teamCountRadioIds[i]).enable();
        for (u32 player = 0; player < kNumPlayers; player++) {
            if (_m_newMap.getPlayers()[player].getBPresent()) {
                _playerStatic(player).enable();
                for (u32 radio = 0; radio < TTeamInfo::s_kMinTeams; radio++)
                    _teamRadio(player, radio).enable();
            }
        }
        showValues();
    } else {
        _m_numTeams = -1;
        for (u32 player = 0; player < kNumPlayers; player++)
            _m_aPlayerTeam[player] = -1;
        showValues();
        _disableTeamControls();
    }
}

// Deal the present players out again over the new number of teams, as
// enabling does, and enable each present player's team radios up to that
// number.
void TMapSpecsTeamsPage::OnNumTeamsRadio()
{
    i32 oldNumTeams = _m_numTeams;
    takeValues();
    if (_m_numTeams == oldNumTeams)
        return;
    const TArray<TPlayerInfo, kNumPlayers>& players = _m_newMap.getPlayers();
    u32 team = 0;
    u32 player = 0;
    u32 numTeamsLeft = _m_numTeams + TTeamInfo::s_kMinTeams;
    u32 numPlayersLeft = _m_newMap.getNumPlayableSlots();
    while (numTeamsLeft > 0) {
        u32 numInTeam = (numPlayersLeft + numTeamsLeft - 1) / numTeamsLeft;
        numPlayersLeft -= numInTeam;
        numTeamsLeft--;
        while (numInTeam > 0) {
            if (players[player].getBPresent()) {
                _m_aPlayerTeam[player] = team;
                u32 radio;
                for (radio = TTeamInfo::s_kMinTeams; radio < u32(_m_numTeams + TTeamInfo::s_kMinTeams); radio++)
                    _teamRadio(player, radio).enable();
                for (; radio < TTeamInfo::s_kMaxTeams; radio++)
                    _teamRadio(player, radio).enable(false);
                numInTeam--;
            }
            player++;
        }
        team++;
    }
    showValues();
}
