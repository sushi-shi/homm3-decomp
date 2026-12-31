#include <stdlib.h>
#include <string.h>
#include <string>

#include "lodfile.h"
#include "text_compare.h"
#include "Platform/File.h"

void LODFile::clear()
{
    if (!opened)
        return;
    subindex.clear();
    fclose(fileptr);
    delete[] dataBuffer;
    // The game opened each archive once. A language archive is opened
    // again after this, and pointAt frees the buffer it finds.
    dataBuffer = NULL;
    dataBufferSize = 0;
    dataItemIndex = -1;
    opened = 0;
}

i32 LODFile::GetFileSize()
{
    if (!opened)
        return 0;

    i32 position = ftell(fileptr);
    fseek(fileptr, 0, SEEK_END);
    i32 size = ftell(fileptr);
    fseek(fileptr, position, SEEK_SET);
    return size;
}

// New archives reserve space for 10,000 entries. Only the first
// numEntries records belong to the directory.
//
//     byte 0       92                     320092
//          | header | 10000 x 32-byte rows | item data ... |
//                         offset --------->^
i32 LODFile::create(const char* filename)
{
    if (opened)
        return 1;

    LODHeader newHeader;
    strcpy(LODFileName, filename);
    fileptr = platform::openFile(LODFileName, "wb+");
    if (!fileptr)
        return 3;

    LODEntry* entries = new LODEntry[10000];
    memset(entries, 0, 10000 * sizeof(LODEntry));
    fwrite(&newHeader, sizeof(newHeader), 1, fileptr);
    fwrite(entries, sizeof(LODEntry), 10000, fileptr);
    fclose(fileptr);
    fileptr = NULL;
    delete[] entries;
    return 0;
}

// Position the archive stream at the start of the named item's data.
FILE* LODFile::getDataPtr(const char* item_name)
{
    if (!opened)
        return NULL;
    platform::beforeLoading();
    Find(0, numEntries, item_name);
    if (matchindex >= 0) {
        fseek(fileptr, subindex[matchindex].offset, SEEK_SET);
        dataItemIndex = matchindex;
        return fileptr;
    }
    return NULL;
}

LODEntry* LODFile::getItemIndex(const char* item_name)
{
    if (!opened)
        return NULL;
    Find(0, numEntries, item_name);
    if (matchindex >= 0)
        return &subindex[matchindex];
    return NULL;
}

bool LODFile::exist(const char* item_name)
{
    Find(0, numEntries, item_name);
    if (matchindex >= 0)
        return true;
    return false;
}

// Search the sorted range [begin,end). Scan the last four entries or
// fewer directly. A miss always sets matchindex to -1.
void LODFile::Find(u32 begin, u32 end, const char* item_name)
{
    if (begin == end) {
        matchindex = -1;
        return;
    }

    u32 half = (end - begin) / 2;
    u32 i;
    i32 order = compareIgnoringCase(item_name, subindex[begin + half].name);
    if (order == 0) {
        matchindex = begin + half;
        return;
    }
    if (order < 0) {
        if (end - begin > 4) {
            Find(begin, begin + half, item_name);
        } else {
            for (i = begin; i < end; i++) {
                if (compareIgnoringCase(item_name, subindex[i].name) == 0) {
                    matchindex = i;
                    return;
                }
            }
            matchindex = -1;
        }
    } else {
        if (end - begin > 4) {
            Find(begin + half, end, item_name);
        } else {
            for (i = begin; i < end; i++) {
                if (compareIgnoringCase(item_name, subindex[i].name) == 0) {
                    matchindex = i;
                    return;
                }
            }
            matchindex = -1;
        }
    }
}

