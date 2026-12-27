# Removed with the platform library

[How to read these entries](README.md#reading-the-index) | [All topics](README.md#by-topic)

The calls to Windows, DirectDraw, Miles, Smacker, Bink and Immersion moved
out of the game on this branch, and that layer is gone now
([porting](../porting.md)). The code below was not carried over, because
nothing in play could reach it. The
[engine branch](https://github.com/sushi-shi/homm3-decomp/tree/engine-complete-4.0/src/Game)
still has all of it, in the files named here.

| Site | Was in | State | Evidence | What it did |
| --- | --- | --- | --- | --- |
| `Bitmap8Bit::exportPCXFile` | `bitmap8.cpp` | Never called | SoD 3.1 | Wrote an indexed bitmap to a PCX file through the Victor library, with green and blue swapped. The rest of the [unused class](resources.md) stays. |
| `t_impl::get_boundary` | `forcefeedback.cpp` | Never called | SoD 3.1 | Converted the force-feedback enclosure back to client coordinates. |
| `t_impl::move` | `forcefeedback.cpp` | Never called | SoD 3.1 | Moved the enclosure and saved its new bounds only if the device accepted them. |
| `t_impl::change_parameters` | `forcefeedback.cpp` | Never called | SoD 3.1 | Changed the enclosure while retaining the clipping mask, inner effect and angle. |
| `t_enclosure::get_boundary` | `forcefeedback.cpp` | Never called | SoD 3.1 | Exposed the current rectangle. |
| `t_enclosure::move` | `forcefeedback.cpp` | Never called | SoD 3.1 | Moved one enclosure independently of the game window. |
| `t_enclosure::change_parameters` | `forcefeedback.cpp` | Never called | SoD 3.1 | Changed an existing enclosure's boundary and walls. |
| `openSound` | `soundmgr.cpp` | Never read | SoD 3.1 | Cleared the failed driver pointer before returning a literal null. |
| `openSound` | `soundmgr.cpp` | Unreachable | Complete | Started over at 22050 Hz when 8-bit sound failed at every rate, without end. The game always asks for 16 bits. |
| `File::Rename` | `winfile.cpp` | Never called | Complete | Renamed a file without overwriting an existing destination and reported errors. |
| `File::SetAttribute` | `winfile.cpp` | Never called | Complete | Applied file attributes to a named file. |
| `File::GetAttribute` | `winfile.cpp` | Never called | Complete | Read the attributes of a named file. |
| `File::GetLastError`, `UpdateError` | `winfile.cpp` | Never called | Complete | Kept the text of the last error. Only the three functions above wrote it, and nothing read it. |
| `CFindFile` | `winfile.cpp` | Never called | SoD 3.1 | Searched a folder. `GetFilename` returned the current name, `IsDots` recognized the current and parent directory, and `IsDirectory` tested for any directory. `GetLength` was one byte short for every 4 GiB. |
| `TMultiPlayerWindow::IsNT` | `multiplayerwindow.cpp` | Never called | SoD 3.1 | Tested whether Windows belongs to the NT family. |
| `SendStandardLobbyMsg`, `SendLobbyMsg`, `ReceiveLobbyMsg` | `dxplay.cpp` | Never called | SoD 3.1 | Sent and received messages of a DirectPlay lobby. |
| `HandleMPlayerLaunch` | `remote.cpp` | Unreachable | Complete | Hosted or joined a TCP/IP session of Mplayer.com. No start of the game set `gbMPlayer`. |
| `GetQueueSize` | `remote.cpp` | Never called | SoD 3.1 | Asked how many messages and bytes still waited to be sent to a player. |
| `ReadTCPAddressArgument` | `kb.cpp` | Never called | SoD 3.1 | Copied a token of the command line into the address of the TCP/IP host. |
| `TFileVersionInfo` | `u2dvers.cpp` | Never called | Complete | Read the version resource of a program. Its header declares twelve getters and only the one for the product version has a body. The library reads that version itself (Program.cpp). |
| `DDBlitToFront`, `DDBlitFromFront` | `wingraph.cpp` | Debug only | SoD 3.1 | Traced a changed display mode. The trace of a lost surface [stays](resources.md). |
| `DDRestoreSurfaces` | `wingraph.cpp` | Debug only | SoD 3.1 | Printed the name of each lost surface. The library restores all surfaces and does not know their names in the game. |
| `DDCreatePrimary` | `wingraph.cpp` | Unreachable | Complete | Released the clipper of an earlier session in a window. The game opens its screen once. |
| `AppPaint` | `wingraph.cpp` | Never read | SoD 3.1 | Stored the device context returned by `BeginPaint`. |
| `FindGameDisc` | `misc.cpp` | Never read | Complete | Read the end of the archive on the disc, too, and ignored the result. |
