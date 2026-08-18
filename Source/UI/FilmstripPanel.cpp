#include "FilmstripPanel.h"
#include "Theme.h"
#include <cmath>

namespace cuereel
{

FilmstripPanel::FilmstripPanel(ClipTimeline& timelineIn, EditCommands& editCommandsIn, VideoEngine& engineIn)
    : timeline(timelineIn), editCommands(editCommandsIn), engine(engineIn),
      clipStrip(timeline, thumbnailGenerator),
      playheadOverlay(engine)
{
    timeline.getState().addListener(this);

    addAndMakeVisible(addClipButton);
    addClipButton.onClick = [this] { showAddClipChooser(); };
    updateAddClipButtonText();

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

    startTimerHz(15);
}

FilmstripPanel::~FilmstripPanel()
{
    stopTimer();
    timeline.getState().removeListener(this);
}

void FilmstripPanel::showAddClipChooser()
{
    fileChooser = std::make_unique<juce::FileChooser>("Select video...", juce::File(),
                                                        "*.mp4;*.mov;*.mkv;*.avi;*.m4v");
    constexpr auto flags = juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles;

    fileChooser->launchAsync(flags, [this](const juce::FileChooser& chooser)
    {
        auto file = chooser.getResult();
        if (file.existsAsFile())
            addClipFromFile(file);
    });
}

void FilmstripPanel::updateAddClipButtonText()
{
    addClipButton.setButtonText(timeline.getNumClips() == 0 ? "Select Video" : "Change Video");
}

void FilmstripPanel::addClipFromFile(const juce::File& file)
{
    const auto probeResult = VideoEngine::probe(file);
    if (! probeResult.isValid())
        return; // unreadable/unsupported file - silently ignored for v1; a status label is future work

    editCommands.addClip(file, probeResult.durationSeconds, probeResult.frameRateFps);
}

void FilmstripPanel::zoomIn()
{
    pixelsPerSecond = juce::jlimit(kMinPixelsPerSecond, kMaxPixelsPerSecond, pixelsPerSecond * kZoomFactor);
    updateStripLayout();
    clipStrip.refreshFilmstripsForZoom();
}

void FilmstripPanel::zoomOut()
{
    pixelsPerSecond = juce::jlimit(kMinPixelsPerSecond, kMaxPixelsPerSecond, pixelsPerSecond / kZoomFactor);
    updateStripLayout();
    clipStrip.refreshFilmstripsForZoom();
}

void FilmstripPanel::updateStripLayout()
{
    const int viewportWidth = stripViewport.getMaximumVisibleWidth();
    const int contentWidth = static_cast<int>(timeline.getTotalDuration() * pixelsPerSecond);

    // Always keep at least a full viewport's worth (and at least kTrailingBufferSeconds) of
    // scrollable space past the rightmost clip, so a newly-added clip (which appends right
    // after the current content) never lands right at the scroll limit with no room to see it.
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

void FilmstripPanel::timerCallback()
{
    if (! isShowing())
        return;

    const double playheadSeconds = engine.getCurrentPlayheadSeconds();
    if (juce::approximatelyEqual(playheadSeconds, lastAutoScrollPlayheadSeconds))
        return; // playhead hasn't moved - don't fight a manual scroll while paused
    lastAutoScrollPlayheadSeconds = playheadSeconds;

    const int playheadX = static_cast<int>(std::round(playheadSeconds * pixelsPerSecond));
    const int viewX = stripViewport.getViewPositionX();
    const int viewWidth = stripViewport.getMaximumVisibleWidth();

    if (playheadX < viewX || playheadX > viewX + viewWidth)
    {
        // Playhead has moved past the currently visible edge - scroll so it's visible again,
        // anchored just past the left edge (small margin) so continued forward playback keeps
        // scrolling smoothly rather than re-triggering every frame.
        const int newViewX = juce::jmax(0, playheadX - kAutoScrollEdgeMarginPx);
        stripViewport.setViewPosition(newViewX, stripViewport.getViewPositionY());
    }
}

void FilmstripPanel::resized()
{
    auto bounds = getLocalBounds();
    auto topBar = bounds.removeFromTop(kTopBarHeightPx);
    addClipButton.setBounds(topBar.removeFromLeft(110).reduced(5));
    zoomInButton.setBounds(topBar.removeFromRight(32).reduced(5));
    zoomOutButton.setBounds(topBar.removeFromRight(32).reduced(5));

    stripViewport.setBounds(bounds);
    updateStripLayout();
}

void FilmstripPanel::paint(juce::Graphics& g)
{
    g.fillAll(Theme::panelBackground);

    auto topBar = getLocalBounds().removeFromTop(kTopBarHeightPx);
    g.setColour(Theme::panelBackgroundAlt);
    g.fillRect(topBar);
    g.setColour(Theme::strokeSubtle);
    g.drawLine(0.0f, static_cast<float>(topBar.getBottom()) - 0.5f, static_cast<float>(topBar.getWidth()),
               static_cast<float>(topBar.getBottom()) - 0.5f);
}

} // namespace cuereel
