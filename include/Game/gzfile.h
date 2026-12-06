// gzfile.h - the Complete zlib-backed TAbstractFile implementation.
#ifndef HOMM3_GZFILE_H
#define HOMM3_GZFILE_H

#include <exception>

#include "armygrp.h"

// Complete wraps the gz handle in an eight-byte polymorphic stream. The
// virtual table holds deleting cleanup / read / write. game::SaveGame
// constructs it and closes it.
//
// The handle is a member initializer.
class TGzFile : public TAbstractFile {
public:
    class TOpenFailure : public std::exception {
    };
    TGzFile(const char* path, const char* mode);
    ~TGzFile();
    virtual int read(void* data, int size);
    virtual int write(const void* data, int size);
    void* m_file;  // the gzFile handle gzopen returned
};

#endif
