#ifndef HOMM3_WINFILE_H
#define HOMM3_WINFILE_H

#include "va.h"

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
    bool Rename(char* sOldName, char* sNewName);                      // dc 0x198508, no retail body
    bool SetAttribute(char* sFilename, FileAttribute fileAttribute);  // dc 0x198544, no retail body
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

    char* GetLastError();  // dc 0x1984d0, no retail body

protected:
    char sLastError[256];
    unsigned char open;

    void UpdateError(char* sError);  // dc 0x1984d8, no retail body

private:

    DC_ADDRESS(0x198864, 0xc)
    DC_LOC(90, 3)
    void Init()
    {
        m_hFile = NULL;
        open = FALSE;
    }
};
SIZE(File, 268);

// Text files use line-oriented streams.
//
// Evidence: Nine SoD jumps at 0x72b570..0x72b8a2 support CTextFile
// and these declarations. Complete discards the unused methods.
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

// A directory search retains the last matching entry until FindNext.
class CFindFile {
public:
    CFindFile();                              // dc 0x198748
    ~CFindFile();                             // dc 0x198768
    bool FindFile(const char* sFile);  // dc 0x198778
    bool FindNext();                 // dc 0x19877c
    void Close();                             // dc 0x198798
    unsigned long GetLength();                // dc 0x1987bc
    char* GetFilename();                      // dc 0x1987d4
    bool IsReadOnly();               // dc 0x1987dc
    bool IsSystem();                 // dc 0x1987ec
    bool IsNormal();                 // dc 0x1987fc
    bool IsDots();                   // dc 0x198810
    bool IsDirectory();              // dc 0x198814
    bool IsHidden();                 // dc 0x198830
    bool IsArchived();               // dc 0x198840

protected:
    void* m_searchHandle;
    WIN32_FIND_DATAA m_findData;
};

#endif  /* HOMM3_WINFILE_H */
