#include "VideoDecoder.h"

extern "C"
{
#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libswscale/swscale.h>
#include <libswresample/swresample.h>
#include <libavutil/imgutils.h>
#include <libavutil/opt.h>
#include <libavutil/channel_layout.h>
}

namespace cuereel
{

VideoDecoder::VideoDecoder()
{
    decodeFrame = av_frame_alloc();
    packet = av_packet_alloc();
}

VideoDecoder::~VideoDecoder()
{
    close();
    av_frame_free(&decodeFrame);
    av_packet_free(&packet);
}

bool VideoDecoder::open(const juce::File& file)
{
    close();

    const auto path = file.getFullPathName().toRawUTF8();
    if (avformat_open_input(&formatContext, path, nullptr, nullptr) != 0)
        return false;

    if (avformat_find_stream_info(formatContext, nullptr) < 0)
    {
        close();
        return false;
    }

    durationSeconds = formatContext->duration > 0
        ? static_cast<double>(formatContext->duration) / AV_TIME_BASE
        : 0.0;

    const bool videoOk = openVideoStream();
    const bool audioOk = openAudioStream();

    if (! videoOk && ! audioOk)
    {
        close();
        return false;
    }

    return true;
}

bool VideoDecoder::openVideoStream()
{
    const AVCodec* decoder = nullptr;
    const int streamIndex = av_find_best_stream(formatContext, AVMEDIA_TYPE_VIDEO, -1, -1, &decoder, 0);
    if (streamIndex < 0 || decoder == nullptr)
        return false;

    videoCodecContext = avcodec_alloc_context3(decoder);
    if (videoCodecContext == nullptr)
        return false;

    if (avcodec_parameters_to_context(videoCodecContext, formatContext->streams[streamIndex]->codecpar) < 0)
    {
        closeVideoStream();
        return false;
    }

    if (avcodec_open2(videoCodecContext, decoder, nullptr) < 0)
    {
        closeVideoStream();
        return false;
    }

    videoStreamIndex = streamIndex;

    const AVRational rate = formatContext->streams[streamIndex]->avg_frame_rate.num != 0
        ? formatContext->streams[streamIndex]->avg_frame_rate
        : formatContext->streams[streamIndex]->r_frame_rate;
    frameRateFps = rate.den != 0 ? av_q2d(rate) : 0.0;

    return true;
}

bool VideoDecoder::openAudioStream()
{
    const AVCodec* decoder = nullptr;
    const int streamIndex = av_find_best_stream(formatContext, AVMEDIA_TYPE_AUDIO, -1, -1, &decoder, 0);
    if (streamIndex < 0 || decoder == nullptr)
        return false;

    audioCodecContext = avcodec_alloc_context3(decoder);
    if (audioCodecContext == nullptr)
        return false;

    if (avcodec_parameters_to_context(audioCodecContext, formatContext->streams[streamIndex]->codecpar) < 0)
    {
        closeAudioStream();
        return false;
    }

    if (avcodec_open2(audioCodecContext, decoder, nullptr) < 0)
    {
        closeAudioStream();
        return false;
    }

    audioStreamIndex = streamIndex;
    audioSampleRate = audioCodecContext->sample_rate;
    audioNumChannels = audioCodecContext->ch_layout.nb_channels;
    return true;
}

void VideoDecoder::closeVideoStream()
{
    if (swsContext != nullptr)
    {
        sws_freeContext(swsContext);
        swsContext = nullptr;
    }
    if (videoCodecContext != nullptr)
    {
        avcodec_free_context(&videoCodecContext);
        videoCodecContext = nullptr;
    }
    videoStreamIndex = -1;
    frameRateFps = 0.0;
}

void VideoDecoder::closeAudioStream()
{
    if (swrContext != nullptr)
    {
        swr_free(&swrContext);
        swrContext = nullptr;
    }
    if (audioCodecContext != nullptr)
    {
        avcodec_free_context(&audioCodecContext);
        audioCodecContext = nullptr;
    }
    audioStreamIndex = -1;
    audioSampleRate = 0;
    audioNumChannels = 0;
}

void VideoDecoder::close()
{
    closeVideoStream();
    closeAudioStream();
    clearPacketQueue(videoPacketQueue);
    clearPacketQueue(audioPacketQueue);

    if (formatContext != nullptr)
        avformat_close_input(&formatContext);

    durationSeconds = 0.0;
}

bool VideoDecoder::seek(double targetSeconds)
{
    if (formatContext == nullptr)
        return false;

    const int64_t timestamp = static_cast<int64_t>(targetSeconds * AV_TIME_BASE);
    if (av_seek_frame(formatContext, -1, timestamp, AVSEEK_FLAG_BACKWARD) < 0)
        return false;

    if (videoCodecContext != nullptr)
        avcodec_flush_buffers(videoCodecContext);
    if (audioCodecContext != nullptr)
        avcodec_flush_buffers(audioCodecContext);

    // Any packets queued from before the seek belong to a now-discarded position in the
    // stream - discard them too, or decode would resume from stale pre-seek data.
    clearPacketQueue(videoPacketQueue);
    clearPacketQueue(audioPacketQueue);

    return true;
}

void VideoDecoder::clearPacketQueue(std::deque<AVPacket*>& queue)
{
    for (auto* queuedPacket : queue)
        av_packet_free(&queuedPacket);
    queue.clear();
}

bool VideoDecoder::sendNextPacket(AVCodecContext* codecContext, int streamIndex, std::deque<AVPacket*>& ownQueue)
{
    if (! ownQueue.empty())
    {
        AVPacket* queuedPacket = ownQueue.front();
        ownQueue.pop_front();
        avcodec_send_packet(codecContext, queuedPacket);
        av_packet_free(&queuedPacket);
        return true;
    }

    // Demux further. Video and audio decode share this one AVFormatContext, so a packet
    // that belongs to the other stream must be queued for it rather than discarded -
    // discarding it would corrupt that stream's decode state (later frames reference it).
    while (true)
    {
        const int readResult = av_read_frame(formatContext, packet);
        if (readResult < 0)
        {
            avcodec_send_packet(codecContext, nullptr); // flush - triggers any buffered frames
            return false;
        }

        if (packet->stream_index == streamIndex)
        {
            avcodec_send_packet(codecContext, packet);
            av_packet_unref(packet);
            return true;
        }

        if (packet->stream_index == videoStreamIndex)
            videoPacketQueue.push_back(av_packet_clone(packet));
        else if (packet->stream_index == audioStreamIndex)
            audioPacketQueue.push_back(av_packet_clone(packet));

        av_packet_unref(packet);
    }
}

bool VideoDecoder::decodeNextVideoFrame(juce::Image& outImage, double& outPresentationTimeSeconds)
{
    if (videoCodecContext == nullptr)
        return false;

    const AVRational timeBase = formatContext->streams[videoStreamIndex]->time_base;

    while (true)
    {
        const int receiveResult = avcodec_receive_frame(videoCodecContext, decodeFrame);
        if (receiveResult == 0)
        {
            if (swsContext == nullptr)
            {
                swsContext = sws_getContext(decodeFrame->width, decodeFrame->height,
                                             static_cast<AVPixelFormat>(decodeFrame->format),
                                             decodeFrame->width, decodeFrame->height, AV_PIX_FMT_RGBA,
                                             SWS_BILINEAR, nullptr, nullptr, nullptr);
                if (swsContext == nullptr)
                {
                    av_frame_unref(decodeFrame);
                    return false;
                }
            }

            outImage = juce::Image(juce::Image::ARGB, decodeFrame->width, decodeFrame->height, false);
            juce::Image::BitmapData bitmap(outImage, juce::Image::BitmapData::writeOnly);

            uint8_t* dstData[1] = { bitmap.data };
            int dstLinesize[1] = { bitmap.lineStride };
            sws_scale(swsContext, decodeFrame->data, decodeFrame->linesize, 0, decodeFrame->height,
                      dstData, dstLinesize);

            const int64_t pts = decodeFrame->best_effort_timestamp != AV_NOPTS_VALUE
                ? decodeFrame->best_effort_timestamp
                : decodeFrame->pts;
            outPresentationTimeSeconds = pts != AV_NOPTS_VALUE
                ? pts * av_q2d(timeBase)
                : 0.0;

            av_frame_unref(decodeFrame);
            return true;
        }

        if (receiveResult != AVERROR(EAGAIN))
            return false; // end of stream or decode error

        sendNextPacket(videoCodecContext, videoStreamIndex, videoPacketQueue);
    }
}

bool VideoDecoder::decodeNextAudioChunk(std::vector<float>& outInterleaved, int targetSampleRate,
                                         int targetNumChannels, double& outStartTimeSeconds)
{
    if (audioCodecContext == nullptr)
        return false;

    const AVRational timeBase = formatContext->streams[audioStreamIndex]->time_base;

    while (true)
    {
        const int receiveResult = avcodec_receive_frame(audioCodecContext, decodeFrame);
        if (receiveResult == 0)
        {
            if (swrContext == nullptr)
            {
                AVChannelLayout outLayout;
                av_channel_layout_default(&outLayout, targetNumChannels);

                SwrContext* newCtx = nullptr;
                swr_alloc_set_opts2(&newCtx,
                                     &outLayout, AV_SAMPLE_FMT_FLT, targetSampleRate,
                                     &decodeFrame->ch_layout, static_cast<AVSampleFormat>(decodeFrame->format),
                                     decodeFrame->sample_rate, 0, nullptr);
                swrContext = newCtx;
                av_channel_layout_uninit(&outLayout);

                if (swrContext == nullptr || swr_init(swrContext) < 0)
                {
                    av_frame_unref(decodeFrame);
                    return false;
                }
            }

            const int64_t pts = decodeFrame->best_effort_timestamp != AV_NOPTS_VALUE
                ? decodeFrame->best_effort_timestamp
                : decodeFrame->pts;
            outStartTimeSeconds = pts != AV_NOPTS_VALUE ? pts * av_q2d(timeBase) : 0.0;

            const int maxOutSamples = static_cast<int>(
                av_rescale_rnd(swr_get_delay(swrContext, decodeFrame->sample_rate) + decodeFrame->nb_samples,
                                targetSampleRate, decodeFrame->sample_rate, AV_ROUND_UP));

            outInterleaved.resize(static_cast<size_t>(maxOutSamples * targetNumChannels));
            uint8_t* outPtr = reinterpret_cast<uint8_t*>(outInterleaved.data());

            const int convertedSamples = swr_convert(swrContext, &outPtr, maxOutSamples,
                                                       const_cast<const uint8_t**>(decodeFrame->data),
                                                       decodeFrame->nb_samples);

            av_frame_unref(decodeFrame);

            if (convertedSamples <= 0)
                return false;

            outInterleaved.resize(static_cast<size_t>(convertedSamples * targetNumChannels));
            return true;
        }

        if (receiveResult != AVERROR(EAGAIN))
            return false;

        sendNextPacket(audioCodecContext, audioStreamIndex, audioPacketQueue);
    }
}

} // namespace cuereel
