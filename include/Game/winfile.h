#ifndef HOMM3_WINFILE_H
#define HOMM3_WINFILE_H

#include <stdio.h>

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

    void UpdateError(const char* sError);

private:

    void Init()
    {
        m_hFile = NULL;
        open = FALSE;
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
    virtual bool ReadLine(char* buffer, int bufferSize);
    virtual bool WriteLine(char* line);

protected:
    FILE* m_file;
};

class CFindFile {
public:
    CFindFile();
    ~CFindFile();
    // The pattern may name a folder: maps\Campaigns\*.h3m (in C, with
    // doubled backslashes).
    bool FindFile(const char* sFile);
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
    void UseOpenableName();
    void* m_searchHandle;
    WIN32_FIND_DATAA m_findData;
    // The folder part of the pattern, with its backslash.
    char m_folder[MAX_PATH];
};

#endif
