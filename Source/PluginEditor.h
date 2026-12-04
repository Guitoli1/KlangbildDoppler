#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "VintageUI.h"
#include "RackStyle.h"

class DopplerAudioProcessorEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit DopplerAudioProcessorEditor (DopplerAudioProcessor&);
    ~DopplerAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;

    // Stereobild: Original und Kopien nach Panorama (waagerecht) und Verzögerung (senkrecht), mit Spur der Schwankung
    struct StereoView : public juce::Component
    {
        int voices = 1;
        float origPan = 0;
        std::array<float, 3> pan {}, delay {}, cents {};
        std::array<std::array<juce::Point<float>, 48>, 3> trail {};
        int head = 0;
        void push();
        void paint (juce::Graphics&) override;
    };

    struct Knob { juce::Slider slider; juce::String name; std::unique_ptr<SliderAttachment> attachment; bool big = false; };

    Knob& addKnob (const juce::String& paramID, const juce::String& name, bool big, const juce::String& steps = {});
    void setupSwitch (juce::ToggleButton& b, const juce::String& paramID, const juce::String& onText, const juce::String& offText, juce::Colour lamp);
    void timerCallback() override;
    void renderPanel();

    DopplerAudioProcessor& proc;
    RackLookAndFeel lnf;

    std::vector<std::unique_ptr<Knob>> knobs;
    juce::ToggleButton sideSwitch, onSwitch;
    StereoView view;
    std::vector<std::unique_ptr<ButtonAttachment>> buttonAttachments;
    juce::ComboBox presetBox;

    static constexpr int rackW = 1280, rackH = 540;
    juce::Rectangle<int> nameplate, viewBezel, tagArea;
    std::array<juce::Rectangle<int>, 6> sections;
    std::array<juce::Rectangle<int>, 2> switchLabels;
    juce::Image panelImage;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DopplerAudioProcessorEditor)
};
