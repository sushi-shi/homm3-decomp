#ifndef HOMM3_GZINFLATEBUF_H
#define HOMM3_GZINFLATEBUF_H

#include <stdexcept>
#include <streambuf>
#include <string>
#include <zlib.h>

#include "fixed_ints.h"

// The editor writes a gzip member to a destination stream. The game
// reads campaign data with the companion input buffer below.
class TGzDeflateBuf : public std::streambuf {
public:
    TGzDeflateBuf(std::streambuf* pDestBuf, i32 level = Z_DEFAULT_COMPRESSION,
                  i32 strategy = Z_DEFAULT_STRATEGY);
    virtual ~TGzDeflateBuf();

private:
    virtual i32 sync();
    virtual i32 overflow(i32 c);

private:
    void _putLong(u32 x);

    std::streambuf* _m_pDestBuf;
    z_stream _m_zstream;
    char* _m_pInBuf;               // the put area
    char* _m_pOutBuf;              // deflate's output window
    u32 m_crc;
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
    TGzInflateBuf(std::streambuf* pSrcBuf, bool stopAtMember = false);
    virtual ~TGzInflateBuf();

protected:
    virtual i32 underflow();

public:
    // Malformed compressed data and incomplete mandatory fields
    // both raise this exception.
    struct TDataError : public std::runtime_error {
        TDataError() : std::runtime_error(std::string()) {}
    };

    std::streambuf* _m_pSrcBuf;
    z_stream _m_zstream;
    char* _m_pInBuf;
    char* _m_pOutBuf;
    u32 m_crc;
    bool m_isGzip;
    bool m_sourceEof;
    bool m_inflating;
    bool m_stopAtMember;

private:
    i32 _getC();
    void _putBackC(char c);
    inline i32 _mustGetC();
    inline u32 _mustGetLong();
};

#endif