const char* LODFile::getErrorString(i32 LODErr)
{
    switch (LODErr) {
    case LOD_NO_ERROR: return "LOD File: No Error";
    case LOD_NOT_OPEN: return "LOD File: no LOD file has been opened";
    case LOD_ALREADY_EXISTS: return "LOD File: chapter or entry already exists";
    case LOD_CHAPTER_NOT_FOUND: return "LOD File: chapter not found";
    case LOD_ITEM_NOT_FOUND: return "LOD File: item not found";
    case LOD_NO_IO_BUFFER: return "LOD File: IO buffer not set";
    default: return "LOD File: Not a valid error code.";
    }
}

// A replacement can reuse the old space if it fits. Otherwise append the
// data and update the directory, leaving the old bytes in the file.
i32 LODFile::addItem(LODEntry& entry, void* data, i32 failIfPresent, bool compressItem)
{
    if (!opened)
        return LOD_NOT_OPEN;

    u8* buffer;
    uLongf size = entry.size;
    if (compressItem) {
        size += (size >> 4) + 12;
        buffer = new u8[size];
        compress(buffer, &size, static_cast<u8*>(data), entry.size);
        entry.csize = size;
        if (size > static_cast<u32>(entry.size)) {
            size = entry.size;
            memcpy(buffer, data, size);
            entry.csize = 0;
        }
    } else {
        size = entry.size;
        buffer = new u8[size];
        memcpy(buffer, data, size);
        entry.csize = 0;
    }

    u32 offset = 0;
    i32 reuse = 0;
    if (exist(entry.name)) {
        if (!failIfPresent) {
            Find(0, numEntries, entry.name);
            if (matchindex >= 0) {
                if (subindex[matchindex].csize > 0) {
                    if (size <= static_cast<u32>(subindex[matchindex].csize))
                        reuse = 1;
                } else if (size <= static_cast<u32>(subindex[matchindex].size)) {
                    reuse = 1;
                }
            }
        } else {
            // Retail bug: Rejecting a duplicate leaks the temporary buffer.
            return 4;
        }
        if (reuse) {
            fseek(fileptr, subindex[matchindex].offset, SEEK_SET);
        } else {
            fseek(fileptr, 0, SEEK_END);
            subindex[matchindex].offset = ftell(fileptr);
        }
        offset = ftell(fileptr);
        fwrite(buffer, size, 1, fileptr);
        subindex[matchindex].size = entry.size;
        subindex[matchindex].csize = entry.csize;
        subindex[matchindex].attrib = entry.attrib;
    } else {
        fseek(fileptr, 0, SEEK_END);
        entry.offset = ftell(fileptr);
        offset = ftell(fileptr);
        fwrite(buffer, size, 1, fileptr);
        subindex.push_back(entry);
        header.numEntries = numEntries = subindex.size();
        sort();
    }

    fseek(fileptr, 0, SEEK_SET);
    fwrite(&header, sizeof(header), 1, fileptr);
    fwrite(&subindex[0], sizeof(LODEntry), numEntries, fileptr);
    printf("%s added at file offset: %u\n", entry.name, offset);
    delete[] buffer;
    return LOD_NO_ERROR;
}

// Never called.
// Drop the directory record and clear the last slot. The item's data
// stays in the archive.
i32 LODFile::deleteItem(const char* item_name)
{
    if (!opened)
        return LOD_NOT_OPEN;

    if (exist(item_name)) {
        Find(0, numEntries, item_name);
        if (matchindex < 0)
            return LOD_ITEM_NOT_FOUND;
    }

    // Retail bug: On a miss, exist leaves matchindex at -1. The erase
    // then points one entry before the directory.
    subindex.erase(subindex.begin() + matchindex);
    header.numEntries = numEntries = subindex.size();
    fseek(fileptr, 0, SEEK_SET);
    fwrite(&header, sizeof(header), 1, fileptr);
    fwrite(&subindex[0], sizeof(LODEntry), numEntries, fileptr);
    LODEntry blank;
    fwrite(&blank, sizeof(LODEntry), 1, fileptr);
    printf("%s deleted\n", item_name);
    return LOD_NO_ERROR;
}

