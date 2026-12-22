// File wraps Windows file handles. CTextFile reads and writes lines
// through the C runtime. CFindFile wraps a directory search.

#include <io.h>
#include <string.h>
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

void File::UpdateError(const char* sError)
{
    strcpy(sLastError, sError);
}

bool File::Exists(const char* sFilename)
{
    return _access(sFilename, 0) == 0;
}

bool File::Delete(const char* sFilename)
{
    if (!Exists(sFilename))
        return false;

    if (DeleteFileA(sFilename))
        return true;
    return false;
}

// Never called. Refuse to overwrite a file and report why a rename failed.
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

    int result = rename(sOldName, sNewName);
    if (result == 0)
        return true;

    UpdateError("Access to file to rename was denied");
    return false;
}

// Never called. Set the file attributes.
bool File::SetAttribute(char* sFilename, FileAttribute fileAttribute)
{
    if (SetFileAttributesA(sFilename, fileAttribute))
        return true;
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

// Reopening an existing file preserves its contents. A missing file
// can be created only if the caller requested write access.
bool File::Open(const char* sFilename, FileMode mode)
{
    if (m_hFile) {
        CloseHandle(m_hFile);
        m_hFile = NULL;
    }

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

    if (!WriteFile(m_hFile, pData, dBytes, &dBytesWritten, NULL))
        return 0;
    return dBytesWritten;
}

unsigned long File::Read(void* pData, unsigned long dBytes)
{
    unsigned long dBytesRead;

    if (!m_hFile)
        return 0;

    if (!ReadFile(m_hFile, pData, dBytes, &dBytesRead, NULL))
        return 0;
    return dBytesRead;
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
    unsigned long savedPosition;
    unsigned long length;

    if (!m_hFile)
        return 0;

    savedPosition = GetPosition();
    length = SeekEnd();
    Seek(savedPosition, 0);
    return length;
}

CTextFile::CTextFile()
{
    m_file = NULL;
}

CTextFile::~CTextFile()
{
    if (IsOpen())
        Close();
}

// Existing text files open for append when writing.
bool CTextFile::Open(const char* fileName, FileMode mode)
{
    if (mode == modeRead)
        m_file = fopen(fileName, "r");
    else if (File::Exists(fileName))
        m_file = fopen(fileName, "a");
    else
        m_file = fopen(fileName, "w");

    return IsOpen();
}

bool CTextFile::Close()
{
    if (!IsOpen())
        return false;

    fclose(m_file);
    m_file = NULL;
    return true;
}

bool CTextFile::IsOpen()
{
    return m_file != NULL;
}

// Remove the trailing newline if fgets included it.
bool CTextFile::ReadLine(char* buffer, int bufferSize)
{
    if (!IsOpen())
        return false;

    if (bufferSize == 0)
        return false;

    if (!fgets(buffer, bufferSize, m_file))
        return false;

    // Retail bug: an empty result, for example from a one-byte buffer,
    // makes the newline check read before the start of the buffer.
    int length = strlen(buffer);
    if (buffer[length - 1] == '\n')
        buffer[length - 1] = '\0';

    return true;
}

// Success here means the stream was open. Neither write is checked.
bool CTextFile::WriteLine(char* line)
{
    char newLine[] = "\n";

    if (!IsOpen())
        return false;

    fwrite(line, strlen(line), 1, m_file);
    fwrite(newLine, 1, 1, m_file);
    return true;
}

CFindFile::CFindFile()
{
    m_searchHandle = INVALID_HANDLE_VALUE;
    memset(&m_findData, 0, sizeof(m_findData));
    m_folder[0] = 0;
}

CFindFile::~CFindFile()
{
    Close();
}

bool CFindFile::FindFile(const char* sFile)
{
    Close();
    // The folder part of the pattern, so that names can be tested there.
    m_folder[0] = 0;
    const char* slash = strrchr(sFile, '\\');
    if (slash && slash - sFile + 1 < static_cast<int>(sizeof(m_folder))) {
        memcpy(m_folder, sFile, slash - sFile + 1);
        m_folder[slash - sFile + 1] = 0;
    }
    m_searchHandle = FindFirstFileA(sFile, &m_findData);
    if (m_searchHandle == INVALID_HANDLE_VALUE)
        return false;

    UseOpenableName();
    return true;
}

bool CFindFile::FindNext()
{
    if (!FindNextFileA(m_searchHandle, &m_findData))
        return false;

    UseOpenableName();
    return true;
}

// A long name with characters outside the ANSI code page comes back with
// question marks and cannot be opened under that name. Such an entry
// takes its short name instead. The name is tested in the folder searched.
void CFindFile::UseOpenableName()
{
    if (m_findData.cAlternateFileName[0] == 0)
        return;
    char path[MAX_PATH * 2];
    strcpy(path, m_folder);
    strcat(path, m_findData.cFileName);
    if (GetFileAttributesA(path) != 0xFFFFFFFF)
        return;
    strcpy(m_findData.cFileName, m_findData.cAlternateFileName);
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

    // Retail bug: the result is only 32 bits wide. Multiplying by
    // MAXDWORD subtracts the high word from the low word.
    return m_findData.nFileSizeHigh * MAXDWORD + m_findData.nFileSizeLow;
}

// Return the current entry name, or null without a search.
char* CFindFile::GetFilename()
{
    if (m_searchHandle == INVALID_HANDLE_VALUE)
        return NULL;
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

// Never called. Recognize the current and parent directory entries.
bool CFindFile::IsDots()
{
    if (strcmp(m_findData.cFileName, ".") == 0
        || strcmp(m_findData.cFileName, "..") == 0)
        return true;
    return false;
}

// Never called. Count both dot entries as directories.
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
