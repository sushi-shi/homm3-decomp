// The editor's GzBuf.cpp is this file; the game links the deflating half
// unreferenced.

// That settles three things the disassembly alone could not.

// The header-check failures throw a plain `bool` and are caught in the
// constructor itself, which is what leaves the stream in raw pass-through
// mode with ok == 0.

#include <algorithm>
#include <assert.h>
#include <stdexcept>
#include <string>

#include "gzinflatebuf.h"

#include "autoarrayptr.h"
#include "exceptions.h"

class TGzInflateBuf::TDataError : public std::runtime_error {
public:
    inline TDataError();
};

static const int g_gzMagic[2] = {0x1f, 0x8b};

// Refill, output bounds, allocation and CRC spans all use the same capacity.
#define GZ_WINDOW_SIZE 512

// The deflating half views its char windows as zlib's bytes through one
// helper.
static inline Bytef* zlibBytes(char* window)
{
    return reinterpret_cast<Bytef*>(window);
}

// Its asserts are compiled out of the release game, like every assert
// in this build.
TGzDeflateBuf::TGzDeflateBuf(std::streambuf* pDestBuf, int level, int strategy)
    : _m_pDestBuf(pDestBuf),
      _m_pInBuf(NULL),
      _m_pOutBuf(NULL),
      m_crc(crc32(0, NULL, 0))
{
    assert(pDestBuf != NULL);

    _m_pInBuf = new char[2 * GZ_WINDOW_SIZE];
    if (_m_pInBuf == NULL)
        throw TAllocationFailure();
    TAutoArrayPtr<char> ownedBuffer(_m_pInBuf);
    _m_pOutBuf = _m_pInBuf + GZ_WINDOW_SIZE;

    setg(NULL, NULL, NULL);
    setp(_m_pInBuf, _m_pInBuf + GZ_WINDOW_SIZE);

    _m_zstream.next_in = zlibBytes(_m_pInBuf);
    _m_zstream.avail_in = 0;
    _m_zstream.next_out = zlibBytes(_m_pOutBuf);
    _m_zstream.avail_out = GZ_WINDOW_SIZE;
    _m_zstream.zalloc = NULL;
    _m_zstream.zfree = NULL;

    int result = deflateInit2(&_m_zstream, level, Z_DEFLATED, -MAX_WBITS, 8, strategy);
    if (result == Z_MEM_ERROR)
        throw TAllocationFailure();
    assert(result == Z_OK);

    char header[10];
    std::fill_n(header, sizeof(header), '\0');
    header[0] = static_cast<char>(g_gzMagic[0]);
    header[1] = static_cast<char>(g_gzMagic[1]);
    header[2] = Z_DEFLATED;
    header[9] = 0x0b;   // OS_CODE: Win32
    _m_pDestBuf->sputn(header, sizeof(header));

    ownedBuffer.release();
}

TGzDeflateBuf::~TGzDeflateBuf()
{
    assert(pptr() >= _m_pInBuf && pptr() <= _m_pInBuf + GZ_WINDOW_SIZE);

    _m_zstream.next_in = zlibBytes(_m_pInBuf);
    _m_zstream.avail_in = pptr() - _m_pInBuf;
    m_crc = crc32(m_crc, _m_zstream.next_in, _m_zstream.avail_in);

    int result;
    while ((result = deflate(&_m_zstream, Z_FINISH)) == Z_OK || result == Z_BUF_ERROR) {
        assert(result == Z_OK
               || (result == Z_BUF_ERROR && _m_zstream.avail_out == 0));
        _m_pDestBuf->sputn(_m_pOutBuf, GZ_WINDOW_SIZE - _m_zstream.avail_out);
        _m_zstream.next_out = zlibBytes(_m_pOutBuf);
        _m_zstream.avail_out = GZ_WINDOW_SIZE;
    }
    assert(result == Z_STREAM_END);
    _m_pDestBuf->sputn(_m_pOutBuf, GZ_WINDOW_SIZE - _m_zstream.avail_out);

    _putLong(m_crc);
    _putLong(_m_zstream.total_in);

    result = deflateEnd(&_m_zstream);
    assert(result == Z_OK);

    delete[] _m_pInBuf;
}

