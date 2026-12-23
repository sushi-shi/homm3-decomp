// The alliances' player assignments.
#include <bitset>
#include <string>

// The editor's headers spell the library's names without std::, as the
// common header arranges.
using namespace std;

#include "Editor/GameMap.h"

void TTeamInfo::setNumTeams(u32 newNumTeams)
{
    _m_numTeams = newNumTeams;
}

void TTeamInfo::setPlayerTeam(TPlayer player, u32 newTeam)
{
    _m_aPlayerTeam[player] = newTeam;
}

u32 TTeamInfo::getPlayerTeam(TPlayer player) const
{
    return _m_aPlayerTeam[player];
}