// Only the first byte of an empty name is initialized.
LODEntry::LODEntry()
{
    name[0] = 0;
    offset = 0;
    size = 0;
    attrib = 0;
    csize = 0;
}

LODFile::LODFile()
{
    fileptr = NULL;
    opened = 0;
    clear();
    dataBuffer = NULL;
}

LODFile::~LODFile()
{
    clear();
}

// New archives use version 500, as in H3ab_bmp.lod. The reader also
// accepts older headers such as version 200 in H3bitmap.lod.
LODHeader::LODHeader()
{
    strcpy(LOD_ID, "LOD");
    version = 500;
    numEntries = 0;
    memset(reserved, 0, sizeof(reserved));
}

// The same directory layout is used by the game LODs and optional PAC
// archives. Some packages have empty entries, with zero length and offset.
static bool readLodIndex(FILE* file, LODHeader& header, std::vector<LODEntry>& index)
{
    if (fseek(file, 0, SEEK_END))
        return false;
    i32 length = ftell(file);
    if (length < i32(sizeof(header)) || fseek(file, 0, SEEK_SET)
        || fread(&header, sizeof(header), 1, file) != 1
        || memcmp(header.LOD_ID, "LOD", sizeof(header.LOD_ID)) || header.numEntries < 0
        || u32(header.numEntries) > (length - sizeof(header)) / sizeof(LODEntry))
        return false;

    index.resize(header.numEntries);
    if (!index.empty() && fread(&index[0], sizeof(LODEntry), index.size(), file) != index.size())
        return false;
    i32 first = sizeof(header) + index.size() * sizeof(LODEntry);
    for (i32 i = 0; i < header.numEntries; ++i) {
        const LODEntry& item = index[i];
        if (!memchr(item.name, 0, sizeof(item.name)) || item.size < 0 || item.csize < 0
            || item.offset < 0 || item.offset > length)
            return false;
        i32 stored = item.csize ? item.csize : item.size;
        if (stored && (item.offset < first || stored > length - item.offset))
            return false;
    }
    return fseek(file, 0, SEEK_SET) == 0;
}

i32 LODFile::open(const char* filename, i32 flags)
{
    if (opened)
        clear();
    numEntries = 0;
    if (strlen(filename) >= sizeof(LODFileName))
        return LOD_NOT_OPEN;

    if (flags & 1)
        fileptr = platform::openFile(filename,
            "rb");
    else
        fileptr = platform::openFile(filename,
            "rb+");
    if (!fileptr)
        return 1;

    if (!readLodIndex(fileptr, header, subindex)) {
        subindex.clear();
        fclose(fileptr);
        fileptr = NULL;
        return LOD_NOT_OPEN;
    }
    strcpy(LODFileName, filename);
    numEntries = header.numEntries;
    opened = 1;
    return 0;
}

// In the convention that qsort calls.
int PLATFORM_CALL compare(const void* arg1, const void* arg2)
{
    const LODEntry* entry1 = static_cast<const LODEntry*>(arg1);
    const LODEntry* entry2 = static_cast<const LODEntry*>(arg2);
    return compareIgnoringCase(entry1->name, entry2->name);
}

void LODFile::sort()
{
    qsort(&subindex[0], numEntries, sizeof(LODEntry), compare);
}

