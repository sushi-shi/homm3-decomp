// Games with other computers (include/Platform/Network.h). No transport is
// written yet: no kind of connection opens, and the rest answers as it does
// without one.
#include "Platform/Network.h"

#include "Host.h"

namespace platform {

// Logged, not reported: the game tells the player itself.
bool openConnection(ConnectionKind, const char*)
{
    host::log("network play is not available in the port");
    return false;
}

void closeConnection() {}

bool ownAddress(char*, u32)
{
    return false;
}

std::vector<NetworkSession> findSessions(u32)
{
    return {};
}

bool hostSession(const char*, const char*, i32, NetworkPlayer*)
{
    return false;
}

JoinResult joinSession(u32, const char*, NetworkPlayer*)
{
    return joinFailed;
}

bool isSessionHost()
{
    return false;
}

void refuseNewPlayers() {}

std::vector<NetworkPlayer> sessionPlayers()
{
    return {};
}

void removePlayer(u32) {}

SendResult sendToPlayer(u32, const void*, u32, bool)
{
    return sendFailed;
}

bool receiveNetworkEvent(NetworkEvent*)
{
    return false;
}

}
