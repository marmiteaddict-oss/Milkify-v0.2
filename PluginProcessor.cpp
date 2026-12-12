#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
    const juce::ParameterID milkId    { "milk",    1 };
    const juce::ParameterID gainId    { "gain",    1 };
    const juce::ParameterID flavourId { "flavour", 1 };

    constexpr double kTwoPi = 6.283185307179586;

    inline float hermite (float y0, float y1, float y2, float y3, float f) noexcept
    {
        const float c0 = y1;
        const float c1 = 0.5f * (y2 - y0);
        const float c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
        const float c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
        return ((c3 * f + c2) * f + c1) * f + c0;
    }
}

MilkifyAudioProcessor::MilkifyAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMETERS", createParameterLayout())
{
    milkParam    = apvts.getRawParameterValue (milkId.getParamID());
    gainParam    = apvts.getRawParameterValue (gainId.getParamID());
    flavourParam = apvts.getRawParameterValue (flavourId.getParamID());
}

juce::AudioProcessorValueTreeState::ParameterLayout MilkifyAudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        milkId, "Milk (Fat %)",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 0.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction (
            [] (float v, int) { return juce::String (v, 1) + " %"; })));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        gainId, "Gain",
        juce::NormalisableRange<float> (0.0f, 5.0f, 0.01f), 0.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction (
            [] (float v, int) { return "+" + juce::String (v, 2) + " dB"; })));

    params.push_back (std::make_unique<juce::AudioParameterChoice> (
        flavourId, "Flavour", juce::StringArray { "Regular", "Chocolate", "Strawberry" }, 0));

    return { params.begin(), params.end() };
}

bool MilkifyAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainInputChannelSet()  == juce::AudioChannelSet::stereo()
        && layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void MilkifyAudioProcessor::prepareToPlay (double sr, int samplesPerBlock)
{
    sampleRate = sr;
    maxBlock = juce::jmax (1, samplesPerBlock);

    oversampler.initProcessing ((size_t) maxBlock);
    oversampler.reset();
    latencySamples = (int) std::lround (oversampler.getLatencyInSamples());
    setLatencySamples (latencySamples);

    juce::dsp::ProcessSpec spec { sr, (juce::uint32) maxBlock, 2 };
    dryDelay.prepare (spec);
    dryDelay.reset();
    dryDelay.setDelay ((float) latencySamples);

    amountBuf.assign ((size_t) maxBlock, 0.0f);
    dryBuf.setSize (2, maxBlock);

    amountSm.reset (sr, 0.03);
    amountSm.setCurrentAndTargetValue (milkParam->load() * 0.01f);
    gainSm.reset (sr, 0.02);
    gainSm.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (gainParam->load()));

    for (auto& b : chorusBuf)
        b.assign ((size_t) chorusSize, 0.0f);
    chorusWrite = 0;
    lfo1 = 0.0; lfo2 = 0.3; lfoPh = 0.0;

    for (auto& ch : phaserZ) ch.fill (0.0);
    phaserFb.fill (0.0);

    // Room reverb: four damped combs and two all-passes per side, tuned for about 0.5 s
    {
        const double combSec[4] = { 0.0297, 0.0371, 0.0411, 0.0437 };
        const double apSec[2]   = { 0.0050, 0.0017 };
        for (size_t c = 0; c < 2; ++c)
        {
            const double spread = (c == 0) ? 1.0 : 1.03;
            for (size_t k = 0; k < 4; ++k)
            {
                const double d = combSec[k] * spread;
                combs[c][k].init ((int) std::lround (d * sr), (float) std::pow (10.0, -3.0 * d / 0.5));
            }
            for (size_t k = 0; k < 2; ++k)
                allpasses[c][k].init ((int) std::lround (apSec[k] * spread * sr));
        }
    }

    for (auto& s : shelf) s.reset();
    activeFlavour = juce::jlimit (0, 2, (int) std::lround (flavourParam->load()));
    targetFlavour = activeFlavour;
    fadeState = 0;
    fadeGain = 1.0f;

    // 2nd-order high-pass at 250 Hz: only the band above it gets chorus and phaser
    {
        const double w0 = kTwoPi * 250.0 / sr, cs = std::cos (w0), al = std::sin (w0) / (2.0 * 0.70710678);
        const double a0 = 1.0 + al;
        for (auto& s : splitHp)
        {
            s.b0 = ((1.0 + cs) * 0.5) / a0; s.b1 = -(1.0 + cs) / a0; s.b2 = s.b0;
            s.a1 = (-2.0 * cs) / a0;        s.a2 = (1.0 - al) / a0;
            s.reset();
        }
    }
}

void MilkifyAudioProcessor::clearReverb()
{
    for (auto& side : combs)      for (auto& c : side) c.clear();
    for (auto& side : allpasses)  for (auto& a : side) a.clear();
}

