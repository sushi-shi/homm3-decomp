// The campaign loader reads a member at a time. Plain data also goes
// through the reader. The map editor uses both the reader and writer.
//
//     gzip member
//     [10-byte header][optional fields][deflate data][CRC32][length]
//                         |                           4 B     4 B
//                         +-- extra, name, comment, header CRC
//
// The trailer stores the uncompressed length in bytes modulo 2^32.
// Both trailer words use little-endian byte order.
#include "va.h"

#include <algorithm>
#include <assert.h>
#include <stdexcept>
#include <string>

#include "gzinflatebuf.h"

#include "autoarrayptr.h"
#include "exceptions.h"

class TGzInflateBuf::TDataError : public std::runtime_error {
    // Only the owning buffer throws one.
    friend class TGzInflateBuf;

private:
    TDataError() : std::runtime_error(std::string()) {}
};

// The first two bytes identify a gzip member.
static const int g_gzMagic[2] = {0x1f, 0x8b};

// Each window occupies one half of the allocation. Refill, output
// and CRC calculations all use the same capacity.
#define GZ_WINDOW_SIZE 512

// Negative window bits select raw deflate. The stream buffer writes
// its own gzip header here and the trailer when it closes.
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
    setp(_m_pInBuf, _m_pInBuf, _m_pInBuf + GZ_WINDOW_SIZE);

    _m_zstream.next_in = reinterpret_cast<Bytef*>(_m_pInBuf);
    _m_zstream.avail_in = 0;
    _m_zstream.next_out = reinterpret_cast<Bytef*>(_m_pOutBuf);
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

    _m_zstream.next_in = reinterpret_cast<Bytef*>(_m_pInBuf);
    _m_zstream.avail_in = pptr() - _m_pInBuf;
    m_crc = crc32(m_crc, _m_zstream.next_in, _m_zstream.avail_in);

    int result;
    while ((result = deflate(&_m_zstream, Z_FINISH)) == Z_OK
           || result == Z_BUF_ERROR) {
        assert(result == Z_OK
               || (result == Z_BUF_ERROR && _m_zstream.avail_out == 0));
        _m_pDestBuf->sputn(_m_pOutBuf, GZ_WINDOW_SIZE - _m_zstream.avail_out);
        _m_zstream.next_out = reinterpret_cast<Bytef*>(_m_pOutBuf);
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
    _m_pDestBuf->sputc(static_cast<char>(x & 0xff));
    _m_pDestBuf->sputc(static_cast<char>((x >> 8) & 0xff));
    _m_pDestBuf->sputc(static_cast<char>((x >> 16) & 0xff));
    _m_pDestBuf->sputc(static_cast<char>((x >> 24) & 0xff));
}

int TGzDeflateBuf::sync()
{
    assert(pptr() >= _m_pInBuf && pptr() <= _m_pInBuf + GZ_WINDOW_SIZE);

    _m_zstream.next_in = reinterpret_cast<Bytef*>(_m_pInBuf);
    _m_zstream.avail_in = pptr() - _m_pInBuf;
    m_crc = crc32(m_crc, _m_zstream.next_in, _m_zstream.avail_in);

    int result;
    while (result = deflate(&_m_zstream, Z_SYNC_FLUSH), _m_zstream.avail_in > 0) {
        assert(result == Z_OK
               || (result == Z_BUF_ERROR && _m_zstream.avail_out == 0));
        if (_m_pDestBuf->sputn(_m_pOutBuf, GZ_WINDOW_SIZE - _m_zstream.avail_out)
                < GZ_WINDOW_SIZE - _m_zstream.avail_out)
            return -1;
        _m_zstream.next_out = reinterpret_cast<Bytef*>(_m_pOutBuf);
        _m_zstream.avail_out = GZ_WINDOW_SIZE;
    }
    assert(result == Z_OK
           || (result == Z_BUF_ERROR && _m_zstream.avail_out == 0));
    if (_m_pDestBuf->sputn(_m_pOutBuf, GZ_WINDOW_SIZE - _m_zstream.avail_out)
            < GZ_WINDOW_SIZE - _m_zstream.avail_out)
        return -1;
    _m_zstream.next_out = reinterpret_cast<Bytef*>(_m_pOutBuf);
    _m_zstream.avail_out = GZ_WINDOW_SIZE;

    if (_m_pDestBuf->pubsync() == -1)
        return -1;
    setp(_m_pInBuf, _m_pInBuf, _m_pInBuf + GZ_WINDOW_SIZE);
    return 0;
}

int TGzDeflateBuf::overflow(int c)
{
    assert(pptr() >= _m_pInBuf && pptr() <= _m_pInBuf + GZ_WINDOW_SIZE);

    if (c != traits_type::eof()) {
        _m_zstream.next_in = reinterpret_cast<Bytef*>(_m_pInBuf);
        _m_zstream.avail_in = pptr() - _m_pInBuf;
        m_crc = crc32(m_crc, _m_zstream.next_in, _m_zstream.avail_in);

        int result;
        while (result = deflate(&_m_zstream, Z_NO_FLUSH), _m_zstream.avail_in > 0) {
            assert(result == Z_OK
                   || (result == Z_BUF_ERROR && _m_zstream.avail_out == 0));
            if (_m_pDestBuf->sputn(_m_pOutBuf, GZ_WINDOW_SIZE - _m_zstream.avail_out)
                    < GZ_WINDOW_SIZE - _m_zstream.avail_out)
                return traits_type::eof();
            _m_zstream.next_out = reinterpret_cast<Bytef*>(_m_pOutBuf);
            _m_zstream.avail_out = GZ_WINDOW_SIZE;
        }
        assert(result == Z_OK
               || (result == Z_BUF_ERROR && _m_zstream.avail_out == 0));

        setp(_m_pInBuf, _m_pInBuf, _m_pInBuf + GZ_WINDOW_SIZE);
        *_m_pInBuf = traits_type::to_char_type(c);
        pbump(1);
    }
    return traits_type::not_eof(c);
}

