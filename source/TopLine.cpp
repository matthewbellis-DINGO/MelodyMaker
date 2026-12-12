#include "TopLine.h"

namespace TopLine
{
    namespace
    {
        // Same range as the first melody engine: G3 to G5, moved by the Octave setting
        constexpr int rangeLow = 55;
        constexpr int rangeHigh = 79;
        constexpr int phraseSteps = 2 * Engine::stepsPerBar;

        int pitchClass (int pitch) { return ((pitch % 12) + 12) % 12; }

        bool contains (const std::vector<int>& list, int value)
        {
            return std::find (list.begin(), list.end(), value) != list.end();
        }

        // How likely each 16th step of a bar is to start a note, by Style
        float stepWeight (int position, int style)
        {
            const bool beatOneOrThree = position == 0 || position == 8;
            const bool beat = position % 4 == 0;
            const bool eighth = position % 2 == 0;

            switch (style)
            {
                case 1:
                case 2: return beatOneOrThree ? 0.9f : beat ? 0.5f : eighth ? 0.75f : 0.2f; // House: the off-beat 8ths push
                case 3: return beatOneOrThree ? 1.0f : eighth ? 0.8f : 0.15f;                // Trance: driving 8ths
                default: return beatOneOrThree ? 1.0f : beat ? 0.7f : eighth ? 0.45f : 0.2f; // Pop: on the beat
            }
        }

        int velocityFor (int position)
        {
            if (position == 0 || position == 8)
                return 100;
            return position % 4 == 0 ? 90 : 80;
        }

        // One bar's note starts (0 to 15). The first bar of a phrase starts on beat 1.
        // A cadence bar stops at its cadence step: the phrase's last note, held to the end.
        std::vector<int> barRhythm (float density, int style, bool firstBar, int cadence, juce::Random& rng)
        {
            std::vector<int> starts;
            const int end = cadence >= 0 ? cadence : Engine::stepsPerBar;
            for (int position = 0; position < end; ++position)
            {
                const bool chosen = rng.nextFloat() < juce::jmin (1.0f, stepWeight (position, style) * density);
                if ((firstBar && position == 0) || chosen)
                    starts.push_back (position);
            }
            if (cadence >= 0)
                starts.push_back (cadence);
            if (starts.empty())
                starts.push_back (0);
            return starts;
        }

        enum class Role { question, answer, last };

        struct Phrase
        {
            int start = 0, steps = phraseSteps;
            Role role = Role::question;
            int variant = 0; // which answer: they take turns
        };

        struct Slot
        {
            int start = 0, length = 1;
            bool strong = false;   // must be a chord note
            bool phraseEnd = false;
            int harmony = 0;       // index into the chords
        };

        struct Harmony
        {
            std::vector<int> triad, tones, palette;
            std::vector<int> strongPitches, weakPitches; // MIDI pitches in range
        };

        // Shape of the line through a phrase: up then down. A question stays up, an answer
        // comes back down to where it started.
        float contour (Role role, float t, float base, float height)
        {
            const float curve = role == Role::question ? std::sin (juce::MathConstants<float>::pi * 0.85f * t)
                                                       : std::sin (juce::MathConstants<float>::pi * t) * 0.8f;
            return base + height * curve;
        }

        float intervalWeight (int semitones)
        {
            // Steps first, then 3rds, then 4ths and 5ths; no tritones, nothing past an octave
            static const float weights[] = { 0.45f, 1.0f, 1.0f, 0.6f, 0.6f, 0.3f, 0.04f, 0.25f, 0.1f, 0.08f, 0.03f, 0.02f, 0.06f };
            const int size = std::abs (semitones);
            return size <= 12 ? weights[size] : 0.0f;
        }

        float bell (float distance, float width)
        {
            return std::exp (-(distance * distance) / (2.0f * width * width));
        }

        template <typename Weight>
        int pickWeighted (const std::vector<int>& options, Weight weight, juce::Random& rng)
        {
            std::vector<float> weights;
            float total = 0.0f;
            for (int option : options)
            {
                const float w = juce::jmax (0.0f, weight (option));
                weights.push_back (w * w); // squared: the likeliest moves win more often, so lines sing rather than wander
                total += weights.back();
            }
            if (options.empty())
                return 60;
            if (total <= 0.0f)
                return options[(size_t) rng.nextInt ((int) options.size())];

            float r = rng.nextFloat() * total;
            for (size_t i = 0; i < options.size(); ++i)
            {
                r -= weights[i];
                if (r <= 0.0f)
                    return options[i];
            }
            return options.back();
        }

