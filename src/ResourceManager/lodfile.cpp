#include <stdlib.h>
#include <string.h>
#include <string>

#include "lodfile.h"

// Retail bug (latent): dataBuffer is freed but not cleared, and open()
// does not reset it, so the first pointAt() on a reopened archive deletes
// the same buffer again.
void LODFile::clear()
{
    if (opened) {
        subindex.clear();
        fclose(fileptr);
        delete[] dataBuffer;
        opened = 0;
    }
}

int LODFile::GetFileSize()
{
    if (!opened)
        return 0;

    long position = ftell(fileptr);
    fseek(fileptr, 0, SEEK_END);
    long size = ftell(fileptr);
    fseek(fileptr, position, SEEK_SET);
    return size;
}

// Its body stands between GetFileSize and getDataPtr.
int LODFile::create(const char* filename)
{
    if (opened)
        return 1;

    LODHeader newHeader;
    strcpy(LODFileName, filename);
    fileptr = fopen(LODFileName, "wb+");
    if (!fileptr)
        return 3;

    const int reservedEntries = 10000;
    LODEntry* entries = new LODEntry[reservedEntries];
    memset(entries, 0, reservedEntries * sizeof(LODEntry));
    fwrite(&newHeader, sizeof(newHeader), 1, fileptr);
    fwrite(entries, sizeof(LODEntry), reservedEntries, fileptr);
    fclose(fileptr);
    fileptr = NULL;
    if (entries)
        delete[] entries;
    return 0;
}

// The PC version seeks the archive stream before returning its handle.
void* LODFile::getDataPtr(const char* item_name)
{
    if (!opened)
        return NULL;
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

void LODFile::Find(unsigned begin, unsigned end, const char* item_name)
{
    if (begin == end) {
        matchindex = -1;
        return;
    }

    unsigned half = (end - begin) / 2;
    unsigned i;
    int order = stricmp(item_name, subindex[begin + half].name);
    if (order == 0) {
        matchindex = begin + half;
        return;
    }
    if (order < 0) {
        if (end - begin > 4) {
            Find(begin, begin + half, item_name);
        } else {
            for (i = begin; i < end; i++) {
                if (stricmp(item_name, subindex[i].name) == 0) {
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
                if (stricmp(item_name, subindex[i].name) == 0) {
                    matchindex = i;
                    return;
                }
            }
            matchindex = -1;
        }
    }
}

char* LODFile::getErrorString(int LODErr)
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

int LODFile::addItem(LODEntry& entry, void* data, int failIfPresent, bool compressItem)
{
    if (!opened)
        return LOD_NOT_OPEN;

    unsigned long size = entry.size;
    unsigned char* buffer;
    if (compressItem) {
        size += (size >> 4) + 12;
        buffer = new unsigned char[size];
        compress(buffer, &size, static_cast<unsigned char*>(data), entry.size);
        entry.csize = size;
        if (size > static_cast<unsigned long>(entry.size)) {
            size = entry.size;
            memcpy(buffer, data, size);
            entry.csize = 0;
        }
    } else {
        buffer = new unsigned char[size];
        memcpy(buffer, data, size);
        entry.csize = 0;
    }

    unsigned long offset;
    bool reuse = false;
    if (exist(entry.name)) {
        // The original returns without releasing its temporary on this path.
        if (failIfPresent)
            return 4;
        Find(0, numEntries, entry.name);
        if (matchindex >= 0) {
            if (subindex[matchindex].csize > 0)
                reuse = size <= static_cast<unsigned long>(subindex[matchindex].csize);
            else
                reuse = size <= static_cast<unsigned long>(subindex[matchindex].size);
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
    printf("%s added at file offset: %lu\n", entry.name, offset);
    if (buffer)
        delete[] buffer;
    return LOD_NO_ERROR;
}

// Nothing calls it in any native image. It drops the entry from the
// directory, rewrites the header and directory, and writes one blank entry
// over the old last slot; the item's data stays in the file. When the name
// is absent it skips the search and erases the last match.
int LODFile::deleteItem(const char* item_name)
{
    if (!opened)
        return LOD_NOT_OPEN;

    if (exist(item_name)) {
        Find(0, numEntries, item_name);
        if (matchindex < 0)
            return LOD_ITEM_NOT_FOUND;
    }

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

LODEntry::LODEntry()
{
    name[0] = 0;
    offset = 0;
    size = 0;
    attrib = 0;
    csize = 0;
}

LODHeader::LODHeader()
{
    strcpy(LOD_ID, "LOD");
    version = 500;
    numEntries = 0;
    memset(reserved, 0, sizeof(reserved));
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

int LODFile::open(const char* filename, int flags)
{
    if (opened)
        clear();

    if (flags & 1)
        fileptr = fopen(filename,
            "rb");
    else
        fileptr = fopen(filename,
            "rb+");
    if (!fileptr)
        return 1;

    strcpy(LODFileName, filename);
    fread(&header, sizeof(header), 1, fileptr);
    numEntries = header.numEntries;
    subindex.resize(numEntries);
    fread(&subindex[0], sizeof(LODEntry), numEntries, fileptr);
    fseek(fileptr, 0, SEEK_SET);
    opened = 1;
    return 0;
}

int __cdecl compare(const void* arg1, const void* arg2)
{
    return stricmp(static_cast<const LODEntry*>(arg1)->name,
                     static_cast<const LODEntry*>(arg2)->name);
}

void LODFile::sort()
{
    qsort(&subindex[0], numEntries, sizeof(LODEntry), compare);
}

int LODFile::squishme()
{
    if (!opened)
        return LOD_NOT_OPEN;

    unsigned char* buffer = NULL;
    LODEntry entry;
    for (int i = 0; i < numEntries; ++i) {
        entry = subindex[i];
        buffer = static_cast<unsigned char*>(realloc(buffer, entry.size));
        pointAt(entry.name);
        read(buffer, entry.size);
        addItem(entry, buffer, 0, true);
    }
    if (buffer)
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

int LODFile::read(void* dest, int numBytes)
{
    if (!opened)
        return -1;
    if (dataItemIndex == -1)
        return -1;

    LODEntry indexEntry = subindex[dataItemIndex];
    bool compressed = indexEntry.csize != 0;
    if (compressed) {
        if (dataBuffer == NULL) {
            dataBuffer = new unsigned char[indexEntry.size];
            dataBufferSize = indexEntry.size;
            dataPos = 0;
            unsigned char* packed = new unsigned char[indexEntry.csize];
            fread(packed, 1, indexEntry.csize, fileptr);
            unsigned long bytesRead = dataBufferSize;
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
