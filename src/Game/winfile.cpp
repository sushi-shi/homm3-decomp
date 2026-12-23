// File wraps Windows file handles. CTextFile reads and writes lines
// through the C runtime. CFindFile wraps a directory search.

#include <string>

#include "winfile.h"

#include "Platform/File.h"
#include "Platform/Folder.h"
#include "Platform/OpenFile.h"

File::File()
{
    Init();
}

File::~File()
{
    if (m_hFile)
        platform::closeFile(m_hFile);
}

bool File::IsOpen()
{
    return m_hFile != NULL;
}

bool File::Close()
{
    if (!m_hFile)
        return false;

    platform::closeFile(m_hFile);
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
    return platform::fileExists(sFilename);
}

bool File::Delete(const char* sFilename)
{
    if (!Exists(sFilename))
        return false;

    if (platform::deleteFile(sFilename))
        return true;
    return false;
}

#ifdef _WIN32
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
#endif

// Reopening an existing file preserves its contents. A missing file
// can be created only if the caller requested write access.
bool File::Open(const char* sFilename, FileMode mode)
{
    if (m_hFile) {
        platform::closeFile(m_hFile);
        m_hFile = NULL;
    }

    if (Exists(sFilename)) {
        m_hFile = platform::openForAccess(sFilename, mode, false);
    } else {
        if (mode == modeRead)
            return false;
        m_hFile = platform::openForAccess(sFilename, mode, true);
    }

    if (m_hFile == platform::noFile) {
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

    if (!platform::writeFile(m_hFile, pData, dBytes, &dBytesWritten))
        return 0;
    return dBytesWritten;
}

unsigned long File::Read(void* pData, unsigned long dBytes)
{
    unsigned long dBytesRead;

    if (!m_hFile)
        return 0;

    if (!platform::readFile(m_hFile, pData, dBytes, &dBytesRead))
        return 0;
    return dBytesRead;
}

unsigned long File::SeekEnd()
{
    if (!m_hFile)
        return 0;

    return platform::seekFile(m_hFile, 0, platform::seekEnd);
}

unsigned long File::SeekBegin()
{
    if (!m_hFile)
        return 0;

    return platform::seekFile(m_hFile, 0, platform::seekBegin);
}

unsigned long File::SeekCur(int seekAmt)
{
    if (!m_hFile)
        return 0;

    return platform::seekFile(m_hFile, seekAmt, platform::seekCurrent);
}

unsigned long File::Seek(unsigned long dBytesToSeek, unsigned long dStart)
{
    if (!m_hFile)
        return 0;

    if (dStart == 0)
        return platform::seekFile(m_hFile, dBytesToSeek, platform::seekBegin);

    platform::seekFile(m_hFile, dStart, platform::seekBegin);
    return platform::seekFile(m_hFile, dBytesToSeek, platform::seekCurrent);
}

unsigned long File::GetPosition()
{
    if (!m_hFile)
        return 0;

    return platform::seekFile(m_hFile, 0, platform::seekCurrent);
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
        m_file = platform::openFile(fileName, "r");
    else if (File::Exists(fileName))
        m_file = platform::openFile(fileName, "a");
    else
        m_file = platform::openFile(fileName, "w");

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

// Never used. Only the Windows builds keep it.
#ifdef _WIN32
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

    // Retail bug: the result is only 32 bits wide. Multiplying by
    // MAXDWORD subtracts the high word from the low word.
    return m_findData.nFileSizeHigh * MAXDWORD + m_findData.nFileSizeLow;
}

// Never called. Return the current entry name, or null without a search.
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
#endif
