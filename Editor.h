#pragma once
#include "Plugin.h"
#include <array>

class StudioMicEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit StudioMicEditor (StudioMicProcessor&);
    ~StudioMicEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct Look final : juce::LookAndFeel_V4
    {
        Look();
        void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override;
    };
    struct Knob
    {
        juce::Slider slider;
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };

    void timerCallback() override;
    static juce::Rectangle<float> meterArea (int row);

    StudioMicProcessor& proc;
    Look look;
    std::array<Knob, 8> knobs;
    juce::ToggleButton bypass { "Bypass" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> bypassAttachment;
    juce::TooltipWindow tips { this, 500 };
    float inputDb = -60.0f, reduction = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (StudioMicEditor)
};
