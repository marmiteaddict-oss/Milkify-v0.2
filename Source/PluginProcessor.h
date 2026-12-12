#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <vector>

// Milkify v2
// One "milk level" (0-100 %, shown as Fat %) drives the effects together, and the
// flavour changes what they are:
//   All flavours : saturation (2x oversampled), slow chorus + slight phaser (above ~250 Hz)
//   Regular      : high-shelf cut, 12 kHz down to 1 kHz, reaching -10 dB at 100 %
//   Chocolate    : as Regular, plus much stronger saturation, a very slight bit-crush
//                  and a subtle ~0.5 s room reverb
//   Strawberry   : the shelf becomes a LOW shelf, 30 Hz up to 8 kHz, reaching -10 dB at 100 %
// The Gain knob adds 0 to +5 dB of make-up gain. At 0 % milk the audio passes through
// unchanged (latency-aligned), apart from the gain knob.
class MilkifyAudioProcessor : public juce::AudioProcessor
{
public:
    MilkifyAudioProcessor();
    ~MilkifyAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Milkify"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.8; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::RangedAudioParameter* getMilkParameter()    { return apvts.getParameter ("milk"); }
    juce::RangedAudioParameter* getGainParameter()    { return apvts.getParameter ("gain"); }
    juce::RangedAudioParameter* getFlavourParameter() { return apvts.getParameter ("flavour"); }
    int getLatency() const { return latencySamples; }

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    void processChunk (juce::AudioBuffer<float>& buffer, int pos, int n, int flavour);
    void finishChunk();
    void updateShelf (float amount, int flavour);
    void clearReverb();

    struct Biquad
    {
        double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
        float process (float x) noexcept
        {
            const double in = x;
            const double y = b0 * in + z1;
            z1 = b1 * in - a1 * y + z2;
            z2 = b2 * in - a2 * y;
            return (float) y;
        }
        void reset() noexcept { z1 = z2 = 0; }
    };

    struct Comb
    {
        std::vector<float> buf; int idx = 0; float fb = 0.0f, damp = 0.35f, lp = 0.0f;
        void init (int n, float feedback) { buf.assign ((size_t) juce::jmax (1, n), 0.0f); idx = 0; fb = feedback; lp = 0.0f; }
        void clear() { std::fill (buf.begin(), buf.end(), 0.0f); idx = 0; lp = 0.0f; }
        float process (float x) noexcept
        {
            const float out = buf[(size_t) idx];
            lp = out * (1.0f - damp) + lp * damp;
            buf[(size_t) idx] = x + lp * fb;
            if (++idx >= (int) buf.size()) idx = 0;
            return out;
        }
    };

    struct Allpass
    {
        std::vector<float> buf; int idx = 0;
        void init (int n) { buf.assign ((size_t) juce::jmax (1, n), 0.0f); idx = 0; }
        void clear() { std::fill (buf.begin(), buf.end(), 0.0f); idx = 0; }
        float process (float x) noexcept
        {
            const float b = buf[(size_t) idx];
            const float out = -x + b;
            buf[(size_t) idx] = x + b * 0.5f;
            if (++idx >= (int) buf.size()) idx = 0;
            return out;
        }
    };

    juce::AudioProcessorValueTreeState apvts;
    std::atomic<float>* milkParam    = nullptr;
    std::atomic<float>* gainParam    = nullptr;
    std::atomic<float>* flavourParam = nullptr;

    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> amountSm, gainSm;

    juce::dsp::Oversampling<float> oversampler { 2, 1, juce::dsp::Oversampling<float>::filterHalfBandFIREquiripple, true, true };
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::None> dryDelay { 4096 };

    double sampleRate = 44100.0;
    int maxBlock = 512;
    int latencySamples = 0;
    int activeFlavour = -1;   // flavour currently being processed
    int targetFlavour = 0;    // flavour chosen by the user
    int fadeState = 0;        // 0 steady, 1 fading out before a flavour change, 2 fading back in
    float fadeGain = 1.0f;

    std::vector<float> amountBuf;
    juce::AudioBuffer<float> dryBuf;

    std::array<Biquad, 2> shelf;
    std::array<Biquad, 2> splitHp; // keeps the watery effects off the low end

    static constexpr int chorusSize = 16384; // power of two
    std::array<std::vector<float>, 2> chorusBuf;
    int chorusWrite = 0;
    double lfo1 = 0.0, lfo2 = 0.0, lfoPh = 0.0;

    std::array<std::array<double, 4>, 2> phaserZ {};
    std::array<double, 2> phaserFb {};

    std::array<std::array<Comb, 4>, 2> combs;
    std::array<std::array<Allpass, 2>, 2> allpasses;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MilkifyAudioProcessor)
};
