// A stream buffer over an MFC CFile. A 512-byte buffer serves both areas;
// sync() writes the put area out, underflow() refills the get area, and
// the seeks resynchronise the file with what the buffers hold. CFile
// failures are caught and reported as the stream's EOF.
#ifndef HOMM3_EDITOR_MFCFILEBUF_H
#define HOMM3_EDITOR_MFCFILEBUF_H

#include <streambuf>

#include "fixed_ints.h"
#include "Uncopyable.h"

class CFile;

class TMFCFileBuf : public std::streambuf, private TUncopyable {
public:
    explicit TMFCFileBuf(CFile* pFile);
    virtual ~TMFCFileBuf();

protected:
    virtual i32 overflow(i32 c = EOF);
    virtual i32 underflow();
    virtual std::streampos seekoff(std::streamoff off, std::ios_base::seekdir way,
                                   std::ios_base::openmode which = std::ios_base::in | std::ios_base::out);
    virtual std::streampos seekpos(std::streampos pos,
                                   std::ios_base::openmode which = std::ios_base::in | std::ios_base::out);
    virtual i32 sync();

private:
    enum { s_kBufSize = 512 };

    CFile* _m_pFile;
    char* _m_pBuf;
};

#endif
