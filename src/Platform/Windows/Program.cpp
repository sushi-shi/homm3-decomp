#include "Platform/Program.h"

#include <vector>

namespace platform {

std::string PLATFORM_CALL productVersion()
{
    char program[MAX_PATH];
    GetModuleFileNameA(NULL, program, sizeof(program));
    DWORD unused;
    const DWORD size = GetFileVersionInfoSizeA(program, &unused);
    if (size == 0)
        return std::string();
    std::vector<char> resource(size);
    if (!GetFileVersionInfoA(program, 0, size, &resource[0]))
        return std::string();

    // US English, in the Unicode table first and the Windows 1252 table
    // second.
    static const char* const names[] = {
        "\\StringFileInfo\\040904B0\\ProductVersion",
        "\\StringFileInfo\\040904e4\\ProductVersion"
    };
    for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); ++i) {
        void* text;
        UINT length;
        if (VerQueryValueA(&resource[0], const_cast<char*>(names[i]), &text, &length))
            return std::string(static_cast<const char*>(text));
    }
    return std::string();
}

}