        // The nearest allowed pitch: how the hook bends to fit a different chord
        int nearest (const std::vector<int>& options, int pitch)
        {
            int best = options.empty() ? pitch : options.front();
            for (int option : options)
                if (std::abs (option - pitch) < std::abs (best - pitch))
                    best = option;
            return best;
        }

        // ...and if bending it would leap more than an octave from the note before,
        // the same note an octave nearer
        int bend (const std::vector<int>& options, int pitch, int previous)
        {
            const int fitted = nearest (options, pitch);
            if (previous < 0 || std::abs (fitted - previous) <= 12)
                return fitted;
            const int octave = fitted + (fitted > previous ? -12 : 12);
            return contains (options, octave) ? octave : fitted;
        }
    }

    std::vector<int> chordTones (const Chords::Chord& chord)
    {
        std::vector<int> tones;
        for (int interval : Chords::intervals (chord))
            if (interval <= 14) // triad, 7th and 9th; 11ths and 13ths clash too easily
                tones.push_back (pitchClass (chord.root + interval));
        return tones;
    }

    std::vector<int> palette (const Chords::Chord& chord, int key, int scale)
    {
        std::vector<int> notes;
        for (int interval : Engine::scaleIntervals (scale))
            notes.push_back (pitchClass (key + interval));

        const auto tones = chordTones (chord);
        std::vector<int> outside;
        for (int tone : tones)
            if (! contains (notes, tone))
                outside.push_back (tone);

        if (outside.empty())
            return notes;

        // A twist: its own notes replace the scale notes a semitone either side of them,
        // and nothing sits a semitone above one of its notes (the harshest clash)
        std::vector<int> result;
        for (int note : notes)
        {
            bool clashes = false;
            for (int tone : outside)
                clashes = clashes || pitchClass (note - tone) == 1 || pitchClass (tone - note) == 1;
            for (int tone : tones)
                clashes = clashes || pitchClass (note - tone) == 1;
            if (! clashes)
                result.push_back (note);
        }
        for (int tone : tones)
            if (! contains (result, tone))
                result.push_back (tone);
        std::sort (result.begin(), result.end());
        return result;
    }

