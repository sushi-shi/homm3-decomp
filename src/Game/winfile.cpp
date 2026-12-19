// File wraps Windows file handles. CTextFile reads and writes lines
// through the C runtime. CFindFile wraps a directory search.

#include "va.h"

#include <io.h>
#include <string>

#include "winfile.h"

VA(0x005ffb20, 0x14)
DC_ADDRESS(0x198434, 0x34)
OD_ADDRESS(0x72ae70, 0x27)
DC_LOC(33, 4)
File::File()
{
    Init();
}

VA(0x005ffb40, 0x15)
DC_ADDRESS(0x198468, 0x34)
OD_ADDRESS(0x72aed0, 0x32)
DC_LOC(39, 4)
File::~File()
{
    if (m_hFile)
        CloseHandle(m_hFile);
}

VA(0x005ffb60, 0xB)
DC_ADDRESS(0x19849c, 0xa)
DC_LOC(45, 2)
bool File::IsOpen()
{
    return m_hFile != NULL;
}

VA(0x005ffb70, 0x20)
DC_ADDRESS(0x1984a8, 0x26)
OD_ADDRESS(0x72af40, 0x39)
DC_LOC(50, 7)
bool File::Close()
{
    if (!m_hFile)
        return false;

    CloseHandle(m_hFile);
    m_hFile = NULL;
    return true;
}

DC_ADDRESS(0x1984d0, 0x6)
DC_LOC(60, 2)
char* File::GetLastError()
{
    return sLastError;
}

DC_ADDRESS(0x1984d8, 0x12)
DC_LOC(65, 3)
void File::UpdateError(char* sError)
{
    strcpy(sLastError, sError);
}

DC_ADDRESS(0x1984ec, 0x4)
DC_LOC(70, 4)  // DC stub
bool File::Exists(const char* sFilename)
{
    return _access(sFilename, 0) == 0;
}

VA(0x005ffb90, 0x24)
DC_ADDRESS(0x1984f0, 0x18)
OD_ADDRESS(0x72b020, 0x3d)
DC_LOC(77, 8)
bool File::Delete(const char* sFilename)
{
    if (!Exists(sFilename))
        return false;

    if (DeleteFileA(sFilename))
        return true;
    return false;
}

// Dead in retail (never called; SoD 3.1 /Od 0x72b070, confirmed in
// Complete): refuse to overwrite a file and report why a rename failed.
//
// Evidence: DC retains the checks. The SoD body uses rename. The dropped
// MoveFileA import in Complete fits LIBCMT rename.obj after _access.
DC_ADDRESS(0x198508, 0x3c)
OD_ADDRESS(0x72b070, 0x8d)
DC_LOC(88, 19)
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

// Dead in retail (never called; SoD 3.1 /Od 0x72b120, confirmed in
// Complete): set the file attributes.
//
// Evidence: SetFileAttributesA accounts for the unused import before
// GetFileAttributesA. The DC version is a stub.
DC_ADDRESS(0x198544, 0x4)
OD_ADDRESS(0x72b120, 0x2d)
DC_LOC(114, 6)  // DC stub
bool File::SetAttribute(char* sFilename, FileAttribute fileAttribute)
{
    if (SetFileAttributesA(sFilename, fileAttribute))
        return true;
    return false;
}

DC_ADDRESS(0x198548, 0x1e)
DC_LOC(123, 9)
FileAttribute File::GetAttribute(char* sFilename)
{
    FileAttribute attribute = static_cast<FileAttribute>(GetFileAttributesA(sFilename)) /* HOMM3_ENUM_CAST_REVISION_BOUNDARY */;

    if (attribute == faError) {
        UpdateError("Unable to get file attribute");
        return faError;
    }

    return attribute;
}

// Reopening an existing file preserves its contents. A missing file
// can be created only if the caller requested write access.
VA(0x005ffbc0, 0x84)
DC_ADDRESS(0x198568, 0x4e)
OD_ADDRESS(0x72b1b0, 0xb4)
DC_LOC(139, 39)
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

VA(0x005ffc50, 0x30)
DC_ADDRESS(0x1985b8, 0x2c)
DC_LOC(184, 10)
unsigned long File::Write(void* pData, unsigned long dBytes)
{
    unsigned long dBytesWritten;

    if (!m_hFile)
        return 0;

    if (!WriteFile(m_hFile, pData, dBytes, &dBytesWritten, NULL))
        return 0;
    return dBytesWritten;
}

VA(0x005ffc80, 0x30)
DC_ADDRESS(0x1985e4, 0x2c)
DC_LOC(199, 8)
unsigned long File::Read(void* pData, unsigned long dBytes)
{
    unsigned long dBytesRead;

    if (!m_hFile)
        return 0;

    if (!ReadFile(m_hFile, pData, dBytes, &dBytesRead, NULL))
        return 0;
    return dBytesRead;
}

VA(0x005ffcb0, 0x16)
DC_ADDRESS(0x198610, 0x20)
OD_ADDRESS(0x72b360, 0x33)
DC_LOC(212, 3)
unsigned long File::SeekEnd()
{
    if (!m_hFile)
        return 0;

    return SetFilePointer(m_hFile, 0, NULL, FILE_END);
}

VA(0x005ffcd0, 0x16)
DC_ADDRESS(0x198630, 0x20)
OD_ADDRESS(0x72b3a0, 0x33)
DC_LOC(220, 5)
unsigned long File::SeekBegin()
{
    if (!m_hFile)
        return 0;

    return SetFilePointer(m_hFile, 0, NULL, FILE_BEGIN);
}

