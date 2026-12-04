#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "ScaledEditor.h"

namespace
{
using APF = juce::AudioParameterFloat;
using Attr = juce::AudioParameterFloatAttributes;
juce::String u8 (const char* s) { return juce::String (juce::CharPointer_UTF8 (s)); }
Attr withText (std::function<juce::String (float)> f)
{
    return Attr().withStringFromValueFunction ([f] (float v, int) { return f (v); })
                 .withValueFromStringFunction ([] (const juce::String& s) { return s.getFloatValue(); });
}
Attr db() { return withText ([] (float v) { return (v > 0 ? "+" : "") + juce::String (v, 1) + " dB"; }); }
Attr pc() { return withText ([] (float v) { return (v > 0 ? "+" : "") + juce::String (juce::roundToInt (v)) + " %"; }); }
Attr pcu() { return withText ([] (float v) { return juce::String (juce::roundToInt (v)) + " %"; }); }
}

juce::AudioProcessorValueTreeState::ParameterLayout AnschlagAudioProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    l.add (std::make_unique<APF> (juce::ParameterID { "attack", 1 }, "Anschlag", juce::NormalisableRange<float> (-100.0f, 100.0f, 0.1f), 0.0f, pc()));
    l.add (std::make_unique<APF> (juce::ParameterID { "sustain", 1 }, "Ausklang", juce::NormalisableRange<float> (-100.0f, 100.0f, 0.1f), 0.0f, pc()));
    l.add (std::make_unique<APF> (juce::ParameterID { "time", 1 }, "Zeit", juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 50.0f, pcu()));
    l.add (std::make_unique<APF> (juce::ParameterID { "mix", 1 }, "Mix", juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 100.0f, pcu()));
    l.add (std::make_unique<APF> (juce::ParameterID { "out", 1 }, "Ausgang", juce::NormalisableRange<float> (-12.0f, 12.0f, 0.1f), 0.0f, db()));
    l.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "limit", 1 }, "Begrenzer", true));
    l.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "on", 1 }, "Anschlag an", true));
    return l;
}

const std::vector<AnschlagAudioProcessor::Preset>& AnschlagAudioProcessor::presets()
{
    auto P = [] (const char* n, float a, float s, float t, float m, float o)
    {
        return Preset { n, { { "attack", a }, { "sustain", s }, { "time", t }, { "mix", m }, { "out", o }, { "limit", 1.0f } } };
    };
    static const std::vector<Preset> p = {
        P ("Standard",                                       0,   0,   50, 100, 0),
        P ("Snare \xe2\x80\x93 knackiger",                   60,  -10, 40, 100, -1),
        P ("Kick \xe2\x80\x93 mehr Punch",                   50,  -25, 55, 100, -1),
        P ("Drums \xe2\x80\x93 trockener",                   10,  -60, 50, 100, 0),
        P ("Drums \xe2\x80\x93 mehr Raum",                   0,   55,  60, 100, -1.5f),
        P ("Overheads \xe2\x80\x93 Becken entsch\xc3\xa4rfen", -35, 0, 35, 100, 0.5f),
        P ("Akustikgitarre \xe2\x80\x93 Anschlag vorn",      35,  0,   35, 100, -0.5f),
        P ("Bass \xe2\x80\x93 weicher, runder",              -40, 15,  60, 100, 0.5f),
        P ("Parallel \xe2\x80\x93 Punch dazu",               80,  -30, 45, 50,  -1),
    };
    return p;
}

void AnschlagAudioProcessor::setCurrentProgram (int index)
{
    if (! juce::isPositiveAndBelow (index, (int) presets().size()))
        return;
    currentProgram = index;
    for (auto& [id, value] : presets()[(size_t) index].values)
        if (auto* param = apvts.getParameter (id))
            param->setValueNotifyingHost (param->convertTo0to1 (value));
}

const juce::String AnschlagAudioProcessor::getProgramName (int index)
{
    return juce::isPositiveAndBelow (index, (int) presets().size()) ? u8 (presets()[(size_t) index].name) : juce::String();
}

AnschlagAudioProcessor::AnschlagAudioProcessor()
    : AudioProcessor (BusesProperties().withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "KlangbildAnschlag", createLayout())
{
}

bool AnschlagAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet(), out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return in == out || (in == juce::AudioChannelSet::mono() && out == juce::AudioChannelSet::stereo());
}

void AnschlagAudioProcessor::prepareToPlay (double sampleRate, int)
{
    sr = sampleRate;
    fastA.v = slowA.v = fastS.v = slowS.v = 0;
    gainSm = 0;
    gainCoef = 1.0 - std::exp (-1.0 / (0.0007 * sr));
    lastTime = -1;
    for (auto* s : { &smMix, &smOut, &smOn }) s->reset (sr, 0.03);
    smMix.setCurrentAndTargetValue (apvts.getRawParameterValue ("mix")->load() * 0.01f);
    smOut.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (apvts.getRawParameterValue ("out")->load()));
    smOn.setCurrentAndTargetValue (apvts.getRawParameterValue ("on")->load() > 0.5f ? 1.0f : 0.0f);
    vuCoef = (float) (1.0 - std::exp (-1.0 / (0.01 * sr)));
    vuState = 0;
}

void AnschlagAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    const int inCh = getTotalNumInputChannels(), outCh = juce::jmin (2, getTotalNumOutputChannels());
    if (n == 0 || outCh == 0) return;
    if (inCh == 1 && outCh == 2) buffer.copyFrom (1, 0, buffer, 0, 0, n);

    // Zeit: kurz (0,5×) … lang (2×) – verschiebt alle Hüllkurven gemeinsam
    const float timeP = apvts.getRawParameterValue ("time")->load();
    if (! juce::exactlyEqual (timeP, lastTime))
    {
        const double t = 0.5 * std::pow (4.0, timeP * 0.01);
        fastA.set (sr, 0.3 * t, 40.0 * t);   // folgt dem Anschlag sofort
        slowA.set (sr, 14.0 * t, 40.0 * t);  // hinkt hinterher → Differenz = Anschlag
        fastS.set (sr, 1.0, 45.0 * t);       // fällt schnell
        slowS.set (sr, 1.0, 320.0 * t);      // hält länger → Differenz = Ausklang
        lastTime = timeP;
    }
    const double atk = apvts.getRawParameterValue ("attack")->load() * 0.01;
    const double sus = apvts.getRawParameterValue ("sustain")->load() * 0.01;
    const bool limit = apvts.getRawParameterValue ("limit")->load() > 0.5f;
    smMix.setTargetValue (apvts.getRawParameterValue ("mix")->load() * 0.01f);
    smOut.setTargetValue (juce::Decibels::decibelsToGain (apvts.getRawParameterValue ("out")->load()));
    smOn.setTargetValue (apvts.getRawParameterValue ("on")->load() > 0.5f ? 1.0f : 0.0f);

    float* c[2] = { buffer.getWritePointer (0), outCh > 1 ? buffer.getWritePointer (1) : nullptr };
    float pk = 0, inPk = 0, gMax = -100, gMin = 100;
    auto toDb = [] (double v) { return 20.0 * std::log10 (v + 1e-7); };
    for (int i = 0; i < n; ++i)
    {
        const float xl = c[0][i], xr = c[1] != nullptr ? c[1][i] : xl;
        const double det = juce::jmax (std::abs (xl), std::abs (xr));
        inPk = juce::jmax (inPk, (float) det);
        const double aDiff = juce::jmax (0.0, toDb (fastA.process (det)) - toDb (slowA.process (det)));
        const double sDiff = juce::jmax (0.0, toDb (slowS.process (det)) - toDb (fastS.process (det)));
        // Stille nicht hochziehen: Ausklang wirkt nur oberhalb von −60 dBFS
        const double gate = juce::jlimit (0.0, 1.0, (toDb (slowS.v) + 60.0) / 12.0);
        const double target = juce::jlimit (-24.0, 15.0, atk * aDiff * 1.1 + sus * juce::jmin (24.0, sDiff) * 0.7 * gate);
        gainSm += (target - gainSm) * gainCoef;
        gMax = juce::jmax (gMax, (float) gainSm); gMin = juce::jmin (gMin, (float) gainSm);
        const float g = juce::Decibels::decibelsToGain ((float) gainSm);
        const float mix = smMix.getNextValue(), og = smOut.getNextValue(), on = smOn.getNextValue();
        for (int k = 0; k < outCh; ++k)
        {
            if (c[k] == nullptr) continue;
            const float x = c[k][i];
            float y = (x + (x * g - x) * mix) * og;
            if (limit)
            {
                // weicher Begrenzer ab −1 dBFS
                const float th = 0.891f, a = std::abs (y);
                if (a > th) y = std::copysign (th + (1.0f - th) * std::tanh ((a - th) / (1.0f - th)), y);
            }
            const float out = x + (y - x) * on;
            c[k][i] = out;
            pk = juce::jmax (pk, std::abs (out));
            if (k == 0) vuState += (std::abs (out) - vuState) * vuCoef;
        }
    }
    inPeakDb.store (juce::Decibels::gainToDecibels (inPk, -90.0f));
    gainMaxDb.store (gMax); gainMinDb.store (gMin);
    vuOut.store (vuState);
    peakOut.store (juce::jmax (pk, peakOut.load()));
}

void AnschlagAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("program", currentProgram, nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void AnschlagAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    auto xml = getXmlFromBinary (data, sizeInBytes);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType()))
        return;
    auto tree = juce::ValueTree::fromXml (*xml);
    currentProgram = juce::jlimit (0, getNumPrograms() - 1, (int) tree.getProperty ("program", 0));
    apvts.replaceState (tree);
    for (auto* p : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
            rp->setValueNotifyingHost (rp->convertTo0to1 (rp->convertFrom0to1 (rp->getValue())));
}

juce::AudioProcessorEditor* AnschlagAudioProcessor::createEditor() { return new kb::ScaledEditor (*this, new AnschlagAudioProcessorEditor (*this)); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new AnschlagAudioProcessor(); }
