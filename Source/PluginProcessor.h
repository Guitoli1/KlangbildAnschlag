#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

class AnschlagAudioProcessor : public juce::AudioProcessor
{
public:
    AnschlagAudioProcessor();
    ~AnschlagAudioProcessor() override = default;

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
    double getTailLengthSeconds() const override { return 0.0; }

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
    // Anzeige: Eingangsspitze und Verstärkungsänderung des letzten Blocks (dB)
    std::atomic<float> inPeakDb { -90 }, gainMaxDb { 0 }, gainMinDb { 0 }, vuOut { 0 }, peakOut { 0 };

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    struct Env { double v = 0, a = 0, r = 0; void set (double sr, double attMs, double relMs) { a = 1.0 - std::exp (-1.0 / (attMs * 0.001 * sr)); r = 1.0 - std::exp (-1.0 / (relMs * 0.001 * sr)); }
                 inline double process (double x) { v += (x - v) * (x > v ? a : r); return v; } };
    Env fastA, slowA, fastS, slowS;
    double gainSm = 0, gainCoef = 0;
    float lastTime = -1;
    juce::SmoothedValue<float> smMix, smOut, smOn;
    float vuState = 0, vuCoef = 0.001f;
    int currentProgram = 0;
    double sr = 48000.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AnschlagAudioProcessor)
};
