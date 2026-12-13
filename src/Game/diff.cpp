#include "va.h"
#include "includes.h"

#include <string.h>

#include "diff.h"

#include "terrain.h"

// E:\gamedcs\diff.cpp:43 CodeView type 0x54d4
// owns this record's single in-class constructor; only this TU uses it.
class CDiffHeader
{
public:
    int m_numBytes;
    int m_oldNumBytes;
    bool m_copy;

    DC_ADDRESS(0x0825b8, 0xe)
    DC_LOC(43, 6)
    CDiffHeader(int numBytes, bool copy, int oldNumBytes)
        : m_numBytes(numBytes), m_oldNumBytes(oldNumBytes), m_copy(copy)
    {
    }
};

DC_ADDRESS(0x0822e0, 0x4)
DC_LOC(52, 3)  // DC stub
CDiffFile::CDiffFile()
{
}

DC_ADDRESS(0x0822e4, 0x6)
MAC_ADDRESS(0x0a25c8, 0x8)
DC_LOC(57, 2)
unsigned char* CDiffFile::GetData()
{
    // Payload follows the serialized size word in the same allocation.
    return static_cast<unsigned char*>(static_cast<void*>(this + 1));
}

VA(0x00490f60, 0xc5)
DC_ADDRESS(0x0822ec, 0x8a)
MAC_ADDRESS(0x0a25d0, 0xcc)
DC_LOC(62, 41)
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

VA(0x00491030, 0x20)
DC_ADDRESS(0x082378, 0x14)
MAC_ADDRESS(0x0a269c, 0x14)
OD_ADDRESS(0x501850, 0x3b)
DC_LOC(107, 6)
CDiffMaker::CDiffMaker(unsigned char* oldData, int oldSize,
                       unsigned char* newData, int newSize)
    : m_oldData(oldData), m_newData(newData),
      m_oldSize(oldSize), m_newSize(newSize)
{
}

// Ordinary helper defined before MakeDiff.
DC_ADDRESS(0x08238c, 0x4c)
MAC_ADDRESS(0x0a26b0, 0x5c)
DC_LOC(115, 15)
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

VA(0x00491050, 0xed)
DC_ADDRESS(0x0823d8, 0xae)
MAC_ADDRESS(0x0a270c, 0x108)
DC_LOC(133, 35)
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

// DC lines 175 and 185 keep diffOffset as a zero-initialized local and then
// advance it past the serialized size word.
// DC lines 204/211, 222/226 and 237 address the whole allocation plus
// diffOffset. Lines 228, 248 and 252 prove the terminal break and the final
// diffSize/m_numBytes stores outside the loop's lexical scopes. The changed
// arm advances newOffset before oldOffset (DC 214/215); the same-data arm uses
// the opposite order (DC 242/243).
VA(0x00491140, 0x1bf)
DC_ADDRESS(0x082488, 0x130)
MAC_ADDRESS(0x0a2814, 0x1c0)  // linkorder + calls FindNextSame and emits 12-byte records
DC_LOC(174, 79)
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

// CDiffHeader's canonical source-local body is above at DC line 43.
