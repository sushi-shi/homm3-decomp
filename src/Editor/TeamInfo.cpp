// The alliances' player assignments.
#include <bitset>
#include <string>

// The editor's headers spell the library's names without std::, as the
// common header arranges.
using namespace std;

#include "va.h"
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