// A short read marks the last input window. Return its buffered bytes
// before reporting end of file.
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
    int result = traits_type::to_int_type(*_m_zstream.next_in++);
    --_m_zstream.avail_in;
    return result;
}

// Put back one byte while deciding whether the input is compressed.
// The argument lets a debug build check the byte being restored.
void TGzInflateBuf::_putBackC(char c)
{
    assert(_m_zstream.next_in > reinterpret_cast<Bytef*>(_m_pInBuf));
    assert(static_cast<char>(*(_m_zstream.next_in - 1)) == c);
    --_m_zstream.next_in;
    ++_m_zstream.avail_in;
}

// Once the gzip signature is known, missing bytes are errors.
int TGzInflateBuf::_mustGetC()
{
    int c = _getC();
    if (c == traits_type::eof())
        throw TDataError();
    return c;
}

// Read one little-endian trailer word.
unsigned long TGzInflateBuf::_mustGetLong()
{
    unsigned long x = _mustGetC();
    x += _mustGetC() << 8;
    x += _mustGetC() << 16;
    x += _mustGetC() << 24;
    return x;
}

// The outer catch switches to plain input. Once both bytes match, a
// malformed header raises TDataError.
TGzInflateBuf::TGzInflateBuf(std::streambuf* pSrcBuf)
    : _m_pSrcBuf(pSrcBuf),
      _m_pInBuf(NULL),
      _m_pOutBuf(NULL),
      m_crc(crc32(0, NULL, 0)),
      m_isGzip(true),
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
    setp(NULL, NULL, NULL);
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
        m_isGzip = false;
    }
    if (m_isGzip) {
        assert(_m_pSrcBuf != NULL);
        if (_mustGetC() != Z_DEFLATED)
            throw TDataError();
        // Reject reserved flags. The six skipped bytes hold the
        // timestamp, extra flags and operating system.
        int flags = _mustGetC();
        if (flags & 0xe0)
            throw TDataError();
        for (int skip = 6; skip > 0; --skip)
            _mustGetC();
        if (flags & 0x04) {  // Extra field with a two-byte length
            unsigned extra = _mustGetC();
            extra += _mustGetC() << 8;
            while (extra-- > 0)
                _mustGetC();
        }
        if (flags & 0x08) {
            while (_mustGetC() != 0) {
            }
        }
        if (flags & 0x10) {  // Comment
            while (_mustGetC() != 0) {
            }
        }
        if (flags & 0x02) {  // Skip the header CRC without checking it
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

// Seek back over unread input so the next member starts at the right
// byte. In plain mode, also return bytes copied to the output window
// that the caller has yet to consume.
TGzInflateBuf::~TGzInflateBuf()
{
    if (_m_zstream.avail_in > 0) {
        _m_pSrcBuf->pubseekoff(
            -static_cast<long>(_m_zstream.avail_in),
            std::ios_base::cur, std::ios_base::in);
    }
    if (m_isGzip) {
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

// Fill the output window, then expose the produced bytes to the reader.
// Retail bug: The running CRC and the uncompressed size are never
// compared with the trailer. The reader only checks that both words
// are present.
// Retail bug: After a gzip member ends, another refill can spin if
// the source has unread bytes. The loop can no longer consume them.
int TGzInflateBuf::underflow()
{
    assert(gptr() == egptr());
    assert(_m_zstream.next_out == reinterpret_cast<Bytef*>(_m_pOutBuf));
    assert(_m_zstream.avail_out == GZ_WINDOW_SIZE);

    while (_m_zstream.avail_out > 0 && (_m_zstream.avail_in > 0 || !m_sourceEof)) {
        if (_m_zstream.avail_in == 0) {
            int count = _m_pSrcBuf->sgetn(
                _m_pInBuf, GZ_WINDOW_SIZE);
            if (count < GZ_WINDOW_SIZE)
                m_sourceEof = true;
            _m_zstream.next_in = reinterpret_cast<Bytef*>(_m_pInBuf);
            _m_zstream.avail_in = count;
        }
        if (_m_zstream.avail_in > 0) {
            if (m_isGzip) {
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
                    // Cover everything produced in this output window so far.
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
            // The input source was required at construction, so this
            // assertion fails when a refill returns no bytes.
            assert(_m_pSrcBuf == NULL);
        }
    }
    setg(_m_pOutBuf,
         _m_pOutBuf,
         _m_pOutBuf
             + GZ_WINDOW_SIZE - _m_zstream.avail_out);
    _m_zstream.next_out = reinterpret_cast<Bytef*>(_m_pOutBuf);
    _m_zstream.avail_out = GZ_WINDOW_SIZE;
    return egptr() > eback() ? traits_type::to_int_type(*gptr()) : traits_type::eof();
}
