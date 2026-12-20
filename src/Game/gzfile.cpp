#include "va.h"

#include <zlib.h>

#include "gzfile.h"

TGzFile::TGzFile(const char* path, const char* mode)
    : m_file(gzopen(path, mode))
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
    // An empty collection can have a null data pointer. zlib 1.1.3
    // treats crc32(crc, NULL, 0) as a request to restart the checksum.
    if (!size)
        return 0;
    return gzread(m_file, data, size);
}

unsigned int TGzFile::write(const void* data, unsigned int size)
{
    // Match read() even when another caller uses different block sizes.
    if (!size)
        return 0;
    // zlib 1.1.3 takes const voidp, a const pointer to writable data.
    return gzwrite(m_file, const_cast<void*>(data), size);
}
