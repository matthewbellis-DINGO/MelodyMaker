#pragma once

#include "PluginProcessor.h"
#include "PianoRoll.h"
#include "DragButton.h"
#include "ChordPanel.h"

//==============================================================================
// The window: the header (Undo, Redo, Favourites), the settings, New chords / Start blank /
// Copy loop / Soul colour / New melody, the idea's name, three drag handles, the preview
// (Play, With DAW, Tone), lane toggles, the lanes (the chord strip names the progression,
// the piano roll zooms), and the chord editor panel. Resizable; its size is saved.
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
    bool keyPressed (const juce::KeyPress&) override; // Ctrl+Z, Ctrl+Shift+Z / Ctrl+Y

private:
    using ComboAttachment = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;
    enum class DragKind { chords, melody, bass };

    void setUpLabel (juce::Label& label, const juce::String& text);
    void setUpChoice (juce::ComboBox& box, const juce::String& paramID, std::unique_ptr<ComboAttachment>& attachment);

    void changeListenerCallback (juce::ChangeBroadcaster*) override; // new chords or melody
    void timerCallback() override;                                    // settings or Octave changed
    void updateInfo();
    void updatePlayButton();
    void startDrag (DragKind kind); // writes a .mid file and drags it out
    juce::TextButton* laneToggle (int lane);
    void selectChord (int index); // -1 closes the chord editor
    void showCopyLoopMenu();
    void showFavouritesMenu();
    void flashFavourites (const juce::String& message);

    // This reference is provided as a quick way for your editor to
    // access the processor object that created it.
    PluginProcessor& processorRef;

    juce::Label barsLabel, keyLabel, scaleLabel, moodLabel, styleLabel, loopLabel, octaveLabel, busynessLabel;
    juce::ComboBox barsBox, keyBox, scaleBox, moodBox, styleBox, loopBox, octaveBox;
    juce::Slider busynessSlider { juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight };

    juce::TextButton newChordsButton { "New chords" }, startBlankButton { "Start blank" }, newMelodyButton { "New melody" };
    juce::TextButton soulButton { "Soul colour" };
    juce::TextButton playButton, withDawButton { "With DAW" }, toneButton { "Tone" };
    juce::TextButton copyLoopButton;
    juce::TextEditor nameEditor;
    DragButton dragChords { "Drag chords", "Drag onto a track to drop the chords in as a MIDI clip" };
    DragButton dragMelody { "Drag melody", "Drag onto a track to drop the melody in as a MIDI clip" };
    DragButton dragBass { "Drag bass", "Drag onto a track to drop each chord's root in, low, as a bass clip" };
    juce::Label infoLabel, hintLabel, showLabel;
    juce::TextButton showChords { "Chords" }, showMelody { "Melody" }, showBass { "Bass" };
    PianoRoll pianoRoll;
    ChordPanel chordPanel;
    juce::TooltipWindow tooltipWindow { this, 600 };

    // Attachments keep each control and its setting in sync.
    // Declared after the controls, so they're destroyed first.
    std::unique_ptr<ComboAttachment> barsAttachment, keyAttachment, scaleAttachment, moodAttachment, styleAttachment, loopAttachment, octaveAttachment;
    std::unique_ptr<SliderAttachment> busynessAttachment;
    std::unique_ptr<ButtonAttachment> soulAttachment;

    Engine::Melody shownMelody;
    Chords::Progression shownChords;
    int shownOctave = 0;
    bool isDragging = false;
    bool shownPlaying = false;
    int selectedChord = -1;
    juce::Rectangle<int> headerArea;
    juce::TextButton undoButton { "Undo" }, redoButton { "Redo" }, favouritesButton;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PluginEditor)
};
