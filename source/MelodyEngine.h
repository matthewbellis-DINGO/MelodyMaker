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
        float busyness = 0.5f;  // 0 to 1 (melody only)
        int style = 1;          // 0 = Pop, 1 = House, 2 = Deep house, 3 = Trance (chords only)
        int loopLength = 4;     // chords before the progression repeats: 1, 2, 4 or 8 (chords only)
        bool soul = false;      // Soul colour: 7ths and 9ths on every chord (chords only)

        bool operator== (const Settings&) const = default;

        // Just the settings the melody uses, for the "settings changed" hint
        bool sameForMelody (const Settings& other) const
        {
            return bars == other.bars && key == other.key && scaleChoice == other.scaleChoice && mood == other.mood && busyness == other.busyness;
        }
    };

    struct Melody
    {
        Settings settings;      // the settings it was written with
        int scale = 1;          // the scale actually used (never 0: From mood is resolved)
        juce::int64 seed = 0;
        std::vector<Note> notes;
        int lowestPitch = 55;   // the pitch range it was written in
        int highestPitch = 79;

        // Written over chords (stage 7): as long as they are, and a fingerprint of them
        // (Chords::fingerprint) so the window can say when the chords have changed since.
        // Both 0 for a melody written without chords: Bars sets its length.
        int steps = 0;
        juce::int64 overChords = 0;

        // Bars (from 0) that New melody keeps note for note (stage 9)
        std::vector<int> lockedBars;
        bool isBarLocked (int bar) const { return std::find (lockedBars.begin(), lockedBars.end(), bar) != lockedBars.end(); }

        int totalSteps() const { return steps > 0 ? steps : settings.bars * stepsPerBar; }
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

    // For a melody written without chords: puts old's locked bars back into fresh, note
    // for note, trimming any note that would run into the next one
    void keepLockedBars (Melody& fresh, const Melody& old);
}
