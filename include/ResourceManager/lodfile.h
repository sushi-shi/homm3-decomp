#ifndef HOMM3_LODFILE_H
#define HOMM3_LODFILE_H

#include <stdio.h>
#include <vector>
#include <zlib.h>

#include "fixed_ints.h"

// Directory entries give absolute file offsets. size is the number of
// bytes after decompression. A zero csize marks uncompressed data.
struct LODEntry {
    char name[16];
    i32 offset;
    i32 size;
    i32 attrib;
    i32 csize;

    LODEntry();
};

// The directory starts immediately after this header.
struct LODHeader {
    char LOD_ID[4];
    i32 version;
    i32 numEntries;
    char reserved[80];

    LODHeader();
};

class LODFile {
private:
    FILE* fileptr;
    char LODFileName[256];
    i32 opened;
    u8* dataBuffer;
    u32 dataBufferSize;
    i32 dataItemIndex;
    i32 dataPos;
    i32 matchindex;
    LODHeader header;

    void Find(u32 begin, u32 end, const char* item_name);
    FILE* getDataPtr(const char* item_name);

public:
    enum EError {
        LOD_NO_ERROR = 0,
        LOD_NOT_OPEN = 1,
        LOD_ALREADY_EXISTS = 2,
        LOD_CHAPTER_NOT_FOUND = 3,
        LOD_ITEM_NOT_FOUND = 4,
        LOD_NO_IO_BUFFER = 5
    };
    i32 numEntries;
    std::vector<LODEntry> subindex;
    void clear();
    i32 create(const char* filename);
    bool exist(const char* item_name);
    void sort();
    i32 deleteItem(const char* item_name);
    const char* getErrorString(i32 LODErr);
    i32 addItem(LODEntry& entry, void* data, i32 failIfPresent, bool compressItem);
    i32 GetFileSize();
    i32 pack();
    i32 squishme();
    bool pointAt(const char* itemName);
    i32 read(void* dest, i32 numBytes);
    LODEntry* getItemIndex(const char* item_name);
    i32 open(const char* filename, i32 flags);

    LODFile();
    ~LODFile();
};

#endif
