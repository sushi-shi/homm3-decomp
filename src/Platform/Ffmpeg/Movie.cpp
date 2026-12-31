// Smacker and Bink through FFmpeg's demuxers and decoders. The headers
// are read here too, for the numbers RAD's libraries report: Smacker's
// frame count without its ring frame and its frame rate.
#include "../Movie.h"

#include "../Host.h"

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/channel_layout.h>
#include <libavutil/opt.h>
#include <libswresample/swresample.h>
}

#include <unistd.h>

#include <algorithm>
#include <cerrno>
#include <cstring>
#include <memory>
#include <optional>
#include <vector>

namespace platform::movie {
namespace {

std::uint32_t readLittle(const u8* bytes)
{
    return bytes[0] | (bytes[1] << 8) | (bytes[2] << 16) | (static_cast<std::uint32_t>(bytes[3]) << 24);
}

// The movie's bytes, from where the game left the file.
struct Source {
    i32 descriptor = -1;
    std::int64_t base = 0;
    std::int64_t position = 0;
    std::int64_t size = -1;
};

i32 readSource(void* opaque, std::uint8_t* buffer, i32 count)
{
    Source& source = *static_cast<Source*>(opaque);
    if (source.size >= 0)
        count = static_cast<i32>(std::min<std::int64_t>(count, source.size - source.position));
    if (count <= 0)
        return AVERROR_EOF;
    ssize_t got = pread(source.descriptor, buffer, count, source.base + source.position);
    if (got < 0)
        host::log("movie: read of %d bytes: %s", count, std::strerror(errno));
    if (got <= 0)
        return AVERROR_EOF;
    source.position += got;
    return static_cast<i32>(got);
}

std::int64_t seekSource(void* opaque, std::int64_t offset, i32 whence)
{
    Source& source = *static_cast<Source*>(opaque);
    switch (whence & ~AVSEEK_FORCE) {
    case AVSEEK_SIZE:
        return source.size;
    case SEEK_SET:
        source.position = offset;
        break;
    case SEEK_CUR:
        source.position += offset;
        break;
    case SEEK_END:
        if (source.size < 0)
            return -1;
        source.position = source.size + offset;
        break;
    default:
        return -1;
    }
    return source.position;
}

// One pass through the file with one decoder.
struct Stream {
    Source source;
    AVFormatContext* format = nullptr;
    AVCodecContext* codec = nullptr;
    AVPacket* packet = nullptr;
    i32 index = -1;
    bool drained = false;

    ~Stream()
    {
        avcodec_free_context(&codec);
        av_packet_free(&packet);
        if (format) {
            AVIOContext* io = format->pb;
            avformat_close_input(&format);
            if (io)
                av_freep(&io->buffer);
            avio_context_free(&io);
        }
    }

    bool open(const Source& from, Format kind, AVMediaType type)
    {
        source = from;
        source.position = 0;
        const i32 bufferSize = 32768;
        u8* buffer = static_cast<u8*>(av_malloc(bufferSize));
        AVIOContext* io = avio_alloc_context(buffer, bufferSize, 0, &source, readSource, nullptr,
                                             seekSource);
        format = avformat_alloc_context();
        format->pb = io;
        format->flags |= AVFMT_FLAG_CUSTOM_IO;
        const AVInputFormat* input = av_find_input_format(kind == Format::Smacker ? "smk" : "bink");
        if (avformat_open_input(&format, nullptr, input, nullptr) < 0) {
            format = nullptr;
            av_freep(&io->buffer);
            avio_context_free(&io);
            host::log("movie: FFmpeg does not know this file");
            return false;
        }
        index = av_find_best_stream(format, type, -1, -1, nullptr, 0);
        // Many movies have no sound track, but all have a picture.
        if (index < 0) {
            if (type == AVMEDIA_TYPE_VIDEO)
                host::log("movie: no picture");
            return false;
        }
        const AVCodecParameters* parameters = format->streams[index]->codecpar;
        const AVCodec* decoder = avcodec_find_decoder(parameters->codec_id);
        if (!decoder) {
            host::log("movie: this FFmpeg has no decoder for %s",
                      avcodec_get_name(parameters->codec_id));
            return false;
        }
        codec = avcodec_alloc_context3(decoder);
        if (avcodec_parameters_to_context(codec, parameters) < 0
            || avcodec_open2(codec, decoder, nullptr) < 0) {
            host::log("movie: FFmpeg's decoder %s does not start", decoder->name);
            return false;
        }
        packet = av_packet_alloc();
        return true;
    }

