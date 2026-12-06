// gzinflatebuf.h - the gzip stream buffers: TGzDeflateBuf writes a gzip member, TGzInflateBuf reads one (shared by
// Complete's campaign loaders). Its band lies between gametypewindow and hero. The campaign-only TAbstractFile adapter
// is defined with its callers in customcampaign.cpp.
#ifndef HOMM3_GZINFLATEBUF_H
#define HOMM3_GZINFLATEBUF_H

#include <streambuf>
#include <zlib.h>

// A std::streambuf that deflates its put area into a gzip member written to
// another streambuf. The game never builds one.
class TGzDeflateBuf : public std::streambuf {
public:
    TGzDeflateBuf(std::streambuf* pDestBuf, int level = Z_DEFAULT_COMPRESSION,
                  int strategy = Z_DEFAULT_STRATEGY);
    virtual ~TGzDeflateBuf();

protected:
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

// A std::streambuf that inflates a gzip member out of another streambuf.
// Every caller gives the object exactly 0x84 stack bytes.
class TGzInflateBuf : public std::streambuf {
public:
    TGzInflateBuf(std::streambuf* source);
    virtual ~TGzInflateBuf();
    virtual int underflow();

    // Thrown out of the constructor and out of underflow whenever the gzip
    // member is malformed.
    class TDataError;

    std::streambuf* _m_pSrcBuf;
    z_stream _m_zstream;
    char* _m_pInBuf;               // new[0x400]
    char* _m_pOutBuf;
    unsigned long m_crc;
    bool m_ok;
    bool m_sourceEof;
    bool m_inflating;
    char m_open;

private:
    int _getC();
    void _putBackC(char c);
    inline int _mustGetC();
    inline unsigned long _mustGetLong();
};

#endif
