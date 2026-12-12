#pragma once

#include <juce_core/juce_core.h>

// The melody engine. Plain code with no UI, so tests can run it directly.
// Same settings + same seed = the same melody, every time.
namespace Engine
{
    inline constexpr int stepsPerBar = 16; // 16th notes in 4/4

    struct Note
    {
        int start = 0;      // in 16th-note steps from the start of the melody
        int length = 1;     // in 16th-note steps
        int pitch = 60;     // MIDI note number, before the Octave setting moves it
        int velocity = 100; // 1 to 127

        bool operator== (const Note&) const = default;
    };

    // What a melody is made from. Index values match the lists in Params.h.
    struct Settings
    {
        int bars = 4;           // 2, 4, 8 or 16
        int key = 0;            // 0 = C ... 11 = B
        int scaleChoice = 0;    // 0 = From mood, then the scales in Params::scaleChoices
        int mood = 0;           // 0 = Euphoric, 1 = Dark, 2 = Dreamy
        float busyness = 0.5f;  // 0 to 1

        bool operator== (const Settings&) const = default;
    };

    struct Melody
    {
        Settings settings;      // the settings it was written with
        int scale = 1;          // the scale actually used (never 0: From mood is resolved)
        juce::int64 seed = 0;
        std::vector<Note> notes;
        int lowestPitch = 55;   // the pitch range it was written in
        int highestPitch = 79;

        int totalSteps() const { return settings.bars * stepsPerBar; }
        bool isEmpty() const { return notes.empty(); }
    };

    // Scrambles a seed so nearby seeds (1, 2, 3...) give unrelated random numbers.
    // salt keeps the melody, scale and chord choices independent of each other.
    inline juce::int64 mixSeed (juce::int64 seed, juce::uint64 salt)
    {
        juce::uint64 z = (juce::uint64) seed + salt * 0x9e3779b97f4a7c15ULL + 0x9e3779b97f4a7c15ULL;
        z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
        z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
        return (juce::int64) (z ^ (z >> 31));
    }

    // Number of entries in Params::scaleChoices, including "From mood"
    inline constexpr int numScaleChoices = 11;

    // Semitones above the root for a scale (an index into Params::scaleChoices)
    const std::vector<int>& scaleIntervals (int scaleIndex);

    // The scale "From mood" uses for this mood and seed
    int scaleForMood (int mood, juce::int64 seed);

    bool isInScale (int pitch, int key, int scaleIndex);

    Melody generate (const Settings& settings, juce::int64 seed);
}
