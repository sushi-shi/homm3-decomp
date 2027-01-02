#include "Editor/WholeFile.h"

#include <errno.h>
#include <stdio.h>
#include <string.h>

#include "Platform/File.h"
#include "Platform/Folder.h"

TFileFailure::TFileFailure(const utf8::Text& pathName, i32 error) : TRuntimeError(pathName + ": " + utf8::Text::fromBytes(strerror(error)))
{
}

std::string readFile(const utf8::Text& pathName)
{
    FILE* pFile = platform::openFile(pathName.c_str(), "rb");
    if (pFile == NULL)
        throw TFileFailure(pathName, errno);
    std::string data;
    char buffer[4096];
    size_t size;
    while ((size = fread(buffer, 1, sizeof(buffer), pFile)) > 0)
        data.append(buffer, size);
    const bool bFailed = ferror(pFile) != 0;
    const i32 error = errno;
    fclose(pFile);
    if (bFailed)
        throw TFileFailure(pathName, error);
    return data;
}

void writeFile(const utf8::Text& pathName, const std::string& data)
{
    if (!platform::writeWholeFile(pathName.c_str(), data))
        throw TFileFailure(pathName, errno);
}
