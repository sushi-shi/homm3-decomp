// Resource archive selection and disk-header layouts shared by the resource readers.
#ifndef HOMM3_RESOURCEMANAGER_ARCHIVE_H
#define HOMM3_RESOURCEMANAGER_ARCHIVE_H

#include "platform.h"

// LoadSoundHeaders allocates (3*count + 6) * 16 bytes and reads 48*count
// bytes. GetSoundFile independently uses the filename, offset and size
// fields.
struct SoundHeaderStruct {
    char filename[40];
    int offset;
    int size;
};

// The sound archives' directories, counts and file handles. The game's
// loader (LoadSoundHeaders, smackmgr.cpp) fills them; GetSoundFile binds
// each header/count/handle trio through its startup descriptor table.
extern SoundHeaderStruct* SoundHeader;
extern SoundHeaderStruct* SoundHeaderCD;
extern SoundHeaderStruct* g_discSoundHeaders;
extern int numSound;
extern int numSoundCD;
extern int g_discSoundEntryCount;
extern HANDLE SoundFile;
extern HANDLE SoundFileCD;
extern HANDLE g_discSoundFile;

// The four state-selected rows contain three (count, LOD-index-list)
// pairs. The first serves sprites, the second bitmaps, and the final
// pair serves the sound-header archives.
struct TResourceArchiveList {
public:
    int m_count;
    const int* m_indices;
};

struct TResourceArchiveContext {
public:
    TResourceArchiveContext(int spriteCount, const int* sprites,
                            int bitmapCount, const int* bitmaps,
                            int soundCount, const int* sounds)
    {
        m_sprites.m_count = spriteCount;
        m_sprites.m_indices = sprites;
        m_bitmaps.m_count = bitmapCount;
        m_bitmaps.m_indices = bitmaps;
        m_sounds.m_count = soundCount;
        m_sounds.m_indices = sounds;
    }

    TResourceArchiveList m_sprites;
    TResourceArchiveList m_bitmaps;
    TResourceArchiveList m_sounds;
};

struct TBitmapResourceHeader {
public:
    int DataSize;
    int Width;
    int Height;
};

struct TResourceLODSlot;
extern TResourceLODSlot g_resourceLodSlots[];
extern TResourceArchiveContext g_resourceArchiveContexts[4];

// Each of the three descriptors points at one header array, its count,
// and the Windows file handle used for the positioned read.
struct TSoundHeaderDescriptor {
public:
    TSoundHeaderDescriptor(SoundHeaderStruct** sounds, int* count, HANDLE* file)
        : m_sounds(sounds), m_count(count), m_file(file)
    {
    }

    SoundHeaderStruct** m_sounds;
    int* m_count;
    HANDLE* m_file;
};

#endif
