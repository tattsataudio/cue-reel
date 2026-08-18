#pragma once

#include "VideoDecoder.h"
#include <juce_events/juce_events.h>
#include <deque>
#include <functional>
#include <optional>

namespace cuereel
{

/** Dedicated background worker that decodes small "at rest" preview thumbnails for the
    filmstrip (FilmstripComponent).

    Threading: owns its own juce::Thread and its own VideoDecoder instance, entirely separate
    from VideoEngine's playback decode thread/decoder - VideoDecoder is explicitly single-
    thread-only (see VideoDecoder.h), so the two must never share an instance or a concurrently-
    open file handle. This class never touches VideoEngine, FrameCache, or the audio ring
    buffer. Requests are enqueued from the message thread only; results are handed back to the
    message thread via juce::MessageManager::callAsync (this is one-shot, human-perceptible-
    latency UI work, not the 60fps playback video path FrameCache serves - callAsync's queueing
    is the right tool here, not a new lock-free slot). See CLAUDE.md's threading table for this
    thread's row.
*/
class ThumbnailGenerator final : private juce::Thread
{
public:
    ThumbnailGenerator();
    ~ThumbnailGenerator() override;

    /** Message thread only. Requests a static "at rest" thumbnail for filePath at
        timestampSeconds. Queued behind any earlier still-pending requests. The result is
        identified by filePath (not a positional index) in onThumbnailReady, since clip indices
        shift under future model changes and a stale index could otherwise get matched to the
        wrong file. */
    void requestStaticThumbnail(const juce::File& file, double timestampSeconds);

    /** Set once, before any requests are made. Always invoked on the message thread
        (via MessageManager::callAsync), never from the worker thread directly. Callers
        distinguish results by (filePath, timestampSeconds) - not by an opaque id - since
        that's the only stable identity a request has (ClipTimeline has no clip UUID, just a
        ValueTree child position, and a single clip's filmstrip requests several different
        timestamps for the same file concurrently). timestampSeconds is the REQUESTED
        timestamp, not the decoded frame's exact PTS (seek() lands on the nearest keyframe and
        decodes forward - the two can differ slightly), so callers can use it directly as a
        cache key matching what they asked for. */
    std::function<void(const juce::String& filePath, double timestampSeconds, juce::Image image)> onThumbnailReady;

private:
    struct Request
    {
        juce::String filePath;
        double timestampSeconds = 0.0;
    };

    void run() override;
    bool waitForWork();
    std::optional<Request> takeNextRequest();
    juce::Image decodeThumbnail(const Request& request);

    // Guards pendingStaticRequests only. Held briefly by the message thread (push) and this
    // worker thread (pop) - never touched by the audio thread or VideoEngine's decode thread,
    // so this is not the "decode thread/audio thread held lock" CLAUDE.md warns against.
    juce::CriticalSection queueLock;
    std::deque<Request> pendingStaticRequests;
    juce::WaitableEvent workAvailable;

    VideoDecoder workerDecoder; // owned exclusively by this worker thread - never touched elsewhere
    juce::String workerDecoderOpenPath;

    // A clip's filmstrip can request up to kMaxFilmstripFramesPerClip (80, see
    // FilmstripComponent - frame count scales with zoom/on-screen width) frames at once, across
    // several clips - keep enough headroom that a full rebuild at a high zoom level doesn't
    // immediately start dropping its own oldest requests.
    static constexpr int kMaxPendingStaticRequests = 1024;
    static constexpr int kMaxFramesToDiscardOnSeek = 300;
    static constexpr int kThumbnailMaxDimensionPx = 160;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ThumbnailGenerator)
};

} // namespace cuereel
