#pragma once

#include "PluginProcessor.h"
#include "PianoRoll.h"

//==============================================================================
// Stage 3: the settings, a Generate button and the mini piano roll.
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

    // This reference is provided as a quick way for your editor to
    // access the processor object that created it.
    PluginProcessor& processorRef;

    juce::Label barsLabel, keyLabel, scaleLabel, moodLabel, octaveLabel, busynessLabel;
    juce::ComboBox barsBox, keyBox, scaleBox, moodBox, octaveBox;
    juce::Slider busynessSlider { juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight };

    juce::TextButton generateButton { "Generate" };
    juce::Label infoLabel, hintLabel;
    PianoRoll pianoRoll;

    // Attachments keep each control and its setting in sync.
    // Declared after the controls, so they're destroyed first.
    std::unique_ptr<ComboAttachment> barsAttachment, keyAttachment, scaleAttachment, moodAttachment, octaveAttachment;
    std::unique_ptr<SliderAttachment> busynessAttachment;

    Engine::Melody shownMelody;
    int shownOctave = 0;
    juce::Rectangle<int> headerArea;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PluginEditor)
};
