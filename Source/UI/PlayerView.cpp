#include "PlayerView.h"

namespace vidvst
{

PlayerView::PlayerView(VideoEngine& engineIn) : videoFrame(engineIn)
{
    addAndMakeVisible(videoFrame);
    addAndMakeVisible(transportOverlay);
    addAndMakeVisible(editButton);

    transportOverlay.getTimelineSeconds = [&engineIn]
    {
        return engineIn.getCurrentVideoFrame().presentationTimeSeconds;
    };

    editButton.onClick = [this]
    {
        if (onEditButtonClicked)
            onEditButtonClicked();
    };
}

void PlayerView::resized()
{
    auto bounds = getLocalBounds();
    videoFrame.setBounds(bounds);

    editButton.setBounds(bounds.removeFromTop(32).removeFromRight(80).reduced(4));
    transportOverlay.setBounds(getLocalBounds().removeFromBottom(28).removeFromLeft(100).reduced(4));
}

} // namespace vidvst
