// A stream buffer over an MFC CFile. CFile failures are caught as
// CFileException* and reported as EOF.
#include "Editor/stdafx.h"
#include "Editor/common.h"

#include "exceptions.h"
#include "va.h"
#include "Editor/MFCFileBuf.h"

// One 512-byte buffer holds both areas. The get area starts empty, at the
// buffer's end, so the first read fills it; the put area starts empty at
// the buffer's start.
TMFCFileBuf::TMFCFileBuf(CFile* pFile) : _m_pFile(pFile), _m_pBuf(NULL)
{
    _m_pBuf = new char[s_kBufSize];
    if (_m_pBuf == NULL)
        throw TAllocationFailure();
    setg(_m_pBuf, _m_pBuf + s_kBufSize, _m_pBuf + s_kBufSize);
    setp(_m_pBuf, _m_pBuf + s_kBufSize);
}

// Write out what is pending and move the file back over the bytes read
// ahead but not used, so the file stands where the stream does.
TMFCFileBuf::~TMFCFileBuf()
{
    sync();
    if (gptr() < egptr())
        _m_pFile->Seek(gptr() - egptr(), CFile::current);
    delete[] _m_pBuf;
}

// Write out what is pending and drop the bytes read ahead, correcting an
// offset from the current position by their count, then seek the file.
// Both areas move together, whichever the caller names.
std::streampos TMFCFileBuf::seekoff(std::streamoff off, std::ios_base::seekdir way, std::ios_base::openmode)
{
    sync();
    if (gptr() < egptr()) {
        if (way == std::ios_base::cur)
            off -= egptr() - gptr();
        setg(_m_pBuf, _m_pBuf + s_kBufSize, _m_pBuf + s_kBufSize);
    }
    UINT from;
    switch (way) {
    case std::ios_base::beg:
        from = CFile::begin;
        break;
    case std::ios_base::cur:
        from = CFile::current;
        break;
    case std::ios_base::end:
        from = CFile::end;
        break;
    }
    LONG pos;
    try {
        pos = _m_pFile->Seek(off, from);
    } catch (CFileException* e) {
        e->Delete();
        return std::streampos(-1);
    }
    return pos;
}

std::streampos TMFCFileBuf::seekpos(std::streampos pos, std::ios_base::openmode which)
{
    return seekoff(pos, std::ios_base::beg, which);
}

// Write the put area out and flush the file.
int TMFCFileBuf::sync()
{
    if (pptr() > pbase()) {
        try {
            _m_pFile->Write(pbase(), pptr() - pbase());
            _m_pFile->Flush();
        } catch (CFileException* e) {
            e->Delete();
            return EOF;
        }
        setp(_m_pBuf, _m_pBuf + s_kBufSize);
    }
    return 0;
}

// Refill the get area with up to 512 bytes from the file.
int TMFCFileBuf::underflow()
{
    try {
        setg(_m_pBuf, _m_pBuf, _m_pBuf + _m_pFile->Read(eback(), s_kBufSize));
    } catch (CFileException* e) {
        e->Delete();
        return EOF;
    }
    if (egptr() > eback())
        return static_cast<unsigned char>(*gptr());
    return EOF;
}

// The put area is full: write it out, without flushing, and start it again
// with the character.
int TMFCFileBuf::overflow(int c)
{
    if (c != EOF) {
        if (pptr() > pbase()) {
            try {
                _m_pFile->Write(pbase(), pptr() - pbase());
            } catch (CFileException* e) {
                e->Delete();
                return EOF;
            }
            setp(_m_pBuf, _m_pBuf + s_kBufSize);
        }
        *pptr() = c;
        pbump(1);
        return c;
    }
    return 0;
}