    // The next decoded frame of the stream, or false at its end.
    bool next(AVFrame* frame)
    {
        for (;;) {
            i32 received = avcodec_receive_frame(codec, frame);
            if (received == 0)
                return true;
            if (received != AVERROR(EAGAIN) || drained) {
                if (received != AVERROR_EOF)
                    host::log("movie: decoding stops with error %d", received);
                return false;
            }
            i32 read = av_read_frame(format, packet);
            if (read < 0) {
                avcodec_send_packet(codec, nullptr);
                drained = true;
                continue;
            }
            if (packet->stream_index == index) {
                i32 sent = avcodec_send_packet(codec, packet);
                if (sent < 0)
                    host::log("movie: a packet of stream %d is damaged (error %d)", index, sent);
            }
            av_packet_unref(packet);
        }
    }
};

// The sound of a stream as interleaved 16-bit samples, a piece at a time.
class Converter {
public:
    Converter() : m_frame(av_frame_alloc()) {}
    ~Converter()
    {
        swr_free(&m_resampler);
        av_frame_free(&m_frame);
    }
    Converter(const Converter&) = delete;
    Converter& operator=(const Converter&) = delete;

    // Known from the first piece on.
    i32 rate() const { return m_rate; }
    i32 channels() const { return m_channels; }

    bool next(Stream& stream, std::vector<std::int16_t>& samples)
    {
        if (!stream.next(m_frame))
            return false;
        if (!m_resampler) {
            m_rate = m_frame->sample_rate;
            m_channels = std::min(m_frame->ch_layout.nb_channels, 2);
            AVChannelLayout layout;
            av_channel_layout_default(&layout, m_channels);
            if (swr_alloc_set_opts2(&m_resampler, &layout, AV_SAMPLE_FMT_S16, m_rate,
                                    &m_frame->ch_layout,
                                    static_cast<AVSampleFormat>(m_frame->format), m_rate, 0,
                                    nullptr) < 0
                || swr_init(m_resampler) < 0) {
                host::report("movie sound", "the resampler refused %d Hz", m_rate);
                return false;
            }
        }
        samples.resize(static_cast<std::size_t>(m_frame->nb_samples) * m_channels);
        std::uint8_t* out = reinterpret_cast<std::uint8_t*>(samples.data());
        i32 converted = swr_convert(m_resampler, &out, m_frame->nb_samples,
                                    const_cast<const std::uint8_t**>(m_frame->extended_data),
                                    m_frame->nb_samples);
        if (converted < 0)
            host::log("movie: %d samples of its sound are lost", m_frame->nb_samples);
        samples.resize(static_cast<std::size_t>(std::max(converted, 0)) * m_channels);
        return true;
    }

private:
    AVFrame* m_frame;
    SwrContext* m_resampler = nullptr;
    i32 m_rate = 0;
    i32 m_channels = 0;
};

class MovieSound final : public audio::Encoded {
public:
    MovieSound(const Source& source, Format format, std::size_t frames, i32 channels)
        : m_source(source), m_format(format), m_frames(frames), m_channels(channels)
    {
        // The game may close its file while the last block still plays.
        m_source.descriptor = dup(source.descriptor);
    }
    ~MovieSound() override { close(m_source.descriptor); }
    MovieSound(const MovieSound&) = delete;
    MovieSound& operator=(const MovieSound&) = delete;

    std::size_t frames() const override { return m_frames; }
    std::unique_ptr<audio::Reader> reader() const override;

private:
    class Reader;
    Source m_source;
    Format m_format;
    std::size_t m_frames;
    i32 m_channels;
};

// The sound's owner keeps the MovieSound for as long as its voice plays.
class MovieSound::Reader final : public audio::Reader {
public:
    explicit Reader(const MovieSound& owner) : m_owner(owner), m_silence(2, 0) { restart(); }

    const std::int16_t* frame(std::size_t index) override
    {
        std::size_t channels = static_cast<std::size_t>(m_owner.m_channels);
        if (index < m_first)
            restart();
        while (!m_ended && index >= m_first + m_samples.size() / channels) {
            m_first += m_samples.size() / channels;
            m_samples.clear();
            m_ended = !m_converter->next(*m_stream, m_samples);
        }
        std::size_t at = (index - m_first) * channels;
        return at + channels <= m_samples.size() ? &m_samples[at] : m_silence.data();
    }

private:
    void restart()
    {
        m_stream = std::make_unique<Stream>();
        m_converter = std::make_unique<Converter>();
        m_ended = !m_stream->open(m_owner.m_source, m_owner.m_format, AVMEDIA_TYPE_AUDIO);
        m_first = 0;
        m_samples.clear();
    }

