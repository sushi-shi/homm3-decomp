#ifndef HOMM3_PLATFORM_NETWORK_H
#define HOMM3_PLATFORM_NETWORK_H

#include <vector>

#include "fixed_ints.h"
#include "PlatformTypes.h"
#include "Platform/Utf8.h"

// Games with other computers. The program has one connection at a time and
// plays in one session on it, which a host opened and the others joined:
//
//     openConnection --+-- hostSession -----------------+-- sendToPlayer
//                      |                                |   receiveNetworkEvent
//                      +-- findSessions -- joinSession -+   sessionPlayers
//                                                       |
//                                                       +-- closeConnection
//
// Without a connection there are no sessions, no players and no events, and
// nothing can be hosted, joined or sent.
namespace platform {

enum ConnectionKind { connectionTcpIp, connectionIpx, connectionModem, connectionSerial };

struct NetworkSession {
    u32 id;
    utf8::Text name;
    i32 playerCount;
    // Takes another player, who may need a password.
    bool open;
    bool hasPassword;
};

struct NetworkPlayer {
    // Never 0 in a session.
    u32 id;
    utf8::Text name;
    // The release of the game that the player has installed.
    i32 installLevel;
};

enum JoinResult { joinSucceeded, joinWrongPassword, joinFailed };

enum SendResult { sendSucceeded, sendPlayerGone, sendFailed };

enum NetworkEventKind {
    // player sent data.
    networkMessage,
    // player left or was lost.
    networkPlayerLeft,
    // The host left, and this program is the host now.
    networkBecameHost,
    networkSessionLost
};

struct NetworkEvent {
    NetworkEventKind kind;
    u32 player;
    std::vector<u8> data;
};

// Sent to everyone in the session but the sender.
const u32 allPlayers = 0;

// address names the computer to look for sessions on; null looks on the
// local network. False if there is no such connection.
bool PLATFORM_CALL openConnection(ConnectionKind kind, const char* address);
// Leaves the session first.
void PLATFORM_CALL closeConnection();
// The address that others can join this computer by. False if it has none.
bool PLATFORM_CALL ownAddress(char* address, u32 size);

// Waits that long for sessions to answer. With 0 it gives those that have
// answered so far, and the search goes on.
std::vector<NetworkSession> PLATFORM_CALL findSessions(u32 milliseconds);

// Both enter the session as self, whose name and release are set, and set
// its id. A null password is none. When the host leaves, another player
// becomes the host.
bool PLATFORM_CALL hostSession(const char* name, const char* password, i32 maxPlayers,
                               NetworkPlayer* self);
JoinResult PLATFORM_CALL joinSession(u32 session, const char* password, NetworkPlayer* self);

// Changes with the event networkBecameHost.
bool PLATFORM_CALL isSessionHost();
void PLATFORM_CALL refuseNewPlayers();
// Everyone in the session, this program's player too.
std::vector<NetworkPlayer> PLATFORM_CALL sessionPlayers();
void PLATFORM_CALL removePlayer(u32 player);

// A guaranteed message arrives, and in order; another may be lost.
SendResult PLATFORM_CALL sendToPlayer(u32 player, const void* data, u32 size, bool guaranteed);
// The next thing that happened in the session. False when there is nothing new.
bool PLATFORM_CALL receiveNetworkEvent(NetworkEvent* event);

}

#endif
