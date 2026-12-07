// winfile.h - E:\gamedcs\winfile.h (File / CFindFile)
// Layouts and prototypes are Dreamcast CodeView evidence (LF_CLASS
// File 0x10c7, size 268; LF_CLASS CFindFile 0x10e4, size 564 with the
// WCE _WIN32_FIND_DATAW member), cross-proven on retail by the
// winfile.obj bodies 0x5ffb20..0x5ffdc2 and the File vtable 0x643d20:
// its 11 slots land on the claimed bodies in exactly the DC
// vfptr-offset order (Close=+0 .. GetLength=+40).
#ifndef HOMM3_WINFILE_H
#define HOMM3_WINFILE_H

#include "va.h"

#include <stdio.h>

#include "platform.h"

// DC enum 0x10be. The values are the FILE_ATTRIBUTE_* constants;
// faError = -1 backs the GetAttribute failure return.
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

// DC enum 0x10c2. The values are GENERIC_READ / GENERIC_WRITE, passed
// straight through as CreateFileA's dwDesiredAccess (byte-proven by
// the retail Open body: `cmp eax, 0x80000000` against modeRead).
enum FileMode {
    modeRead = 0x80000000,
    modeWrite = 0x40000000,
    modeReadWrite = 0xC0000000,
};

// File - a thin kernel32 file wrapper with virtual I/O methods.
// Layout is DC fieldlist 0x10c8, byte-proven on retail: the ctor
// 0x5ffb20 stores the vtable at +0, zeroes m_hFile at +4 and the
// `open` byte at +0x108; every body addresses the handle at [this+4].
// sLastError/open/UpdateError/GetLastError are dead on retail - no
// surviving body touches +8..+0x107 (see winfile.cpp's absence notes).
class File {
public:
    // Dreamcast m_hFile: void* (HANDLE), retail +4. The zero-handle
    // guards in winfile.cpp reuse EAX without an integer alias.
    void* m_hFile;

    File();
    ~File();

    // Defined inline in winfile.cpp: no retail body, it survives only
    // inlined into Delete and Open as `access(sFilename, 0) == 0`.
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

    void UpdateError(char* errorText);  // dc 0x1984d8, no retail body

private:

    // the one header-defined method (the DC
    // contributor segment is attributed to winfile.h); inlined into the
    // constructor.
    DC_ADDRESS(0x198864, 0xc)
    DC_LOC(90, 3)
    void Init()
    {
        m_hFile = NULL;
        open = FALSE;
    }
};
SIZE(File, 268);

// TextFile - a C-library text file of lines. No Dreamcast or Mac record
// names it; the /Od SoD 3.1 game (v/sod-chs-2000) keeps all seven bodies in
// winfile.obj between File::GetLength and CFindFile's constructor
// (0x72b570..0x72b8a2) with their vtable (0x7d23b4: the scalar deleting
// destructor, open, close, isOpen, readLine, writeLine) and an object of a
// vtable pointer and the FILE at +4. Complete calls none of them, so /OPT:REF
// drops them all; readLine's fgets still loads LIBCMT's fgets.obj, the C
// object retail's Rich header counts (10/8168) and no retained code needs.
class TextFile {
public:
    TextFile();
    virtual ~TextFile();

    virtual bool open(const char* fileName, FileMode mode);
    virtual bool close();
    virtual bool isOpen();
    virtual bool readLine(char* buffer, int bufferSize);
    virtual bool writeLine(const char* line);

protected:
    FILE* m_file;
};

// CFindFile - FindFirstFileA wrapper. Retail keeps none of its bodies
// (/OPT:REF; the only FindFirstFileA/FindNextFileA/FindClose call sites in
// the image are the CRT _find* functions 0x218113/0x2181df/0x218297), but
// winfile.obj names its imports (winfile.cpp).
// DC layout (fieldlist 0x10e5): m_searchHandle at +0, m_findData at
// +4 - the WCE build's _WIN32_FIND_DATAW (size 560, class total 564);
// a Win32 build would carry WIN32_FIND_DATAA (+4..+0x143). No SIZE
// assert: there is no retail stride evidence for either variant.
class CFindFile {
public:
    CFindFile();                              // dc 0x198748
    ~CFindFile();                             // dc 0x198768
    bool FindFile(const char* fileName);  // dc 0x198778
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
