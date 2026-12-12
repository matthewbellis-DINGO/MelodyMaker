#pragma once

#include "PluginProcessor.h"

//==============================================================================
// Stage 2: the five settings controls, with space below for the melody.
class PluginEditor : public juce::AudioProcessorEditor
{
public:
    explicit PluginEditor (PluginProcessor&);
    ~PluginEditor() override = default;

    //==============================================================================
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    using ComboAttachment = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;

    void setUpLabel (juce::Label& label, const juce::String& text);
    void setUpChoice (juce::ComboBox& box, const juce::String& paramID, std::unique_ptr<ComboAttachment>& attachment);

    // This reference is provided as a quick way for your editor to
    // access the processor object that created it.
    PluginProcessor& processorRef;

    juce::Label barsLabel, keyLabel, scaleLabel, moodLabel, busynessLabel;
    juce::ComboBox barsBox, keyBox, scaleBox, moodBox;
    juce::Slider busynessSlider { juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight };

    // Attachments keep each control and its setting in sync.
    // Declared after the controls, so they're destroyed first.
    std::unique_ptr<ComboAttachment> barsAttachment, keyAttachment, scaleAttachment, moodAttachment;
    std::unique_ptr<SliderAttachment> busynessAttachment;

    juce::Rectangle<int> headerArea, melodyArea;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PluginEditor)
};
