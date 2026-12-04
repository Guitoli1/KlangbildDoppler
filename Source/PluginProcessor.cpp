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
Attr ms() { return withText ([] (float v) { return juce::String (v, 1) + " ms"; }); }
Attr pc() { return withText ([] (float v) { return juce::String (juce::roundToInt (v)) + " %"; }); }
Attr cents() { return withText ([] (float v) { return juce::String (v, 1) + " Cent"; }); }
Attr hz() { return withText ([] (float v) { return v >= 1000.0f ? juce::String (v / 1000.0f, 1) + " kHz" : juce::String (juce::roundToInt (v)) + " Hz"; }); }

constexpr double windowMs = 30.0;    // Fenster des Pitchshifters
constexpr double maxDelayMs = 160.0;
}

juce::AudioProcessorValueTreeState::ParameterLayout DopplerAudioProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    l.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "mode", 1 }, "Modus",
        juce::StringArray { "ADT (Band)", "Doppelspur", "Gruppe" }, 0));
    l.add (std::make_unique<juce::AudioParameterInt> (juce::ParameterID { "voices", 1 }, "Kopien", 1, 3, 1));
    l.add (std::make_unique<APF> (juce::ParameterID { "offset", 1 }, "Versatz", juce::NormalisableRange<float> (5.0f, 80.0f, 0.1f, 0.6f), 24.0f, ms()));
    l.add (std::make_unique<APF> (juce::ParameterID { "variation", 1 }, "Schwankung", juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 45.0f, pc()));
    l.add (std::make_unique<APF> (juce::ParameterID { "detune", 1 }, "Verstimmung", juce::NormalisableRange<float> (0.0f, 25.0f, 0.1f), 6.0f, cents()));
    l.add (std::make_unique<APF> (juce::ParameterID { "width", 1 }, "Breite", juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 80.0f, pc()));
    l.add (std::make_unique<APF> (juce::ParameterID { "tone", 1 }, "Ton der Kopien", juce::NormalisableRange<float> (2000.0f, 20000.0f, 1.0f, 0.4f), 12000.0f, hz()));
    l.add (std::make_unique<APF> (juce::ParameterID { "copy", 1 }, "Kopien-Pegel", juce::NormalisableRange<float> (-24.0f, 3.0f, 0.1f), -3.0f, db()));
    l.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "side", 1 }, "Original seitlich", false));
    l.add (std::make_unique<APF> (juce::ParameterID { "out", 1 }, "Ausgang", juce::NormalisableRange<float> (-12.0f, 12.0f, 0.1f), 0.0f, db()));
    l.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "on", 1 }, "Doppler an", true));
    return l;
}

const std::vector<DopplerAudioProcessor::Preset>& DopplerAudioProcessor::presets()
{
    //                       mode voices offset variation detune width tone copy side out
    auto P = [] (const char* n, int m, int v, float o, float va, float de, float w, float t, float c, bool s, float out)
    {
        return Preset { n, { { "mode", (float) m }, { "voices", (float) v }, { "offset", o }, { "variation", va }, { "detune", de },
                             { "width", w }, { "tone", t }, { "copy", c }, { "side", s ? 1.0f : 0.0f }, { "out", out } } };
    };
    static const std::vector<Preset> p = {
        P ("Standard",                                      0, 1, 24, 45, 6,  80,  12000, -3, false, 0),
        P ("ADT \xe2\x80\x93 Gesang der 60er",              0, 1, 22, 55, 4,  100, 9000,  -2, false, -1),
        P ("Doppelspur \xe2\x80\x93 Rhythmusgitarre",       1, 1, 18, 60, 7,  100, 14000, 0,  true,  -1),
        P ("Doppelspur \xe2\x80\x93 Gesang breit",          1, 2, 20, 50, 6,  85,  12000, -4, false, -1.5f),
        P ("Gruppe \xe2\x80\x93 Chor aus einer Stimme",     2, 3, 30, 70, 14, 90,  10000, -3, false, -2.5f),
        P ("Nur Breite (Haas)",                             0, 1, 12, 0,  0,  100, 20000, -2, true,  -1),
        P ("Solo-Gitarre \xe2\x80\x93 dick",                1, 2, 26, 40, 9,  70,  12000, -5, false, -1.5f),
        P ("Leicht \xe2\x80\x93 kaum h\xc3\xb6rbar",        0, 1, 28, 35, 3,  60,  10000, -10, false, 0),
        P ("Background-Chor",                               2, 3, 38, 80, 18, 100, 8000,  -1, false, -3),
    };
    return p;
}

