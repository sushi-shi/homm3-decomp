// gzfile.cpp - the zlib-backed TAbstractFile every savegame, map and
// campaign write goes through.

// Complete wraps gz files in TAbstractFile.

#include <zlib.h>
#include <errno.h>

#include "gzfile.h"

#undef errno

// zlib uses a process-global errno cell even though the game links LIBCMT.
extern "C" {
int errno;
}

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

int TGzFile::read(void* data, int size)
{
    return gzread(m_file, data, size);
}

int TGzFile::write(const void* data, int size)
{
    return gzwrite(m_file, const_cast<void*>(data), size);
}