void MilkifyAudioProcessor::updateShelf (float amount, int flavour)
{
    const bool low = (flavour == 2);

    // Regular / Chocolate: high shelf sliding from 12 kHz down to 1 kHz.
    // Strawberry: low shelf sliding from 30 Hz up to 8 kHz.
    // Either way the cut deepens from 0 dB to -10 dB as the milk rises.
    double freq = low ? 30.0 * std::pow (8000.0 / 30.0, (double) amount)
                      : 12000.0 * std::pow (1000.0 / 12000.0, (double) amount);
    freq = juce::jmin (freq, sampleRate * 0.45);
    const double gainDb = -10.0 * (double) amount;

    const double A     = std::pow (10.0, gainDb / 40.0);
    const double w0    = kTwoPi * freq / sampleRate;
    const double cosw  = std::cos (w0);
    const double sinw  = std::sin (w0);
    const double alpha = sinw / (2.0 * 0.70710678);
    const double sqA   = std::sqrt (A);

    double b0, b1, b2, a0, a1, a2;
    if (! low)
    {
        b0 =  A * ((A + 1) + (A - 1) * cosw + 2 * sqA * alpha);
        b1 = -2 * A * ((A - 1) + (A + 1) * cosw);
        b2 =  A * ((A + 1) + (A - 1) * cosw - 2 * sqA * alpha);
        a0 =  (A + 1) - (A - 1) * cosw + 2 * sqA * alpha;
        a1 =  2 * ((A - 1) - (A + 1) * cosw);
        a2 =  (A + 1) - (A - 1) * cosw - 2 * sqA * alpha;
    }
    else
    {
        b0 =  A * ((A + 1) - (A - 1) * cosw + 2 * sqA * alpha);
        b1 =  2 * A * ((A - 1) - (A + 1) * cosw);
        b2 =  A * ((A + 1) - (A - 1) * cosw - 2 * sqA * alpha);
        a0 =  (A + 1) + (A - 1) * cosw + 2 * sqA * alpha;
        a1 = -2 * ((A - 1) + (A + 1) * cosw);
        a2 =  (A + 1) + (A - 1) * cosw - 2 * sqA * alpha;
    }

    for (auto& s : shelf)
    {
        s.b0 = b0 / a0; s.b1 = b1 / a0; s.b2 = b2 / a0;
        s.a1 = a1 / a0; s.a2 = a2 / a0;
    }
}

void MilkifyAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int total = buffer.getNumSamples();
    if (buffer.getNumChannels() < 2 || total == 0)
        return;

    targetFlavour = juce::jlimit (0, 2, (int) std::lround (flavourParam->load()));
    if (activeFlavour < 0) activeFlavour = targetFlavour;

    amountSm.setTargetValue (milkParam->load() * 0.01f);
    gainSm.setTargetValue (juce::Decibels::decibelsToGain (gainParam->load()));

    for (int pos = 0; pos < total; pos += maxBlock)
    {
        // A flavour change fades the sound out, switches while silent, then fades back in (no clicks)
        if (fadeState == 0 && activeFlavour != targetFlavour)
            fadeState = 1;

        processChunk (buffer, pos, juce::jmin (maxBlock, total - pos), activeFlavour);
        finishChunk();
    }
}

void MilkifyAudioProcessor::finishChunk()
{
    if (fadeState == 1 && fadeGain <= 0.0f)
    {
        activeFlavour = targetFlavour;
        clearReverb();
        for (auto& s : shelf) s.reset();
        fadeState = 2;
    }
}

