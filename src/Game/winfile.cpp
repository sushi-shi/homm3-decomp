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

bool File::Exists(utf8::View sFilename)
{
    return platform::fileExists(sFilename.c_str());
}

bool File::Delete(utf8::View sFilename)
{
    if (!Exists(sFilename))
        return false;

    if (platform::deleteFile(sFilename.c_str()))
        return true;
    return false;
}

// Reopening an existing file preserves its contents. A missing file
// can be created only if the caller requested write access.
bool File::Open(utf8::View sFilename, FileMode mode)
{
    if (m_hFile) {
        platform::closeFile(m_hFile);
        m_hFile = NULL;
    }

    if (Exists(sFilename)) {
        m_hFile = platform::openForAccess(sFilename.c_str(), mode, false);
    } else {
        if (mode == modeRead)
            return false;
        m_hFile = platform::openForAccess(sFilename.c_str(), mode, true);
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
