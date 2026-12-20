#ifndef HOMM3_GZINFLATEBUF_H
#define HOMM3_GZINFLATEBUF_H

#include "va.h"

#include <streambuf>
#include <zlib.h>

// The editor writes a gzip member to a destination stream. The game
// reads campaign data with the companion input buffer below.
class TGzDeflateBuf : public std::streambuf {
public:
    TGzDeflateBuf(std::streambuf* pDestBuf, int level = Z_DEFAULT_COMPRESSION,
                  int strategy = Z_DEFAULT_STRATEGY);
    virtual ~TGzDeflateBuf();

private:
    virtual int sync();
    virtual int overflow(int c);

private:
    void _putLong(unsigned long x);

    std::streambuf* _m_pDestBuf;
    z_stream _m_zstream;
    char* _m_pInBuf;               // the put area
    char* _m_pOutBuf;              // deflate's output window
    unsigned long m_crc;
};

// Read one gzip member or pass plain bytes through. Each buffer owns
// one allocation divided into equal input and output windows.
//
//     source ----> [ input | output ] ----> reader
//                      |        ^
//                      +--------+
//                   inflate or copy
class TGzInflateBuf : public std::streambuf {
public:
    TGzInflateBuf(std::streambuf* pSrcBuf);
    virtual ~TGzInflateBuf();

private:
    virtual int underflow();

public:
    // Malformed compressed data and incomplete mandatory fields
    // both raise this exception.
    class TDataError;

    std::streambuf* _m_pSrcBuf;
    z_stream _m_zstream;
    char* _m_pInBuf;
    char* _m_pOutBuf;
    unsigned long m_crc;
    bool m_isGzip;
    bool m_sourceEof;
    bool m_inflating;

private:
    int _getC();
    void _putBackC(char c);
    inline int _mustGetC();
    inline unsigned long _mustGetLong();
};

#endif
