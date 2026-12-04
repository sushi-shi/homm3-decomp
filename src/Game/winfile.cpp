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

// Retail keeps no body of GetLastError, UpdateError, Rename,
// SetAttribute, GetAttribute or any of the fourteen CFindFile methods:
// nothing in the game calls them, and /O2's function-level COMDATs let
// /OPT:REF drop them (the only FindFirstFileA/FindNextFileA/FindClose call
// sites in the image are the CRT's _find* trio at 0x618113/0x6181df/
// 0x618297). The object still names their imports, which is what retail's
// import pull order shows: GetFileAttributesA (GetAttribute) directly ahead
// of WriteFile (Write), then FindClose, FindFirstFileA, FindNextFileA
// (CFindFile's destructor with Close expanded, FindFile, FindNext) closing
// KERNEL32's first run. Exists survives only inlined into Delete/Open as
// _access(s,0)==0 (the `inline` definition below). File::Init is
// winfile.h:90's header inline (dc 0x198864).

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

// E:\gamedcs\winfile.cpp:60
DC_ADDRESS(0x1984d0, 0x6)
char* File::GetLastError()
{
    return sLastError;
}

// E:\gamedcs\winfile.cpp:65
DC_ADDRESS(0x1984d8, 0x12)
void File::UpdateError(char* errorText)
{
    strcpy(sLastError, errorText);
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

// E:\gamedcs\winfile.cpp:88-106. Dreamcast keeps both existence checks
// with their messages and emits nothing between the second check and the
// final `return true` (lines 98-105).
DC_ADDRESS(0x198508, 0x3c)
bool File::Rename(char* oldName, char* newName)
{
    if (!Exists(oldName)) {
        UpdateError("Rename source file does not exist.");
        return false;
    }

    if (Exists(newName)) {
        UpdateError("Rename destination file already exists");
        return false;
    }

    return true;
}

// E:\gamedcs\winfile.cpp:114-119: Dreamcast's whole body is the failure
// return.
DC_ADDRESS(0x198544, 0x4)
bool File::SetAttribute(char* filename, FileAttribute fileAttribute)
{
    return false;
}

// E:\gamedcs\winfile.cpp:123-133. Dreamcast tests the attribute word
// against -1 and reports the failure; the Windows object names
// GetFileAttributesA here (retail's pull order, above).
DC_ADDRESS(0x198548, 0x1e)
FileAttribute File::GetAttribute(char* filename)
{
    FileAttribute attribute = static_cast<FileAttribute>(GetFileAttributesA(filename)) /* HOMM3_ENUM_CAST_REVISION_BOUNDARY */;

    if (attribute == faError) {
        UpdateError("Unable to get file attribute");
        return faError;
    }

    return attribute;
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

// E:\gamedcs\winfile.cpp:370-485, a FindFirstFileA wrapper the game never
// uses (see the head of this file).
DC_ADDRESS(0x198748, 0x20)
CFindFile::CFindFile()
{
    m_searchHandle = INVALID_HANDLE_VALUE;
    memset(&m_findData, 0, sizeof(m_findData));
}

DC_ADDRESS(0x198768, 0x10)
CFindFile::~CFindFile()
{
    Close();
}

// Dreamcast emits only `return true` (lines 384-392 leave no code); the
// Windows object names FindFirstFileA here.
DC_ADDRESS(0x198778, 0x4)
bool CFindFile::FindFile(const char* sFile)
{
    Close();
    m_searchHandle = FindFirstFileA(sFile, &m_findData);
    if (m_searchHandle == INVALID_HANDLE_VALUE)
        return false;

    return true;
}

DC_ADDRESS(0x19877c, 0x1c)
bool CFindFile::FindNext()
{
    if (!FindNextFileA(m_searchHandle, &m_findData))
        return false;

    return true;
}

DC_ADDRESS(0x198798, 0x22)
void CFindFile::Close()
{
    if (m_searchHandle != INVALID_HANDLE_VALUE)
        FindClose(m_searchHandle);

    m_searchHandle = INVALID_HANDLE_VALUE;
}

DC_ADDRESS(0x1987bc, 0x18)
unsigned long CFindFile::GetLength()
{
    if (m_searchHandle == INVALID_HANDLE_VALUE)
        return 0;

    return m_findData.nFileSizeHigh * MAXDWORD + m_findData.nFileSizeLow;
}

DC_ADDRESS(0x1987d4, 0x6)
char* CFindFile::GetFilename()
{
    return m_findData.cFileName;
}

DC_ADDRESS(0x1987dc, 0x10)
bool CFindFile::IsReadOnly()
{
    if (m_findData.dwFileAttributes & FILE_ATTRIBUTE_READONLY)
        return true;
    return false;
}

DC_ADDRESS(0x1987ec, 0x10)
bool CFindFile::IsSystem()
{
    if (m_findData.dwFileAttributes & FILE_ATTRIBUTE_SYSTEM)
        return true;
    return false;
}

DC_ADDRESS(0x1987fc, 0x12)
bool CFindFile::IsNormal()
{
    if (m_findData.dwFileAttributes & FILE_ATTRIBUTE_NORMAL)
        return true;
    return false;
}

// Dreamcast: `return false` behind four lines that emit nothing (458-461).
DC_ADDRESS(0x198810, 0x4)
bool CFindFile::IsDots()
{
    return false;
}

DC_ADDRESS(0x198814, 0x1a)
bool CFindFile::IsDirectory()
{
    if (m_findData.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
        return true;
    return IsDots();
}

DC_ADDRESS(0x198830, 0x10)
bool CFindFile::IsHidden()
{
    if (m_findData.dwFileAttributes & FILE_ATTRIBUTE_HIDDEN)
        return true;
    return false;
}

DC_ADDRESS(0x198840, 0x24)
bool CFindFile::IsArchived()
{
    if (m_findData.dwFileAttributes & FILE_ATTRIBUTE_ARCHIVE)
        return true;
    return false;
}
