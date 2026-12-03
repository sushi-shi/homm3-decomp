// 14 retail functions in link order (of 35 DC procs).

// Retail span: the window->wingraph gap. window.cpp's text ends with
// its cinit funclet at 0x5ffb00; winfile.obj's code is exactly
// 0x5ffb20..0x5ffdc2 - 14 File bodies in DC source order, every start
// 16-aligned - followed by winfile's own cinit funclet at 0x5ffdd0
// (byte-identical to window's 0x5ffb00: shared guard byte 0x6abaa0,
// atexit thunk 0x404df0 = a bare `ret`; a header static included by
// both TUs, owner unidentified, left unclaimed like the iconwdgt/
// initialize cinit tails). The next TU starts at 0x5ffdf0 (a
// Bitmap16Bit static-ctor funclet + the SetPlayerPaletteColors pair,
// DC wingraph.cpp:72/:79, then the DirectDraw head).

// Absent from retail (documented, not forced): GetLastError,
// UpdateError, Rename, SetAttribute, GetAttribute (unreferenced -
// nothing in the image touches sLastError/open), Exists (survives
// only inlined into Delete/Open as _access(s,0)==0; the `inline`
// definition below reproduces the absence under the non-/Gy profile),
// File::Init (winfile.h:90 header inline, dc 0x198864), and ALL
// FOURTEEN CFindFile methods (dc 0x198748..0x198863) - the only
// FindFirstFileA/FindNextFileA/FindClose callers in the image are the
// CRT _find* trio at 0x618113/0x6181df/0x618297.

#include "va.h"

#include <io.h>
#include <string>

#include "winfile.h"

VA(0x005ffb20, 0x14)
DC_ADDRESS(0x198434, 0x34)
File::File()
{
    Init();
}

VA(0x005ffb40, 0x15)
DC_ADDRESS(0x198468, 0x34)
File::~File()
{
    if (m_hFile)
        CloseHandle(m_hFile);
}

VA(0x005ffb60, 0xB)
DC_ADDRESS(0x19849c, 0xa)
bool File::IsOpen()
{
    return m_hFile != NULL;
}

VA(0x005ffb70, 0x20)
DC_ADDRESS(0x1984a8, 0x26)
bool File::Close()
{
    if (!m_hFile)
        return false;

    CloseHandle(m_hFile);
    m_hFile = NULL;
    return true;
}

// E:\gamedcs\winfile.cpp:70 - inlined into Delete and Open below, so the
// body precedes its callers.
// _access, not the OLDNAMES alias: retail's LIBCMT pulls access.obj
// directly ahead of wincrt0, where this object names it.
DC_ADDRESS(0x1984ec, 0x4)
inline bool File::Exists(const char* sFilename)
{
    return _access(sFilename, 0) == 0;
}

// Original public ?Delete@File@@SA_NPBD@Z proves both spelling and bool.
// winfile.cpp:77; the normalized deleteFile spelling was project-authored.
VA(0x005ffb90, 0x24)
DC_ADDRESS(0x1984f0, 0x18)
bool File::Delete(const char* sFilename)
{
    bool deleted;

    if (!Exists(sFilename))
        return false;

    deleted = DeleteFileA(sFilename) != 0;
    return deleted;
}

VA(0x005ffbc0, 0x84)
DC_ADDRESS(0x198568, 0x4e)
bool File::Open(const char* sFilename, FileMode mode)
{
    File::Close();

    if (Exists(sFilename)) {
        m_hFile = CreateFileA(sFilename, mode, FILE_SHARE_READ, NULL, OPEN_EXISTING,
                              FILE_ATTRIBUTE_NORMAL | FILE_FLAG_RANDOM_ACCESS, NULL);
    } else {
        if (mode == modeRead)
            return false;
        m_hFile = CreateFileA(sFilename, mode, FILE_SHARE_READ, NULL, CREATE_NEW,
                              FILE_ATTRIBUTE_NORMAL | FILE_FLAG_RANDOM_ACCESS, NULL);
    }

    if (m_hFile == INVALID_HANDLE_VALUE) {
        m_hFile = NULL;
        return false;
    }
    return true;
}

VA(0x005ffc50, 0x30)
DC_ADDRESS(0x1985b8, 0x2c)
unsigned long File::Write(void* pData, unsigned long dBytes)
{
    unsigned long dBytesWritten;

    if (!m_hFile)
        return 0;

    return WriteFile(m_hFile, pData, dBytes, &dBytesWritten, NULL) ? dBytesWritten : 0;
}

VA(0x005ffc80, 0x30)
DC_ADDRESS(0x1985e4, 0x2c)
unsigned long File::Read(void* pData, unsigned long dBytes)
{
    unsigned long dBytesRead;

    if (!m_hFile)
        return 0;

    return ReadFile(m_hFile, pData, dBytes, &dBytesRead, NULL) ? dBytesRead : 0;
}

VA(0x005ffcb0, 0x16)
DC_ADDRESS(0x198610, 0x20)
unsigned long File::SeekEnd()
{
    if (!m_hFile)
        return 0;

    return SetFilePointer(m_hFile, 0, NULL, FILE_END);
}

VA(0x005ffcd0, 0x16)
DC_ADDRESS(0x198630, 0x20)
unsigned long File::SeekBegin()
{
    if (!m_hFile)
        return 0;

    return SetFilePointer(m_hFile, 0, NULL, FILE_BEGIN);
}

VA(0x005ffcf0, 0x21)
DC_ADDRESS(0x198650, 0x1e)
unsigned long File::SeekCur(int seekAmt)
{
    if (!m_hFile)
        return 0;

    return SetFilePointer(m_hFile, seekAmt, NULL, FILE_CURRENT);
}

VA(0x005ffd20, 0x4E)
DC_ADDRESS(0x198670, 0x74)
unsigned long File::Seek(unsigned long dBytesToSeek, unsigned long dStart)
{
    if (!m_hFile)
        return 0;

    if (dStart == 0)
        return SetFilePointer(m_hFile, dBytesToSeek, NULL, FILE_BEGIN);

    SetFilePointer(m_hFile, dStart, NULL, FILE_BEGIN);
    return SetFilePointer(m_hFile, dBytesToSeek, NULL, FILE_CURRENT);
}

VA(0x005ffd70, 0x16)
DC_ADDRESS(0x1986e4, 0x20)
unsigned long File::GetPosition()
{
    if (!m_hFile)
        return 0;

    return SetFilePointer(m_hFile, 0, NULL, FILE_CURRENT);
}

VA(0x005ffd90, 0x32)
DC_ADDRESS(0x198704, 0x44)
unsigned long File::GetLength()
{
    unsigned long dPosition;
    unsigned long dLength;

    if (!m_hFile)
        return 0;

    dPosition = GetPosition();
    dLength = SeekEnd();
    Seek(dPosition, 0);
    return dLength;
}
