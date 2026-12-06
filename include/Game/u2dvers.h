#ifndef HOMM3_U2DVERS_H
#define HOMM3_U2DVERS_H

#include <string>
#include "platform.h"

// Both ctor and dtor access only the allocation pointer at +0; callers
// allocate four bytes for the object.
class TFileVersionInfo {
public:
    TFileVersionInfo(const char* filename);
    ~TFileVersionInfo();

    bool GetCompanyName(std::string* companyName) const;
    bool GetFileDescription(std::string* fileDescription) const;
    bool GetFileVersion(std::string* fileVersion) const;
    bool GetInternalName(std::string* internalName) const;
    bool GetLegalCopyright(std::string* legalCopyright) const;
    bool GetOriginalFilename(std::string* originalFilename) const;
    bool GetProductName(std::string* productName) const;

    bool GetProductVersion(std::string* product_version) const
    {
        return GetVersionInfo("ProductVersion", product_version);
    }

    bool GetComments(std::string* comments) const;
    bool GetLegalTrademarks(std::string* legalTrademarks) const;
    bool GetPrivateBuild(std::string* privateBuild) const;
    bool GetSpecialBuild(std::string* specialBuild) const;

private:
    bool GetVersionInfo(const char* name, std::string* buffer) const;

    char* VersionData;
};

#endif
