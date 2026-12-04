#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "OTTControls.h"
#include <array>
#include <memory>

class OpenOTTAudioProcessorEditor : public juce::AudioProcessorEditor,
                                    private juce::Timer
{
public:
    explicit OpenOTTAudioProcessorEditor (OpenOTTAudioProcessor&);
    ~OpenOTTAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;

private:
    void timerCallback() override;
    void setUIScale (float newScale, bool persistPref = false);
    void showZoomMenu();
    void showOptionsMenu();
    void updateScaleOverlayText();

    OpenOTTAudioProcessor& audioProcessor;

    juce::Image bgImage;
    juce::Image knobBaseImage;
    juce::Image knobRingImage;
    juce::Typeface::Ptr robotoTypeface;

    float uiScale = 1.0f;

    // Main knobs: 0=Depth, 1=Time, 2=InGain, 3=OutGain, 4=Upwd, 5=Dnwd
    std::array<std::unique_ptr<ott::OTTMainKnob>, 6> mainKnobs;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>, 6> mainKnobAttachments;
    std::array<std::unique_ptr<ott::OTTValueReadout>, 6> mainValueReadouts;

    // Band Gain screen knobs (0=Low, 1=Mid, 2=High)
    std::array<std::unique_ptr<ott::OTTScreenKnob>, 3> bandGainKnobs;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>, 3> bandGainAttachments;

    // Band VU meters & left dB delta labels (0=Low, 1=Mid, 2=High)
    std::array<std::unique_ptr<ott::OTTVUMeter>, 3> bandMeters;
    std::array<std::unique_ptr<juce::Label>, 3> bandGainDeltaLabels;

    // Banner & header hotspots
    juce::Label bannerLabel;
    int bannerResetTicks = 0;
    bool bannerShowUrl = false;

    ott::OTTResizeHandle resizeHandle;
    bool isResizingOverlayActive = false;
    juce::Point<int> resizeDragStartScreen;
    int resizeDragStartWidth = 620;
    juce::String resizeOverlayText;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (OpenOTTAudioProcessorEditor)
};
