// Picture.h's decodePicture, through FFmpeg's decoders.
#include "Platform/Picture.h"

#include "../Host.h"

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavutil/pixdesc.h>
}

#include <algorithm>
#include <cstddef>
#include <cstring>

namespace platform {
namespace {

const i32 kLongestSide = 4096;

// The kind of a file by its first bytes.
AVCodecID codecOf(const std::vector<u8>& file)
{
    if (file.size() > 2 && file[0] == 0xff && file[1] == 0xd8)
        return AV_CODEC_ID_MJPEG;
    if (file.size() > 2 && file[0] == 'B' && file[1] == 'M')
        return AV_CODEC_ID_BMP;
    return AV_CODEC_ID_NONE;
}

// The whole file is one packet, and the picture its only frame.
bool decodeFrame(const std::vector<u8>& file, const AVCodec* decoder, AVFrame* frame)
{
    AVCodecContext* codec = avcodec_alloc_context3(decoder);
    AVPacket* packet = av_packet_alloc();
    bool decoded = false;
    if (codec && packet && av_new_packet(packet, static_cast<i32>(file.size())) == 0) {
        std::memcpy(packet->data, file.data(), file.size());
        codec->max_pixels = kLongestSide * kLongestSide;
        // The null packet asks for what the decoder may still hold.
        decoded = avcodec_open2(codec, decoder, nullptr) == 0
            && avcodec_send_packet(codec, packet) == 0
            && avcodec_send_packet(codec, nullptr) == 0
            && avcodec_receive_frame(codec, frame) == 0;
    }
    av_packet_free(&packet);
    avcodec_free_context(&codec);
    return decoded;
}

u8 byteOf(double value)
{
    return static_cast<u8>(std::clamp(value + 0.5, 0.0, 255.0));
}

// The picture as rows of one component each, brought to 0..255. A JPEG file
// can hold its two color components at half the size:
//
//     brightness  0 1 2 3 4 5       color  0 0 1 1 2 2
class Components {
public:
    Components(const AVFrame& frame, const AVPixFmtDescriptor& format)
        : m_frame(frame), m_format(format)
    {
        for (std::vector<u16>& row : m_rows)
            row.resize(frame.width);
    }

    i32 count() const { return std::min<i32>(m_format.nb_components, kComponents); }

    void readRow(i32 y)
    {
        for (i32 component = 0; component < count(); ++component) {
            const i32 width = -(-m_frame.width >> across(component));
            const i32 last = (1 << m_format.comp[component].depth) - 1;
            std::vector<u16>& row = m_rows[component];
            av_read_image_line2(row.data(), const_cast<const u8**>(m_frame.data), m_frame.linesize,
                                &m_format, 0, y >> down(component), component, width, 0, sizeof(row[0]));
            for (i32 x = 0; x < width; ++x)
                row[x] = static_cast<u16>(row[x] * 255 / last);
        }
    }

    i32 at(i32 component, i32 x) const { return m_rows[component][x >> across(component)]; }

private:
    static constexpr i32 kComponents = 3;

    bool isColorDifference(i32 component) const
    {
        return component > 0 && !(m_format.flags & AV_PIX_FMT_FLAG_RGB);
    }
    i32 across(i32 component) const { return isColorDifference(component) ? m_format.log2_chroma_w : 0; }
    i32 down(i32 component) const { return isColorDifference(component) ? m_format.log2_chroma_h : 0; }

    const AVFrame& m_frame;
    const AVPixFmtDescriptor& m_format;
    std::vector<u16> m_rows[kComponents];
};

// A BMP file of up to 256 colors: each pixel is a number in the table of
// 0xaarrggbb that is the frame's second plane.
void copyIndexed(const AVFrame& frame, u8* out)
{
    for (i32 y = 0; y < frame.height; ++y) {
        const u8* row = frame.data[0] + static_cast<ptrdiff_t>(y) * frame.linesize[0];
        for (i32 x = 0; x < frame.width; ++x, out += 4) {
            u32 color;
            std::memcpy(&color, frame.data[1] + 4 * row[x], sizeof(color));
            out[0] = static_cast<u8>(color >> 16);
            out[1] = static_cast<u8>(color >> 8);
            out[2] = static_cast<u8>(color);
            out[3] = 255;
        }
    }
}

// Red, green and blue; one component of gray; or the brightness and two color
// differences of a JPEG file, all of them from 0 to 255 (JFIF).
void copyComponents(const AVFrame& frame, const AVPixFmtDescriptor& format, u8* out)
{
    Components components(frame, format);
    const bool rgb = (format.flags & AV_PIX_FMT_FLAG_RGB) != 0;
    const bool gray = components.count() < 3;
    for (i32 y = 0; y < frame.height; ++y) {
        components.readRow(y);
        for (i32 x = 0; x < frame.width; ++x, out += 4) {
            const i32 first = components.at(0, x);
            if (gray) {
                out[0] = out[1] = out[2] = static_cast<u8>(first);
            } else if (rgb) {
                out[0] = static_cast<u8>(first);
                out[1] = static_cast<u8>(components.at(1, x));
                out[2] = static_cast<u8>(components.at(2, x));
            } else {
                const i32 blue = components.at(1, x) - 128;
                const i32 red = components.at(2, x) - 128;
                out[0] = byteOf(first + 1.402 * red);
                out[1] = byteOf(first - 0.344136 * blue - 0.714136 * red);
                out[2] = byteOf(first + 1.772 * blue);
            }
            out[3] = 255;
        }
    }
}

bool copyFrame(const AVFrame& frame, DecodedPicture& picture)
{
    const AVPixFmtDescriptor* format = av_pix_fmt_desc_get(static_cast<AVPixelFormat>(frame.format));
    if (!format || frame.width <= 0 || frame.width > kLongestSide
        || frame.height <= 0 || frame.height > kLongestSide)
        return false;
    picture.width = frame.width;
    picture.height = frame.height;
    picture.pixels.resize(static_cast<std::size_t>(frame.width) * frame.height * 4);
    if (format->flags & AV_PIX_FMT_FLAG_PAL)
        copyIndexed(frame, picture.pixels.data());
    else
        copyComponents(frame, *format, picture.pixels.data());
    return true;
}

}

bool PLATFORM_CALL decodePicture(const std::vector<u8>& file, DecodedPicture& picture)
{
    const AVCodecID id = codecOf(file);
    if (id == AV_CODEC_ID_NONE) {
        host::report("picture", "a picture is neither a JPEG nor a BMP file");
        return false;
    }
    const AVCodec* decoder = avcodec_find_decoder(id);
    if (!decoder) {
        host::report("picture", "FFmpeg has no decoder for %s", avcodec_get_name(id));
        return false;
    }
    AVFrame* frame = av_frame_alloc();
    const bool decoded = frame && decodeFrame(file, decoder, frame) && copyFrame(*frame, picture);
    av_frame_free(&frame);
    if (!decoded)
        host::log("picture: cannot decode %s", avcodec_get_name(id));
    return decoded;
}

}