    Engine::Melody write (const Engine::Settings& settings, const Chords::Progression& chords, juce::int64 seed)
    {
        Engine::Melody melody;
        melody.settings = settings;
        melody.seed = seed;
        melody.scale = chords.scale;
        melody.lowestPitch = rangeLow;
        melody.highestPitch = rangeHigh;
        melody.steps = chords.totalSteps();
        melody.overChords = Chords::fingerprint (chords);

        if (chords.isEmpty())
            return melody;

        const int key = chords.settings.key;
        const int total = melody.steps;
        const float busy = juce::jlimit (0.0f, 1.0f, settings.busyness);
        const int style = juce::jlimit (0, 3, settings.style);
        const int mood = juce::jlimit (0, 2, settings.mood);
        juce::Random rng (Engine::mixSeed (seed, 5));

        // Mood: where the line sits and how far it climbs (Euphoric high and wide,
        // Dark low and close, Dreamy in between)
        const float base = mood == 0 ? 67.0f : mood == 1 ? 62.0f : 65.0f;
        const float height = mood == 0 ? 7.0f : mood == 1 ? 4.0f : 5.0f;
        const float colourWeight = mood == 2 ? 0.9f : 0.5f; // 7ths and 9ths on strong beats

        // 1. What each chord allows
        std::vector<Harmony> harmonies;
        for (const auto& chord : chords.chords)
        {
            Harmony h;
            const auto intervals = Chords::intervals (chord); // sorted: the triad comes first
            for (size_t i = 0; i < 3 && i < intervals.size(); ++i)
                h.triad.push_back (pitchClass (chord.root + intervals[i]));
            h.tones = chordTones (chord);
            h.palette = palette (chord, key, chords.scale);

            std::vector<int> strongClasses;
            for (int tone : h.tones)
                if (contains (h.palette, tone))
                    strongClasses.push_back (tone);

            for (int pitch = rangeLow; pitch <= rangeHigh; ++pitch)
            {
                if (contains (strongClasses, pitchClass (pitch)))
                    h.strongPitches.push_back (pitch);
                if (contains (h.palette, pitchClass (pitch)))
                    h.weakPitches.push_back (pitch);
            }
            harmonies.push_back (std::move (h));
        }

        const auto harmonyAt = [&] (int step) {
            for (size_t i = 0; i < chords.chords.size(); ++i)
                if (step >= chords.chords[i].start && step < chords.chords[i].start + chords.chords[i].length)
                    return (int) i;
            return (int) chords.chords.size() - 1;
        };

        // 2. Phrases: two bars each, question then answer. The last phrase is always the ending.
        std::vector<Phrase> phrases;
        int answers = 0;
        for (int start = 0; start < total; start += phraseSteps)
        {
            Phrase phrase;
            phrase.start = start;
            phrase.steps = juce::jmin (phraseSteps, total - start);
            phrase.role = (phrases.size() % 2 == 0) ? Role::question : Role::answer;
            if (phrase.role == Role::answer)
                phrase.variant = answers++ % 2;
            phrases.push_back (phrase);
        }
        phrases.back().role = Role::last;
        phrases.back().variant = 0;

        // 3. Rhythm. One opening bar shared by every phrase (that's what makes the hook
        //    recognisable), and a second bar each for the question and the two answers.
        //    Sparse melodies land on beat 1 of the second bar, busier ones on beat 3.
        const float density = 0.22f * std::pow (9.0f, busy);
        const int cadence = busy < 0.4f ? 0 : 8;
        const auto opening = barRhythm (density, style, true, -1, rng);
        const std::vector<std::vector<int>> endings { barRhythm (density, style, false, cadence, rng),  // question
                                                      barRhythm (density, style, false, cadence, rng),  // answer 1
                                                      barRhythm (density, style, false, cadence, rng) }; // answer 2
        const int maxLength = juce::roundToInt (juce::jmap (busy, 12.0f, 2.0f));

        std::vector<Slot> slots;
        std::vector<size_t> phraseFirstSlot;
        for (const auto& phrase : phrases)
        {
            phraseFirstSlot.push_back (slots.size());

            std::vector<int> starts;
            if (phrase.steps <= Engine::stepsPerBar)
            {
                if (endings[1].front() != 0)
                    starts.push_back (phrase.start); // a one-bar ending: the answer's landing bar, from beat 1
                for (int s : endings[1])
                    starts.push_back (phrase.start + s);
            }
            else
            {
                const auto& second = phrase.role == Role::question ? endings[0] : endings[(size_t) (1 + phrase.variant)];
                for (int s : opening)
                    starts.push_back (phrase.start + s);
                for (int s : second)
                    starts.push_back (phrase.start + Engine::stepsPerBar + s);
            }

            const int end = phrase.start + phrase.steps;
            for (size_t i = 0; i < starts.size(); ++i)
            {
                Slot slot;
                slot.start = starts[i];
                slot.phraseEnd = i + 1 == starts.size();
                const int next = slot.phraseEnd ? end : starts[i + 1];
                slot.length = juce::jmax (1, slot.phraseEnd ? juce::jmin (16, next - slot.start) : juce::jmin (maxLength, next - slot.start));
                slot.harmony = harmonyAt (slot.start);

                const int position = slot.start % Engine::stepsPerBar;
                const bool newChord = slots.empty() || slots.back().harmony != slot.harmony;
                slot.strong = position == 0 || position == 8 || slot.length >= 4 || newChord || slot.phraseEnd;
                slots.push_back (slot);
            }
        }

        // 4. Pitches
        std::vector<int> pitches (slots.size(), 60);
        const int home = pitchClass (key);
        const auto& scaleNotes = Engine::scaleIntervals (chords.scale);
        const int third = pitchClass (key + (contains (scaleNotes, 4) ? 4 : 3));
        const int fifth = pitchClass (key + 7);

        const auto allowed = [&] (const Slot& slot) -> const std::vector<int>& {
            const auto& h = harmonies[(size_t) slot.harmony];
            return slot.strong && ! h.strongPitches.empty() ? h.strongPitches : h.weakPitches;
        };

        int hookStart = -1; // the hook's first note, once written

        // A fresh note: near the phrase's shape, mostly by step from the last note,
        // turning back after a leap, chord notes (the triad first) on strong beats
        const auto freshNote = [&] (size_t index, int previous, int lastMove, const Phrase& phrase) {
            const auto& slot = slots[index];
            const auto& h = harmonies[(size_t) slot.harmony];
            const float t = (float) (slot.start - phrase.start) / (float) juce::jmax (1, phrase.steps - 1);
            const float target = contour (phrase.role, t, base, height);

            return pickWeighted (allowed (slot), [&] (int pitch) {
                const int move = pitch - previous;
                float w = previous < 0 ? bell ((float) pitch - base, 3.0f) : intervalWeight (move) * bell ((float) pitch - target, 4.0f);

                if (previous >= 0 && std::abs (lastMove) >= 5 && move != 0)
                {
                    if ((move > 0) == (lastMove > 0))
                        w *= 0.2f; // after a leap, turn back
                    else if (std::abs (move) <= 2)
                        w *= 1.8f;
                }

                const int pc = pitchClass (pitch);
                if (slot.strong && ! contains (h.triad, pc))
                    w *= colourWeight;

                if (slot.phraseEnd)
                {
                    // The next phrase starts with the hook: don't end too far from it
                    if (phrase.role != Role::last && hookStart >= 0)
                        w *= bell ((float) (pitch - hookStart), 5.0f);

                    if (phrase.role == Role::question)
                        w *= pc == home ? 0.15f : (pc == third || pc == fifth) ? 1.4f : 1.0f; // stays open
                    else if (phrase.role == Role::answer)
                        w *= pc == home ? 3.0f : (pc == third || pc == fifth) ? 1.5f : 0.7f;  // nearer home
                    else
                        w *= pc == home ? 12.0f : (pc == third || pc == fifth) ? 1.5f : 0.4f; // home
                }
                return w;
            }, rng);
        };

        // The hook: the first phrase, written fresh. Later phrases bend it to their chords.
        const size_t hookEnd = phrases.size() > 1 ? phraseFirstSlot[1] : slots.size();
        int previous = -1, lastMove = 0;
        for (size_t i = 0; i < hookEnd; ++i)
        {
            pitches[i] = freshNote (i, previous, lastMove, phrases[0]);
            if (i == 0)
                hookStart = pitches[0];
            lastMove = previous < 0 ? 0 : pitches[i] - previous;
            previous = pitches[i];
        }

        size_t openingNotes = 0;
        for (size_t i = 0; i < hookEnd; ++i)
            if (slots[i].start < Engine::stepsPerBar)
                ++openingNotes;

        std::vector<int> answerEnding[2]; // each answer's second bar, kept so it comes back the same

        for (size_t p = 1; p < phrases.size(); ++p)
        {
            const auto& phrase = phrases[p];
            const size_t first = phraseFirstSlot[p];
            const size_t end = p + 1 < phrases.size() ? phraseFirstSlot[p + 1] : slots.size();
            const bool twoBars = phrase.steps > Engine::stepsPerBar;

            for (size_t i = first; i < end; ++i)
            {
                const size_t k = i - first;
                const bool inOpening = twoBars && k < openingNotes;
                const bool repeatsHook = phrase.role == Role::question && k < hookEnd;

                if (inOpening || repeatsHook)
                {
                    pitches[i] = bend (allowed (slots[i]), pitches[k], previous); // the hook again, fitted to these chords
                }
                else
                {
                    const size_t e = k - (twoBars ? openingNotes : 0);
                    auto& kept = answerEnding[(size_t) phrase.variant];
                    if (phrase.role == Role::answer && e < kept.size())
                        pitches[i] = bend (allowed (slots[i]), kept[e], previous);
                    else
                        pitches[i] = freshNote (i, previous, lastMove, phrase);

                    if (phrase.role == Role::answer && e >= kept.size())
                        kept.push_back (pitches[i]);
                }

                lastMove = previous < 0 ? 0 : pitches[i] - previous;
                previous = pitches[i];
            }
        }

        // The very end lands home when the last chord has the home note
        const auto& lastHarmony = harmonies[(size_t) slots.back().harmony];
        if (contains (lastHarmony.palette, home) && contains (lastHarmony.tones, home))
        {
            std::vector<int> homes;
            for (int pitch : lastHarmony.weakPitches)
                if (pitchClass (pitch) == home)
                    homes.push_back (pitch);
            const int before = slots.size() > 1 ? pitches[pitches.size() - 2] : (int) base;
            pitches.back() = nearest (homes, before);
        }

        for (size_t i = 0; i < slots.size(); ++i)
        {
            Engine::Note note;
            note.start = slots[i].start;
            note.length = slots[i].length;
            note.pitch = pitches[i];
            note.velocity = slots[i].phraseEnd ? 90 : velocityFor (slots[i].start % Engine::stepsPerBar);
            melody.notes.push_back (note);
        }
        return melody;
    }
}
