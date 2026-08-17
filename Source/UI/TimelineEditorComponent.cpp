#include "TimelineEditorComponent.h"

namespace vidvst
{

class TimelineEditorComponent::ClipRow final : public juce::Component
{
public:
    ClipRow(TimelineEditorComponent& ownerIn, int indexIn) : owner(ownerIn), index(indexIn)
    {
        const auto info = owner.timeline.getClip(index);

        nameLabel.setText(juce::File(info.filePath).getFileName(), juce::dontSendNotification);
        nameLabel.setColour(juce::Label::textColourId, juce::Colours::white);
        addAndMakeVisible(nameLabel);

        inSlider.setRange(0.0, juce::jmax(0.01, info.sourceDurationSeconds), 0.01);
        inSlider.setValue(info.inPointSeconds, juce::dontSendNotification);
        inSlider.setSliderStyle(juce::Slider::LinearHorizontal);
        inSlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 60, 20);
        inSlider.onValueChange = [this] { applyTrim(); };
        addAndMakeVisible(inSlider);

        outSlider.setRange(0.0, juce::jmax(0.01, info.sourceDurationSeconds), 0.01);
        outSlider.setValue(info.outPointSeconds, juce::dontSendNotification);
        outSlider.setSliderStyle(juce::Slider::LinearHorizontal);
        outSlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 60, 20);
        outSlider.onValueChange = [this] { applyTrim(); };
        addAndMakeVisible(outSlider);

        upButton.onClick = [this] { owner.editCommands.moveClip(index, juce::jmax(0, index - 1)); };
        addAndMakeVisible(upButton);

        downButton.onClick = [this]
        {
            owner.editCommands.moveClip(index, juce::jmin(owner.timeline.getNumClips() - 1, index + 1));
        };
        addAndMakeVisible(downButton);

        removeButton.onClick = [this] { owner.editCommands.removeClip(index); };
        addAndMakeVisible(removeButton);
    }

    void resized() override
    {
        auto bounds = getLocalBounds().reduced(4);
        auto controls = bounds.removeFromRight(96);
        upButton.setBounds(controls.removeFromLeft(30));
        downButton.setBounds(controls.removeFromLeft(30));
        removeButton.setBounds(controls.removeFromLeft(30));

        nameLabel.setBounds(bounds.removeFromTop(20));
        inSlider.setBounds(bounds.removeFromTop(20));
        outSlider.setBounds(bounds.removeFromTop(20));
    }

    void paint(juce::Graphics& g) override
    {
        g.setColour(juce::Colours::darkgrey.withAlpha(0.4f));
        g.fillRoundedRectangle(getLocalBounds().toFloat().reduced(2.0f), 4.0f);
    }

private:
    void applyTrim()
    {
        owner.editCommands.setTrimPoints(index, inSlider.getValue(), outSlider.getValue());
    }

    TimelineEditorComponent& owner;
    int index;

    juce::Label nameLabel;
    juce::Slider inSlider, outSlider;
    juce::TextButton upButton { juce::CharPointer_UTF8("\xe2\x96\xb2") };   // ▲
    juce::TextButton downButton { juce::CharPointer_UTF8("\xe2\x96\xbc") }; // ▼
    juce::TextButton removeButton { juce::CharPointer_UTF8("\xc3\x97") };  // ×
};

TimelineEditorComponent::TimelineEditorComponent(ClipTimeline& timelineIn, EditCommands& editCommandsIn,
                                                   VideoEngine& engineIn)
    : timeline(timelineIn), editCommands(editCommandsIn), engine(engineIn)
{
    timeline.getState().addListener(this);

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

    rowsViewport.setViewedComponent(&rowsContainer, false);
    addAndMakeVisible(rowsViewport);

    rebuildRows();
}

TimelineEditorComponent::~TimelineEditorComponent()
{
    timeline.getState().removeListener(this);
}

void TimelineEditorComponent::addClipFromFile(const juce::File& file)
{
    const double duration = VideoEngine::probeDurationSeconds(file);
    if (duration <= 0.0)
        return; // unreadable/unsupported file - silently ignored for v1; a status label is future work

    editCommands.addClip(file, duration);
}

void TimelineEditorComponent::rebuildRows()
{
    rows.clear();

    const int numClips = timeline.getNumClips();
    constexpr int rowHeight = 76;

    for (int i = 0; i < numClips; ++i)
    {
        auto* row = rows.add(new ClipRow(*this, i));
        rowsContainer.addAndMakeVisible(row);
        row->setBounds(0, i * rowHeight, rowsViewport.getWidth() - 8, rowHeight - 4);
    }

    rowsContainer.setSize(rowsViewport.getWidth(), juce::jmax(rowHeight, numClips * rowHeight));
    repaint();
}

void TimelineEditorComponent::resized()
{
    auto bounds = getLocalBounds();
    auto topBar = bounds.removeFromTop(36);
    addClipButton.setBounds(topBar.removeFromLeft(100).reduced(4));
    doneButton.setBounds(topBar.removeFromRight(80).reduced(4));

    rowsViewport.setBounds(bounds);
    rebuildRows();
}

void TimelineEditorComponent::paint(juce::Graphics& g)
{
    g.fillAll(juce::Colour(0xff2a2a2e));

    if (timeline.getNumClips() == 0)
    {
        g.setColour(juce::Colours::grey);
        g.drawText("No clips - click \"Add Clip...\" to get started",
                   getLocalBounds().withTrimmedTop(40), juce::Justification::centredTop);
    }
}

} // namespace vidvst
