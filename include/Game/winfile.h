#ifndef HOMM3_WINFILE_H
#define HOMM3_WINFILE_H

#include <stdio.h>

#include "fixed_ints.h"
#include "platform.h"

// The modes are Windows' GENERIC_READ and GENERIC_WRITE (openForAccess).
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

#endif
