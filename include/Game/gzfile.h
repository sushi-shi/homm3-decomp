#ifndef HOMM3_GZFILE_H
#define HOMM3_GZFILE_H

#include <exception>

#include "fixed_ints.h"
#include "abstractfile.h"

// Owns a zlib file handle for the lifetime of the stream. Opening a
// file can fail before the caller starts reading or writing it.
class TGzFile : public TAbstractFile {
public:
    // game::SaveGame catches this by const reference.
    class TOpenFailure : public std::exception {
    };
    TGzFile(const char* path, const char* mode);
    // Takes over a gzFile.
    explicit TGzFile(void* opened);
    ~TGzFile();
    virtual u32 read(void* data, u32 size);
    virtual u32 write(const void* data, u32 size);
    void* m_file;
};

#endif
