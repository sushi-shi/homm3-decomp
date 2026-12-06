#ifndef HOMM3_WINFILE_H
#define HOMM3_WINFILE_H

#include "platform.h"

// The values are the FILE_ATTRIBUTE_* constants; faError = -1 backs the
// GetAttribute failure return.
enum FileAttribute {
    faArchive = 32,
    faNormal = 128,
    faHidden = 2,
    faReadOnly = 1,
    faSystem = 4,
    faTemporary = 256,
    faDirectory = 16,
    faHiddenReadOnly = 3,
    faSystemReadOnly = 5,
    faHiddenSystem = 6,
    faError = -1,
};

// The values are GENERIC_READ / GENERIC_WRITE, passed straight through
// as CreateFileA's dwDesiredAccess.
enum FileMode {
    modeRead = 0x80000000,
    modeWrite = 0x40000000,
    modeReadWrite = 0xC0000000,
};

// File - a thin kernel32 file wrapper with virtual I/O methods.
class File {
public:
    void* m_hFile;

    File();
    ~File();

    static bool Exists(const char* sFilename);
    static bool Delete(const char* sFilename);
    bool Rename(char* sOldName, char* sNewName);
    bool SetAttribute(char* sFilename, FileAttribute fileAttribute);
    FileAttribute GetAttribute(char* sFilename);

    virtual bool Close();
    virtual bool Open(const char* sFilename, FileMode mode);
    virtual bool IsOpen();
    virtual unsigned long Read(void* pData, unsigned long dBytes);
    virtual unsigned long Write(void* pData, unsigned long dBytes);
    virtual unsigned long Seek(unsigned long dBytesToSeek, unsigned long dStart);
    virtual unsigned long SeekBegin();
    virtual unsigned long SeekEnd();
    virtual unsigned long SeekCur(int seekAmt);
    virtual unsigned long GetPosition();
    virtual unsigned long GetLength();

    char* GetLastError();

protected:
    char sLastError[256];
    unsigned char open;

    void UpdateError(char* errorText);

private:

    // the one header-defined method.
    void Init()
    {
        m_hFile = NULL;
        open = FALSE;
    }
};

// CFindFile - FindFirstFileA wrapper.
class CFindFile {
public:
    CFindFile();
    ~CFindFile();
    bool FindFile(const char* fileName);
    bool FindNext();
    void Close();
    unsigned long GetLength();
    char* GetFilename();
    bool IsReadOnly();
    bool IsSystem();
    bool IsNormal();
    bool IsDots();
    bool IsDirectory();
    bool IsHidden();
    bool IsArchived();

protected:
    void* m_searchHandle;
    WIN32_FIND_DATAA m_findData;
};

#endif
