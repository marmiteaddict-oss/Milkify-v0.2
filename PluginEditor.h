#pragma once

#include "PluginProcessor.h"

// The Milkify interface: a glass milk carton. Drag the milk up and down (or use the slider
// underneath) to set the milk level / fat %. The three buttons pick the flavour, the small
// knob sets the output gain, and the droplet top right opens the About window.
class MilkifyAudioProcessorEditor : public juce::AudioProcessorEditor,
                                    private juce::Timer
{
public:
    explicit MilkifyAudioProcessorEditor (MilkifyAudioProcessor&);
    ~MilkifyAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

private:
    enum class DragTarget { none, carton, slider, gain };

    struct Palette
    {
        juce::String name;
        juce::Colour front, back, label, cap, ridge, btnBg, btnFg;
    };

    static const Palette& paletteFor (int flavour);

    void timerCallback() override { repaint(); }
    void setLevelFromPosition (juce::Point<float> p);
    void openAbout();
    void closeAbout();
    void buildShapes();

    static juce::Rectangle<float> buttonRect (int index);
    static juce::Rectangle<float> dropRect()       { return { 424.0f, 14.0f, 40.0f, 64.0f }; }
    static juce::Rectangle<float> cartonHitRect()  { return { 110.0f, 60.0f, 260.0f, 570.0f }; }
    static juce::Rectangle<float> sliderHitRect()  { return { 54.0f, 709.0f, 372.0f, 52.0f }; }
    static bool overGainKnob (juce::Point<float> p) { return p.getDistanceFrom ({ 240.0f, 656.0f }) <= 26.0f; }

    MilkifyAudioProcessor& audioProcessor;

    float level = 0.0f;   // 0..100
    float gainDb = 0.0f;  // 0..5
    int flavour = 0;      // 0 regular, 1 chocolate, 2 strawberry
    DragTarget dragTarget = DragTarget::none;
    float gainDragStartY = 0.0f, gainDragStartValue = 0.0f;
    double startTime = 0.0;

    juce::ParameterAttachment levelAttachment, gainAttachment, flavourAttachment;

    juce::Image logoImage;
    std::array<juce::Image, 3> dropImages;
    juce::Path bodyPath, innerPath, roofPath, neckPath, capPath, bandPath, swooshPath;

    std::unique_ptr<juce::DocumentWindow> aboutWindow;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MilkifyAudioProcessorEditor)
};
