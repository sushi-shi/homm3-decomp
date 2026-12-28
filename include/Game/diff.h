#ifndef HOMM3_DIFF_H
#define HOMM3_DIFF_H

#include "fixed_ints.h"

class CDiffFile
{
private:
    CDiffFile();

public:
    u32 m_numBytes;

    u8* GetData();

    void* Apply(u8* oldSaveGame, i32 oldSaveGameSize);
};

class CDiffMaker
{
public:
    u8* m_oldData;
    u8* m_newData;
    i32 m_oldSize;
    i32 m_newSize;

    CDiffMaker(u8* oldData, i32 oldSize,
               u8* newData, i32 newSize);

    CDiffFile* MakeDiff(u32& diffSize);

protected:
    i32 CountSameBytes(i32 oldOffset, i32 newOffset);
    bool FindNextSame(i32 oldOffset, i32 newOffset,
                      i32& oldCount, i32& newCount);
};

#endif
