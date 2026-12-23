// Only the Visual Studio projects compile this file. The runtime of Visual
// C++ 6.0 returned an error for a call such as write(-1, ...), which the game
// makes when it cannot create a received saved game. A current runtime ends
// the program there, unless the program has a handler.
#include <stdlib.h>

static void __cdecl ignoreInvalidParameter(const wchar_t*, const wchar_t*, const wchar_t*, unsigned int, uintptr_t)
{
}

// Set the handler before the other global objects are constructed.
#pragma warning(disable : 4073)
#pragma init_seg(lib)
static const _invalid_parameter_handler s_previousHandler = _set_invalid_parameter_handler(ignoreInvalidParameter);
