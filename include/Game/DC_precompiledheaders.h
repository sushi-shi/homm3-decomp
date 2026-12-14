#ifndef HOMM3_DC_PRECOMPILEDHEADERS_H
#define HOMM3_DC_PRECOMPILEDHEADERS_H

#include "va.h"

#include "platform.h"

// The two reference selectors behind includes.h's min and max. Visual C++
// 6's library defines them in <xutility> as std::_cpp_max and
// std::_cpp_min, and the Windows game calls those; the Dreamcast port's
// library has neither, so its precompiled header supplies them under the
// same names. Only the other compilers need these copies.
//
// Evidence: the Chinese SoD 3.1 debug build's incremental jump table puts
// the four selector bodies where the linker's name hash places the library
// names (?_cpp_min@std@@YAABHABH0@Z 0x421f90, ?_cpp_max@std@@YAABHABH0@Z
// 0x443c60, ?_cpp_min@std@@YAABNABN0@Z 0x488350, ?_cpp_max@std@@YAABNABN0@Z
// 0x488300; `homm3 odbuild ilt --at ADDR --symbol NAME`); a global name
// misses every one of them. Dreamcast names them _cpp_max and _cpp_min with
// the library's _X and _Y parameters. The Windows build has no copy for
// their Dreamcast procedures to bind (config/source/dc_only.tsv), so the
// addresses stand in the comments.
#if !defined(_MSC_VER) || _MSC_VER > 1200

// E:\gamedcs\DC_precompiledheaders.h:33, dc 0x020d04 (0x28 bytes).
template<class T>
inline const T& _cpp_max(const T& _X, const T& _Y)
{
    return _X < _Y ? _Y : _X;
}

// E:\gamedcs\DC_precompiledheaders.h:41, dc 0x003b88 (0xe bytes) and
// 0x04d044 (0x38 bytes).
template<class T>
inline const T& _cpp_min(const T& _X, const T& _Y)
{
    return _Y < _X ? _Y : _X;
}

#endif

#endif  /* HOMM3_DC_PRECOMPILEDHEADERS_H */
