#include "includes.h"

#include <string.h>

#include "diff.h"

#include "terrain.h"

class CDiffHeader
{
public:
    int m_numBytes;
    int m_oldNumBytes;
    bool m_copy;

    CDiffHeader(int numBytes, bool copy, int oldNumBytes)
        : m_numBytes(numBytes), m_oldNumBytes(oldNumBytes), m_copy(copy)
    {
    }
};

CDiffFile::CDiffFile()
{
}

unsigned char* CDiffFile::GetData()
{
    // Payload follows the serialized size word in the same allocation.
    return static_cast<unsigned char*>(static_cast<void*>(this + 1));
}

void* CDiffFile::Apply(unsigned char* oldSaveGame, int oldSaveGameSize)
{
    unsigned char* newSaveGame = new unsigned char[m_numBytes];
    unsigned char* diffData = GetData();
    unsigned int resultOffset = 0;
    int oldOffset = 0;
    unsigned int diffOffset = 0;

    while (resultOffset < m_numBytes) {
        CDiffHeader* header =
            static_cast<CDiffHeader*>(
                static_cast<void*>(diffData + diffOffset));
        if (header->m_copy) {
            diffOffset += sizeof(CDiffHeader);
            memcpy(newSaveGame + resultOffset,
                   diffData + diffOffset,
                   header->m_numBytes);
            diffOffset += header->m_numBytes;
            resultOffset += header->m_numBytes;
            oldOffset += header->m_oldNumBytes;
        } else {
            diffOffset += sizeof(CDiffHeader);
            memcpy(newSaveGame + resultOffset, oldSaveGame + oldOffset,
                   header->m_numBytes);
            resultOffset += header->m_numBytes;
            oldOffset += header->m_numBytes;
        }
    }

    return newSaveGame;
}

CDiffMaker::CDiffMaker(unsigned char* oldData, int oldSize,
                       unsigned char* newData, int newSize)
    : m_oldData(oldData), m_newData(newData),
      m_oldSize(oldSize), m_newSize(newSize)
{
}

// Ordinary helper defined before MakeDiff.
int CDiffMaker::CountSameBytes(int oldOffset, int newOffset)
{
    int count = 0;
    // Retail bug: the byte comparison runs before the two bounds checks,
    // so a run reaching the end of either buffer reads one byte past it.
    while (m_oldData[oldOffset + count] ==
           m_newData[newOffset + count]) {
        if (oldOffset + count >= m_oldSize)
            break;
        if (newOffset + count >= m_newSize)
            break;
        ++count;
    }
    return count;
}

bool CDiffMaker::FindNextSame(int oldOffset, int newOffset,
                              int& oldCount, int& newCount)
{
    oldCount = 1;
    newCount = 1;
    ++oldOffset;
    ++newOffset;

    for (;;) {
        for (int newDelta = 0; newDelta < 64; ++newDelta) {
            for (int oldDelta = 0; oldDelta < 64; ++oldDelta) {
                if (oldOffset + oldDelta + 16 >= m_oldSize)
                    return false;
                if (newOffset + newDelta + 16 >= m_newSize)
                    return false;

                if (memcmp(m_newData + newOffset + newDelta,
                           m_oldData + oldOffset + oldDelta, 16) == 0) {
                    newCount += newDelta;
                    oldCount += oldDelta;
                    return true;
                }
            }
        }

        oldOffset += 64;
        newOffset += 64;
        oldCount += 64;
        newCount += 64;
    }
}

CDiffFile* CDiffMaker::MakeDiff(unsigned long& diffSize)
{
    diffSize = 0;
    int oldOffset = 0;
    int diffOffset = 0;
    CDiffFile* diff =
        static_cast<CDiffFile*>(static_cast<void*>(
            new unsigned char[max(m_oldSize, m_newSize) + 5000]));
    int newOffset = 0;
    diffOffset += sizeof(unsigned int);

    for (;;) {
        int sameCount = CountSameBytes(oldOffset, newOffset);

        if (!sameCount) {
            int oldCount = 0;
            int newCount = 0;
            if (FindNextSame(oldOffset, newOffset, oldCount, newCount)) {
                CDiffHeader diffHeader(newCount, true, oldCount);
                memcpy(static_cast<unsigned char*>(static_cast<void*>(diff)) + diffOffset,
                       &diffHeader, sizeof(CDiffHeader));
                diffOffset += sizeof(CDiffHeader);
                memcpy(static_cast<unsigned char*>(static_cast<void*>(diff)) + diffOffset,
                       m_newData + newOffset, newCount);
                diffOffset += newCount;
                newOffset += newCount;
                oldOffset += oldCount;
            } else {
                CDiffHeader diffHeader(m_newSize - newOffset, true, 0);
                memcpy(static_cast<unsigned char*>(static_cast<void*>(diff)) + diffOffset,
                       &diffHeader, sizeof(CDiffHeader));
                diffOffset += sizeof(CDiffHeader);
                memcpy(static_cast<unsigned char*>(static_cast<void*>(diff)) + diffOffset,
                       m_newData + newOffset, m_newSize - newOffset);
                diffOffset += m_newSize - newOffset;
                break;
            }
        } else {
            CDiffHeader diffHeader(sameCount, false, 0);
            memcpy(static_cast<unsigned char*>(static_cast<void*>(diff)) + diffOffset,
                   &diffHeader, sizeof(CDiffHeader));
            diffOffset += sizeof(CDiffHeader);
            oldOffset += sameCount;
            newOffset += sameCount;
        }
    }

    diffSize = diffOffset;
    diff->m_numBytes = m_newSize;
    return diff;
}
