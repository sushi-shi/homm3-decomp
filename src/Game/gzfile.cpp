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
    close();
}

bool TGzFile::close()
{
    void* file = m_file;
    m_file = NULL;
    return file && gzclose(file) == Z_OK;
}

u32 TGzFile::read(void* data, u32 size)
{
    // An empty collection can have a null data pointer. zlib 1.1.3
    // treats crc32(crc, NULL, 0) as a request to restart the checksum.
    if (!size || !m_file)
        return 0;
    // The original writer restarts it in that way (docs/formats/saves.md).
    // zlib then reports an error behind the last record of such a file, which
    // is its end like any other.
    const i32 count = gzread(m_file, data, size);
    return count > 0 ? count : 0;
}

u32 TGzFile::write(const void* data, u32 size)
{
    if (!m_file)
        return 0;
    // zlib 1.1.3 takes const voidp, a const pointer to writable data.
    i32 written = gzwrite(m_file, const_cast<void*>(data), size);
    if (written < 0 || u32(written) != size) {
        // Some serializers ignore the byte count. Keep the error visible
        // to the final close even if a later buffer flush would succeed.
        close();
        return 0;
    }
    return written;
}