void DopplerAudioProcessor::setCurrentProgram (int index)
{
    if (! juce::isPositiveAndBelow (index, (int) presets().size()))
        return;
    currentProgram = index;
    for (auto& [id, value] : presets()[(size_t) index].values)
        if (auto* param = apvts.getParameter (id))
            param->setValueNotifyingHost (param->convertTo0to1 (value));
}

const juce::String DopplerAudioProcessor::getProgramName (int index)
{
    return juce::isPositiveAndBelow (index, (int) presets().size()) ? u8 (presets()[(size_t) index].name) : juce::String();
}

DopplerAudioProcessor::DopplerAudioProcessor()
    : AudioProcessor (BusesProperties().withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "KlangbildDoppler", createLayout())
{
    for (int v = 0; v < 3; ++v) voices[(size_t) v].seed (v + 1);
}

bool DopplerAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet(), out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo()
        && (in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo());
}

void DopplerAudioProcessor::prepareToPlay (double sampleRate, int)
{
    sr = sampleRate;
    line.prepare ((int) ((maxDelayMs + windowMs + 40.0) * 0.001 * sr));
    for (int v = 0; v < 3; ++v) { voices[(size_t) v] = doppler::Voice(); voices[(size_t) v].seed (v + 1); }
    smOffset.reset (sr, 0.25); smCopy.reset (sr, 0.03); smOut.reset (sr, 0.03); smOn.reset (sr, 0.02); smWidth.reset (sr, 0.05);
    smOffset.setCurrentAndTargetValue (apvts.getRawParameterValue ("offset")->load());
    smCopy.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (apvts.getRawParameterValue ("copy")->load()));
    smOut.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (apvts.getRawParameterValue ("out")->load()));
    smOn.setCurrentAndTargetValue (apvts.getRawParameterValue ("on")->load() > 0.5f ? 1.0f : 0.0f);
    smWidth.setCurrentAndTargetValue (apvts.getRawParameterValue ("width")->load() * 0.01f);
    vuCoef = (float) (1.0 - std::exp (-1.0 / (0.01 * sr)));
    vuState = 0;
}

void DopplerAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    if (n == 0 || buffer.getNumChannels() < 2) return;
    const bool mono = getTotalNumInputChannels() == 1;
    float* L = buffer.getWritePointer (0);
    float* R = buffer.getWritePointer (1);

    const int mode = (int) apvts.getRawParameterValue ("mode")->load();
    const int nv = juce::jlimit (1, 3, (int) apvts.getRawParameterValue ("voices")->load());
    const double var = apvts.getRawParameterValue ("variation")->load() * 0.01;
    const double det = apvts.getRawParameterValue ("detune")->load();
    const bool side = apvts.getRawParameterValue ("side")->load() > 0.5f;
    const float toneA = (float) (1.0 - std::exp (-juce::MathConstants<double>::twoPi * apvts.getRawParameterValue ("tone")->load() / sr));
    smOffset.setTargetValue (apvts.getRawParameterValue ("offset")->load());
    smCopy.setTargetValue (juce::Decibels::decibelsToGain (apvts.getRawParameterValue ("copy")->load()));
    smOut.setTargetValue (juce::Decibels::decibelsToGain (apvts.getRawParameterValue ("out")->load()));
    smOn.setTargetValue (apvts.getRawParameterValue ("on")->load() > 0.5f ? 1.0f : 0.0f);
    smWidth.setTargetValue (apvts.getRawParameterValue ("width")->load() * 0.01f);

    // Zeitfaktoren und Tonhöhen-Richtung je Kopie und Modus
    static constexpr double timeF[3][3] = { { 1.0, 1.35, 0.7 }, { 1.0, 1.4, 0.75 }, { 1.0, 1.6, 2.2 } };
    static constexpr double centF[3] = { 1.0, -1.0, 0.5 };
    const double win = windowMs * 0.001 * sr;
    std::array<double, 3> shownD {}, shownC {};

    float pk = 0;
    for (int i = 0; i < n; ++i)
    {
        const float dl = L[i], dr = mono ? dl : R[i];
        const float m = 0.5f * (dl + dr);
        line.push (m);
        const double offMs = smOffset.getNextValue();
        const float cg = smCopy.getNextValue(), og = smOut.getNextValue(), on = smOn.getNextValue(), w = smWidth.getNextValue();

        // Panorama: Kopien verteilt, Original mittig oder gegenüber
        std::array<float, 3> pans {};
        if (nv == 1) pans = { w, 0, 0 };
        else if (nv == 2) pans = { -w, w, 0 };
        else pans = { -w, w, 0.35f * w };
        float origPan = 0.0f;
        if (side) { origPan = -w; if (nv == 1) pans[0] = w; }
        if (nv == 1 && ! side) pans[0] = w * 0.6f;   // eine Kopie ohne seitliches Original: leicht versetzt

        float outL = 0, outR = 0;
        for (int v = 0; v < nv; ++v)
        {
            auto& vo = voices[(size_t) v];
            double modMs = 0, cents = det * centF[v], lev = 0;
            if (mode == 0)          // ADT: Bandlauf mit gleichmäßiger Schwankung
            {
                vo.lfo += (0.55 + 0.23 * v) / sr;
                if (vo.lfo >= 1.0) vo.lfo -= 1.0;
                modMs = var * (1.6 * std::sin (juce::MathConstants<double>::twoPi * vo.lfo) + 1.2 * vo.timing.next (sr, 0.9));
            }
            else if (mode == 1)     // Doppelspur: menschliches Timing, kleine Tonhöhen- und Pegelunterschiede
            {
                modMs = var * 11.0 * vo.timing.next (sr, 0.8);
                cents += det * 0.5 * vo.pitchW.next (sr, 1.3);
                lev = var * 1.2 * vo.level.next (sr, 1.1);
            }
            else                    // Gruppe: mehrere Sänger, größere Streuung
            {
                modMs = var * 18.0 * vo.timing.next (sr, 1.1);
                cents += det * 0.6 * vo.pitchW.next (sr, 1.5);
                lev = var * 1.8 * vo.level.next (sr, 1.3);
            }
            const double dMs = juce::jlimit (1.0, maxDelayMs, offMs * timeF[mode][v] + modMs);
            const double d = dMs * 0.001 * sr;

            float y;
            if (std::abs (cents) < 0.05)
                y = line.read (d);
            else
            {
                // Zwei-Abgriff-Pitchshifter: Verzögerung läuft mit (1 − Verhältnis) mit, Abgriffe um ein halbes Fenster versetzt
                const double ratio = std::pow (2.0, cents / 1200.0);
                vo.phase += (1.0 - ratio) / win;
                vo.phase -= std::floor (vo.phase);
                const double p2 = vo.phase + 0.5 - std::floor (vo.phase + 0.5);
                const double base = juce::jmax (1.0, d - 0.5 * win);
                const float g1 = (float) std::sin (juce::MathConstants<double>::pi * vo.phase);
                const float g2 = (float) std::sin (juce::MathConstants<double>::pi * p2);
                y = (line.read (base + vo.phase * win) * g1 * g1 + line.read (base + p2 * win) * g2 * g2);
            }
            vo.lp += toneA * (y - vo.lp);
            y = vo.lp * cg * juce::Decibels::decibelsToGain ((float) lev);
            const float a = (pans[(size_t) v] + 1.0f) * juce::MathConstants<float>::pi * 0.25f;
            outL += y * std::cos (a);
            outR += y * std::sin (a);
            if (i == n - 1) { shownD[(size_t) v] = dMs; shownC[(size_t) v] = cents; }
        }

        float oL = dl, oR = dr;
        if (side)
        {
            // Original wandert zur Seite (gleiche Lautheit)
            const float a = (origPan + 1.0f) * juce::MathConstants<float>::pi * 0.25f;
            oL = m * std::cos (a) * 1.4142f;
            oR = m * std::sin (a) * 1.4142f;
            oL = dl + (oL - dl) * on; oR = dr + (oR - dr) * on;
        }
        L[i] = (oL + outL * on) * (1.0f + (og - 1.0f) * on);
        R[i] = (oR + outR * on) * (1.0f + (og - 1.0f) * on);
        pk = juce::jmax (pk, std::abs (L[i]), std::abs (R[i]));
        vuState += (0.5f * (std::abs (L[i]) + std::abs (R[i])) - vuState) * vuCoef;
        if (i == n - 1)
        {
            originalPan.store (side ? origPan : 0.0f);
            for (int v = 0; v < 3; ++v) voicePan[(size_t) v].store (pans[(size_t) v]);
        }
    }
    numVoices.store (nv);
    for (int v = 0; v < 3; ++v) { voiceDelay[(size_t) v].store ((float) shownD[(size_t) v]); voiceCents[(size_t) v].store ((float) shownC[(size_t) v]); }
    vuOut.store (vuState);
    peakOut.store (juce::jmax (pk, peakOut.load()));
}

void DopplerAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("program", currentProgram, nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void DopplerAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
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

juce::AudioProcessorEditor* DopplerAudioProcessor::createEditor() { return new kb::ScaledEditor (*this, new DopplerAudioProcessorEditor (*this)); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new DopplerAudioProcessor(); }
