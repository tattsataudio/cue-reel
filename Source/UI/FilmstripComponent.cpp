#include "FilmstripComponent.h"
#include "Theme.h"
#include <algorithm>
#include <cmath>
#include <limits>

namespace cuereel
{

FilmstripComponent::FilmstripComponent(ClipTimeline& timelineIn, ThumbnailGenerator& thumbnailGeneratorIn)
    : timeline(timelineIn), thumbnailGenerator(thumbnailGeneratorIn)
{
    thumbnailGenerator.onThumbnailReady = [this](const juce::String& filePath, double timestampSeconds,
                                                   juce::Image image)
    {
        handleThumbnailReady(filePath, timestampSeconds, image);
    };

    rebuildFromModel();
}

FilmstripComponent::~FilmstripComponent()
{
    thumbnailGenerator.onThumbnailReady = nullptr;
}

void FilmstripComponent::rebuildFromModel()
{
    numClips = timeline.getNumClips();

    recomputeLayout();

    for (int i = 0; i < numClips; ++i)
        requestFilmstripFramesFor(i);

    repaint();
}

void FilmstripComponent::setPixelsPerSecond(double pixelsPerSecondIn)
{
    pixelsPerSecond = pixelsPerSecondIn;
    repaint();
}

void FilmstripComponent::refreshFilmstripsForZoom()
{
    for (int i = 0; i < numClips; ++i)
        requestFilmstripFramesFor(i);
    repaint();
}

int FilmstripComponent::filmstripFrameCountFor(int clipWidthPx)
{
    return juce::jlimit(1, kMaxFilmstripFramesPerClip, clipWidthPx / kFilmstripTileWidthPx);
}

std::vector<double> FilmstripComponent::filmstripTimestampsFor(const ClipTimeline::ClipInfo& info, int clipWidthPx) const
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

void FilmstripComponent::requestFilmstripFramesFor(int modelIndex)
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

const juce::Image* FilmstripComponent::findNearestCachedFrame(const juce::String& filePath, double timestampSeconds) const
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

void FilmstripComponent::handleThumbnailReady(const juce::String& filePath, double timestampSeconds, juce::Image image)
{
    auto& cached = frameThumbnails[filePath];

    // A fresher decode superseding an existing nearby entry replaces it rather than piling up
    // near-duplicates as zoom changes request slightly different timestamps over time.
    cached.erase(std::remove_if(cached.begin(), cached.end(), [&](const CachedFrame& f)
    {
        return std::abs(f.timestampSeconds - timestampSeconds) < kFrameReuseToleranceSeconds;
    }), cached.end());

    cached.push_back({ timestampSeconds, image });
    if (static_cast<int>(cached.size()) > kMaxCachedFramesPerFile)
        cached.erase(cached.begin());

    repaint();
}

void FilmstripComponent::recomputeLayout()
{
    std::vector<double> starts(static_cast<size_t>(numClips));
    std::vector<double> durations(static_cast<size_t>(numClips));
    for (int i = 0; i < numClips; ++i)
    {
        const auto info = timeline.getClip(i);
        starts[static_cast<size_t>(i)] = info.timelineStartSeconds;
        durations[static_cast<size_t>(i)] = info.getTrimmedDuration();
    }

    layout = FilmstripLayout::computeAbsoluteClipBounds(starts, durations, pixelsPerSecond, getHeight(), kMinClipWidthPx);
}

void FilmstripComponent::resized()
{
    recomputeLayout();
}

void FilmstripComponent::paint(juce::Graphics& g)
{
    g.fillAll(Theme::panelBackground);

    if (numClips == 0)
    {
        g.setColour(Theme::textMuted);
        g.setFont(Theme::uiFont(13.0f));
        g.drawText("No clips - click \"Add Clip...\" to get started", getLocalBounds(), juce::Justification::centred);
        return;
    }

    // Adaptive vertical grid lines, same interval as TimeRulerComponent above, so the two line
    // up. Drawn first so clip blocks paint on top.
    if (pixelsPerSecond > 0.0)
    {
        const double interval = FilmstripLayout::chooseGridIntervalSeconds(pixelsPerSecond);
        g.setColour(juce::Colours::white.withAlpha(0.05f));
        for (double t = 0.0; t * pixelsPerSecond <= getWidth(); t += interval)
            g.drawVerticalLine(static_cast<int>(std::round(t * pixelsPerSecond)), 0.0f, static_cast<float>(getHeight()));
    }

    for (int modelIndex = 0; modelIndex < numClips; ++modelIndex)
    {
        if (modelIndex >= static_cast<int>(layout.size()))
            break;

        const auto bounds = layout[static_cast<size_t>(modelIndex)];
        const auto info = timeline.getClip(modelIndex);

        g.setColour(Theme::panelBackgroundAlt);
        g.fillRoundedRectangle(bounds.reduced(2).toFloat(), 4.0f);

        // Filmstrip: tile several evenly-spaced decoded frames across the clip's width rather
        // than one stretched thumbnail, so clips are identifiable at a glance. Uses the nearest
        // cached frame to each desired timestamp (not an exact match) so the strip keeps
        // showing something reasonable while fresh frames are still decoding. Styled like a
        // real 35mm film strip: black perforated sprocket-hole bands along the top and bottom,
        // a border around the whole strip, and thin dividers between frames.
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

        // A thin accent-coloured top edge on each clip block, like a track-head indicator, so
        // the strip reads as a deliberate sequence of clips rather than a plain thumbnail row.
        g.setColour(Theme::accentDim);
        g.fillRect(bounds.reduced(2).withHeight(2));

        g.setColour(Theme::textPrimary);
        g.setFont(Theme::uiFont(11.0f));
        g.drawText(juce::File(info.filePath).getFileName(), bounds.reduced(6).removeFromBottom(16),
                   juce::Justification::centredLeft, true);
    }
}

} // namespace cuereel
