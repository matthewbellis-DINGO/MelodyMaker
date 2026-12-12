#include "PluginEditor.h"
#include "MidiExport.h"

namespace
{
    const juce::Colour background { 0xff1e1f26 };
    const juce::Colour accent { 0xff4fb3e0 };
    const juce::Colour panel { 0xff272934 };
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
    generateButton.setTooltip ("Write a new melody with the settings above");
    addAndMakeVisible (generateButton);

    // The melody's name, which becomes the clip's name in Waveform
    nameEditor.setTextToShowWhenEmpty ("Name this melody", juce::Colours::white.withAlpha (0.35f));
    nameEditor.setColour (juce::TextEditor::backgroundColourId, panel);
    nameEditor.setColour (juce::TextEditor::outlineColourId, juce::Colours::white.withAlpha (0.15f));
    nameEditor.setFont (juce::Font (juce::FontOptions (15.0f)));
    nameEditor.setIndents (8, 6);
    nameEditor.setTooltip ("The clip's name when you drag it into Waveform");
    nameEditor.onTextChange = [this] { processorRef.setMelodyName (nameEditor.getText()); };
    nameEditor.onReturnKey = [this] { unfocusAllComponents(); };
    addAndMakeVisible (nameEditor);

    dragButton.onDrag = [this] { startMidiDrag(); };
    pianoRoll.onDrag = [this] { startMidiDrag(); };
    addAndMakeVisible (dragButton);

    infoLabel.setColour (juce::Label::textColourId, juce::Colours::white.withAlpha (0.7f));
    addAndMakeVisible (infoLabel);

    hintLabel.setText ("Settings changed: press Generate", juce::dontSendNotification);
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
    setSize (880, 560);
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

    const bool hasMelody = ! shownMelody.isEmpty();
    nameEditor.setText (processorRef.getMelodyName(), false);
    nameEditor.setEnabled (hasMelody);
    dragButton.setEnabled (hasMelody);

    updateInfo();
    timerCallback();
}

void PluginEditor::startMidiDrag()
{
    if (isDragging)
        return;

    const auto melody = processorRef.getMelody();
    if (melody.isEmpty())
        return;

    auto name = nameEditor.getText().trim();
    if (name.isEmpty())
        name = PluginProcessor::autoName (melody);

    const auto file = MidiExport::writeToFolder (melody, processorRef.octaveShift(), processorRef.getHostBpm(), name, MidiExport::dragFolder());
    if (! file.existsAsFile())
    {
        infoLabel.setText ("Couldn't create the MIDI file to drag. Try again?", juce::dontSendNotification);
        return;
    }

    isDragging = true;
    juce::Component::SafePointer<PluginEditor> safeThis (this);

    juce::DragAndDropContainer::performExternalDragDropOfFiles ({ file.getFullPathName() }, false, this, [safeThis] {
        if (safeThis != nullptr)
            safeThis->isDragging = false;
    });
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
    g.drawText (juce::String ("v") + VERSION + " - stage 4: drag out", header, juce::Justification::centredLeft, false);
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

    // Generate, the melody's name and Drag to DAW
    area.removeFromTop (16);
    auto actions = area.removeFromTop (34);
    generateButton.setBounds (actions.removeFromLeft (120));
    actions.removeFromLeft (12);
    dragButton.setBounds (actions.removeFromRight (150));
    actions.removeFromRight (12);
    nameEditor.setBounds (actions);

    // What the melody is, and the settings-changed hint
    area.removeFromTop (6);
    auto info = area.removeFromTop (24);
    hintLabel.setBounds (info.removeFromRight (260));
    infoLabel.setBounds (info);

    area.removeFromTop (6);
    pianoRoll.setBounds (area);
}
