// TeamInfo.cpp - the alliances' player assignments. The file's name is not
// recorded. The object opens with the standard library's ctype<wchar_t> id
// initializer and carries no terrain masks, so it does not include the
// editor's common header.
#include <bitset>
#include <string>

// The editor's headers spell the library's names without std:: (as the
// common header arranges).
using namespace std;

#include "Editor/GameMap.h"

void TTeamInfo::setNumTeams(unsigned int newNumTeams)
{
    _m_numTeams = newNumTeams;
}

void TTeamInfo::setPlayerTeam(TPlayer player, unsigned int newTeam)
{
    _m_aPlayerTeam[player] = newTeam;
}

unsigned int TTeamInfo::getPlayerTeam(TPlayer player) const
{
    return _m_aPlayerTeam[player];
}
