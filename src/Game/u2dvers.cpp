// 3 functions in link order.
#include "va.h"

#include "u2dvers.h"

VA(0x005eeda0, 0x4C)
DC_ADDRESS(0x18e3b0, 0x4)
OD_ADDRESS(0x714b50, 0x6d)
DC_LOC(33, 20)  // DC stub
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

VA(0x005eedf0, 0xE)
DC_ADDRESS(0x18e3b4, 0x4)
OD_ADDRESS(0x714be0, 0x2f)
DC_LOC(56, 4)  // DC stub
TFileVersionInfo::~TFileVersionInfo()
{
    if (VersionData)
        delete[] VersionData;
}

VA(0x005eee00, 0x265)
DC_ADDRESS(0x18e3b8, 0x4)
OD_ADDRESS(0x714c20, 0x10f)
DC_LOC(63, 29)  // DC stub
bool TFileVersionInfo::GetVersionInfo(const char* name, std::string* buffer) const
{
    // The PC implementation is absent from DC's stub. Both WinAPI results
    // are normalized to bool. Both language/code-page prefixes are their
    // own arrays, not pooled literals.
    DATA(0x00643b24) static const char usEnglishUnicodeBlock[] =
        "\\StringFileInfo\\040904B0\\";
    DATA(0x00643b40) static const char usEnglishAnsiBlock[] =
        "\\StringFileInfo\\040904e4\\";
    bool found = false;
    if (VersionData) {
        unsigned int length;
        // VerQueryValue hands back a pointer into the version block, so
        // the SDK types it `LPVOID *`; the queried value is the character
        // buffer the caller copies out.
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
