#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include "MelodyEngine.h"

// Turns a melody into a standard MIDI file, for dragging into the DAW.
namespace MidiExport
{
    inline constexpr int ticksPerQuarterNote = 960;
    inline constexpr int ticksPerStep = ticksPerQuarterNote / 4; // one 16th note

    // One track: the clip name, the tempo, 4/4, then the notes moved by octaveShift.
    // The track ends at the end of the last bar, so the clip is whole bars long.
    juce::MidiFile createMidiFile (const std::vector<Engine::Note>& notes, int totalSteps, int octaveShift, double bpm, const juce::String& name);
    juce::MidiFile createMidiFile (const Engine::Melody& melody, int octaveShift, double bpm, const juce::String& name);

    // Writes the file into folder, named after name. Returns the file, or {} if it failed.
    juce::File writeToFolder (const std::vector<Engine::Note>& notes, int totalSteps, int octaveShift, double bpm, const juce::String& name, const juce::File& folder);
    juce::File writeToFolder (const Engine::Melody& melody, int octaveShift, double bpm, const juce::String& name, const juce::File& folder);

    // Where files for dragging go: a "Melody Maker" folder in the system temp folder
    juce::File dragFolder();
}
