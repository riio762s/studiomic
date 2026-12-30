#include "Editor.h"

namespace
{
    const juce::Colour background { 0xff1b1d20 }, panel { 0xff26292d }, track { 0xff4a4f56 },
                       text { 0xfff0ede6 }, dimText { 0xffb4b8bd }, accent { 0xffe0a458 }, good { 0xff7fc29b }, hot { 0xffe5695e };

    struct Info { const char *id, *name, *suffix, *tip; };
    const Info info[] = {
        { "input",  "Input",  " dB", "Set this first. Sing your loudest part and keep the input meter in the green zone." },
        { "room",   "Room",   " %",  "Turns down room echo and noise between words. Lower it if quiet words get cut off." },
        { "tone",   "Tone",   " %",  "Adds body, clears boxiness and adds a little clarity." },
        { "level",  "Level",  " %",  "Evens out loud and quiet words so the vocal stays up front." },
        { "warmth", "Warmth", " %",  "Adds gentle thickness, like analog gear." },
        { "air",    "Air",    " %",  "Adds open top end. Lower it if the vocal sounds thin or hissy." },
        { "deess",  "De-ess", " %",  "Softens sharp S and T sounds." },
        { "output", "Output", " dB", "Final volume. Peaks are always held below -1 dB." }
    };
}

StudioMicEditor::Look::Look()
{
    setColour (juce::Slider::textBoxTextColourId, text);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Label::textColourId, text);
    setColour (juce::ToggleButton::textColourId, text);
    setColour (juce::ToggleButton::tickColourId, accent);
    setColour (juce::ToggleButton::tickDisabledColourId, dimText);
}

void StudioMicEditor::Look::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                              float start, float end, juce::Slider& s)
{
    const auto area = juce::Rectangle<int> (x, y, w, h).toFloat().reduced (6.0f);
    const auto r = juce::jmin (area.getWidth(), area.getHeight()) * 0.5f;
    const auto c = area.getCentre();
    const auto angle = start + pos * (end - start);
    const juce::PathStrokeType stroke (4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);

    juce::Path back, value;
    back.addCentredArc (c.x, c.y, r, r, 0.0f, start, end, true);
    g.setColour (track);
    g.strokePath (back, stroke);
    value.addCentredArc (c.x, c.y, r, r, 0.0f, start, angle, true);
    g.setColour (s.hasKeyboardFocus (true) ? text : accent);
    g.strokePath (value, stroke);

    g.setColour (track.darker (0.3f));
    g.fillEllipse (juce::Rectangle<float> (r * 1.4f, r * 1.4f).withCentre (c));
    g.setColour (text);
    g.drawLine ({ c.getPointOnCircumference (r * 0.3f, angle), c.getPointOnCircumference (r * 0.62f, angle) }, 3.0f);
}

StudioMicEditor::StudioMicEditor (StudioMicProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&look);

    for (size_t i = 0; i < knobs.size(); ++i)
    {
        auto& k = knobs[i];
        addAndMakeVisible (k.slider);
        k.slider.setTooltip (info[i].tip);
        k.slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 20);
        k.slider.setTitle (info[i].name);
        k.label.setText (info[i].name, juce::dontSendNotification);
        k.label.setJustificationType (juce::Justification::centred);
        k.attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.state, info[i].id, k.slider);
        k.slider.setTextValueSuffix (info[i].suffix);
        addAndMakeVisible (k.label);
    }

    bypass.setTooltip ("Compare with your untouched mic.");
    bypassAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.state, "bypass", bypass);
    addAndMakeVisible (bypass);

    setSize (720, 300);
    startTimerHz (30);
}

StudioMicEditor::~StudioMicEditor() { setLookAndFeel (nullptr); }

juce::Rectangle<float> StudioMicEditor::meterArea (int row) { return { 150.0f, 76.0f + (float) row * 30.0f, 546.0f, 12.0f }; }

void StudioMicEditor::timerCallback()
{
    const auto peak = juce::Decibels::gainToDecibels (proc.inputPeak.exchange (0.0f), -60.0f);
    inputDb = juce::jmax (peak, inputDb - 1.0f);                 // falls 30 dB per second
    reduction += 0.3f * (proc.reductionDb.load() - reduction);
    repaint (0, 66, getWidth(), 60);
}

void StudioMicEditor::paint (juce::Graphics& g)
{
    g.fillAll (background);
    g.setColour (text);
    g.setFont (juce::FontOptions (24.0f, juce::Font::bold));
    g.drawText ("Studio Mic", 24, 16, 300, 32, juce::Justification::centredLeft);

    g.setFont (juce::FontOptions (14.0f));
    const auto input = meterArea (0), level = meterArea (1);
    g.drawText ("Input", 24, (int) input.getY() - 4, 120, 20, juce::Justification::centredLeft);
    g.drawText ("Level control", 24, (int) level.getY() - 4, 120, 20, juce::Justification::centredLeft);

    auto xFor = [&input] (float dB) { return input.getX() + input.getWidth() * juce::jlimit (0.0f, 1.0f, (dB + 60.0f) / 60.0f); };

    g.setColour (panel);
    g.fillRect (input);
    g.fillRect (level);
    g.setColour (good.withAlpha (0.25f));                        // target zone: peaks from -18 to -6 dB
    g.fillRect (juce::Rectangle<float>::leftTopRightBottom (xFor (-18.0f), input.getY(), xFor (-6.0f), input.getBottom()));
    g.setColour (inputDb > -6.0f ? hot : inputDb >= -18.0f ? good : dimText);
    g.fillRect (juce::Rectangle<float>::leftTopRightBottom (input.getX(), input.getY() + 3.0f, xFor (inputDb), input.getBottom() - 3.0f));
    g.setColour (accent);
    g.fillRect (level.reduced (0.0f, 3.0f).withWidth (level.getWidth() * juce::jlimit (0.0f, 1.0f, reduction / 24.0f)));
}

void StudioMicEditor::resized()
{
    bypass.setBounds (getWidth() - 114, 20, 90, 26);
    auto row = getLocalBounds().withTrimmedTop (142).reduced (16, 0).withTrimmedBottom (16);
    const int w = row.getWidth() / (int) knobs.size();
    for (auto& k : knobs)
    {
        auto cell = row.removeFromLeft (w).reduced (3, 0);
        k.label.setBounds (cell.removeFromTop (24));
        k.slider.setBounds (cell);
    }
}
