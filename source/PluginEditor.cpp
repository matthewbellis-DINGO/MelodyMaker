#include "PluginEditor.h"

namespace
{
    const juce::Colour background { 0xff1e1f26 };
    const juce::Colour panel { 0xff272934 };
}

PluginEditor::PluginEditor (PluginProcessor& p)
    : AudioProcessorEditor (&p), processorRef (p)
{
    setUpLabel (barsLabel, "Bars");
    setUpLabel (keyLabel, "Key");
    setUpLabel (scaleLabel, "Scale");
    setUpLabel (moodLabel, "Mood");
    setUpLabel (busynessLabel, "Busyness");

    setUpChoice (barsBox, Params::bars, barsAttachment);
    setUpChoice (keyBox, Params::key, keyAttachment);
    setUpChoice (scaleBox, Params::scale, scaleAttachment);
    setUpChoice (moodBox, Params::mood, moodAttachment);

    busynessSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 56, 24);
    addAndMakeVisible (busynessSlider);
    busynessAttachment = std::make_unique<SliderAttachment> (processorRef.apvts, Params::busyness, busynessSlider);

    // Make sure that before the constructor has finished, you've set the
    // editor's size to whatever you need it to be.
    setSize (760, 440);
}

void PluginEditor::setUpLabel (juce::Label& label, const juce::String& text)
{
    label.setText (text, juce::dontSendNotification);
    label.setJustificationType (juce::Justification::centredLeft);
    label.setColour (juce::Label::textColourId, juce::Colours::white.withAlpha (0.7f));
    addAndMakeVisible (label);
}

void PluginEditor::setUpChoice (juce::ComboBox& box, const juce::String& paramID, std::unique_ptr<ComboAttachment>& attachment)
{
    // Fill the menu from the parameter's own list, so the two can't drift apart.
    // The items must exist before the attachment is made.
    auto* param = dynamic_cast<juce::AudioParameterChoice*> (processorRef.apvts.getParameter (paramID));
    jassert (param != nullptr);

    for (int i = 0; i < param->choices.size(); ++i)
    {
        box.addItem (param->choices[i], i + 1);

        // Separate "From mood" from the hand-picked scales
        if (paramID == Params::scale && i == 0)
            box.addSeparator();
    }

    addAndMakeVisible (box);
    attachment = std::make_unique<ComboAttachment> (processorRef.apvts, paramID, box);
}

void PluginEditor::paint (juce::Graphics& g)
{
    // (Our component is opaque, so we must completely fill the background with a solid colour)
    g.fillAll (background);

    auto header = headerArea;
    g.setColour (juce::Colours::white);
    g.setFont (juce::Font (juce::FontOptions (32.0f, juce::Font::bold)));
    g.drawText (PRODUCT_NAME_WITHOUT_VERSION, header.removeFromTop (44), juce::Justification::centredLeft, false);

    g.setColour (juce::Colours::white.withAlpha (0.6f));
    g.setFont (juce::Font (juce::FontOptions (15.0f)));
    g.drawText (juce::String ("v") + VERSION + " - stage 2: controls", header, juce::Justification::centredLeft, false);

    // Placeholder for the mini piano roll (stage 3)
    g.setColour (panel);
    g.fillRoundedRectangle (melodyArea.toFloat(), 8.0f);
    g.setColour (juce::Colours::white.withAlpha (0.35f));
    g.setFont (juce::Font (juce::FontOptions (15.0f)));
    g.drawText ("The melody will appear here in stage 3", melodyArea, juce::Justification::centred, false);
}

void PluginEditor::resized()
{
    auto area = getLocalBounds().reduced (24);

    headerArea = area.removeFromTop (68);
    area.removeFromTop (12);

    // One row of controls: a label above each one
    auto row = area.removeFromTop (52);
    const int gap = 12;
    const int widths[] = { 80, 80, 170, 120 };
    juce::Label* labels[] = { &barsLabel, &keyLabel, &scaleLabel, &moodLabel };
    juce::ComboBox* boxes[] = { &barsBox, &keyBox, &scaleBox, &moodBox };

    for (int i = 0; i < 4; ++i)
    {
        auto column = row.removeFromLeft (widths[i]);
        labels[i]->setBounds (column.removeFromTop (22));
        boxes[i]->setBounds (column.removeFromTop (28));
        row.removeFromLeft (gap);
    }

    busynessLabel.setBounds (row.removeFromTop (22));
    busynessSlider.setBounds (row.removeFromTop (28));

    area.removeFromTop (20);
    melodyArea = area;
}
