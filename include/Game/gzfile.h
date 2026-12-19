#ifndef HOMM3_GZFILE_H
#define HOMM3_GZFILE_H

#include <exception>

#include "abstractfile.h"

// Owns a zlib file handle for the lifetime of the stream. Opening a
// file can fail before the caller starts reading or writing it.
//
// Evidence: At 0x4d6c50 the call to gzopen falls between installation
// of the base and derived vtables, placing it in a member initializer.
// Dreamcast saves directly through a gz handle.
class TGzFile : public TAbstractFile {
public:
    // game::SaveGame catches this by const reference.
    //
    // Evidence: The catchable types at 0x677d48 include std::exception.
    class TOpenFailure : public std::exception {
    };
    TGzFile(const char* path, const char* mode);
    ~TGzFile();
    virtual unsigned int read(void* data, unsigned int size);
    virtual unsigned int write(const void* data, unsigned int size);
    void* m_file;
};

#endif  /* HOMM3_GZFILE_H */