    const MovieSound& m_owner;
    std::unique_ptr<Stream> m_stream;
    std::unique_ptr<Converter> m_converter;
    std::size_t m_first = 0;
    std::vector<std::int16_t> m_samples;
    std::vector<std::int16_t> m_silence;
    bool m_ended = false;
};

std::unique_ptr<audio::Reader> MovieSound::reader() const
{
    return std::make_unique<Reader>(*this);
}

// 0xffRRGGBB of three values, each held to a byte.
std::uint32_t packColor(i32 r, i32 g, i32 b)
{
    r = std::clamp(r, 0, 255);
    g = std::clamp(g, 0, 255);
    b = std::clamp(b, 0, 255);
    return 0xff000000 | static_cast<std::uint32_t>((r << 16) | (g << 8) | b);
}

std::uint16_t pack565(std::uint32_t color)
{
    return static_cast<std::uint16_t>(((color >> 8) & 0xf800) | ((color >> 5) & 0x07e0)
                                      | ((color >> 3) & 0x001f));
}

class FfmpegMovie final : public Movie {
public:
    FfmpegMovie(const Source& source, Format format, const Info& info)
        : m_source(source), m_format(format), m_info(info)
    {
        m_frame = av_frame_alloc();
    }

    ~FfmpegMovie() override { av_frame_free(&m_frame); }

    const Info& info() const override { return m_info; }

    bool start()
    {
        m_video = std::make_unique<Stream>();
        m_decoded = -1;
        return m_video->open(m_source, m_format, AVMEDIA_TYPE_VIDEO);
    }

    bool decode(i32 index) override
    {
        if (index == m_decoded)
            return true;
        if (index < m_decoded && !start())
            return false;
        while (m_decoded < index) {
            if (!m_video->next(m_frame)) {
                host::report("movie", "frame %d of %d at offset %lld does not decode", index,
                             m_info.frames, static_cast<i64>(m_source.base));
                return false;
            }
            ++m_decoded;
        }
        return true;
    }

    void copyTo(void* destination, bool trueColor, i32 pitchBytes, i32 width, i32 height, i32 x,
                i32 y) const override
    {
        if (m_decoded < 0)
            return;
        const i32 frameWidth = std::min(m_frame->width, m_info.width);
        const i32 frameHeight = std::min(m_frame->height, m_info.height);
        for (i32 row = 0; row < frameHeight; ++row) {
            i32 outY = y + row;
            if (outY < 0 || outY >= height)
                continue;
            char* out = static_cast<char*>(destination) + outY * pitchBytes;
            for (i32 column = 0; column < frameWidth; ++column) {
                i32 outX = x + column;
                if (outX < 0 || outX >= width)
                    continue;
                const std::uint32_t color = pixel(column, row);
                if (trueColor)
                    reinterpret_cast<std::uint32_t*>(out)[outX] = color;
                else
                    reinterpret_cast<std::uint16_t*>(out)[outX] = pack565(color);
            }
        }
    }

    const Audio& audio() override
    {
        if (m_audio)
            return *m_audio;
        Audio& audio = m_audio.emplace();
        Stream stream;
        // Some movies have no sound; one that has it must decode.
        if (!stream.open(m_source, m_format, AVMEDIA_TYPE_AUDIO)) {
            if (stream.format && stream.index >= 0)
                host::report("movie sound", "at offset %lld", static_cast<i64>(m_source.base));
            return audio;
        }
        Converter converter;
        std::vector<std::int16_t> samples;
        while (converter.next(stream, samples))
            audio.samples.insert(audio.samples.end(), samples.begin(), samples.end());
        if (converter.channels()) {
            audio.rate = converter.rate();
            audio.channels = converter.channels();
        }
        return audio;
    }