void MilkifyAudioProcessor::processChunk (juce::AudioBuffer<float>& buffer, int pos, int n, int flavour)
{
    float* data[2] = { buffer.getWritePointer (0) + pos, buffer.getWritePointer (1) + pos };
    const bool chocolate = (flavour == 1);

    // Smoothed milk level per sample, and a latency-matched copy of the dry input.
    for (int i = 0; i < n; ++i)
    {
        amountBuf[(size_t) i] = amountSm.getNextValue();
        for (int c = 0; c < 2; ++c)
        {
            dryDelay.pushSample (c, data[c][i]);
            dryBuf.setSample (c, i, dryDelay.popSample (c));
        }
    }

    // 1. Saturation at 2x oversampling (chocolate drives much harder)
    const float drive = chocolate ? 4.0f : 2.0f;
    const float scale = 1.0f / drive; // unity gain for quiet signals, loud peaks get squashed

    juce::dsp::AudioBlock<float> block (data, 2, (size_t) n);
    auto os = oversampler.processSamplesUp (block);
    const size_t osN = os.getNumSamples();
    for (size_t c = 0; c < 2; ++c)
    {
        float* p = os.getChannelPointer (c);
        for (size_t j = 0; j < osN; ++j)
        {
            const float a = amountBuf[j >> 1];
            const float x = p[j];
            const float s = std::tanh (drive * x) * scale;
            p[j] = x + a * (s - x);
        }
    }
    oversampler.processSamplesDown (block);

    // 2..5. Bit-crush (chocolate), shelf, chorus, phaser, reverb (chocolate), gain
    const double fs = sampleRate;
    for (int i = 0; i < n; ++i)
    {
        const float a = amountBuf[(size_t) i];
        float gain = gainSm.getNextValue();
        if (fadeState == 1)      fadeGain = juce::jmax (0.0f, fadeGain - 1.0f / 256.0f);
        else if (fadeState == 2) { fadeGain = juce::jmin (1.0f, fadeGain + 1.0f / 256.0f); if (fadeGain >= 1.0f) fadeState = 0; }
        gain *= fadeGain;
        if ((i & 31) == 0)
            updateShelf (a, flavour);

        lfo1  += 0.38 / fs; if (lfo1  >= 1.0) lfo1  -= 1.0;
        lfo2  += 0.91 / fs; if (lfo2  >= 1.0) lfo2  -= 1.0;
        lfoPh += 0.22 / fs; if (lfoPh >= 1.0) lfoPh -= 1.0;

        // Equal-power mixing keeps the overall level steady as the effects fade in
        const float chorusCos = std::cos (0.55f * a), chorusSin = std::sin (0.55f * a);
        const float phaserCos = std::cos (0.40f * a), phaserSin = std::sin (0.40f * a);
        const float crushQ = std::exp2 (15.0f - 4.5f * a); // 16 bit down to about 11.5 bit at 100 %

        for (int c = 0; c < 2; ++c)
        {
            float in = data[c][i];
            if (chocolate)
                in = std::round (in * crushQ) / crushQ;

            const float shelved = shelf[(size_t) c].process (in);
            const float band    = splitHp[(size_t) c].process (shelved); // part above ~250 Hz
            float wet = band;

            // Chorus: slow, slightly irregular modulation, offset between left and right
            auto& cb = chorusBuf[(size_t) c];
            cb[(size_t) chorusWrite] = wet;
            const double mod = 0.7 * std::sin (kTwoPi * (lfo1 + 0.25 * c))
                             + 0.3 * std::sin (kTwoPi * (lfo2 + 0.40 * c));
            const float dly = (float) (fs * (0.011 + 0.0035 * mod));
            const float rp  = (float) chorusWrite - dly;
            const int   i1  = (int) std::floor (rp);
            const float fr  = rp - (float) i1;
            const int   mask = chorusSize - 1;
            const float chorused = hermite (cb[(size_t) ((i1 - 1 + chorusSize) & mask)],
                                            cb[(size_t) ((i1     + chorusSize) & mask)],
                                            cb[(size_t) ((i1 + 1 + chorusSize) & mask)],
                                            cb[(size_t) ((i1 + 2 + chorusSize) & mask)], fr);
            wet = wet * chorusCos + chorused * chorusSin;

            // Phaser: 4 first-order all-pass stages, swept 350 Hz - 3.2 kHz, light feedback
            const double sweep = 0.5 + 0.5 * std::sin (kTwoPi * (lfoPh + 0.25 * c));
            const double f  = 350.0 * std::pow (3200.0 / 350.0, sweep);
            const double t  = std::tan (3.141592653589793 * f / fs);
            const double g  = (t - 1.0) / (t + 1.0);
            double v = (double) wet + 0.15 * phaserFb[(size_t) c];
            for (auto& z : phaserZ[(size_t) c])
            {
                const double y = g * v + z;
                z = v - g * y;
                v = y;
            }
            phaserFb[(size_t) c] = v;
            wet = wet * phaserCos + (float) v * phaserSin;

            float x = shelved - band + wet;

            // Chocolate: subtle room reverb, fading in with the level
            if (chocolate)
            {
                float acc = 0.0f;
                for (auto& comb : combs[(size_t) c]) acc += comb.process (x);
                acc *= 0.25f;
                for (auto& ap : allpasses[(size_t) c]) acc = ap.process (acc);
                x += 0.25f * a * acc;
            }

            // True bypass at 0 % (the Gain knob still applies)
            data[c][i] = ((a <= 0.0f) ? dryBuf.getSample (c, i) : x) * gain;
        }

        chorusWrite = (chorusWrite + 1) & (chorusSize - 1);
    }
}

juce::AudioProcessorEditor* MilkifyAudioProcessor::createEditor()
{
    return new MilkifyAudioProcessorEditor (*this);
}

void MilkifyAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void MilkifyAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new MilkifyAudioProcessor();
}
