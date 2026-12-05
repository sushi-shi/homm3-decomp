#ifndef HOMM3_U2DVERS_H
#define HOMM3_U2DVERS_H

#include "va.h"

#include <string>
#include "platform.h"

// PROVEN retail layout: both ctor and dtor access only the allocation
// pointer at +0; callers allocate four bytes for the object.
class TFileVersionInfo {
public:
    char* VersionData;

public:
    TFileVersionInfo(const char* filename);
    ~TFileVersionInfo();

    // Dreamcast declares a getter for each VS_VERSION_INFO string key, in the
    // key order around GetProductVersion, and never calls the others; no
    // native image has their bodies.
    bool GetCompanyName(std::string* companyName) const;
    bool GetFileDescription(std::string* fileDescription) const;
    bool GetFileVersion(std::string* fileVersion) const;
    bool GetInternalName(std::string* internalName) const;
    bool GetLegalCopyright(std::string* legalCopyright) const;
    bool GetOriginalFilename(std::string* originalFilename) const;
    bool GetProductName(std::string* productName) const;

    // DC's source-visible wrapper, inlined at the selection window call
    // site into the ProductVersion GetVersionInfo call.
    // Both DC publics return native bool (QBA_N / ABA_N), despite their
    // lowered unsigned-char debug records.
    DC_ADDRESS(0x147650, 0x2c)
    LOC(149, 3)
    bool GetProductVersion(std::string* productVersion) const
    {
        return GetVersionInfo("ProductVersion", productVersion);
    }

    bool GetComments(std::string* comments) const;
    bool GetLegalTrademarks(std::string* legalTrademarks) const;
    bool GetPrivateBuild(std::string* privateBuild) const;
    bool GetSpecialBuild(std::string* specialBuild) const;

private:
    bool GetVersionInfo(const char* name, std::string* buffer) const;
};
SIZE(TFileVersionInfo, 4);

#endif  /* HOMM3_U2DVERS_H */
