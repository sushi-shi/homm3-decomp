// File wraps the platform's file handles. CTextFile reads and writes lines
// through the C runtime.

#include <string.h>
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

u32 File::Write(void* pData, u32 dBytes)
{
    u32 dBytesWritten;

    if (!m_hFile)
        return 0;

    if (!platform::writeFile(m_hFile, pData, dBytes, &dBytesWritten))
        return 0;
    return dBytesWritten;
}

u32 File::Read(void* pData, u32 dBytes)
{
    u32 dBytesRead;

    if (!m_hFile)
        return 0;

    if (!platform::readFile(m_hFile, pData, dBytes, &dBytesRead))
        return 0;
    return dBytesRead;
}

u32 File::SeekEnd()
{
    if (!m_hFile)
        return 0;

    return platform::seekFile(m_hFile, 0, platform::seekEnd);
}

u32 File::SeekBegin()
{
    if (!m_hFile)
        return 0;

    return platform::seekFile(m_hFile, 0, platform::seekBegin);
}

u32 File::SeekCur(i32 seekAmt)
{
    if (!m_hFile)
        return 0;

    return platform::seekFile(m_hFile, seekAmt, platform::seekCurrent);
}

u32 File::Seek(u32 dBytesToSeek, u32 dStart)
{
    if (!m_hFile)
        return 0;

    if (dStart == 0)
        return platform::seekFile(m_hFile, dBytesToSeek, platform::seekBegin);

    platform::seekFile(m_hFile, dStart, platform::seekBegin);
    return platform::seekFile(m_hFile, dBytesToSeek, platform::seekCurrent);
}

u32 File::GetPosition()
{
    if (!m_hFile)
        return 0;

    return platform::seekFile(m_hFile, 0, platform::seekCurrent);
}

u32 File::GetLength()
{
    u32 savedPosition;
    u32 length;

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
bool CTextFile::ReadLine(char* buffer, i32 bufferSize)
{
    if (!IsOpen())
        return false;

    if (bufferSize == 0)
        return false;

    if (!fgets(buffer, bufferSize, m_file))
        return false;

    // Retail bug: an empty result, for example from a one-byte buffer,
    // makes the newline check read before the start of the buffer.
    i32 length = strlen(buffer);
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
