#include "PluginEditor.h"

namespace
{
    const juce::Colour background { 0xff1e1f26 };
    const juce::Colour accent { 0xff4fb3e0 };
}

PluginEditor::PluginEditor (PluginProcessor& p)
    : AudioProcessorEditor (&p), processorRef (p)
{
    setUpLabel (barsLabel, "Bars");
    setUpLabel (keyLabel, "Key");
    setUpLabel (scaleLabel, "Scale");
    setUpLabel (moodLabel, "Mood");
    setUpLabel (octaveLabel, "Octave");
    setUpLabel (busynessLabel, "Busyness");

    setUpChoice (barsBox, Params::bars, barsAttachment);
    setUpChoice (keyBox, Params::key, keyAttachment);
    setUpChoice (scaleBox, Params::scale, scaleAttachment);
    setUpChoice (moodBox, Params::mood, moodAttachment);
    setUpChoice (octaveBox, Params::octave, octaveAttachment);

    busynessSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 56, 24);
    addAndMakeVisible (busynessSlider);
    busynessAttachment = std::make_unique<SliderAttachment> (processorRef.apvts, Params::busyness, busynessSlider);

    generateButton.setColour (juce::TextButton::buttonColourId, accent.darker (0.3f));
    generateButton.setColour (juce::TextButton::textColourOffId, juce::Colours::white);
    generateButton.onClick = [this] { processorRef.generateMelody(); };
    addAndMakeVisible (generateButton);

    infoLabel.setColour (juce::Label::textColourId, juce::Colours::white.withAlpha (0.7f));
    addAndMakeVisible (infoLabel);

    hintLabel.setText ("Settings changed: press Generate for a new melody", juce::dontSendNotification);
    hintLabel.setJustificationType (juce::Justification::centredRight);
    hintLabel.setColour (juce::Label::textColourId, juce::Colour (0xffe8b34f));
    addChildComponent (hintLabel);

    addAndMakeVisible (pianoRoll);

    // Show whatever melody the plugin already has (from the saved project, say)
    processorRef.melodyChanged.addChangeListener (this);
    changeListenerCallback (nullptr);
    startTimerHz (10);

    // Make sure that before the constructor has finished, you've set the
    // editor's size to whatever you need it to be.
    setSize (880, 540);
}

PluginEditor::~PluginEditor()
{
    stopTimer();
    processorRef.melodyChanged.removeChangeListener (this);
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

void PluginEditor::changeListenerCallback (juce::ChangeBroadcaster*)
{
    shownMelody = processorRef.getMelody();
    pianoRoll.setMelody (shownMelody);
    updateInfo();
    timerCallback();
}

void PluginEditor::timerCallback()
{
    const int octave = processorRef.octaveShift();
    if (octave != shownOctave)
    {
        shownOctave = octave;
        updateInfo();
    }

    // The melody stays until Generate is pressed. Say so when the settings no longer match it.
    const bool settingsChanged = ! shownMelody.isEmpty() && ! (processorRef.currentSettings() == shownMelody.settings);
    if (settingsChanged != hintLabel.isVisible())
        hintLabel.setVisible (settingsChanged);
}

void PluginEditor::updateInfo()
{
    if (shownMelody.isEmpty())
    {
        infoLabel.setText ({}, juce::dontSendNotification);
        return;
    }

    const auto& s = shownMelody.settings;
    juce::String text = Params::keyChoices[s.key] + " " + Params::scaleChoices[shownMelody.scale];
    if (s.scaleChoice == 0)
        text << " (from mood)";

    text << "  |  " << s.bars << " bars  |  " << (int) shownMelody.notes.size() << " notes";

    if (shownOctave != 0)
        text << "  |  octave " << Params::octaveChoices[shownOctave + Params::defaultOctaveIndex];

    text << "  |  seed " << juce::String (shownMelody.seed);
    infoLabel.setText (text, juce::dontSendNotification);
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
    g.drawText (juce::String ("v") + VERSION + " - stage 3: first melodies", header, juce::Justification::centredLeft, false);
}

void PluginEditor::resized()
{
    auto area = getLocalBounds().reduced (24);

    headerArea = area.removeFromTop (68);
    area.removeFromTop (12);

    // One row of settings: a label above each one
    auto row = area.removeFromTop (52);
    const int gap = 12;
    const int widths[] = { 70, 70, 170, 110, 70 };
    juce::Label* labels[] = { &barsLabel, &keyLabel, &scaleLabel, &moodLabel, &octaveLabel };
    juce::ComboBox* boxes[] = { &barsBox, &keyBox, &scaleBox, &moodBox, &octaveBox };

    for (int i = 0; i < 5; ++i)
    {
        auto column = row.removeFromLeft (widths[i]);
        labels[i]->setBounds (column.removeFromTop (22));
        boxes[i]->setBounds (column.removeFromTop (28));
        row.removeFromLeft (gap);
    }

    busynessLabel.setBounds (row.removeFromTop (22));
    busynessSlider.setBounds (row.removeFromTop (28));

    // Generate, what the melody is, and the settings-changed hint
    area.removeFromTop (16);
    auto actions = area.removeFromTop (32);
    generateButton.setBounds (actions.removeFromLeft (130));
    actions.removeFromLeft (12);
    hintLabel.setBounds (actions.removeFromRight (330));
    infoLabel.setBounds (actions);

    area.removeFromTop (12);
    pianoRoll.setBounds (area);
}
