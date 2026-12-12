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
            int bar = 0, phrase = 0;
            bool fixed = false;    // from a locked bar: kept exactly
            int pitch = 60, velocity = 100;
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

    Engine::Melody write (const Engine::Settings& settings, const Chords::Progression& chords, juce::int64 seed, const Engine::Melody* keep)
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

        // 3. What each bar is. Every two-bar phrase opens with the same bar (that's what
        //    makes the hook recognisable); its second bar is the question's, one of the two
        //    answers' (they take turns), or the ending. A one-bar last phrase is its own.
        enum Kind { opening = 0, questionEnd, answerEnd1, answerEnd2, ending, shortEnding, numKinds };
        const int bars = juce::jmax (1, total / Engine::stepsPerBar);
        std::vector<int> barKind ((size_t) bars, opening), barPhrase ((size_t) bars, 0);
        for (size_t p = 0; p < phrases.size(); ++p)
        {
            const auto& phrase = phrases[p];
            const auto first = (size_t) (phrase.start / Engine::stepsPerBar);
            barPhrase[first] = (int) p;
            if (phrase.steps <= Engine::stepsPerBar)
            {
                barKind[first] = shortEnding;
                continue;
            }
            barPhrase[first + 1] = (int) p;
            barKind[first + 1] = phrase.role == Role::question ? questionEnd
                               : phrase.role == Role::answer   ? (phrase.variant == 0 ? answerEnd1 : answerEnd2)
                                                               : ending;
        }

        // 4. Locked bars (stage 9) keep their notes exactly. The first locked bar of each
        //    kind also stands in for that kind everywhere else, so the hook echoes it.
        std::vector<bool> locked ((size_t) bars, false);
        std::vector<std::vector<Engine::Note>> lockedNotes ((size_t) bars);
        if (keep != nullptr)
        {
            for (int bar : keep->lockedBars)
                if (bar >= 0 && bar < bars && ! locked[(size_t) bar])
                {
                    locked[(size_t) bar] = true;
                    melody.lockedBars.push_back (bar);
                }
            for (const auto& note : keep->notes)
            {
                const int bar = note.start / Engine::stepsPerBar;
                if (bar >= 0 && bar < bars && locked[(size_t) bar])
                    lockedNotes[(size_t) bar].push_back (note);
            }
            std::sort (melody.lockedBars.begin(), melody.lockedBars.end());
        }

        std::vector<int> sourceBar ((size_t) numKinds, -1);
        for (int bar = 0; bar < bars; ++bar)
            if (locked[(size_t) bar] && ! lockedNotes[(size_t) bar].empty() && sourceBar[(size_t) barKind[(size_t) bar]] < 0)
                sourceBar[(size_t) barKind[(size_t) bar]] = bar;

        // 5. Rhythm for each kind of bar: from its locked bar, or new.
        //    Sparse melodies land on beat 1 of a phrase's second bar, busier ones on beat 3.
        const float density = 0.22f * std::pow (9.0f, busy);
        const int cadence = busy < 0.4f ? 0 : 8;
        std::vector<std::vector<int>> rhythm ((size_t) numKinds);
        rhythm[opening] = barRhythm (density, style, true, -1, rng);
        rhythm[questionEnd] = barRhythm (density, style, false, cadence, rng);
        rhythm[answerEnd1] = barRhythm (density, style, false, cadence, rng);
        rhythm[answerEnd2] = barRhythm (density, style, false, cadence, rng);
        rhythm[ending] = rhythm[answerEnd1];
        rhythm[shortEnding] = rhythm[answerEnd1];
        if (rhythm[shortEnding].front() != 0)
            rhythm[shortEnding].insert (rhythm[shortEnding].begin(), 0); // a one-bar ending starts on beat 1

        for (size_t kind = 0; kind < (size_t) numKinds; ++kind)
            if (sourceBar[kind] >= 0)
            {
                std::vector<int> starts;
                for (const auto& note : lockedNotes[(size_t) sourceBar[kind]])
                    starts.push_back (note.start % Engine::stepsPerBar);
                std::sort (starts.begin(), starts.end());
                starts.erase (std::unique (starts.begin(), starts.end()), starts.end());
                rhythm[kind] = starts;
            }

        // 6. The notes' slots: when, how long, and whether they must be chord notes
        const int maxLength = juce::roundToInt (juce::jmap (busy, 12.0f, 2.0f));
        std::vector<Slot> slots;
        for (int bar = 0; bar < bars; ++bar)
        {
            const auto b = (size_t) bar;
            if (locked[b])
            {
                for (const auto& note : lockedNotes[b])
                {
                    Slot slot;
                    slot.start = note.start;
                    slot.length = note.length;
                    slot.pitch = note.pitch;
                    slot.velocity = note.velocity;
                    slot.fixed = true;
                    slot.bar = bar;
                    slot.phrase = barPhrase[b];
                    slot.harmony = harmonyAt (note.start);
                    slots.push_back (slot);
                }
                continue;
            }

            for (int offset : rhythm[(size_t) barKind[b]])
            {
                Slot slot;
                slot.start = bar * Engine::stepsPerBar + offset;
                slot.bar = bar;
                slot.phrase = barPhrase[b];
                slot.harmony = harmonyAt (slot.start);
                slots.push_back (slot);
            }
        }

        std::stable_sort (slots.begin(), slots.end(), [] (const Slot& a, const Slot& c) { return a.start < c.start; });
        slots.erase (std::unique (slots.begin(), slots.end(), [] (const Slot& a, const Slot& c) { return a.start == c.start; }), slots.end());

        for (size_t i = 0; i < slots.size(); ++i)
        {
            auto& slot = slots[i];
            const auto& phrase = phrases[(size_t) slot.phrase];
            const int next = i + 1 < slots.size() ? slots[i + 1].start : total;

            if (slot.fixed)
            {
                slot.length = juce::jlimit (1, juce::jmax (1, next - slot.start), slot.length);
                continue;
            }

            slot.phraseEnd = i + 1 == slots.size() || slots[i + 1].phrase != slot.phrase;
            const int phraseEnd = phrase.start + phrase.steps;
            slot.length = juce::jmax (1, slot.phraseEnd ? juce::jmin (16, phraseEnd - slot.start, next - slot.start)
                                                        : juce::jmin (maxLength, next - slot.start));
            const int position = slot.start % Engine::stepsPerBar;
            const bool newChord = i == 0 || slots[i - 1].harmony != slot.harmony;
            slot.strong = position == 0 || position == 8 || slot.length >= 4 || newChord || slot.phraseEnd;
        }

        // 7. Pitches
        const int home = pitchClass (key);
        const auto& scaleNotes = Engine::scaleIntervals (chords.scale);
        const int third = pitchClass (key + (contains (scaleNotes, 4) ? 4 : 3));
        const int fifth = pitchClass (key + 7);

        const auto allowed = [&] (const Slot& slot) -> const std::vector<int>& {
            const auto& h = harmonies[(size_t) slot.harmony];
            return slot.strong && ! h.strongPitches.empty() ? h.strongPitches : h.weakPitches;
        };

        // Each repeating kind's pitches, from its locked bar or the first time it's written
        std::vector<std::vector<int>> remembered ((size_t) numKinds);
        for (size_t kind = 0; kind < (size_t) numKinds; ++kind)
            if (sourceBar[kind] >= 0)
                for (const auto& note : lockedNotes[(size_t) sourceBar[kind]])
                    remembered[kind].push_back (note.pitch);

        int hookStart = remembered[opening].empty() ? -1 : remembered[opening].front(); // the hook's first note

        // A fresh note: near the phrase's shape, mostly by step from the last note,
        // turning back after a leap, chord notes (the triad first) on strong beats
        const auto freshNote = [&] (const Slot& slot, int previous, int lastMove) {
            const auto& phrase = phrases[(size_t) slot.phrase];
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

        // Bar by bar: locked notes as they are; a kind heard before comes back, bent to the
        // chords under it (the hook, each answer); anything new is written fresh
        int previous = -1, lastMove = 0;
        for (size_t i = 0; i < slots.size();)
        {
            const int bar = slots[i].bar;
            size_t end = i;
            while (end < slots.size() && slots[end].bar == bar)
                ++end;

            const auto kind = (size_t) barKind[(size_t) bar];
            const bool repeats = kind != (size_t) ending && kind != (size_t) shortEnding;
            auto& memory = remembered[kind];
            const bool firstTime = memory.empty();

            for (size_t k = 0; i + k < end; ++k)
            {
                auto& slot = slots[i + k];
                int pitch;
                if (slot.fixed)
                    pitch = slot.pitch;
                else if (repeats && ! firstTime && k < memory.size())
                    pitch = bend (allowed (slot), memory[k], previous);
                else
                    pitch = freshNote (slot, previous, lastMove);

                if (repeats && firstTime)
                    memory.push_back (pitch);
                if (kind == (size_t) opening && hookStart < 0)
                    hookStart = pitch;

                slot.pitch = pitch;
                lastMove = previous < 0 ? 0 : pitch - previous;
                previous = pitch;
            }
            i = end;
        }

        // The very end lands home when the last chord has the home note (unless it's locked)
        if (! slots.empty() && ! slots.back().fixed)
        {
            const auto& lastHarmony = harmonies[(size_t) slots.back().harmony];
            if (contains (lastHarmony.palette, home) && contains (lastHarmony.tones, home))
            {
                std::vector<int> homes;
                for (int pitch : lastHarmony.weakPitches)
                    if (pitchClass (pitch) == home)
                        homes.push_back (pitch);
                const int before = slots.size() > 1 ? slots[slots.size() - 2].pitch : (int) base;
                slots.back().pitch = nearest (homes, before);
            }
        }

        for (const auto& slot : slots)
        {
            Engine::Note note;
            note.start = slot.start;
            note.length = slot.length;
            note.pitch = slot.pitch;
            note.velocity = slot.fixed ? slot.velocity : slot.phraseEnd ? 90 : velocityFor (slot.start % Engine::stepsPerBar);
            melody.notes.push_back (note);
        }
        return melody;
    }
}
