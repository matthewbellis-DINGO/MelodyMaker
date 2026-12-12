#include "MelodyEngine.h"

namespace Engine
{
    namespace
    {
        // Melodies are written between G3 and G5 (MIDI 55 to 79), around middle C.
        // The Octave setting moves them from there.
        constexpr int rangeLow = 55;
        constexpr int rangeHigh = 79;

        // How likely each 16th step of a bar is to start a note
        float stepWeight (int positionInBar)
        {
            if (positionInBar == 0 || positionInBar == 8)
                return 1.0f; // beats 1 and 3
            if (positionInBar % 4 == 0)
                return 0.7f; // beats 2 and 4
            if (positionInBar % 2 == 0)
                return 0.45f; // the other 8th notes
            return 0.2f;      // 16th notes
        }

        // A little louder on the beat
        int velocityFor (int positionInBar)
        {
            if (positionInBar == 0 || positionInBar == 8)
                return 100;
            if (positionInBar % 4 == 0)
                return 90;
            return 80;
        }

        // How far the next note moves, in scale steps: mostly small, now and then a leap.
        // (Stage 8 replaces this with proper phrase shaping.)
        int pickMove (juce::Random& rng)
        {
            const float r = rng.nextFloat();
            int size = 4 + rng.nextInt (2);
            if (r < 0.10f)
                size = 0;
            else if (r < 0.60f)
                size = 1;
            else if (r < 0.85f)
                size = 2;
            else if (r < 0.95f)
                size = 3;
            return rng.nextBool() ? size : -size;
        }

        int pitchClass (int pitch, int key)
        {
            return ((pitch - key) % 12 + 12) % 12;
        }
    }

    const std::vector<int>& scaleIntervals (int scaleIndex)
    {
        // Same order as Params::scaleChoices
        static const std::vector<std::vector<int>> scales {
            { 0, 2, 4, 5, 7, 9, 11 }, // From mood: not a scale itself, falls back to major
            { 0, 2, 4, 5, 7, 9, 11 }, // Major
            { 0, 2, 4, 7, 9 },        // Major pentatonic
            { 0, 2, 4, 6, 7, 9, 11 }, // Lydian
            { 0, 2, 4, 5, 7, 9, 10 }, // Mixolydian
            { 0, 2, 3, 5, 7, 8, 10 }, // Natural minor
            { 0, 3, 5, 7, 10 },       // Minor pentatonic
            { 0, 2, 3, 5, 7, 8, 11 }, // Harmonic minor
            { 0, 2, 3, 5, 7, 9, 10 }, // Dorian
            { 0, 1, 3, 5, 7, 8, 10 }, // Phrygian
            { 0, 3, 5, 6, 7, 10 },    // Blues
        };

        return scales[(size_t) juce::jlimit (0, (int) scales.size() - 1, scaleIndex)];
    }

    int scaleForMood (int mood, juce::int64 seed)
    {
        // Euphoric: major or major pentatonic. Dark: natural minor or Phrygian.
        // Dreamy: Dorian or Lydian.
        static const int choices[3][2] = { { 1, 2 }, { 5, 9 }, { 8, 3 } };

        juce::Random rng (mixSeed (seed, 2));
        return choices[juce::jlimit (0, 2, mood)][rng.nextBool() ? 1 : 0];
    }

    bool isInScale (int pitch, int key, int scaleIndex)
    {
        const auto& intervals = scaleIntervals (scaleIndex);
        return std::find (intervals.begin(), intervals.end(), pitchClass (pitch, key)) != intervals.end();
    }

