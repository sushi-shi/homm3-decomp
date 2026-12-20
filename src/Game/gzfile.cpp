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
    close();
}

bool TGzFile::close()
{
    void* file = m_file;
    m_file = NULL;
    return file && gzclose(file) == Z_OK;
}

unsigned int TGzFile::read(void* data, unsigned int size)
{
    // An empty collection can have a null data pointer. zlib 1.1.3
    // treats crc32(crc, NULL, 0) as a request to restart the checksum.
    if (!size || !m_file)
        return 0;
    return gzread(m_file, data, size);
}

unsigned int TGzFile::write(const void* data, unsigned int size)
{
    // Match read() even when another caller uses different block sizes.
    if (!size || !m_file)
        return 0;
    // zlib 1.1.3 takes const voidp, a const pointer to writable data.
    int written = gzwrite(m_file, const_cast<void*>(data), size);
    if (written < 0 || unsigned(written) != size) {
        // Some serializers ignore the byte count. Keep the error visible
        // to the final close even if a later buffer flush would succeed.
        close();
        return 0;
    }
    return written;
}
