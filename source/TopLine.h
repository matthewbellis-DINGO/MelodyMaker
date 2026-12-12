#pragma once

#include "ChordEngine.h"

// The melody over the chords (stage 7). Plain code, no UI; the same settings, chords
// and seed always give the same melody.
//
// It's written in two-bar phrases that ask and answer, like a song's hook:
//   question - the hook: ends up in the air, on a chord note that isn't home
//   answer   - starts like the hook, then goes somewhere new and lands lower, nearer home
// The hook comes back every time round; the answers take turns between two endings,
// and the very last one ends on the key's home note when the chord allows.
// Notes on beats 1 and 3, notes held a beat or longer and the first note over a new chord
// are chord notes; the rest move mostly by step between them. Over a twist (a borrowed
// chord) the melody uses the twist's own notes, so it follows the surprise.
namespace TopLine
{
    // As long as the chords, in their key and scale. Busyness sets how many notes,
    // Mood how high and how wide, Style the rhythm (House pushes the off-beats).
    // With keep (stage 9): keep's locked bars stay note for note, and the first locked bar
    // of each kind (the hook's opening, a question's or answer's ending) stands in for
    // that kind wherever it comes back.
    Engine::Melody write (const Engine::Settings& settings, const Chords::Progression& chords, juce::int64 seed,
                          const Engine::Melody* keep = nullptr);

    // The pitch classes (0 = C) a melody note may use over a chord, and the chord's own
    // notes (triad, 7th and 9th). Over a chord with notes from outside the scale, those
    // notes replace the scale notes that would clash with them.
    std::vector<int> palette (const Chords::Chord& chord, int key, int scale);
    std::vector<int> chordTones (const Chords::Chord& chord);
}
