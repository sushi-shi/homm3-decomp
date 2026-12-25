#include <zlib.h>

#include "Platform/GzFile.h"

#include "gzfile.h"

TGzFile::TGzFile(const char* path, const char* mode)
    : m_file(platform::openGzFile(path, mode))
{
    if (m_file == NULL)
        throw TOpenFailure();
}

TGzFile::TGzFile(const platform::FoundFile& found, const char* path)
    : m_file(platform::openFoundGzFile(found, path))
{
    if (m_file == NULL)
        throw TOpenFailure();
}

TGzFile::~TGzFile()
{
    gzclose(m_file);
}

u32 TGzFile::read(void* data, u32 size)
{
    return gzread(m_file, data, size);
}

u32 TGzFile::write(const void* data, u32 size)
{
    // zlib 1.1.3 takes const voidp, a const pointer to writable data.
    return gzwrite(m_file, const_cast<void*>(data), size);
}
