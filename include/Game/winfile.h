#ifndef HOMM3_WINFILE_H
#define HOMM3_WINFILE_H

#include "Platform/Utf8.h"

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

    static bool Exists(utf8::View sFilename);
    static bool Delete(utf8::View sFilename);

    virtual bool Close();
    virtual bool Open(utf8::View sFilename, FileMode mode);
    virtual bool IsOpen();
    virtual u32 Read(void* pData, u32 dBytes);
    virtual u32 Write(void* pData, u32 dBytes);
    virtual u32 Seek(u32 dBytesToSeek, u32 dStart);
    virtual u32 SeekBegin();
    virtual u32 SeekEnd();
    virtual u32 SeekCur(i32 seekAmt);
    virtual u32 GetPosition();
    virtual u32 GetLength();

protected:
    u8 open;

private:
    void Init()
    {
        m_hFile = NULL;
        open = 0;
    }
};

#endif
