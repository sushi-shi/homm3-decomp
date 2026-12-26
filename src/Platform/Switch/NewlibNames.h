// Names that the console's C library defines as macros and the game uses
// for its own things: the letters of its templates' parameters (<ctype.h>)
// and Microsoft's calling conventions (<sys/cdefs.h>), which msvcrt.h
// defines. Every source of the build includes this file first, so that the
// library's headers do not define them again.
#ifndef HOMM3_PLATFORM_SWITCH_NEWLIBNAMES_H
#define HOMM3_PLATFORM_SWITCH_NEWLIBNAMES_H

#include <ctype.h>
#include <sys/cdefs.h>
// libstdc++ reads the letters too.
#ifdef __cplusplus
#include <locale>
#endif

#undef _U
#undef _L
#undef _N
#undef _S
#undef _P
#undef _C
#undef _X
#undef _B
#undef __cdecl
#undef __stdcall
#undef __fastcall

#endif
