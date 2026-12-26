// Sound archive directories shared by the resource manager and the sound loader.
#ifndef HOMM3_RESOURCEMANAGER_ARCHIVE_H
#define HOMM3_RESOURCEMANAGER_ARCHIVE_H

#include "fixed_ints.h"
#include "platform.h"
#include "Platform/OpenFile.h"

struct SoundHeaderStruct {
    char filename[40];
    i32 offset;
    i32 size;
};

// LoadSoundHeaders fills the three directories. The sample loader groups
// each directory with its count and archive handle.
extern SoundHeaderStruct* SoundHeader;
extern SoundHeaderStruct* SoundHeaderCD;
extern SoundHeaderStruct* g_discSoundHeaders;
extern i32 numSound;
extern i32 numSoundCD;
extern i32 g_discSoundEntryCount;
extern platform::FileHandle SoundFile;
extern platform::FileHandle SoundFileCD;
extern platform::FileHandle g_discSoundFile;

#endif
