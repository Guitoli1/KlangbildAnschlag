#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "VintageUI.h"
#include "RackStyle.h"

class AnschlagAudioProcessorEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit AnschlagAudioProcessorEditor (AnschlagAudioProcessor&);
    ~AnschlagAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;

    // Verlauf: Eingangspegel (grau) und Verstärkungsänderung (bernstein = lauter, blau = leiser) der letzten Sekunden
    struct HistoryView : public juce::Component
    {
        static constexpr int len = 150;
        std::array<float, len> level {}, gMax {}, gMin {};
        HistoryView() { level.fill (-90.0f); }
        int head = 0;
        void push (float lev, float gx, float gn) { head = (head + 1) % len; level[(size_t) head] = lev; gMax[(size_t) head] = gx; gMin[(size_t) head] = gn; }
        void paint (juce::Graphics&) override;
    };

    struct Knob { juce::Slider slider; juce::String name; std::unique_ptr<SliderAttachment> attachment; bool big = false; };

    Knob& addKnob (const juce::String& paramID, const juce::String& name, bool big, const juce::String& steps = {});
    void setupSwitch (juce::ToggleButton& b, const juce::String& paramID, const juce::String& onText, const juce::String& offText, juce::Colour lamp);
    void timerCallback() override;
    void renderPanel();

    AnschlagAudioProcessor& proc;
    RackLookAndFeel lnf;

    std::vector<std::unique_ptr<Knob>> knobs;
    juce::ToggleButton limitSwitch, onSwitch;
    HistoryView view;
    std::vector<std::unique_ptr<ButtonAttachment>> buttonAttachments;
    juce::ComboBox presetBox;

    static constexpr int rackW = 1280, rackH = 540;
    juce::Rectangle<int> nameplate, viewBezel, tagArea;
    std::array<juce::Rectangle<int>, 6> sections;
    std::array<juce::Rectangle<int>, 2> switchLabels;
    juce::Image panelImage;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AnschlagAudioProcessorEditor)
};
