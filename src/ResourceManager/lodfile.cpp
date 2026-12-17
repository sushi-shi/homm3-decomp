#include "va.h"

#include <stdlib.h>
#include <string.h>
#include <string>

#include "lodfile.h"

// Retail bug (latent): dataBuffer is freed but not cleared, and open()
// does not reset it, so the first pointAt() on a reopened archive deletes
// the same buffer again.
VA(0x004fa590, 0x77)
DC_ADDRESS(0x0e908c, 0x34)
MAC_ADDRESS(0x11b598, 0x5c)
OD_ADDRESS(0x59e260, 0x62)
DC_LOC(38, 12)
void LODFile::clear()
{
    if (!opened)
        return;
    subindex.clear();
    fclose(fileptr);
    delete[] dataBuffer;
    opened = 0;
}

// Loki h3maped 0x081965b4 preserves the stdio backend. The Dreamcast
// implementation uses DCftell and its mapped-file cursor instead.
DC_ADDRESS(0x0e90c0, 0x3e)
DC_LOC(53, 13)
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

// Loki h3maped 0x08196628 writes a default header and reserves 10,000
// directory records. Its body stands between GetFileSize and getDataPtr.
// Complete's CRT loads ftell and fopen before the comparison routine.
// Dreamcast's LODFile record declares create (type 0x46a5) and emits no body.
// @dc-unemitted-body: 0x46a5 loki:0x08196628 create__7LODFilePCc
int LODFile::create(const char* filename)
{
    if (opened)
        return 1;

    LODHeader newHeader;
    strcpy(LODFileName, filename);
    fileptr = fopen(LODFileName, "wb+");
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

// DC's getDataPtr is an ordinary helper called at pointAt line 431. The PC
// version seeks the archive stream before returning its handle.
//
// Evidence: the FILE* return fits the SoD 3.1 jump table.
DC_ADDRESS(0x0e9100, 0x54)
MAC_ADDRESS(0x11b5f4, 0x8c)
DC_LOC(72, 14)
FILE* LODFile::getDataPtr(const char* item_name)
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

VA(0x004fa610, 0x45)
DC_ADDRESS(0x0e9154, 0x42)
MAC_ADDRESS(0x11b680, 0x70)
OD_ADDRESS(0x59e5e0, 0x65)
DC_LOC(93, 11)
LODEntry* LODFile::getItemIndex(const char* item_name)
{
    if (!opened)
        return NULL;
    Find(0, numEntries, item_name);
    if (matchindex >= 0)
        return &subindex[matchindex];
    return NULL;
}

// Loki h3maped (exist__7LODFilePCc) returns bool through an explicit pair.
DC_ADDRESS(0x0e9198, 0x26)
DC_LOC(112, 6)
bool LODFile::exist(const char* item_name)
{
    Find(0, numEntries, item_name);
    if (matchindex >= 0)
        return true;
    return false;
}

// Mac retains both recursive calls. DC's three calls name stricmp.
// Retail first pulls the CRT comparison behind fread, at the standalone
// qsort comparator below. Find's OLDNAMES spelling reaches the same code.
VA(0x004fa660, 0x113)
DC_ADDRESS(0x0e91c0, 0xf2)
MAC_ADDRESS(0x11b6f0, 0x148)
OD_ADDRESS(0x59e6b0, 0x182)
DC_LOC(125, 60)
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

DC_ADDRESS(0x0e92b4, 0x44)
DC_LOC(189, 29)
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

// Loki h3maped 0x08196b34. Complete pulls zlib's compress.obj before
// uncompr.obj. The archive writer can reuse an existing entry's file
// extent and stores incompressible data without a compression header.
// Dreamcast's LODFile record declares addItem (type 0x46ab) and emits no
// body.
// @dc-unemitted-body: 0x46ab loki:0x08196b34 addItem__7LODFileR8LODEntryPvib
int LODFile::addItem(LODEntry& entry, void* data, int failIfPresent, bool compressItem)
{
    if (!opened)
        return LOD_NOT_OPEN;

    unsigned char* buffer;
    unsigned long size = entry.size;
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
        size = entry.size;
        buffer = new unsigned char[size];
        memcpy(buffer, data, size);
        entry.csize = 0;
    }

    unsigned long offset = 0;
    int reuse = 0;
    if (exist(entry.name)) {
        if (!failIfPresent) {
            Find(0, numEntries, entry.name);
            if (matchindex >= 0) {
                if (subindex[matchindex].csize > 0) {
                    if (size <= static_cast<unsigned long>(subindex[matchindex].csize))
                        reuse = 1;
                } else if (size <= static_cast<unsigned long>(subindex[matchindex].size)) {
                    reuse = 1;
                }
            }
        } else {
            // The original returns without releasing its temporary on this path.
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
    printf("%s added at file offset: %lu\n", entry.name, offset);
    delete[] buffer;
    return LOD_NO_ERROR;
}

// Dead in retail (never called; SoD 3.1 /Od 0x59ee00, unconfirmed in
// Complete): nothing calls it, so the linker drops its body.
// Loki h3maped 0x08196fc4, between addItem and LODEntry's constructor as
// here. Nothing calls it in any native image. It drops the entry from the
// directory, rewrites the header and directory, and writes one blank entry
// over the old last slot; the item's data stays in the file. When the name
// is absent it skips the search and erases the last match, as Loki does.
// Dreamcast's LODFile record declares deleteItem (type 0x46a5) and emits no
// body.
// @dc-unemitted-body: 0x46a5 loki:0x08196fc4 deleteItem__7LODFilePCc
OD_ADDRESS(0x59ee00, 0x159)
int LODFile::deleteItem(const char* item_name)
{
    if (!opened)
        return LOD_NOT_OPEN;

    // The unoptimized SoD 3.1 body (/Od 0x59ee00, unreferenced) zeroes two
    // locals here that nothing reads; their names are not recovered.
    int unused1 = 0;
    int unused2 = 0;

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

// DC's seven source rows prove these five
// stores; inlined in open's vector-resize temporary.
DC_ADDRESS(0x0e92f8, 0x38)
MAC_ADDRESS(0x11b838, 0x1c)
DC_LOC(226, 10)
LODEntry::LODEntry()
{
    name[0] = 0;
    offset = 0;
    size = 0;
    attrib = 0;
    csize = 0;
}

VA(0x004fa780, 0x7B)
DC_ADDRESS(0x0e9330, 0x42)
MAC_ADDRESS(0x11b854, 0x7c)
OD_ADDRESS(0x59f010, 0x8e)
DC_LOC(240, 9)
LODFile::LODFile()
{
    fileptr = NULL;
    opened = 0;
    clear();
    dataBuffer = NULL;
}

VA(0x004fa800, 0x97)
DC_ADDRESS(0x0e9374, 0x48)
MAC_ADDRESS(0x11b934, 0x7c)
OD_ADDRESS(0x59f0d0, 0x56)
DC_LOC(252, 10)
LODFile::~LODFile()
{
    clear();
}

// Inlined into the one call site below in the game. It stands between the
// destructor and open, as Dreamcast's lines (252, 266, 277), Mac's bodies
// (0x11b934, 0x11b9b0, 0x11ba00) and the editors' out-of-line copy
// (h3ccmped 0x44a030) order them.
DC_ADDRESS(0x0e93bc, 0x60)
MAC_ADDRESS(0x11b9b0, 0x50)
DC_LOC(266, 7)
LODHeader::LODHeader()
{
    strcpy(LOD_ID, DATA_COMPGEN(0x0067fa58, lodSignature, "LOD"));
    version = 500;
    numEntries = 0;
    memset(reserved, 0, sizeof(reserved));
}

VA(0x004fa8a0, 0x1C4)
DC_ADDRESS(0x0e941c, 0x140)
MAC_ADDRESS(0x11ba00, 0x174)
OD_ADDRESS(0x59f1b0, 0x121)
DC_LOC(277, 61)
int LODFile::open(const char* filename, int flags)
{
    if (opened)
        clear();

    if (flags & 1)
        fileptr = fopen(filename,
            DATA_COMPGEN(0x00677d6c, lodReadMode, "rb"));
    else
        fileptr = fopen(filename,
            DATA_COMPGEN(0x0067fa5c, lodUpdateMode, "rb+"));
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

// DC set_filemap (lodfile.cpp:341) owns hFile/hFileMap/pFileMem at
// +0x188/+0x18c/+0x190 and opens a wide WinCE mapping. Complete's LODFile
// ends at +0x18c and uses stdio for its archive operations.

// _strcmpi, not Dreamcast's stricmp: the editors load LIBCMT's stricmp.obj
// right behind 87fmod (h3ccmped __strcmpi 0x453270, after _fmod 0x453230),
// which only a direct __strcmpi reference from this object does. Find's
// OLDNAMES spelling reaches stricmp.obj in a later search. Chinese SoD 3.1
// /Od (0x59f320) calls stricmp; the Complete spelling stays.
DC_ADDRESS(0x0e9654, 0x12)
DC_LOC(393, 5)
int __cdecl compare(const void* arg1, const void* arg2)
{
    const LODEntry* entry1 = static_cast<const LODEntry*>(arg1);
    const LODEntry* entry2 = static_cast<const LODEntry*>(arg2);
    return _strcmpi(entry1->name, entry2->name);
}

DC_ADDRESS(0x0e9668, 0x28)
DC_LOC(402, 21)
void LODFile::sort()
{
    qsort(&subindex[0], numEntries, sizeof(LODEntry), compare);
}

// Dead in retail (never called; SoD 3.1 /Od 0x59f3b0, unconfirmed in
// Complete): nothing calls it, so the linker drops its body.
// Loki h3maped's LODFile::pack (0x08197474, between sort and squishme):
// copies every item's stored bytes into a new "packed.lod" through a
// 128 KB buffer, rewrites their offsets, drops the nameless and empty
// entries and writes the compacted directory, padding the removed slots
// with empty records. Unreferenced in the SoD 3.1 game (/Od 0x59f3b0) and
// linked out of every retail image. Both buffers go back through scalar
// delete, as the /Od body has it. Dreamcast's LODFile record declares pack
// (type 0x46a7) and emits no body.
// @dc-unemitted-body: 0x46a7 loki:0x08197474 pack__7LODFile
OD_ADDRESS(0x59f3b0, 0x43d)
int LODFile::pack()
{
    int i;
    FILE* packedFile;
    if (!opened)
        return 1;

    LODHeader newHeader;
    packedFile = fopen("packed.lod", "wb+");
    if (!packedFile)
        return 1;

    LODEntry* entries = new LODEntry[10000];
    memset(entries, 0, 10000 * sizeof(LODEntry));
    fwrite(&newHeader, sizeof(newHeader), 1, packedFile);
    fwrite(entries, sizeof(LODEntry), 10000, packedFile);
    delete entries;
    entries = NULL;

    int bufferSize = 0x20000;
    unsigned char* buffer = new unsigned char[bufferSize];
    for (i = 0; i < numEntries; i++) {
        fseek(fileptr, subindex[i].offset, SEEK_SET);
        int remaining = subindex[i].csize > 0 ? subindex[i].csize
                                              : subindex[i].size;
        int position = ftell(packedFile);
        while (remaining > 0) {
            int chunk = remaining > bufferSize ? bufferSize : remaining;
            fread(buffer, 1, chunk, fileptr);
            fwrite(buffer, 1, chunk, packedFile);
            remaining -= chunk;
        }
        subindex[i].offset = position;
    }
    delete buffer;

    i = 0;
    int oldCount = numEntries;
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

// Loki h3maped 0x08197930. Retail pulls realloc.obj directly behind
// lodfile's ftell, fopen, fread and stricmp members, before misc.obj's
// lseek. No other retained member of the LOD reader calls realloc.
int LODFile::squishme()
{
    if (!opened)
        return LOD_NOT_OPEN;

    int i;
    unsigned char* buffer = NULL;
    LODEntry entry;
    for (i = 0; i < numEntries; ++i) {
        entry = subindex[i];
        buffer = static_cast<unsigned char*>(realloc(buffer, entry.size));
        pointAt(entry.name);
        read(buffer, entry.size);
        addItem(entry, buffer, 0, true);
    }
    // The native caller pairs realloc with array deletion.
    delete[] buffer;
    return LOD_NO_ERROR;
}

VA(0x004faa70, 0xAB)
DC_ADDRESS(0x0e9690, 0x4e)
MAC_ADDRESS(0x11bb74, 0x80)
OD_ADDRESS(0x59fa10, 0x96)
DC_LOC(430, 16)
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

VA(0x004fab20, 0x114)
DC_ADDRESS(0x0e96e0, 0x188)
MAC_ADDRESS(0x11bbf4, 0x174)
DC_LOC(452, 47)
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

VA_COMPGEN(0x004fac40, 0x26B, VECTOR_INSERT, LODEntry)
