#pragma once

#include <juce_core/juce_core.h>
#include "MelodyEngine.h"

// The chord engine. Like the melody engine: plain code, no UI, and the same
// settings + seed always give the same progression.
namespace Chords
{
    enum class Quality { major, minor, diminished, augmented, sus2, sus4 };
    enum class Seventh { none, minor7, major7 };             // a flat 7th or a natural 7th
    enum class Upper { none, ninth, eleventh, thirteenth };  // with no 7th these are add9, add11, add13

    struct Chord
    {
        int root = 0; // pitch class: 0 = C ... 11 = B
        Quality quality = Quality::major;
        Seventh seventh = Seventh::none;
        Upper upper = Upper::none;
        int start = 0;            // in 16th-note steps
        int length = 16;          // in 16th-note steps

        // Voicing overrides from the chord editor. Left alone, chords voice themselves smoothly.
        int inversion = -1;       // -1 = smooth (automatic), else which chord note is lowest
        int octave = 0;           // move this chord up or down, -2 to +2 octaves
        bool spread = false;      // open the voicing out (second-lowest note up an octave)

        bool locked = false;      // New chords keeps it as it is (stage 9)

        std::vector<int> voicing; // the MIDI notes it plays, low to high

        bool sameHarmony (const Chord& other) const; // same root, quality, 7th and upper notes
        bool operator== (const Chord&) const = default;
    };

    struct Progression
    {
        Engine::Settings settings; // the settings it was written with (busyness isn't used)
        int scale = 1;             // the scale actually used (From mood resolved)
        juce::int64 seed = 0;
        bool edited = false;       // changed in the chord editor since it was written

        // Where it came from, for the chord strip: e.g. "Minor start", "Wistful, emotional"
        // and "V swapped for bVII". Empty for blank starts and older projects.
        juce::String patternName, feel, variation;

        // "Chord memory" (deep house): every chord is the first chord's shape moved to a
        // new root, so every note moves the same distance.
        bool sameShape = false;

        // Copy loop: how many chords the loop had when it was first copied, so later
        // copies repeat that loop and not your twists. 0 = never copied: all of them.
        int copiedLoop = 0;

        std::vector<Chord> chords;

        // Whole bars: the end of the last chord, rounded up to a bar line.
        // Bars is only the starting length; adding chords makes it longer.
        int totalSteps() const
        {
            if (chords.empty())
                return settings.bars * Engine::stepsPerBar;
            const int end = chords.back().start + chords.back().length;
            return ((end + Engine::stepsPerBar - 1) / Engine::stepsPerBar) * Engine::stepsPerBar;
        }

        bool isEmpty() const { return chords.empty(); }
    };

    std::vector<int> intervals (const Chord&);       // semitones above the root, low to high
    juce::String name (const Chord&);                 // e.g. "Am", "Fmaj7", "G7", "Cadd9", "Bm7b5"
    const std::vector<int>& parentScale (int scale);  // the 7-note scale chords are built from

    // Roman numeral for the chord in a key: "vi", "IV", "bVII", "ii dim", "Vsus"
    juce::String numeral (const Chord&, int key);

    // How many chords before the progression repeats (all of them if it never does)
    int loopLength (const Progression&);

    // The loop's numerals, e.g. "vi-IV-I-V". Long progressions end in "..."
    juce::String numerals (const Progression&);

    // What the chord strip says: numerals, name and any swap, e.g.
    // "I-bVII-vi-IV | Four chords, V swapped for bVII". Edited progressions show numerals only.
    juce::String describe (const Progression&);

    // Borrowed: the chord's root, 3rd or 5th is outside the scale (bVII or iv in a major key)
    bool isBorrowed (const Chord&, int key, int scale);

    // The Swap menu: chords that could take this chord's place.
    // Safe swaps are the key's own chords that share two notes with it, so they do the
    // same job. Twists are the borrowed chords songs use most, from the scales that
    // share the key note (modal interchange), each with how much it surprises.
    // Each option keeps the chord's length and voicing, and its 7th and 9th when those
    // notes fit the scale the new chord comes from.
    struct SwapOption
    {
        Chord chord;
        juce::String numeral, feel; // e.g. "bVII" and "Rock swagger"
        int surprise = 1;           // 1 = barely noticed, 2 = fresh, 3 = a real twist
        bool twist = false;         // borrowed from outside the key
        bool sameJob = false;       // shares two notes with the chord it replaces
    };
    std::vector<SwapOption> swapOptions (const Chord&, int key, int scale);

    // "●○○" to "●●●", for the Swap menu
    juce::String surpriseDots (int surprise);

    // Copy loop: repeat the progression so the ear settles into it, then twist a chord
    // near the end. Neither goes past maxBars; each returns false and changes nothing if
    // it would.
    constexpr int maxBars = 32;
    int loopToCopy (const Progression&);  // how many chords "the loop" is
    bool addLoop (Progression&);          // the loop once more on the end (4 -> 8 -> 12 bars)
    bool doubleEverything (Progression&); // everything again, twists included (4 -> 8 -> 16)

    // Chooses the notes for a chord so each note moves as little as possible from
    // the previous chord, like a keys player would. Empty previous = the first chord.
    // Honours the chord's inversion; spread and octave are applied separately (see revoice).
    std::vector<int> voice (const Chord& chord, const std::vector<int>& previous);

    // The chord's notes in pitch order within an octave: the order inversions count in
    std::vector<int> inversionOrder (const Chord& chord);

    // After an edit: chords follow each other with no gaps, and every chord is revoiced.
    // A chord's octave and spread change only that chord; the next one still moves
    // smoothly from where it would have been.
    void relayout (Progression&);
    void revoice (Progression&);

    // The chords that belong to the scale, for the "In key" menu: I, ii, iii...
    struct DiatonicOption
    {
        int root = 0;
        Quality quality = Quality::major;
        juce::String numeral; // e.g. "IV", "vi", "vii dim"
    };
    std::vector<DiatonicOption> diatonicChords (int key, int scale);

    Chord homeChord (int key, int scale); // the I (or i) chord, one bar long

    int bassNote (const Chord&); // the root, between C2 and B2 (MIDI 36 to 47)

    // The progression library suggestions start from (see the plan's Chord research tab)
    struct LibraryEntry
    {
        juce::String name, numerals, feel;
        bool minorKey = false;  // its home chord is minor
        int length = 4;         // chords in the loop
        bool sameShape = false;
    };
    std::vector<LibraryEntry> library();

    Progression generate (const Engine::Settings& settings, juce::int64 seed);

    // New chords with some locked (stage 9): the locked chords stay exactly as they are,
    // with the same number of chords and lengths. Each other chord is picked to move
    // well from the one before it into the next locked one (the research's move weights),
    // coloured by Style. A copied loop stays a loop: the first loop is rerolled, and the
    // copies follow it, apart from any locked chords in them.
    bool hasLockedChords (const Progression&);
    Progression reroll (const Progression& current, const Engine::Settings& settings, juce::int64 seed);

    // Changes whenever the chords or their timing do (not their voicing): so the window
    // can tell when a melody was written over different chords. Never 0.
    juce::int64 fingerprint (const Progression&);

    // As notes, for MIDI export and drawing
    std::vector<Engine::Note> chordNotes (const Progression&);
    std::vector<Engine::Note> bassNotes (const Progression&);
}
