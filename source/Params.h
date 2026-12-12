#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

// Melody Maker's settings: bars, key, scale, mood, busyness and octave, plus the
// chord settings: style, loop length and Soul colour.
//
// Projects save each setting under its ID, and save choices by their position in
// the list. So never rename an ID or reorder a list. New choices go on the end.
namespace Params
{
    inline const juce::String bars { "bars" };
    inline const juce::String key { "key" };
    inline const juce::String scale { "scale" };
    inline const juce::String mood { "mood" };
    inline const juce::String busyness { "busyness" };
    inline const juce::String octave { "octave" };
    inline const juce::String style { "style" };
    inline const juce::String loopLength { "loopLength" };
    inline const juce::String soul { "soul" };

    inline const juce::StringArray barChoices { "2", "4", "8", "16" };

    inline const juce::StringArray keyChoices { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };

    // "From mood" lets the mood pick the scale. The rest override it.
    inline const juce::StringArray scaleChoices {
        "From mood",
        "Major",
        "Major pentatonic",
        "Lydian",
        "Mixolydian",
        "Natural minor",
        "Minor pentatonic",
        "Harmonic minor",
        "Dorian",
        "Phrygian",
        "Blues",
    };

    inline const juce::StringArray moodChoices { "Euphoric", "Dark", "Dreamy" };

    // Moves the whole melody up or down without rewriting it
    inline const juce::StringArray octaveChoices { "-3", "-2", "-1", "0", "+1", "+2", "+3" };

    // Which progressions are likely, and how the chords sound
    inline const juce::StringArray styleChoices { "Pop", "House", "Deep house", "Trance" };

    // How many chords before the progression repeats
    inline const juce::StringArray loopChoices { "1", "2", "4", "8" };

    // Defaults for a new instance: 4 bars, C, From mood, Euphoric, 50%, octave 0,
    // House, a 4-chord loop, Soul colour off
    inline constexpr int defaultBarsIndex = 1;
    inline constexpr float defaultBusyness = 50.0f;
    inline constexpr int defaultOctaveIndex = 3;
    inline constexpr int defaultStyleIndex = 1;
    inline constexpr int defaultLoopIndex = 2;

    inline juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
    {
        using namespace juce;
        AudioProcessorValueTreeState::ParameterLayout layout;

        layout.add (std::make_unique<AudioParameterChoice> (ParameterID { bars, 1 }, "Bars", barChoices, defaultBarsIndex));
        layout.add (std::make_unique<AudioParameterChoice> (ParameterID { key, 1 }, "Key", keyChoices, 0));
        layout.add (std::make_unique<AudioParameterChoice> (ParameterID { scale, 1 }, "Scale", scaleChoices, 0));
        layout.add (std::make_unique<AudioParameterChoice> (ParameterID { mood, 1 }, "Mood", moodChoices, 0));
        layout.add (std::make_unique<AudioParameterFloat> (
            ParameterID { busyness, 1 },
            "Busyness",
            NormalisableRange<float> (0.0f, 100.0f, 1.0f),
            defaultBusyness,
            AudioParameterFloatAttributes()
                .withLabel ("%")
                .withStringFromValueFunction ([] (float value, int) { return String (roundToInt (value)) + "%"; })
                .withValueFromStringFunction ([] (const String& text) { return text.retainCharacters ("0123456789.").getFloatValue(); })));

        layout.add (std::make_unique<AudioParameterChoice> (ParameterID { octave, 1 }, "Octave", octaveChoices, defaultOctaveIndex));

        // Added in v0.0.9 (stage 6b). New settings always go on the end.
        layout.add (std::make_unique<AudioParameterChoice> (ParameterID { style, 2 }, "Style", styleChoices, defaultStyleIndex));
        layout.add (std::make_unique<AudioParameterChoice> (ParameterID { loopLength, 2 }, "Loop", loopChoices, defaultLoopIndex));
        layout.add (std::make_unique<AudioParameterBool> (ParameterID { soul, 2 }, "Soul colour", false));

        return layout;
    }
}
