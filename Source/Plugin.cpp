#include "Plugin.h"
#include "Editor.h"

static juce::AudioProcessorValueTreeState::ParameterLayout makeLayout()
{
    const auto d = sm_defaults();
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    auto add = [&layout] (const char* id, const char* name, float lo, float hi, float step, double def, const char* unit)
    {
        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { id, 1 }, name, juce::NormalisableRange<float> (lo, hi, step), (float) def,
            juce::AudioParameterFloatAttributes().withLabel (unit)));
    };

    add ("input",  "Input",   -24.0f, 24.0f, 0.1f, d.inDb, "dB");
    add ("room",   "Room",      0.0f, 100.0f, 1.0f, d.room * 100.0, "%");
    add ("tone",   "Tone",      0.0f, 100.0f, 1.0f, d.tone * 100.0, "%");
    add ("level",  "Level",     0.0f, 100.0f, 1.0f, d.level * 100.0, "%");
    add ("warmth", "Warmth",    0.0f, 100.0f, 1.0f, d.warmth * 100.0, "%");
    add ("air",    "Air",       0.0f, 100.0f, 1.0f, d.air * 100.0, "%");
    add ("deess",  "De-ess",    0.0f, 100.0f, 1.0f, d.deess * 100.0, "%");
    add ("output", "Output",  -24.0f, 12.0f, 0.1f, d.outDb, "dB");
    layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "bypass", 1 }, "Bypass", false));
    return layout;
}

StudioMicProcessor::StudioMicProcessor()
    : AudioProcessor (BusesProperties().withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "StudioMic", makeLayout())
{
    in     = state.getRawParameterValue ("input");
    room   = state.getRawParameterValue ("room");
    tone   = state.getRawParameterValue ("tone");
    level  = state.getRawParameterValue ("level");
    warmth = state.getRawParameterValue ("warmth");
    air    = state.getRawParameterValue ("air");
    deess  = state.getRawParameterValue ("deess");
    out    = state.getRawParameterValue ("output");
    bypass = state.getRawParameterValue ("bypass");
    sm_prepare (&engine, 48000.0);
}

SmParams StudioMicProcessor::readParams() const
{
    SmParams p;
    p.inDb   = in->load();
    p.room   = room->load() * 0.01;
    p.tone   = tone->load() * 0.01;
    p.level  = level->load() * 0.01;
    p.warmth = warmth->load() * 0.01;
    p.air    = air->load() * 0.01;
    p.deess  = deess->load() * 0.01;
    p.outDb  = out->load();
    p.bypass = bypass->load() > 0.5f ? 1 : 0;
    return p;
}

void StudioMicProcessor::prepareToPlay (double sampleRate, int)
{
    sm_prepare (&engine, sampleRate);
    inputPeak = 0.0f;
    reductionDb = 0.0f;
}

bool StudioMicProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto o = l.getMainOutputChannelSet();
    return o == l.getMainInputChannelSet()
        && (o == juce::AudioChannelSet::mono() || o == juce::AudioChannelSet::stereo());
}

void StudioMicProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    const int channels = buffer.getNumChannels();
    if (channels == 0 || buffer.getNumSamples() == 0)
        return;

    juce::ScopedNoDenormals noDenormals;
    sm_set (&engine, readParams());
    engine.inPeak = 0.0;
    engine.gainReductionDb = 0.0;
    sm_process (&engine, buffer.getWritePointer (0), channels > 1 ? buffer.getWritePointer (1) : nullptr, buffer.getNumSamples());

    // Keep the highest value until the window reads and clears it.
    inputPeak = juce::jmax (inputPeak.load(), (float) engine.inPeak);
    reductionDb = (float) engine.gainReductionDb;
}

juce::AudioProcessorEditor* StudioMicProcessor::createEditor() { return new StudioMicEditor (*this); }

void StudioMicProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    if (auto xml = state.copyState().createXml())
        copyXmlToBinary (*xml, dest);
}

void StudioMicProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (state.state.getType()))
            state.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new StudioMicProcessor(); }