VA(0x005ffcf0, 0x21)
DC_ADDRESS(0x198650, 0x1e)
OD_ADDRESS(0x72b3e0, 0x37)
DC_LOC(230, 5)
unsigned long File::SeekCur(int seekAmt)
{
    if (!m_hFile)
        return 0;

    return SetFilePointer(m_hFile, seekAmt, NULL, FILE_CURRENT);
}

VA(0x005ffd20, 0x4E)
DC_ADDRESS(0x198670, 0x74)
OD_ADDRESS(0x72b430, 0x69)
DC_LOC(240, 12)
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
OD_ADDRESS(0x72b4c0, 0x33)
DC_LOC(255, 5)
unsigned long File::GetPosition()
{
    if (!m_hFile)
        return 0;

    return SetFilePointer(m_hFile, 0, NULL, FILE_CURRENT);
}

VA(0x005ffd90, 0x32)
DC_ADDRESS(0x198704, 0x44)
OD_ADDRESS(0x72b500, 0x50)
DC_LOC(265, 14)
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

// Evidence: SoD 3.1 /Od 0x72b570..0x72b8a2 retains the text methods
// between File::GetLength and CFindFile. Complete drops these methods.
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

// Evidence: the imports FindClose, FindFirstFileA and FindNextFileA
// occur in this order even though the game never calls these wrappers.
DC_ADDRESS(0x198748, 0x20)
DC_LOC(370, 6)
CFindFile::CFindFile()
{
    m_searchHandle = INVALID_HANDLE_VALUE;
    memset(&m_findData, 0, sizeof(m_findData));
}

DC_ADDRESS(0x198768, 0x10)
DC_LOC(378, 3)
CFindFile::~CFindFile()
{
    Close();
}

DC_ADDRESS(0x198778, 0x4)
DC_LOC(383, 11)  // DC stub
bool CFindFile::FindFile(const char* sFile)
{
    Close();
    m_searchHandle = FindFirstFileA(sFile, &m_findData);
    if (m_searchHandle == INVALID_HANDLE_VALUE)
        return false;

    return true;
}

DC_ADDRESS(0x19877c, 0x1c)
DC_LOC(397, 3)
bool CFindFile::FindNext()
{
    if (!FindNextFileA(m_searchHandle, &m_findData))
        return false;

    return true;
}

DC_ADDRESS(0x198798, 0x22)
DC_LOC(405, 6)
void CFindFile::Close()
{
    if (m_searchHandle != INVALID_HANDLE_VALUE)
        FindClose(m_searchHandle);

    m_searchHandle = INVALID_HANDLE_VALUE;
}

DC_ADDRESS(0x1987bc, 0x18)
DC_LOC(413, 3)
unsigned long CFindFile::GetLength()
{
    if (m_searchHandle == INVALID_HANDLE_VALUE)
        return 0;

    // Retail bug: the result is only 32 bits wide. Multiplying by
    // MAXDWORD subtracts the high word from the low word.
    return m_findData.nFileSizeHigh * MAXDWORD + m_findData.nFileSizeLow;
}

// Dead in retail (never called; SoD 3.1 /Od 0x72ba60, unconfirmed in
// Complete): return the current entry name, or null without a search.
DC_ADDRESS(0x1987d4, 0x6)
OD_ADDRESS(0x72ba60, 0x25)
DC_LOC(421, 9)
char* CFindFile::GetFilename()
{
    if (m_searchHandle == INVALID_HANDLE_VALUE)
        return NULL;
    return m_findData.cFileName;
}

DC_ADDRESS(0x1987dc, 0x10)
DC_LOC(433, 3)
bool CFindFile::IsReadOnly()
{
    if (m_findData.dwFileAttributes & FILE_ATTRIBUTE_READONLY)
        return true;
    return false;
}

DC_ADDRESS(0x1987ec, 0x10)
DC_LOC(441, 3)
bool CFindFile::IsSystem()
{
    if (m_findData.dwFileAttributes & FILE_ATTRIBUTE_SYSTEM)
        return true;
    return false;
}

DC_ADDRESS(0x1987fc, 0x12)
DC_LOC(449, 3)
bool CFindFile::IsNormal()
{
    if (m_findData.dwFileAttributes & FILE_ATTRIBUTE_NORMAL)
        return true;
    return false;
}

// Dead in retail (never called; SoD 3.1 /Od 0x72bb30, unconfirmed in
// Complete): recognize the current and parent directory entries.
DC_ADDRESS(0x198810, 0x4)
OD_ADDRESS(0x72bb30, 0x49)
DC_LOC(457, 6)  // DC stub
bool CFindFile::IsDots()
{
    if (strcmp(m_findData.cFileName, ".") == 0
        || strcmp(m_findData.cFileName, "..") == 0)
        return true;
    return false;
}

// Dead in retail (never called; SoD 3.1 /Od 0x72bb90, unconfirmed in
// Complete): count both dot entries as directories.
DC_ADDRESS(0x198814, 0x1a)
DC_LOC(466, 3)
bool CFindFile::IsDirectory()
{
    if (m_findData.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
        return true;
    return IsDots();
}

DC_ADDRESS(0x198830, 0x10)
DC_LOC(474, 3)
bool CFindFile::IsHidden()
{
    if (m_findData.dwFileAttributes & FILE_ATTRIBUTE_HIDDEN)
        return true;
    return false;
}

DC_ADDRESS(0x198840, 0x24)
DC_LOC(482, 3)
bool CFindFile::IsArchived()
{
    if (m_findData.dwFileAttributes & FILE_ATTRIBUTE_ARCHIVE)
        return true;
    return false;
}
