#include "TimelineEditorComponent.h"

namespace vidvst
{

TimelineEditorComponent::TimelineEditorComponent(ClipTimeline& timelineIn, EditCommands& editCommandsIn,
                                                   VideoEngine& engineIn)
    : timeline(timelineIn), editCommands(editCommandsIn), engine(engineIn),
      videoPreview(engine),
      clipStrip(timeline, editCommands, thumbnailGenerator),
      playheadOverlay(engine)
{
    timeline.getState().addListener(this);

    addAndMakeVisible(videoPreview);

    addAndMakeVisible(doneButton);
    doneButton.onClick = [this]
    {
        if (onDoneButtonClicked)
            onDoneButtonClicked();
    };

    addAndMakeVisible(addClipButton);
    addClipButton.onClick = [this]
    {
        fileChooser = std::make_unique<juce::FileChooser>("Add video clip...", juce::File(),
                                                            "*.mp4;*.mov;*.mkv;*.avi;*.m4v");
        constexpr auto flags = juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles;

        fileChooser->launchAsync(flags, [this](const juce::FileChooser& chooser)
        {
            auto file = chooser.getResult();
            if (file.existsAsFile())
                addClipFromFile(file);
        });
    };

    addAndMakeVisible(zoomOutButton);
    zoomOutButton.onClick = [this] { zoomOut(); };
    addAndMakeVisible(zoomInButton);
    zoomInButton.onClick = [this] { zoomIn(); };

    stripContent.addAndMakeVisible(ruler);
    stripContent.addAndMakeVisible(clipStrip);
    stripContent.addAndMakeVisible(playheadOverlay); // added last - paints on top of ruler+strip
    stripViewport.setViewedComponent(&stripContent, false);
    stripViewport.setScrollBarsShown(false, true);
    addAndMakeVisible(stripViewport);
}

TimelineEditorComponent::~TimelineEditorComponent()
{
    timeline.getState().removeListener(this);
}

void TimelineEditorComponent::addClipFromFile(const juce::File& file)
{
    const auto probeResult = VideoEngine::probe(file);
    if (! probeResult.isValid())
        return; // unreadable/unsupported file - silently ignored for v1; a status label is future work

    editCommands.addClip(file, probeResult.durationSeconds, probeResult.frameRateFps);
}

void TimelineEditorComponent::zoomIn()
{
    pixelsPerSecond = juce::jlimit(kMinPixelsPerSecond, kMaxPixelsPerSecond, pixelsPerSecond * kZoomFactor);
    updateStripLayout();
    clipStrip.refreshFilmstripsForZoom();
}

void TimelineEditorComponent::zoomOut()
{
    pixelsPerSecond = juce::jlimit(kMinPixelsPerSecond, kMaxPixelsPerSecond, pixelsPerSecond / kZoomFactor);
    updateStripLayout();
    clipStrip.refreshFilmstripsForZoom();
}

void TimelineEditorComponent::updateStripLayout()
{
    const int viewportWidth = stripViewport.getMaximumVisibleWidth();
    const int contentWidth = static_cast<int>(timeline.getTotalDuration() * pixelsPerSecond);

    // Always keep at least a full viewport's worth (and at least kTrailingBufferSeconds) of
    // scrollable space past the rightmost clip, so a newly-added clip (which appends right
    // after the current content) never lands right at the scroll limit with no room to see it
    // or drop the next one after it.
    const int trailingBuffer = juce::jmax(viewportWidth, static_cast<int>(kTrailingBufferSeconds * pixelsPerSecond));
    const int width = juce::jmax(viewportWidth, contentWidth + trailingBuffer);

    const int totalHeight = TimeRulerComponent::kHeightPx + kStripHeight;

    stripContent.setSize(width, totalHeight);
    ruler.setBounds(0, 0, width, TimeRulerComponent::kHeightPx);
    clipStrip.setBounds(0, TimeRulerComponent::kHeightPx, width, kStripHeight);
    playheadOverlay.setBounds(0, 0, width, totalHeight);

    ruler.setTimeRange(pixelsPerSecond, timeline.getTotalDuration());
    clipStrip.setPixelsPerSecond(pixelsPerSecond);
    playheadOverlay.setPixelsPerSecond(pixelsPerSecond);
}

void TimelineEditorComponent::resized()
{
    auto bounds = getLocalBounds();
    auto topBar = bounds.removeFromTop(36);
    addClipButton.setBounds(topBar.removeFromLeft(100).reduced(4));
    doneButton.setBounds(topBar.removeFromRight(80).reduced(4));
    zoomInButton.setBounds(topBar.removeFromRight(32).reduced(4));
    zoomOutButton.setBounds(topBar.removeFromRight(32).reduced(4));

    videoPreview.setBounds(bounds.removeFromTop(kVideoPreviewHeight));

    stripViewport.setBounds(bounds);
    updateStripLayout();
}

void TimelineEditorComponent::paint(juce::Graphics& g)
{
    g.fillAll(juce::Colour(0xff2a2a2e));
}

} // namespace vidvst
