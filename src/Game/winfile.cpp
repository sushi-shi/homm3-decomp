// The next TU starts.

#include <io.h>
#include <string>

#include "winfile.h"

File::File()
{
    Init();
}

File::~File()
{
    if (m_hFile)
        CloseHandle(m_hFile);
}

bool File::IsOpen()
{
    return m_hFile != NULL;
}

bool File::Close()
{
    if (!m_hFile)
        return false;

    CloseHandle(m_hFile);
    m_hFile = NULL;
    return true;
}

char* File::GetLastError()
{
    return sLastError;
}

void File::UpdateError(char* errorText)
{
    strcpy(sLastError, errorText);
}

inline bool File::Exists(const char* sFilename)
{
    return _access(sFilename, 0) == 0;
}

bool File::Delete(const char* sFilename)
{
    bool deleted;

    if (!Exists(sFilename))
        return false;

    deleted = DeleteFileA(sFilename) != 0;
    return deleted;
}

bool File::Rename(char* sOldName, char* sNewName)
{
    if (!Exists(sOldName)) {
        UpdateError("Rename source file does not exist.");
        return false;
    }

    if (Exists(sNewName)) {
        UpdateError("Rename destination file already exists");
        return false;
    }

    return true;
}

bool File::SetAttribute(char* sFilename, FileAttribute fileAttribute)
{
    return false;
}

FileAttribute File::GetAttribute(char* sFilename)
{
    FileAttribute attribute = static_cast<FileAttribute>(GetFileAttributesA(sFilename));

    if (attribute == faError) {
        UpdateError("Unable to get file attribute");
        return faError;
    }

    return attribute;
}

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

unsigned long File::Write(void* pData, unsigned long dBytes)
{
    unsigned long dBytesWritten;

    if (!m_hFile)
        return 0;

    return WriteFile(m_hFile, pData, dBytes, &dBytesWritten, NULL) ? dBytesWritten : 0;
}

unsigned long File::Read(void* pData, unsigned long dBytes)
{
    unsigned long dBytesRead;

    if (!m_hFile)
        return 0;

    return ReadFile(m_hFile, pData, dBytes, &dBytesRead, NULL) ? dBytesRead : 0;
}

unsigned long File::SeekEnd()
{
    if (!m_hFile)
        return 0;

    return SetFilePointer(m_hFile, 0, NULL, FILE_END);
}

unsigned long File::SeekBegin()
{
    if (!m_hFile)
        return 0;

    return SetFilePointer(m_hFile, 0, NULL, FILE_BEGIN);
}

unsigned long File::SeekCur(int seekAmt)
{
    if (!m_hFile)
        return 0;

    return SetFilePointer(m_hFile, seekAmt, NULL, FILE_CURRENT);
}

unsigned long File::Seek(unsigned long dBytesToSeek, unsigned long dStart)
{
    if (!m_hFile)
        return 0;

    if (dStart == 0)
        return SetFilePointer(m_hFile, dBytesToSeek, NULL, FILE_BEGIN);

    SetFilePointer(m_hFile, dStart, NULL, FILE_BEGIN);
    return SetFilePointer(m_hFile, dBytesToSeek, NULL, FILE_CURRENT);
}

unsigned long File::GetPosition()
{
    if (!m_hFile)
        return 0;

    return SetFilePointer(m_hFile, 0, NULL, FILE_CURRENT);
}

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

// a FindFirstFileA wrapper the game never
// uses (see the head of this file).
CFindFile::CFindFile()
{
    m_searchHandle = INVALID_HANDLE_VALUE;
    memset(&m_findData, 0, sizeof(m_findData));
}

CFindFile::~CFindFile()
{
    Close();
}

bool CFindFile::FindFile(const char* sFile)
{
    Close();
    m_searchHandle = FindFirstFileA(sFile, &m_findData);
    if (m_searchHandle == INVALID_HANDLE_VALUE)
        return false;

    return true;
}

bool CFindFile::FindNext()
{
    if (!FindNextFileA(m_searchHandle, &m_findData))
        return false;

    return true;
}

void CFindFile::Close()
{
    if (m_searchHandle != INVALID_HANDLE_VALUE)
        FindClose(m_searchHandle);

    m_searchHandle = INVALID_HANDLE_VALUE;
}

unsigned long CFindFile::GetLength()
{
    if (m_searchHandle == INVALID_HANDLE_VALUE)
        return 0;

    return m_findData.nFileSizeHigh * MAXDWORD + m_findData.nFileSizeLow;
}

char* CFindFile::GetFilename()
{
    return m_findData.cFileName;
}

bool CFindFile::IsReadOnly()
{
    if (m_findData.dwFileAttributes & FILE_ATTRIBUTE_READONLY)
        return true;
    return false;
}

bool CFindFile::IsSystem()
{
    if (m_findData.dwFileAttributes & FILE_ATTRIBUTE_SYSTEM)
        return true;
    return false;
}

bool CFindFile::IsNormal()
{
    if (m_findData.dwFileAttributes & FILE_ATTRIBUTE_NORMAL)
        return true;
    return false;
}

bool CFindFile::IsDots()
{
    return false;
}

bool CFindFile::IsDirectory()
{
    if (m_findData.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
        return true;
    return IsDots();
}

bool CFindFile::IsHidden()
{
    if (m_findData.dwFileAttributes & FILE_ATTRIBUTE_HIDDEN)
        return true;
    return false;
}

bool CFindFile::IsArchived()
{
    if (m_findData.dwFileAttributes & FILE_ATTRIBUTE_ARCHIVE)
        return true;
    return false;
}
