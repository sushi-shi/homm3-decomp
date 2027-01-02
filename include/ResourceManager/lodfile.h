#ifndef HOMM3_LODFILE_H
#define HOMM3_LODFILE_H

#include <stdio.h>
#include <vector>
#include <zlib.h>

#include "fixed_ints.h"
#include "Platform/Utf8.h"

// Directory entries give absolute file offsets. size is the number of
// bytes after decompression. A zero csize marks uncompressed data.
struct LODEntry {
    utf8::Field<16> name;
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
    i32 opened;
    u8* dataBuffer;
    u32 dataBufferSize;
    i32 dataItemIndex;
    i32 dataPos;
    i32 matchindex;
    LODHeader header;

    void Find(u32 begin, u32 end, utf8::View item_name);
    FILE* getDataPtr(utf8::View item_name);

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
    i32 create(utf8::View filename);
    bool exist(utf8::View item_name);
    void sort();
    i32 deleteItem(utf8::View item_name);
    utf8::View getErrorString(i32 LODErr);
    i32 addItem(LODEntry& entry, void* data, i32 failIfPresent, bool compressItem);
    i32 GetFileSize();
    i32 pack();
    i32 squishme();
    bool pointAt(utf8::View itemName);
    i32 read(void* dest, i32 numBytes);
    LODEntry* getItemIndex(utf8::View item_name);
    i32 open(utf8::View filename, i32 flags);

    LODFile();
    ~LODFile();
};

#endif
