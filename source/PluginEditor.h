#pragma once

#include "PluginProcessor.h"
#include "PianoRoll.h"
#include "DragButton.h"

//==============================================================================
// Stage 4: the settings, Generate, the melody's name, Drag to DAW and the mini piano roll.
class PluginEditor : public juce::AudioProcessorEditor,
                     private juce::ChangeListener,
                     private juce::Timer
{
public:
    explicit PluginEditor (PluginProcessor&);
    ~PluginEditor() override;

    //==============================================================================
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    using ComboAttachment = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;

    void setUpLabel (juce::Label& label, const juce::String& text);
    void setUpChoice (juce::ComboBox& box, const juce::String& paramID, std::unique_ptr<ComboAttachment>& attachment);

    void changeListenerCallback (juce::ChangeBroadcaster*) override; // a new melody
    void timerCallback() override;                                    // settings or Octave changed
    void updateInfo();
    void startMidiDrag(); // writes the melody to a .mid file and drags it out

    // This reference is provided as a quick way for your editor to
    // access the processor object that created it.
    PluginProcessor& processorRef;

    juce::Label barsLabel, keyLabel, scaleLabel, moodLabel, octaveLabel, busynessLabel;
    juce::ComboBox barsBox, keyBox, scaleBox, moodBox, octaveBox;
    juce::Slider busynessSlider { juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight };

    juce::TextButton generateButton { "Generate" };
    juce::TextEditor nameEditor;
    DragButton dragButton;
    juce::Label infoLabel, hintLabel;
    PianoRoll pianoRoll;
    juce::TooltipWindow tooltipWindow { this, 600 };

    // Attachments keep each control and its setting in sync.
    // Declared after the controls, so they're destroyed first.
    std::unique_ptr<ComboAttachment> barsAttachment, keyAttachment, scaleAttachment, moodAttachment, octaveAttachment;
    std::unique_ptr<SliderAttachment> busynessAttachment;

    Engine::Melody shownMelody;
    int shownOctave = 0;
    bool isDragging = false;
    juce::Rectangle<int> headerArea;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PluginEditor)
};