void TGzDeflateBuf::_putLong(unsigned long x)
{
    _m_pDestBuf->sputc(static_cast<char>(x));
    _m_pDestBuf->sputc(static_cast<char>(x >> 8));
    _m_pDestBuf->sputc(static_cast<char>(x >> 16));
    _m_pDestBuf->sputc(static_cast<char>(x >> 24));
}

int TGzDeflateBuf::sync()
{
    assert(pptr() >= _m_pInBuf && pptr() <= _m_pInBuf + GZ_WINDOW_SIZE);

    _m_zstream.next_in = zlibBytes(_m_pInBuf);
    _m_zstream.avail_in = pptr() - _m_pInBuf;
    m_crc = crc32(m_crc, _m_zstream.next_in, _m_zstream.avail_in);

    int result = deflate(&_m_zstream, Z_SYNC_FLUSH);
    while (_m_zstream.avail_in > 0) {
        assert(result == Z_OK
               || (result == Z_BUF_ERROR && _m_zstream.avail_out == 0));
        if (_m_pDestBuf->sputn(_m_pOutBuf, GZ_WINDOW_SIZE - _m_zstream.avail_out)
                < GZ_WINDOW_SIZE - _m_zstream.avail_out)
            return traits_type::eof();
        _m_zstream.next_out = zlibBytes(_m_pOutBuf);
        _m_zstream.avail_out = GZ_WINDOW_SIZE;
        result = deflate(&_m_zstream, Z_SYNC_FLUSH);
    }
    assert(result == Z_OK
           || (result == Z_BUF_ERROR && _m_zstream.avail_out == 0));
    if (_m_pDestBuf->sputn(_m_pOutBuf, GZ_WINDOW_SIZE - _m_zstream.avail_out)
            < GZ_WINDOW_SIZE - _m_zstream.avail_out)
        return traits_type::eof();
    _m_zstream.next_out = zlibBytes(_m_pOutBuf);
    _m_zstream.avail_out = GZ_WINDOW_SIZE;

    if (_m_pDestBuf->pubsync() == traits_type::eof())
        return traits_type::eof();
    setp(_m_pInBuf, _m_pInBuf + GZ_WINDOW_SIZE);
    return 0;
}

int TGzDeflateBuf::overflow(int c)
{
    assert(pptr() >= _m_pInBuf && pptr() <= _m_pInBuf + GZ_WINDOW_SIZE);

    if (c != traits_type::eof()) {
        _m_zstream.next_in = zlibBytes(_m_pInBuf);
        _m_zstream.avail_in = pptr() - _m_pInBuf;
        m_crc = crc32(m_crc, _m_zstream.next_in, _m_zstream.avail_in);

        int result = deflate(&_m_zstream, Z_NO_FLUSH);
        while (_m_zstream.avail_in > 0) {
            assert(result == Z_OK
                   || (result == Z_BUF_ERROR && _m_zstream.avail_out == 0));
            if (_m_pDestBuf->sputn(_m_pOutBuf, GZ_WINDOW_SIZE - _m_zstream.avail_out)
                    < GZ_WINDOW_SIZE - _m_zstream.avail_out)
                return traits_type::eof();
            _m_zstream.next_out = zlibBytes(_m_pOutBuf);
            _m_zstream.avail_out = GZ_WINDOW_SIZE;
            result = deflate(&_m_zstream, Z_NO_FLUSH);
        }
        assert(result == Z_OK
               || (result == Z_BUF_ERROR && _m_zstream.avail_out == 0));

        setp(_m_pInBuf, _m_pInBuf + GZ_WINDOW_SIZE);
        *_m_pInBuf = static_cast<char>(c);
        pbump(1);
    }
    return traits_type::not_eof(c);
}

// Refill from the source streambuf and return the next byte.
int TGzInflateBuf::_getC()
{
    if (_m_zstream.avail_in == 0) {
        if (m_sourceEof)
            return traits_type::eof();
        int count = _m_pSrcBuf->sgetn(
            _m_pInBuf, GZ_WINDOW_SIZE);
        if (count < GZ_WINDOW_SIZE)
            m_sourceEof = true;
        _m_zstream.next_in = reinterpret_cast<Bytef*>(_m_pInBuf);
        _m_zstream.avail_in = count;
        if (_m_zstream.avail_in == 0)
            return traits_type::eof();
    }
    Bytef c = *_m_zstream.next_in++;
    int result = c;
    --_m_zstream.avail_in;
    return result;
}

