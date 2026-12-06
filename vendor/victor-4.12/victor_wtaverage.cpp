#include "victor.h"

// The module's lock and its cleanup, entry 8 of g_victorModuleCleanups:
// the table pulls this member through it (docs/vc6/victor-library.md).
static VictorLock g_victorLock0;

// The two weights, in percent, of one average at a time under the lock.
static int g_victorFirstWeight;
static int g_victorSecondWeight;

// One row of the weighted average.
static void __stdcall victorAverageRow(const unsigned char* first, const unsigned char* second,
                                       unsigned char* destination, unsigned int count)
{
    while (count--) {
        *destination++ = static_cast<unsigned char>(
            (*second++ * g_victorSecondWeight + *first++ * g_victorFirstWeight) / 100);
    }
}

// The destination area as the first image's weight (0..100 percent) of the
// first plus the rest of the second.
int __stdcall wtaverage(int weight, imgdes* first, imgdes* second, imgdes* destination)
{
    if (weight < 0 || weight > 100)
        return -5;
    if (!g_victorLock0.m_initialized) {
        InitializeCriticalSection(&g_victorLock0.m_section);
        g_victorLock0.m_initialized = 1;
    }
    EnterCriticalSection(&g_victorLock0.m_section);
    g_victorFirstWeight = weight;
    g_victorSecondWeight = 100 - weight;
    int status = victorCombineImages(first, second, destination, victorAverageRow, 0);
    LeaveCriticalSection(&g_victorLock0.m_section);
    return status;
}

void __cdecl victorDestroyLock0()
{
    if (g_victorLock0.m_initialized) {
        DeleteCriticalSection(&g_victorLock0.m_section);
        g_victorLock0.m_initialized = 0;
    }
}
