#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "MelodyEngine.h"

// Draws a melody as a mini piano roll: bars across, pitch up the side.
// Rows in the scale are shaded, root notes most of all.
class PianoRoll : public juce::Component
{
public:
    PianoRoll() = default;

    void setMelody (const Engine::Melody& newMelody);
    void paint (juce::Graphics&) override;
    void mouseDrag (const juce::MouseEvent&) override;

    // Dragging the roll drags the melody out, the same as the Drag to DAW button
    std::function<void()> onDrag;

private:
    Engine::Melody melody;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PianoRoll)
};
