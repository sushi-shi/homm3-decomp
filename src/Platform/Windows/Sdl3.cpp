#include <windows.h>

#include <string>

#include <SDL3/SDL.h>

#define HOMM3_DEFINE(result, name, arguments) result (__cdecl* name) arguments = nullptr;
HOMM3_SDL_FUNCTIONS(HOMM3_DEFINE)
#undef HOMM3_DEFINE

namespace {

// Only the one beside the program: a name without a folder would also be looked
// for in the current one.
HMODULE openLibrary()
{
    char program[MAX_PATH];
    const DWORD length = GetModuleFileNameA(NULL, program, sizeof(program));
    if (length == 0 || length >= sizeof(program))
        return NULL;
    const std::string path = program;
    return LoadLibraryExA((path.substr(0, path.rfind('\\') + 1) + "SDL3.dll").c_str(), NULL,
                          LOAD_WITH_ALTERED_SEARCH_PATH);
}

template <typename Function>
bool find(HMODULE library, const char* name, Function& function)
{
    function = reinterpret_cast<Function>(GetProcAddress(library, name));
    return function != nullptr;
}

}

bool loadSdl()
{
    const HMODULE library = openLibrary();
    if (!library)
        return false;
    bool found = true;
#define HOMM3_FIND(result, name, arguments) found = find(library, #name, name) && found;
    HOMM3_SDL_FUNCTIONS(HOMM3_FIND)
#undef HOMM3_FIND
    if (!found)
        FreeLibrary(library);
    return found;
}
