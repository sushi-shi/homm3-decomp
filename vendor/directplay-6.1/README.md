# DirectPlay 6.1

The current Windows SDK still has the headers and libraries of DirectDraw,
DirectSound and DirectInput, but not `dplay.h` and `dplobby.h`. Only the
Visual Studio projects use the two headers in `include/`. The Visual C++ 6.0
and Clang builds take Microsoft's from the DirectX 7 SDK.

They are written for this project and contain only what the game uses: the
structures, constants and interfaces. As a check, `dxplay.cpp`, `remote.cpp`
and the four other files that use them were compiled with Visual C++ 6.0 with
Microsoft's headers and with these. The object code was the same.

The game does not link with `dplayx.lib`. It creates the DirectPlay objects
through COM. On a current Windows, DirectPlay is an optional feature that the
user turns on under "Legacy Components".
