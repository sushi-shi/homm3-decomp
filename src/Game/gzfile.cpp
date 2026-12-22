#include <zlib.h>

#include "Platform/GzFile.h"

#include "gzfile.h"

TGzFile::TGzFile(const char* path, const char* mode)
    : m_file(platform::openGzFile(path, mode))
{
    if (m_file == NULL)
        throw TOpenFailure();
}

TGzFile::~TGzFile()
{
    gzclose(m_file);
}

unsigned int TGzFile::read(void* data, unsigned int size)
{
    return gzread(m_file, data, size);
}

unsigned int TGzFile::write(const void* data, unsigned int size)
{
    // zlib 1.1.3 takes const voidp, a const pointer to writable data.
    return gzwrite(m_file, const_cast<void*>(data), size);
}
