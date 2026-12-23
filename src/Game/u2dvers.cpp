#include "u2dvers.h"

// Only Windows programs have a version resource.
#ifdef _WIN32

TFileVersionInfo::TFileVersionInfo(const char* filename)
{
    unsigned long ignoredHandle;
    unsigned long size = GetFileVersionInfoSizeA(
        const_cast<char*>(filename), &ignoredHandle);
    if (size > 0) {
        VersionData = new char[size];
        if (VersionData)
            GetFileVersionInfoA(const_cast<char*>(filename), 0, size, VersionData);
    } else {
        VersionData = NULL;
    }
}

TFileVersionInfo::~TFileVersionInfo()
{
    if (VersionData)
        delete[] VersionData;
}

bool TFileVersionInfo::GetVersionInfo(const char* name, std::string* buffer) const
{
    // Look for a US English entry in the Unicode table first and the
    // Windows 1252 table second.
    static const char usEnglishUnicodeBlock[] =
        "\\StringFileInfo\\040904B0\\";
    static const char usEnglishAnsiBlock[] =
        "\\StringFileInfo\\040904e4\\";
    bool found = false;
    if (VersionData) {
        unsigned int length;
        // The returned pointer is valid only while VersionData exists.
        void* value;
        std::string subBlock;
        subBlock = usEnglishUnicodeBlock;
        subBlock += name;

        found = VerQueryValueA(VersionData, const_cast<char*>(subBlock.c_str()),
                &value, &length) != 0;
        if (!found) {
            subBlock = usEnglishAnsiBlock;
            subBlock += name;
            found = VerQueryValueA(VersionData, const_cast<char*>(subBlock.c_str()),
                    &value, &length) != 0;
        }

        if (found)
            buffer->assign(static_cast<const char*>(value), length);
    }
    return found;
}
#endif
