# Multiplayer and lobby

[How to read these entries](README.md#reading-the-index) | [All topics](README.md#by-topic)

The DirectPlay wrappers include two different send paths and a matching receiver. Initiating a connection and sending lobby messages are separate operations.

## [src/Game/dxplay.cpp](../../src/Game/dxplay.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`HostSession`](../../src/Game/dxplay.cpp#L90) | Never read | SoD 3.1 | Adds the password bit to local flags after the session description has already copied them. |
| [`GetPlayerAddress`](../../src/Game/dxplay.cpp#L816) | Never read | SoD 3.1 | Clears the buffer pointer before replacing it with the allocation. |
| [`SendStandardLobbyMsg`](../../src/Game/dxplay.cpp#L1019) | Never called | SoD 3.1 | Sends a DirectPlay lobby message with the standard-message flag. |
| [`SendLobbyMsg`](../../src/Game/dxplay.cpp#L1033) | Never called | SoD 3.1 | Sends application data to the lobby without that flag. |
| [`ReceiveLobbyMsg`](../../src/Game/dxplay.cpp#L1047) | Never called | SoD 3.1 | Expands the receive buffer on demand and keeps handled system and lobby traffic out of the application's inbox. |

## [src/Game/multiplayerwindow.cpp](../../src/Game/multiplayerwindow.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`AddHelp`](../../src/Game/multiplayerwindow.cpp#L31) | Never called | SoD 3.1 | Builds a pair of help strings, reusing the rollover text when the second string is absent. |
| [`OnDirectHost`](../../src/Game/multiplayerwindow.cpp#L1091) | Never read | SoD 3.1 | Sets four serial port fields but passes a null settings pointer to InitRemote. |
| [`OnDirectJoin`](../../src/Game/multiplayerwindow.cpp#L1200) | Never read | SoD 3.1 | Prepares a 57600-baud serial connection and passes null too. Session enumeration replaces the initial failure flag. |
| [`TMultiPlayerWindow::IsNT`](../../src/Game/multiplayerwindow.cpp#L1492) | Never called | SoD 3.1 | Tests whether Windows belongs to the NT family. |

## [src/Game/remote.cpp](../../src/Game/remote.cpp)

| Site | State | Evidence | What it does |
| --- | --- | --- | --- |
| [`CChatManager::HasChat`](../../src/Game/remote.cpp#L812) | Never called | SoD 3.1 | Reports whether the chat buffer holds any lines. |
| [`GetQueueSize`](../../src/Game/remote.cpp#L2431) | Never called | SoD 3.1 | Queries the outgoing message and byte counts for a particular player. |
