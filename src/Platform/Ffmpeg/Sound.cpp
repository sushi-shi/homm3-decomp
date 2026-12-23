// Audio.h's decodeFile: the game's MP3 music, decoded whole by FFmpeg.
#include "../Audio.h"

#include "../Host.h"

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/channel_layout.h>
#include <libswresample/swresample.h>
}

#include <algorithm>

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
    int index = av_find_best_stream(format, AVMEDIA_TYPE_AUDIO, -1, -1, nullptr, 0);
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
        int received = avcodec_receive_frame(codec, frame);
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
            int converted = swr_convert(resampler, &out, frame->nb_samples,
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

}