    audio::SoundPointer sound() override
    {
        Stream stream;
        if (!stream.open(m_source, m_format, AVMEDIA_TYPE_AUDIO))
            return nullptr;
        auto sound = std::make_shared<audio::Sound>();
        sound->rate = stream.codec->sample_rate;
        sound->channels = std::min(stream.codec->ch_layout.nb_channels, 2);
        // A sound track may last a little longer than the pictures.
        std::uint64_t length = static_cast<std::uint64_t>(m_info.frames) * m_info.frameMicroseconds
            + 2000000;
        sound->encoded = std::make_shared<MovieSound>(
            m_source, m_format, static_cast<std::size_t>(length * sound->rate / 1000000),
            sound->channels);
        return sound;
    }

private:
    // Smacker frames are paletted; Bink's are BT.601 YUV with 4:2:0
    // chroma, as RAD's decoder writes them to a surface.
    std::uint32_t pixel(i32 x, i32 y) const
    {
        if (m_frame->format == AV_PIX_FMT_PAL8) {
            const std::uint32_t* palette = reinterpret_cast<const std::uint32_t*>(m_frame->data[1]);
            std::uint32_t color = palette[m_frame->data[0][y * m_frame->linesize[0] + x]];
            return color | 0xff000000;
        }
        // As BINKW32.DLL does: chroma of the nearest sample, and each term
        // cut towards zero. Its factors of U and V are the other way round
        // from the usual ones (2.017 for V, 1.596 for U), and the
        // original's movies show it.
        const i32 y16 = m_frame->data[0][y * m_frame->linesize[0] + x] - 16;
        const i32 luma = std::max(y16, 0) * 0x950a / 32768;
        const i32 u = m_frame->data[1][(y / 2) * m_frame->linesize[1] + x / 2] - 128;
        const i32 v = m_frame->data[2][(y / 2) * m_frame->linesize[2] + x / 2] - 128;
        return packColor(luma + v * 0x10235 / 32768,
                         luma - u * 0x680f / 32768 - v * 0x3225 / 32768,
                         luma + u * 0xcc4b / 32768);
    }

    Source m_source;
    Format m_format;
    Info m_info;
    std::unique_ptr<Stream> m_video;
    AVFrame* m_frame = nullptr;
    i32 m_decoded = -1;
    std::optional<Audio> m_audio;  // once decoded
};

// Smacker: "SMK2", width, height, frames, rate, flags. A positive rate is
// milliseconds per frame, a negative one tens of microseconds, and 0 is
// ten frames a second.
bool readSmackerHeader(const Source& source, Info& info)
{
    u8 header[24];
    if (pread(source.descriptor, header, sizeof(header), source.base) != sizeof(header)
        || std::memcmp(header, "SMK", 3) != 0)
        return false;
    info.width = static_cast<i32>(readLittle(header + 4));
    info.height = static_cast<i32>(readLittle(header + 8));
    info.frames = static_cast<i32>(readLittle(header + 12));
    std::int32_t rate = static_cast<std::int32_t>(readLittle(header + 16));
    if (rate > 0)
        info.frameMicroseconds = static_cast<std::uint32_t>(rate) * 1000;
    else if (rate < 0)
        info.frameMicroseconds = static_cast<std::uint32_t>(-rate) * 10;
    else
        info.frameMicroseconds = 100000;
    info.rateNumerator = 1000000;
    info.rateDenominator = info.frameMicroseconds;
    return true;
}

// Bink: "BIK", version, size - 8, frames, largest frame, frames, width,
// height, rate numerator, rate denominator.
bool readBinkHeader(Source& source, Info& info)
{
    u8 header[36];
    if (pread(source.descriptor, header, sizeof(header), source.base) != sizeof(header)
        || std::memcmp(header, "BIK", 3) != 0)
        return false;
    source.size = static_cast<std::int64_t>(readLittle(header + 4)) + 8;
    info.frames = static_cast<i32>(readLittle(header + 8));
    info.width = static_cast<i32>(readLittle(header + 20));
    info.height = static_cast<i32>(readLittle(header + 24));
    info.rateNumerator = readLittle(header + 28);
    info.rateDenominator = readLittle(header + 32);
    if (!info.rateNumerator || !info.rateDenominator) {
        info.rateNumerator = 10;
        info.rateDenominator = 1;
    }
    info.frameMicroseconds = static_cast<std::uint32_t>(
        1000000ull * info.rateDenominator / info.rateNumerator);
    return true;
}

}

std::unique_ptr<Movie> open(i32 descriptor, Format format)
{
    static bool quiet = (av_log_set_level(AV_LOG_ERROR), true);
    (void)quiet;
    Source source;
    source.descriptor = descriptor;
    source.base = lseek(descriptor, 0, SEEK_CUR);
    if (source.base < 0) {
        host::report("movie", "no position in descriptor %d: %s", descriptor, std::strerror(errno));
        return nullptr;
    }
    Info info;
    bool read = format == Format::Smacker ? readSmackerHeader(source, info)
                                          : readBinkHeader(source, info);
    if (!read) {
        host::report("movie", "not a %s movie at offset %lld", format == Format::Smacker ? "Smacker" : "Bink",
                  static_cast<i64>(source.base));
        return nullptr;
    }
    auto movie = std::make_unique<FfmpegMovie>(source, format, info);
    if (!movie->start()) {
        host::report("movie", "FFmpeg cannot open the movie at offset %lld", static_cast<i64>(source.base));
        return nullptr;
    }
    return movie;
}

}
