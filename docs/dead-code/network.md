# Multiplayer and lobby

[How to read these entries](README.md#reading-the-index) | [All topics](README.md#by-topic)

The DirectPlay wrappers include two different send paths and a matching receiver. Initiating a connection and sending lobby messages are separate operations.

## [src/Game/dxplay.cpp](../../src/Game/dxplay.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`HostSession`](../../src/Game/dxplay.cpp#L91) | Never read | SoD 3.1 | Adds the password bit to local flags after the session description has already copied them. |
| [`GetPlayerAddress`](../../src/Game/dxplay.cpp#L817) | Never read | SoD 3.1 | Clears the buffer pointer before replacing it with the allocation. |
| [`RegisterApp`](../../src/Game/dxplay.cpp#L883) | Never read | SoD 3.1 | Stores 64 in its first local. Its intended use is unknown. |
| [`SendStandardLobbyMsg`](../../src/Game/dxplay.cpp#L1024) | Never called | SoD 3.1 | Sends a DirectPlay lobby message with the standard-message flag. |
| [`SendLobbyMsg`](../../src/Game/dxplay.cpp#L1038) | Never called | SoD 3.1 | Sends application data to the lobby without that flag. |
| [`ReceiveLobbyMsg`](../../src/Game/dxplay.cpp#L1052) | Never called | SoD 3.1 | Expands the receive buffer on demand and keeps handled system and lobby traffic out of the application's inbox. |
| [`EnumLobbyConnections`](../../src/Game/dxplay.cpp#L1245) | Unused | SoD 3.1 | Prepares an optional application pointer, then passes the member GUID even when that GUID is null. |

## [src/Game/multiplayerwindow.cpp](../../src/Game/multiplayerwindow.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`AddHelp`](../../src/Game/multiplayerwindow.cpp#L33) | Never called | SoD 3.1 | Builds a pair of help strings, reusing the rollover text when the second string is absent. |
| [`CHeroSessions::GetSessionInfo`](../../src/Game/multiplayerwindow.cpp#L259) | Never read | SoD 3.1 | Clears an integer that does not feed the session details. |
| [`CMPInputEdit::OnKeyPress`](../../src/Game/multiplayerwindow.cpp#L479) | Never read | SoD 3.1 | Computes which edit lost focus and then ignores the index. |
| [`OnWidgetDeselect`](../../src/Game/multiplayerwindow.cpp#L838) | Never read | SoD 3.1 | Clears a spare flag next to the game index. |
| [`OnDirectHost`](../../src/Game/multiplayerwindow.cpp#L1095) | Never read | SoD 3.1 | Sets four serial port fields but passes a null settings pointer to InitRemote. |
| [`OnDirectJoin`](../../src/Game/multiplayerwindow.cpp#L1204) | Never read | SoD 3.1 | Prepares a 57600-baud serial connection and passes null too. Session enumeration replaces the initial failure flag. |
| [`TMultiPlayerWindow::IsNT`](../../src/Game/multiplayerwindow.cpp#L1496) | Never called | SoD 3.1 | Tests whether Windows belongs to the NT family. |

## [src/Game/remote.cpp](../../src/Game/remote.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`CDPlayHeroes::SendIt`](../../src/Game/remote.cpp#L378) | Never read | SoD 3.1 | Initializes a spare local beside the retry count. |
| [`HasOldChat`](../../src/Game/remote.cpp#L706) | Never read | SoD 3.1 | Copies the current message number. The age test ignores the copy. |
| [`KillOldChat`](../../src/Game/remote.cpp#L719) | Never read | SoD 3.1 | Saves the current tick. ElapsedSince reads the clock again. |
| [`UpdateWidgetText`](../../src/Game/remote.cpp#L766) | Never read | SoD 3.1 | Sets a first-message index and a stop value. The display loop does not need those initial values. |
| [`CChatManager::HasChat`](../../src/Game/remote.cpp#L820) | Never called | SoD 3.1 | Reports whether the chat buffer holds any lines. |
| [`LobbyLaunchConnect`](../../src/Game/remote.cpp#L1565) | Never read | SoD 3.1 | Keeps an unused host flag and nulls a deleted connection pointer before it leaves scope. |
| [`HandlePlayerDrop`](../../src/Game/remote.cpp#L1696) | Never read | SoD 3.1 | Copies the turn slot of the player who dropped without using it again. |
| [`GetQueueSize`](../../src/Game/remote.cpp#L2416) | Never called | SoD 3.1 | Queries the outgoing message and byte counts for a particular player. |
