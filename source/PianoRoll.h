#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "ChordEngine.h"

// Draws the idea as a mini piano roll: bars across, pitch up the side.
// Chord names run along the top, chord notes are soft blocks, and the melody sits on top.
class PianoRoll : public juce::Component
{
public:
    PianoRoll() = default;

    void setIdea (const Engine::Melody& newMelody, const Chords::Progression& newChords);
    void paint (juce::Graphics&) override;

private:
    Engine::Melody melody;
    Chords::Progression chords;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PianoRoll)
};
