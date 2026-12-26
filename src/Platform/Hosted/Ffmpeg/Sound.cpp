// Audio.h's decodeFile and openMp3, through FFmpeg.
#include "../Audio.h"

#include "../Host.h"

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/channel_layout.h>
#include <libswresample/swresample.h>
}

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace platform::audio {

SoundPointer decodeFile(const char* hostPath)
{
    AVFormatContext* format = nullptr;
    if (avformat_open_input(&format, hostPath, nullptr, nullptr) < 0) {
        host::report("music", "cannot open %s", hostPath);
        return nullptr;
    }
    std::shared_ptr<Sound> sound;
    AVCodecContext* codec = nullptr;
    SwrContext* resampler = nullptr;
    AVPacket* packet = av_packet_alloc();
    // The MP3 demuxer knows its stream only after reading some of it.
    avformat_find_stream_info(format, nullptr);
    AVFrame* frame = av_frame_alloc();
    i32 index = av_find_best_stream(format, AVMEDIA_TYPE_AUDIO, -1, -1, nullptr, 0);
    const AVCodec* decoder = index >= 0
        ? avcodec_find_decoder(format->streams[index]->codecpar->codec_id) : nullptr;
    if (decoder) {
        codec = avcodec_alloc_context3(decoder);
        avcodec_parameters_to_context(codec, format->streams[index]->codecpar);
    }
    if (codec && avcodec_open2(codec, decoder, nullptr) == 0)
        sound = std::make_shared<Sound>();
    bool draining = false;
    while (sound) {
        i32 received = avcodec_receive_frame(codec, frame);
        if (received == 0) {
            // The decoder knows the format from the first frame on.
            if (!resampler) {
                sound->rate = frame->sample_rate;
                sound->channels = std::min(frame->ch_layout.nb_channels, 2);
                AVChannelLayout layout;
                av_channel_layout_default(&layout, sound->channels);
                if (swr_alloc_set_opts2(&resampler, &layout, AV_SAMPLE_FMT_S16, sound->rate,
                                        &frame->ch_layout,
                                        static_cast<AVSampleFormat>(frame->format),
                                        frame->sample_rate, 0, nullptr) < 0
                    || swr_init(resampler) < 0) {
                    sound.reset();
                    break;
                }
            }
            std::size_t at = sound->samples.size();
            sound->samples.resize(at + static_cast<std::size_t>(frame->nb_samples) * sound->channels);
            std::uint8_t* out = reinterpret_cast<std::uint8_t*>(&sound->samples[at]);
            i32 converted = swr_convert(resampler, &out, frame->nb_samples,
                                        const_cast<const std::uint8_t**>(frame->extended_data),
                                        frame->nb_samples);
            sound->samples.resize(at + static_cast<std::size_t>(std::max(converted, 0)) * sound->channels);
            continue;
        }
        if (received != AVERROR(EAGAIN) || draining)
            break;
        if (av_read_frame(format, packet) < 0) {
            avcodec_send_packet(codec, nullptr);
            draining = true;
            continue;
        }
        if (packet->stream_index == index)
            avcodec_send_packet(codec, packet);
        av_packet_unref(packet);
    }
    swr_free(&resampler);
    av_frame_free(&frame);
    av_packet_free(&packet);
    avcodec_free_context(&codec);
    avformat_close_input(&format);
    if (!sound || sound->samples.empty())
        host::report("music", "cannot decode %s", hostPath);
    return sound;
}

namespace {

// A packet of an MP3 file and what it decodes to:
//
//   file    | tag | packet 0 | packet 1 | ...
//   packet  | skipped | frames count from first ... |
//
// The encoder's delay is skipped in the first packet, its padding is left
// out of the last one's count.
struct Packet {
    std::size_t offset;
    i32 size;
    std::size_t first;
    std::size_t skipped;
    std::size_t count;
};

// A frame can take bits from the packets before it, and overlaps the last
// one, so a decoder that starts anew runs in on this many.
const std::size_t kRunIn = 10;

class Mp3 final : public Encoded, public std::enable_shared_from_this<Mp3> {
public:
    std::vector<std::uint8_t> bytes;
    std::vector<Packet> packets;
    i32 channels = 2;
    i32 rate = 44100;

    std::size_t frames() const override
    {
        return packets.empty() ? 0 : packets.back().first + packets.back().count;
    }
    std::unique_ptr<Reader> reader() const override;
};

class Mp3Reader final : public Reader {
public:
    explicit Mp3Reader(std::shared_ptr<const Mp3> file) : m_file(std::move(file))
    {
        const AVCodec* decoder = avcodec_find_decoder(AV_CODEC_ID_MP3);
        m_codec = avcodec_alloc_context3(decoder);
        if (m_codec && avcodec_open2(m_codec, decoder, nullptr) != 0)
            avcodec_free_context(&m_codec);
        m_frame = av_frame_alloc();
        m_packet = av_packet_alloc();
        m_next = m_file->packets.size();
        m_silence.assign(2, 0);
    }
    ~Mp3Reader() override
    {
        av_packet_free(&m_packet);
        av_frame_free(&m_frame);
        avcodec_free_context(&m_codec);
    }

    const std::int16_t* frame(std::size_t index) override
    {
        if (index < m_first || index >= m_first + m_count)
            goTo(index);
        std::size_t at = (index - m_first) * m_file->channels;
        return index >= m_first && at + m_file->channels <= m_samples.size() ? &m_samples[at]
                                                                             : m_silence.data();
    }

private:
    void goTo(std::size_t index)
    {
        const std::vector<Packet>& packets = m_file->packets;
        if (m_next < packets.size() && index >= packets[m_next].first
            && index < packets[m_next].first + packets[m_next].count) {
            decode(m_next++);
            return;
        }
        std::size_t wanted = std::upper_bound(packets.begin(), packets.end(), index,
            [](std::size_t value, const Packet& packet) { return value < packet.first; })
            - packets.begin() - 1;
        if (m_codec)
            avcodec_flush_buffers(m_codec);
        for (m_next = wanted > kRunIn ? wanted - kRunIn : 0; m_next <= wanted; ++m_next)
            decode(m_next);
    }

    // A damaged packet is as long as it should be, and silent.
    void decode(std::size_t number)
    {
        const Packet& packet = m_file->packets[number];
        std::size_t channels = static_cast<std::size_t>(m_file->channels);
        m_first = packet.first;
        m_count = packet.count;
        m_samples.assign(m_count * channels, 0);
        if (!m_codec)
            return;
        m_packet->data = const_cast<std::uint8_t*>(&m_file->bytes[packet.offset]);
        m_packet->size = packet.size;
        if (avcodec_send_packet(m_codec, m_packet) < 0
            || avcodec_receive_frame(m_codec, m_frame) < 0
            || m_frame->format != AV_SAMPLE_FMT_FLTP)
            return;
        std::size_t got = static_cast<std::size_t>(m_frame->nb_samples);
        for (std::size_t channel = 0; channel < channels; ++channel) {
            i32 from = std::min<i32>(static_cast<i32>(channel), m_frame->ch_layout.nb_channels - 1);
            const float* samples = reinterpret_cast<const float*>(m_frame->extended_data[from]);
            for (std::size_t i = 0; i < m_count && packet.skipped + i < got; ++i)
                m_samples[i * channels + channel] = static_cast<std::int16_t>(
                    std::clamp<i32>(std::lrintf(samples[packet.skipped + i] * 32768.0f), -32768, 32767));
        }
    }

    std::shared_ptr<const Mp3> m_file;
    AVCodecContext* m_codec = nullptr;  // null if the decoder does not start
    AVFrame* m_frame = nullptr;
    AVPacket* m_packet = nullptr;
    std::size_t m_next = 0;
    std::size_t m_first = 0;
    std::size_t m_count = 0;
    std::vector<std::int16_t> m_samples;
    std::vector<std::int16_t> m_silence;
};

std::unique_ptr<Reader> Mp3::reader() const
{
    return std::make_unique<Mp3Reader>(shared_from_this());
}

bool readWhole(const char* path, std::vector<std::uint8_t>& bytes, std::size_t& size)
{
    std::FILE* file = std::fopen(path, "rb");
    if (!file)
        return false;
    std::fseek(file, 0, SEEK_END);
    i32 length = std::ftell(file);
    std::rewind(file);
    size = length > 0 ? static_cast<std::size_t>(length) : 0;
    // The decoder may read a little past its packet.
    bytes.resize(size + AV_INPUT_BUFFER_PADDING_SIZE);
    bool read = std::fread(bytes.data(), 1, size, file) == size;
    std::fclose(file);
    return read;
}

struct MemoryFile {
    const std::uint8_t* bytes;
    std::int64_t size;
    std::int64_t position;
};

i32 readMemory(void* opaque, std::uint8_t* buffer, i32 count)
{
    MemoryFile& file = *static_cast<MemoryFile*>(opaque);
    std::int64_t left = std::min<std::int64_t>(count, file.size - file.position);
    if (left <= 0)
        return AVERROR_EOF;
    std::memcpy(buffer, file.bytes + file.position, static_cast<std::size_t>(left));
    file.position += left;
    return static_cast<i32>(left);
}

std::int64_t seekMemory(void* opaque, std::int64_t offset, i32 whence)
{
    MemoryFile& file = *static_cast<MemoryFile*>(opaque);
    whence &= ~AVSEEK_FORCE;
    if (whence == AVSEEK_SIZE)
        return file.size;
    file.position = offset + (whence == SEEK_CUR ? file.position : whence == SEEK_END ? file.size : 0);
    return file.position;
}

// Where the packets lie, from FFmpeg's demuxer, without decoding them.
void findPackets(Mp3& mp3, std::size_t size)
{
    MemoryFile file = { mp3.bytes.data(), static_cast<std::int64_t>(size), 0 };
    const i32 bufferSize = 65536;
    AVIOContext* io = avio_alloc_context(static_cast<u8*>(av_malloc(bufferSize)),
                                         bufferSize, 0, &file, readMemory, nullptr, seekMemory);
    AVFormatContext* format = avformat_alloc_context();
    format->pb = io;
    format->flags |= AVFMT_FLAG_CUSTOM_IO;
    AVPacket* packet = av_packet_alloc();
    bool opened = avformat_open_input(&format, nullptr, av_find_input_format("mp3"), nullptr) == 0;
    while (opened && av_read_frame(format, packet) == 0) {
        std::size_t offset = static_cast<std::size_t>(packet->pos);
        if (packet->size >= 4 && packet->pos >= 0 && offset + packet->size <= size) {
            // Byte 1 has the MPEG version and the layer, byte 2 the rate,
            // byte 3 the channels.
            const std::uint8_t* header = &mp3.bytes[offset];
            static const i32 kRates[4] = { 44100, 48000, 32000, 44100 };
            i32 version = (header[1] >> 3) & 3;  // 3: MPEG 1, 2: MPEG 2, 0: MPEG 2.5
            if (mp3.packets.empty()) {
                mp3.rate = kRates[(header[2] >> 2) & 3] >> (version == 3 ? 0 : version == 2 ? 1 : 2);
                mp3.channels = (header[3] >> 6) == 3 ? 1 : 2;
            }
            Packet entry = { offset, packet->size, mp3.frames(), 0,
                             static_cast<std::size_t>(version == 3 ? 1152 : 576) };
            std::size_t sideSize = 0;
            const std::uint8_t* side = av_packet_get_side_data(packet, AV_PKT_DATA_SKIP_SAMPLES, &sideSize);
            if (side && sideSize >= 8) {
                auto little = [&](i32 at) {
                    return static_cast<std::size_t>(side[at] | side[at + 1] << 8 | side[at + 2] << 16);
                };
                entry.skipped = std::min(little(0), entry.count);
                entry.count -= std::min(entry.skipped + little(4), entry.count);
            }
            mp3.packets.push_back(entry);
        }
        av_packet_unref(packet);
    }
    av_packet_free(&packet);
    avformat_close_input(&format);
    av_freep(&io->buffer);
    avio_context_free(&io);
}

}

SoundPointer openMp3(const char* hostPath)
{
    // The decoder's remarks on this music are not the player's concern.
    av_log_set_level(AV_LOG_ERROR);
    std::shared_ptr<Mp3> mp3 = std::make_shared<Mp3>();
    std::size_t size = 0;
    if (!readWhole(hostPath, mp3->bytes, size)) {
        host::report("music", "cannot read %s", hostPath);
        return nullptr;
    }
    findPackets(*mp3, size);
    if (mp3->frames() == 0) {
        host::report("music", "no MP3 in %s", hostPath);
        return nullptr;
    }
    std::shared_ptr<Sound> sound = std::make_shared<Sound>();
    sound->rate = mp3->rate;
    sound->channels = mp3->channels;
    sound->encoded = mp3;
    return sound;
}

}
