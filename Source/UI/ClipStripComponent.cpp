#include "ClipStripComponent.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <limits>

namespace vidvst
{

ClipStripComponent::ClipStripComponent(ClipTimeline& timelineIn, EditCommands& editCommandsIn,
                                        ThumbnailGenerator& thumbnailGeneratorIn)
    : timeline(timelineIn), editCommands(editCommandsIn), thumbnailGenerator(thumbnailGeneratorIn)
{
    setWantsKeyboardFocus(true);

    thumbnailGenerator.onThumbnailReady = [this](const juce::String& filePath, double timestampSeconds,
                                                   juce::Image image, bool isLivePreview)
    {
        handleThumbnailReady(filePath, timestampSeconds, image, isLivePreview);
    };

    rebuildFromModel();
}

ClipStripComponent::~ClipStripComponent()
{
    thumbnailGenerator.onThumbnailReady = nullptr;
}

void ClipStripComponent::rebuildFromModel()
{
    numClips = timeline.getNumClips();

    if (selectedModelIndex >= numClips)
        selectedModelIndex = -1;

    gestureMode = GestureMode::none;
    gestureModelIndex = -1;
    dragMoved = false;
    showLiveDragThumbnail = false;

    recomputeLayout();

    for (int i = 0; i < numClips; ++i)
        requestFilmstripFramesFor(i);

    repaint();
}

void ClipStripComponent::notifyModelPropertyChanged()
{
    recomputeLayout();
    repaint();
}

void ClipStripComponent::setPixelsPerSecond(double pixelsPerSecondIn)
{
    pixelsPerSecond = pixelsPerSecondIn;
    repaint();
}

void ClipStripComponent::refreshFilmstripsForZoom()
{
    for (int i = 0; i < numClips; ++i)
        requestFilmstripFramesFor(i);
    repaint();
}

int ClipStripComponent::filmstripFrameCountFor(int clipWidthPx)
{
    return juce::jlimit(1, kMaxFilmstripFramesPerClip, clipWidthPx / kFilmstripTileWidthPx);
}

std::vector<double> ClipStripComponent::filmstripTimestampsFor(const ClipTimeline::ClipInfo& info, int clipWidthPx) const
{
    const int frameCount = filmstripFrameCountFor(clipWidthPx);
    const double trimmedDuration = info.getTrimmedDuration();

    std::vector<double> timestamps(static_cast<size_t>(frameCount));
    for (int i = 0; i < frameCount; ++i)
    {
        const double fraction = (static_cast<double>(i) + 0.5) / static_cast<double>(frameCount);
        timestamps[static_cast<size_t>(i)] = info.inPointSeconds + fraction * trimmedDuration;
    }
    return timestamps;
}

void ClipStripComponent::requestFilmstripFramesFor(int modelIndex)
{
    const auto info = timeline.getClip(modelIndex);
    if (info.filePath.isEmpty())
        return;

    if (modelIndex < 0 || modelIndex >= static_cast<int>(layout.size()))
        return;

    const int clipWidthPx = layout[static_cast<size_t>(modelIndex)].getWidth();
    auto& cached = frameThumbnails[info.filePath];

    for (double timestamp : filmstripTimestampsFor(info, clipWidthPx))
    {
        const bool haveNearby = std::any_of(cached.begin(), cached.end(), [&](const CachedFrame& f)
        {
            return std::abs(f.timestampSeconds - timestamp) < kFrameReuseToleranceSeconds;
        });

        if (! haveNearby)
            thumbnailGenerator.requestStaticThumbnail(juce::File(info.filePath), timestamp);
    }
}

const juce::Image* ClipStripComponent::findNearestCachedFrame(const juce::String& filePath, double timestampSeconds) const
{
    const auto it = frameThumbnails.find(filePath);
    if (it == frameThumbnails.end() || it->second.empty())
        return nullptr;

    const CachedFrame* best = nullptr;
    double bestDiff = std::numeric_limits<double>::max();
    for (const auto& frame : it->second)
    {
        const double diff = std::abs(frame.timestampSeconds - timestampSeconds);
        if (diff < bestDiff)
        {
            bestDiff = diff;
            best = &frame;
        }
    }

    return best != nullptr && best->image.isValid() ? &best->image : nullptr;
}

void ClipStripComponent::handleThumbnailReady(const juce::String& filePath, double timestampSeconds,
                                                juce::Image image, bool isLivePreview)
{
    if (isLivePreview)
    {
        // A result can arrive after the drag that requested it has already ended (mouseUp
        // beat the worker thread back) - only accept it while a trim gesture is still active.
        if (gestureMode == GestureMode::trimLeft || gestureMode == GestureMode::trimRight)
        {
            liveDragThumbnail = image;
            showLiveDragThumbnail = true;
            repaint();
        }
        return;
    }

    auto& cached = frameThumbnails[filePath];

    // A fresher decode superseding an existing nearby entry replaces it rather than piling up
    // near-duplicates as trims/zoom changes request slightly different timestamps over time.
    cached.erase(std::remove_if(cached.begin(), cached.end(), [&](const CachedFrame& f)
    {
        return std::abs(f.timestampSeconds - timestampSeconds) < kFrameReuseToleranceSeconds;
    }), cached.end());

    cached.push_back({ timestampSeconds, image });
    if (static_cast<int>(cached.size()) > kMaxCachedFramesPerFile)
        cached.erase(cached.begin());

    repaint();
}

void ClipStripComponent::recomputeLayout()
{
    std::vector<double> starts(static_cast<size_t>(numClips));
    std::vector<double> durations(static_cast<size_t>(numClips));
    for (int i = 0; i < numClips; ++i)
    {
        const auto info = timeline.getClip(i);
        starts[static_cast<size_t>(i)] = info.timelineStartSeconds;
        durations[static_cast<size_t>(i)] = info.getTrimmedDuration();
    }

    layout = ClipStripLayout::computeAbsoluteClipBounds(starts, durations, pixelsPerSecond, getHeight(), kMinClipWidthPx);
}

int ClipStripComponent::findModelIndexAtX(int x) const
{
    // Later indices paint on top (see paint()), so hit-test from the top down for consistent
    // behaviour where clips overlap.
    for (int i = static_cast<int>(layout.size()) - 1; i >= 0; --i)
        if (layout[static_cast<size_t>(i)].getX() <= x && x < layout[static_cast<size_t>(i)].getRight())
            return i;
    return -1;
}

juce::Rectangle<int> ClipStripComponent::deleteAffordanceBounds(const juce::Rectangle<int>& clipBounds) const
{
    return juce::Rectangle<int>(clipBounds.getRight() - kDeleteAffordanceSizePx - 4, clipBounds.getY() + 4,
                                  kDeleteAffordanceSizePx, kDeleteAffordanceSizePx);
}

void ClipStripComponent::resized()
{
    recomputeLayout();
}

void ClipStripComponent::paint(juce::Graphics& g)
{
    g.fillAll(juce::Colour(0xff1e1e22));

    if (numClips == 0)
    {
        g.setColour(juce::Colours::grey);
        g.drawText("No clips - click \"Add Clip...\" to get started", getLocalBounds(), juce::Justification::centred);
        return;
    }

    // Adaptive vertical grid lines, same interval as TimeRulerComponent above, so the two line
    // up. Drawn first so clip blocks paint on top.
    if (pixelsPerSecond > 0.0)
    {
        const double interval = ClipStripLayout::chooseGridIntervalSeconds(pixelsPerSecond);
        g.setColour(juce::Colours::white.withAlpha(0.06f));
        for (double t = 0.0; t * pixelsPerSecond <= getWidth(); t += interval)
            g.drawVerticalLine(static_cast<int>(std::round(t * pixelsPerSecond)), 0.0f, static_cast<float>(getHeight()));
    }

    for (int modelIndex = 0; modelIndex < numClips; ++modelIndex)
    {
        if (modelIndex >= static_cast<int>(layout.size()))
            break;

        const auto bounds = layout[static_cast<size_t>(modelIndex)];
        const bool isSelected = modelIndex == selectedModelIndex;
        const auto info = timeline.getClip(modelIndex);

        g.setColour(isSelected ? juce::Colour(0xff3a5a8c) : juce::Colour(0xff33333a));
        g.fillRoundedRectangle(bounds.reduced(2).toFloat(), 4.0f);

        // Filmstrip: tile several evenly-spaced decoded frames across the clip's width rather
        // than one stretched thumbnail, so clips are identifiable at a glance and trimming
        // shows roughly which footage remains. Uses the nearest cached frame to each desired
        // timestamp (not an exact match) so the strip keeps showing something reasonable while
        // a live trim/resize drag is in progress and fresh frames are still decoding. Styled
        // like a real 35mm film strip: black perforated sprocket-hole bands along the top and
        // bottom, a border around the whole strip, and thin dividers between frames.
        const auto outerFilmArea = bounds.reduced(2).withTrimmedBottom(16);
        auto imageArea = outerFilmArea;

        if (imageArea.getHeight() > kSprocketStripHeightPx * 2 + 4)
        {
            auto topSprocketStrip = imageArea.removeFromTop(kSprocketStripHeightPx);
            auto bottomSprocketStrip = imageArea.removeFromBottom(kSprocketStripHeightPx);

            g.setColour(juce::Colours::black);
            g.fillRect(topSprocketStrip);
            g.fillRect(bottomSprocketStrip);

            // High-contrast, fully-opaque holes read much more clearly as "punched through
            // film" than a faint tint - this is the single most recognisable filmstrip cue.
            g.setColour(juce::Colours::white.withAlpha(0.85f));
            for (int x = topSprocketStrip.getX() + 4; x < topSprocketStrip.getRight() - 2; x += kSprocketHoleSpacingPx)
            {
                g.fillRoundedRectangle(static_cast<float>(x), static_cast<float>(topSprocketStrip.getCentreY()) - kSprocketHoleSizePx * 0.5f,
                                        static_cast<float>(kSprocketHoleSizePx), static_cast<float>(kSprocketHoleSizePx), 1.0f);
                g.fillRoundedRectangle(static_cast<float>(x), static_cast<float>(bottomSprocketStrip.getCentreY()) - kSprocketHoleSizePx * 0.5f,
                                        static_cast<float>(kSprocketHoleSizePx), static_cast<float>(kSprocketHoleSizePx), 1.0f);
            }
        }

        const auto timestamps = filmstripTimestampsFor(info, imageArea.getWidth());
        const int frameCount = static_cast<int>(timestamps.size());
        if (frameCount > 0 && imageArea.getWidth() > 0)
        {
            const int tileWidth = imageArea.getWidth() / frameCount;
            g.saveState();
            g.reduceClipRegion(imageArea);

            g.setColour(juce::Colours::black);
            g.fillRect(imageArea); // frame backing so any not-yet-decoded tile reads as film, not stray UI background

            for (int i = 0; i < frameCount; ++i)
            {
                juce::Rectangle<int> tileBounds(imageArea.getX() + i * tileWidth, imageArea.getY(),
                                                  i == frameCount - 1 ? imageArea.getRight() - (imageArea.getX() + i * tileWidth)
                                                                      : tileWidth,
                                                  imageArea.getHeight());

                const auto* image = findNearestCachedFrame(info.filePath, timestamps[static_cast<size_t>(i)]);
                if (image != nullptr)
                    g.drawImage(*image, tileBounds.toFloat(),
                                juce::RectanglePlacement::centred | juce::RectanglePlacement::fillDestination);

                // Divider between frames, like the join between adjacent exposures on real film.
                if (i > 0)
                {
                    g.setColour(juce::Colours::black);
                    g.fillRect(tileBounds.getX() - kFrameDividerThicknessPx / 2, tileBounds.getY(),
                               kFrameDividerThicknessPx, tileBounds.getHeight());
                }
            }
            g.restoreState();
        }

        g.setColour(juce::Colours::black);
        g.drawRect(outerFilmArea, kFilmBorderThicknessPx);

        g.setColour(juce::Colours::white);
        g.drawText(juce::File(info.filePath).getFileName(), bounds.reduced(6).removeFromBottom(16),
                   juce::Justification::centredLeft, true);

        if (isSelected)
        {
            g.setColour(juce::Colours::white);
            g.drawRoundedRectangle(bounds.reduced(2).toFloat(), 4.0f, 2.0f);

            // Edge trim-handle affordances.
            g.setColour(juce::Colours::white.withAlpha(0.85f));
            g.fillRect(bounds.getX() + 2, bounds.getY() + 2, 4, bounds.getHeight() - 4);
            g.fillRect(bounds.getRight() - 6, bounds.getY() + 2, 4, bounds.getHeight() - 4);

            const auto deleteBounds = deleteAffordanceBounds(bounds);
            g.setColour(juce::Colours::darkred);
            g.fillEllipse(deleteBounds.toFloat());
            g.setColour(juce::Colours::white);
            g.drawText("x", deleteBounds, juce::Justification::centred);
        }
    }

    if (showLiveDragThumbnail && liveDragThumbnail.isValid()
        && (gestureMode == GestureMode::trimLeft || gestureMode == GestureMode::trimRight))
    {
        const int previewX = juce::jlimit(0, juce::jmax(0, getWidth() - kLiveDragThumbnailSizePx),
                                            liveDragThumbnailAnchorX - kLiveDragThumbnailSizePx / 2);
        const int previewY = juce::jmax(0, dragStartBounds.getY() - kLiveDragThumbnailSizePx - 8);
        juce::Rectangle<int> previewBounds(previewX, previewY, kLiveDragThumbnailSizePx, kLiveDragThumbnailSizePx);

        g.setColour(juce::Colours::black);
        g.fillRoundedRectangle(previewBounds.toFloat(), 4.0f);
        g.drawImage(liveDragThumbnail, previewBounds.reduced(2).toFloat(),
                    juce::RectanglePlacement::centred | juce::RectanglePlacement::fillDestination);
        g.setColour(juce::Colours::white);
        g.drawRoundedRectangle(previewBounds.toFloat(), 4.0f, 1.5f);
    }
}

void ClipStripComponent::mouseDown(const juce::MouseEvent& e)
{
    grabKeyboardFocus();

    const int modelIndex = findModelIndexAtX(e.x);
    if (modelIndex < 0)
    {
        selectedModelIndex = -1;
        gestureMode = GestureMode::none;
        repaint();
        return;
    }

    const auto bounds = layout[static_cast<size_t>(modelIndex)];

    if (modelIndex == selectedModelIndex && deleteAffordanceBounds(bounds).contains(e.getPosition()))
    {
        editCommands.removeClip(modelIndex);
        selectedModelIndex = -1;
        gestureMode = GestureMode::none;
        return; // ValueTree listener will call rebuildFromModel()
    }

    const bool nearLeft = e.x - bounds.getX() <= kEdgeHitZonePx;
    const bool nearRight = bounds.getRight() - e.x <= kEdgeHitZonePx;

    if (nearLeft && nearRight)
        gestureMode = (e.x - bounds.getX() < bounds.getRight() - e.x) ? GestureMode::trimLeft : GestureMode::trimRight;
    else if (nearLeft)
        gestureMode = GestureMode::trimLeft;
    else if (nearRight)
        gestureMode = GestureMode::trimRight;
    else
        gestureMode = GestureMode::move;

    gestureModelIndex = modelIndex;
    dragMoved = false;
    dragStartMouseX = e.x;
    dragStartBounds = bounds;

    const auto info = timeline.getClip(modelIndex);
    dragStartInPoint = info.inPointSeconds;
    dragStartOutPoint = info.outPointSeconds;
    dragStartSourceDuration = info.sourceDurationSeconds;
    dragStartTimelineStart = info.timelineStartSeconds;

    selectedModelIndex = modelIndex;
    repaint();
}

void ClipStripComponent::mouseDrag(const juce::MouseEvent& e)
{
    if (gestureMode == GestureMode::none || gestureModelIndex < 0)
        return;

    if (gestureMode == GestureMode::trimLeft || gestureMode == GestureMode::trimRight)
    {
        const int pixelDelta = e.x - dragStartMouseX;
        const double secondsDelta = ClipStripLayout::pixelDeltaToSecondsDelta(pixelDelta, pixelsPerSecond);

        double newIn = dragStartInPoint;
        double newOut = dragStartOutPoint;
        double previewTimestamp;

        if (gestureMode == GestureMode::trimLeft)
        {
            newIn = juce::jlimit(0.0, dragStartOutPoint - kMinClipSeconds, dragStartInPoint + secondsDelta);
            previewTimestamp = newIn;
        }
        else
        {
            newOut = juce::jlimit(dragStartInPoint + kMinClipSeconds, dragStartSourceDuration, dragStartOutPoint + secondsDelta);
            previewTimestamp = newOut;
        }

        editCommands.setTrimPoints(gestureModelIndex, newIn, newOut);

        if (gestureMode == GestureMode::trimLeft)
        {
            // Trimming the head of the clip shifts its timeline position forward by exactly
            // the amount trimmed away, so the clip's OUT point (tail) stays anchored where it
            // was and only the IN point (head) moves - matching how trimming the left edge
            // behaves in most NLEs. Use the post-clamp delta (newIn - dragStartInPoint), not
            // the raw drag distance, so the shift never overshoots what was actually trimmed
            // once newIn has hit its clamp bounds.
            const double deltaIn = newIn - dragStartInPoint;
            editCommands.setClipStart(gestureModelIndex, juce::jmax(0.0, dragStartTimelineStart + deltaIn));
        }

        const auto info = timeline.getClip(gestureModelIndex);
        thumbnailGenerator.requestLiveDragPreview(juce::File(info.filePath), previewTimestamp);
        liveDragThumbnailAnchorX = e.x;

        recomputeLayout();
        repaint();
    }
    else if (gestureMode == GestureMode::move)
    {
        if (! dragMoved)
        {
            if (std::abs(e.x - dragStartMouseX) < kMoveDragThresholdPx)
                return;
            dragMoved = true;
        }

        const double secondsDelta = ClipStripLayout::pixelDeltaToSecondsDelta(e.x - dragStartMouseX, pixelsPerSecond);
        const double newStart = juce::jmax(0.0, dragStartTimelineStart + secondsDelta);

        editCommands.setClipStart(gestureModelIndex, newStart);

        recomputeLayout();
        repaint();
    }
}

void ClipStripComponent::mouseUp(const juce::MouseEvent&)
{
    if (gestureMode == GestureMode::trimLeft || gestureMode == GestureMode::trimRight)
    {
        thumbnailGenerator.cancelLiveDragPreview();
        showLiveDragThumbnail = false;

        // The filmstrip frames cached for this clip's file were requested at the OLD in/out
        // points; request fresh ones at the new trim range now that the drag has settled.
        requestFilmstripFramesFor(gestureModelIndex);
    }

    // A "move" drag has already committed its position live via setClipStart on every
    // mouseDrag tick (same as trim) - nothing further to commit here. Moving doesn't change
    // duration/in-out, so the clip's filmstrip cache (keyed by file + in-clip timestamp,
    // independent of timeline position) stays valid and needs no refresh.

    gestureMode = GestureMode::none;
    gestureModelIndex = -1;
    dragMoved = false;
    repaint();
}

void ClipStripComponent::mouseMove(const juce::MouseEvent& e)
{
    updateCursorForPosition(e.getPosition());
}

void ClipStripComponent::mouseExit(const juce::MouseEvent&)
{
    setMouseCursor(juce::MouseCursor::NormalCursor);
}

void ClipStripComponent::updateCursorForPosition(juce::Point<int> position)
{
    const int modelIndex = findModelIndexAtX(position.x);
    if (modelIndex < 0)
    {
        setMouseCursor(juce::MouseCursor::NormalCursor);
        return;
    }

    const auto bounds = layout[static_cast<size_t>(modelIndex)];
    const bool nearEdge = (position.x - bounds.getX() <= kEdgeHitZonePx) || (bounds.getRight() - position.x <= kEdgeHitZonePx);
    setMouseCursor(nearEdge ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::DraggingHandCursor);
}

bool ClipStripComponent::keyPressed(const juce::KeyPress& key)
{
    if (selectedModelIndex >= 0
        && (key == juce::KeyPress::deleteKey || key == juce::KeyPress::backspaceKey))
    {
        editCommands.removeClip(selectedModelIndex);
        selectedModelIndex = -1;
        return true;
    }

    return false;
}

} // namespace vidvst