// Never called.
// Copy the stored bytes of each item into packed.lod, then remove
// nameless and empty entries from the new directory.
i32 LODFile::pack()
{
    i32 i;
    FILE* packedFile;
    if (!opened)
        return 1;

    LODHeader newHeader;
    packedFile = platform::openFile("packed.lod", "wb+");
    if (!packedFile)
        return 1;

    LODEntry* entries = new LODEntry[10000];
    memset(entries, 0, 10000 * sizeof(LODEntry));
    fwrite(&newHeader, sizeof(newHeader), 1, packedFile);
    fwrite(entries, sizeof(LODEntry), 10000, packedFile);
    // Retail bug: the original frees this array and the buffer with a scalar
    // delete.
    delete[] entries;

    i32 bufferSize = 0x20000;
    u8* buffer = new u8[bufferSize];
    for (i = 0; i < numEntries; i++) {
        fseek(fileptr, subindex[i].offset, SEEK_SET);
        i32 remaining = subindex[i].csize > 0 ? subindex[i].csize
                                              : subindex[i].size;
        i32 position = ftell(packedFile);
        while (remaining > 0) {
            i32 chunk = remaining > bufferSize ? bufferSize : remaining;
            fread(buffer, 1, chunk, fileptr);
            fwrite(buffer, 1, chunk, packedFile);
            remaining -= chunk;
        }
        // Retail bug: The open archive now holds offsets into packed.lod.
        subindex[i].offset = position;
    }
    delete[] buffer;

    i = 0;
    i32 oldCount = numEntries;
    while (i < numEntries) {
        if (!strlen(subindex[i].name) || !subindex[i].size) {
            subindex.erase(subindex.begin() + i);
            header.numEntries = subindex.size();
            numEntries = header.numEntries;
        } else {
            i++;
        }
    }

    fseek(packedFile, 0, SEEK_SET);
    fwrite(&header, sizeof(header), 1, packedFile);
    fwrite(&subindex[0], sizeof(LODEntry), numEntries, packedFile);
    LODEntry emptyEntry;
    for (i = 0; i < oldCount - numEntries; i++)
        fwrite(&emptyEntry, sizeof(emptyEntry), 1, packedFile);
    fclose(packedFile);
    return 0;
}

// Rewrite every entry in place or append it, requesting compression.
i32 LODFile::squishme()
{
    if (!opened)
        return LOD_NOT_OPEN;

    i32 i;
    u8* buffer = NULL;
    LODEntry entry;
    for (i = 0; i < numEntries; ++i) {
        entry = subindex[i];
        buffer = static_cast<u8*>(realloc(buffer, entry.size));
        pointAt(entry.name);
        read(buffer, entry.size);
        addItem(entry, buffer, 0, true);
    }
    // Retail bug: The buffer came from realloc.
    delete[] buffer;
    return LOD_NO_ERROR;
}

bool LODFile::pointAt(const char* itemName)
{
    if (!getDataPtr(itemName)) {
        dataItemIndex = -1;
        dataPos = -1;
        return false;
    } else {
        dataItemIndex = matchindex;
        dataPos = 0;
        delete[] dataBuffer;
        dataBuffer = NULL;
        dataBufferSize = 0;
        return true;
    }
}

// A compressed item is unpacked in full on the first read. Later reads
// use the same buffer until pointAt selects another item.
//
//   raw      fileptr -> [ requested bytes ] ...
//   packed   fileptr -> [ csize bytes ] -> [ size bytes in memory ]
//                                                ^ dataPos
//
// Retail bug: Nothing keeps numBytes inside the current item. A longer
// read runs into the next item or past the end of the unpacked buffer. The
// game's own archives never cause one. A damaged or edited archive can.
i32 LODFile::read(void* dest, i32 numBytes)
{
    if (!opened)
        return -1;
    if (dataItemIndex == -1)
        return -1;

    LODEntry indexEntry = subindex[dataItemIndex];
    bool compressed = indexEntry.csize != 0;
    if (compressed) {
        if (dataBuffer == NULL) {
            dataBuffer = new u8[indexEntry.size];
            dataBufferSize = indexEntry.size;
            dataPos = 0;
            u8* packed = new u8[indexEntry.csize];
            fread(packed, 1, indexEntry.csize, fileptr);
            uLongf bytesRead = dataBufferSize;
            uncompress(dataBuffer, &bytesRead, packed, indexEntry.csize);
            delete[] packed;
        }
        memcpy(dest, dataBuffer + dataPos, numBytes);
        dataPos += numBytes;
    } else {
        fread(dest, 1, numBytes, fileptr);
    }
    return 0;
}
