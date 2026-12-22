#ifndef HOMM3_GZFILE_H
#define HOMM3_GZFILE_H

#include <exception>

#include "abstractfile.h"

// Owns a zlib file handle for the lifetime of the stream. Opening a
// file can fail before the caller starts reading or writing it.
class TGzFile : public TAbstractFile {
public:
    // game::SaveGame catches this by const reference.
    class TOpenFailure : public std::exception {
    };
    TGzFile(const char* path, const char* mode);
    ~TGzFile();
    bool close();
    virtual unsigned int read(void* data, unsigned int size);
    virtual unsigned int write(const void* data, unsigned int size);
    void* m_file;
};

#endif
