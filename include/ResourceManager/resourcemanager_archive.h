// Sound archive directories shared by the resource manager and the sound loader.
#ifndef HOMM3_RESOURCEMANAGER_ARCHIVE_H
#define HOMM3_RESOURCEMANAGER_ARCHIVE_H

#include "platform.h"
#include "Platform/OpenFile.h"

struct SoundHeaderStruct {
    char filename[40];
    int offset;
    int size;
};

// LoadSoundHeaders fills the three directories. The sample loader groups
// each directory with its count and archive handle.
extern SoundHeaderStruct* SoundHeader;
extern SoundHeaderStruct* SoundHeaderCD;
extern SoundHeaderStruct* g_discSoundHeaders;
extern int numSound;
extern int numSoundCD;
extern int g_discSoundEntryCount;
extern platform::FileHandle SoundFile;
extern platform::FileHandle SoundFileCD;
extern platform::FileHandle g_discSoundFile;

#endif
