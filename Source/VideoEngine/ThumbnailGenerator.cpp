#include "ThumbnailGenerator.h"
#include <cmath>

namespace vidvst
{

ThumbnailGenerator::ThumbnailGenerator()
    : juce::Thread("VidVST Thumbnail Thread"),
      workAvailable(false)
{
    startThread(juce::Thread::Priority::low);
}

ThumbnailGenerator::~ThumbnailGenerator()
{
    stopThread(2000);
}

void ThumbnailGenerator::requestStaticThumbnail(const juce::File& file, double timestampSeconds)
{
    {
        const juce::CriticalSection::ScopedLockType lock(queueLock);
        if (static_cast<int>(pendingStaticRequests.size()) >= kMaxPendingStaticRequests)
            pendingStaticRequests.pop_front(); // drop the oldest rather than block the message thread
        pendingStaticRequests.push_back({ file.getFullPathName(), timestampSeconds });
    }
    workAvailable.signal();
}

void ThumbnailGenerator::requestLiveDragPreview(const juce::File& file, double timestampSeconds)
{
    {
        const juce::CriticalSection::ScopedLockType lock(queueLock);
        pendingLiveRequest = Request { file.getFullPathName(), timestampSeconds };
    }
    workAvailable.signal();
}

void ThumbnailGenerator::cancelLiveDragPreview()
{
    const juce::CriticalSection::ScopedLockType lock(queueLock);
    pendingLiveRequest.reset();
}

bool ThumbnailGenerator::waitForWork()
{
    return workAvailable.wait(100);
}

std::optional<ThumbnailGenerator::Request> ThumbnailGenerator::takeNextRequest(bool& outIsLivePreview)
{
    const juce::CriticalSection::ScopedLockType lock(queueLock);

    if (pendingLiveRequest.has_value())
    {
        auto request = *pendingLiveRequest;
        pendingLiveRequest.reset();
        outIsLivePreview = true;
        return request;
    }

    if (! pendingStaticRequests.empty())
    {
        auto request = pendingStaticRequests.front();
        pendingStaticRequests.pop_front();
        outIsLivePreview = false;
        return request;
    }

    return std::nullopt;
}

juce::Image ThumbnailGenerator::decodeThumbnail(const Request& request)
{
    if (workerDecoderOpenPath != request.filePath)
    {
        if (! workerDecoder.open(juce::File(request.filePath)))
        {
            workerDecoderOpenPath.clear();
            return {};
        }
        workerDecoderOpenPath = request.filePath;
    }

    if (! workerDecoder.hasVideo())
        return {};

    if (! workerDecoder.seek(request.timestampSeconds))
        return {};

    // Same "seek to keyframe, decode-forward past it" pattern as VideoEngine::run()'s
    // needsSeek branch - seek() only lands on the nearest keyframe at or before the target.
    juce::Image image;
    double pts = 0.0;
    int framesDiscarded = 0;
    bool haveFrame = false;

    while (workerDecoder.decodeNextVideoFrame(image, pts))
    {
        haveFrame = true;
        if (pts >= request.timestampSeconds || ++framesDiscarded >= kMaxFramesToDiscardOnSeek)
            break;
    }

    if (! haveFrame || ! image.isValid())
        return {};

    const int width = image.getWidth();
    const int height = image.getHeight();
    if (width <= kThumbnailMaxDimensionPx && height <= kThumbnailMaxDimensionPx)
        return image;

    const double scale = static_cast<double>(kThumbnailMaxDimensionPx) / static_cast<double>(juce::jmax(width, height));
    const int scaledWidth = juce::jmax(1, static_cast<int>(std::round(width * scale)));
    const int scaledHeight = juce::jmax(1, static_cast<int>(std::round(height * scale)));
    return image.rescaled(scaledWidth, scaledHeight, juce::Graphics::mediumResamplingQuality);
}

void ThumbnailGenerator::run()
{
    while (! threadShouldExit())
    {
        if (! waitForWork())
            continue;

        for (;;)
        {
            bool isLivePreview = false;
            auto request = takeNextRequest(isLivePreview);
            if (! request.has_value())
                break;

            if (threadShouldExit())
                return;

            const juce::Image thumbnail = decodeThumbnail(*request);
            if (! thumbnail.isValid())
                continue;

            const juce::String filePath = request->filePath;
            const double timestampSeconds = request->timestampSeconds;
            juce::MessageManager::callAsync([this, filePath, timestampSeconds, thumbnail, isLivePreview]
            {
                if (onThumbnailReady)
                    onThumbnailReady(filePath, timestampSeconds, thumbnail, isLivePreview);
            });
        }
    }
}

} // namespace vidvst