    Melody generate (const Settings& settings, juce::int64 seed)
    {
        Melody melody;
        melody.settings = settings;
        melody.seed = seed;
        melody.scale = settings.scaleChoice == 0 ? scaleForMood (settings.mood, seed)
                                                 : juce::jlimit (1, numScaleChoices - 1, settings.scaleChoice);
        melody.lowestPitch = rangeLow;
        melody.highestPitch = rangeHigh;

        juce::Random rng (mixSeed (seed, 1));
        const int bars = juce::jmax (1, settings.bars);
        const int totalSteps = bars * stepsPerBar;
        const float busy = juce::jlimit (0.0f, 1.0f, settings.busyness);

        // 1. Rhythm: busyness sets the chance of a note starting on each step,
        //    and beats 1 and 3 get the best chance. Every melody starts on beat 1,
        //    and no bar is left empty.
        const float density = 0.22f * std::pow (9.0f, busy); // about 1.5 notes a bar at 0%, 12 at 100%
        std::vector<int> starts;

        for (int bar = 0; bar < bars; ++bar)
        {
            const auto countBefore = starts.size();

            for (int position = 0; position < stepsPerBar; ++position)
            {
                const int step = bar * stepsPerBar + position;
                const bool isFirstStep = step == 0;

                if (isFirstStep || rng.nextFloat() < juce::jmin (1.0f, stepWeight (position) * density))
                    starts.push_back (step);
            }

            if (starts.size() == countBefore)
                starts.push_back (bar * stepsPerBar);
        }

        // 2. Lengths: each note lasts until the next one, up to a limit.
        //    Low busyness allows long notes (3 beats), high busyness keeps them short.
        const int maxLength = juce::roundToInt (juce::jmap (busy, 12.0f, 2.0f));

        // 3. Pitches: only notes in the scale, starting on the root, moving mostly by small steps
        std::vector<int> pitches;
        for (int pitch = rangeLow; pitch <= rangeHigh; ++pitch)
            if (isInScale (pitch, settings.key, melody.scale))
                pitches.push_back (pitch);

        int index = 0;
        for (size_t i = 0; i < pitches.size(); ++i)
        {
            if (pitches[i] >= 60 && pitchClass (pitches[i], settings.key) == 0)
            {
                index = (int) i;
                break;
            }
        }

        const int lastIndex = (int) pitches.size() - 1;

        for (size_t i = 0; i < starts.size(); ++i)
        {
            const int start = starts[i];
            const int next = i + 1 < starts.size() ? starts[i + 1] : totalSteps;

            if (i > 0)
            {
                index += pickMove (rng);

                // Bounce off the edges of the range
                if (index < 0)
                    index = -index;
                if (index > lastIndex)
                    index = 2 * lastIndex - index;
                index = juce::jlimit (0, lastIndex, index);
            }

            Note note;
            note.start = start;
            note.length = juce::jmax (1, juce::jmin (next - start, maxLength));
            note.pitch = pitches[(size_t) index];
            note.velocity = velocityFor (start % stepsPerBar);
            melody.notes.push_back (note);
        }

        return melody;
    }
    void keepLockedBars (Melody& fresh, const Melody& old)
    {
        const int bars = fresh.totalSteps() / stepsPerBar;
        fresh.lockedBars.clear();
        for (int bar : old.lockedBars)
            if (bar >= 0 && bar < bars && ! fresh.isBarLocked (bar))
                fresh.lockedBars.push_back (bar);
        std::sort (fresh.lockedBars.begin(), fresh.lockedBars.end());
        if (fresh.lockedBars.empty())
            return;

        std::vector<Note> notes;
        for (const auto& note : fresh.notes)
            if (! fresh.isBarLocked (note.start / stepsPerBar))
                notes.push_back (note);
        for (const auto& note : old.notes)
            if (fresh.isBarLocked (note.start / stepsPerBar))
                notes.push_back (note);

        std::stable_sort (notes.begin(), notes.end(), [] (const Note& a, const Note& b) { return a.start < b.start; });
        for (size_t i = 0; i < notes.size(); ++i)
        {
            const int next = i + 1 < notes.size() ? notes[i + 1].start : fresh.totalSteps();
            notes[i].length = juce::jlimit (1, juce::jmax (1, next - notes[i].start), notes[i].length);
        }
        fresh.notes = std::move (notes);
    }
}
