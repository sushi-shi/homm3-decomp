#ifndef HOMM3_LODFILE_H
#define HOMM3_LODFILE_H

#include "va.h"

#include <stdio.h>
#include <vector>
#include <zlib.h>

// Directory entries give absolute file offsets. size is the number of
// bytes after decompression. A zero csize marks uncompressed data.
struct LODEntry {
    char name[16];
    int offset;
    int size;
    int attrib;
    int csize;

    LODEntry();
};
SIZE(LODEntry, 0x20);

// The directory starts immediately after this header.
struct LODHeader {
    char LOD_ID[4];
    int version;
    int numEntries;
    char reserved[80];

    LODHeader();
};
SIZE(LODHeader, 0x5c);

class LODFile {
private:
    FILE* fileptr;
    char LODFileName[256];
    int opened;
    unsigned char* dataBuffer;
    unsigned long dataBufferSize;
    int dataItemIndex;
    int dataPos;
    int matchindex;
    LODHeader header;

    void Find(unsigned begin, unsigned end, const char* item_name);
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
    int numEntries;
    std::vector<LODEntry> subindex;
    void clear();
    int create(const char* filename);
    bool exist(const char* item_name);
    void sort();
    int deleteItem(const char* item_name);
    char* getErrorString(int LODErr);
    int addItem(LODEntry& entry, void* data, int failIfPresent, bool compressItem);
    int GetFileSize();
    int pack();
    int squishme();
    bool pointAt(const char* itemName);
    int read(void* dest, int numBytes);
    LODEntry* getItemIndex(const char* item_name);
    int open(const char* filename, int flags);

    LODFile();
    ~LODFile();
};
SIZE(LODFile, 0x18c);

#endif  /* HOMM3_LODFILE_H */
