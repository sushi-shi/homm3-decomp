#ifndef HOMM3_GZINFLATEBUF_H
#define HOMM3_GZINFLATEBUF_H

#include "va.h"

#include <streambuf>
#include <zlib.h>

// The editor writes a gzip member to a destination stream. The game
// reads campaign data with the companion input buffer below.
//
// Evidence: Loki GzBuf.cpp defines the writer first. Even where its
// code is discarded, its references bring in deflate and crc32 before
// inflate. The destination member name follows the reader's _m_pSrcBuf.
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
//
// Evidence: Windows 0x4d6050 places the source at +0x38, z_stream at
// +0x3c, the two pointers at +0x74 and +0x78, CRC at +0x7c and the three
// flags at +0x80. The full object occupies 0x84 bytes.
class TGzInflateBuf : public std::streambuf {
public:
    TGzInflateBuf(std::streambuf* pSrcBuf);
    virtual ~TGzInflateBuf();

private:
    virtual int underflow();

public:
    // Malformed compressed data and incomplete mandatory fields
    // both raise this exception.
    //
    // Evidence: The Windows exception record names the runtime_error
    // base. The Chinese SoD jump table supports private virtuals for
    // underflow and overflow and a private TDataError constructor.
    class TDataError;

    // Evidence: Loki's assertions identify the source, zlib state
    // and both window pointers.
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
    // Evidence: The campaign editor expands only inline functions.
    // It expands _mustGetLong and some calls to _mustGetC.
    inline int _mustGetC();
    inline unsigned long _mustGetLong();
};
SIZE(TGzInflateBuf, 0x84);

#endif  /* HOMM3_GZINFLATEBUF_H */
