// Sound archive directories shared by the resource manager and the sound loader.
#ifndef HOMM3_RESOURCEMANAGER_ARCHIVE_H
#define HOMM3_RESOURCEMANAGER_ARCHIVE_H

#include "va.h"

#include "platform.h"

// Dreamcast SoundHeaderStruct proves filename[40], signed int offset/size
// at +40/+44 and size 48. LoadSoundHeaders (0x5984a0) allocates
// (3*count + 6) * 16 bytes and reads 48*count bytes. load_sample_data
// (0x55c130) independently uses the filename, offset and size fields.
struct SoundHeaderStruct {
    char filename[40];
    int offset;
    int size;
};
SIZE(SoundHeaderStruct, 0x30);

// The sound archives' directories, counts and file handles. They are
// ResourceManager's: resourcemanager.cpp defines them in all three images
// (the editors link no smackmgr.obj), Dreamcast's six lie in
// resourcemanager.obj's data, and Loki's map editor keeps them beside
// ResourceManager's statics. The game's loader (LoadSoundHeaders,
// smackmgr.cpp) fills them; load_sample_data binds each header/count/handle
// trio through its startup descriptor table.
extern SoundHeaderStruct* SoundHeader;
extern SoundHeaderStruct* SoundHeaderCD;
extern SoundHeaderStruct* g_discSoundHeaders;
extern int numSound;
extern int numSoundCD;
extern int g_discSoundEntryCount;
extern HANDLE SoundFile;
extern HANDLE SoundFileCD;
extern HANDLE g_discSoundFile;

#endif
