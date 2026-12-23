#ifndef HOMM3_WINFILE_H
#define HOMM3_WINFILE_H

#include <stdio.h>

#include "fixed_ints.h"
#include "platform.h"

// Windows file attributes. GetAttribute returns faError on failure.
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

// File modes double as the access masks passed to CreateFile.
enum FileMode {
    modeRead = 0x80000000,
    modeWrite = 0x40000000,
    modeReadWrite = 0xC0000000,
};

// Binary files use Windows handles and byte offsets.
class File {
public:
    void* m_hFile;

    File();
    ~File();

    static bool Exists(const char* sFilename);
    static bool Delete(const char* sFilename);
#ifdef _WIN32
    // Never called.
    bool Rename(char* sOldName, char* sNewName);
    bool SetAttribute(char* sFilename, FileAttribute fileAttribute);
    FileAttribute GetAttribute(char* sFilename);
#endif

    virtual bool Close();
    virtual bool Open(const char* sFilename, FileMode mode);
    virtual bool IsOpen();
    virtual u32 Read(void* pData, u32 dBytes);
    virtual u32 Write(void* pData, u32 dBytes);
    virtual u32 Seek(u32 dBytesToSeek, u32 dStart);
    virtual u32 SeekBegin();
    virtual u32 SeekEnd();
    virtual u32 SeekCur(i32 seekAmt);
    virtual u32 GetPosition();
    virtual u32 GetLength();

    char* GetLastError();

protected:
    char sLastError[256];
    u8 open;

    void UpdateError(const char* sError);

private:

    void Init()
    {
        m_hFile = NULL;
        open = 0;
    }
};

// Text files use line-oriented streams.
class CTextFile {
public:
    CTextFile();
    virtual ~CTextFile();

    virtual bool Open(const char* fileName, FileMode mode);
    virtual bool Close();
    virtual bool IsOpen();
    virtual bool ReadLine(char* buffer, i32 bufferSize);
    virtual bool WriteLine(char* line);

protected:
    FILE* m_file;
};

// Never used. Only the Windows builds keep it.
#ifdef _WIN32
class CFindFile {
public:
    CFindFile();
    ~CFindFile();
    bool FindFile(const char* sFile);
    bool FindNext();
    void Close();
    u32 GetLength();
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

#endif
