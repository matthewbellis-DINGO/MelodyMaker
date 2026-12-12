#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "ChordEngine.h"

// The chord editor: opens when you click a chord. Every change goes straight back
// through onChange; the plugin revoices the chords and the panel shows the result.
class ChordPanel : public juce::Component
{
public:
    ChordPanel();

    void setChord (const Chords::Chord& chord, int index, int count, int key, int scale);

    std::function<void (const Chords::Chord&)> onChange;
    std::function<void()> onAddAfter, onDuplicate, onDelete, onClose;
    std::function<void (bool locked)> onLockChanged;

    void paint (juce::Graphics&) override;
    void resized() override;

    static constexpr int preferredHeight = 136;

private:
    void setUpBox (juce::ComboBox& box, juce::Label& label, const juce::String& labelText);
    void readControls();   // controls -> chord, then onChange
    void showChord();      // chord -> controls
    void showSwapMenu();   // safe swaps and twists for this chord

    Chords::Chord chord;
    int index = 0, count = 0, key = 0, scale = 1;
    std::vector<Chords::DiatonicOption> inKey;
    bool updating = false;

    juce::Label inKeyLabel, rootLabel, typeLabel, seventhLabel, extensionLabel, lengthLabel, voicingLabel, octaveLabel;
    juce::ComboBox inKeyBox, rootBox, typeBox, seventhBox, extensionBox, lengthBox, voicingBox, octaveBox;
    juce::ToggleButton spreadToggle { "Spread" };
    juce::TextButton addButton { "Add after" }, duplicateButton { "Duplicate" }, deleteButton { "Delete" }, closeButton { "Done" };
    juce::TextButton swapButton;
    juce::TextButton lockButton { "Lock" };
    juce::Rectangle<int> titleArea;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChordPanel)
};
