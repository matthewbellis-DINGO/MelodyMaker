#include "ChordEngine.h"

namespace Chords
{
    namespace
    {
        using Pattern = std::vector<int>; // scale degrees, 1 = the root chord

        // Real progressions from pop and dance music, by scale family
        const std::vector<Pattern> majorPatterns {
            { 1, 5, 6, 4 }, // I  V  vi IV
            { 6, 4, 1, 5 }, // vi IV I  V
            { 1, 6, 4, 5 }, // I  vi IV V
            { 4, 1, 5, 6 }, // IV I  V  vi
            { 1, 4, 6, 5 }, // I  IV vi V
            { 4, 5, 3, 6 }, // IV V  iii vi
            { 1, 4, 1, 5 }, // I  IV I  V
            { 1, 3, 4, 5 }, // I  iii IV V
        };

        const std::vector<Pattern> minorPatterns {
            { 1, 6, 3, 7 }, // i  VI III VII
            { 1, 7, 6, 7 }, // i  VII VI VII
            { 1, 6, 7, 1 }, // i  VI VII i
            { 1, 4, 6, 5 }, // i  iv VI v
            { 6, 7, 1, 1 }, // VI VII i i
            { 1, 4, 7, 3 }, // i  iv VII III
            { 1, 3, 7, 4 }, // i  III VII iv
            { 4, 6, 1, 7 }, // iv VI i  VII
        };

        // Progressions that show off each mode's colour (used most by Dreamy)
        const std::vector<Pattern>& modePatterns (int parent)
        {
            static const std::vector<Pattern> none {};
            static const std::vector<Pattern> lydian { { 1, 2, 1, 2 }, { 1, 2, 6, 5 }, { 1, 2, 3, 2 } };
            static const std::vector<Pattern> mixolydian { { 1, 7, 4, 1 }, { 1, 7, 4, 4 }, { 4, 7, 1, 1 } };
            static const std::vector<Pattern> dorian { { 1, 4, 1, 4 }, { 1, 7, 4, 1 }, { 1, 4, 3, 7 } };
            static const std::vector<Pattern> phrygian { { 1, 2, 1, 2 }, { 1, 2, 7, 1 }, { 1, 6, 2, 1 } };
            static const std::vector<Pattern> harmonicMinor { { 1, 4, 5, 1 }, { 1, 6, 4, 5 }, { 6, 4, 5, 1 } };

            switch (parent)
            {
                case 3: return lydian;
                case 4: return mixolydian;
                case 8: return dorian;
                case 9: return phrygian;
                case 7: return harmonicMinor;
                default: return none;
            }
        }

        int parentIndex (int scale)
        {
            // Pentatonics and blues borrow their parent scale's chords
            switch (scale)
            {
                case 2: return 1;  // major pentatonic -> major
                case 6: return 5;  // minor pentatonic -> natural minor
                case 10: return 5; // blues -> natural minor
                case 0: return 1;
                default: return juce::jlimit (1, Engine::numScaleChoices - 1, scale);
            }
        }

        // Semitones above the key for a scale degree (0-based, can go past the octave)
        int degreeOffset (const std::vector<int>& scale, int degree)
        {
            return scale[(size_t) (degree % 7)] + 12 * (degree / 7);
        }

        struct DiatonicChord
        {
            int rootOffset = 0; // semitones above the key
            Quality quality = Quality::major;
            bool hasMinor7 = false, hasMajor7 = false, hasNinth = false, hasFourth = false, hasSecond = false;
        };

        DiatonicChord diatonicChord (const std::vector<int>& scale, int degree)
        {
            const int d = degree - 1;
            DiatonicChord c;
            c.rootOffset = degreeOffset (scale, d);
            const int third = degreeOffset (scale, d + 2) - c.rootOffset;
            const int fifth = degreeOffset (scale, d + 4) - c.rootOffset;
            const int seventh = degreeOffset (scale, d + 6) - c.rootOffset;
            const int ninth = degreeOffset (scale, d + 8) - c.rootOffset;
            const int fourth = degreeOffset (scale, d + 3) - c.rootOffset;
            const int second = degreeOffset (scale, d + 1) - c.rootOffset;

            if (third == 4 && fifth == 7)
                c.quality = Quality::major;
            else if (third == 3 && fifth == 7)
                c.quality = Quality::minor;
            else if (third == 3 && fifth == 6)
                c.quality = Quality::diminished;
            else
                c.quality = Quality::augmented;

            c.hasMinor7 = seventh == 10;
            c.hasMajor7 = seventh == 11;
            c.hasNinth = ninth == 14;
            c.hasFourth = fourth == 5;
            c.hasSecond = second == 2;
            return c;
        }

