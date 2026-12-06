#include "victor.h"

// The module's lock and its cleanup, entry 7 of g_victorModuleCleanups:
// the table pulls this member through it (docs/vc6/victor-library.md).
static VictorLock g_victorLock1;

// The threshold and the pixel size of one overlay at a time under the
// lock.
static int g_victorCoverThreshold;
static int g_victorCoverPixelBytes;

// One row of the overlay: each pixel of the second image brighter than
// the threshold covers the first's.
static void __stdcall victorCoverRow(const unsigned char* first, const unsigned char* second,
                                     unsigned char* destination, unsigned int count)
{
    int pixels = static_cast<int>(count) / g_victorCoverPixelBytes;
    int limit = g_victorCoverPixelBytes * g_victorCoverThreshold;
    while (pixels--) {
        if (g_victorCoverPixelBytes == 1) {
            if (static_cast<unsigned char>(limit) < *second)
                *destination = *second;
            else
                *destination = *first;
        } else {
            const unsigned char* source = second;
            if (static_cast<unsigned int>(second[2] + second[1] + second[0])
                <= static_cast<unsigned int>(limit))
                source = first;
            destination[0] = source[0];
            destination[1] = source[1];
            destination[2] = source[2];
        }
        first += g_victorCoverPixelBytes;
        second += g_victorCoverPixelBytes;
        destination += g_victorCoverPixelBytes;
    }
}

// The second image over the first where it is brighter than the threshold
// (0..255).
int __stdcall cover(int threshold, imgdes* first, imgdes* second, imgdes* destination)
{
    if (threshold < 0 || threshold > 255)
        return -5;
    if (!g_victorLock1.m_initialized) {
        InitializeCriticalSection(&g_victorLock1.m_section);
        g_victorLock1.m_initialized = 1;
    }
    EnterCriticalSection(&g_victorLock1.m_section);
    g_victorCoverThreshold = threshold;
    g_victorCoverPixelBytes = first->bmh->biBitCount >> 3;
    int status = victorCombineImages(first, second, destination, victorCoverRow, 0);
    LeaveCriticalSection(&g_victorLock1.m_section);
    return status;
}

void __cdecl victorDestroyLock1()
{
    if (g_victorLock1.m_initialized) {
        DeleteCriticalSection(&g_victorLock1.m_section);
        g_victorLock1.m_initialized = 0;
    }
}