// Its byte argument is passed at both call sites but the helper only
// rewinds the input cursor.
void TGzInflateBuf::_putBackC(char c)
{
    assert(_m_zstream.next_in > zlibBytes(_m_pInBuf));
    assert(static_cast<char>(*(_m_zstream.next_in - 1)) == c);
    --_m_zstream.next_in;
    ++_m_zstream.avail_in;
}

// Build the window, then walk the gzip member header exactly as zlib's
// gzio.c check_header does. A failed magic pair is caught here and demotes
// the stream to raw pass-through (ok = 0) rather than propagating.

// The temporary buffer owner is the ordinary TAutoArrayPtr.

TGzInflateBuf::TGzInflateBuf(std::streambuf* pSrcBuf)
    : _m_pSrcBuf(pSrcBuf),
      _m_pInBuf(NULL),
      _m_pOutBuf(NULL),
      m_crc(crc32(0, NULL, 0)),
      m_ok(true),
      m_sourceEof(false),
      m_inflating(false)
{
    assert(pSrcBuf != NULL);
    _m_pInBuf = new char[2 * GZ_WINDOW_SIZE];
    if (_m_pInBuf == NULL)
        throw TAllocationFailure();
    TAutoArrayPtr<char> ownedBuffer(_m_pInBuf);
    _m_pOutBuf = _m_pInBuf + GZ_WINDOW_SIZE;
    setg(_m_pOutBuf,
         _m_pOutBuf,
         _m_pOutBuf);
    setp(NULL, NULL);
    _m_zstream.next_in = reinterpret_cast<Bytef*>(_m_pInBuf);
    _m_zstream.avail_in = 0;
    _m_zstream.next_out = reinterpret_cast<Bytef*>(_m_pOutBuf);
    _m_zstream.avail_out = GZ_WINDOW_SIZE;
    _m_zstream.zalloc = NULL;
    _m_zstream.zfree = NULL;
    try {
        int magic = _getC();
        if (magic == traits_type::eof())
            throw false;
        try {
            if (magic != g_gzMagic[0])
                throw false;
            int nextMagic = _getC();
            if (nextMagic == traits_type::eof())
                throw false;
            if (nextMagic != g_gzMagic[1]) {
                _putBackC(nextMagic);
                throw false;
            }
        } catch (bool) {
            _putBackC(magic);
            throw;
        }
    } catch (bool) {
        m_ok = false;
    }
    if (m_ok) {
        assert(_m_pSrcBuf != NULL);
        if (_mustGetC() != Z_DEFLATED)
            throw TDataError();
        // gzio.c's flag bits: RESERVED 0xe0, EXTRA_FIELD 0x04, ORIG_NAME
        // 0x08, COMMENT 0x10, HEAD_CRC 0x02.
        int flags = _mustGetC();
        if (flags & 0xe0)
            throw TDataError();
        for (int skip = 6; skip > 0; --skip)
            _mustGetC();
        if (flags & 0x04) {
            unsigned extra = _mustGetC();
            extra += _mustGetC() << 8;
            while (extra-- > 0)
                _mustGetC();
        }
        if (flags & 0x08) {
            while (_mustGetC() != 0) {
            }
        }
        if (flags & 0x10) {
            while (_mustGetC() != 0) {
            }
        }
        if (flags & 0x02) {
            _mustGetC();
            _mustGetC();
        }
        int result = inflateInit2(&_m_zstream, -MAX_WBITS);
        if (result == Z_MEM_ERROR)
            throw TAllocationFailure();
        assert(result == Z_OK);
        m_inflating = true;
    }
    ownedBuffer.release();
}

// The message-less form.
TGzInflateBuf::TDataError::TDataError()
    : std::runtime_error(std::string())
{
}

// The throw's catchable-type record names this copy constructor.

