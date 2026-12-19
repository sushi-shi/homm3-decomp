#include "va.h"

#include <zlib.h>

#include "gzfile.h"

VA(0x004d6c50, 0x76)
MAC_ADDRESS(0x221b9c, 0x7c)
TGzFile::TGzFile(const char* path, const char* mode)
    : m_file(gzopen(path, mode))
{
    if (m_file == NULL)
        throw TOpenFailure();
}

VA_COMPGEN(0x004d6cd0, 0x21, SCALAR_DELETING_DTOR, TGzFile)

VA_COMPGEN(0x004d6d00, 0x5, IMPLICIT_DTOR, TOpenFailure)

VA_COMPGEN(0x004d6d10, 0x1C, IMPLICIT_COPY_CTOR, TOpenFailure)

VA_COMPGEN(0x004d6d30, 0x21, SCALAR_DELETING_DTOR, TOpenFailure)

VA(0x004d6d60, 0x19)
MAC_ADDRESS(0x221c6c, 0x6c)
TGzFile::~TGzFile()
{
    gzclose(m_file);
}

VA(0x004d6d80, 0x16)
MAC_ADDRESS(0x221cd8, 0x24)
OD_ADDRESS(0x569a10, 0x27)
unsigned int TGzFile::read(void* data, unsigned int size)
{
    return gzread(m_file, data, size);
}

VA(0x004d6da0, 0x16)
MAC_ADDRESS(0x221cfc, 0x24)
OD_ADDRESS(0x569a40, 0x27)
unsigned int TGzFile::write(const void* data, unsigned int size)
{
    // zlib 1.1.3 takes const voidp, a const pointer to writable data.
    return gzwrite(m_file, const_cast<void*>(data), size);
}
