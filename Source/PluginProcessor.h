#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "DopplerDsp.h"

class DopplerAudioProcessor : public juce::AudioProcessor
{
public:
    DopplerAudioProcessor();
    ~DopplerAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override  { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.2; }

    struct Preset { const char* name; std::vector<std::pair<const char*, float>> values; };
    static const std::vector<Preset>& presets();
    int getNumPrograms() override { return (int) presets().size(); }
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;
    // Anzeige: aktuelle Verzögerung (ms) und Panorama (−1…1) je Kopie, Panorama des Originals
    std::array<std::atomic<float>, 3> voiceDelay {}, voicePan {}, voiceCents {};
    std::atomic<int> numVoices { 1 };
    std::atomic<float> originalPan { 0 }, vuOut { 0 }, peakOut { 0 };

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    doppler::DelayLine line;
    std::array<doppler::Voice, 3> voices;
    juce::SmoothedValue<float> smOffset, smCopy, smOut, smOn, smWidth;
    float vuState = 0, vuCoef = 0.001f;
    int currentProgram = 0;
    double sr = 48000.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DopplerAudioProcessor)
};
