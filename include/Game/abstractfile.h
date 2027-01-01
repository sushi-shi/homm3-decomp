#ifndef HOMM3_ABSTRACTFILE_H
#define HOMM3_ABSTRACTFILE_H

#include "fixed_ints.h"
#include "TextImport/Map.h"

// The caller supplies the buffer. Both operations return the number
// of bytes transferred.
class TAbstractFile {
public:
    textimport::Map text;
    virtual ~TAbstractFile() {}
    virtual u32 read(void* data, u32 size) = 0;
    virtual u32 write(const void* data, u32 size) = 0;
};

#endif