        bool patternWorks (const std::vector<int>& scale, const Pattern& pattern)
        {
            // Suggestions stick to major and minor chords
            for (int degree : pattern)
            {
                const auto q = diatonicChord (scale, degree).quality;
                if (q != Quality::major && q != Quality::minor)
                    return false;
            }
            return true;
        }

        double average (const std::vector<int>& notes)
        {
            double sum = 0.0;
            for (int n : notes)
                sum += n;
            return notes.empty() ? 60.0 : sum / (double) notes.size();
        }

        int pitchClass (int pitch)
        {
            return ((pitch % 12) + 12) % 12;
        }
    }

    bool Chord::sameHarmony (const Chord& other) const
    {
        return root == other.root && quality == other.quality && seventh == other.seventh && upper == other.upper;
    }

    std::vector<int> intervals (const Chord& c)
    {
        std::vector<int> result;
        switch (c.quality)
        {
            case Quality::major: result = { 0, 4, 7 }; break;
            case Quality::minor: result = { 0, 3, 7 }; break;
            case Quality::diminished: result = { 0, 3, 6 }; break;
            case Quality::augmented: result = { 0, 4, 8 }; break;
            case Quality::sus2: result = { 0, 2, 7 }; break;
            case Quality::sus4: result = { 0, 5, 7 }; break;
        }

        if (c.seventh == Seventh::minor7)
            result.push_back (10);
        else if (c.seventh == Seventh::major7)
            result.push_back (11);

        if (c.upper != Upper::none)
            result.push_back (14);
        if (c.upper == Upper::eleventh)
            result.push_back (17);
        if (c.upper == Upper::thirteenth)
            result.push_back (21);

        std::sort (result.begin(), result.end());
        result.erase (std::unique (result.begin(), result.end()), result.end());
        return result;
    }

