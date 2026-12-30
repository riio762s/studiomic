#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <atomic>
#include "engine.h"

class StudioMicProcessor final : public juce::AudioProcessor
{
public:
    StudioMicProcessor();

    void prepareToPlay (double sampleRate, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Studio Mic"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    juce::AudioProcessorParameter* getBypassParameter() const override { return state.getParameter ("bypass"); }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Clean studio"; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState state;
    std::atomic<float> inputPeak { 0.0f }, reductionDb { 0.0f };

private:
    SmParams readParams() const;

    SmEngine engine {};
    std::atomic<float> *in, *room, *tone, *level, *warmth, *air, *deess, *out, *bypass;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (StudioMicProcessor)
};