// Hand the source stream back whatever this object read ahead - the raw
// bytes still in next_in, or, when the member was never a gzip member, the
// undrained tail of the output window.
TGzInflateBuf::~TGzInflateBuf()
{
    if (_m_zstream.avail_in > 0) {
        _m_pSrcBuf->pubseekoff(
            -static_cast<long>(_m_zstream.avail_in),
            std::ios_base::cur, std::ios_base::in);
    }
    if (m_ok) {
        if (m_inflating) {
            int result = inflateEnd(&_m_zstream);
            assert(result == Z_OK);
        }
    } else if (egptr() > gptr()) {
        _m_pSrcBuf->pubseekoff(
            gptr() - egptr(), std::ios_base::cur, std::ios_base::in);
    }
    delete[] _m_pInBuf;
}

// Drain the source into the output half, either through inflate or, for a
// non-gzip member, by straight copy. Inflate status is dispatched through a
// switch. The first guard reads `avail_in <= 0` on zlib's unsigned uInt
// (the same test as `== 0`); the second really is `== 0`. The gzip trailer
// is two _mustGetLong reads. Quirk: both trailer values (the stored CRC and
// length) are discarded; m_crc is accumulated but never compared.
int TGzInflateBuf::underflow()
{
    assert(gptr() == egptr());
    assert(_m_zstream.next_out == zlibBytes(_m_pOutBuf));
    assert(_m_zstream.avail_out == GZ_WINDOW_SIZE);

    while (_m_zstream.avail_out > 0) {
        if (_m_zstream.avail_in <= 0 && m_sourceEof)
            break;
        if (_m_zstream.avail_in == 0) {
            int count = _m_pSrcBuf->sgetn(
                _m_pInBuf, GZ_WINDOW_SIZE);
            if (count < GZ_WINDOW_SIZE)
                m_sourceEof = true;
            _m_zstream.next_in = reinterpret_cast<Bytef*>(_m_pInBuf);
            _m_zstream.avail_in = count;
        }
        if (_m_zstream.avail_in > 0) {
            if (m_ok) {
                if (m_inflating) {
                    int result = inflate(&_m_zstream, Z_SYNC_FLUSH);
                    switch (result) {
                    case Z_MEM_ERROR:
                        throw TAllocationFailure();
                    case Z_DATA_ERROR:
                        throw TDataError();
                    default:
                        break;
                    }
                    // This is the live z_stream output window's beginning:
                    // next_out + avail_out - 512, not _m_pOutBuf.
                    m_crc = crc32(m_crc,
                                _m_zstream.next_out + _m_zstream.avail_out - GZ_WINDOW_SIZE,
                                GZ_WINDOW_SIZE - _m_zstream.avail_out);
                    if (result == Z_STREAM_END) {
                        result = inflateEnd(&_m_zstream);
                        assert(result == Z_OK);
                        m_inflating = false;
                        _mustGetLong();
                        _mustGetLong();
                        break;
                    } else {
                        assert(result == Z_OK);
                    }
                }
            } else {
                unsigned count = _m_zstream.avail_in < _m_zstream.avail_out
                    ? _m_zstream.avail_in : _m_zstream.avail_out;
                memcpy(_m_zstream.next_out, _m_zstream.next_in, count);
                _m_zstream.next_in += count;
                _m_zstream.avail_in -= count;
                _m_zstream.next_out += count;
                _m_zstream.avail_out -= count;
            }
        } else {
            assert(_m_pSrcBuf == NULL);
        }
    }
    setg(_m_pOutBuf,
         _m_pOutBuf,
         _m_pOutBuf
             + GZ_WINDOW_SIZE - _m_zstream.avail_out);
    _m_zstream.next_out = reinterpret_cast<Bytef*>(_m_pOutBuf);
    _m_zstream.avail_out = GZ_WINDOW_SIZE;
    if (egptr() > eback())
        return traits_type::to_int_type(*gptr());
    return traits_type::eof();
}

// get_byte with the malformed-member throw attached.
int TGzInflateBuf::_mustGetC()
{
    int c = _getC();
    if (c == traits_type::eof())
        throw TDataError();
    return c;
}

unsigned long TGzInflateBuf::_mustGetLong()
{
    unsigned long x = _mustGetC();
    x += _mustGetC() << 8;
    x += _mustGetC() << 16;
    x += _mustGetC() << 24;
    return x;
}