    juce::String name (const Chord& c)
    {
        static const char* noteNames[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        const juce::String root = noteNames[pitchClass (c.root)];
        const juce::String number = c.upper == Upper::ninth ? "9" : c.upper == Upper::eleventh ? "11" : c.upper == Upper::thirteenth ? "13" : "7";
        const bool isSus = c.quality == Quality::sus2 || c.quality == Quality::sus4;
        const juce::String sus = c.quality == Quality::sus2 ? "sus2" : "sus4";

        if (c.seventh == Seventh::none)
        {
            juce::String base;
            switch (c.quality)
            {
                case Quality::minor: base = "m"; break;
                case Quality::diminished: base = "dim"; break;
                case Quality::augmented: base = "aug"; break;
                case Quality::sus2:
                case Quality::sus4: base = sus; break;
                case Quality::major: break;
            }
            return c.upper == Upper::none ? root + base : root + base + "add" + number;
        }

        if (c.seventh == Seventh::major7)
        {
            switch (c.quality)
            {
                case Quality::minor: return root + "m(maj" + number + ")";
                case Quality::diminished: return root + "dim(maj7)";
                case Quality::augmented: return root + "aug(maj7)";
                case Quality::sus2:
                case Quality::sus4: return root + "maj" + number + sus;
                case Quality::major: break;
            }
            return root + "maj" + number;
        }

        switch (c.quality)
        {
            case Quality::minor: return root + "m" + number;
            case Quality::diminished: return root + "m7b5";
            case Quality::augmented: return root + "aug7";
            case Quality::sus2:
            case Quality::sus4: return root + number + sus;
            case Quality::major: break;
        }
        juce::ignoreUnused (isSus);
        return root + number;
    }

    const std::vector<int>& parentScale (int scale)
    {
        return Engine::scaleIntervals (parentIndex (scale));
    }

    std::vector<int> inversionOrder (const Chord& chord)
    {
        auto tones = intervals (chord);
        std::sort (tones.begin(), tones.end(), [] (int a, int b) { return a % 12 < b % 12; });
        return tones;
    }

    std::vector<int> voice (const Chord& chord, const std::vector<int>& previous)
    {
        // Stack the notes in pitch order within an octave (a 9th sits next to the root),
        // so every voicing stays compact
        const auto tones = inversionOrder (chord);
        const int count = (int) tones.size();
        const int fixedInversion = chord.inversion >= 0 ? chord.inversion % count : -1;
        std::vector<int> best;
        double bestCost = 1.0e9;

        // Try every inversion (which chord note is lowest), with the lowest note anywhere
        // from G2 to E4, stacking the rest close above it
        for (int inversion = 0; inversion < count; ++inversion)
        {
            if (fixedInversion >= 0 && inversion != fixedInversion)
                continue;

            for (int lowest = 43; lowest <= 64; ++lowest)
            {
                if (pitchClass (lowest - chord.root - tones[(size_t) inversion]) != 0)
                    continue;

                std::vector<int> notes { lowest };
                for (int j = 1; j < count; ++j)
                {
                    const int target = pitchClass (chord.root + tones[(size_t) ((inversion + j) % count)]);
                    int next = notes.back() + 1;
                    while (pitchClass (next) != target)
                        ++next;
                    notes.push_back (next);
                }

                if (notes.back() > 79)
                    continue;

                // Keep chords within about an octave
                double cost = 0.5 * juce::jmax (0, notes.back() - notes.front() - 12);
                if (previous.empty())
                {
                    // First chord: root position, centred just below middle C
                    cost += std::abs (average (notes) - 58.0) + (inversion == 0 || fixedInversion >= 0 ? 0.0 : 4.0);
                }
                else
                {
                    // Every note moves as little as possible, and the chords don't drift off
                    for (int note : notes)
                    {
                        int nearest = 127;
                        for (int p : previous)
                            nearest = juce::jmin (nearest, std::abs (note - p));
                        cost += nearest;
                    }
                    cost += 0.5 * std::abs (average (notes) - average (previous));
                    cost += 0.25 * std::abs (average (notes) - 58.0);
                }

                if (cost < bestCost)
                {
                    bestCost = cost;
                    best = notes;
                }
            }
        }

        return best;
    }

    void relayout (Progression& progression)
    {
        int start = 0;
        for (auto& chord : progression.chords)
        {
            chord.length = juce::jmax (1, chord.length);
            chord.start = start;
            start += chord.length;
        }
    }

    void revoice (Progression& progression)
    {
        std::vector<int> previous; // where the last chord sat before its octave and spread
        for (auto& chord : progression.chords)
        {
            auto base = voice (chord, previous);
            previous = base;

            if (chord.spread && base.size() >= 3)
            {
                base[1] += 12;
                std::sort (base.begin(), base.end());
            }

            const int shift = 12 * juce::jlimit (-2, 2, chord.octave);
            for (auto& pitch : base)
                pitch = juce::jlimit (0, 127, pitch + shift);

            chord.voicing = base;
        }
    }

    std::vector<DiatonicOption> diatonicChords (int key, int scale)
    {
        static const char* upper[] = { "I", "II", "III", "IV", "V", "VI", "VII" };
        static const char* lower[] = { "i", "ii", "iii", "iv", "v", "vi", "vii" };
        const auto& parent = Engine::scaleIntervals (parentIndex (scale));

        std::vector<DiatonicOption> options;
        for (int degree = 1; degree <= 7; ++degree)
        {
            const auto d = diatonicChord (parent, degree);
            DiatonicOption option;
            option.root = pitchClass (key + d.rootOffset);
            option.quality = d.quality;

            switch (d.quality)
            {
                case Quality::major: option.numeral = upper[degree - 1]; break;
                case Quality::minor: option.numeral = lower[degree - 1]; break;
                case Quality::diminished: option.numeral = juce::String (lower[degree - 1]) + juce::String::fromUTF8 ("\xc2\xb0"); break;
                case Quality::augmented: option.numeral = juce::String (upper[degree - 1]) + "+"; break;
                case Quality::sus2:
                case Quality::sus4: option.numeral = upper[degree - 1]; break;
            }
            options.push_back (option);
        }
        return options;
    }

    Chord homeChord (int key, int scale)
    {
        const auto options = diatonicChords (key, scale);
        Chord chord;
        chord.root = options.front().root;
        chord.quality = options.front().quality;
        chord.length = Engine::stepsPerBar;
        return chord;
    }

    int bassNote (const Chord& chord)
    {
        return 36 + pitchClass (chord.root);
    }

    Progression generate (const Engine::Settings& settings, juce::int64 seed)
    {
        Progression progression;
        progression.settings = settings;
        progression.seed = seed;
        progression.scale = settings.scaleChoice == 0 ? Engine::scaleForMood (settings.mood, seed)
                                                      : juce::jlimit (1, Engine::numScaleChoices - 1, settings.scaleChoice);

        const int parent = parentIndex (progression.scale);
        const auto& scale = Engine::scaleIntervals (parent);
        const bool isMinorFamily = degreeOffset (scale, 2) == 3;
        juce::Random rng (Engine::mixSeed (seed, 3));

        // 1. Pick a progression that works in this scale: the family's own, plus the
        //    mode's signature ones. Dreamy leans on the mode's signature progressions.
        std::vector<Pattern> pool;
        for (const auto& p : isMinorFamily ? minorPatterns : majorPatterns)
            if (patternWorks (scale, p))
                pool.push_back (p);

        std::vector<Pattern> modePool;
        for (const auto& p : modePatterns (parent))
            if (patternWorks (scale, p))
                modePool.push_back (p);

        Pattern pattern { 1, 1, 1, 1 };
        const bool useModePattern = ! modePool.empty() && (pool.empty() || (settings.mood == 2 ? rng.nextFloat() < 0.6f : rng.nextFloat() < 0.2f));
        if (useModePattern)
            pattern = modePool[(size_t) rng.nextInt ((int) modePool.size())];
        else if (! pool.empty())
            pattern = pool[(size_t) rng.nextInt ((int) pool.size())];

        // 2. Colour each chord of the loop by mood, only ever adding notes from the scale.
        //    Euphoric: the odd add9, or a sus on IV or V. Dreamy: 7ths and often 9ths.
        //    Dark: mostly plain, with the odd 7th.
        std::vector<Chord> loop;
        for (int degree : pattern)
        {
            const auto diatonic = diatonicChord (scale, degree);
            Chord chord;
            chord.root = pitchClass (settings.key + diatonic.rootOffset);
            chord.quality = diatonic.quality;

            const bool canSeventh = diatonic.hasMinor7 || diatonic.hasMajor7;
            const auto seventh = diatonic.hasMajor7 ? Seventh::major7 : Seventh::minor7;

            switch (settings.mood)
            {
                case 0: // Euphoric
                {
                    const float r = rng.nextFloat();
                    if (chord.quality == Quality::major && (degree == 4 || degree == 5) && r < 0.2f)
                        chord.quality = diatonic.hasFourth ? Quality::sus4 : (diatonic.hasSecond ? Quality::sus2 : chord.quality);
                    else if (diatonic.hasNinth && r < 0.5f)
                        chord.upper = Upper::ninth;
                    break;
                }
                case 2: // Dreamy
                    if (canSeventh)
                        chord.seventh = seventh;
                    if (diatonic.hasNinth && rng.nextFloat() < 0.5f)
                        chord.upper = Upper::ninth;
                    break;
                default: // Dark
                    if (canSeventh && rng.nextFloat() < 0.25f)
                        chord.seventh = seventh;
                    break;
            }

            loop.push_back (chord);
        }

        // 3. Place the loop: one held chord per bar, repeating to fill the bars.
        //    At 2 bars the whole loop still fits, at two chords per bar.
        const int bars = juce::jmax (1, settings.bars);
        const int length = bars == 2 ? Engine::stepsPerBar / 2 : Engine::stepsPerBar;
        const int count = progression.totalSteps() / length;

        for (int i = 0; i < count; ++i)
        {
            Chord chord = loop[(size_t) (i % (int) loop.size())];
            chord.length = length;
            progression.chords.push_back (chord);
        }

        relayout (progression);
        revoice (progression);
        return progression;
    }

    std::vector<Engine::Note> chordNotes (const Progression& progression)
    {
        std::vector<Engine::Note> notes;
        for (const auto& chord : progression.chords)
            for (int pitch : chord.voicing)
                notes.push_back ({ chord.start, chord.length, pitch, 90 });
        return notes;
    }

    std::vector<Engine::Note> bassNotes (const Progression& progression)
    {
        std::vector<Engine::Note> notes;
        for (const auto& chord : progression.chords)
            notes.push_back ({ chord.start, chord.length, bassNote (chord), 100 });
        return notes;
    }
}
