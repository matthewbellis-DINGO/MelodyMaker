#include "PluginEditor.h"

PluginEditor::PluginEditor (PluginProcessor& p)
    : AudioProcessorEditor (&p), processorRef (p)
{
    juce::ignoreUnused (processorRef);

    // Make sure that before the constructor has finished, you've set the
    // editor's size to whatever you need it to be.
    setSize (640, 400);
}

void PluginEditor::paint (juce::Graphics& g)
{
    // (Our component is opaque, so we must completely fill the background with a solid colour)
    g.fillAll (juce::Colour (0xff1e1f26));

    auto area = getLocalBounds().reduced (24);

    g.setColour (juce::Colours::white);
    g.setFont (juce::Font (juce::FontOptions (32.0f, juce::Font::bold)));
    g.drawText (PRODUCT_NAME_WITHOUT_VERSION, area.removeFromTop (48), juce::Justification::centredLeft, false);

    g.setColour (juce::Colours::white.withAlpha (0.6f));
    g.setFont (juce::Font (juce::FontOptions (16.0f)));
    g.drawText (juce::String ("v") + VERSION + " - empty plugin (stage 1)", area.removeFromTop (28), juce::Justification::centredLeft, false);
}

void PluginEditor::resized()
{
    // layout the positions of your child components here
}
