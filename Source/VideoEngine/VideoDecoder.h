#pragma once

#include <juce_graphics/juce_graphics.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <memory>
#include <deque>

extern "C"
{
struct AVFormatContext;
struct AVCodecContext;
struct SwsContext;
struct SwrContext;
struct AVFrame;
struct AVPacket;
}

namespace cuereel
{

/** RAII wrapper around one FFmpeg AVFormatContext for a single media file, owning at most
    one video and one audio decoding context. Not thread-safe: must only ever be driven by
    a single thread (VideoEngine's decode thread). All raw av_* alloc/free calls for this
    file's decoding session live here — never call FFmpeg APIs from anywhere else.
*/
class VideoDecoder
{
public:
    VideoDecoder();
    ~VideoDecoder();

    /** Opens the file and probes its streams. Returns false on failure (bad file, unsupported
        codec, etc). On success, getDurationSeconds()/hasVideo()/hasAudio() become valid. */
    bool open(const juce::File& file);
    void close();

    bool isOpen() const { return formatContext != nullptr; }
    double getDurationSeconds() const { return durationSeconds; }
    /** Video stream's average frame rate in frames/second, or 0.0 if unknown/no video stream. */
    double getFrameRate() const { return frameRateFps; }
    bool hasVideo() const { return videoStreamIndex >= 0; }
    bool hasAudio() const { return audioStreamIndex >= 0; }
    int getAudioSampleRate() const { return audioSampleRate; }
    int getAudioNumChannels() const { return audioNumChannels; }

    /** Seeks the underlying streams to the nearest keyframe at or before targetSeconds.
        Caller must then call decodeNextVideoFrame/decodeNextAudioFrame repeatedly to
        discard frames before targetSeconds until reaching it (keyframe-granularity seek
        followed by forward decode, the standard FFmpeg seek pattern). */
    bool seek(double targetSeconds);

    /** Decodes and returns the next video frame as an RGBA juce::Image, or an invalid
        (default-constructed) VideoFramePayload-equivalent pair if the stream is exhausted.
        outPresentationTimeSeconds receives the frame's PTS in seconds. */
    bool decodeNextVideoFrame(juce::Image& outImage, double& outPresentationTimeSeconds);

    /** Decodes the next chunk of audio, resampled to targetSampleRate/targetNumChannels,
        appending interleaved float samples to outInterleaved. Returns false when the
        stream is exhausted. outStartTimeSeconds receives the PTS of the first sample. */
    bool decodeNextAudioChunk(std::vector<float>& outInterleaved, int targetSampleRate, int targetNumChannels,
                               double& outStartTimeSeconds);

private:
    bool openVideoStream();
    bool openAudioStream();
    void closeVideoStream();
    void closeAudioStream();

    /** Video and audio decode both need to pull packets from the same demuxer
        (formatContext). Sends the next packet for `streamIndex`/`ownQueue` to
        `codecContext`: first drains any packet already demuxed and queued for this stream,
        otherwise reads further from the demuxer, routing any packet that belongs to the
        OTHER stream into its queue instead of discarding it (a discarded video or audio
        packet corrupts that stream's decode state, since later frames depend on it).
        Returns false once the demuxer is exhausted (after sending a flush packet). */
    bool sendNextPacket(AVCodecContext* codecContext, int streamIndex, std::deque<AVPacket*>& ownQueue);
    static void clearPacketQueue(std::deque<AVPacket*>& queue);

    AVFormatContext* formatContext = nullptr;

    int videoStreamIndex = -1;
    AVCodecContext* videoCodecContext = nullptr;
    SwsContext* swsContext = nullptr;
    double frameRateFps = 0.0;

    int audioStreamIndex = -1;
    AVCodecContext* audioCodecContext = nullptr;
    SwrContext* swrContext = nullptr;
    int audioSampleRate = 0;
    int audioNumChannels = 0;

    AVFrame* decodeFrame = nullptr;
    AVPacket* packet = nullptr;

    std::deque<AVPacket*> videoPacketQueue;
    std::deque<AVPacket*> audioPacketQueue;

    double durationSeconds = 0.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(VideoDecoder)
};

} // namespace cuereel
